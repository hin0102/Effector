#pragma once
#include "effect.hpp"
#include <cmath>

class Compressor : public Effect
{
public:
    const char* Name() const override { return "Compressor"; }

    void Prepare(float sample_rate) override {

        attack_coeff_ = std::exp(-1.0f / (attack_time_ * 0.001f * sample_rate));
        release_coeff_ = std::exp(-1.0f / (release_time_ * 0.001f * sample_rate));
        gain_db_ = 0.0f;
        env_ = 0.0f;
    }

    void Process(float* samples, int count) override {

        for (int i = 0; i < count; ++i)
        {
            float x = samples[i];
            float level = std::fabs(x);
            if (level < 1e-6f) level = 1e-6f; // ゼロ除算を避けるための小さな値
            if (level > env_)
            {
            env_ = level;
            }
            else
            {
            env_ = release_coeff_ * env_ + (1.0f - release_coeff_) * level;
        }
            if (env_ < 1e-6f) env_ = 1e-6f; // ゼロ除算を避けるための小さな値
            float x_db = 20.0f * std::log10(env_ + 1e-6f); // 音量をデシベルに変換
            float target_db;
            if (x_db > threshold_db_) {
                float gain_reduction_db = (x_db - threshold_db_) * (1.0f - 1.0f / ratio_);
                target_db = makeup_db_ - gain_reduction_db;
            } else {
                target_db = makeup_db_;
            }
            float coeff = (target_db < gain_db_) ? attack_coeff_ : release_coeff_;
               gain_db_ = coeff * gain_db_ + (1.0f - coeff) * target_db;
            float gain_linear = std::pow(10.0f, gain_db_ / 20.0f);
            samples[i] *= gain_linear; // 音量を調整
        }
    }
    
        
private:

    float threshold_db_ = -20.0f;
    float ratio_ = 4.0f;
    float attack_time_ = 10.0f;
    float release_time_ = 150.0f;
    float makeup_db_ = 0.3f;
    float attack_coeff_ = 0.0f;
    float release_coeff_ = 0.0f;
    float gain_db_= 0.0f;
    float env_= 0.0f;
};