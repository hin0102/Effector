// button_input.cpp --- ボタン4個の入力と、アクションの生成
#include "button_input.hpp"

ButtonInput::ButtonInput()
    : count_(0),
      read_(0),
      btn1_combo_(false),
      btn2_combo_(false),
      btn4_used_(false)
{
    for (int i = 0; i < kNumButtons; i++) {
        actions_[i] = kNone;
    }
}

void ButtonInput::Update(const bool raw[kNumButtons], uint32_t now_ms)
{
    // 前回のアクションは捨てる(取り出し忘れに注意)
    count_ = 0;
    read_  = 0;

    // 1. まず4個ともデバウンスして、確定した状態が変わったボタンを調べる
    bool changed[kNumButtons];
    for (int i = 0; i < kNumButtons; i++) {
        changed[i] = debouncers_[i].Update(raw[i], now_ms);
    }

    // 2. 押されたとき(BTN4を先に処理する。同時に押された場合の組み合わせ判定のため)
    if (changed[kBtn4] && Pressed(kBtn4)) {
        btn4_used_ = false;                     // BTN4の新しい押下が始まった
    }
    if (changed[kBtn1] && Pressed(kBtn1)) {
        btn1_combo_ = Pressed(kBtn4);           // BTN4を押しながら押したか
        if (btn1_combo_) {
            btn4_used_ = true;                  // このBTN4では、ON/OFFを切り替えない
        }
    }

    // 3. 離されたとき(BTN1〜3は「押して離したら1回」)
    if (changed[kBtn2] && Pressed(kBtn2)) {
        btn2_combo_ = Pressed(kBtn4);           // BTN4を押しながら押したか
        if (btn2_combo_) {
            btn4_used_ = true;
        }
    }

    if (changed[kBtn1] && !Pressed(kBtn1)) {
        Push(btn1_combo_ ? kMeasureToggle : kSelectNext);
    }
    if (changed[kBtn2] && !Pressed(kBtn2)) {
        Push(btn2_combo_ ? kInputToggle : kParamNext);
    }
    if (changed[kBtn3] && !Pressed(kBtn3)) {
        Push(kLevelNext);
    }
    if (changed[kBtn4] && !Pressed(kBtn4) && !btn4_used_) {
        Push(kToggleOnOff);
    }
}

ButtonAction ButtonInput::Next()
{
    if (read_ < count_) {
        return actions_[read_++];
    }
    return kNone;
}

bool ButtonInput::Pressed(ButtonId id) const
{
    return debouncers_[id].Pressed();
}

void ButtonInput::Push(ButtonAction action)
{
    if (count_ < kNumButtons) {
        actions_[count_++] = action;
    }
}