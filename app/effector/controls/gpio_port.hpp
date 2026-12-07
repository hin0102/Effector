// gpio_port.hpp --- GPIO(ボタンと LED のピン)を読み書きするための「約束」と、ピン番号
#pragma once

#include "ui_types.hpp"       // kNumLeds
#include "button_input.hpp"   // kNumButtons

// ピン番号(BCM 番号。UI設計 GPIO表)。GPIO14 / 15 はログ用の UART なので使わない
const unsigned kButtonPins[kNumButtons] = { 17, 27, 22, 23 };   // BTN1 〜 BTN4
const unsigned kLedPins[kNumLeds]       = {  5,  6, 13, 19 };   // LED1 〜 LED4

// GPIO を読み書きする約束。
// 実機では Circle の CGPIOPin を使う部品、PC のテストでは偽物のピンを使う
class IGpio {
public:
    virtual ~IGpio() {}
    virtual bool ReadPin(unsigned pin) = 0;              // ピンの電圧が HIGH なら true
    virtual void WritePin(unsigned pin, bool high) = 0;  // true なら HIGH(LED 点灯)
};