// link_test.cpp --- 偽のシリアル(FakePort)で Link を確かめる(詳細設計書 その 1 の L-01〜L-09)
//
// g++ -std=c++17 -Wall -I.. link_test.cpp ../link.cpp ../sfi_protocol.cpp -o link_test
#include "link.hpp"
#include <cstdio>
#include <deque>
#include <vector>

static int g_failed = 0;

static void check(bool ok, const char* name)
{
    std::printf("%s : %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) g_failed++;
}

// 偽のシリアル: 書かれたバイトを覚え、渡したいバイトを Read で返す
class FakePort : public ILinkPort {
public:
    unsigned room = 2048;                 // AvailableForWrite が返す数
    std::vector<uint8_t> written;
    std::deque<uint8_t>  incoming;

    unsigned AvailableForWrite() override { return room; }
    int Write(const uint8_t* data, unsigned len) override
    {
        if (len > room) len = room;
        written.insert(written.end(), data, data + len);
        return (int)len;
    }
    int Read(uint8_t* data, unsigned len) override
    {
        unsigned n = 0;
        while (n < len && !incoming.empty()) { data[n++] = incoming.front(); incoming.pop_front(); }
        return (int)n;
    }
    void Send(uint8_t type)
    {
        uint8_t pk[16];
        const unsigned n = sfi::BuildPacket(pk, sizeof pk, type, 0, nullptr, 0);
        incoming.insert(incoming.end(), pk, pk + n);
    }
};

struct Seen {
    uint8_t type, seq;
    sfi::Status status;
};

// 書かれたバイト列をパケットに分ける。CRC エラーの数も返す
static std::vector<Seen> Parse(const std::vector<uint8_t>& bytes, uint32_t* crc_errors = nullptr)
{
    std::vector<Seen> out;
    sfi::Parser p;
    for (uint8_t b : bytes) {
        if (p.Feed(b)) {
            Seen s = { p.Type(), p.Seq(), {} };
            if (s.type == sfi::kTypeStatus) sfi::DecodeStatus(p.Payload(), p.Length(), &s.status);
            out.push_back(s);
        }
    }
    if (crc_errors) *crc_errors = p.CrcErrors() + p.BadHeaders();
    return out;
}

static int Count(const std::vector<Seen>& v, uint8_t type)
{
    int n = 0;
    for (const Seen& s : v) if (s.type == type) n++;
    return n;
}

static float g_block[sfi::kAudioSamples];

int main()
{
    // L-01
    {
        FakePort port; Link link; link.Init(&port);
        for (int i = 0; i < 100; i++) { link.PushAudio(g_block); link.Pump(i); }
        check(port.written.empty() && !link.IsStreaming(), "L-01 START が来るまで何も送らない");
    }

    // L-02
    {
        FakePort port; Link link; link.Init(&port);
        port.Send(sfi::kTypeStart);
        link.Pump(0);
        auto v = Parse(port.written);
        check(v.size() == 1 && v[0].type == sfi::kTypeStatus && v[0].status.streaming == 1,
              "L-02 START で STATUS が 1 個、streaming が 1");
    }

    // L-03
    {
        FakePort port; Link link; link.Init(&port);
        port.Send(sfi::kTypeStart); link.Pump(0);
        port.written.clear();
        for (int i = 0; i < 3; i++) link.PushAudio(g_block);
        link.Pump(1);
        auto v = Parse(port.written);
        bool ok = Count(v, sfi::kTypeAudio) == 3;
        for (int i = 0; ok && i < 3; i++) ok = v[i].seq == i;
        check(ok, "L-03 AUDIO が 3 個、連番 0・1・2");
    }

    // L-04
    {
        FakePort port; Link link; link.Init(&port);
        port.Send(sfi::kTypeStart); link.Pump(0);
        port.written.clear();
        port.room = 100;
        for (int i = 0; i < 3; i++) link.PushAudio(g_block);
        link.Pump(1);
        const bool first = port.written.size() == 100;
        for (int i = 0; i < 20; i++) link.Pump(2);
        check(first && Count(Parse(port.written), sfi::kTypeAudio) == 3,
              "L-04 1 回の Pump で 100 バイトだけ。続けると全部出る");
    }

    // L-05
    {
        FakePort port; Link link; link.Init(&port);
        port.room = 0;
        port.Send(sfi::kTypeStart); link.Pump(0);
        for (int i = 0; i < 100; i++) link.PushAudio(g_block);
        port.room = 2048;
        for (int i = 0; i < 100; i++) link.Pump(1);
        auto v = Parse(port.written);
        bool ok = Count(v, sfi::kTypeAudio) == 61 && link.OverflowCount() == 39;
        int k = 0;
        for (const Seen& s : v) if (s.type == sfi::kTypeAudio) ok = ok && s.seq == k++;
        check(ok, "L-05 61 個まで積め、39 個は捨てて overflow に数える。連番は 0〜60");
    }

    // L-06
    {
        FakePort port; Link link; link.Init(&port);
        port.Send(sfi::kTypeStart); link.Pump(0);
        port.room = 0;
        for (int i = 0; i < 5; i++) link.PushAudio(g_block);
        port.Send(sfi::kTypeStop); link.Pump(1);
        for (int i = 0; i < 5; i++) link.PushAudio(g_block);
        port.room = 2048;
        for (int i = 0; i < 20; i++) link.Pump(2 + i);
        check(!link.IsStreaming() && Count(Parse(port.written), sfi::kTypeAudio) == 5,
              "L-06 STOP の後は積まないが、積んであった分は出る");
    }

    // L-07
    {
        FakePort port; Link link; link.Init(&port);
        port.Send(sfi::kTypeStart); link.Pump(0);
        port.written.clear();
        sfi::Status s = {};
        s.mode = 1; s.selected = 0; s.enabled = 1;
        for (int i = 0; i < 6; i++) s.steps[i] = (i % 2 == 0) ? 3 : 1;
        link.SetState(s);
        link.Pump(10);
        auto v = Parse(port.written);
        check(v.size() == 1 && v[0].type == sfi::kTypeStatus && v[0].status.enabled == 1 && v[0].status.mode == 1,
              "L-07 状態が変わると次の Pump で STATUS");
        port.written.clear();
        link.SetState(s); link.Pump(20);
        check(port.written.empty(), "L-07b 同じ状態なら送らない");
    }

    // L-08
    {
        FakePort port; Link link; link.Init(&port);
        port.Send(sfi::kTypeStart); link.Pump(1000);
        port.written.clear();
        link.Pump(1499);
        const bool before = port.written.empty();
        link.Pump(1500);
        auto v = Parse(port.written);
        check(before && v.size() == 1 && v[0].type == sfi::kTypeStatus, "L-08 0.5 秒ごとに STATUS");
    }

    // L-09
    {
        FakePort port; Link link; link.Init(&port);
        port.room = 37;    // 半端な大きさで、パケットの途中で切れるようにする
        port.Send(sfi::kTypeStart);
        uint32_t t = 0;
        for (int i = 0; i < 2000; i++) {
            for (unsigned k = 0; k < sfi::kAudioSamples; k++) g_block[k] = (float)((i + k) % 200) / 200.0f - 0.5f;
            link.PushAudio(g_block);
            link.Pump(t);
            t += 3;
        }
        port.room = 2048;
        for (int i = 0; i < 200; i++) link.Pump(t);
        uint32_t errs = 99;
        auto v = Parse(port.written, &errs);
        check(errs == 0 && Count(v, sfi::kTypeAudio) > 0 && link.OverflowCount() > 0,
              "L-09 書かれたバイト列は全部 CRC エラーなしで読める(箱の折り返しも含む)");
        // 抜けがなく、連番が続いていること
        bool cont = true; int prev = -1;
        for (const Seen& s : v) if (s.type == sfi::kTypeAudio) {
            if (prev >= 0 && s.seq != (uint8_t)(prev + 1)) cont = false;
            prev = s.seq;
        }
        check(cont, "L-09b AUDIO の連番がとばない");
    }

    std::printf("%s (%d failed)\n", g_failed ? "FAILED" : "ALL PASSED", g_failed);
    return g_failed ? 1 : 0;
}
