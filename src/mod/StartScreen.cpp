#include "mod/StartScreen.h"

#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ll/api/memory/Hook.h"

#include "mc/client/gui/UIDefRepository.h"
#include "mc/deps/json/Reader.h"
#include "mc/deps/json/Value.h"

#include "mod/TitleServers.h"

namespace title_servers {

namespace {

// Children of a control live in "controls": [{"name@origin": {...}}] (or
// "name" without "@origin"). Match on the part before '@'.
bool matchControlKey(::Json::Value& item, std::string const& name, std::string& keyOut) {
    if (!item.isObject()) return false;
    for (std::string const& key : item.getMemberNames()) {
        if (key.substr(0, key.find('@')) == name) {
            keyOut = key;
            return true;
        }
    }
    return false;
}

// Finds a direct child control by name and returns its value object.
::Json::Value* findChildBody(::Json::Value& parent, char const* name) {
    if (!parent.isObject() || !parent.isMember("controls")) return nullptr;
    ::Json::Value& controls = parent["controls"];
    if (!controls.isArray()) return nullptr;
    uint const count = controls.size();
    for (uint i = 0; i < count; ++i) {
        std::string key;
        if (matchControlKey(controls[i], name, key)) {
            ::Json::Value& body = controls[i][key];
            return body.isObject() ? &body : nullptr;
        }
    }
    return nullptr;
}

bool parseJson(char const* text, ::Json::Value& out) {
    ::Json::Reader reader;
    return reader.parse(std::string{text}, out, false);
}

bool patchMainButtonsPanel(::Json::Value& root) {
    ::Json::Value* stacked = findChildBody(root, "stacked_rows");
    if (stacked == nullptr || !stacked->isMember("controls")) return false;
    ::Json::Value& controls = (*stacked)["controls"];
    if (!controls.isArray()) return false;

    uint const count = controls.size();
    uint       playIndex = count;
    for (uint i = 0; i < count; ++i) {
        std::string key;
        if (matchControlKey(controls[i], "play", key)) {
            playIndex = i;
            break;
        }
    }
    if (playIndex == count) return false;

    for (uint i = 0; i < count; ++i) {
        if (!controls[i].isObject()) return false;
        std::string key;
        bool const  isRealms = matchControlKey(controls[i], "realms", key);
        if (!isRealms && !matchControlKey(controls[i], "store", key)) continue;
        ::Json::Value& body = controls[i][key];
        if (!body.isObject()) return false;
        body["ignored"] = ::Json::Value(true);
    }

    static constexpr char kSavedRowJson[] =
        R"JSON({"title_servers_saved_row@start.stacked_row":{"controls":[{"title_servers_saved@start.main_button":{"$pressed_button_name":"button.title_servers_saved","$button_text":"マイサーバー"}}]}})JSON";
    ::Json::Value savedRow;
    if (!parseJson(kSavedRowJson, savedRow) || !savedRow.isObject()) return false;

    ::Json::Value rebuilt(::Json::ValueType::ArrayValue);
    for (uint i = 0; i < count; ++i) {
        rebuilt.append(controls[i]);
        if (i == playIndex) {
            rebuilt.append(savedRow);
        }
    }
    controls = std::move(rebuilt);
    return true;
}

bool patchStartScreenContent(::Json::Value& root) {
    ::Json::Value* stack = findChildBody(root, "online_button_stack");
    if (stack == nullptr || !stack->isMember("controls")) return false;
    ::Json::Value& controls = (*stack)["controls"];
    if (!controls.isArray()) return false;

    static constexpr char kGapJson[] =
        R"JSON({"title_servers_small_gap_top":{"type":"panel","size":["100%",3]}})JSON";
    static constexpr char kSmallJson[] =
        R"JSON({"title_servers_small":{"type":"stack_panel","orientation":"horizontal","size":["100%",28],"offset":["5%",0],"controls":[{"title_servers_realms_frame":{"type":"panel","size":[64,26],"ignored":"($trial or $is_preview_app)","controls":[{"title_servers_realms@start.realms_button":{"$button_text":"menu.realms"}}]}},{"title_servers_small_gap":{"type":"panel","size":[3,"100%"]}},{"title_servers_store_frame":{"type":"panel","size":[104,26],"ignored":"($store_ignored)","controls":[{"title_servers_store@start.store_button":{"enabled":"(not $store_disabled)"}}]}}]}})JSON";

    ::Json::Value gap;
    ::Json::Value small;
    if (!parseJson(kGapJson, gap) || !gap.isObject()) return false;
    if (!parseJson(kSmallJson, small) || !small.isObject()) return false;

    controls.append(gap);
    controls.append(small);
    return true;
}

std::mutex gCacheMutex;

// Per defName: original toStyledString() -> cached patched copy (never freed),
// or nullptr when origin itself must be returned.
std::unordered_map<std::string, std::unordered_map<std::string, ::Json::Value const*>> gCache;
std::unordered_map<std::string, bool>                                                gWarned;
std::unordered_map<std::string, bool>                                                gInfoLogged;

} // namespace

// Note: detour has no trailing const; LL_HOOK_IMPL detects const from the
// pointer type of &UIDefRepository::$findDef and types origin() accordingly.
LL_TYPE_INSTANCE_HOOK(
    UidFindDefHook,
    ll::memory::HookPriority::Normal,
    UIDefRepository,
    &UIDefRepository::$findDef,
    ::Json::Value const&,
    ::std::string const& defNamespace,
    ::std::string const& defName
) {
    ::Json::Value const& base = origin(defNamespace, defName);
    if (defNamespace != "start") return base;
    if (defName != "main_buttons_panel" && defName != "start_screen_content") return base;

    std::lock_guard<std::mutex> lock(gCacheMutex);
    std::string const           key = base.toStyledString();

    auto const outer = gCache.find(defName);
    if (outer != gCache.end()) {
        auto const inner = outer->second.find(key);
        if (inner != outer->second.end()) {
            return inner->second != nullptr ? *inner->second : base;
        }
    }

    // The old resource pack is still active; leave its layout untouched.
    if (key.find("title_servers_") != std::string::npos) {
        gCache[defName][key] = nullptr;
        return base;
    }

    ::Json::Value copy(base);
    bool const ok =
        defName == "main_buttons_panel" ? patchMainButtonsPanel(copy) : patchStartScreenContent(copy);

    auto& logger = TitleServers::getInstance().getSelf().getLogger();
    if (!ok) {
        if (!gWarned[defName]) {
            logger.warn("start screen: {} unexpected shape; using original", defName);
            gWarned[defName] = true;
        }
        gCache[defName][key] = nullptr;
        return base;
    }

    // Leaked intentionally: the returned reference must stay valid forever.
    auto* const stored = new ::Json::Value(std::move(copy));
    gCache[defName][key] = stored;
    if (!gInfoLogged[defName]) {
        logger.info("start screen: {} changed", defName);
        gInfoLogged[defName] = true;
    }
    return *stored;
}

void installStartScreenHook() { UidFindDefHook::hook(); }

} // namespace title_servers
