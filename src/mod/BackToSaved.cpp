#include "mod/BackToSaved.h"

namespace title_servers {

namespace {

// The title screen must have ticked this long without a break.
constexpr auto kSettle = std::chrono::milliseconds(500);

// A longer pause between two ticks means another screen was still in front.
constexpr auto kMaxGap = std::chrono::milliseconds(250);

// A request older than this is treated as stale and dropped.
constexpr auto kMaxDelay = std::chrono::seconds(30);

} // namespace

void BackToSaved::request(Clock::time_point now) {
    mRequestTime = now;
    mRunStart.reset();
}

bool BackToSaved::onTitleTick(Clock::time_point now) {
    if (!mRequestTime) return false;
    if (now - *mRequestTime > kMaxDelay) {
        cancel();
        return false;
    }
    if (!mRunStart || now - mLastTick > kMaxGap) mRunStart = now;
    mLastTick = now;
    if (now - *mRunStart < kSettle) return false;
    cancel();
    return true;
}

void BackToSaved::cancel() {
    mRequestTime.reset();
    mRunStart.reset();
}

} // namespace title_servers
