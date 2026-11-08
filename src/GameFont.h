#pragma once
// GameFont.h - one of the game's own UI fonts as a TrueType font in memory, for ImGui: the quick menu's ([Quick] sFont).
#include <cstdint>
#include <string_view>
#include <vector>

namespace ngvr::gamefont
{
    // The font a_name names: an alias in the game's Interface\FontConfig.txt, such as $MAIN_Font, or a font's own name, such as
    // Roboto Condensed. Read from loose files under Data first, as the game prefers them, then from Fallout4 - Interface.ba2, and rebuilt
    // by FontLogic.h. Nothing is written. Empty if it can't be had; the log says why, and what it found.
    std::vector<std::uint8_t> Load(std::string_view a_name);
}
