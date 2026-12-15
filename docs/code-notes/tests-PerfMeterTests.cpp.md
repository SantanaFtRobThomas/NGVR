# Comments from tests/PerfMeterTests.cpp

The comments taken out of `tests/PerfMeterTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PerfMeterLogic.h"`:

PerfMeterTests.cpp - [PerfMeter]'s figures: no reprojections at a held rate, the right count when frames run long or one hitches,
those at menus and loading screens apart, the window kept to 30 s, means over the last frames, the nearest DLSS mode, the meter's
fill and colour bands.

**Line 27**, before `Presents p;`:

14.3 ms frames at 72 Hz: 30 s holds 2160 refreshes and 2098 frames, so 62 shown again.

**Line 38**, before `Presents p;`:

A held rate with one 250 ms frame: 17 refreshes without a new frame.

**Line 49**, before `Presents p;`:

A held rate, a menu opened at 5 s with a 250 ms frame 0.4 s later (17 refreshes without a new frame), a loading screen's
300 ms frame at 12 s (20.6), and a 250 ms hitch in play at 20 s (17): 55 in all, 38 at menus.

**Line 69**, before `Presents q;`:

Nothing near a change: none at menus.
