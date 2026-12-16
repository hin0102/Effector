// led_pattern.cpp --- LEDの表示ルール
#include "led_pattern.hpp"

bool BlinkOn(uint32_t now_ms, uint32_t period_ms)
{
    if (period_ms == 0) {
        return false;
    }
    return (now_ms % period_ms) < (period_ms / 2);
}

void ComputeLeds(const UiSnapshot& ui, uint32_t now_ms, bool leds[kNumLeds])
{
    // まず全部消す
    for (int i = 0; i < kNumLeds; i++) {
        leds[i] = false;
    }

    switch (ui.mode) {
    case kModeBypass:
        // DP-01: 全部消灯。ただしマイクモードなら LED4 だけつけたままにする
        leds[kLed4] = ui.mic;
        break;

    case kModeMeasure:
        // DP-11: LED1〜3は消灯、LED4だけ1秒周期で点滅
        leds[kLed4] = BlinkOn(now_ms, kBlinkMeasureMs);
        break;

    case kModeError:
        // DP-12: LED1〜3が0.5秒周期で点滅、LED4は消灯
        {
            bool on = BlinkOn(now_ms, kBlinkErrorMs);
            leds[kLed1] = on;
            leds[kLed2] = on;
            leds[kLed3] = on;
        }
        break;

    case kModeEffect:
        // LED1〜3: 選択中 = 点滅、選択していない = ON なら点灯 / OFF なら消灯
        for (int i = 0; i < kNumEffects; i++) {
            if (i == ui.selected) {
                leds[i] = BlinkOn(now_ms, kBlinkNormalMs);
            } else {
                leds[i] = ui.enabled[i];
            }
        }
        // LED4: 選択中のエフェクトが ON なら点灯
        if (ui.selected >= 0 && ui.selected < kNumEffects) {
            leds[kLed4] = ui.enabled[ui.selected];
        }
        break;
    }
}