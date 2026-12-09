// receiver.cpp --- Receiver の中身(詳細設計書 その 1 の 6 章)
#include "receiver.hpp"
#include <algorithm>
#include <chrono>

Receiver::Receiver()
    : quit_(false), state_(ConnState::kDisconnected),
      have_seq_(false), last_seq_(0), last_rx_ms_(0), last_start_ms_(0),
      ring_(kRingSize, 0.0f), written_(0),
      status_(), have_status_(false), sink_(nullptr)
{
}

Receiver::~Receiver()
{
    Stop();
}

int64_t Receiver::NowMs()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

bool Receiver::Start(const std::string& port_name)
{
    Stop();
    if (!port_.Open(port_name)) {
        std::lock_guard<std::mutex> lk(mu_);
        last_error_ = port_.LastError();
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(mu_);
        last_error_.clear();
    }
    port_name_ = port_name;
    parser_.Reset();
    have_seq_ = false;
    quit_ = false;
    state_ = ConnState::kStalled;            // 最初のパケットが来るまで
    last_rx_ms_ = last_start_ms_ = NowMs();
    SendCommand(sfi::kTypeStart);
    thread_ = std::thread(&Receiver::ThreadMain, this);
    return true;
}

void Receiver::Stop()
{
    if (thread_.joinable()) {
        SendCommand(sfi::kTypeStop);
        quit_ = true;
        thread_.join();                       // スレッドが最後に STOP を書いてから終わる
    }
    port_.Close();
    state_ = ConnState::kDisconnected;
}

std::string Receiver::LastError() const
{
    std::lock_guard<std::mutex> lk(mu_);
    return last_error_;
}

void Receiver::ThreadMain()
{
    uint8_t buf[4096];
    while (!quit_) {
        if (!port_.IsOpen() && !Reopen()) continue;
        FlushCommands();                         // 積まれた指示を port_.Write で送る
        const int n = port_.Read(buf, sizeof buf);   // 最大 50 ミリ秒待つ
        const int64_t now = NowMs();
        if (n < 0) {                             // ケーブルが抜けた など
            {
                std::lock_guard<std::mutex> lk(mu_);
                last_error_ = port_.LastError();
            }
            port_.Close();
            state_ = ConnState::kDisconnected;
            continue;                            // 次の回から開き直しを試す
        }
        ProcessBytes(buf, (size_t)n, now);
        if (now - last_rx_ms_ > 1000) {          // 1 秒なにも来ない
            state_ = ConnState::kStalled;
            if (now - last_start_ms_ > 1000) {   // 1 秒ごとに START を送り直す
                SendCommand(sfi::kTypeStart);
                last_start_ms_ = now;
            }
        }
    }
    FlushCommands();                             // Stop で積んだ STOP を送る
}

bool Receiver::Reopen()
{
    for (int i = 0; i < 20 && !quit_; i++) {     // 1 秒待つ(終わりの合図にはすぐ気づく)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    if (quit_ || !port_.Open(port_name_)) return false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        last_error_.clear();
    }
    parser_.Reset();
    have_seq_ = false;                           // Pi が入れ直されていれば連番は 0 から
    state_ = ConnState::kStalled;
    last_rx_ms_ = last_start_ms_ = NowMs();
    {
        std::lock_guard<std::mutex> lk(cmd_mu_);
        cmd_queue_.clear();                      // 切れる前の指示は捨てる
    }
    SendCommand(sfi::kTypeStart);
    return true;
}

void Receiver::ProcessBytes(const uint8_t* data, size_t len, int64_t now_ms)
{
    for (size_t i = 0; i < len; i++) {
        if (parser_.Feed(data[i])) {
            OnPacket(now_ms);
        }
    }
    std::lock_guard<std::mutex> lk(mu_);
    stats_.crc_errors = parser_.CrcErrors();
    stats_.bad_headers = parser_.BadHeaders();
}

void Receiver::OnPacket(int64_t now_ms)
{
    last_rx_ms_ = now_ms;
    switch (parser_.Type()) {
    case sfi::kTypeAudio: {
        const uint8_t seq = parser_.Seq();
        uint64_t lost = 0;
        if (have_seq_) {
            lost = (uint8_t)(seq - last_seq_ - 1);   // とびを 256 で割った余り
        }
        have_seq_ = true;
        last_seq_ = seq;

        static const float kSilence[sfi::kAudioSamples] = {};
        for (uint64_t k = 0; k < lost; k++) {        // 抜けた分は無音で埋めて、時間をそろえる
            PutAudio(kSilence, sfi::kAudioSamples);
        }
        float s[sfi::kAudioSamples];
        sfi::DecodeAudio(parser_.Payload(), s);
        PutAudio(s, sfi::kAudioSamples);

        std::lock_guard<std::mutex> lk(mu_);
        stats_.lost_packets += lost;
        stats_.audio_packets++;
        state_ = ConnState::kConnected;
        break;
    }
    case sfi::kTypeStatus: {
        sfi::Status st;
        if (sfi::DecodeStatus(parser_.Payload(), parser_.Length(), &st)) {
            std::lock_guard<std::mutex> lk(mu_);
            status_ = st;
            have_status_ = true;
            stats_.pi_overflow = st.overflow;
            stats_.old_firmware = st.version != sfi::kVersion;
        }
        break;
    }
    default:
        break;                                       // PC → Pi の種類が返ってくることはない
    }
}

void Receiver::PutAudio(const float* s, size_t n)
{
    uint64_t w = written_.load(std::memory_order_relaxed);
    for (size_t i = 0; i < n; i++) {
        ring_[(size_t)((w + i) & (kRingSize - 1))] = s[i];
    }
    written_.store(w + n, std::memory_order_release);   // 写し終えてから増やす

    IAudioSink* sink;
    {
        std::lock_guard<std::mutex> lk(mu_);
        sink = sink_;
    }
    if (sink) sink->OnAudio(s, n);
}

size_t Receiver::ReadLatest(float* out, size_t count) const
{
    count = std::min(count, kMaxRead);
    const uint64_t w = written_.load(std::memory_order_acquire);
    const size_t n = (size_t)std::min<uint64_t>(count, w);
    const size_t pad = count - n;                     // まだ足りない分は前を無音にする
    for (size_t i = 0; i < pad; i++) out[i] = 0.0f;
    const uint64_t start = w - n;
    for (size_t i = 0; i < n; i++) {
        out[pad + i] = ring_[(size_t)((start + i) & (kRingSize - 1))];
    }
    return count;
}

bool Receiver::GetStatus(sfi::Status* out) const
{
    std::lock_guard<std::mutex> lk(mu_);
    if (!have_status_) return false;
    *out = status_;
    return true;
}

ReceiverStats Receiver::Stats() const
{
    std::lock_guard<std::mutex> lk(mu_);
    return stats_;
}

void Receiver::SetSink(IAudioSink* sink)
{
    std::lock_guard<std::mutex> lk(mu_);
    sink_ = sink;
}

void Receiver::RequestStatus()
{
    SendCommand(sfi::kTypeReqStatus);
}

void Receiver::SendCommand(uint8_t type)
{
    uint8_t pk[16];
    const unsigned n = sfi::BuildPacket(pk, sizeof pk, type, 0, nullptr, 0);
    std::lock_guard<std::mutex> lk(cmd_mu_);
    cmd_queue_.insert(cmd_queue_.end(), pk, pk + n);
}

void Receiver::FlushCommands()
{
    std::vector<uint8_t> q;
    {
        std::lock_guard<std::mutex> lk(cmd_mu_);
        q.swap(cmd_queue_);
    }
    if (!q.empty() && port_.IsOpen()) {
        port_.Write(q.data(), q.size());
    }
}
