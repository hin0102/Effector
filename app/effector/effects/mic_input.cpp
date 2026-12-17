// mic_input.cpp - ローカット + ノイズゲート
#include "mic_input.hpp"
#include <math.h>   // ベアメタル(Circle)では <cmath> が使えないので C の関数を使う

void MicInput::Prepare(float sample_rate)
{
    // RBJ のハイパス(Q = 0.707)
    const float kPi = 3.14159265f;
    const float w = 2.0f * kPi * 100.0f / sample_rate;
    const float cw = cosf(w), sw = sinf(w);
    const float alpha = sw / (2.0f * 0.7071f);
    const float a0 = 1.0f + alpha;
    b0_ = (1.0f + cw) * 0.5f / a0;
    b1_ = -(1.0f + cw) / a0;
    b2_ = (1.0f + cw) * 0.5f / a0;
    a1_ = -2.0f * cw / a0;
    a2_ = (1.0f - alpha) / a0;
    x1_ = x2_ = y1_ = y2_ = 0.0f;

    ms_coef_     = 1.0f - expf(-1.0f / (0.010f * sample_rate));
    gain_open_   = 1.0f - expf(-1.0f / (0.002f * sample_rate));
    gain_close_  = 1.0f - expf(-1.0f / (0.080f * sample_rate));
    hold_len_    = (int)(0.120f * sample_rate);
    ms_ = 0.0f;
    gain_ = 0.0f;
    hold_ = 0;
    open_ = false;
}

void MicInput::SetThresholdDb(float db)
{
    open_ms_  = powf(10.0f, db / 10.0f);           // 2 乗なので 10 で割る
    close_ms_ = powf(10.0f, (db - 6.0f) / 10.0f);
}

void MicInput::Process(float* samples, int count)
{
    for (int i = 0; i < count; i++) {
        // ローカット
        const float x = samples[i];
        const float y = b0_ * x + b1_ * x1_ + b2_ * x2_ - a1_ * y1_ - a2_ * y2_;
        x2_ = x1_; x1_ = x;
        y2_ = y1_; y1_ = (fabsf(y) < 1e-20f) ? 0.0f : y;   // とても小さい数で遅くならないように

        // 音の大きさ
        ms_ += (y * y - ms_) * ms_coef_;

        // 開く・閉じるを決める(ヒステリシスと待ち時間つき)
        if (ms_ >= open_ms_) {
            open_ = true;
            hold_ = hold_len_;
        } else if (open_ && ms_ < close_ms_) {
            if (hold_ > 0) hold_--;
            else open_ = false;
        }

        // 倍率をなめらかに動かす(プツッと鳴らないように)
        const float target = open_ ? 1.0f : 0.0f;
        gain_ += (target - gain_) * (open_ ? gain_open_ : gain_close_);
        samples[i] = y * gain_;
    }
}
