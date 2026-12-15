// mic_fx_file.cpp - マイク用エフェクトの試作を、WAV で聴いて確かめる道具(Pi には載せない)
//
// 使い方:  mic_fx_file 入力.wav 出力の頭
//   例:    mic_fx_file voice.wav out/voice
//   → out/voice_0_base.wav        ローカット + ゲート + リミッター だけ
//     out/voice_harmony1〜5.wav   ハーモニー(1 オクターブ下 / 3 度上 / 5 度上 / 和音 / 1 オクターブ上)
//     out/voice_vocoder1〜5.wav   ボコーダー(低いロボット / 和音 / 高い和音 / 短調 / ささやき)
//   どれも本番と同じく「MicInput → エフェクト → Limiter」の順に、128 サンプルずつ通す。
//   最後に、1 ブロック(128 サンプル)あたりの処理時間を表示する(PC での目安)。
//
// ビルド(app/effector/pc_test で):
//   g++ -std=c++14 -O2 -I. -I../effects mic_fx_file.cpp wav.cpp ../effects/mic_input.cpp
//       ../effects/harmony.cpp ../effects/vocoder.cpp -o mic_fx_file   (1 行で)
#include "wav.hpp"
#include "mic_input.hpp"
#include "limiter.hpp"
#include "harmony.hpp"
#include "vocoder.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

static const int kBlock = 128;

// 1 本のエフェクト(nullptr ならなし)を、本番と同じ並びで通す。かかった時間(秒)を返す
static double Run(const std::vector<float>& in, std::vector<float>& out, Effect* fx, float sr)
{
    MicInput mic;
    Limiter lim;
    mic.Prepare(sr);
    lim.Prepare(sr);
    if (fx) fx->Prepare(sr);
    out = in;
    double fx_time = 0.0;
    for (size_t pos = 0; pos < out.size(); pos += kBlock) {
        const int n = (int)std::min<size_t>(kBlock, out.size() - pos);
        float* p = &out[pos];
        mic.Process(p, n);
        if (fx) {
            const auto t0 = std::chrono::steady_clock::now();
            fx->Process(p, n);
            fx_time += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        }
        lim.Process(p, n);
    }
    return fx_time;
}

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::printf("usage: mic_fx_file in.wav out_prefix\n");
        return 2;
    }
    std::vector<float> in;
    int sr = 0;
    if (!ReadWav(argv[1], in, sr)) {
        std::printf("読めません: %s\n", argv[1]);
        return 1;
    }
    if (sr != 48000) std::printf("※ %d Hz のファイルです(本番は 48000 Hz)\n", sr);
    const std::string prefix = argv[2];
    const double blocks = (double)in.size() / kBlock;
    std::vector<float> out;

    Run(in, out, nullptr, (float)sr);
    WriteWav((prefix + "_0_base.wav").c_str(), out, sr);

    for (int step = 1; step <= 5; step++) {
        Harmony h;
        h.SetStep(kParamSpecific, step);
        h.SetStep(kParamLevel, 5);
        const double sec = Run(in, out, &h, (float)sr);
        const std::string name = prefix + "_harmony" + std::to_string(step) + ".wav";
        WriteWav(name.c_str(), out, sr);
        std::printf("%-44s 1 ブロック %6.1f マイクロ秒\n", name.c_str(), sec / blocks * 1e6);
    }
    for (int step = 1; step <= 5; step++) {
        Vocoder v;
        v.SetStep(kParamSpecific, step);
        v.SetStep(kParamLevel, 5);
        const double sec = Run(in, out, &v, (float)sr);
        const std::string name = prefix + "_vocoder" + std::to_string(step) + ".wav";
        WriteWav(name.c_str(), out, sr);
        std::printf("%-44s 1 ブロック %6.1f マイクロ秒\n", name.c_str(), sec / blocks * 1e6);
    }
    std::printf("(Pi の 1 ブロックの持ち時間は 2666 マイクロ秒)\n");
    return 0;
}
