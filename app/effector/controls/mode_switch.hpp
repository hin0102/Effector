// mode_switch.hpp - 楽器モード / マイクモードを切り替えるトグルスイッチ
//
// 配線: GPIO26(37 番ピン)と GND(39 番ピン)のあいだにトグルスイッチをつなぐ。
//       内部プルアップなので、スイッチが開いている(HIGH)と楽器モード、
//       GND につながっている(LOW)とマイクモード。
//       スイッチをつながなければ、今までどおり楽器モードで動く。
//
// ボタンと同じく IGpio から読むので、PC でも偽のピンでテストできる。
#pragma once

#include <stdint.h>
#include "gpio_port.hpp"

const unsigned kModeSwitchPin      = 26;   // GPIO26(37 番ピン)
const uint32_t kModeSwitchStableMs = 50;   // この時間同じ向きなら切り替えを確定する

class ModeSwitch {
public:
    explicit ModeSwitch(IGpio& gpio) : gpio_(gpio) {}

    // 起動時に 1 回だけ呼ぶ。待たずに今のスイッチの向きをそのまま使う
    void Init(uint32_t now_ms)
    {
        mic_       = ReadMic();
        candidate_ = mic_;
        changed_ms_ = now_ms;
    }

    // 5 ミリ秒ごとに呼ぶ。モードが切り替わった瞬間だけ true を返す
    bool Update(uint32_t now_ms)
    {
        const bool raw = ReadMic();
        if (raw != candidate_) {
            candidate_  = raw;
            changed_ms_ = now_ms;
            return false;
        }
        if (candidate_ != mic_ && (now_ms - changed_ms_) >= kModeSwitchStableMs) {
            mic_ = candidate_;
            return true;
        }
        return false;
    }

    bool MicMode() const { return mic_; }

private:
    bool ReadMic() { return !gpio_.ReadPin(kModeSwitchPin); }   // LOW ならマイク

    IGpio&   gpio_;
    bool     mic_        = false;
    bool     candidate_  = false;
    uint32_t changed_ms_ = 0;
};
