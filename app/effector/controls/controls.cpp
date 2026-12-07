// controls.cpp --- ボタンの読み取り、状態の変更、LED の表示をまとめる
#include "controls.hpp"

Controls::Controls(EffectChain& chain, IGpio& gpio)
    : gpio_(gpio),
      state_(chain),
      action_count_(0)
{
}

void Controls::Init()
{
    state_.Init();
    for (int i = 0; i < kNumLeds; i++) {
        gpio_.WritePin(kLedPins[i], false);
    }
}

void Controls::Update(uint32_t now_ms)
{
    // 1. ボタンを読む。押すと LOW になる(Active Low)ので、反転して「押されている = true」にする
    bool raw[kNumButtons];
    for (int i = 0; i < kNumButtons; i++) {
        raw[i] = !gpio_.ReadPin(kButtonPins[i]);
    }

    // 2. デバウンスして、生まれたアクションを全部、状態の管理に渡す
    input_.Update(raw, now_ms);
    ButtonAction action;
    while ((action = input_.Next()) != kNone) {
        state_.Handle(action);
            action_count_++;
    }

    // 3. 今の状態と時刻から LED を決めて、ピンに書く
    bool leds[kNumLeds];
    ComputeLeds(state_.Snapshot(), now_ms, leds);
    for (int i = 0; i < kNumLeds; i++) {
        gpio_.WritePin(kLedPins[i], leds[i]);
    }
}

void Controls::EnterError()
{
    state_.EnterError();
}

void Controls::MeasureFailed()
{
    state_.MeasureFailed();
}

UiMode Controls::Mode() const
{
    return state_.Mode();
}

const UiState& Controls::State() const
{
    return state_;
}

unsigned Controls::ActionCount() const
{
    return action_count_;
}