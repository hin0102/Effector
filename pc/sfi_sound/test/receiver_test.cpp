// receiver_test.cpp --- Receiver を受信スレッドなしで確かめる(詳細設計書 その 1 の R-01〜R-05)
#include "receiver.hpp"
#include <cmath>
#include <cstdio>
#include <vector>

static int g_failed = 0;

static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) g_failed++;
}

// 連番 seq の AUDIO を作る。中身は seq から決まる音
static std::vector<uint8_t> Audio(uint8_t seq, std::vector<float>* samples = nullptr)
{
    float s[sfi::kAudioSamples];
    for (unsigned i = 0; i < sfi::kAudioSamples; i++) s[i] = 0.5f * std::sin(0.01f * (seq * 128 + i));
    uint8_t pl[sfi::kAudioPayload], pk[sfi::kMaxPacket];
    sfi::EncodeAudio(s, pl);
    const unsigned n = sfi::BuildPacket(pk, sizeof pk, sfi::kTypeAudio, seq, pl, sizeof pl);
    if (samples) {
        float back[sfi::kAudioSamples];
        sfi::DecodeAudio(pl, back);
        samples->insert(samples->end(), back, back + sfi::kAudioSamples);
    }
    return std::vector<uint8_t>(pk, pk + n);
}

class CountSink : public IAudioSink {
public:
    size_t total = 0;
    void OnAudio(const float*, size_t n) override { total += n; }
};

int main()
{
    // R-01
    {
        Receiver rx;
        std::vector<float> want;
        for (int i = 0; i < 10; i++) { auto p = Audio((uint8_t)i, &want); rx.ProcessBytes(p.data(), p.size(), i); }
        std::vector<float> got(1280);
        rx.ReadLatest(got.data(), got.size());
        const ReceiverStats s = rx.Stats();
        check(s.audio_packets == 10 && s.lost_packets == 0 && got == want && rx.State() == ConnState::kConnected,
              "R-01 連番 0〜9 を受け、ReadLatest が元の音と同じ");
    }

    // R-02
    {
        Receiver rx;
        std::vector<float> a, b;
        const uint8_t seqs[] = { 0, 1, 4, 5 };
        for (uint8_t q : seqs) { auto p = Audio(q, q < 2 ? &a : &b); rx.ProcessBytes(p.data(), p.size(), 0); }
        std::vector<float> want = a;
        want.insert(want.end(), 256, 0.0f);
        want.insert(want.end(), b.begin(), b.end());
        std::vector<float> got(6 * 128);
        rx.ReadLatest(got.data(), got.size());
        check(rx.Stats().lost_packets == 2 && got == want, "R-02 2 と 3 が抜けると lost 2、256 個の無音で埋まる");
    }

    // R-03
    {
        Receiver rx;
        const uint8_t seqs[] = { 254, 255, 0, 1 };
        for (uint8_t q : seqs) { auto p = Audio(q); rx.ProcessBytes(p.data(), p.size(), 0); }
        check(rx.Stats().lost_packets == 0 && rx.Stats().audio_packets == 4, "R-03 連番の折り返しは抜けにしない");
    }

    // R-04
    {
        Receiver rx;
        sfi::Status st = {};
        check(!rx.GetStatus(&st), "R-04a STATUS が来る前は false");
        sfi::Status s = {};
        s.version = sfi::kVersion; s.mode = 1; s.selected = 1; s.enabled = 6;
        for (int i = 0; i < 6; i++) s.steps[i] = (uint8_t)(5 - i % 5);
        s.streaming = 1; s.overflow = 42;
        uint8_t pl[sfi::kStatusPayload], pk[sfi::kMaxPacket];
        sfi::EncodeStatus(s, pl);
        const unsigned n = sfi::BuildPacket(pk, sizeof pk, sfi::kTypeStatus, 0, pl, sizeof pl);
        rx.ProcessBytes(pk, n, 0);
        const bool ok = rx.GetStatus(&st) && st.mode == 1 && st.selected == 1 && st.enabled == 6
                     && st.steps[0] == s.steps[0] && st.steps[5] == s.steps[5] && st.overflow == 42;
        check(ok && rx.Stats().pi_overflow == 42 && !rx.Stats().old_firmware, "R-04 STATUS の中身と pi_overflow");
    }

    // R-05
    {
        Receiver rx;
        CountSink sink;
        rx.SetSink(&sink);
        for (int i = 0; i < 5; i++) { auto p = Audio((uint8_t)i); rx.ProcessBytes(p.data(), p.size(), 0); }
        rx.SetSink(nullptr);
        check(sink.total == 640, "R-05 シンクに合計 640 個");
    }

    // R-06(追加):壊れたバイトが混ざっても数えて続ける
    {
        Receiver rx;
        auto p1 = Audio(0), p2 = Audio(1);
        p1[50] ^= 0xFF;
        rx.ProcessBytes(p1.data(), p1.size(), 0);
        rx.ProcessBytes(p2.data(), p2.size(), 0);
        const ReceiverStats s = rx.Stats();
        check(s.crc_errors == 1 && s.audio_packets == 1, "R-06 CRC エラーを数え、次のパケットは受ける");
    }

    std::printf("%s (%d failed)\n", g_failed ? "FAILED" : "ALL PASSED", g_failed);
    return g_failed ? 1 : 0;
}
