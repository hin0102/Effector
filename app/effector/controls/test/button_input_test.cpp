// button_input_test.cpp --- 偽のボタン操作で、アクションの生成をテストする
#include "button_input.hpp"
#include <cstdio>

static int g_failed = 0;
static uint32_t g_now = 0;   // テスト用の時刻(ミリ秒)

static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        g_failed++;
    }
}

// 4個のボタンを (b1, b2, b3, b4) の状態にして、30ミリ秒そのまま保つ。
// そのあいだに生まれたアクションを out に集め、その数を返す
static int Hold(ButtonInput& in, bool b1, bool b2, bool b3, bool b4,
                ButtonAction out[], int max)
{
    const bool raw[kNumButtons] = { b1, b2, b3, b4 };
    int n = 0;
    for (int k = 0; k < 3; k++) {          // 0, 10, 20 ミリ秒後に読む
        in.Update(raw, g_now);
        ButtonAction a;
        while ((a = in.Next()) != kNone) {
            if (n < max) {
                out[n] = a;
            }
            n++;
        }
        g_now += 10;
    }
    return n;
}

// 集めたアクションが、期待した並びと同じか
static bool Same(const ButtonAction got[], int n, const ButtonAction want[], int m)
{
    if (n != m) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (got[i] != want[i]) {
            return false;
        }
    }
    return true;
}

int main()
{
    ButtonAction got[16];
    int n = 0;

    // 1. 何も押さなければ、何も起きない
    {
        ButtonInput in;
        n = Hold(in, false, false, false, false, got, 16);
        check(n == 0, "no input: no action");
    }

    // 2. BTN1: 押しただけでは何も起きず、離したときに1回
    {
        ButtonInput in;
        n = Hold(in, true, false, false, false, got, 16);
        check(n == 0 && in.Pressed(kBtn1), "BTN1 press: nothing yet");
        n = Hold(in, false, false, false, false, got, 16);
        const ButtonAction want[] = { kSelectNext };
        check(Same(got, n, want, 1), "BTN1 release: SelectNext");
    }

    // 3. BTN2 と BTN3
    {
        ButtonInput in;
        int total = 0;
        ButtonAction all[4];
        Hold(in, false, true, false, false, got, 16);
        n = Hold(in, false, false, false, false, got, 16);
        if (n == 1) { all[total++] = got[0]; }
        Hold(in, false, false, true, false, got, 16);
        n = Hold(in, false, false, false, false, got, 16);
        if (n == 1) { all[total++] = got[0]; }
        const ButtonAction want[] = { kParamNext, kLevelNext };
        check(Same(all, total, want, 2), "BTN2 / BTN3: ParamNext, LevelNext");
    }

    // 4. BTN4 だけを押して離すと、ON/OFF切り替え
    {
        ButtonInput in;
        Hold(in, false, false, false, true, got, 16);
        n = Hold(in, false, false, false, false, got, 16);
        const ButtonAction want[] = { kToggleOnOff };
        check(Same(got, n, want, 1), "BTN4 alone: ToggleOnOff");
    }

    // 5. BTN4を押しながらBTN1を押して離す → 測定の切り替えだけ(OP-09、OP-11、BR-02)
    {
        ButtonInput in;
        int total = 0;
        ButtonAction all[8];
        Hold(in, false, false, false, true, got, 16);              // BTN4 押す
        Hold(in, true,  false, false, true, got, 16);              // BTN1 も押す
        n = Hold(in, false, false, false, true, got, 16);          // BTN1 離す
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        n = Hold(in, false, false, false, false, got, 16);         // BTN4 離す
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        const ButtonAction want[] = { kMeasureToggle };
        check(Same(all, total, want, 1), "BTN4 + BTN1: MeasureToggle only");
    }

    // 6. BTN4 + BTN1 で、BTN4 を先に離しても、測定の切り替えだけ
    {
        ButtonInput in;
        int total = 0;
        ButtonAction all[8];
        Hold(in, false, false, false, true, got, 16);              // BTN4 押す
        Hold(in, true,  false, false, true, got, 16);              // BTN1 も押す
        n = Hold(in, true, false, false, false, got, 16);          // BTN4 を先に離す
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        n = Hold(in, false, false, false, false, got, 16);         // BTN1 離す
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        const ButtonAction want[] = { kMeasureToggle };
        check(Same(all, total, want, 1), "BTN4 released first: MeasureToggle only");
    }

    // 7. BTN1 と BTN4 を同時に押した場合も、組み合わせとして扱う
    {
        ButtonInput in;
        Hold(in, true, false, false, true, got, 16);
        n = Hold(in, false, false, false, false, got, 16);
        const ButtonAction want[] = { kMeasureToggle };
        check(Same(got, n, want, 1), "BTN1 + BTN4 at same time: MeasureToggle");
    }

    // 8. BTN1 を先に押してから BTN4 → 組み合わせではない(普通のBTN1とBTN4)
    {
        ButtonInput in;
        int total = 0;
        ButtonAction all[8];
        Hold(in, true, false, false, false, got, 16);              // BTN1 押す
        Hold(in, true, false, false, true, got, 16);               // BTN4 も押す
        n = Hold(in, false, false, false, true, got, 16);          // BTN1 離す
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        n = Hold(in, false, false, false, false, got, 16);         // BTN4 離す
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        const ButtonAction want[] = { kSelectNext, kToggleOnOff };
        check(Same(all, total, want, 2), "BTN1 first, then BTN4: SelectNext, ToggleOnOff");
    }

    // 9. BTN4を押しながらBTN2を押して離す → 楽器 / マイクの切り替えだけ(ON/OFF は変えない)
    {
        ButtonInput in;
        int total = 0;
        ButtonAction all[8];
        Hold(in, false, false, false, true, got, 16);
        Hold(in, false, true, false, true, got, 16);
        n = Hold(in, false, false, false, true, got, 16);
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        n = Hold(in, false, false, false, false, got, 16);
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        const ButtonAction want[] = { kInputToggle };
        check(Same(all, total, want, 1), "BTN4 + BTN2: InputToggle only");
    }

    // 9-2. BTN2 を先に押してから BTN4 → 組み合わせではない(普通のBTN2とBTN4)
    {
        ButtonInput in;
        int total = 0;
        ButtonAction all[8];
        Hold(in, false, true, false, false, got, 16);
        Hold(in, false, true, false, true, got, 16);
        n = Hold(in, false, false, false, true, got, 16);
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        n = Hold(in, false, false, false, false, got, 16);
        for (int i = 0; i < n && total < 8; i++) { all[total++] = got[i]; }
        const ButtonAction want[] = { kParamNext, kToggleOnOff };
        check(Same(all, total, want, 2), "BTN2 first, then BTN4: ParamNext, ToggleOnOff");
    }

    // 10. 組み合わせのあと、次に BTN4 だけを押せば、また ON/OFF が切り替わる
    {
        ButtonInput in;
        Hold(in, false, false, false, true, got, 16);
        Hold(in, true,  false, false, true, got, 16);
        Hold(in, false, false, false, true, got, 16);
        Hold(in, false, false, false, false, got, 16);             // ここまで組み合わせ
        Hold(in, false, false, false, true, got, 16);
        n = Hold(in, false, false, false, false, got, 16);
        const ButtonAction want[] = { kToggleOnOff };
        check(Same(got, n, want, 1), "after combo: BTN4 alone toggles again");
    }

    // 11. BTN2 と BTN3 を同時に離すと、両方のアクションが出る
    {
        ButtonInput in;
        Hold(in, false, true, true, false, got, 16);
        n = Hold(in, false, false, false, false, got, 16);
        const ButtonAction want[] = { kParamNext, kLevelNext };
        check(Same(got, n, want, 2), "BTN2 + BTN3 released together: both");
    }

    // 12. 押すときも離すときもチャタリングがあるが、BTN1 は1回だけ
    //     (4ミリ秒ごとに読む。ばたついたあと、押す・離すをそれぞれ24ミリ秒以上続ける)
    {
        ButtonInput in;
        const bool down[kNumButtons] = { true, false, false, false };
        const bool up[kNumButtons]   = { false, false, false, false };
        int total = 0;
        const bool* seq[] = { down, up, down, up,                    // 押した瞬間のばたつき
                              down, down, down, down, down, down, down,  // 押し続ける
                              up, down, up,                          // 離した瞬間のばたつき
                              up, up, up, up, up, up };              // 離し続ける
        for (int i = 0; i < 20; i++) {
            in.Update(seq[i], g_now);
            while (in.Next() != kNone) {
                total++;
            }
            g_now += 4;
        }
        check(total == 1, "bounce: BTN1 counted once");
    }

    return g_failed == 0 ? 0 : 1;
}