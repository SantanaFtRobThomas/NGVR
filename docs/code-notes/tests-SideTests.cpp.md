# Comments from tests/SideTests.cpp

Every comment taken out of `tests/SideTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SideLogic.h"`:

SideTests.cpp - [Hands] bLeftHanded: a hand by its job against the hand itself, and things mirrored onto the other hand.

**Line 32**, before `CHECK(Physical(1, false) == 1 && Physical(0, false) == 0);`:

Right-handed, a hand's job is the hand; left-handed, the other.

**Line 36**, after `{`: A control's hand: only one that swaps changes, and only left-handed. Each has a twin on the other hand, and that twin's twin is it.

**Line 43**, after `{`: The hand on a gun, mirrored: as Hands.cpp's HandOnGun(0) had it inline, a turn and not a reflection, and back again.

**Line 48**, after `Xform was = right;`: the old code

**Line 57**, before `CHECK(right.t.x * left.t.x < 0);`:

A gun held in the left hand that way: the hand's on its left, as the right hand is on its right.

**Line 60**, after `{`: A grip mirrored is the same turn seen in a mirror, and the move to the right reversed.

**Line 68**, after `{`: A panel on a wrist, mirrored onto the other: where it is, its up and its face all mirrored, so it reads the right way round.
