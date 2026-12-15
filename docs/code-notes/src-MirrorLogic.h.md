# Comments from src/MirrorLogic.h

Every comment taken out of `src/MirrorLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "SideLogic.h"`:

MirrorLogic.h - [Hands] bMirrorByShape: something held in the right hand, held in the left as it looks in a mirror. The hands are mirror
images, but a model can't be one of itself: so its hold is reflected across the hands and then back in a plane the model is the same
either side of, which leaves a turn, and it looks in the left hand as it does in the right. Which plane that is comes from the model's own
triangles: of 103 melee models most are the same either side of their z, not the x NGVR had taken for all of them.
No game types; tested in tests/MirrorTests.cpp. tools/magpose/web/ngvrmath.js has a port, checked by tools/magpose/test/run.sh.

**Line 19**, before `struct Plane`:

The points p with n.p = d, on the frame a hold places. Its x, through its origin: what a gun is the same either side of.

**Line 24**, after `float off = 0;`: units the model is from its own reflection there (root mean square, what the sampling alone gives taken off)

**Line 28**, before `inline hands::Xform OtherHand(const hands::Xform& a_hold, const Plane& a_plane = {})`:

A hold (a model's frame on one hand's bone) for the other hand's bone: across the bones, whose z run against each other
(SideLogic.h, MirrorHandOnGun), and back in the model's plane. A turn, not a reflection, and its own inverse.

**Line 36**, before `const Vec3 e[3]{ reflected({ 1, 0, 0 }), reflected({ 0, 1, 0 }), reflected({ 0, 0, 1 }) };`:

The columns of a_hold.r times the reflection, which is the same read by row or by column.

**Line 43**, before `inline math::Mat3 OtherFinger(const math::Mat3& a_turn)`:

A finger joint's turn on one hand, for the same joint on the other: the hands are mirror images across their bones' z.

**Line 60**, before `struct Eigen { double value[3]; P vector[3]; };`:

A symmetric 3x3's eigenvalues, least first, and their vectors (Jacobi's way).

**Line 64**, after `std::array<P, 3> v{ P{ 1, 0, 0 }, P{ 0, 1, 0 }, P{ 0, 0, 1 } };`: rows: the vectors

**Line 82**, before `struct Cloud`:

Points over the triangles, evenly by their area, the same ones every time, along the model's longest side so the nearest is found fast.

**Line 88**, before `std::size_t Nearest(const P& a_p, double& a_far) const`:

The point nearest a_p, and its distance squared.

**Line 144**, before `inline double OffOf(const Cloud& a_few, const Cloud& a_many, const P& a_n, double a_d)`:

How far a_few, reflected, are from a_many, root mean square: the few per cent a lever or a pin is of a grenade count, as a share of
them within some distance wouldn't have them.

**Line 152**, before `inline void Refine(const Cloud& a_few, const Cloud& a_many, P& a_n, double& a_d, int a_rounds)`:

The plane near a_n, a_d that fits best: each point paired with the one nearest its reflection, the worst pairs left out, and the
plane that suits the pairs, again.

**Line 177**, after `constexpr double kEndsSwapped = 4;`: units of being off that a plane across the model's long way is charged: it would swap its two ends

**Line 178**, after `constexpr double kAsGood = 0.05;`: units better than its own x a plane has to be to be taken

**Line 180**, before `template <class Index>`:

The plane a model is most nearly the same either side of, from its triangles on the frame its hold places. Not found with no triangles.

**Line 186**, after `std::vector<Index> kept;`: the triangles with corners to read

**Line 209**, before `P mid{};`:

Its middle, which any plane it's the same either side of goes through, and its long way, if it has one.

**Line 235**, after `double floor = 0, far = 0;`: how far apart the two samplings of the one surface are
