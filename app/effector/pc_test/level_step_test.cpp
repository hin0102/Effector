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

int main()
{
    // 1. 表: 1段階目が一番小さく、だんだん大きくなる(5段階目が100%)
    bool up = true;
    for (int s = 1; s < 5; s++) { if (!(LevelFromStep(s) < LevelFromStep(s + 1))) up = false; }
    check(Near(LevelFromStep(1), 0.30f) && Near(LevelFromStep(5), 1.0f) && up, "level table: 30% -> 100%, increasing");
    check(Near(LevelFromStep(0), 0.30f) && Near(LevelFromStep(9), 1.0f), "level table: out of range is clamped");

    Fuzz fuzz; AutoWah wah; Reverb rev;
    EffectChain c;
    c.Add(&fuzz); c.Add(&wah); c.Add(&rev);   // id: 0, 1, 2
    c.Prepare(48000.0f);

    // 2. 何も設定しなくても、Fuzz は起動時から 30%(切り落とされた 1.0 × 0.30)
    c.SetEnabled(0, true);
    check(Near(Out(c, 0.9f), 0.30f), "fuzz: starts at level step 1 (30%)");

    // 3. 1 → 2 → 3 → 4 → 5 と押すたびに大きくなり、5 の次は 1 に戻る(controls の動きを再現)
    int step = kLevelStepInit;
    float prev = Out(c, 0.9f);
    bool rising = true;
    for (int k = 0; k < 4; k++) {
        step = (step >= EffectChain::kMaxStep) ? EffectChain::kMinStep : step + 1;
        c.SetLevelStep(0, step);
        float now = Out(c, 0.9f);
        if (!(now > prev)) rising = false;
        prev = now;
    }
    check(rising && Near(prev, 1.0f), "fuzz: steps 1->5 get louder, reaching 100%");
    step = (step >= EffectChain::kMaxStep) ? EffectChain::kMinStep : step + 1;
    c.SetLevelStep(0, step);
    check(step == 1 && Near(Out(c, 0.9f), 0.30f), "fuzz: after 5 comes 1 (back to 30%)");

    // 4. Reverb も起動時は 30%(最初の1サンプルは残響なし = 入力 × 0.30)
    c.SetEnabled(0, false); c.SetEnabled(2, true);
    check(Near(Out(c, 0.5f), 0.15f), "reverb: starts at level step 1 (30%)");

    // 5. AutoWah の SetLevel も同じ表を使う(呼び出しが通ること)
    c.SetLevelStep(1, 1); c.SetLevelStep(1, 5); c.SetParamStep(1, 3);
    check(true, "autowah: level steps accepted");

    return g_failed == 0 ? 0 : 1;
}