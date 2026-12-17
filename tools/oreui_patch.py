"""Changes to the Ore UI "My servers" screen (route /play/servers/saved):

  1. an "Add server" button under the server list (same button as the
     Servers tab: Cg + ServersTabV2 ".addServer" + plus icon);
  2. a "Play" button at the end of every row of the server list, using the
     same join hook (Soe) as the Play button of the details panel.

    py -X utf8 tools\\oreui_patch.py check|apply|revert <instance folder>

<instance folder> is the LeviLauncher instance, e.g.
%LOCALAPPDATA%\\LeviLauncher\\Instances\\1.26.60.05

The untouched bundle is kept next to it as <name>.orig-title-servers.
"apply" always starts again from that copy, so changing this script and
running apply again replaces the old changes. "revert" restores it.
The minified names (Zde, Kde, Xde, Cg, Soe, ...) belong to 26.60.05: on
another game version the anchors are NOT FOUND and nothing is written.
"""

import shutil
import sys
from pathlib import Path

MARK = "/*title-servers*/"

# New components, put in front of Zde (the My servers route component), at
# the same top-level scope as the game's own components.
COMPONENTS = (
    MARK
    # 1. Add server button.
    + 'function TitleServersAdd(){const e=_(),{t:a}=zu("ServersTabV2"),'
    + 'o=(0,t.useCallback)(()=>{e.push("/play/servers/add")},[e]);'
    + 'return t.createElement(Cg,{Icon:HL.Plus,inputLegend:a(".addServer"),onClick:o},a(".addServer"))}'
    # 2. Play button for one row; e is the facet of the server id.
    + 'function TitleServersRowPlay({id:e}){const{t:n}=zu("MyServersRoute.details"),'
    + "a=k(()=>kD.External,[],[e]),r=k(()=>!1,[],[e]),"
    + "{joinExperienceCallback:l,joinExperienceHandlerComponent:o}="
    + "Soe({serverId:e,serverType:a,isSupportedForPartyTravel:r});"
    # Fixed-width box: without it the button takes the whole row and hides
    # the name (ItemMain is flex:1). 1rem is about 11.5 px at 2000x1125;
    # The hero button needs 11rem for "プレイ" (7rem and 8rem+horizontal cut
    # it to "プ."), and Cg has no size option, so lay it out at 11rem and
    # shrink it on screen with a transform, right edges aligned.
    + 'return t.createElement(t.Fragment,null,t.createElement("div",{style:{width:"8rem",flexShrink:0,'
    + 'display:"flex",flexDirection:"row",justifyContent:"flex-end"}},'
    + 't.createElement("div",{style:{width:"11rem",flexShrink:0,transform:"scale(0.7)",transformOrigin:"right center"}},'
    + 't.createElement(Cg,{inputLegend:n(".play"),variant:"hero",onClick:l},n(".play")))),o)}'
)

ANCHOR_FUNC = 'function Zde(){const{t:e}=zu("MyServersRoute")'

ANCHOR_LIST = "t.createElement(Kde,{loading:r,onSelectServer:o})"

# Xde = one row of the server list. Its last ")" closes XJ.ListItem.
ANCHOR_ROW = (
    't.createElement(XJ.ListItem,{value:i,onSelect:u,selected:d,narrationText:o,inputLegend:a(".inputLegend")},'
    't.createElement(XJ.ItemMain,null,t.createElement("div",null,t.createElement(Qd,{type:"body"},'
    't.createElement(Dd,null,o)),t.createElement(re,{when:s},t.createElement(Qd,{type:"captionShort",'
    'variant:"dimmer",role:"neutral"},t.createElement(Dd,null,c))))))'
)

PATCHES = [
    (ANCHOR_FUNC, COMPONENTS + ANCHOR_FUNC),
    (ANCHOR_LIST, ANCHOR_LIST + ",t.createElement(Ud,{size:2}),t.createElement(TitleServersAdd,null)"),
    (ANCHOR_ROW, ANCHOR_ROW[:-1] + ",t.createElement(XJ.ItemCell,null,t.createElement(TitleServersRowPlay,{id:i})))"),
]


def bundle(instance: Path) -> Path:
    hbui = instance / "data" / "gui" / "dist" / "hbui"
    found = [p for p in hbui.glob("index-*.js") if not p.name.endswith(".LICENSE.txt")]
    if len(found) != 1:
        sys.exit(f"expected one index-*.js in {hbui}, found {len(found)}")
    return found[0]


def missing(text: str) -> list[str]:
    return [old[:60] for old, _ in PATCHES if text.count(old) != 1]


def main() -> int:
    if len(sys.argv) != 3 or sys.argv[1] not in ("check", "apply", "revert"):
        print(__doc__)
        return 2
    cmd, instance = sys.argv[1], Path(sys.argv[2])
    js = bundle(instance)
    orig = js.with_name(js.name + ".orig-title-servers")
    current = js.read_text(encoding="utf-8")

    if cmd == "revert":
        if not orig.exists():
            print("no backup; nothing to revert")
            return 1
        shutil.copyfile(orig, js)
        print(f"reverted {js}")
        return 0

    if orig.exists():
        base = orig.read_text(encoding="utf-8")
    elif MARK in current:
        print("changed bundle without a backup; refusing")
        return 1
    else:
        base = current

    bad = missing(base)
    if cmd == "check":
        state = "APPLIED" if MARK in current else "NOT APPLIED"
        print(f"{state}  {js}")
        print("anchors: all found" if not bad else f"anchors NOT FOUND: {bad}")
        if MARK in current:
            print("up to date" if current == patched(base) else "OUT OF DATE (run apply)")
        return 0

    if bad:
        print(f"NOT FOUND (other game version?): {bad}; nothing written")
        return 1
    if not orig.exists():
        shutil.copyfile(js, orig)
    with open(js, "w", encoding="utf-8", newline="") as f:
        f.write(patched(base))
    print(f"applied {js} (backup {orig.name})")
    return 0


def patched(base: str) -> str:
    text = base
    for old, new in PATCHES:
        text = text.replace(old, new, 1)
    return text


if __name__ == "__main__":
    sys.exit(main())
