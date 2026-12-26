#pragma once

#include <chrono>
#include <optional>

namespace title_servers {

// Decides when to open My Servers after the disconnect screen's "back to My
// Servers" button told the mod it is going back to the title screen.
//
// Only used when nothing else was open on top of the title screen. The title
// screen ticks only while it is the front screen, so ticking without a break
// means the disconnect screen is gone and the title screen is really shown.
class BackToSaved {
public:
    using Clock = std::chrono::steady_clock;

    // Remembers the request and starts waiting for the title screen.
    void request(Clock::time_point now);

    // Call on every title screen tick. True once per request, when the title
    // screen has ticked without a break for 500 ms after the request.
    // Requests older than 30 s are dropped.
    bool onTitleTick(Clock::time_point now);

    // Drops a pending request.
    void cancel();

    bool pending() const { return mRequestTime.has_value(); }

private:
    std::optional<Clock::time_point> mRequestTime;
    std::optional<Clock::time_point> mRunStart;
    Clock::time_point                mLastTick{};
};

} // namespace title_servers
