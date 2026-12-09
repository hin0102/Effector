// circle_link_port.hpp --- Circle の CSerialDevice を ILinkPort に合わせる
#pragma once
#include <circle/serial.h>
#include "link_port.hpp"

// AvailableForWrite は CSerialDevice では protected なので、受け継いで公開する
class CLinkSerial : public CSerialDevice
{
public:
    using CSerialDevice::CSerialDevice;
    using CSerialDevice::AvailableForWrite;
};

class CircleLinkPort : public ILinkPort {
public:
    CircleLinkPort() : serial_(0) {}
    void Init(CLinkSerial* serial) { serial_ = serial; }

    unsigned AvailableForWrite() override;
    int      Write(const uint8_t* data, unsigned len) override;
    int      Read(uint8_t* data, unsigned len) override;

private:
    CLinkSerial* serial_;
};
