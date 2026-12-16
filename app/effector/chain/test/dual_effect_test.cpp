// dual_effect_test.cpp --- 楽器 / マイクでエフェクトを差し替える DualEffect をテストする
//   ビルド(app/effector/chain/test で):
//   g++ -std=c++14 -I.. dual_effect_test.cpp -o dual_effect_test
#include "dual_effect.hpp"
#include <cstdio>

static int g_failed = 0;

static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        g_failed++;
    }
}

// 呼ばれた回数と、最後に受けた段階を覚えるだけのエフェクト
class FakeEffect : public Effect {
public:
    explicit FakeEffect(float mul) : mul_(mul) {}
    const char* Name() const override { return "fake"; }
    void Prepare(float) override { prepared++; }
    void Process(float* s, int n) override { for (int i = 0; i < n; i++) s[i] *= mul_; }
    void SetStep(ParamId p, int step) override { last_step[p] = step; }
    int prepared = 0;
    int last_step[kNumParams] = { 0, 0 };
private:
    float mul_;
};

int main()
{
    // ---- DualEffect ----
    {
        FakeEffect inst(2.0f), mic(3.0f);
        DualEffect d(inst, mic);
        float x[2] = { 1.0f, 1.0f };
        d.Process(x, 2);
        check(x[0] == 2.0f, "最初は楽器のエフェクトを使う");

        d.UseMic(true);
        x[0] = 1.0f;
        d.Process(x, 1);
        check(x[0] == 3.0f, "マイクにするとマイクのエフェクトを使う");

        d.SetStep(kParamSpecific, 4);
        d.SetStep(kParamLevel, 2);
        check(inst.last_step[kParamSpecific] == 4 && mic.last_step[kParamSpecific] == 4 &&
              inst.last_step[kParamLevel] == 2 && mic.last_step[kParamLevel] == 2,
              "ボタンの段階は両方に送る");

        d.Prepare(48000.0f);
        check(inst.prepared == 1 && mic.prepared == 1, "Prepare は両方に 1 回ずつ");

        FakeEffect same(1.5f);
        DualEffect r(same, same);
        r.Prepare(48000.0f);
        r.SetStep(kParamLevel, 5);
        check(same.prepared == 1, "同じエフェクト(Reverb)なら Prepare は 1 回だけ");
    }

    std::printf("%s\n", g_failed == 0 ? "ALL PASS" : "SOME FAILED");
    return g_failed == 0 ? 0 : 1;
}
