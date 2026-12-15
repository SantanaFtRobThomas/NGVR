# Comments from tests/MeleeTests.cpp

Every comment taken out of `tests/MeleeTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "MeleeLogic.h"`:

MeleeTests.cpp - swing speed, damage by speed, and one blow to a swing.

**Line 22**, before `CHECK(Near(TipSpeed(was, { { 0, 0, 0 }, { 2, 10, 0 } }, 0.1f), 20));`:

The tip moved 2 in a tenth of a second.

**Line 24**, before `CHECK(Near(TipSpeed(Carried(was, { 2, 0, 0 }, {}, 0), { { 2, 0, 0 }, { 2, 10, 0 } }, 0.1f), 0));`:

The whole player moved that far: no swing at all.

**Line 26**, before `CHECK(Near(TipSpeed(was, { { 0, 0, 0 }, { 2, 10, 0 } }, 0), 0));`:

No time gone: no speed, rather than infinity.

**Line 28**, before `const float quarter = 3.14159265f / 2;`:

A snap turn takes the bat round with you: a quarter turn anticlockwise about (0, 0, 0) from y to -x, which is no swing either.

**Line 34**, before `const Segment round = Carried(was, {}, { 0, 10, 0 }, quarter);`:

Round the pivot, not the world's origin.

**Line 38**, before `const Segment both = Carried(was, { 0, 5, 0 }, { 0, 5, 0 }, quarter);`:

Walked and turned in one frame: walks first, then turns about where the camera is now.

**Line 49**, before `CHECK(Near(DamageScale(50, 100, 300, 0.5f, 1.5f), 0.5f));`:

Outside the range it stays at the ends.

**Line 52**, before `CHECK(Near(DamageScale(100, 100, 100, 0.5f, 1.5f), 1.5f));`:

A range of nothing doesn't divide by nothing.

**Line 58**, after `CHECK(!c.Take(7, 10.2f, 0.5f));`: the same swing, still passing through

**Line 59**, after `CHECK(c.Take(8, 10.2f, 0.5f));`: someone else in the way

**Line 60**, after `CHECK(c.Take(7, 10.6f, 0.5f));`: the next swing

**Line 62**, after `{`: Joints sized to the skeleton: only off 1, and only where the middle joint shows the ragdoll's grown-up size.

**Line 65**, after `unsized.push_back(0.26f);`: sbj8's Sturges at 0.8: 17 joints 20 to 26 % apart

**Line 72**, after `sized.push_back(0.29f);`: sized already: only the shoulders, with the pose
