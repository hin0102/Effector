// debouncer.cpp --- デバウンスの中身
#include "debouncer.hpp"

Debouncer::Debouncer(uint32_t stable_ms)
    : stable_ms_(stable_ms),
      stable_(false),
      candidate_(false),
      changed_ms_(0)
{
}

bool Debouncer::Update(bool raw, uint32_t now_ms)
{
    // 読んだ状態が前回と違う: 候補を入れ替えて、時間を測り直す
    if (raw != candidate_) {
        candidate_  = raw;
        changed_ms_ = now_ms;
        return false;
    }

    // 候補が、確定した状態と違い、しかも決められた時間以上続いた: 確定する
    if (candidate_ != stable_ && (now_ms - changed_ms_) >= stable_ms_) {
        stable_ = candidate_;
        return true;
    }

    return false;
}

bool Debouncer::Pressed() const
{
    return stable_;
}