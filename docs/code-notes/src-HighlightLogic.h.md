# Comments from src/HighlightLogic.h

Every comment taken out of `src/HighlightLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

HighlightLogic.h - [Grab] bHighlight: which things to light with the game's VATS highlight, from what the two hands would take, and
whether to give the highlight's colour back. No game types, so it's tested. The game calls are Highlight.cpp's.

**Line 10**, before `using Key = std::uintptr_t;`:

A lit thing, by its 3D root's address: a thing whose 3D is swapped is a new thing to light. 0 is nothing.

**Line 13**, before `struct Plan`:

What to stop lighting, then what to start.

**Line 20**, before `inline Plan PlanFor(std::array<Key, 2> a_want, const std::array<Key, 2>& a_lit, bool a_gameHasTargets)`:

From what each hand wants lit and what's lit now (two at most). Both hands on the same thing light it once. While the game has
targets of its own in (VATS, the workshop) nothing's started and what's lit is stopped: the effect and its colour are the game's then.

**Line 35**, before `struct Override`:

The override the game's VATS target shader reads, as it sits in memory: whether it's on, and its red, green and blue.

**Line 43**, before `inline bool ShouldRestore(const Override& a_now, const Override& a_ours) { return a_now == a_ours; }`:

What was there before ours goes back only while ours is still what's there. Anything else was set since, by the game, and is its.

**Line 46**, before `inline std::array<float, 3> Scaled(const float (&a_rgb)[3], float a_intensity)`:

The colour handed to the game's setter: each channel times the intensity, held to 0 to 1. The setter raises each to 2.2 itself.
