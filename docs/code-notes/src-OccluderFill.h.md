# Comments from src/OccluderFill.h

The comments taken out of `src/OccluderFill.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

OccluderFill.h - [Game] bFastOccluderFill: the game's occlusion grid (128x128 16-bit depths, built each render from boxes that hide
what's behind them) filled eight cells a step instead of one, the same cells to the same values. [Debug] bOccluderFillCheck makes
both at every call and logs any cell that differs.
