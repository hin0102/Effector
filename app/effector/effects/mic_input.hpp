// mic_input.hpp - マイクモードの入り口(ローカット + ノイズゲート)
//
// マイクモードでは、いつも最初にかける(ボタンで OFF にはしない)。
//   ローカット : 100Hz より下を切る。こもり・吹かれ・台の振動を減らす
//   ノイズゲート: しゃべっていない間の、会場のざわつきやサーという音を消す
//                ※ ハウリングは大きな音なので、ゲートでは止まらない(リミッターとヘッドホンで防ぐ)
#pragma once
#include "effect.hpp"

class MicInput : public Effect
{
public:
    const char* Name() const override { return "MicInput"; }
    void Prepare(float sample_rate) override;
    void Process(float* samples, int count) override;

    // ゲートが開く大きさ(dBFS、実効値)。閉じるのはこれより 6dB 小さくなったとき
    // 会場のざわつきより少し上にする。初期値は -45
    void SetThresholdDb(float db);

    // 確認用
    float GateGain() const { return gain_; }
    bool  GateOpen() const { return open_; }

private:
    // ---- ローカット(2 次のバターワース、100Hz) ----
    float b0_ = 1, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0;
    float x1_ = 0, x2_ = 0, y1_ = 0, y2_ = 0;

    // ---- ゲート ----
    // 大きさは「2 乗の平均」で比べる(ノイズのとがった山で開かないように)
    float open_ms_     = 3.16e-5f;  // -45 dBFS(実効値)の 2 乗
    float close_ms_    = 7.94e-6f;  // -51 dBFS(実効値)の 2 乗
    float ms_          = 0.0f;      // 音の大きさ(2 乗の平均。約 10 ミリ秒でならす)
    float ms_coef_     = 0.0f;
    float gain_        = 0.0f;      // 今かけている倍率(0〜1)
    float gain_open_   = 0.0f;      // 開くときの速さ(約 2 ミリ秒)
    float gain_close_  = 0.0f;      // 閉じるときの速さ(約 80 ミリ秒)
    int   hold_        = 0;         // 小さくなってから閉じるまで待つ残りサンプル数
    int   hold_len_    = 0;         // 待つ長さ(約 120 ミリ秒。言葉の切れ目で切らないため)
    bool  open_        = false;
};
