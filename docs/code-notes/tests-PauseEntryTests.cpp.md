# Comments from tests/PauseEntryTests.cpp

Every comment taken out of `tests/PauseEntryTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PauseEntryLogic.h"`:

PauseEntryTests.cpp - [Menu] bPauseMenuEntry: where the entry goes in the pause menu's list, and the wait for the menu to go.

**Line 17**, after `CHECK(InsertAt({ "$SAVE", "$LOAD", "$QUIT" }) == 2);`: no settings: before quit

**Line 18**, after `CHECK(InsertAt({ "$SAVE", "$LOAD" }) == 2);`: neither: last

**Line 20**, after `CHECK(InsertAt({}) == -1);`: not filled yet

**Line 21**, after `CHECK(InsertAt({ "MOD CONFIG", "$SETTINGS", "$QUIT" }) == 2);`: another mod's entry before it

**Line 26**, after `CHECK(Next(0.0, false, true, 3) == Step::Wait);`: the pause menu still on the panel

**Line 27**, after `CHECK(Next(0.5, false, false, 3) == Step::Open);`: gone

**Line 28**, after `CHECK(Next(0.6, true, false, 3) == Step::Done);`: opened

**Line 29**, after `CHECK(Next(3.5, false, true, 3) == Step::GiveUp);`: another menu came up
