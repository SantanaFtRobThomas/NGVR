# Comments from tests/BorrowTests.cpp

Every comment taken out of `tests/BorrowTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "BorrowLogic.h"`:

BorrowTests.cpp - the matrix that takes a left-eye pixel to the right eye, and the first person's zone.

**Line 12**, before `static void Projection(float* a_p, float a_sx, float a_sy, float a_ox, float a_oy)`:

The game's projection, row vectors: x and y scaled, the frustum's offset in the third row, which ends (x y 1 1), and (0 0 -3 0) under
it: depth 0 three units out, 1 at infinity.

**Line 22**, before `static Mat4 View(double a_yaw)`:

World to view, row vectors: the view's right, up and forward axes as the columns.

**Line 35**, before `static Ndc Project(const float* a_viewProj, const float* a_pos, const double* a_point)`:

A world point through one eye: normalised device coordinates and depth.

**Line 50**, before `{`:

Inverting.

**Line 61**, before `float projL[16], projR[16];`:

Depth and distance.

**Line 69**, before `const double yaw = 0.5236;`:

Two eyes 4.42 units apart along the view's right axis, looking 30 degrees round.

**Line 83**, before `const double fwd[3]{ std::sin(yaw), std::cos(yaw), 0 };`:

Points near and far land in the right eye where the right eye's own projection puts them, and come back.

**Line 98**, before `{`:

Infinity, depth 1: no parallax, only the frustums' difference, the left's offset less the right's.

**Line 105**, before `const int w = 2000, h = 2200;`:

The shift at the left eye's centre, in pixels: at infinity the frustums' difference; nearer, the eyes' distance over the depth, to
the left, as the right eye sees a near thing further left.

**Line 121**, before `{`:

bBorrowEdgeParts: the rows a ball spans in an eye looking along +y with z up, tangents 1 either way, 1000 by 2000 pixels.

**Line 125**, before `Ball ahead{ { 0, 10, 0 }, 1 };`:

A ball dead ahead, 10 out, radius 1: tangents within 1/9 either way, rows 1000 -+ 111.1, columns up to 555.6.

**Line 129**, before `CHECK(!EdgeRows(&ahead, 1, eye, ew, eh, 600, 0).Any());`:

Its picture doesn't reach column 600, so nothing; with 5 rows either side it's 5 wider.

**Line 133**, before `Ball off{ { 6, 9, 4 }, 2.5 };`:

The picture's bound holds every point of the ball: sample its surface and check each lands inside.

**Line 144**, before `Ball two[2]{ { { 9, 10, 5 }, 1 }, { { -3, 10, -5 }, 1 } };`:

Two balls: the union of their rows. One left of column 900 counts for nothing.

**Line 151**, before `Ball above{ { 0, 10, 30 }, 1 };`:

Above the view: nothing. Over the near plane at the eye's height and right of it: from the near plane out it spans every row.

**Line 157**, before `Ball behind{ { 3, -10, 0 }, 2 }, tooNear{ { 3, 0.2, 0 }, 0.5 }, elbow{ { 3, 0.5, -10 }, 2 }, leftOf{ { -5, 0.5, 0 }, 2 };`:

Behind the eye, or nearer than the near plane all through: nothing. Over the near plane but well below the eye, an elbow: nothing,
as what of it is past the near plane is below the view. Left of the eye, over the near plane: it doesn't reach column 500.

**Line 162**, before `Ball cut{ { 2, 1.5, -3 }, 2.5 };`:

A ball over the near plane: every point of it past the plane lands inside its rows.

**Line 176**, before `EyeView turned;`:

A turned eye: the same ball moved with it lands on the same rows.

**Line 185**, before `{`:

BoxBalls: a blade 60 long, 6 wide and 1 thick is ten balls along it, each holding its tenth; a cube is one; none past a_most.

**Line 195**, before `for (double x : { -3.0, 0.0, 3.0 })`:

Every point of the box is in a ball.
