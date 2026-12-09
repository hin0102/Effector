// link.hpp --- エフェクト後の音を写して PC(SFiサウンド)へ送る
//
// 使い方(kernel のメインループ):
//   PushAudio : ヘッドホンに書いた後に 128 個を渡す。転送中だけ積む
//   SetState  : 5 ミリ秒ごと。エフェクタの状態が変わったら STATUS を送る
//   Pump      : 毎回。PC からの指示を読み、積んだ分を送れるだけ送る(待たない)
//
// PC から START が来るまでは何も送らない。PC をつながなければ今までと同じ動きになる。
#pragma once
#include <stdint.h>
#include "link_port.hpp"
#include "sfi_protocol.hpp"

class Link {
public:
    Link();

    void Init(ILinkPort* port);                 // 起動時に 1 回
    void PushAudio(const float* block);         // 128 個。転送中だけ積む
    void SetState(const sfi::Status& state);    // version・streaming・overflow 以外を使う
    void Pump(uint32_t now_ms);                 // メインループで毎回

    bool     IsStreaming() const   { return streaming_; }
    uint32_t OverflowCount() const { return overflow_; }

private:
    bool PushPacket(uint8_t type, uint8_t* seq,
                    const uint8_t* payload, unsigned len);  // 全部入るときだけ積む
    void QueueStatus(uint32_t now_ms);   // 積めたら last_status_ms_ = now_ms
    void HandleCommand(uint8_t type);
    void ReceiveCommands();
    void SendFromRing();
    unsigned Used() const { return (head_ - tail_) & kRingMask; }

    static const unsigned kRingSize = 16384;   // 2 のべき乗
    static const unsigned kRingMask = kRingSize - 1;
    static const uint32_t kStatusIntervalMs = 500;

    ILinkPort*  port_;
    uint8_t     ring_[kRingSize];
    unsigned    head_;          // 次に積む位置
    unsigned    tail_;          // 次に送る位置
    sfi::Parser parser_;
    sfi::Status state_;
    bool        streaming_;
    bool        status_pending_;   // STATUS を積みたいが、まだ積めていない
    uint8_t     audio_seq_;
    uint8_t     status_seq_;
    uint32_t    overflow_;
    uint32_t    last_status_ms_;
#ifdef LINK_TEST_TONE
    unsigned    tone_phase_;       // 1kHz の試験音の位相(0〜47)
#endif
};
