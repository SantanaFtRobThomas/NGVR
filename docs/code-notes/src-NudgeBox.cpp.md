# Comments from src/NudgeBox.cpp

Every comment taken out of `src/NudgeBox.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 24**, before `int HandOf(const Settings& a_s) { return a_s.workshopPointerHand >= 0 ? a_s.workshopPointerHand : std::clamp(a_s.gunHand, 0, 1); }`:

The pointing hand (sPointer), or the gun hand when workshop mode points with the head.

**Line 31**, before `const bool building = workshop::Taken() && !workshop::Nudging();`:

Nudge mode is the setting (the quick menu's Workshop section switches it); workshop::Nudging() is it with something held to
nudge. Not while a new thing from the build menu is held that nudge mode leaves to the pointer ([Workshop] bNudgeNew off):
the trigger builds it, so "Squeeze to select" would be wrong.

**Line 65**, before `constexpr std::string_view kBefore = "Squeeze ", kAfter = " to select an item";`:

The second line: "Squeeze", the pointing hand's trigger as its glyph, "to select an item". The glyph is a square a line high.
