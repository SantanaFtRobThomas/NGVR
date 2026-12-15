# Comments from tests/AimBlockTests.cpp

Every comment taken out of `tests/AimBlockTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "AimBlockLogic.h"`:

AimBlockTests.cpp - the aim block keeps whole presses from the game, and never half of one.

**Line 10**, after `{`: A gun drawn: the press, its hold and its release are all swallowed.

**Line 17**, after `{`: Fists or a melee weapon: it blocks, so all of it passes.

**Line 23**, after `{`: The setting off: a gun aims as the game has it.

**Line 28**, after `{`: A gun drawn mid-hold: the hold that passed goes on passing, and its release reaches the game.

**Line 33**, after `CHECK(Swallow(g, true, true, true));`: the next press is a gun's

**Line 35**, after `{`: Put away mid-hold: the swallowed hold stays swallowed to its release.

**Line 42**, after `{`: A release lost to a menu: the next fresh press starts again.

**Line 48**, after `{`: A release with nothing before it passes.
