// limiter.hpp - 出口のリミッター(マイクモードでいつも最後にかける)
//
// 出力が上限(-1dBFS)を超えないように、超えそうなときだけ音量を下げる。
// ハウリングやハーモニーの重なりで大きな音が出ても、耳とスピーカーを守る。
#pragma once
#include "effect.hpp"
#include <math.h>   // ベアメタル(Circle)では <cmath> が使えないので C の関数を使う

class Limiter : public Effect
{
public:
    const char* Name() const override { return "Limiter"; }

    void Prepare(float sample_rate) override
    {
        release_ = expf(-1.0f / (0.150f * sample_rate));
        env_ = 0.0f;
    }

    void Process(float* samples, int count) override
    {
        for (int i = 0; i < count; i++) {
            const float a = fabsf(samples[i]);
            env_ = (a > env_) ? a : env_ * release_ + a * (1.0f - release_);
            float g = (env_ > ceiling_) ? ceiling_ / env_ : 1.0f;
            float y = samples[i] * g;
            // 念のため:それでも超えた分は丸める
            if (y > ceiling_)  y = ceiling_;
            if (y < -ceiling_) y = -ceiling_;
            samples[i] = y;
        }
    }

    float Envelope() const { return env_; }

private:
    float ceiling_ = 0.891f;   // -1 dBFS
    float release_ = 0.0f;
    float env_     = 0.0f;
};
