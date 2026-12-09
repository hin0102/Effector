// serial_port.hpp --- A-02 serial_port: COM ポートを開いて読み書きする
//
// 作品は Windows 用(Windows API)。開発のときに Linux・macOS でも試せるよう、
// POSIX(termios)版も同じ形で用意している(作品の要件には含めない)。
// このクラスは receiver の受信スレッドだけが使う(2 つのスレッドから同時に呼ばない)。
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "link/sfi_protocol.hpp"

struct PortInfo {
    std::string name;      // "COM5"(POSIX では "/dev/ttyUSB0")
    std::string device;    // "\\Device\\VCP0"(FTDI のときは VCP を含む)
    bool        is_ftdi;   // device に "VCP" が含まれる
};

class SerialPort {
public:
    static std::vector<PortInfo> List();   // FTDI を先頭に並べる

    SerialPort();
    ~SerialPort();                          // 開いていれば Close
    SerialPort(const SerialPort&) = delete;
    SerialPort& operator=(const SerialPort&) = delete;

    bool Open(const std::string& name, uint32_t baud = sfi::kBaudRate);
    void Close();
    bool IsOpen() const;

    int  Read(uint8_t* buf, size_t size);          // 最大 50 ミリ秒待つ。読めた数、なしは 0、エラーは -1
    bool Write(const uint8_t* data, size_t len);   // 全部書けたら true
    const std::string& LastError() const { return last_error_; }   // 画面に出す日本語の説明

private:
#ifdef _WIN32
    void*       handle_;    // HANDLE(windows.h をヘッダに入れないため void* で持つ)
#else
    int         fd_;
#endif
    std::string last_error_;
};
