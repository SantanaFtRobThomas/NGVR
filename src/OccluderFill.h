// OccluderFill.h - [Game] bFastOccluderFill: the game's occlusion grid (128x128 16-bit depths, built each render from boxes that hide
// what's behind them) filled eight cells a step instead of one, the same cells to the same values. [Debug] bOccluderFillCheck makes
// both at every call and logs any cell that differs.
#pragma once

namespace ngvr::occluderfill
{
    void Install();   // at load; nothing unless one of the two is on and the game's code is as 1.11.240 has it
}
