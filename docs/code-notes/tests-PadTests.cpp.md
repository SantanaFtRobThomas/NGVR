# Comments from tests/PadTests.cpp

Every comment taken out of `tests/PadTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PadLogic.h"`:

PadTests.cpp - [Input] sPadRegions: a pad's press counted by region (PadLogic.h).

**Line 13**, after `{`: FO4VR's regions: the centre within half the radius, then quarters split at 45 degrees.

**Line 26**, after `{`: The INI's lists.

**Line 38**, after `CHECK(bad == 3);`: Middle, the bare Up and Jump unread; the empty entries aren't entries

**Line 47**, after `{`: The turning pad: its touch alone moves nothing; a press past the centre is the stick pushed fully that way once the click

**Line 48**, before `Hand h;`:

passes (alone past the wait), held while it is, and for a tap's pulse after.

**Line 55**, after `o = Step(h, true, 0.6f, 0, m, 0.5f, true);`: passed

**Line 62**, after `o = Step(h, true, -0.2f, 0.75f, m, 0.5f, true);`: up: the flick up, straight

**Line 65**, before `Hand c;`:

A centre that pushes: the thumb's way at the press, kept.

**Line 74**, after `o = Step(h, true, 0.1f, -0.2f, m, 0.5f, true);`: the centre: its A, the stick still

**Line 80**, before `Map t = m;`:

Not press-only: the touch moves it while the push waits.

**Line 89**, after `{`: The moving pad: its touch moves; a press at its edge is the stick click with the walk going on; its centre is its A, still.

**Line 100**, before `const Map c = ParseMap("Centre:StickClick", m);`:

A centre that's the stick click keeps the walk.
