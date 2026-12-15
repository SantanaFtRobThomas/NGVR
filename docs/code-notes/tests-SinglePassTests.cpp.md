# Comments from tests/SinglePassTests.cpp

Every comment taken out of `tests/SinglePassTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SinglePassLogic.h"`:

SinglePassTests.cpp - [Debug] iSinglePassTest's comparison: a side target twice an eye's width against each eye's reference.

**Line 16**, before `void Put(std::vector<std::uint8_t>& a_img, int a_pitchPixels, int a_x, int a_y, std::uint32_t a_v)`:

24-bit depth with a stencil byte on top, 4 bytes a pixel

**Line 29**, before `Put(side, 2 * W, 2, 1, 1000); Put(left, W, 2, 1, 1000);`:

left half: the same depth at (2,1), one unit off at (3,1); the reference alone at (15,3), the side alone at (0,0)

**Line 34**, before `Put(side, 2 * W, W + 5, 2, 2000); Put(right, W, 5, 2, 2000);`:

right half: (5,2) of the right eye is the side's (W+5,2)

**Line 36**, after `Put(side, 2 * W, 5, 2, 9999);`: the left half's (5,2) isn't the right eye's

**Line 57**, before `std::vector<std::uint8_t> side(2 * W * H * 8, 0), ref(W * H * 8, 0);`:

8 bytes a pixel (a half-float RGBA), the right half

**Line 62**, after `at(side, 2 * W, W + 0, 0)[3] = 7; at(ref, W, 0, 0)[3] = 7;`: equal

**Line 63**, after `at(side, 2 * W, W + 1, 0)[0] = 8; at(ref, W, 1, 0)[0] = 7;`: within 1

**Line 64**, after `at(side, 2 * W, W + 2, 0)[5] = 20; at(ref, W, 2, 0)[5] = 7;`: 13 off

**Line 74**, before `void Components()`:

16-bit components: one step across a byte's edge is one step; a half float's sign at a tiny value is rounding, 1 against 1.01 isn't

**Line 81**, after `put16(side, 0, 0x00FF); put16(ref, 0, 0x0100);`: pixel 0 of the left half

**Line 82**, after `put16(side, 4, 0x1000); put16(ref, 4, 0x1003);`: pixel 1: 3 steps

**Line 88**, before `std::fill(side.begin(), side.end(), static_cast<std::uint8_t>(0));`:

half floats: +tiny against -tiny (0x0001 and 0x8001), and 1.0 (0x3C00) against 1.0107 (0x3C0B)
