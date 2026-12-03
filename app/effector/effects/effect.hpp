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

// ---- 5段階で変える設定の種類(controls の BTN2 / BTN3 に対応) ----
enum ParamId {
    kParamSpecific = 0,   // BTN2: エフェクト固有の設定(Fuzz = GAIN、AutoWah = Q、Reverb = 残響の強さ)
    kParamLevel,          // BTN3: 音量
    kNumParams            // 設定の種類の数(= 2)
};

// 段階の範囲(設計書 8.1 の「段階」)
const int kStepMin = 1;
const int kStepMax = 5;

// 起動時の段階: 固有の設定は真ん中(3)、音量は一番小さい 1 から上げていく
const int kStepInit[kNumParams] = { 3, 1 };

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
    // param で「どの設定か」、step で段階(kStepMin ～ kStepMax)を受け取る。
    // 中身が空なので、対応していないエフェクトは何もしない(上書きは任意)
    virtual void SetStep(ParamId param, int step) { (void)param; (void)step; }
};

// ---- 音量(LEVEL)の5段階: 全エフェクト共通 ----
// 起動時は一番小さい 1 段階目(30%)から始め、ボタンを押すたびに大きくする。
// 1 段階ごとに約 1.35 倍。人の耳には、同じくらいずつ大きくなったように聞こえる。
inline float LevelFromStep(int step)
{
    static const float kLevelSteps[5] = { 0.30f, 0.41f, 0.55f, 0.74f, 1.00f };
    if (step < kStepMin) { step = kStepMin; }
    if (step > kStepMax) { step = kStepMax; }
    return kLevelSteps[step - kStepMin];
}