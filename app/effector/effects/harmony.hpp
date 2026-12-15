// harmony.hpp - ハーモニー(自分の声に、決まった音程の声を重ねる)
//
// BTN2(固有の設定)で重ねる音程を選ぶ:
//   1: 3 度上(+4 半音)   2: 5 度上(+7 半音)   3: 3 度上 + 5 度上(和音、最初はこれ)
//   4: 1 オクターブ下   5: 1 オクターブ上
#pragma once
#include "effect.hpp"
#include "pitch_shifter.hpp"

class Harmony : public Effect
{
public:
    const char* Name() const override { return "Harmony"; }
    void Prepare(float sample_rate) override;
    void Process(float* samples, int count) override;
    void SetStep(ParamId param, int step) override;

    void SetInterval(int step);   // 上の 1〜5
    void SetLevel(int step) { level_ = LevelFromStep(step); }

private:
    PitchShifter voice_[2];
    int   step_   = kStepInit[kParamSpecific];   // 選んでいる音程(Prepare でも保つ)
    int   voices_ = 1;         // 重ねる声の数(1 か 2)
    float wet_    = 0.7f;      // 重ねる声の大きさ(元の声は 1.0)
    float level_  = 0.30f;     // 出力の音量(目標)
    float level_cur_ = 0.30f;
    float level_smooth_ = 0.0f;
};
