// led_pattern.hpp --- 今の状態と時刻から、4個のLEDの点灯・消灯を決める
#pragma once

#include <stdint.h>
#include "ui_types.hpp"

// 点滅の周期(ミリ秒)。周期の前半が点灯、後半が消灯(UI設計 表示一覧)
const uint32_t kBlinkNormalMs  = 2000;   // 普段: 1秒点灯・1秒消灯
const uint32_t kBlinkMeasureMs = 1000;   // 測定中: 0.5秒点灯・0.5秒消灯
const uint32_t kBlinkErrorMs   = 500;    // 異常: 0.25秒点灯・0.25秒消灯

// LEDの表示に必要な情報(状態のスナップショット)
struct UiSnapshot {
    UiMode mode;                   // 今の動作状態
    int    selected;               // 選択中のエフェクト(EffectSlot)。Bypass中などは使わない
    bool   enabled[kNumEffects];   // 各エフェクトのON/OFF
    bool   mic;                    // マイクモードか(Bypass 中に LED4 で知らせる)
};

// 点滅の周期の中で、今が「点灯」の時間か
bool BlinkOn(uint32_t now_ms, uint32_t period_ms);

// 4個のLEDの状態を leds に書き込む(点灯 = true)
void ComputeLeds(const UiSnapshot& ui, uint32_t now_ms, bool leds[kNumLeds]);