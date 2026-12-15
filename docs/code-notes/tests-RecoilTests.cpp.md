# Comments from tests/RecoilTests.cpp

Every comment taken out of `tests/RecoilTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "RecoilLogic.h"`:

RecoilTests.cpp - which family a gun's keywords make it, and the kick's scale for each family, hold and power armour.

**Line 24**, before `CHECK(Of({ "WeaponTypePistol", "WeaponTypeBallistic" }) == Family::kPistol);   // 10mm`:

Fallout4.esm's guns as their keywords have them, in any order.

**Line 42**, before `const Profiles p;`:

The defaults: two hands as the kick was, one hand harder on long guns, lasers and power armour softer.

**Line 48**, before `CHECK(Near(ScaleFor(p, Family::kLaser, false, false), 0.3f) && Near(ScaleFor(p, Family::kLaser, true, true), 0.3f));`:

A laser's own in any hold, in power armour or not; power armour's own for the rest, in any hold.

**Line 51**, before `Profiles q;`:

Each strength is its own: changing one leaves the others.
