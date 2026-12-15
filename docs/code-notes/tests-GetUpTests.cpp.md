# Comments from tests/GetUpTests.cpp

Every comment taken out of `tests/GetUpTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "GetUpLogic.h"`:

GetUpTests.cpp - a knocked NPC getting up is put on the ground, and only then.

**Line 10**, before `CHECK(Lifts(kQueued, 7772.4f, 7827.9f));`:

kgu1's push: the root 55 under the road in states 5 and 6 is lifted; lying, standing or just under it isn't.

**Line 20**, before `CHECK(RayFrom(7772.4f, true, 7840.8f) == 7870.8f);`:

The ray starts over the ground: from 30 over where it lay (13 over the ground) when that's higher than 60 over the dropped root.
