# Comments from src/ShapeLogic.h

Every comment taken out of `src/ShapeLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

ShapeLogic.h - a mesh's size from its vertices as the game keeps them on the CPU: the box round a tri shape's points in its own frame.
Tested in tests/ShapeTests.cpp.

The layout is a BSGraphics::VertexDesc (CommonLibF4's BSGraphics.h): the stride is the low four bits times 4, an attribute's offset is
(desc >> (4 * attribute + 2)) & 0x3C with the position attribute 0, and the flags are desc >> 44, VF_VERTEX 0x1, VF_SKINNED 0x40 and
VF_FULLPREC 0x400. Without VF_FULLPREC a position is three half floats. The 10mm's shapes agree: flags 0x1b, stride 20, and each
vertex buffer's size is its vertex count times 20 (run shp4).

**Line 21**, before `inline float HalfToFloat(std::uint16_t a_half)`:

An IEEE half float as a float.

**Line 27**, after `if (exponent == 0) value = std::ldexp(static_cast<float>(mantissa), -24);`: subnormal

**Line 38**, after `bool          full = false;`: float positions, not half

**Line 39**, after `bool          valid = false;`: has positions, and they fit in the stride

**Line 40**, after `bool          hasUv = false;`: has texture coordinates, two half floats at uv, and they fit in the stride

**Line 43**, before `inline Layout LayoutOf(std::uint64_t a_desc)`:

The texture coordinates are attribute 1 (VF_UV 0x2): (desc >> 6) & 0x3C. A terminal's monitor, flags 0x3b, stride 24, has them at
8 (run trm4: 'Screen:0', desc 0x3b00005430206).

**Line 58**, before `inline void UvAt(const std::uint8_t* a_data, const Layout& a_layout, std::uint32_t a_index, float& a_u, float& a_v)`:

Vertex a_index's texture coordinates. The caller has checked hasUv and that it's in the buffer.

**Line 67**, before `inline math::Vec3 PositionAt(const std::uint8_t* a_data, const Layout& a_layout, std::uint32_t a_index)`:

Vertex a_index's position, from a_data laid out as a_layout. The caller has checked it's in the buffer.

**Line 81**, before `struct Box`:

An axis-aligned box. Empty until it has a point.

**Line 97**, before `void Merge(const Box& a_other)`:

a_other's points, as if each were added.

**Line 106**, before `[[nodiscard]] float Nearest() const`:

How far its nearest point is from the origin (0 inside it).

**Line 115**, before `template <class F>`:

Each of a_count vertices in a_size bytes at a_data, to a_each. None if the layout has no positions or the buffer is short; points that
aren't finite, or are further than a_far from the origin, are left out. How many were given.

**Line 132**, before `inline Box BoundsOf(const std::uint8_t* a_data, std::size_t a_size, std::uint32_t a_count, const Layout& a_layout, float a_far = 1.0e5f)`:

The box round them.

**Line 140**, before `inline std::vector<char> PartsInBoxes(const std::vector<math::Vec3>& a_points, const std::vector<std::uint16_t>& a_indices, const std::vector<Box>& a_`:

[Throw] sPinParts: a mesh's parts, each the triangles joined by a shared corner or by corners at the same place (a texture's seam
splits a corner in two), and of those the parts whose every corner is inside one of the boxes. One flag a triangle, 1 for those.
Several boxes, for a pin whose shank runs through the fuse head: one box round the ring and the shank would hold the head too.

**Line 157**, before `std::vector<std::uint32_t> byX(n);`:

Along x, so a corner is held against those beside it only: the incendiary grenade's 2586 each against each is 3.3 million pairs.
