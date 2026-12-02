// effect.hpp - エフェクトの約束事
//
// すべてのエフェクトは、このクラスを受け継いで作る。
//
// 音の表し方:
//   - 1 個のサンプルは float で、範囲は -1.0 ～ +1.0
//   - モノラル (1 チャンネル)
//   - 128 個くらいをまとめて Process() に渡す
//
// Process() の中でやってはいけないこと:
//   - 時間のかかる処理
//   - new や delete
//   - printf などの表示
#pragma once

class Effect
{
public:
    virtual ~Effect() = default;

    // エフェクトの名前を返す
    virtual const char* Name() const = 0;

    // 使い始める前に 1 回だけ呼ばれる。サンプリング周波数 (例: 48000) が渡される
    virtual void Prepare(float sample_rate) = 0;

    // 音の処理。samples[0] ～ samples[count - 1] を書き換える
    virtual void Process(float* samples, int count) = 0;

    // ---- 5段階の設定(controls から effect_chain 経由で呼ばれる) ----
    // step は 1 ～ 5(設計書 8.1 の「段階」)。
    // 中身が空なので、対応していないエフェクトは何もしない(上書きは任意)
    virtual void SetParamStep(int step) { (void)step; }  // BTN2: エフェクト固有の設定
    virtual void SetLevelStep(int step) { (void)step; }  // BTN3: 音量
};

// ---- 音量(LEVEL)の5段階: 全エフェクト共通 ----
// 起動時は一番小さい 1 段階目(30%)から始め、ボタンを押すたびに大きくする。
// 1 段階ごとに約 1.35 倍。人の耳には、同じくらいずつ大きくなったように聞こえる。
const int kLevelStepInit = 1;   // 起動時の音量の段階

inline float LevelFromStep(int step)
{
    static const float kLevelSteps[5] = { 0.30f, 0.41f, 0.55f, 0.74f, 1.00f };
    if (step < 1) { step = 1; }
    if (step > 5) { step = 5; }
    return kLevelSteps[step - 1];
}