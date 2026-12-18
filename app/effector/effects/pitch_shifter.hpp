// pitch_shifter.hpp - 音の高さだけを変える部品(ハーモニーとオートチューンで共通に使う)
//
// しくみ:遅らせた音を、ratio 倍の速さで読み出す(速く読むと高く、遅く読むと低くなる)。
// 読む位置は書く位置に追いついたり離れたりするので、ときどき別の位置へ「つなぎ替える」。
// つなぎ替える先は、波の形がいちばん似ている位置を探して決め(相互相関)、短く重ねてつなぐ。
// こうすると、つなぎ目で波の位相がずれず、高さが正しく保たれる。
// 遅れは 20〜40 ミリ秒くらい。
#pragma once
#include <math.h>   // ベアメタル(Circle)では <cmath> が使えないので C の関数を使う
#include <stdint.h>

class PitchShifter
{
public:
    static const int kBufSize = 8192;      // 2 のべき乗(約 170 ミリ秒)
    static const int kFade    = 384;       // つなぎ替えで重ねる長さ(8 ミリ秒)
    static const int kSearch  = 576;       // 似た位置を探す幅(±12 ミリ秒。声の周期 83Hz まで)
    static const int kSpan    = 1024;      // つなぎ替えで動かす遅れの量の目安

    void Reset()
    {
        for (int i = 0; i < kBufSize; i++) buf_[i] = 0.0f;
        n_ = 0;
        head_ = -(double)Middle();
        fading_ = false;
    }

    // ratio: 高さの倍率(2.0 で 1 オクターブ上、0.5 で 1 オクターブ下)。0.5〜2.0
    void SetRatio(float ratio)
    {
        if (ratio < 0.5f) ratio = 0.5f;
        if (ratio > 2.0f) ratio = 2.0f;
        ratio_ = ratio;
    }
    static float RatioFromSemitones(float semi) { return powf(2.0f, semi / 12.0f); }

    float Process(float x)
    {
        buf_[n_ & kMask] = x;

        const double delay = (double)n_ - head_;
        if (!fading_) {
            if (ratio_ > 1.0f && delay < MinDelay())       StartSplice(MinDelay() + kSpan);
            else if (ratio_ < 1.0f && delay > MaxDelay())  StartSplice(MaxDelay() - kSpan);
        }

        float y = Read(head_);
        if (fading_) {
            // 二乗余弦で重ねる(足すと 1)
            const float t = (float)fade_pos_ / kFade;
            const float g = 0.5f - 0.5f * cosf(3.14159265f * t);
            y = (1.0f - g) * y + g * Read(next_);
            next_ += ratio_;
            if (++fade_pos_ >= kFade) {
                head_ = next_;
                fading_ = false;
            }
        }
        head_ += ratio_;
        n_++;
        return y;
    }

private:
    static const int kMask = kBufSize - 1;

    // 速く読むとき、遅れがこれより小さくなったらつなぎ替える(重ねている間も追い越さないように)
    double MinDelay() const { return kFade * (double)ratio_ + 32.0; }
    // 遅く読むとき、遅れがこれより大きくなったらつなぎ替える
    double MaxDelay() const { return 2400.0; }
    double Middle() const { return 1400.0; }

    // 遅れが target 付近で、いまの読む位置と波の形がいちばん似ている位置へつなぎ替えを始める。
    // 軽くするため、まず 4 サンプルおきにざっと探し、見つけた所の前後 ±4 を細かく探す。
    void StartSplice(double target)
    {
        const int64_t cur = (int64_t)floor(head_);
        const int64_t center = (int64_t)n_ - (int64_t)target;
        int64_t best = center;
        float best_score = -1e30f;
        for (int off = -kSearch; off <= kSearch; off += 4) {
            Try(cur, center + off, 4, &best, &best_score);
        }
        // 細かく探すときは、ざっと探した位置(off = 0)も同じ条件(2 サンプルおき)で比べ直す。
        // 間引き方がちがう点数どうしは比べられないので、点数もここで付け直す
        const int64_t coarse = best;
        best_score = -1e30f;
        for (int off = -3; off <= 3; off++) {
            Try(cur, coarse + off, 2, &best, &best_score);
        }
        next_ = (double)best + (head_ - (double)cur);   // 小数部分をそろえる
        fade_pos_ = 0;
        fading_ = true;
    }

    // cand から始まる波と、cur から始まる波の似ている度合いを比べ、よりよければ覚える
    void Try(int64_t cur, int64_t cand, int step, int64_t* best, float* best_score) const
    {
        const int64_t d = (int64_t)n_ - cand;
        if (d < kFade + 2 || d > kBufSize - kFade - 2) return;   // 先の音がまだない・古すぎる位置は使えない
        float dot = 0.0f, energy = 1e-9f;
        for (int k = 0; k < kFade; k += step) {
            const float a = buf_[(cur + k) & kMask];
            const float b = buf_[(cand + k) & kMask];
            dot += a * b;
            energy += b * b;
        }
        const float score = dot / sqrtf(energy);
        if (score > *best_score) { *best_score = score; *best = cand; }
    }

    // 絶対位置 pos の音(間は直線でおぎなう)
    float Read(double pos) const
    {
        const int64_t i = (int64_t)floor(pos);
        const float frac = (float)(pos - (double)i);
        const float a = buf_[i & kMask];
        const float b = buf_[(i + 1) & kMask];
        return a + (b - a) * frac;
    }

    float    buf_[kBufSize] = {};
    uint64_t n_ = 0;            // 今までに書いた数
    double   head_ = -1400.0;   // 読む位置(絶対位置)
    double   next_ = 0.0;       // つなぎ替え先の読む位置
    bool     fading_ = false;
    int      fade_pos_ = 0;
    float    ratio_ = 1.0f;
};
