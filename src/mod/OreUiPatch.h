#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace title_servers {

// Applies all Ore UI bundle patches to an unpatched bundle string.
// Anchors whose count in base is not 1 are put into missing; in that case
// nothing is replaced and base is returned as is.
std::string patchBundle(std::string const& base, std::vector<std::string>& missing);

enum class PatchResult { Applied, UpToDate, NoBundle, AnchorsMissing, NoBackup, IoError };

// Patches <game>/data/gui/dist/hbui/index-*.js in place (atomically via a temp
// file). detail always receives an English description. Never throws.
PatchResult patchHbui(std::filesystem::path const& hbui, std::string& detail);

} // namespace title_servers
