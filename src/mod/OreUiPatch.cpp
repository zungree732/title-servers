#include "mod/OreUiPatch.h"

#include <cstddef>
#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace title_servers {

namespace {

constexpr char const* kMark = R"JS(/*title-servers*/)JS";

struct Patch {
    char const* oldText;
    char const* newText;
};

// First three entries: same as COMPONENTS and PATCHES in oreui_patch.py, plus
// titleServersBack at the end of COMPONENTS. Remaining entries change the
// disconnect screens' Back action to tell the mod (/title-servers/back) and
// close the screen; the mod opens My Servers if the title screen is below.
constexpr Patch kPatches[] = {
    {
        R"JS(function Zde(){const{t:e}=zu("MyServersRoute"))JS",
        R"JS(/*title-servers*/function TitleServersAdd(){const e=_(),{t:a}=zu("ServersTabV2"),o=(0,t.useCallback)(()=>{e.push("/play/servers/add")},[e]);return t.createElement(Cg,{Icon:HL.Plus,inputLegend:a(".addServer"),onClick:o},a(".addServer"))}function TitleServersRowPlay({id:e}){const{t:n}=zu("MyServersRoute.details"),a=k(()=>kD.External,[],[e]),r=k(()=>!1,[],[e]),{joinExperienceCallback:l,joinExperienceHandlerComponent:o}=Soe({serverId:e,serverType:a,isSupportedForPartyTravel:r});return t.createElement(t.Fragment,null,t.createElement("div",{style:{width:"8rem",flexShrink:0,display:"flex",flexDirection:"row",justifyContent:"flex-end"}},t.createElement("div",{style:{width:"11rem",flexShrink:0,transform:"scale(0.7)",transformOrigin:"right center"}},t.createElement(Cg,{inputLegend:n(".play"),variant:"hero",onClick:l},n(".play")))),o)}function titleServersBack(e){return()=>{e.replace("/title-servers/back");e.goBack()}}function Zde(){const{t:e}=zu("MyServersRoute"))JS"
    },
    {
        R"JS(t.createElement(Kde,{loading:r,onSelectServer:o}))JS",
        R"JS(t.createElement(Kde,{loading:r,onSelectServer:o}),t.createElement(Ud,{size:2}),t.createElement(TitleServersAdd,null))JS"
    },
    {
        R"JS(t.createElement(XJ.ListItem,{value:i,onSelect:u,selected:d,narrationText:o,inputLegend:a(".inputLegend")},t.createElement(XJ.ItemMain,null,t.createElement("div",null,t.createElement(Qd,{type:"body"},t.createElement(Dd,null,o)),t.createElement(re,{when:s},t.createElement(Qd,{type:"captionShort",variant:"dimmer",role:"neutral"},t.createElement(Dd,null,c)))))))JS",
        R"JS(t.createElement(XJ.ListItem,{value:i,onSelect:u,selected:d,narrationText:o,inputLegend:a(".inputLegend")},t.createElement(XJ.ItemMain,null,t.createElement("div",null,t.createElement(Qd,{type:"body"},t.createElement(Dd,null,o)),t.createElement(re,{when:s},t.createElement(Qd,{type:"captionShort",variant:"dimmer",role:"neutral"},t.createElement(Dd,null,c))))),t.createElement(XJ.ItemCell,null,t.createElement(TitleServersRowPlay,{id:i}))))JS"
    },
    {
        R"JS(t.createElement(ZR.Button,{onClick:l.goBack},n(".backToMenu")))JS",
        R"JS(t.createElement(ZR.Button,{onClick:titleServersBack(l)},"マイサーバーに戻る"))JS"
    },
    {
        R"JS(t.createElement(lf,{options:{button:ye.B,inputLegend:n(".backToMenu")},onClick:l.goBack}))JS",
        R"JS(t.createElement(lf,{options:{button:ye.B,inputLegend:n(".backToMenu")},onClick:titleServersBack(l)}))JS"
    },
    {
        R"JS(t.createElement(ZR.Button,{onClick:a.goBack},n(".backToMenu")))JS",
        R"JS(t.createElement(ZR.Button,{onClick:titleServersBack(a)},"マイサーバーに戻る"))JS"
    },
    {
        R"JS(t.createElement(lf,{options:{button:ye.B,inputLegend:n(".backToMenu")},onClick:a.goBack}))JS",
        R"JS(t.createElement(lf,{options:{button:ye.B,inputLegend:n(".backToMenu")},onClick:titleServersBack(a)}))JS"
    },
    {
        R"JS(t.createElement(ZR.Button,{onClick:n.goBack},e(".goBack")))JS",
        R"JS(t.createElement(ZR.Button,{onClick:J(e=>()=>{e?n.goBack():titleServersBack(n)()},[n],[c])},e(".goBack")))JS"
    },
};

size_t countOccurrences(std::string const& text, std::string_view needle) {
    size_t count = 0;
    size_t pos   = 0;
    while ((pos = text.find(needle, pos)) != std::string::npos) {
        ++count;
        pos += needle.size();
    }
    return count;
}

bool readBinary(std::filesystem::path const& path, std::string& out) {
    out.clear();
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return false;
    char buffer[65536];
    while (in) {
        in.read(buffer, sizeof(buffer));
        std::streamsize const got = in.gcount();
        if (got > 0) out.append(buffer, static_cast<size_t>(got));
    }
    return in.eof() && !in.bad();
}

bool writeBinary(std::filesystem::path const& path, std::string const& data) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    out.flush();
    bool const ok = out.good();
    out.close();
    return ok;
}

bool endsWithJs(std::string const& name) {
    return name.size() >= 7 && name.compare(name.size() - 3, 3, ".js") == 0;
}

} // namespace

std::string patchBundle(std::string const& base, std::vector<std::string>& missing) {
    missing.clear();
    for (auto const& patch : kPatches) {
        if (countOccurrences(base, patch.oldText) != 1) {
            missing.emplace_back(patch.oldText);
        }
    }
    if (!missing.empty()) {
        return base;
    }
    std::string text = base;
    for (auto const& patch : kPatches) {
        std::string_view const oldView{patch.oldText};
        size_t const           pos = text.find(oldView);
        if (pos != std::string::npos) {
            text.replace(pos, oldView.size(), patch.newText);
        }
    }
    return text;
}

PatchResult patchHbui(std::filesystem::path const& hbui, std::string& detail) {
    std::vector<std::filesystem::path> found;
    std::error_code                    ec;
    std::filesystem::directory_iterator it(hbui, ec);
    std::filesystem::directory_iterator const end;
    if (ec) {
        detail = "cannot open hbui directory: " + ec.message();
        return PatchResult::NoBundle;
    }
    while (it != end) {
        std::filesystem::directory_entry const& entry = *it;
        bool const isFile = entry.is_regular_file(ec);
        ec.clear();
        if (isFile) {
            std::string const name = entry.path().filename().string();
            if (name.rfind("index-", 0) == 0 && endsWithJs(name)) {
                found.push_back(entry.path());
            }
        }
        it.increment(ec);
        if (ec) {
            detail = "cannot list hbui directory: " + ec.message();
            return PatchResult::NoBundle;
        }
    }
    if (found.size() != 1) {
        detail = "expected one index-*.js in hbui, found " + std::to_string(found.size());
        return PatchResult::NoBundle;
    }

    std::filesystem::path const& bundle   = found.front();
    std::string const            fileName = bundle.filename().string();
    std::string const            stemName = fileName.substr(0, fileName.size() - 3);
    std::filesystem::path const backup = bundle.parent_path() / (stemName + ".js.orig-title-servers");
    std::filesystem::path const tmp    = bundle.parent_path() / (stemName + ".tmp-title-servers");

    std::string current;
    if (!readBinary(bundle, current)) {
        detail = "cannot read bundle " + fileName;
        return PatchResult::IoError;
    }

    bool const marked = current.find(kMark) != std::string::npos;
    std::string base;
    if (marked) {
        ec.clear();
        bool const hasBackup = std::filesystem::is_regular_file(backup, ec);
        ec.clear();
        if (!hasBackup) {
            detail = "bundle is patched but backup " + backup.filename().string() + " is missing";
            return PatchResult::NoBackup;
        }
        if (!readBinary(backup, base)) {
            detail = "cannot read backup " + backup.filename().string();
            return PatchResult::IoError;
        }
    } else {
        base = current;
    }

    std::vector<std::string> missing;
    std::string              patched = patchBundle(base, missing);
    if (!missing.empty()) {
        std::string const sample = missing.front().substr(0, 60);
        detail = "anchors missing (" + std::to_string(missing.size()) + "): " + sample + "; nothing written";
        return PatchResult::AnchorsMissing;
    }
    if (patched == current) {
        detail = "bundle is already up to date";
        return PatchResult::UpToDate;
    }

    if (!marked) {
        if (!writeBinary(backup, current)) {
            detail = "cannot write backup " + backup.filename().string() + "; bundle untouched";
            return PatchResult::IoError;
        }
    }

    if (!writeBinary(tmp, patched)) {
        std::filesystem::remove(tmp, ec);
        detail = "cannot write temporary file " + tmp.filename().string() + "; bundle untouched";
        return PatchResult::IoError;
    }

    std::filesystem::rename(tmp, bundle, ec);
    if (ec) {
        std::error_code removeEc;
        std::filesystem::remove(tmp, removeEc);
        detail = "cannot rename temporary file to bundle: " + ec.message();
        return PatchResult::IoError;
    }

    detail = "applied Ore UI patches to " + fileName + " (backup " + backup.filename().string() + ")";
    return PatchResult::Applied;
}

} // namespace title_servers
