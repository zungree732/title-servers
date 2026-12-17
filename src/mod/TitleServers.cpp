#include "mod/TitleServers.h"

#include <string>
#include <unordered_set>

#include "ll/api/memory/Hook.h"
#include "ll/api/mod/RegisterHelper.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/ViewRequest.h"
#include "mc/client/gui/oreui/routing/Router.h"
#include "mc/client/gui/screens/controllers/StartMenuScreenController.h"

namespace title_servers {

namespace {

// Button names used by the resource pack (pack/ui/start_screen.json).
constexpr char const* kSavedButton = "button.title_servers_saved";
constexpr char const* kAddButton   = "button.title_servers_add";

// Ore UI routes (data/gui/dist/hbui/routes.json).
constexpr char const* kSavedRoute = "/play/servers/saved";
constexpr char const* kAddRoute   = "/play/servers/add";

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

void registerButton(StartMenuScreenController& self, char const* name, char const* route) {
    std::string const routeStr{route};
    // registerButtonPressedHandler is an inline helper in ScreenController
    // that forwards to the exported registerButtonEventHandler.
    self.registerButtonPressedHandler(self._getNameId(name), [routeStr](UIPropertyBag*) {
        TitleServers::getInstance().getSelf().getLogger().info("pressed {}", routeStr);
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
    registerButton(self, kAddButton, kAddRoute);
    TitleServers::getInstance().getSelf().getLogger().info("title screen buttons registered ({})", when);
}

} // namespace

LL_TYPE_INSTANCE_HOOK(
    StartMenuOnCreationHook,
    ll::memory::HookPriority::Normal,
    StartMenuScreenController,
    &StartMenuScreenController::$onCreation,
    void
) {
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
        TitleServers::getInstance().getSelf().getLogger().info("router captured");
    }
    return router;
}

TitleServers& TitleServers::getInstance() {
    static TitleServers instance;
    return instance;
}

bool TitleServers::load() {
    StartMenuOnCreationHook::hook();
    StartMenuOnOpenHook::hook();
    CurrentRouterHook::hook();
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
