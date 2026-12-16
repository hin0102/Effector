// led_pattern_test.cpp --- 状態と時刻を決めて、LEDの表示をテストする
#include "led_pattern.hpp"
#include <cstdio>

static int g_failed = 0;

static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        g_failed++;
    }
}

// 状態を作る補助関数
static UiSnapshot Make(UiMode mode, int selected, bool fuzz, bool wah, bool rev)
{
    UiSnapshot ui;
    ui.mode = mode;
    ui.selected = selected;
    ui.mic = false;
    ui.enabled[kFuzz]    = fuzz;
    ui.enabled[kAutoWah] = wah;
    ui.enabled[kReverb]  = rev;
    return ui;
}

// LED の結果が (l1, l2, l3, l4) と同じか
static bool Is(const UiSnapshot& ui, uint32_t now_ms, bool l1, bool l2, bool l3, bool l4)
{
    bool leds[kNumLeds];
    ComputeLeds(ui, now_ms, leds);
    return leds[kLed1] == l1 && leds[kLed2] == l2 && leds[kLed3] == l3 && leds[kLed4] == l4;
}

int main()
{
    // 1. 点滅の境目(2秒周期: 0〜999ミリ秒が点灯、1000〜1999ミリ秒が消灯)
    check(BlinkOn(0, 2000) && BlinkOn(999, 2000), "blink 2s: on for first half");
    check(!BlinkOn(1000, 2000) && !BlinkOn(1999, 2000), "blink 2s: off for second half");
    check(BlinkOn(2000, 2000), "blink 2s: on again at next period");

    // 2. Bypass(DP-01): いつでも全部消灯(ONのエフェクトがあっても)
    {
        UiSnapshot ui = Make(kModeBypass, kFuzz, true, true, true);
        check(Is(ui, 0, false, false, false, false) && Is(ui, 1500, false, false, false, false),
              "bypass: all off");
    }

    // 2-2. マイクモードの Bypass: LED4 だけ点灯したまま
    {
        UiSnapshot ui = Make(kModeBypass, kFuzz, false, false, false);
        ui.mic = true;
        check(Is(ui, 0, false, false, false, true) && Is(ui, 1500, false, false, false, true),
              "bypass in mic mode: LED4 on");
    }

    // 3. 測定(DP-11): LED1〜3消灯、LED4が1秒周期で点滅
    {
        UiSnapshot ui = Make(kModeMeasure, kAutoWah, true, true, true);
        check(Is(ui, 0,   false, false, false, true),  "measure: LED4 on (0ms)");
        check(Is(ui, 500, false, false, false, false), "measure: LED4 off (500ms)");
        check(Is(ui, 1000, false, false, false, true), "measure: LED4 on (1000ms)");
    }

    // 4. 異常(DP-12): LED1〜3が0.5秒周期で点滅、LED4消灯
    {
        UiSnapshot ui = Make(kModeError, kFuzz, true, false, true);
        check(Is(ui, 0,   true,  true,  true,  false), "error: LED1-3 on (0ms)");
        check(Is(ui, 250, false, false, false, false), "error: LED1-3 off (250ms)");
        check(Is(ui, 500, true,  true,  true,  false), "error: LED1-3 on (500ms)");
    }

    // 5. 普段: Fuzz 選択中・全部 OFF → LED1 だけ点滅、LED4 消灯
    {
        UiSnapshot ui = Make(kModeEffect, kFuzz, false, false, false);
        check(Is(ui, 0,    true,  false, false, false), "effect Fuzz(OFF): LED1 on (0ms)");
        check(Is(ui, 1000, false, false, false, false), "effect Fuzz(OFF): LED1 off (1000ms)");
    }

    // 6. 普段: AutoWah 選択中で ON、Fuzz は ON、Reverb は OFF
    //    → LED1 点灯、LED2 点滅、LED3 消灯、LED4 点灯
    {
        UiSnapshot ui = Make(kModeEffect, kAutoWah, true, true, false);
        check(Is(ui, 0,    true, true,  false, true), "effect AutoWah(ON): blink on");
        check(Is(ui, 1500, true, false, false, true), "effect AutoWah(ON): blink off");
    }

    // 7. 普段: Reverb 選択中で OFF、ほかは ON → LED4 は消灯
    {
        UiSnapshot ui = Make(kModeEffect, kReverb, true, true, false);
        check(Is(ui, 0, true, true, true, false), "effect Reverb(OFF): LED4 off");
    }

    // 8. 選択の番号がおかしくても、壊れない(LED1〜3はON/OFFどおり、LED4は消灯)
    {
        UiSnapshot ui = Make(kModeEffect, -1, true, false, true);
        check(Is(ui, 0, true, false, true, false), "invalid selected: safe");
    }

    return g_failed == 0 ? 0 : 1;
}