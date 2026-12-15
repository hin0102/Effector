// vocoder.hpp - ボコーダー(声の「しゃべり方」で、別の音をしゃべらせる)
//
// しくみ:声を 16 本の帯域に分けて、帯域ごとの大きさを追いかける。
// Pi の中で作った「元になる音(キャリア)」も同じ 16 本に分け、声の大きさどおりに鳴らす。
// 楽器がなくても、しゃべるだけでロボット声になる。
//
// BTN2(固有の設定)でキャリアを選ぶ:
//   1: 低いロボット(A2 = 110Hz の 1 音)   2: 短調の和音(A2・C3・E3)
//   3: 和音(C3・E3・G3、最初はこれ)       4: 高い和音(C4・E4・G4)   5: ささやき(ノイズだけ)
#pragma once
#include "effect.hpp"
#include <stdint.h>

class Vocoder : public Effect
{
public:
    static const int kBands = 16;
    static const int kMaxNotes = 3;

    const char* Name() const override { return "Vocoder"; }
    void Prepare(float sample_rate) override;
    void Process(float* samples, int count) override;
    void SetStep(ParamId param, int step) override;

    void SetCarrier(int step);   // 上の 1〜5
    void SetLevel(int step) { level_ = LevelFromStep(step); }

private:
    struct Biquad {
        float b0 = 0, b2 = 0, a1 = 0, a2 = 0;   // バンドパス(b1 = 0)
        float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        float Process(float x)
        {
            const float y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x;
            y2 = y1; y1 = (y > -1e-20f && y < 1e-20f) ? 0.0f : y;
            return y;
        }
    };

    float Carrier();   // キャリアを 1 サンプル作る

    float sample_rate_ = 48000.0f;
    int   step_ = kStepInit[kParamSpecific];   // 選んでいるキャリア(Prepare でも保つ)
    Biquad mod_[kBands][2];     // 声を分ける(2 段重ねで、となりの帯域にもれにくくする)
    Biquad car_[kBands][2];     // キャリアを分ける
    float  env_[kBands] = {};   // 帯域ごとの声の大きさ
    float  band_gain_[kBands] = {};   // 帯域ごとの補正(高い帯域ほど少し持ち上げる)
    float  env_attack_ = 0.0f, env_release_ = 0.0f;

    // キャリア:のこぎり波(PolyBLEP で、折り返しのにごりをおさえる)+ ノイズ
    int      notes_ = 1;
    float    phase_[kMaxNotes] = {};
    float    inc_[kMaxNotes] = {};
    float    noise_mix_ = 0.08f;
    uint32_t rng_ = 22222u;

    float level_ = 0.30f, level_cur_ = 0.30f, level_smooth_ = 0.0f;
};
