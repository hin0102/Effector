// debouncer.hpp --- ボタン1個ぶんのチャタリングを取り除く(デバウンス)
#pragma once

#include <stdint.h>

// 同じ状態がこの時間(ミリ秒)続いたら、「確定」とみなす
const uint32_t kDebounceMs = 20;

class Debouncer {
public:
    explicit Debouncer(uint32_t stable_ms = kDebounceMs);

    // raw    : 今読んだボタンの状態(押されている = true)
    // now_ms : 今の時刻(ミリ秒)
    // 戻り値 : 確定した状態が変わったときだけ true
    bool Update(bool raw, uint32_t now_ms);

    // 確定している状態(押されている = true)
    bool Pressed() const;

private:
    uint32_t stable_ms_;    // 確定に必要な時間
    bool     stable_;       // 確定した状態
    bool     candidate_;    // 最後に読んだ状態(まだ確定していない候補)
    uint32_t changed_ms_;   // 候補が変わった時刻
};