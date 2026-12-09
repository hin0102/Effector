// sfi_protocol.hpp --- エフェクタ(Pi)と SFiサウンド(PC)のあいだのパケットの決まり
//
// Pi と PC で同じファイルを使う。Circle にも Windows にも頼らない。
// パケットの形: 同期 A5 5A | 種類 1 | 連番 1 | 長さ 2(下の桁が先) | 中身 | CRC-16 2(下の桁が先)
// CRC は「種類」から「中身」の終わりまでにかける(同期の 2 バイトは入れない)。
#pragma once
#include <stdint.h>

namespace sfi {

const uint32_t kBaudRate      = 3000000;  // 3Mbps
const uint8_t  kSync0         = 0xA5;
const uint8_t  kSync1         = 0x5A;
const uint8_t  kVersion       = 1;        // STATUS の version に入れる

const unsigned kHeaderSize    = 6;        // 同期2 + 種類1 + 連番1 + 長さ2
const unsigned kCrcSize       = 2;
const unsigned kMaxPayload    = 512;
const unsigned kMaxPacket     = kHeaderSize + kMaxPayload + kCrcSize;  // 520

const unsigned kAudioSamples  = 128;      // = BLOCK_SIZE
const unsigned kAudioPayload  = kAudioSamples * 2;   // 256 バイト
const unsigned kStatusPayload = 16;

enum PacketType : uint8_t {
    kTypeAudio     = 0x01,   // Pi → PC
    kTypeStatus    = 0x02,   // Pi → PC
    kTypeStart     = 0x81,   // PC → Pi
    kTypeStop      = 0x82,   // PC → Pi
    kTypeReqStatus = 0x83,   // PC → Pi
};

// 種類ごとの中身の長さ。知らない種類なら -1
int ExpectedLength(uint8_t type);

struct Status {
    uint8_t  version;     // kVersion
    uint8_t  mode;        // UiMode(0 Bypass、1 普段、2 測定、3 異常)
    uint8_t  selected;    // 0 Fuzz、1 AutoWah、2 Reverb、0xFF なし
    uint8_t  enabled;     // bit0 Fuzz、bit1 AutoWah、bit2 Reverb
    uint8_t  steps[6];    // Fuzz固有, Fuzz音量, AutoWah固有, AutoWah音量, Reverb固有, Reverb音量
    uint8_t  streaming;   // 転送中なら 1
    uint32_t overflow;    // 捨てた AUDIO パケットの数(累計)
};

void EncodeStatus(const Status& s, uint8_t out[kStatusPayload]);
bool DecodeStatus(const uint8_t* in, unsigned len, Status* out);  // len が 16 でなければ false

// CRC-16/CCITT-FALSE(多項式 0x1021、初期値 0xFFFF、反転なし)
uint16_t Crc16(const uint8_t* data, unsigned len, uint16_t crc = 0xFFFF);

// パケットを out に組み立てる。全体のバイト数を返す。
// len が kMaxPayload を超える、または out_size が足りないときは 0 を返す。
unsigned BuildPacket(uint8_t* out, unsigned out_size,
                     uint8_t type, uint8_t seq,
                     const uint8_t* payload, unsigned len);

// float(-1.0〜+1.0)128 個 → 16bit(下の桁が先)256 バイト
void EncodeAudio(const float* in, uint8_t out[kAudioPayload]);
// 16bit 256 バイト → float 128 個(-1.0〜+1.0。32767 で割る。-32768 は -1.0)
void DecodeAudio(const uint8_t in[kAudioPayload], float* out);

// 受けたバイトを 1 つずつ渡して、パケットを取り出す
class Parser {
public:
    Parser();
    void Reset();

    // 1 バイト渡す。正しいパケットがそろったら true。
    // true を返した直後だけ、Type()〜Length() が使える。
    bool Feed(uint8_t byte);

    uint8_t        Type() const    { return head_[0]; }
    uint8_t        Seq() const     { return head_[1]; }
    const uint8_t* Payload() const { return payload_; }
    unsigned       Length() const  { return length_; }

    uint32_t CrcErrors() const  { return crc_errors_; }   // CRC が合わなかった数
    uint32_t BadHeaders() const { return bad_headers_; }  // 知らない種類・長さが合わなかった数

private:
    enum State { kWaitSync0, kWaitSync1, kReadHeader, kReadPayload, kReadCrc };
    State    state_;
    uint8_t  head_[4];        // 種類、連番、長さ(2)
    unsigned head_pos_;
    uint8_t  payload_[kMaxPayload];
    unsigned length_;
    unsigned payload_pos_;
    uint8_t  crc_[2];
    unsigned crc_pos_;
    uint32_t crc_errors_;
    uint32_t bad_headers_;
};

}  // namespace sfi
