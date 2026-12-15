# Comments from tests/SeatTests.cpp

Every comment taken out of `tests/SeatTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SeatLogic.h"`:

SeatTests.cpp - SeatLogic.h: the seat view's feet over the game's jumps, and bFadeIntoSitting's alpha.

**Line 15**, after `{`: The first update shows where the view was, whatever the target; then the gap eases out at the speed given.

**Line 23**, after `{`: fur0's way in: the head as it was before the move, then 48 units on at once. The view doesn't jump, and the 48 ease out in

**Line 24**, before `seat::Glide g;`:

about 0.7 s at 70 units a second.

**Line 38**, after `{`: fur0's way out: a stale frame 38 units off, then the head 2.2 units from the seated place. The view stays within a step of

**Line 39**, before `seat::Glide g;`:

the seated place through both, and only the 2.2 is left to ease out.

**Line 54**, after `{`: The body's own movement, about a unit an update, is followed, not eased.

**Line 65**, after `{`: bFadeIntoSitting's alpha: out over the fade in phases 1 and 3, back in over it in 2 and 4, none at 0.
