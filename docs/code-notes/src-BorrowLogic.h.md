# Comments from src/BorrowLogic.h

Every comment taken out of `src/BorrowLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

The sums behind [Stereo] bBorrowRightEye, kept free of the game and of D3D so they can be tested.

The right eye takes from the left eye the pixels the left eye saw. The left eye's depth says where each of its pixels is; one matrix
takes that pixel, in the left eye's clip space, to the right eye's, and the same in reverse finds what to sample. The renderer's
matrices are row major for row vectors (v * M), depth 0 at the near plane and 1 at infinity, and its view-projection leaves out the
camera's position: it takes a point relative to the eye.

**Line 37**, before `inline bool Invert(const Mat4& a_m, Mat4& a_out)`:

Gauss-Jordan with partial pivoting. False if the matrix is singular.

**Line 64**, before `inline Mat4 Translation(double a_x, double a_y, double a_z)`:

Moves a point by (x, y, z), for row vectors.

**Line 72**, before `inline bool EyeToEye(const float* a_viewProjFrom, const float* a_posFrom, const float* a_viewProjTo, const float* a_posTo, Mat4& a_out)`:

A point in one eye's clip space, as (x, y, depth, 1) in normalised device coordinates, to the other eye's clip space: undo the
first eye's view-projection, which gives the point relative to that eye; move it to be relative to the other eye; apply that
eye's view-projection. False if the first view-projection can't be undone.

**Line 87**, after `bool   ok = false;`: in front of the eye

**Line 102**, before `inline double DepthAt(const float* a_proj, double a_z) { return (a_proj[10] * a_z + a_proj[14]) / (a_proj[11] * a_z); }`:

The depth a projection gives a point a_z units along the view, and the reverse: the clip z is P22 z + P32 and w is P23 z.

**Line 106**, before `struct Shift`:

Where, in pixels of an a_width x a_height eye, something at the centre of the first eye's view and a_depth deep lands in the other eye,
less where it was: x to the right, y down.

**Line 122**, before `struct Zone`:

The first person draws at its own depth, too near to say where it is, so the right eye can't borrow there and the left eye's
first person can't say where the right eye's will be. What can be said: something the left eye saw from a_zNear units out to
infinity lands in the right eye between these shifts. The right eye draws for itself every pixel in its rows, from the left eye's
first person's leftmost column plus `left` to its rightmost plus `right`, and `rows` rows either side.

**Line 144**, before `struct EyeView`:

[Stereo] bBorrowEdgeParts. The left eye can't say where the right eye's first person is past the left eye's right edge: a blade held
up and out to the right is seen there by the right eye alone, in rows the left eye's first person never reaches. So the parts are
found where they're drawn, as balls, and put through the right eye.

**Line 163**, before `inline RowSpan EdgeRows(const Ball* a_balls, int a_count, const EyeView& a_eye, int a_width, int a_height, int a_fromColumn, int a_rowsEither,`:

The rows of an a_width by a_height eye that any ball's picture spans, a_rowsEither more either side, counting only the balls whose
picture reaches column a_fromColumn or further right. A ball's picture is bounded, not traced: its tangents can't go past the
nearest and furthest of it. What's nearer the eye than a_nearest, the near plane, isn't drawn, so a ball reaching past it counts
from there: an elbow beside the head, behind the eye, is no part of the picture.

**Line 179**, after `if (z + r < a_nearest) continue;`: all of it nearer than the near plane, or behind the eye

**Line 197**, before `inline int BoxBalls(const double a_lo[3], const double a_hi[3], Ball* a_out, int a_most)`:

A box, from a_lo to a_hi on its own frame, as balls that hold all of it: cut along its longest side into pieces no longer than
its second longest, at most a_most, each piece's ball round its corners. A blade's ball is then about its width, where one ball
round it all would be half its length. The count made.
