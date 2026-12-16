// button_input.hpp --- ボタン4個を読み、操作(アクション)に変える
#pragma once

#include <stdint.h>
#include "debouncer.hpp"

// ボタンの番号(配列の何番目か)
enum ButtonId {
    kBtn1 = 0,
    kBtn2,
    kBtn3,
    kBtn4,
    kNumButtons      // ボタンの数(= 4)
};

// ボタン操作から生まれる「アクション」
// ※ 受け付けるかどうかは、状態(Bypass・測定中など)を管理する側が決める
enum ButtonAction {
    kNone = 0,       // 何もない
    kSelectNext,     // BTN1: 次のエフェクトを選ぶ
    kParamNext,      // BTN2: エフェクト固有の設定を次の段階へ
    kLevelNext,      // BTN3: 音量を次の段階へ
    kToggleOnOff,    // BTN4: 選択中のエフェクトのON/OFFを切り替える
    kMeasureToggle,  // BTN4を押しながらBTN1: 測定状態の切り替え
    kInputToggle,    // BTN4を押しながらBTN2: 楽器モード / マイクモードの切り替え
    kLongPress       // 長押し: 拡張用に用意だけしておく(今は発生しない)
};

class ButtonInput {
public:
    ButtonInput();

    // raw    : 4個のボタンの今の状態(押されている = true)
    // now_ms : 今の時刻(ミリ秒)
    // メインループで毎回呼ぶ。呼んだあとは Next() でアクションを全部取り出す
    void Update(const bool raw[kNumButtons], uint32_t now_ms);

    // 生まれたアクションを1つずつ取り出す。もうなければ kNone
    ButtonAction Next();

    // ボタンが押されているか(デバウンス済みの状態)
    bool Pressed(ButtonId id) const;

private:
    void Push(ButtonAction action);

    Debouncer    debouncers_[kNumButtons];
    ButtonAction actions_[kNumButtons];  // 1回の Update で生まれるアクションは最大4個
    int          count_;                 // たまっているアクションの数
    int          read_;                  // 次に取り出す位置
    bool         btn1_combo_;            // 今のBTN1は、BTN4を押しながら押されたか
    bool         btn2_combo_;            // 今のBTN2は、BTN4を押しながら押されたか
    bool         btn4_used_;             // BTN4を押している間に、BTN1かBTN2が押されたか
};