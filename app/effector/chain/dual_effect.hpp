// dual_effect.hpp - 楽器モードとマイクモードで中身を差し替える、エフェクトの「枠」
//
// EffectChain には DualEffect を 3 つ入れる。スロットの番号・ボタン・LED は
// 今までと同じで、モードによって中で動くエフェクトだけが変わる。
//   スロット 0: Fuzz    / Harmony
//   スロット 1: AutoWah / Vocoder
//   スロット 2: Reverb  / Reverb(同じものを両方で使う)
#pragma once

#include "../effects/effect.hpp"

class DualEffect : public Effect
{
public:
    DualEffect(Effect& instrument, Effect& mic) : inst_(instrument), mic_(mic) {}

    const char* Name() const override { return Current().Name(); }

    void Prepare(float sample_rate) override
    {
        inst_.Prepare(sample_rate);
        if (&mic_ != &inst_) mic_.Prepare(sample_rate);
    }

    void Process(float* samples, int count) override { Current().Process(samples, count); }

    // ボタンの設定は両方に送る(切り替えたあとも、同じ段階から始まる)
    void SetStep(ParamId param, int step) override
    {
        inst_.SetStep(param, step);
        if (&mic_ != &inst_) mic_.SetStep(param, step);
    }

    void UseMic(bool mic) { use_mic_ = mic; }
    bool UsingMic() const { return use_mic_; }

private:
    Effect& Current() const { return use_mic_ ? mic_ : inst_; }

    Effect& inst_;
    Effect& mic_;
    bool    use_mic_ = false;
};
