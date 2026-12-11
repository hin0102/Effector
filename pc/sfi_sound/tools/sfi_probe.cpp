// sfi_probe.cpp --- 通信だけを確かめる試作ツール(詳細設計書 その 1 の 7 章)
//
//   sfi_probe --list              使えるポートを表示する
//   sfi_probe COM5 10 out.wav     COM5 につなぎ、10 秒受けて out.wav に保存する
//
// 1 秒ごとに、受けた AUDIO の数・抜け・CRC エラー・Pi の overflow・エフェクタの状態を表示する。
#include "receiver.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// 受けた音をすべてためる(受信スレッドから呼ばれる)
class Collector : public IAudioSink {
public:
    void OnAudio(const float* s, size_t n) override
    {
        std::lock_guard<std::mutex> lk(mu_);
        data_.insert(data_.end(), s, s + n);
    }
    std::vector<float> Take()
    {
        std::lock_guard<std::mutex> lk(mu_);
        return data_;
    }
private:
    std::mutex mu_;
    std::vector<float> data_;
};

static void Put16(FILE* f, uint16_t v) { std::fputc(v & 0xFF, f); std::fputc(v >> 8, f); }
static void Put32(FILE* f, uint32_t v) { Put16(f, v & 0xFFFF); Put16(f, v >> 16); }

// 48kHz・16bit・モノラルの WAV を書く
static bool WriteWav(const char* path, const std::vector<float>& s)
{
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    const uint32_t bytes = (uint32_t)s.size() * 2;
    std::fwrite("RIFF", 1, 4, f); Put32(f, 36 + bytes); std::fwrite("WAVE", 1, 4, f);
    std::fwrite("fmt ", 1, 4, f); Put32(f, 16); Put16(f, 1); Put16(f, 1);
    Put32(f, 48000); Put32(f, 48000 * 2); Put16(f, 2); Put16(f, 16);
    std::fwrite("data", 1, 4, f); Put32(f, bytes);
    for (float x : s) {
        float c = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
        Put16(f, (uint16_t)(int16_t)(c * 32767.0f));
    }
    return std::fclose(f) == 0;
}

static const char* StateText(ConnState s)
{
    switch (s) {
    case ConnState::kConnected: return "受信中";
    case ConnState::kStalled:   return "途切れた(START を送り直しています)";
    default:                    return "切断(つなぎ直しを待っています)";
    }
}

static std::string StatusText(const sfi::Status& st)
{
    static const char* kModes[] = { "Bypass", "Effect", "Measure", "Error" };
    static const char* kNames[] = { "FUZZ", "WAH", "REVERB" };
    std::string t = st.mode < 4 ? kModes[st.mode] : "?";
    t += " [";
    for (int e = 0; e < 3; e++) {
        if (e) t += " ";
        t += kNames[e];
        t += (st.enabled & (1 << e)) ? ":ON" : ":off";
        if (st.selected == e) t += "*";
    }
    t += "]";
    return t;
}

int main(int argc, char** argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);   // 日本語の表示が化けないように
#endif
    if (argc >= 2 && std::strcmp(argv[1], "--list") == 0) {
        auto ports = SerialPort::List();
        if (ports.empty()) {
            std::printf("ポートが見つかりません\n");
#ifdef _WIN32
            std::printf("・ケーブルが PC に挿さっているか、デバイスマネージャの「ポート(COM と LPT)」に出ているか確かめてください\n");
#else
            std::printf("・ケーブルが挿さっていれば、Linux では /dev/ttyUSB0 として出るはずです(dmesg で ftdi_sio を確かめてください)\n");
            std::FILE* f = std::fopen("/proc/version", "r");
            char ver[512] = {};
            if (f) { if (!std::fgets(ver, sizeof ver, f)) ver[0] = 0; std::fclose(f); }
            if (std::strstr(ver, "microsoft") || std::strstr(ver, "Microsoft")) {
                std::printf("・WSL では、Windows に挿した USB は、そのままでは Linux から見えません。\n"
                            "  Windows 側で usbipd-win を使って WSL につなぐか、Windows 用にビルドした sfi_probe.exe を使ってください\n");
            }
#endif
        }
        for (const auto& p : ports) {
            std::printf("%-16s %s%s\n", p.name.c_str(), p.device.c_str(), p.is_ftdi ? "  (FTDI)" : "");
        }
        return 0;
    }
    if (argc < 4) {
        std::printf("usage: sfi_probe PORT SECONDS OUT.wav\n       sfi_probe --list\n");
        return 2;
    }
    const std::string port = argv[1];
    const int seconds = std::atoi(argv[2]);
    const char* out_path = argv[3];

    Receiver rx;
    Collector col;
    rx.SetSink(&col);
    if (!rx.Start(port)) {
        std::printf("つなげません: %s\n", rx.LastError().c_str());
        return 1;
    }
    std::printf("%s につなぎました。%d 秒受けます\n", port.c_str(), seconds);

    uint64_t prev_audio = 0;
    for (int t = 1; t <= seconds; t++) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        const ReceiverStats s = rx.Stats();
        sfi::Status st;
        const std::string state = rx.GetStatus(&st) ? StatusText(st) : "(状態はまだ来ていない)";
        std::printf("%3ds  %-6s AUDIO %4llu/秒  抜け %llu  CRC %u  見出し %u  Pi overflow %u  %s%s\n",
                    t, StateText(rx.State()),
                    (unsigned long long)(s.audio_packets - prev_audio),
                    (unsigned long long)s.lost_packets, s.crc_errors, s.bad_headers, s.pi_overflow,
                    state.c_str(), s.old_firmware ? "  ※エフェクタのプログラムが古い" : "");
        std::fflush(stdout);
        prev_audio = s.audio_packets;
        if (rx.State() == ConnState::kDisconnected && !rx.LastError().empty()) {
            std::printf("      %s\n", rx.LastError().c_str());
        }
    }
    rx.Stop();
    rx.SetSink(nullptr);

    const std::vector<float> data = col.Take();
    const ReceiverStats s = rx.Stats();
    const double total = (double)(s.audio_packets + s.lost_packets);
    std::printf("合計: AUDIO %llu、抜け %llu (%.3f%%)、CRC %u、%.2f 秒分\n",
                (unsigned long long)s.audio_packets, (unsigned long long)s.lost_packets,
                total > 0 ? 100.0 * (double)s.lost_packets / total : 0.0,
                s.crc_errors, data.size() / 48000.0);
    if (!WriteWav(out_path, data)) {
        std::printf("%s に保存できませんでした\n", out_path);
        return 1;
    }
    std::printf("%s に保存しました\n", out_path);
    return 0;
}
