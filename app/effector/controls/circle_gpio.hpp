// circle_gpio.hpp --- IGpio の実機版。Circle の CGPIOPin で、本物のピンを読み書きする
// ※ Circle のヘッダを使うので、ラズパイ用のビルドでだけ使う(PC のテストには入れない)
#pragma once

#include <circle/gpiopin.h>
#include "gpio_port.hpp"

class CircleGpio : public IGpio {
public:
    CircleGpio();

    // 起動時に1回呼ぶ: ボタンをプルアップ入力、LED を出力にする
    void Initialize();

    bool ReadPin(unsigned pin) override;
    void WritePin(unsigned pin, bool high) override;

private:
    CGPIOPin buttons_[kNumButtons];
    CGPIOPin leds_[kNumLeds];
};