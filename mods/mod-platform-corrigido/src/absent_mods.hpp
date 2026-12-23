// (fix 11) Mods that were here on an earlier launch and aren't running now: turned off on the MODS tab, removed from
// fh3-mods, or refused by Windows. What they left in mediaoverride must go before the game reads it, see load_mods.
#pragma once

#include <set>
#include <string>
#include <vector>

namespace fh3platform {

struct KnownMod {          // a line of fh3-mods\platform-mods.txt
    std::wstring dll;      // file name, lower case
    std::string name;      // as in platform-files.txt
};

inline std::set<std::string> absent_mods(const std::vector<KnownMod>& known, const std::set<std::string>& running) {
    std::set<std::string> out;
    for (const auto& k : known)
        if (!k.name.empty() && !running.count(k.name)) out.insert(k.name);
    return out;
}

} // namespace fh3platform
