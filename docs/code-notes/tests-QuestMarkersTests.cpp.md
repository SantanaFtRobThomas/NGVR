# Comments from tests/QuestMarkersTests.cpp

Every comment taken out of `tests/QuestMarkersTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "QuestMarkersLogic.h"`:

QuestMarkersTests.cpp - a quest marker in the world: along the line to its target, no further than its limit, the same angle across at
any distance, upright and facing the head; the gaze's angle; the picture; the type list.

**Line 23**, after `{`: A target 10 m ahead and up a little: on its line, 10 m off, 2 degrees across, facing the head.

**Line 30**, after `const math::Vec3 normal = math::Cross(p.right, p.up);`: towards the viewer

**Line 32**, after `CHECK(Near(p.right.y, 0) && Near(math::Length(p.right), 1) && p.right.x > 0.99f);`: level, to the right as the head sees it

**Line 35**, after `{`: 100 m away: hung at 25 m on the same line, so the same angle across.

**Line 44**, after `{`: By default its point, not its middle, is on the line: the middle kPointBelowMiddle of its height above it.

**Line 50**, after `{`: On the head: none. Straight above: still a frame.

**Line 56**, before `CHECK(Near(GazeDegrees(head, level, { 0, 1.6f, -5 }), 0, 1e-2f));`:

The gaze: straight ahead 0, to the side 90, behind 180, 10 degrees off.

**Line 62**, before `CHECK(Chevron(0.5f, 0.18f + 0.07f) > 0.99f);          // in the top stroke`:

The picture: the stroke on the top edge and on the sides, hollow in the middle, nothing outside or below the point.

**Line 67**, after `{`: [QuestMarkers] bUserShapes: the user's drawings (MarkerShapes.h). The filled one: its stem, its body, the notch above the body.

**Line 74**, after `CHECK(Shape(fp, fc, fn, 0.1f, 0.1f, 0) < 0.01f);`: outside

**Line 76**, before `float bottom = 0, left = 1, right = 0;`:

The stem's foot is the picture's point, as Chevron's: its bottom middle at (0.5, 0.86).

**Line 80**, before `const auto* hp = markers::kHollowMarkerPoints.data();`:

The hollow one, as drawn (even-odd, its 1-unit outline) and as NGVR draws it (the outer edge, a band 0.06 inside).

**Line 86**, after `CHECK(Shape(hp, hc, 1, 0.40f, 0.40f, 0, 0.06f) < 0.01f);`: NGVR's: still hollow 9 in from the edge

**Line 93**, after `CHECK(Near(Chevron(0.3f, 0.6f), Chevron(0.7f, 0.6f)));`: mirrored

**Line 95**, before `CHECK(Diamond(0.5f, 0.86f - 0.08f) > 0.99f);          // just above the bottom point`:

The enemy picture: the stroke at its four points' edges, hollow in the middle, its point where the chevron's is.

**Line 102**, after `CHECK(Near(Diamond(0.3f, 0.6f), Diamond(0.7f, 0.6f)));`: mirrored

**Line 105**, before `const auto types = TypesOf("1, 2,3");`:

The type list.

**Line 111**, before `CHECK(Near(FlatMetres(0, 0, 300, 400, 70), 500.0f / 70.0f));`:

[QuestMarkers] bPlayerMarkerLabel: the distance on the ground, whatever the heights; its text in steps.

**Line 118**, after `{`: The label under a marker: the same facing, its top under the marker's point, its middle under the marker's.
