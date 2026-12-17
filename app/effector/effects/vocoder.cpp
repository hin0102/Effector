// vocoder.cpp - ボコーダー
#include "vocoder.hpp"
#include <math.h>   // ベアメタル(Circle)では <cmath> が使えないので C の関数を使う

void Vocoder::Prepare(float sample_rate)
{
    sample_rate_ = sample_rate;
    const float kPi = 3.14159265f;
    const float f_lo = 120.0f, f_hi = 7500.0f;   // 帯域の中心を、この間に等比で並べる
    const float Q = 5.0f;
    for (int b = 0; b < kBands; b++) {
        const float fc = f_lo * powf(f_hi / f_lo, (float)b / (kBands - 1));
        const float w = 2.0f * kPi * fc / sample_rate;
        const float alpha = sinf(w) / (2.0f * Q);
        const float a0 = 1.0f + alpha;
        for (int s = 0; s < 2; s++) {
            Biquad f;
            f.b0 = alpha / a0;          // 中心で 0dB のバンドパス
            f.b2 = -alpha / a0;
            f.a1 = -2.0f * cosf(w) / a0;
            f.a2 = (1.0f - alpha) / a0;
            mod_[b][s] = f;
            car_[b][s] = f;
        }
        env_[b] = 0.0f;
        // 声もキャリアも高い帯域ほど弱いので、少し持ち上げる(+12dB まで)
        band_gain_[b] = powf(4.0f, (float)b / (kBands - 1));
    }
    env_attack_  = 1.0f - expf(-1.0f / (0.003f * sample_rate));
    env_release_ = 1.0f - expf(-1.0f / (0.025f * sample_rate));
    level_smooth_ = 1.0f - expf(-1.0f / (0.020f * sample_rate));
    level_cur_ = level_;
    for (int n = 0; n < kMaxNotes; n++) phase_[n] = 0.0f;
    SetCarrier(step_);
}

void Vocoder::SetStep(ParamId param, int step)
{
    switch (param) {
    case kParamSpecific: SetCarrier(step); break;
    case kParamLevel:    SetLevel(step);   break;
    default: break;
    }
}

void Vocoder::SetCarrier(int step)
{
    // 音の高さ(Hz)。0 は使わない
    static const float kNotes[5][kMaxNotes] = {
        { 110.00f,   0.00f,   0.00f },   // 1: A2
        { 110.00f, 130.81f, 164.81f },   // 2: A2 C3 E3(短調)
        { 130.81f, 164.81f, 196.00f },   // 3: C3 E3 G3(最初はこれ)
        { 261.63f, 329.63f, 392.00f },   // 4: C4 E4 G4
        {   0.00f,   0.00f,   0.00f },   // 5: ノイズだけ
    };
    if (step < kStepMin) step = kStepMin;
    if (step > kStepMax) step = kStepMax;
    step_ = step;
    const int k = step - kStepMin;
    notes_ = 0;
    for (int n = 0; n < kMaxNotes; n++) {
        if (kNotes[k][n] > 0.0f) inc_[notes_++] = kNotes[k][n] / sample_rate_;
    }
    noise_mix_ = (notes_ == 0) ? 1.0f : 0.08f;
}

// PolyBLEP:のこぎり波の段差を、なめらかにして折り返しをおさえる
static inline float PolyBlep(float t, float dt)
{
    if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

float Vocoder::Carrier()
{
    float s = 0.0f;
    for (int n = 0; n < notes_; n++) {
        const float t = phase_[n];
        s += (2.0f * t - 1.0f) - PolyBlep(t, inc_[n]);
        phase_[n] += inc_[n];
        if (phase_[n] >= 1.0f) phase_[n] -= 1.0f;
    }
    if (notes_ > 1) s *= 0.6f;
    rng_ = rng_ * 1664525u + 1013904223u;                  // かんたんな乱数
    const float noise = (float)(int32_t)rng_ * (1.0f / 2147483648.0f);
    return s + noise_mix_ * noise;
}

void Vocoder::Process(float* samples, int count)
{
    for (int i = 0; i < count; i++) {
        const float x = samples[i];
        const float c = Carrier();
        float y = 0.0f;
        for (int b = 0; b < kBands; b++) {
            const float m = mod_[b][1].Process(mod_[b][0].Process(x));
            const float a = fabsf(m);
            env_[b] += (a - env_[b]) * (a > env_[b] ? env_attack_ : env_release_);
            const float cb = car_[b][1].Process(car_[b][0].Process(c));
            y += cb * env_[b] * band_gain_[b];
        }
        level_cur_ += (level_ - level_cur_) * level_smooth_;
        samples[i] = y * 10.0f * level_cur_;  // 10 倍:帯域に分けると全体が小さくなる分を戻す(試作で調整)
    }
}
