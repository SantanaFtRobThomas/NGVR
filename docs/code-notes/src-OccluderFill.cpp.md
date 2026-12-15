# Comments from src/OccluderFill.cpp

Every comment taken out of `src/OccluderFill.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "OccluderFill.h"`:

OccluderFill.cpp - see OccluderFill.h.

The game's function (ID 2319582, 0x142263990 in 1.11.240), its one caller the occluder loop in ID 2319587 (+0x10b1):
  bool Fill(Buffer* this, const float* a_min, const float* a_max)
projects a box's screen rectangle onto the 128x128 grid of 16-bit depths at this+0x30 and raises each cell under it to the box's
depth. Its constants, read from the game below: 1.0 (ID 4585305), 128.0 (2335379), 0.5 (4585301), -0.5 (4585484), -65534.0 (2396134).
  x0 = trunc((min.x + 1) * 0.5 * 128), 0 if negative;  y0 the same from min.y
  x1 = 1 - trunc((max.x + 1) * -0.5 * 128), at most 128;  y1 the same from max.y
  none if x0 >= x1 or y0 >= y1 or 0 > max.z (a NaN goes on, as the game's comiss does)
  d = 1 - trunc(max.z * -65534), at most 0xffff (signed, wrapping as the game's 32-bit sub), kept as its low 16 bits
  each cell in rows y0..y1-1, columns x0..x1-1 becomes the larger of it and d (unsigned)
The game raises one cell a step, four to a loop (cmp, cmovae, store), and that loop was 4.7% of the render thread's samples at the
user's settings in Diamond City (prh1, the blocks at 0x142263b00 and 0x142263b40). Here eight cells a step with SSE2. Raising a
cell is the same however often it's done, so a row's last eight overlap the eight before.

**Line 34**, before `inline float Add(float a, float b) { return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b))); }`:

One single-precision step each, as the game's addss, mulss and cvttss2si: no contraction into a fused multiply-add.

**Line 93**, before `std::atomic<std::uint64_t> g_checked{ 0 }, g_differed{ 0 }, g_cells{ 0 };`:

[Debug] bOccluderFillCheck: each call also made into a copy of the grid as it was, and the game's own result compared with it.

**Line 137**, before `static constexpr std::uint8_t kHead[]{ 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x18, 0xF3, 0x0F, 0x10, 0x02, 0x4D, 0x8B, 0xD`:

The whole function as 1.11.240 has it (0x250 bytes from 0x142263990 less its rip-relative constants' displacements, which are
checked by reading the constants they point at): any other code and the hook stays out.
