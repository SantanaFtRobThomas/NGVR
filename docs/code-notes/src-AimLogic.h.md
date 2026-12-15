# Comments from src/AimLogic.h

Every comment taken out of `src/AimLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

AimLogic.h - [Debug] bLogAim: where a shot was aimed against where it hit. Pure sums, tested (tests/AimTests.cpp).

**Line 9**, before `struct Miss`:

A hit measured against a line: how far along the line it is, and how far off it to the line's right and up, in the line's units;
and the same off as angles seen from the line's start, in degrees. Right is level; up is square to the line and to right, so a
line pointed upwards has its up tilted back.

**Line 21**, before `inline Miss Measure(const math::Vec3& a_from, const math::Vec3& a_way, const math::Vec3& a_hit)`:

a_from and a_way (any length) give the line, a_hit where the shot hit. The world's up is +z. A line straight up or down has no
level right: the world's +x stands in.

**Line 39**, before `inline math::Vec3 WayOf(float a_z, float a_x)`:

The way a shot goes for the game's launch angles: heading a_z from north (+y) towards east (+x), pitch a_x down. HandLogic's
AnglesFor, the other way round.
