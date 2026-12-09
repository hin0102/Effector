// circle_link_port.cpp --- CircleLinkPort の中身
#include "circle_link_port.hpp"

unsigned CircleLinkPort::AvailableForWrite()
{
    if (serial_ == 0) return 0;
    return serial_->AvailableForWrite();
}

int CircleLinkPort::Write(const uint8_t* data, unsigned len)
{
    if (serial_ == 0) return 0;
    const int n = serial_->Write(data, len);
    return (n < 0) ? 0 : n;
}

int CircleLinkPort::Read(uint8_t* data, unsigned len)
{
    if (serial_ == 0) return 0;
    const int n = serial_->Read(data, len);
    return (n < 0) ? 0 : n;     // 受信のエラー(負の値)は 0 として扱う
}
