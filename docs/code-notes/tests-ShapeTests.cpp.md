# Comments from tests/ShapeTests.cpp

Every comment taken out of `tests/ShapeTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ShapeLogic.h"`:

ShapeTests.cpp - half floats, the vertex layout, and a shape's box from its vertices.

**Line 21**, before `CHECK(HalfToFloat(0x3C00) == 1.0f);`:

Halves: 1, -2, 0.5, 65504 (the largest), the smallest subnormal, zero and minus zero, infinity.

**Line 31**, before `const Layout gun = LayoutOf(0x1b00000430205ull);`:

The 10mm's descriptor (run shp4): flags 0x1b, stride 20, positions at 0, halves.

**Line 34**, before `const Layout full = LayoutOf((0x401ull << 44) | 0x9);`:

Full precision: flag 0x400, stride 9 * 4.

**Line 37**, before `CHECK(!LayoutOf(0x1aull << 44 | 0x5).valid);`:

No positions, or a stride too short for them: not valid.

**Line 41**, after `{`: Three half vertices at stride 20: the box round them.

**Line 50**, before `CHECK(BoundsOf(data.data(), data.size() - 1, 3, gun).Empty());`:

A buffer shorter than the count says: nothing.

**Line 52**, before `PutHalf(&data[20 + 0], 0x7C00);`:

A vertex that isn't finite is left out.

**Line 56**, after `{`: Full-precision floats at stride 16.

**Line 68**, after `{`: A terminal's monitor (trm4, 'Screen:0'): flags 0x3b, stride 24, positions at 0, uv at 8; a vertex's uv read back.

**Line 78**, before `CHECK(!LayoutOf(0x1ull << 44 | 0x0000000000000306ull).hasUv);`:

No VF_UV: none to read.

**Line 82**, after `{`: PartsInBox: a ring (two triangles sharing an edge) inside the box, a body (two triangles joined only by a seam's twin corner)

**Line 83**, before `using ngvr::math::Vec3;`:

with one corner outside it. Only the ring's triangles are taken.

**Line 85**, after `const std::vector<Vec3> points{ { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 },`: the ring, 0-3

**Line 86**, after `{ 5, 0, 0 }, { 6, 0, 0 }, { 5, 1, 0 }, { 6, 0, 0 }, { 9, 9, 9 }, { 6, 1, 0 } };`: the body, 4-9, 5 and 7 twins

**Line 90**, before `const auto all = PartsInBox(points, idx, { -1, -1, -1 }, { 10, 10, 10 });`:

The seam's twin joins the body's halves: without the far corner, all of it is taken.

**Line 93**, before `const auto half = PartsInBox(points, idx, { 4, -1, -1 }, { 7, 2, 1 });`:

A box round the body's first half alone takes nothing of it, as the twin ties it to the far corner.

**Line 96**, before `const auto box = [](Vec3 a_lo, Vec3 a_hi) { Box b; b.lo = a_lo; b.hi = a_hi; return b; };`:

PartsInBoxes: a part goes if one box holds all of it. Two boxes that share a part between them don't take it.

**Line 106**, after `{`: Box::Nearest and Merge ([Reload] fMagazineShapeReachUnits): the M249's spent belt link 57 units out and 28 down (m249w) is

**Line 107**, before `Box link;`:

about 63 from the origin at its nearest; a box round the origin is 0; merged boxes keep both and count every point.
