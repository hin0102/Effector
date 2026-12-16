// ui_state.cpp --- 状態の管理(UI設計 OP-01 〜 OP-17)
#include "ui_state.hpp"

UiState::UiState(EffectChain& chain)
    : chain_(chain),
      mode_(kModeBypass),
      selected_(-1),
      mic_(false)
{
    for (int s = 0; s < kNumEffects; s++) {
        enabled_[s] = false;
        for (int p = 0; p < kNumParams; p++) {
            steps_[s][p] = kStepInit[p];
        }
    }
}

void UiState::Init()
{
    mode_     = kModeBypass;
    selected_ = -1;

    // 全エフェクトを OFF にし、段階を初期値(固有の設定 3、音量 1)にそろえる
    for (int s = 0; s < kNumEffects; s++) {
        enabled_[s] = false;
        chain_.SetEnabled(kChainId[s], false);
        for (int p = 0; p < kNumParams; p++) {
            steps_[s][p] = kStepInit[p];
            chain_.SetStep(kChainId[s], static_cast<ParamId>(p), steps_[s][p]);
        }
    }
}

void UiState::Handle(ButtonAction action)
{
    switch (mode_) {
    case kModeBypass:
        // Bypass は BTN1 だけ受け付ける(UI設計 *1)
        if (action == kSelectNext) {
            mode_     = kModeEffect;
            selected_ = kFuzz;          // 最初は Fuzz を選ぶ
        } else if (action == kInputToggle) {
            ToggleInput();
        }
        break;

    case kModeEffect:
        switch (action) {
        case kSelectNext:    SelectNext();             break;   // OP-01
        case kParamNext:     StepUp(kParamSpecific);   break;   // OP-03 〜 05
        case kLevelNext:     StepUp(kParamLevel);      break;   // OP-07
        case kToggleOnOff:   ToggleOnOff();            break;   // OP-09
        case kMeasureToggle: mode_ = kModeMeasure;     break;   // OP-11
        case kInputToggle:   ToggleInput();            break;   // 楽器 / マイク
        default:                                       break;   // kNone、kLongPress など
        }
        break;

    case kModeMeasure:
        // 測定中は、測定の終了(BTN4 + BTN1)だけ受け付ける(OP-13)
        if (action == kMeasureToggle) {
            mode_ = kModeEffect;        // 選択していたエフェクトのまま、普段に戻る
        }
        break;

    case kModeError:
        // 異常のときは、何も受け付けない(電源の入れ直しで復帰)
        break;
    }
}

// 楽器 / マイクを切り替える。どちらに切り替えても、Bypass・全部 OFF・段階は初期値から始める
void UiState::ToggleInput()
{
    mic_ = !mic_;
    Init();
}

void UiState::EnterError()
{
    mode_ = kModeError;
}

void UiState::MeasureFailed()
{
    if (mode_ == kModeMeasure) {
        mode_ = kModeEffect;
    }
}

void UiState::SelectNext()
{
    selected_ = (selected_ + 1) % kNumEffects;   // Fuzz → AutoWah → Reverb → Fuzz …
}

void UiState::StepUp(ParamId param)
{
    int& step = steps_[selected_][param];
    step = (step >= kStepMax) ? kStepMin : step + 1;
    chain_.SetStep(kChainId[selected_], param, step);
}

void UiState::ToggleOnOff()
{
    enabled_[selected_] = !enabled_[selected_];
    chain_.SetEnabled(kChainId[selected_], enabled_[selected_]);
}

UiMode UiState::Mode() const { return mode_; }
bool UiState::MicMode() const { return mic_; }
int UiState::Selected() const { return selected_; }

bool UiState::Enabled(int slot) const
{
    if (slot < 0 || slot >= kNumEffects) {
        return false;
    }
    return enabled_[slot];
}

int UiState::Step(int slot, ParamId param) const
{
    if (slot < 0 || slot >= kNumEffects || param < 0 || param >= kNumParams) {
        return 0;
    }
    return steps_[slot][param];
}

UiSnapshot UiState::Snapshot() const
{
    UiSnapshot ui;
    ui.mode     = mode_;
    ui.selected = selected_;
    ui.mic      = mic_;
    for (int s = 0; s < kNumEffects; s++) {
        ui.enabled[s] = enabled_[s];
    }
    return ui;
}