# Comments from src/PaletteLogic.h

Every comment taken out of `src/PaletteLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

PaletteLogic.h - [Workshop] bPalette's pure logic: where a point is on the off-hand palette, which of its buttons that is, and when a
fingertip's poke presses one. No game types; tests/PaletteTests.cpp.

**Line 13**, before `struct OnPanel { float u = 0, v = 0, depth = 0; };`:

A point in the panel's own terms: u from its left and v from its top, 0..1 across it, and how far it is in front of it in metres,
towards the side it faces (where its picture is seen from). Behind it is below 0.

**Line 28**, before `inline int ButtonAt(float a_u, float a_v, int a_count, float a_gap)`:

The buttons stack top to bottom, a row each, a_gap of a row between two (half of it at each edge). Which one a point is on; -1 for
none, off the panel or in a gap.

**Line 39**, before `inline std::pair<float, float> ButtonMiddle(int a_index, int a_count)`:

Button a_index's middle, as u and v.

**Line 45**, before `inline constexpr float kNear = 0.1f;`:

A poke: the fingertip going from in front of the panel to on it or behind it between two frames, where it crosses inside a button.
The crossing is found on the line between the two, so a quick poke in and out again in one frame still counts if it ended behind.
A press disarms it until the tip is a_release in front again or off the panel's edges, so resting on a button presses it once.
Only from in front: a tip coming through from behind, past the hand, presses nothing. A tip more than kNear from the panel on
either side isn't poking it (a tracking jump), so it presses nothing either.

**Line 53**, after `bool    have = false;`: last holds the tip's last frame

**Line 59**, after `int pressed = -1;`: the button pressed this frame, -1 for none

**Line 60**, after `int over = -1;`: the button the tip is over, within a_hover in front of it, -1 for none

**Line 80**, before `inline void ControllerFor(const ui::PanelPose& a_pose, const math::Vec3& a_point, float a_depth, const math::Vec3& a_tip, math::Vec3& a_pos, math::Mat`:

Where the poking controller is, and how it's turned, for its fingertip (a_tip, in its own axes: x right, y up, z back) to be a_depth
in front of a_point on the panel, pointing straight in. For [Debug] sFakeInput's RP entries.

**Line 88**, before `inline math::Vec3 PointAt(const ui::PanelPose& a_pose, float a_u, float a_v)`:

The point at u, v on the panel.
