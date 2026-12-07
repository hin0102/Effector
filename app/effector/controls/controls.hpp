// controls.hpp --- controls モジュールの入口(kernel のメインループから呼ぶ)
#pragma once

#include <stdint.h>
#include "gpio_port.hpp"
#include "button_input.hpp"
#include "led_pattern.hpp"
#include "ui_state.hpp"

class Controls {
public:
    Controls(EffectChain& chain, IGpio& gpio);

    // 起動時に1回呼ぶ: 状態を初期化し、LED を全部消す
    void Init();

    // メインループで毎回呼ぶ: ボタンを読む → 状態を変える → LED を光らせる
    void Update(uint32_t now_ms);

    // kernel から知らせる出来事
    void EnterError();      // USB が抜けた・起動時に認識できない
    void MeasureFailed();   // 測定に失敗した(普段に戻る)

    // 今の状態(kernel が、エフェクトをかけるか・測定をするかを決めるのに使う)
    UiMode Mode() const;
    const UiState& State() const;
    
    // これまでに処理したボタン操作の数(ログで「操作があったか」を知るため)
    unsigned ActionCount() const;

private:
    IGpio&      gpio_;
    ButtonInput input_;
    UiState     state_;
        
unsigned    action_count_;
};