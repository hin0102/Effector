// sfi_protocol_test.cpp --- パケットの決まりを PC で確かめる(詳細設計書 その 1 の P-01〜P-11)
//
// g++ -std=c++17 -Wall -I.. sfi_protocol_test.cpp ../sfi_protocol.cpp -o sfi_protocol_test
#include "sfi_protocol.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace sfi;

static int g_failed = 0;

static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) g_failed++;
}

// パケットを 1 バイトずつ渡し、true になった回数を数える
static int FeedAll(Parser& p, const uint8_t* data, unsigned len)
{
    int got = 0;
    for (unsigned i = 0; i < len; i++) {
        if (p.Feed(data[i])) got++;
    }
    return got;
}

static unsigned MakeAudio(uint8_t* out, uint8_t seq, uint8_t fill_base)
{
    uint8_t payload[kAudioPayload];
    for (unsigned i = 0; i < kAudioPayload; i++) payload[i] = (uint8_t)(fill_base + i);
    return BuildPacket(out, kMaxPacket, kTypeAudio, seq, payload, kAudioPayload);
}

int main()
{
    // P-01
    const uint8_t digits[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    check(Crc16(digits, 9) == 0x29B1, "P-01 Crc16(\"123456789\") = 0x29B1");

    // P-02
    {
        uint8_t pk[kMaxPacket];
        const unsigned n = MakeAudio(pk, 7, 0);
        Parser p;
        bool last = false;
        int early = 0;
        for (unsigned i = 0; i < n; i++) {
            bool r = p.Feed(pk[i]);
            if (i + 1 < n && r) early++;
            if (i + 1 == n) last = r;
        }
        bool same = last && p.Type() == kTypeAudio && p.Seq() == 7 && p.Length() == kAudioPayload;
        for (unsigned i = 0; same && i < kAudioPayload; i++) same = p.Payload()[i] == (uint8_t)i;
        check(n == 264 && early == 0 && same, "P-02 AUDIO を 1 バイトずつ読める");
    }

    // P-03
    {
        Status s = {};
        s.version = kVersion; s.mode = 1; s.selected = 2; s.enabled = 5;
        for (int i = 0; i < 6; i++) s.steps[i] = (uint8_t)(i + 1);
        s.streaming = 1; s.overflow = 0x12345678;
        uint8_t pl[kStatusPayload], pk[kMaxPacket];
        EncodeStatus(s, pl);
        const unsigned n = BuildPacket(pk, sizeof pk, kTypeStatus, 3, pl, sizeof pl);
        Parser p;
        Status d = {};
        bool ok = FeedAll(p, pk, n) == 1 && DecodeStatus(p.Payload(), p.Length(), &d);
        ok = ok && d.version == s.version && d.mode == s.mode && d.selected == s.selected
                && d.enabled == s.enabled && d.streaming == s.streaming && d.overflow == s.overflow
                && std::memcmp(d.steps, s.steps, 6) == 0;
        check(ok, "P-03 STATUS の全部の項目が元と同じ");
        check(!DecodeStatus(pl, 15, &d), "P-03b DecodeStatus は長さ 15 で false");
    }

    // P-04
    {
        const uint8_t types[] = { kTypeStart, kTypeStop, kTypeReqStatus };
        bool ok = true;
        for (uint8_t t : types) {
            uint8_t pk[16];
            const unsigned n = BuildPacket(pk, sizeof pk, t, 0, nullptr, 0);
            Parser p;
            ok = ok && n == 8 && FeedAll(p, pk, n) == 1 && p.Type() == t && p.Length() == 0;
        }
        check(ok, "P-04 START・STOP・REQ_STATUS(中身 0 バイト)");
    }

    // P-05
    {
        std::vector<uint8_t> v;
        for (int i = 0; i < 100; i++) v.push_back((i % 7 == 0) ? 0xA5 : (uint8_t)(i * 37));
        uint8_t pk[kMaxPacket];
        const unsigned n = MakeAudio(pk, 1, 10);
        v.insert(v.end(), pk, pk + n);
        Parser p;
        check(FeedAll(p, v.data(), (unsigned)v.size()) == 1 && p.Seq() == 1, "P-05 前にゴミがあっても読める");
    }

    // P-06
    {
        uint8_t a[kMaxPacket], b[kMaxPacket];
        const unsigned na = MakeAudio(a, 1, 0);
        const unsigned nb = MakeAudio(b, 2, 0);
        a[100] ^= 0x01;
        Parser p;
        const int r1 = FeedAll(p, a, na);
        const uint32_t errs = p.CrcErrors();
        const int r2 = FeedAll(p, b, nb);
        check(r1 == 0 && errs == 1 && r2 == 1 && p.Seq() == 2, "P-06 壊れたパケットは捨て、次は読める");
    }

    // P-07
    {
        uint8_t a[kMaxPacket], b[kMaxPacket];
        const unsigned na = MakeAudio(a, 1, 0);
        const unsigned nb = MakeAudio(b, 2, 0);
        a[4] = 300 & 0xFF; a[5] = 300 >> 8;
        Parser p;
        const int r1 = FeedAll(p, a, na);
        const int r2 = FeedAll(p, b, nb);
        check(r1 == 0 && p.BadHeaders() == 1 && r2 == 1 && p.Seq() == 2, "P-07 長さが違えば捨て、次は読める");
    }

    // P-08
    {
        uint8_t payload[kAudioPayload] = {};
        for (unsigned i = 0; i + 1 < kAudioPayload; i += 2) { payload[i] = 0xA5; payload[i + 1] = 0x5A; }
        uint8_t pk[kMaxPacket];
        const unsigned n = BuildPacket(pk, sizeof pk, kTypeAudio, 9, payload, sizeof payload);
        Parser p;
        check(FeedAll(p, pk, n) == 1 && std::memcmp(p.Payload(), payload, sizeof payload) == 0,
              "P-08 中身に A5 5A があっても読める");
    }

    // P-09
    {
        float in[kAudioSamples] = {};
        const float vals[] = { 0.0f, 1.0f, -1.0f, 1.5f, -1.5f, 0.5f };
        const int want[]   = { 0, 32767, -32767, 32767, -32768, 16384 };
        for (int i = 0; i < 6; i++) in[i] = vals[i];
        uint8_t out[kAudioPayload];
        EncodeAudio(in, out);
        bool ok = true;
        for (int i = 0; i < 6; i++) {
            const int16_t v = (int16_t)(uint16_t)(out[i * 2] | (out[i * 2 + 1] << 8));
            if (v != want[i]) { ok = false; std::printf("  [%d] %d (want %d)\n", i, v, want[i]); }
        }
        check(ok, "P-09 EncodeAudio の値");
    }

    // P-10
    {
        float in[kAudioSamples], back[kAudioSamples];
        for (unsigned i = 0; i < kAudioSamples; i++) in[i] = 0.9f * (float)std::sin(i * 0.3);
        uint8_t mid[kAudioPayload];
        EncodeAudio(in, mid);
        DecodeAudio(mid, back);
        double worst = 0.0;
        for (unsigned i = 0; i < kAudioSamples; i++) worst = std::fmax(worst, std::fabs(in[i] - back[i]));
        check(worst <= 1.0 / 32768.0 + 1e-6, "P-10 Encode → Decode の差が 1/32768 以内");
    }

    // P-11
    {
        static uint8_t big[kMaxPayload + 1];
        uint8_t pk[kMaxPacket + 8];
        const bool a = BuildPacket(pk, sizeof pk, kTypeAudio, 0, big, kMaxPayload + 1) == 0;
        const bool b = BuildPacket(pk, 100, kTypeAudio, 0, big, kAudioPayload) == 0;
        check(a && b, "P-11 中身 513 バイト・置き場不足では 0");
    }

    std::printf("%s (%d failed)\n", g_failed ? "FAILED" : "ALL PASSED", g_failed);
    return g_failed ? 1 : 0;
}
