#pragma once

#include "ll/api/mod/NativeMod.h"

namespace title_servers {

class TitleServers {
public:
    static TitleServers& getInstance();

    TitleServers() : mSelf(*ll::mod::NativeMod::current()) {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    bool load();
    bool enable();
    bool disable();

private:
    ll::mod::NativeMod& mSelf;
};

} // namespace title_servers
