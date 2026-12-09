// link_port.hpp --- シリアルを隠す口(controls の IGpio と同じ考え方)
//
// Pi では CircleLinkPort、PC の試験では偽物を使う。
#pragma once
#include <stdint.h>

class ILinkPort {
public:
    virtual ~ILinkPort() {}
    virtual unsigned AvailableForWrite() = 0;                      // 今すぐ書けるバイト数
    virtual int      Write(const uint8_t* data, unsigned len) = 0; // 書けた数(待たない)
    virtual int      Read(uint8_t* data, unsigned len) = 0;        // 読めた数(待たない)。0 ならなし
};
