// circle_clock.hpp --- IClock の実機版。Circle のタイマーから、今の時刻(マイクロ秒)を返す
// ※ Circle のヘッダを使うので、ラズパイ用のビルドでだけ使う(PC のテストには入れない)
#pragma once

#include <circle/timer.h>
#include "measure.hpp"

class CircleClock : public IClock {
public:
    uint64_t nowUs() override
    {
        return CTimer::GetClockTicks64();   // 起動してからのマイクロ秒(1,000,000 で 1 秒)
    }
};