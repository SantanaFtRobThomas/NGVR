# Comments from src/TerminalLogic.h

Every comment taken out of `src/TerminalLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

TerminalLogic.h - a terminal's monitor as the laser meets it: the glass's triangles in its own axes, where a line first meets them, and
the point on the picture there. Tested in tests/TerminalTests.cpp.

The game draws a terminal's menu into the monitor's texture whole: TerminalMenu's movie fills its 1752x1400 buffer (run trm4: viewport
at (0 0), size 1752x1400), and the glass's texture coordinates are close to a flat projection of it, u along the glass's x and v down
its z (trm4's 'Screen:0': u = 0.035 x + 0.508 to 0.001, v = -0.044 z + 0.487 to 0.010). They run a little past 0 to 1 at the edges,
under the bezel.

**Line 22**, after `std::vector<std::array<float, 2>>        uv;`: one per point

**Line 23**, after `std::vector<std::array<std::uint16_t, 3>> triangles;`: indices into points

**Line 29**, after `float u = 0, v = 0;`: the texture's coordinates there

**Line 33**, before `inline GlassHit HitGlass(const Glass& a_glass, const math::Vec3& a_from, const math::Vec3& a_along)`:

The nearest triangle of a_glass ahead of a_from along a_along, either face, and its texture coordinates there by the triangle's
weights (Moller and Trumbore's test). Triangles with an index out of range are skipped.

**Line 72**, before `inline bool PointAtUv(const Glass& a_glass, float a_u, float a_v, math::Vec3& a_out)`:

The point of a_glass, in its own axes, whose texture coordinates are a_u, a_v: the first triangle that holds them in its coordinates,
by its weights there. For the harness's aim at a point of the picture (sFakeInput's RG). False if none holds them.

**Line 99**, before `inline float UvSpan(const std::vector<std::array<float, 2>>& a_uv)`:

How much of the texture a shape's coordinates span, u's range times v's: the monitor's glass spans it all, a button sharing its
texture a little of it (TerminalOnCordedPrewar.nif's 'button001:0', 0.05 against the glass's 1.06).

**Line 111**, before `inline bool IsScreenTexture(std::string_view a_path)`:

Does a texture's path name the Pip-Boy's screen, whatever the case and slashes? Every terminal's glass in Fallout4 - Meshes.ba2 has
textures\AnimObjects\PipBoy\PipBoyScreen_d.dds, which the game draws the menu's screen over (35 terminal meshes, 2026-11-12).
