#pragma once

#include <chrono>
#include <optional>
#include <string_view>

namespace title_servers {

// Decides when the Play screen the game opens after leaving a transferred-to server becomes My Servers.
class ReturnRoute {
public:
    using Clock = std::chrono::steady_clock;

    // The UI router changed. Counts changes since the last title screen; 3 or more
    // (unless just after leaving) means a server transfer happened.
    void onRouterChanged(Clock::time_point now);

    // The start screen was created. If active: deactivate when a redirect just
    // happened (15 s), otherwise remember the exit time and stay active.
    void onTitleCreated(Clock::time_point now);

    // True only when the route should be changed (to /play/servers/saved).
    bool shouldRedirect(std::string_view route, Clock::time_point now);

    // True while in the state entered by joining a transferred-to server.
    bool active() const;

private:
    // Clears active/exit/redirect state but keeps the router change count.
    void deactivate();

    int                                mCount{0};
    bool                               mActive{false};
    std::optional<Clock::time_point> mExitTime;
    std::optional<Clock::time_point> mRedirectTime;
};

} // namespace title_servers
