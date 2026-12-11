// serial_port.cpp --- SerialPort の中身(詳細設計書 その 1 の 5 章)
#include "serial_port.hpp"
#include <algorithm>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

static std::string OpenErrorText(DWORD err)
{
    switch (err) {
    case ERROR_FILE_NOT_FOUND:
        return "ポートが見つかりません。ケーブルがつながっているか確かめてください";
    case ERROR_ACCESS_DENIED:
        return "ポートがほかのアプリ(Tera Term など)で使われています";
    default:
        return "ポートを開けませんでした(エラー番号 " + std::to_string(err) + ")";
    }
}

std::vector<PortInfo> SerialPort::List()
{
    std::vector<PortInfo> out;
    HKEY key;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return out;
    }
    for (DWORD i = 0;; i++) {
        char name[256];
        BYTE data[256];
        DWORD name_len = sizeof name, data_len = sizeof data - 1, type = 0;
        const LONG r = RegEnumValueA(key, i, name, &name_len, nullptr, &type, data, &data_len);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS || type != REG_SZ) continue;
        data[data_len] = 0;
        PortInfo p;
        p.device = std::string(name, name_len);
        p.name = reinterpret_cast<const char*>(data);
        p.is_ftdi = p.device.find("VCP") != std::string::npos;
        out.push_back(p);
    }
    RegCloseKey(key);
    std::stable_sort(out.begin(), out.end(),
                     [](const PortInfo& a, const PortInfo& b) { return a.is_ftdi && !b.is_ftdi; });
    return out;
}

SerialPort::SerialPort() : handle_(INVALID_HANDLE_VALUE) {}

SerialPort::~SerialPort() { Close(); }

bool SerialPort::IsOpen() const { return handle_ != INVALID_HANDLE_VALUE; }

bool SerialPort::Open(const std::string& name, uint32_t baud)
{
    Close();
    last_error_.clear();
    const std::string path = "\\\\.\\" + name;   // COM10 以上でも開けるように
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        last_error_ = OpenErrorText(GetLastError());
        return false;
    }

    bool ok = SetupComm(h, 65536, 4096) != 0;

    DCB dcb = {};
    dcb.DCBlength = sizeof dcb;
    ok = ok && GetCommState(h, &dcb);
    if (ok) {
        dcb.BaudRate = baud;
        dcb.ByteSize = 8;
        dcb.Parity = NOPARITY;
        dcb.StopBits = ONESTOPBIT;
        dcb.fBinary = TRUE;
        dcb.fParity = FALSE;
        dcb.fOutxCtsFlow = FALSE;
        dcb.fOutxDsrFlow = FALSE;
        dcb.fOutX = FALSE;
        dcb.fInX = FALSE;
        dcb.fDsrSensitivity = FALSE;
        dcb.fAbortOnError = FALSE;
        dcb.fDtrControl = DTR_CONTROL_ENABLE;
        dcb.fRtsControl = RTS_CONTROL_ENABLE;
        ok = SetCommState(h, &dcb) != 0;
    }

    COMMTIMEOUTS to = {};
    to.ReadIntervalTimeout = MAXDWORD;          // 1 バイトでも届いていればすぐ返る
    to.ReadTotalTimeoutMultiplier = MAXDWORD;
    to.ReadTotalTimeoutConstant = 50;           // 何もなければ最大 50 ミリ秒待つ
    to.WriteTotalTimeoutConstant = 100;
    ok = ok && SetCommTimeouts(h, &to);
    ok = ok && PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);

    if (!ok) {
        last_error_ = OpenErrorText(GetLastError());
        CloseHandle(h);
        return false;
    }
    handle_ = h;
    return true;
}

void SerialPort::Close()
{
    if (handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(handle_);
        handle_ = INVALID_HANDLE_VALUE;
    }
}

int SerialPort::Read(uint8_t* buf, size_t size)
{
    if (!IsOpen()) return -1;
    DWORD got = 0;
    if (!ReadFile(handle_, buf, (DWORD)size, &got, nullptr)) {
        last_error_ = "エフェクタとの通信が切れました(ケーブルが抜けたかもしれません)";
        return -1;
    }
    return (int)got;
}

bool SerialPort::Write(const uint8_t* data, size_t len)
{
    if (!IsOpen()) return false;
    DWORD done = 0;
    if (!WriteFile(handle_, data, (DWORD)len, &done, nullptr) || done != len) {
        last_error_ = "エフェクタに指示を送れませんでした";
        return false;
    }
    return true;
}

#else  // ---- POSIX(開発用) ----
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#ifdef __linux__
#include <asm/termbits.h>   // 3Mbps など標準にない速さを指定するため(termios2。<termios.h> とは一緒に使えない)
#include <sys/ioctl.h>
#else
#include <termios.h>
#endif

// USB の装置の会社番号(idVendor)を sysfs から探す。FTDI は 0403
static std::string UsbVendor(const std::string& tty)
{
#ifdef __linux__
    char real[PATH_MAX];
    const std::string dev = "/sys/class/tty/" + tty + "/device";
    if (!realpath(dev.c_str(), real)) return "";
    std::string dir = real;
    for (int up = 0; up < 6 && dir.size() > 1; up++) {
        FILE* f = std::fopen((dir + "/idVendor").c_str(), "r");
        if (f) {
            char buf[16] = {};
            const bool ok = std::fgets(buf, sizeof buf, f) != nullptr;
            std::fclose(f);
            std::string v = ok ? buf : "";
            while (!v.empty() && (v.back() == '\n' || v.back() == ' ')) v.pop_back();
            return v;
        }
        dir = dir.substr(0, dir.rfind('/'));
    }
#else
    (void)tty;
#endif
    return "";
}

std::vector<PortInfo> SerialPort::List()
{
    std::vector<PortInfo> out;
    DIR* d = opendir("/dev");
    if (!d) return out;
    while (dirent* e = readdir(d)) {
        const std::string n = e->d_name;
        const bool usb = n.rfind("ttyUSB", 0) == 0 || n.rfind("ttyACM", 0) == 0;
        const bool mac = n.rfind("cu.usbserial", 0) == 0;
        if (!usb && !mac) continue;
        const std::string vendor = usb ? UsbVendor(n) : "";
        const bool ftdi = mac || vendor == "0403";
        std::string desc = n;
        if (!vendor.empty()) desc += "  USB " + vendor;
        out.push_back({ "/dev/" + n, desc, ftdi });
    }
    closedir(d);
    std::sort(out.begin(), out.end(), [](const PortInfo& a, const PortInfo& b) {
        if (a.is_ftdi != b.is_ftdi) return a.is_ftdi;
        return a.name < b.name;
    });
    return out;
}

SerialPort::SerialPort() : fd_(-1) {}

SerialPort::~SerialPort() { Close(); }

bool SerialPort::IsOpen() const { return fd_ >= 0; }

bool SerialPort::Open(const std::string& name, uint32_t baud)
{
    Close();
    last_error_.clear();
    const int fd = ::open(name.c_str(), O_RDWR | O_NOCTTY | O_CLOEXEC);
    if (fd < 0) {
        last_error_ = (errno == ENOENT) ? "ポートが見つかりません。ケーブルがつながっているか確かめてください"
                    : (errno == EBUSY || errno == EACCES) ? "ポートを開けません(使用中か、権限がありません)"
                    : std::string("ポートを開けませんでした(") + std::strerror(errno) + ")";
        return false;
    }
    if (isatty(fd)) {
#ifdef __linux__
        struct termios2 t;
        if (ioctl(fd, TCGETS2, &t) == 0) {
            // cfmakeraw と同じ設定(8N1、加工なし、待たない)
            t.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON | IXOFF);
            t.c_oflag &= ~OPOST;
            t.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
            t.c_cflag &= ~(CSIZE | PARENB | CSTOPB | CRTSCTS | CBAUD);
            t.c_cflag |= CS8 | CLOCAL | CREAD | BOTHER;
            t.c_ispeed = t.c_ospeed = baud;
            t.c_cc[VMIN] = 0;
            t.c_cc[VTIME] = 0;
            ioctl(fd, TCSETS2, &t);
        }
        ioctl(fd, TCFLSH, TCIOFLUSH);
#else
        termios t;
        if (tcgetattr(fd, &t) == 0) {
            cfmakeraw(&t);
            t.c_cflag |= CLOCAL | CREAD;
            t.c_cflag &= ~(CSTOPB | PARENB | CRTSCTS);
            t.c_cc[VMIN] = 0;
            t.c_cc[VTIME] = 0;
            cfsetspeed(&t, (speed_t)baud);   // macOS は任意の速さを受け付ける
            tcsetattr(fd, TCSANOW, &t);
        }
        tcflush(fd, TCIOFLUSH);
#endif
    }
    fd_ = fd;
    return true;
}

void SerialPort::Close()
{
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

int SerialPort::Read(uint8_t* buf, size_t size)
{
    if (!IsOpen()) return -1;
    pollfd p = { fd_, POLLIN, 0 };
    const int r = poll(&p, 1, 50);
    if (r < 0) return (errno == EINTR) ? 0 : -1;
    if (r == 0) return 0;
    if (p.revents & (POLLERR | POLLNVAL)) {
        last_error_ = "エフェクタとの通信が切れました";
        return -1;
    }
    const ssize_t n = ::read(fd_, buf, size);
    if (n < 0) return (errno == EAGAIN || errno == EINTR) ? 0 : -1;
    if (n == 0 && (p.revents & POLLHUP)) return 0;   // 擬似端末の相手がいないだけ
    return (int)n;
}

bool SerialPort::Write(const uint8_t* data, size_t len)
{
    if (!IsOpen()) return false;
    size_t done = 0;
    while (done < len) {
        const ssize_t n = ::write(fd_, data + done, len - done);
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN) continue;
            last_error_ = "エフェクタに指示を送れませんでした";
            return false;
        }
        done += (size_t)n;
    }
    return true;
}
#endif
