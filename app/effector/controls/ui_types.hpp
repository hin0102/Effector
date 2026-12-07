// ui_types.hpp --- controls の中で共通に使う「種類」の定義
#pragma once

// 動作状態(UI設計の状態遷移図と同じ4つ)
enum UiMode {
    kModeBypass = 0,   // 初期状態: 素通し(BTN1以外は受け付けない)
    kModeEffect,       // 普段: Fuzz / AutoWah / Reverb のどれかを選択中
    kModeMeasure,      // 測定中
    kModeError         // 異常(操作を受け付けない。電源の入れ直しで復帰)
};

// エフェクトの番号(LED1〜3の並びと同じ: LED1=Fuzz、LED2=AutoWah、LED3=Reverb)
enum EffectSlot {
    kFuzz = 0,
    kAutoWah,
    kReverb,
    kNumEffects        // エフェクトの数(= 3)
};

// LEDの番号(配列の何番目か)
enum LedId {
    kLed1 = 0,
    kLed2,
    kLed3,
    kLed4,
    kNumLeds           // LEDの数(= 4)
};