// circle_gpio.cpp --- 実機のピンの設定と読み書き
#include "circle_gpio.hpp"

CircleGpio::CircleGpio()
{
}

void CircleGpio::Initialize()
{
    for (int i = 0; i < kNumButtons; i++) {
        buttons_[i].AssignPin(kButtonPins[i]);
        buttons_[i].SetMode(GPIOModeInputPullUp);   // 内部プルアップ: 押していないと HIGH
    }
    for (int i = 0; i < kNumLeds; i++) {
        leds_[i].AssignPin(kLedPins[i]);
        leds_[i].SetMode(GPIOModeOutput);
        leds_[i].Write(LOW);                        // 最初は消灯
    }
    mode_switch_.AssignPin(kModeSwitchPin);
    mode_switch_.SetMode(GPIOModeInputPullUp);      // つないでいないと HIGH(楽器モード)
}

bool CircleGpio::ReadPin(unsigned pin)
{
    for (int i = 0; i < kNumButtons; i++) {
        if (kButtonPins[i] == pin) {
            return buttons_[i].Read() == HIGH;
        }
    }
    if (pin == kModeSwitchPin) {
        return mode_switch_.Read() == HIGH;
    }
    return true;   // ボタン以外のピンは読まない(押していない扱い)
}

void CircleGpio::WritePin(unsigned pin, bool high)
{
    for (int i = 0; i < kNumLeds; i++) {
        if (kLedPins[i] == pin) {
            leds_[i].Write(high ? HIGH : LOW);
            return;
        }
    }
    // LED 以外のピンには書かない(GPIO14 / 15 などを守る)
}