// receiver.hpp --- A-03 receiver: 受信スレッドでパケットを読み、音・状態・数に分ける
//
// 画面スレッドからは公開関数だけを使う。音は「置き場」(最新 約 2.7 秒)とシンク(録音など)へ渡す。
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "link/sfi_protocol.hpp"
#include "serial_port.hpp"

enum class ConnState { kDisconnected, kConnected, kStalled };

struct ReceiverStats {
    uint64_t audio_packets = 0;   // 受けた AUDIO の数
    uint64_t lost_packets  = 0;   // 連番のとびから数えた、抜けた AUDIO の数
    uint32_t crc_errors    = 0;   // Parser の CrcErrors
    uint32_t bad_headers   = 0;   // Parser の BadHeaders
    uint32_t pi_overflow   = 0;   // STATUS の overflow(Pi で捨てた数)
    bool     old_firmware  = false;   // STATUS の version が違う
};

class IAudioSink {            // recorder が受け継ぐ(その 2 で定める)
public:
    virtual ~IAudioSink() {}
    virtual void OnAudio(const float* samples, size_t count) = 0;  // 受信スレッドから呼ばれる
};

class Receiver {
public:
    Receiver();
    ~Receiver();                                 // 動いていれば Stop
    Receiver(const Receiver&) = delete;
    Receiver& operator=(const Receiver&) = delete;

    bool Start(const std::string& port_name);    // 開いて、スレッドを始め、START を送る
                                                 // 途中で切れたら、1 秒ごとに同じポートを開き直す
    void Stop();                                 // STOP を送り、スレッドを止め、閉じる
    ConnState State() const { return state_.load(); }
    std::string LastError() const;

    size_t ReadLatest(float* out, size_t count) const;   // 最新の count 個を写す(表示用。8192 以下)
    bool   GetStatus(sfi::Status* out) const;            // まだ一度も来ていなければ false
    ReceiverStats Stats() const;
    void   SetSink(IAudioSink* sink);                    // nullptr で外す
    void   RequestStatus();                              // REQ_STATUS を送る

    // 試験用:受信スレッドを使わずにバイト列を処理する
    void ProcessBytes(const uint8_t* data, size_t len, int64_t now_ms);

    static constexpr size_t kRingSize = 131072;      // 2 のべき乗。48kHz で約 2.7 秒
    static constexpr size_t kMaxRead  = 8192;

private:
    void ThreadMain();
    bool Reopen();                    // 切れたポートを開き直す(1 秒ごとに試す)
    void OnPacket(int64_t now_ms);
    void SendCommand(uint8_t type);   // 送る箱に積む(実際に書くのは受信スレッド)
    void FlushCommands();
    void PutAudio(const float* s, size_t n);
    static int64_t NowMs();

    SerialPort              port_;
    std::string             port_name_;
    std::thread             thread_;
    std::atomic<bool>       quit_;
    std::atomic<ConnState>  state_;

    sfi::Parser             parser_;
    bool                    have_seq_;
    uint8_t                 last_seq_;
    int64_t                 last_rx_ms_;
    int64_t                 last_start_ms_;

    std::vector<float>      ring_;
    std::atomic<uint64_t>   written_;

    mutable std::mutex      mu_;          // stats_、status_、have_status_、sink_、last_error_ を守る
    ReceiverStats           stats_;
    sfi::Status             status_;
    bool                    have_status_;
    IAudioSink*             sink_;
    std::string             last_error_;

    std::mutex              cmd_mu_;      // 送る箱
    std::vector<uint8_t>    cmd_queue_;
};
