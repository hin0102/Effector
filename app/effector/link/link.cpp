// link.cpp --- Link の中身(詳細設計書 その 1 の 3 章)
#include "link.hpp"
#ifdef LINK_TEST_TONE
#include <math.h>
#endif

Link::Link() : port_(0)
{
    Init(0);
}

void Link::Init(ILinkPort* port)
{
    port_ = port;
    head_ = tail_ = 0;
    parser_.Reset();
    streaming_ = false;
    status_pending_ = false;
    audio_seq_ = 0;
    status_seq_ = 0;
    overflow_ = 0;
    last_status_ms_ = 0;

    // Bypass、選択なし、全部 OFF、段階は 3 と 1(kStepInit と同じ)
    state_.version = sfi::kVersion;
    state_.mode = 0;
    state_.selected = 0xFF;
    state_.enabled = 0;
    for (int i = 0; i < 6; i++) state_.steps[i] = (i % 2 == 0) ? 3 : 1;
    state_.streaming = 0;
    state_.overflow = 0;
#ifdef LINK_TEST_TONE
    tone_phase_ = 0;
#endif
}

void Link::PushAudio(const float* block)
{
    if (!streaming_) return;                 // PC がつながっていなければ何もしない
    uint8_t payload[sfi::kAudioPayload];
#ifdef LINK_TEST_TONE
    float tone[sfi::kAudioSamples];
    for (unsigned i = 0; i < sfi::kAudioSamples; i++) {
        tone[i] = 0.5f * (float)sin(2.0 * 3.14159265358979 * tone_phase_ / 48.0);
        tone_phase_ = (tone_phase_ + 1) % 48;
    }
    (void)block;
    sfi::EncodeAudio(tone, payload);
#else
    sfi::EncodeAudio(block, payload);
#endif
    if (!PushPacket(sfi::kTypeAudio, &audio_seq_, payload, sizeof payload)) {
        overflow_++;                         // 入らなければ捨てる(連番は進めない)
    }
}

void Link::SetState(const sfi::Status& s)
{
    bool changed = s.mode != state_.mode || s.selected != state_.selected
                || s.enabled != state_.enabled;
    for (int i = 0; i < 6; i++) {
        if (s.steps[i] != state_.steps[i]) changed = true;
    }
    if (!changed) return;

    state_.mode = s.mode;
    state_.selected = s.selected;
    state_.enabled = s.enabled;
    for (int i = 0; i < 6; i++) state_.steps[i] = s.steps[i];
    status_pending_ = true;
}

void Link::Pump(uint32_t now_ms)
{
    if (port_ == 0) return;
    ReceiveCommands();                       // (1) PC からの指示
    if (streaming_ && now_ms - last_status_ms_ >= kStatusIntervalMs) {
        status_pending_ = true;              // (2) 0.5 秒ごとの STATUS
    }
    if (status_pending_) {
        QueueStatus(now_ms);                 // 積めたら status_pending_ を false に
    }
    SendFromRing();                          // (3) 送れるだけ送る
}

void Link::ReceiveCommands()
{
    uint8_t buf[64];
    const int n = port_->Read(buf, sizeof buf);
    for (int i = 0; i < n; i++) {
        if (parser_.Feed(buf[i])) {
            HandleCommand(parser_.Type());
        }
    }
}

void Link::HandleCommand(uint8_t type)
{
    switch (type) {
    case sfi::kTypeStart:
        streaming_ = true;
        status_pending_ = true;
        break;
    case sfi::kTypeStop:
        streaming_ = false;                  // 箱に残った分は送り切る
        break;
    case sfi::kTypeReqStatus:
        status_pending_ = true;
        break;
    default:
        break;                               // Pi → PC の種類が来ても無視する
    }
}

void Link::QueueStatus(uint32_t now_ms)
{
    state_.version = sfi::kVersion;
    state_.streaming = streaming_ ? 1 : 0;
    state_.overflow = overflow_;
    uint8_t payload[sfi::kStatusPayload];
    sfi::EncodeStatus(state_, payload);
    if (PushPacket(sfi::kTypeStatus, &status_seq_, payload, sizeof payload)) {
        status_pending_ = false;
        last_status_ms_ = now_ms;
    }
}

bool Link::PushPacket(uint8_t type, uint8_t* seq, const uint8_t* payload, unsigned len)
{
    uint8_t packet[sfi::kMaxPacket];
    const unsigned total = sfi::BuildPacket(packet, sizeof packet, type, *seq, payload, len);
    if (total == 0) return false;
    if (kRingSize - 1 - Used() < total) return false;   // 半分だけ積むことはしない

    for (unsigned i = 0; i < total; i++) {
        ring_[head_] = packet[i];
        head_ = (head_ + 1) & kRingMask;
    }
    (*seq)++;
    return true;
}

void Link::SendFromRing()
{
    unsigned n = Used();
    const unsigned to_end = kRingSize - tail_;   // 折り返す分は次の Pump で送る
    if (n > to_end) n = to_end;
    const unsigned room = port_->AvailableForWrite();
    if (n > room) n = room;
    if (n == 0) return;

    const int written = port_->Write(&ring_[tail_], n);
    if (written > 0) {
        tail_ = (tail_ + (unsigned)written) & kRingMask;
    }
}
