// fuzz.hpp - ファズ
//
// 音を大きくして、-1.0 ～ +1.0 からはみ出した部分を切り落とす。
// 波の頭が平らに削られて、歪んだ音になる。
#pragma once
#include "effect.hpp"

class Fuzz : public Effect
{
public:
    const char* Name() const override { return "Fuzz"; }

    void Prepare(float) override {}

    void Process(float* samples, int count) override
    {
        for (int i = 0; i < count; ++i)
        {
            float x = samples[i] * gain_; // 大きくして
            if (x > 1.0f)                 // はみ出した分を切り落とす
                x = 1.0f;
            if (x < -1.0f)
                x = -1.0f;
            samples[i] = x * level_; // 最後に音量を下げる
        }
    }

    // 5段階の設定(effect.hpp の約束)
    void SetParamStep(int step) override   // BTN2: GAIN(設計書 8.1 の表)
    {
        static const float kGainTable[5] = { 1.0f, 2.0f, 4.0f, 8.0f, 12.0f };
        if (step < 1) { step = 1; }
        if (step > 5) { step = 5; }
        gain_ = kGainTable[step - 1];
    }
    void SetLevelStep(int step) override   // BTN3: LEVEL(全エフェクト共通の表)
    {
        level_ = LevelFromStep(step);
    }

private:
    float gain_ = 20.0f;                          // 歪みの強さ
    float level_ = LevelFromStep(kLevelStepInit); // 出力の音量(起動時は 1 段階目)
};
