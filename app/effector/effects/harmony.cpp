// harmony.cpp - ハーモニー
#include "harmony.hpp"
#include <math.h>   // ベアメタル(Circle)では <cmath> が使えないので C の関数を使う

void Harmony::Prepare(float sample_rate)
{
    voice_[0].Reset();
    voice_[1].Reset();
    level_smooth_ = 1.0f - expf(-1.0f / (0.020f * sample_rate));
    level_cur_ = level_;
    SetInterval(step_);
}

void Harmony::SetStep(ParamId param, int step)
{
    switch (param) {
    case kParamSpecific: SetInterval(step); break;
    case kParamLevel:    SetLevel(step);    break;
    default: break;
    }
}

void Harmony::SetInterval(int step)
{
    static const float kSemi[5][2] = {
        {   4.0f, 0.0f },   // 1: 3 度上
        {   7.0f, 0.0f },   // 2: 5 度上
        {   4.0f, 7.0f },   // 3: 3 度上 + 5 度上(最初はこれ)
        { -12.0f, 0.0f },   // 4: 1 オクターブ下
        {  12.0f, 0.0f },   // 5: 1 オクターブ上
    };
    if (step < kStepMin) step = kStepMin;
    if (step > kStepMax) step = kStepMax;
    step_ = step;
    const int k = step - kStepMin;
    voices_ = (kSemi[k][1] != 0.0f) ? 2 : 1;
    voice_[0].SetRatio(PitchShifter::RatioFromSemitones(kSemi[k][0]));
    voice_[1].SetRatio(PitchShifter::RatioFromSemitones(kSemi[k][1]));
    wet_ = (voices_ == 2) ? 0.55f : 0.7f;
}

void Harmony::Process(float* samples, int count)
{
    for (int i = 0; i < count; i++) {
        const float x = samples[i];
        float y = x;
        for (int v = 0; v < voices_; v++) {
            y += wet_ * voice_[v].Process(x);
        }
        level_cur_ += (level_ - level_cur_) * level_smooth_;
        samples[i] = y * level_cur_;
    }
}
