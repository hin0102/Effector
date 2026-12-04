// debouncer_test.cpp --- 偽のボタン入力で、デバウンスをテストする
#include "debouncer.hpp"
#include <cstdio>

static int g_failed = 0;

static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        g_failed++;
    }
}

int main()
{
    // 1. 最初は「押されていない」
    {
        Debouncer d;
        check(!d.Pressed(), "start: not pressed");
    }

    // 2. 押し続けると、ちょうど20ミリ秒で確定する
    {
        Debouncer d;
        bool c0  = d.Update(true, 0);
        bool c10 = d.Update(true, 10);
        bool c19 = d.Update(true, 19);
        check(!c0 && !c10 && !c19 && !d.Pressed(), "held 19ms: not yet");
        bool c20 = d.Update(true, 20);
        check(c20 && d.Pressed(), "held 20ms: confirmed");
        bool c30 = d.Update(true, 30);
        check(!c30 && d.Pressed(), "after confirmed: no second change");
    }

    // 3. 押した瞬間のチャタリング(オン・オフがばたつく)でも、変化は1回だけ
    {
        Debouncer d;
        int changes = 0;
        const bool raw[] = { true, false, true, false, true, true, true, true };
        const uint32_t t[] = { 100, 103, 106, 109, 112, 120, 125, 132 };
        for (int i = 0; i < 8; i++) {
            if (d.Update(raw[i], t[i])) {
                changes++;
            }
        }
        check(changes == 1 && d.Pressed(), "bounce on press: one change");
    }

    // 4. 離すときも、20ミリ秒続いてから確定する
    {
        Debouncer d;
        d.Update(true, 0);
        d.Update(true, 20);                // 押下が確定
        d.Update(false, 500);
        check(d.Pressed(), "release 0ms: still pressed");
        bool c = d.Update(false, 520);
        check(c && !d.Pressed(), "release 20ms: confirmed");
    }

    // 5. 一瞬だけのノイズ(5ミリ秒)では、押したことにならない
    {
        Debouncer d;
        int changes = 0;
        if (d.Update(true, 300))  changes++;
        if (d.Update(false, 305)) changes++;
        if (d.Update(false, 330)) changes++;
        check(changes == 0 && !d.Pressed(), "5ms noise: ignored");
    }

    // 6. 読む間隔が長く、ばらばらでも動く(音声処理でループが遅れる場合)
    {
        Debouncer d;
        d.Update(true, 1000);
        bool c = d.Update(true, 1050);     // 50ミリ秒後にやっと次が読めた
        check(c && d.Pressed(), "slow loop (50ms): confirmed");
    }

    // 7. 時刻が一周して0に戻っても(約49.7日後)、正しく動く
    {
        Debouncer d;
        d.Update(true, 0xFFFFFFF0u);          // 一周する16ミリ秒前
        bool c = d.Update(true, 0x00000004u); // 一周して4ミリ秒(合計20ミリ秒)
        check(c && d.Pressed(), "time wraps around: confirmed");
    }

    return g_failed == 0 ? 0 : 1;
}