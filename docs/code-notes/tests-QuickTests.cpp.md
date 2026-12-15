# Comments from tests/QuickTests.cpp

Every comment taken out of `tests/QuickTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "QuickLogic.h"`:

QuickTests.cpp - the quick menu's wheel (QuickLogic.h).

**Line 11**, after `{`: Eight slots, as PALM's: 0 at twelve o'clock, clockwise with y down, 2 at three o'clock.

**Line 17**, after `CHECK(HitSector(0, -0.2f, 0.31f, 0.49f, 8) == -1);`: inside the ring

**Line 18**, after `CHECK(HitSector(0, -0.6f, 0.31f, 0.49f, 8) == -1);`: outside it

**Line 19**, before `const float edge = ngvr::math::Rad(22.5f);`:

On the edge between 0 and 1 (22.5 degrees clockwise of twelve): neither.

**Line 22**, before `CHECK(HitSector(0, -0.2f, 0.14f, 0.29f, 3) == 0);`:

Three sections: 0 at twelve, 1 at four o'clock, 2 at eight.

**Line 27**, after `CHECK(HitSector(0, -0.2f, 0.14f, 0.29f, 1) == 0);`: one section has the whole ring

**Line 29**, after `{`: A sector's middle is where its hit is.

**Line 36**, after `{`: The whole wheel.

**Line 45**, after `{`: The favourites round the wheel: every quick key once, the cross's arms in their quarters.

**Line 50**, after `CHECK(FavouriteName(kFavouriteAt[0]) == "Up 2");`: twelve o'clock

**Line 51**, after `CHECK(FavouriteName(kFavouriteAt[3]) == "Right 2");`: three o'clock

**Line 52**, after `CHECK(FavouriteName(kFavouriteAt[6]) == "Down 2");`: six o'clock

**Line 53**, after `CHECK(FavouriteName(kFavouriteAt[9]) == "Left 2");`: nine o'clock

**Line 55**, before `CHECK(HitSector(0.4f, 0, kItemsInner, kItemsOuter, kFavourites) == 3);`:

a point at three o'clock on the items' ring is sector 3 of twelve

**Line 58**, after `{`: Pages: eight fit; nine take two pages of seven and "More".

**Line 68**, after `p = PageOf(9, 2);`: wraps

**Line 74**, after `{`: [Quick] sSections.

**Line 80**, after `{`: Forms as plugin|id.
