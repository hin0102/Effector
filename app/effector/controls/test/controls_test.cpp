// controls_test.cpp --- 偽のピン(FakeGpio)で、ボタン → 状態 → LED の流れをテストする
#include "controls.hpp"
#include <cstdio>

static int g_failed = 0;

static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        g_failed++;
    }
}

// 偽のピン: 64 本ぶんの電圧を覚えておく。どのピンを使ったかも記録する
class FakeGpio : public IGpio {
public:
    FakeGpio()
    {
        for (unsigned p = 0; p < kNumPins; p++) {
            level_[p] = true;      // プルアップ: 何もしなければ HIGH(ボタンは離れている)
            touched_[p] = false;
        }
    }
    bool ReadPin(unsigned pin) override
    {
        if (pin >= kNumPins) { return true; }
        touched_[pin] = true;
        return level_[pin];
    }
    void WritePin(unsigned pin, bool high) override
    {
        if (pin >= kNumPins) { return; }
        touched_[pin] = true;
        level_[pin] = high;
    }

    // テスト用: ボタンを押す(LOW にする)/ 離す(HIGH にする)
    void Press(int btn)   { level_[kButtonPins[btn]] = false; }
    void Release(int btn) { level_[kButtonPins[btn]] = true; }

    // テスト用: LED が点いているか / そのピンを使ったか
    bool Led(int led) const { return level_[kLedPins[led]]; }
    bool Touched(unsigned pin) const { return touched_[pin]; }

private:
    static const unsigned kNumPins = 64;
    bool level_[kNumPins];
    bool touched_[kNumPins];
};

// 偽のエフェクト(ON なら決まった数を足す)
class FakeEffect : public Effect {
public:
    explicit FakeEffect(float add) : add_(add) {}
    const char* Name() const override { return "fake"; }
    void Prepare(float) override {}
    void Process(float* samples, int count) override
    {
        for (int i = 0; i < count; i++) { samples[i] += add_; }
    }
private:
    float add_;
};

static uint32_t g_now = 0;   // テスト用の時刻(ミリ秒)

// ms ミリ秒のあいだ、5 ミリ秒ごとに Update を呼ぶ(メインループの代わり)。
// 最後に、ちょうど ms ミリ秒後の時刻でもう1回呼ぶ
static void Run(Controls& c, uint32_t ms)
{
    uint32_t end = g_now + ms;
    while (g_now < end) {
        c.Update(g_now);
        uint32_t step = end - g_now;
        if (step > 5) { step = 5; }
        g_now += step;
    }
    c.Update(g_now);
}

// ボタンを押して 30 ミリ秒、離して 30 ミリ秒
static void Click(Controls& c, FakeGpio& g, int btn)
{
    g.Press(btn);
    Run(c, 30);
    g.Release(btn);
    Run(c, 30);
}

// 次の「点灯の時間」の始まりまで時刻を進める(period ミリ秒周期の点滅を見るため)
static void AlignTo(Controls& c, uint32_t period)
{
    uint32_t wait = (period - (g_now % period)) % period;
    Run(c, wait);
}

static bool Leds(FakeGpio& g, bool l1, bool l2, bool l3, bool l4)
{
    return g.Led(kLed1) == l1 && g.Led(kLed2) == l2 && g.Led(kLed3) == l3 && g.Led(kLed4) == l4;
}

int main()
{
    FakeGpio gpio;
    FakeEffect fuzz(1.0f), wah(10.0f), rev(100.0f);
    EffectChain chain;
    chain.Add(&fuzz);
    chain.Add(&wah);
    chain.Add(&rev);
    chain.Prepare(48000.0f);

    Controls controls(chain, gpio);
    controls.Init();

    // 1. 起動時: ボタンを触らなければ(全部 HIGH)、Bypass のまま、LED は全部消灯
    Run(controls, 100);
    check(controls.Mode() == kModeBypass && Leds(gpio, false, false, false, false),
          "start: bypass, all LEDs off (buttons HIGH = released)");

    // 2. BTN1 を押す(LOW)→ 離す: Fuzz が選ばれ、LED1 が点滅の「点灯」側で光る
    Click(controls, gpio, kBtn1);
    AlignTo(controls, kBlinkNormalMs);
    check(controls.Mode() == kModeEffect && controls.State().Selected() == kFuzz &&
          Leds(gpio, true, false, false, false),
          "BTN1 (active low): Fuzz selected, LED1 blinking on");

    // 3. BTN4: Fuzz が ON → LED4 点灯、effect_chain でも Fuzz が ON
    Click(controls, gpio, kBtn4);
    float s = 0.0f;
    chain.Process(&s, 1);
    AlignTo(controls, kBlinkNormalMs);
    check(controls.State().Enabled(kFuzz) && s > 0.5f && s < 1.5f && Leds(gpio, true, false, false, true),
          "BTN4: Fuzz ON, LED4 on");

    // 4. BTN4 を押したまま BTN1 → 測定: LED1〜3 消灯、LED4 が 1 秒周期で点滅
    gpio.Press(kBtn4);
    Run(controls, 30);
    gpio.Press(kBtn1);
    Run(controls, 30);
    gpio.Release(kBtn1);
    Run(controls, 30);
    gpio.Release(kBtn4);
    Run(controls, 30);
    AlignTo(controls, kBlinkMeasureMs);
    bool on = Leds(gpio, false, false, false, true);
    Run(controls, kBlinkMeasureMs / 2);
    check(controls.Mode() == kModeMeasure && controls.State().Enabled(kFuzz) && on &&
          Leds(gpio, false, false, false, false),
          "BTN4+BTN1: measure, LED4 blinking, Fuzz stays ON");

    // 5. 測定の失敗: 普段に戻る(Fuzz 選択のまま)
    controls.MeasureFailed();
    AlignTo(controls, kBlinkNormalMs);
    check(controls.Mode() == kModeEffect && controls.State().Selected() == kFuzz &&
          Leds(gpio, true, false, false, true),
          "measure failed: back to effect");

    // 6. 異常: LED1〜3 が 0.5 秒周期で点滅、LED4 消灯。ボタンは受け付けない
    controls.EnterError();
    Click(controls, gpio, kBtn1);
    AlignTo(controls, kBlinkErrorMs);
    bool errOn = Leds(gpio, true, true, true, false);
    Run(controls, kBlinkErrorMs / 2);
    check(controls.Mode() == kModeError && errOn && Leds(gpio, false, false, false, false) &&
          controls.State().Selected() == kFuzz,
          "error: LED1-3 blinking, buttons ignored");

    // 7. ログ用の GPIO14 / 15 には、一度も触っていない
    check(!gpio.Touched(14) && !gpio.Touched(15), "GPIO14/15 (UART) never used");

    // 8. 決められたピンだけを使っている(ボタン 4 本 + LED 4 本)
    int used = 0;
    for (unsigned p = 0; p < 64; p++) {
        if (gpio.Touched(p)) { used++; }
    }
    check(used == kNumButtons + kNumLeds, "only 8 pins used (4 buttons + 4 LEDs)");

    return g_failed == 0 ? 0 : 1;
}