// ui_state_test.cpp --- 偽のエフェクトを本物の effect_chain に入れて、状態の管理をテストする
#include "ui_state.hpp"
#include <cstdio>

static int g_failed = 0;

static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        g_failed++;
    }
}

// 偽のエフェクト: ON のときは決まった数を足す。SetStep で受け取った段階を覚えておく
class FakeEffect : public Effect {
public:
    explicit FakeEffect(float add) : add_(add)
    {
        for (int p = 0; p < kNumParams; p++) {
            last_step[p] = 0;
        }
    }
    const char* Name() const override { return "fake"; }
    void Prepare(float) override {}
    void Process(float* samples, int count) override
    {
        for (int i = 0; i < count; i++) {
            samples[i] += add_;
        }
    }
    void SetStep(ParamId param, int step) override { last_step[param] = step; }

    int last_step[kNumParams];   // 最後に受け取った段階

private:
    float add_;
};

// 0 を1サンプル流して、どのエフェクトが ON かを調べる
// Fuzz = 1、AutoWah = 10、Reverb = 100 を足すので、例えば 11 なら Fuzz と AutoWah が ON
static int OnPattern(EffectChain& chain)
{
    float s = 0.0f;
    chain.Process(&s, 1);
    return static_cast<int>(s + 0.5f);
}

int main()
{
    FakeEffect fuzz(1.0f), wah(10.0f), rev(100.0f);
    EffectChain chain;
    chain.Add(&fuzz);   // id 0
    chain.Add(&wah);    // id 1
    chain.Add(&rev);    // id 2
    chain.Prepare(48000.0f);

    UiState ui(chain);
    ui.Init();

    // 1. 起動時: Bypass、全部 OFF、全エフェクトに初期の段階(固有 3、音量 1)が届いている
    check(ui.Mode() == kModeBypass && ui.Selected() == -1, "init: bypass, nothing selected");
    check(OnPattern(chain) == 0, "init: all effects off");
    check(fuzz.last_step[kParamSpecific] == 3 && fuzz.last_step[kParamLevel] == 1 &&
          wah.last_step[kParamSpecific] == 3 && wah.last_step[kParamLevel] == 1 &&
          rev.last_step[kParamSpecific] == 3 && rev.last_step[kParamLevel] == 1,
          "init: initial steps sent to all effects");

    // 2. Bypass では BTN1 以外を受け付けない(測定の切り替えも受け付けない)
    ui.Handle(kParamNext);
    ui.Handle(kLevelNext);
    ui.Handle(kToggleOnOff);
    ui.Handle(kMeasureToggle);
    check(ui.Mode() == kModeBypass && OnPattern(chain) == 0 &&
          fuzz.last_step[kParamSpecific] == 3 && fuzz.last_step[kParamLevel] == 1,
          "bypass: other buttons ignored");

    // 3. Bypass で BTN1 → 普段の状態になり、Fuzz を選ぶ
    ui.Handle(kSelectNext);
    check(ui.Mode() == kModeEffect && ui.Selected() == kFuzz, "bypass + BTN1: Fuzz selected");

    // 4. BTN1 で Fuzz → AutoWah → Reverb → Fuzz と循環する(Bypass には戻らない)
    ui.Handle(kSelectNext);
    bool wahOk = (ui.Selected() == kAutoWah);
    ui.Handle(kSelectNext);
    bool revOk = (ui.Selected() == kReverb);
    ui.Handle(kSelectNext);
    check(wahOk && revOk && ui.Selected() == kFuzz && ui.Mode() == kModeEffect,
          "BTN1: Fuzz -> AutoWah -> Reverb -> Fuzz");

    // 5. BTN4 は選択中のエフェクトだけを ON / OFF する
    ui.Handle(kToggleOnOff);                  // Fuzz ON
    bool fuzzOn = (OnPattern(chain) == 1);
    ui.Handle(kSelectNext);                   // AutoWah を選ぶ
    ui.Handle(kToggleOnOff);                  // AutoWah ON
    bool bothOn = (OnPattern(chain) == 11);
    ui.Handle(kToggleOnOff);                  // AutoWah OFF
    check(fuzzOn && bothOn && OnPattern(chain) == 1 && ui.Enabled(kFuzz) && !ui.Enabled(kAutoWah),
          "BTN4: toggles only the selected effect");

    // 6. BTN2: 選択中(AutoWah)の固有の設定が 3 → 4 → 5 → 1。ほかのエフェクトは変わらない
    ui.Handle(kParamNext);
    bool s4 = (wah.last_step[kParamSpecific] == 4);
    ui.Handle(kParamNext);
    bool s5 = (wah.last_step[kParamSpecific] == 5);
    ui.Handle(kParamNext);
    check(s4 && s5 && wah.last_step[kParamSpecific] == 1 && ui.Step(kAutoWah, kParamSpecific) == 1 &&
          fuzz.last_step[kParamSpecific] == 3 && rev.last_step[kParamSpecific] == 3,
          "BTN2: specific 3 -> 4 -> 5 -> 1 on selected only");

    // 7. BTN3: 音量は 1 から始まり、押すたびに上がる
    ui.Handle(kLevelNext);
    bool l2 = (wah.last_step[kParamLevel] == 2);
    ui.Handle(kLevelNext);
    check(l2 && wah.last_step[kParamLevel] == 3 && fuzz.last_step[kParamLevel] == 1,
          "BTN3: level 1 -> 2 -> 3 on selected only");

    // 8. BTN4 + BTN1 で測定へ。測定中は、ほかの操作を受け付けない
    ui.Handle(kMeasureToggle);
    bool inMeasure = (ui.Mode() == kModeMeasure);
    ui.Handle(kSelectNext);
    ui.Handle(kParamNext);
    ui.Handle(kLevelNext);
    ui.Handle(kToggleOnOff);
    check(inMeasure && ui.Mode() == kModeMeasure && ui.Selected() == kAutoWah &&
          wah.last_step[kParamSpecific] == 1 && wah.last_step[kParamLevel] == 3 &&
          OnPattern(chain) == 1,
          "measure: other buttons ignored");

    // 9. もう一度 BTN4 + BTN1 で、選択していたエフェクトのまま普段に戻る
    ui.Handle(kMeasureToggle);
    check(ui.Mode() == kModeEffect && ui.Selected() == kAutoWah, "measure + BTN4+BTN1: back to effect");

    // 10. 測定の失敗: 測定中なら普段に戻る。普段のときに呼ばれても何も変わらない
    ui.MeasureFailed();
    bool noChange = (ui.Mode() == kModeEffect);
    ui.Handle(kMeasureToggle);
    ui.MeasureFailed();
    check(noChange && ui.Mode() == kModeEffect && ui.Selected() == kAutoWah, "measure failed: back to effect");

    // 11. 異常: 何も受け付けず、測定の失敗でも抜けない
    ui.EnterError();
    ui.Handle(kSelectNext);
    ui.Handle(kToggleOnOff);
    ui.Handle(kMeasureToggle);
    ui.MeasureFailed();
    check(ui.Mode() == kModeError && ui.Selected() == kAutoWah && OnPattern(chain) == 1,
          "error: everything ignored");

    // 12. LED 用の状態(UiSnapshot)が、今の状態と同じになっている
    UiSnapshot snap = ui.Snapshot();
    check(snap.mode == kModeError && snap.selected == kAutoWah &&
          snap.enabled[kFuzz] && !snap.enabled[kAutoWah] && !snap.enabled[kReverb],
          "snapshot matches state");

    // 13. Init をやり直すと、起動時の状態に戻る
    ui.Init();
    check(ui.Mode() == kModeBypass && OnPattern(chain) == 0 && ui.Step(kAutoWah, kParamLevel) == 1,
          "init again: back to start");

    // 14. 長押し・アクションなしは、何もしない
    ui.Handle(kSelectNext);
    ui.Handle(kLongPress);
    ui.Handle(kNone);
    check(ui.Mode() == kModeEffect && ui.Selected() == kFuzz && OnPattern(chain) == 0,
          "long press / none: ignored");

    // 15. BTN4 + BTN2: 楽器 → マイク。Bypass・全部 OFF・段階は初期値に戻る
    ui.Handle(kToggleOnOff);                  // Fuzz ON
    ui.Handle(kParamNext);                    // Fuzz の固有の設定 4
    ui.Handle(kInputToggle);
    check(ui.MicMode() && ui.Mode() == kModeBypass && OnPattern(chain) == 0 &&
          fuzz.last_step[kParamSpecific] == 3,
          "BTN4+BTN2: to mic, reset to bypass");

    // 16. マイクのまま普段の操作ができ、Bypass からもう一度押すと楽器に戻る
    ui.Handle(kSelectNext);
    ui.Handle(kToggleOnOff);
    bool micFx = (ui.MicMode() && OnPattern(chain) == 1);
    ui.Init();                                // Init ではモードは変わらない
    bool keep = ui.MicMode();
    ui.Handle(kInputToggle);                  // Bypass でも受け付ける
    check(micFx && keep && !ui.MicMode() && ui.Mode() == kModeBypass, "BTN4+BTN2: back to instrument");

    // 17. 測定中は楽器 / マイクを切り替えない
    ui.Handle(kSelectNext);
    ui.Handle(kMeasureToggle);
    ui.Handle(kInputToggle);
    check(!ui.MicMode() && ui.Mode() == kModeMeasure, "measure: input toggle ignored");

    return g_failed == 0 ? 0 : 1;
}