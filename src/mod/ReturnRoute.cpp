#include "mod/ReturnRoute.h"

namespace title_servers {

namespace {

// A redirect that happens at most this long before the title screen is created
// still counts as the screen opened by leaving.
constexpr auto kRedirectBeforeExitWindow = std::chrono::seconds(15);

// After leaving, the game's Play screen is only redirected within this time.
constexpr auto kAfterExitWindow = std::chrono::seconds(30);

std::string_view pathOf(std::string_view route) {
    size_t const end = route.find_first_of("?#");
    return route.substr(0, end);
}

} // namespace

void ReturnRoute::deactivate() {
    mActive       = false;
    mExitTime     = std::nullopt;
    mRedirectTime = std::nullopt;
}

void ReturnRoute::onRouterChanged(Clock::time_point now) {
    if (mExitTime && now - *mExitTime > kAfterExitWindow) {
        deactivate();
    }
    ++mCount;

    if (mExitTime) {
        // Right after the title screen only the count moves (it starts from 0).
        // Reaching 3 within 30 s means a new join was transferred again.
        if (mCount >= 3) {
            mExitTime.reset();
            mRedirectTime.reset();
            mActive = true;
        }
        return;
    }

    if (mCount >= 3) {
        mActive = true;
    }
    if (mActive) {
        mRedirectTime.reset();
    }
}

void ReturnRoute::onTitleCreated(Clock::time_point now) {
    mCount = 0;
    if (!mActive) return;
    if (mRedirectTime && now - *mRedirectTime <= kRedirectBeforeExitWindow) {
        deactivate();
        return;
    }
    mExitTime = now;
}

bool ReturnRoute::shouldRedirect(std::string_view route, Clock::time_point now) {
    if (!mActive) return false;
    if (mExitTime && now - *mExitTime > kAfterExitWindow) {
        deactivate();
        return false;
    }

    std::string_view const path = pathOf(route);
    if (path != "/play" && !path.starts_with("/play/")) {
        return false;
    }
    if (path == "/play/servers/saved") {
        if (mExitTime) {
            deactivate();
        }
        return false;
    }
    if (mExitTime) {
        deactivate();
        return true;
    }
    mRedirectTime = now;
    return true;
}

bool ReturnRoute::active() const { return mActive; }

} // namespace title_servers
