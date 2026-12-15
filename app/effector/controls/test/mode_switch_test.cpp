// mode_switch_test.cpp --- 楽器 / マイクのスイッチと、エフェクトの差し替え(DualEffect)をテストする
//   ビルド(app/effector/controls/test で):
//   g++ -std=c++14 -I.. -I../../chain -I../../effects mode_switch_test.cpp -o mode_switch_test
#include "mode_switch.hpp"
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

class FakeGpio : public IGpio {
public:
    bool level = true;   // スイッチのピン(プルアップなので、何もしなければ HIGH)
    bool ReadPin(unsigned pin) override { return pin == kModeSwitchPin ? level : true; }
    void WritePin(unsigned, bool) override {}
};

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
    // ---- ModeSwitch ----
    {
        FakeGpio g;
        ModeSwitch sw(g);
        sw.Init(0);
        check(!sw.MicMode(), "つないでいない(HIGH)と楽器モードで起動");

        g.level = false;
        sw.Init(0);
        check(sw.MicMode(), "起動時に LOW ならすぐマイクモード");

        g.level = true;
        sw.Init(0);
        g.level = false;
        bool changed = false;
        uint32_t t = 0;
        for (; t <= 40; t += 5) changed |= sw.Update(t);
        check(!changed && !sw.MicMode(), "50 ミリ秒たつまでは切り替えない");
        for (; t <= 60; t += 5) changed |= sw.Update(t);
        check(changed && sw.MicMode(), "50 ミリ秒同じならマイクに切り替える");

        // チャタリング: 5 ミリ秒ごとに HIGH / LOW を繰り返しても切り替えない
        changed = false;
        for (int k = 0; k < 40; k++, t += 5) {
            g.level = (k % 2) == 0;
            changed |= sw.Update(t);
        }
        check(!changed && sw.MicMode(), "ばたつく間は切り替えない");

        g.level = true;
        int n = 0;
        for (int k = 0; k < 30; k++, t += 5) n += sw.Update(t) ? 1 : 0;
        check(n == 1 && !sw.MicMode(), "楽器に戻すと、切り替えは 1 回だけ伝わる");
    }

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
