// sfi_protocol.cpp --- CRC、パケットの組み立て、音の変換、Parser
#include "sfi_protocol.hpp"

namespace sfi {

int ExpectedLength(uint8_t type)
{
    switch (type) {
    case kTypeAudio:     return (int)kAudioPayload;
    case kTypeStatus:    return (int)kStatusPayload;
    case kTypeStart:
    case kTypeStop:
    case kTypeReqStatus: return 0;
    default:             return -1;
    }
}

uint16_t Crc16(const uint8_t* data, unsigned len, uint16_t crc)
{
    for (unsigned i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

unsigned BuildPacket(uint8_t* out, unsigned out_size,
                     uint8_t type, uint8_t seq,
                     const uint8_t* payload, unsigned len)
{
    if (len > kMaxPayload) return 0;
    const unsigned total = kHeaderSize + len + kCrcSize;
    if (out == 0 || out_size < total) return 0;

    out[0] = kSync0;
    out[1] = kSync1;
    out[2] = type;
    out[3] = seq;
    out[4] = (uint8_t)(len & 0xFF);
    out[5] = (uint8_t)(len >> 8);
    for (unsigned i = 0; i < len; i++) {
        out[kHeaderSize + i] = payload[i];
    }
    const uint16_t crc = Crc16(&out[2], 4 + len);
    out[kHeaderSize + len]     = (uint8_t)(crc & 0xFF);
    out[kHeaderSize + len + 1] = (uint8_t)(crc >> 8);
    return total;
}

void EncodeAudio(const float* in, uint8_t out[kAudioPayload])
{
    for (unsigned i = 0; i < kAudioSamples; i++) {
        const float x = in[i];
        int v = 0;                               // NaN は無音にする
        if (x == x) {
            float f = x * 32767.0f;
            if (f > 32767.0f)  f = 32767.0f;     // 大きすぎる値を先に切る(int に入れるため)
            if (f < -32768.0f) f = -32768.0f;
            v = (int)(f >= 0.0f ? f + 0.5f : f - 0.5f);   // 四捨五入
            if (v > 32767)  v = 32767;
            if (v < -32768) v = -32768;
        }
        const uint16_t u = (uint16_t)(int16_t)v;
        out[i * 2]     = (uint8_t)(u & 0xFF);
        out[i * 2 + 1] = (uint8_t)(u >> 8);
    }
}

void DecodeAudio(const uint8_t in[kAudioPayload], float* out)
{
    for (unsigned i = 0; i < kAudioSamples; i++) {
        const int16_t v = (int16_t)(uint16_t)(in[i * 2] | (in[i * 2 + 1] << 8));
        out[i] = (v <= -32767) ? -1.0f : (float)v / 32767.0f;   // Encode と同じ 32767 で割る
    }
}

void EncodeStatus(const Status& s, uint8_t out[kStatusPayload])
{
    out[0] = s.version;
    out[1] = s.mode;
    out[2] = s.selected;
    out[3] = s.enabled;
    for (int i = 0; i < 6; i++) out[4 + i] = s.steps[i];
    out[10] = s.streaming;
    out[11] = (uint8_t)(s.overflow & 0xFF);
    out[12] = (uint8_t)((s.overflow >> 8) & 0xFF);
    out[13] = (uint8_t)((s.overflow >> 16) & 0xFF);
    out[14] = (uint8_t)((s.overflow >> 24) & 0xFF);
    out[15] = 0;   // 予備
}

bool DecodeStatus(const uint8_t* in, unsigned len, Status* out)
{
    if (in == 0 || out == 0 || len != kStatusPayload) return false;
    out->version  = in[0];
    out->mode     = in[1];
    out->selected = in[2];
    out->enabled  = in[3];
    for (int i = 0; i < 6; i++) out->steps[i] = in[4 + i];
    out->streaming = in[10];
    out->overflow  = (uint32_t)in[11] | ((uint32_t)in[12] << 8)
                   | ((uint32_t)in[13] << 16) | ((uint32_t)in[14] << 24);
    return true;
}

Parser::Parser() : crc_errors_(0), bad_headers_(0)
{
    Reset();
}

void Parser::Reset()
{
    state_ = kWaitSync0;
    head_pos_ = 0;
    length_ = 0;
    payload_pos_ = 0;
    crc_pos_ = 0;
}

bool Parser::Feed(uint8_t byte)
{
    switch (state_) {
    case kWaitSync0:
        if (byte == kSync0) state_ = kWaitSync1;
        return false;

    case kWaitSync1:
        if (byte == kSync1)      { state_ = kReadHeader; head_pos_ = 0; }
        else if (byte != kSync0) { state_ = kWaitSync0; }   // A5 A5 5A にも合わせる
        return false;

    case kReadHeader:
        head_[head_pos_++] = byte;
        if (head_pos_ < 4) return false;
        {
            const unsigned len = head_[2] | ((unsigned)head_[3] << 8);
            const int expected = ExpectedLength(head_[0]);
            if (expected < 0 || (unsigned)expected != len) {
                bad_headers_++;
                Reset();             // 次の同期を探す
                return false;
            }
            length_ = len;
            payload_pos_ = 0;
            crc_pos_ = 0;
            state_ = (len > 0) ? kReadPayload : kReadCrc;
        }
        return false;

    case kReadPayload:
        payload_[payload_pos_++] = byte;
        if (payload_pos_ >= length_) state_ = kReadCrc;
        return false;

    case kReadCrc:
        crc_[crc_pos_++] = byte;
        if (crc_pos_ < 2) return false;
        {
            uint16_t crc = Crc16(head_, 4);
            crc = Crc16(payload_, length_, crc);
            const uint16_t got = (uint16_t)(crc_[0] | (crc_[1] << 8));
            state_ = kWaitSync0;
            if (crc != got) {
                crc_errors_++;
                return false;
            }
            return true;
        }
    }
    return false;
}

}  // namespace sfi
