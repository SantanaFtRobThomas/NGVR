# Comments from tests/CameraBlockTests.cpp

Every comment taken out of `tests/CameraBlockTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "CameraBlockLogic.h"`:

CameraBlockTests.cpp - the right eye's camera block made from the left eye's, against both eyes' blocks as the game made them
(one frame at Sanctuary, cfc1, logged by [Debug] bLogFrameConstants).

**Line 53**, before `float Worst(const std::vector<float>& a_made, const std::vector<float>& a_right, bool a_previous = false)`:

The largest difference over the made parts. The log has six figures: 5e-6 is half its last digit near 1.

**Line 65**, after `const float dOx = kRight[4][2] - kLeft[4][2];`: -0.1398536: the eyes' offsets, nominal +-0.0699

**Line 69**, before `CHECK(std::fabs(made[8 * 4] - right[8 * 4]) < 5e-6f && std::fabs(made[8 * 4] - left[8 * 4]) > 0.1f);`:

rows 8, 16, 17, 20 and the unjittered 37 moved, and by the game's amounts

**Line 74**, before `const auto withLast = MakeRight(left, dOx, 0, dPos, &made);`:

the previous frame's rows from the right eye's last made block: here the camera is still, so this one

**Line 81**, after `CHECK(MakeRight(left, dOx, 0, dPos, &shortLast)[31 * 4] == left[31 * 4]);`: too short: not used

**Line 82**, before `for (int row = 0; row < kRows; ++row)`:

the parts not made stay the left's

**Line 108**, after `CHECK(out[31 * 4] == right[31 * 4] && out[36 * 4] == right[36 * 4]);`: the previous rows only with a last block

**Line 112**, after `PutMade(small, out.data(), true);`: too short: nothing written
