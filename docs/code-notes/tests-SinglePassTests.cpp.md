# Comments from tests/SinglePassTests.cpp

The comments taken out of `tests/SinglePassTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SinglePassLogic.h"`:

SinglePassTests.cpp - [Debug] iSinglePassTest's comparison: a side target twice an eye's width against each eye's reference.

**Line 29**, before `Put(side, 2 * W, 2, 1, 1000); Put(left, W, 2, 1, 1000);`:

left half: the same depth at (2,1), one unit off at (3,1); the reference alone at (15,3), the side alone at (0,0)

**Line 34**, before `Put(side, 2 * W, W + 5, 2, 2000); Put(right, W, 5, 2, 2000);`:

right half: (5,2) of the right eye is the side's (W+5,2)

**Line 74**, before `void Components()`:

16-bit components: one step across a byte's edge is one step; a half float's sign at a tiny value is rounding, 1 against 1.01 isn't
