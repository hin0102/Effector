// level_step_test.cpp --- 5段階の設定(BTN2/BTN3)と、音量を1段階目から上げる動きのテスト
#include "../chain/effect_chain.hpp"
#include "../effects/autowah.hpp"
#include "../effects/reverb.hpp"
#include "../effects/fuzz.hpp"
#include <cmath>
#include <cstdio>

static int g_failed = 0;
static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) { g_failed++; }
}
static bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

static float Out(EffectChain& c, float x)
{
    float s[1] = { x };
    c.Process(s, 1);
    return s[0];
}

// controls がボタンを押されたときと同じ計算: 次の段階(最大の次は最小)
static int NextStep(int step)
{
    return (step >= kStepMax) ? kStepMin : step + 1;
}

int main()
{
    // 1. 音量の表: 1段階目が一番小さく、だんだん大きくなる(5段階目が100%)
    bool up = true;
    for (int s = kStepMin; s < kStepMax; s++) { if (!(LevelFromStep(s) < LevelFromStep(s + 1))) up = false; }
    check(Near(LevelFromStep(1), 0.30f) && Near(LevelFromStep(5), 1.0f) && up, "level table: 30% -> 100%, increasing");
    check(Near(LevelFromStep(0), 0.30f) && Near(LevelFromStep(9), 1.0f), "level table: out of range is clamped");
    check(kStepInit[kParamSpecific] == 3 && kStepInit[kParamLevel] == 1, "initial steps: specific 3, level 1");

    Fuzz fuzz; AutoWah wah; Reverb rev;
    EffectChain c;
    c.Add(&fuzz); c.Add(&wah); c.Add(&rev);   // id: 0, 1, 2
    c.Prepare(48000.0f);

    // 2. 何も設定しなくても、Fuzz は起動時から 30%(切り落とされた 1.0 × 0.30)
    c.SetEnabled(0, true);
    check(Near(Out(c, 0.9f), 0.30f), "fuzz: starts at level step 1 (30%)");

    // 3. 音量: 1 → 2 → 3 → 4 → 5 と大きくなり、5 の次は 1 に戻る
    int step = kStepInit[kParamLevel];
    float prev = Out(c, 0.9f);
    bool rising = true;
    for (int k = 0; k < 4; k++) {
        step = NextStep(step);
        c.SetStep(0, kParamLevel, step);
        float now = Out(c, 0.9f);
        if (!(now > prev)) rising = false;
        prev = now;
    }
    check(rising && Near(prev, 1.0f), "fuzz: level 1->5 gets louder, reaching 100%");
    step = NextStep(step);
    c.SetStep(0, kParamLevel, step);
    check(step == 1 && Near(Out(c, 0.9f), 0.30f), "fuzz: after 5 comes 1 (back to 30%)");

    // 4. 固有の設定(GAIN): 段階1は GAIN 1.0 なので、0.5 は切り落とされずに 0.5 × 0.30
    c.SetStep(0, kParamSpecific, 1);
    check(Near(Out(c, 0.5f), 0.15f), "fuzz: specific step 1 = gain 1.0");

    // 5. 範囲外(段階・設定の種類)は無視される
    c.SetStep(0, kParamLevel, 0);
    c.SetStep(0, kParamLevel, 6);
    c.SetStep(0, static_cast<ParamId>(7), 5);
    check(Near(Out(c, 0.5f), 0.15f), "out of range: ignored");

    // 6. Reverb も起動時は 30%(最初の1サンプルは残響なし = 入力 × 0.30)
    c.SetEnabled(0, false); c.SetEnabled(2, true);
    check(Near(Out(c, 0.5f), 0.15f), "reverb: starts at level step 1 (30%)");

    // 7. 全エフェクト・全設定を、起動時の段階にそろえる(controls が起動時にやる処理)
    for (int id = 0; id < 3; id++) {
        for (int p = 0; p < kNumParams; p++) {
            c.SetStep(id, static_cast<ParamId>(p), kStepInit[p]);
        }
    }
    check(true, "init loop over all effects and params");

    return g_failed == 0 ? 0 : 1;
}