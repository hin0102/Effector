// sfi_fakepi.cpp --- 開発用:Pi の代わりに、擬似端末へ Link のパケットを送る(Linux・macOS のみ)
//
//   sfi_fakepi [秒]      擬似端末を作って名前を表示し、指定の秒数だけ動く(既定 30 秒)
//   → 別の端末で  sfi_probe <表示された名前> 10 out.wav
//
// エフェクタと同じ Link を使い、128 サンプルを 2.67 ミリ秒ごとに積む。
// 書ける量は 3Mbps(1 ミリ秒に 300 バイト)と送信の箱 2048 バイトでおさえる。
// 音は 220Hz と 330Hz の和音。2 秒ごとにエフェクタの状態(ON のエフェクト)を変える。
#include "link/link.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <thread>
#include <unistd.h>

using Clock = std::chrono::steady_clock;

class PtyPort : public ILinkPort {
public:
    explicit PtyPort(int fd) : fd_(fd), budget_(0.0), last_(Clock::now()) {}

    unsigned AvailableForWrite() override
    {
        const auto now = Clock::now();
        budget_ += std::chrono::duration<double, std::milli>(now - last_).count() * 300.0;
        last_ = now;
        if (budget_ > 2048.0) budget_ = 2048.0;   // Circle の送信の箱と同じ大きさ
        return (unsigned)budget_;
    }
    int Write(const uint8_t* data, unsigned len) override
    {
        const ssize_t n = ::write(fd_, data, len);
        if (n > 0) budget_ -= (double)n;
        return n < 0 ? 0 : (int)n;
    }
    int Read(uint8_t* data, unsigned len) override
    {
        const ssize_t n = ::read(fd_, data, len);
        return n < 0 ? 0 : (int)n;
    }

private:
    int fd_;
    double budget_;
    Clock::time_point last_;
};

int main(int argc, char** argv)
{
    const int seconds = argc > 1 ? std::atoi(argv[1]) : 30;
    const int fd = posix_openpt(O_RDWR | O_NOCTTY);
    if (fd < 0 || grantpt(fd) != 0 || unlockpt(fd) != 0) {
        std::perror("posix_openpt");
        return 1;
    }
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    std::printf("%s\n", ptsname(fd));
    std::fflush(stdout);

    PtyPort port(fd);
    Link link;
    link.Init(&port);

    const auto t0 = Clock::now();
    const auto block = std::chrono::microseconds(2667);   // 128 / 48000 秒
    auto next = t0;
    uint64_t n = 0;
    bool was_streaming = false;
    while (Clock::now() - t0 < std::chrono::seconds(seconds)) {
        const auto now = Clock::now();
        const uint32_t ms = (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(now - t0).count();
        if (now >= next) {
            float buf[sfi::kAudioSamples];
            for (unsigned i = 0; i < sfi::kAudioSamples; i++, n++) {
                const double t = (double)n / 48000.0;
                buf[i] = (float)(0.3 * std::sin(2 * M_PI * 220 * t) + 0.2 * std::sin(2 * M_PI * 330 * t));
            }
            link.PushAudio(buf);
            next += block;

            sfi::Status s = {};
            s.mode = 1;
            s.selected = (uint8_t)((ms / 2000) % 3);
            s.enabled = (uint8_t)((ms / 2000) % 8);
            for (int i = 0; i < 6; i++) s.steps[i] = (i % 2 == 0) ? 3 : 1;
            link.SetState(s);
        }
        link.Pump(ms);
        if (link.IsStreaming() != was_streaming) {
            was_streaming = link.IsStreaming();
            std::fprintf(stderr, "[fakepi] %s\n", was_streaming ? "START を受けた" : "STOP を受けた");
        }
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    std::fprintf(stderr, "[fakepi] overflow %u\n", link.OverflowCount());
    close(fd);
    return 0;
}
