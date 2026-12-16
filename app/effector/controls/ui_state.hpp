// ui_state.hpp --- 動作状態(Bypass / 普段 / 測定 / 異常)を管理し、effect_chain に反映する
#pragma once

#include "ui_types.hpp"
#include "button_input.hpp"           // ButtonAction(ボタン操作の種類)
#include "led_pattern.hpp"            // UiSnapshot(LED表示用の状態)
#include "../chain/effect_chain.hpp"  // EffectChain、ParamId、kStepMin など

// エフェクトの番号(EffectSlot)と、effect_chain の id の対応
// kernel で Add する順番(Fuzz → AutoWah → Reverb)と同じにする
const int kChainId[kNumEffects] = { 0, 1, 2 };

class UiState {
public:
    explicit UiState(EffectChain& chain);

    // 起動時に1回呼ぶ: Bypass にして、全エフェクトを OFF・段階を初期値にそろえる
    // (楽器 / マイクのモードは変えない)
    void Init();

    // ボタン操作(ButtonInput が作ったアクション)を受け取る
    void Handle(ButtonAction action);

    // 異常(USB が抜けた・起動時に認識できない)。以後は操作を受け付けない
    void EnterError();

    // 測定に失敗した(クリックが戻ってこない)。普段の動作に戻る
    void MeasureFailed();

    // 今の状態を見るための関数
    UiMode     Mode() const;
    bool       MicMode() const;                      // マイクモードか(BTN4 + BTN2 で切り替わる)
    int        Selected() const;                     // 選択中のエフェクト(EffectSlot)。Bypass 中は -1
    bool       Enabled(int slot) const;              // そのエフェクトが ON か
    int        Step(int slot, ParamId param) const;  // そのエフェクトの段階
    UiSnapshot Snapshot() const;                     // LED 表示に渡す状態

private:
    void SelectNext();             // BTN1: 次のエフェクト
    void StepUp(ParamId param);    // BTN2 / BTN3: 次の段階(最大の次は最小)
    void ToggleOnOff();            // BTN4: ON / OFF の切り替え
    void ToggleInput();            // BTN4 + BTN2: 楽器 / マイクの切り替え

    EffectChain& chain_;
    UiMode       mode_;
    int          selected_;
    bool         mic_;
    bool         enabled_[kNumEffects];
    int          steps_[kNumEffects][kNumParams];
};