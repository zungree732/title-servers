#include "mod/TitleServers.h"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_set>

#include <windows.h>

#include "ll/api/memory/Hook.h"
#include "ll/api/mod/RegisterHelper.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/ViewRequest.h"
#include "mc/client/gui/oreui/routing/Router.h"
#include "mc/client/gui/screens/SceneFactory.h"
#include "mc/client/gui/screens/controllers/StartMenuScreenController.h"

#include "mod/BackToSaved.h"
#include "mod/OreUiPatch.h"
#include "mod/ReturnRoute.h"
#include "mod/StartScreen.h"

namespace title_servers {

namespace {

// Button name added to the start screen by StartScreen.cpp.
constexpr char const* kSavedButton = "button.title_servers_saved";

// Ore UI route (data/gui/dist/hbui/routes.json).
constexpr char const* kSavedRoute = "/play/servers/saved";

// Ore UI route the disconnect screen's Back button asks for (OreUiPatch.cpp).
constexpr char const* kBackRoute = "/title-servers/back";

// The Ore UI router, remembered when the game itself asks the client
// instance for it. Reading it through member offsets of the screen model
// crashed on 26.60 (the header layout does not match), so we only use
// pointers the game hands out by name-resolved functions.
OreUI::Router* gRouter = nullptr;

void openRoute(std::string const& route) {
    auto& logger = TitleServers::getInstance().getSelf().getLogger();
    if (gRouter == nullptr) {
        logger.warn("router not known yet; cannot open {}", route);
        return;
    }
    bool ok = gRouter->_pushRoute(route, OreUI::Router::RouterPushMode::Normal);
    logger.info("open {} -> {}", route, ok ? "ok" : "refused");
}

// Opens My Servers after the disconnect screen went back to the title screen.
BackToSaved gBackToSaved;

// Another screen was opened on top of the current title screen. When a server
// disconnects us, the game itself reopens the screen we joined from (usually
// My Servers) below the disconnect screen, so closing that one is enough.
// Opening My Servers a second time on top of it left the next join stuck.
bool gScreenUnderneath = false;

void registerButton(StartMenuScreenController& self, char const* name, char const* route) {
    std::string const routeStr{route};
    // registerButtonPressedHandler is an inline helper in ScreenController
    // that forwards to the exported registerButtonEventHandler.
    self.registerButtonPressedHandler(self._getNameId(name), [routeStr](UIPropertyBag*) {
        TitleServers::getInstance().getSelf().getLogger().info("pressed {}", routeStr);
        gBackToSaved.cancel();
        openRoute(routeStr);
        return ui::ViewRequest::Refresh;
    });
}

// Controllers that already have our handlers. The title screen can be
// created before the mod is enabled, so we also register on onOpen.
std::unordered_set<StartMenuScreenController const*> gRegistered;

void ensureRegistered(StartMenuScreenController& self, char const* when) {
    if (!gRegistered.insert(&self).second) return;
    registerButton(self, kSavedButton, kSavedRoute);
    TitleServers::getInstance().getSelf().getLogger().info("title screen button registered ({})", when);
}

char const* patchResultName(PatchResult result) {
    switch (result) {
        case PatchResult::Applied:
            return "Applied";
        case PatchResult::UpToDate:
            return "UpToDate";
        case PatchResult::NoBundle:
            return "NoBundle";
        case PatchResult::AnchorsMissing:
            return "AnchorsMissing";
        case PatchResult::NoBackup:
            return "NoBackup";
        case PatchResult::IoError:
            return "IoError";
    }
    return "Unknown";
}

// Rewrites <exe folder>/data/gui/dist/hbui/index-*.js. Failure is only logged;
// load() still succeeds so the other features keep working.
void patchOreUiBundle() {
    auto& logger = TitleServers::getInstance().getSelf().getLogger();
    std::wstring buffer(32768, L'\0');
    DWORD const  len = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (len == 0 || len >= buffer.size()) {
        logger.warn("Ore UI bundle: GetModuleFileNameW failed ({})", GetLastError());
        return;
    }
    buffer.resize(len);
    std::filesystem::path const hbui =
        std::filesystem::path(buffer).parent_path() / "data" / "gui" / "dist" / "hbui";

    std::string detail;
    PatchResult const result = patchHbui(hbui, detail);
    if (result == PatchResult::Applied || result == PatchResult::UpToDate) {
        logger.info("Ore UI bundle {}: {}", patchResultName(result), detail);
    } else {
        logger.warn("Ore UI bundle {}: {}", patchResultName(result), detail);
    }
}

// Redirects the Play screen the game opens after leaving a transferred-to server.
ReturnRoute gReturnRoute;

// Shared by _pushRoute and replaceRoute; returns true to replace with My Servers.
bool handleRouterRoute(std::string const& route, char const* label) {
    auto&             logger  = TitleServers::getInstance().getSelf().getLogger();
    std::string const path    = route.substr(0, route.find_first_of("?#"));
    if (route.starts_with("/disconnected")) {
        // Never log past '?': it can carry server addresses.
        logger.info("route {}", route.substr(0, route.find('?')));
    }
    if (gReturnRoute.active()) {
        logger.info("{} {}", label, path);
    }
    if (gReturnRoute.shouldRedirect(route, ReturnRoute::Clock::now())) {
        logger.info("{} {} -> {}", label, path, kSavedRoute);
        return true;
    }
    return false;
}

// Separates an optional scheme://host prefix from the path part (without query or fragment).
std::string_view pathOnlyOf(std::string_view url, std::string_view& prefixOut) {
    size_t start = 0;
    if (size_t const schemeSep = url.find("://"); schemeSep != std::string_view::npos) {
        size_t const slash = url.find('/', schemeSep + 3);
        size_t const query = url.find_first_of("?#", schemeSep + 3);
        if (slash != std::string_view::npos && (query == std::string_view::npos || slash < query)) {
            start = slash;
        }
    }
    size_t const end = url.find_first_of("?#");
    prefixOut = url.substr(0, start);
    return url.substr(start, (end == std::string_view::npos || end < start) ? std::string_view::npos : end - start);
}

} // namespace

LL_TYPE_INSTANCE_HOOK(
    StartMenuOnCreationHook,
    ll::memory::HookPriority::Normal,
    StartMenuScreenController,
    &StartMenuScreenController::$onCreation,
    void
) {
    gScreenUnderneath    = false;
    bool const wasActive = gReturnRoute.active();
    gReturnRoute.onTitleCreated(ReturnRoute::Clock::now());
    if (wasActive) {
        TitleServers::getInstance().getSelf().getLogger().info("left a transferred server");
    }
    origin();
    // A new controller may reuse the address of a freed one.
    gRegistered.erase(this);
    ensureRegistered(*this, "creation");
}

LL_TYPE_INSTANCE_HOOK(
    StartMenuOnOpenHook,
    ll::memory::HookPriority::Normal,
    StartMenuScreenController,
    &StartMenuScreenController::$onOpen,
    void
) {
    origin();
    ensureRegistered(*this, "open");
}

LL_TYPE_INSTANCE_HOOK(
    CurrentRouterHook,
    ll::memory::HookPriority::Normal,
    ClientInstance,
    &ClientInstance::$getCurrentUIRouter,
    OreUI::Router&
) {
    OreUI::Router& router = origin();
    if (gRouter != &router) {
        gRouter = &router;
        auto& logger = TitleServers::getInstance().getSelf().getLogger();
        logger.info("router captured");
        bool const wasActive = gReturnRoute.active();
        gReturnRoute.onRouterChanged(ReturnRoute::Clock::now());
        if (!wasActive && gReturnRoute.active()) {
            logger.info("transferred to another server");
        }
    }
    return router;
}

LL_TYPE_INSTANCE_HOOK(
    PushRouteHook,
    ll::memory::HookPriority::Normal,
    OreUI::Router,
    &OreUI::Router::_pushRoute,
    bool,
    ::std::string const& route,
    ::OreUI::Router::RouterPushMode mode
) {
    if (!route.starts_with("/main-menu") && !route.starts_with("/disconnected")) {
        gScreenUnderneath = true;
        // Do not pull the user out of a screen they went to first.
        gBackToSaved.cancel();
    }
    if (handleRouterRoute(route, "push")) {
        return origin(std::string{kSavedRoute}, mode);
    }
    return origin(route, mode);
}

LL_TYPE_INSTANCE_HOOK(
    ReplaceRouteHook,
    ll::memory::HookPriority::Normal,
    OreUI::Router,
    &OreUI::Router::replaceRoute,
    bool,
    ::std::string const& route
) {
    if (route == kBackRoute) {
        TitleServers::getInstance().getSelf().getLogger().info(
            "back from the disconnect screen{}",
            gScreenUnderneath ? " (to the screen below)" : ""
        );
        if (!gScreenUnderneath) gBackToSaved.request(BackToSaved::Clock::now());
        return false;
    }
    if (handleRouterRoute(route, "replace")) {
        return origin(std::string{kSavedRoute});
    }
    return origin(route);
}

LL_TYPE_INSTANCE_HOOK(
    StartMenuTickHook,
    ll::memory::HookPriority::Normal,
    StartMenuScreenController,
    &StartMenuScreenController::$tick,
    ::ui::DirtyFlag
) {
    ::ui::DirtyFlag const result = origin();
    if (gBackToSaved.onTitleTick(BackToSaved::Clock::now())) {
        openRoute(kSavedRoute);
    }
    return result;
}

LL_TYPE_INSTANCE_HOOK(
    CreateSceneFromUrlHook,
    ll::memory::HookPriority::Normal,
    SceneFactory,
    &SceneFactory::createSceneFromUrl,
    ::std::shared_ptr<::AbstractScene>,
    ::std::string const& url,
    ::OreUI::RouteMode mode
) {
    auto& logger = TitleServers::getInstance().getSelf().getLogger();
    std::string const shown = url.substr(0, url.find_first_of("?#"));
    if (gReturnRoute.active()) {
        logger.info("scene {}", shown);
    }
    std::string_view prefix;
    std::string_view const path = pathOnlyOf(url, prefix);
    if (gReturnRoute.shouldRedirect(path, ReturnRoute::Clock::now())) {
        logger.info("scene {} -> {}", shown, kSavedRoute);
        return origin(std::string{prefix} + kSavedRoute, mode);
    }
    return origin(url, mode);
}

TitleServers& TitleServers::getInstance() {
    static TitleServers instance;
    return instance;
}

bool TitleServers::load() {
    patchOreUiBundle();
    installStartScreenHook();
    StartMenuOnCreationHook::hook();
    StartMenuOnOpenHook::hook();
    CurrentRouterHook::hook();
    PushRouteHook::hook();
    ReplaceRouteHook::hook();
    StartMenuTickHook::hook();
    CreateSceneFromUrlHook::hook();
    getSelf().getLogger().info("hooks installed");
    return true;
}

bool TitleServers::enable() {
    getSelf().getLogger().info("enabled");
    return true;
}

bool TitleServers::disable() { return true; }

} // namespace title_servers

LL_REGISTER_MOD(title_servers::TitleServers, title_servers::TitleServers::getInstance());
