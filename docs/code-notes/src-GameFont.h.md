# Comments from src/GameFont.h

Every comment taken out of `src/GameFont.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cstdint>`:

GameFont.h - one of the game's own UI fonts as a TrueType font in memory, for ImGui: the quick menu's ([Quick] sFont).

**Line 9**, before `std::vector<std::uint8_t> Load(std::string_view a_name);`:

The font a_name names: an alias in the game's Interface\FontConfig.txt, such as $MAIN_Font, or a font's own name, such as
Roboto Condensed. Read from loose files under Data first, as the game prefers them, then from Fallout4 - Interface.ba2, and rebuilt
by FontLogic.h. Nothing is written. Empty if it can't be had; the log says why, and what it found.
