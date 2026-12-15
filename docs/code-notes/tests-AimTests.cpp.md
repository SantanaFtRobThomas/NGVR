# Comments from tests/AimTests.cpp

Every comment taken out of `tests/AimTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "AimLogic.h"`:

AimTests.cpp - [Debug] bLogAim's sums: a hit measured against the line a shot was aimed along.

**Line 18**, before `const auto m = Measure({ 5, 10, 100 }, { 0, 2, 0 }, { 15, 1010, 95 });`:

Aimed north (+y) from (5, 10, 100): a hit 1000 on, 10 east and 5 down is 10 right and 5 under.

**Line 26**, before `const auto m = Measure({ 0, 0, 0 }, { 1, 0, 0 }, { 500, -20, 0 });`:

Facing east (+x), the right is south (-y).

**Line 33**, before `const auto on = Measure({ 0, 0, 0 }, { 0, 1, 1 }, { 0, 300, 300 });`:

Aimed 45 degrees up to the north: a hit on the line is no miss; one straight above the line's point is up and nothing right.

**Line 42**, before `const auto m = Measure({ 0, 0, 100 }, { 0, 0, -1 }, { 3, 0, 0 });`:

Straight down: no level right, so +x stands in, and nothing breaks.

**Line 49**, before `const math::Vec3 ways[] = { { 0, 1, 0 }, { 1, 0, 0 }, { -0.3f, 0.5f, 0.2f }, { 0.1f, -0.9f, -0.4f } };`:

The game's launch angles back to a way, and round again through HandLogic's AnglesFor.

**Line 61**, before `const auto m = Measure({ 0, 0, 0 }, { 0, 1, 0 }, { 10, -100, 0 });`:

A hit behind the start reads as negative along, and its angle past 90 degrees.
