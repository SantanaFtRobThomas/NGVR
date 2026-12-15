# Comments from tests/SubtitlesTests.cpp

Every comment taken out of `tests/SubtitlesTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SubtitlesLogic.h"`:

SubtitlesLogic.h: the panel's lagging turn, and when a line can be skipped.

**Line 21**, before `Lag lag;`:

The first step takes the head's turn.

**Line 26**, before `lag = Lag{ 0, 0, false, true };`:

Within the dead zone it stays put.

**Line 31**, before `lag = Lag{ 0, 0, false, true };`:

Past it, it sets off, slowly at first, and comes all the way to the head, then stops.

**Line 38**, before `lag = Lag{ 0, 0, false, true };`:

Its speed never passes the top.

**Line 43**, before `lag = Lag{ 0, 0, false, true };`:

Never more than the most behind: a snap turn of 90 degrees leaves it 45 behind at once.

**Line 51**, before `lag = Lag{ 179 * kDeg, 0, false, true };`:

Across the back, the short way round.

**Line 56**, before `CHECK(Skippable(true, true, 0));`:

Skipping: a conversation, a line, and the choices not up.
