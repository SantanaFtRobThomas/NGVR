# Comments from tests/MathTests.cpp

Every comment taken out of `tests/MathTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "MathLogic.h"`:

MathTests.cpp - frames and rotations: tracking space into the game, camera rotation from a gaze.

**Line 14**, before `Gaze g = GazeOf(Mat3{});`:

Identity tracking rotation: looking along -z in tracking space is north in the game.

**Line 22**, before `const float c = 0, s = 1;  // cos 90, sin 90`:

Turning the head 90 degrees to the left (about tracking +y) makes the forward -x in tracking, which is west.

**Line 23**, after `const float c = 0, s = 1;`: cos 90, sin 90

**Line 29**, before `const float c30 = std::cos(Rad(30)), s30 = std::sin(Rad(30));`:

Looking up 30 degrees (about tracking +x): forward gains +y in tracking, which is +z (up) in the game.

**Line 36**, before `const CameraAxes conventions[]{ CameraAxes{ 2, 3, 1 }, CameraAxes{ 1, 3, -2 }, CameraAxes{ -3, 2, 1 } };`:

CameraRotation: whatever the node's axis convention, applying the result to the local forward axis gives the gaze.

**Line 38**, before `{`:

The default convention must be right-handed (forward x up = right), or CameraRotation is a reflection.

**Line 48**, before `const Mat3 I = Mul(M, Transpose(M));`:

orthonormal

**Line 53**, before `CHECK(Near(Mul(RotZ(Rad(90)), Vec3{ 1, 0, 0 }), { 0, 1, 0 }));`:

RotZ turns east towards north.

**Line 56**, before `{`:

The raw projection's vertical names are swapped: its "top" is the lower plane (the Quest 2's values through ALVR).

**Line 60**, after `{`: The cull's view holds both eyes, and the margin goes outwards on every side.

**Line 70**, before `auto tangentAt = [](const EyeTangents& e, const ImagePoint& p) { return e.left + p.u * (e.right - e.left); };`:

Parallel lines of sight at any infinite depth: the same direction (no divergence) in both eyes.

**Line 78**, before `const float depth = 2.0f;`:

At a finite depth the two lines of sight meet at that depth, straight ahead of the head.

**Line 86**, before `CHECK(Near(nl.v, nr.v));`:

Vertically, the point is at the same height in both eyes, on the axis measured down from the upper plane.

**Line 92**, after `{`: The play space.

**Line 97**, before `const math::Mat3 rightTurn = math::FromColumns({ 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 });`:

A head turned 90 degrees right: its forward is +x. Its matrix's columns are its axes: right +z, up +y, back -x.

**Line 100**, before `const auto ahead = math::Mul(math::Mul(math::RotY(q), rightTurn), math::Vec3{ 0, 0, -1 });`:

RotY of that yaw takes its forward back to -z: the anchor's own direction is straight ahead.

**Line 104**, before `const auto a = math::AnchorAt(1, 2, I);`:

Anchored at (1, 2) facing -z, heading north: a step right is east, a step forward (-z) is north.

**Line 110**, before `o = math::OffsetInWorld(a, 1, 1, q, 70);`:

The same forward step with the player heading east goes east.

**Line 113**, before `const auto b = math::AnchorAt(0, 0, rightTurn);`:

Anchored facing +x (the room's right): a step along +x is forward. Heading north: north.

**Line 117**, before `o = math::OffsetInWorld(b, 0, 1, 0, 1);`:

A step along +z, facing +x, is to the right: east.

**Line 120**, before `float x = 0, y = 1;`:

A stick pushed forward relative to something facing right of the player is a push to the player's right.

**Line 124**, after `x = 1; y = 0;`: and its right is the player's back

**Line 129**, before `CHECK(Near(Mul(RotX(Rad(90)), Vec3{ 0, 0, -1 }), { 0, 1, 0 }));`:

RotX of a positive pitch tips forward up, and up back.

**Line 134**, before `const Mat3 turns[]{ Mat3{}, RotZ(Rad(40)), RotX(Rad(170)), RotY(Rad(175)), RotZ(Rad(178)), Mul(RotX(Rad(100)), RotZ(Rad(120))) };`:

A rotation survives being a quaternion, however it's turned (each branch of QuatOf).

**Line 140**, before `const Quat a = QuatOf(RotZ(Rad(10))), b = QuatOf(RotZ(Rad(70)));`:

Slerp ends where it should, and the middle of a turn is half of it.

**Line 145**, before `const Quat far = QuatOf(RotZ(Rad(170))), over = QuatOf(RotZ(Rad(-170)));`:

The short way round, and two nearly equal rotations don't divide by nothing.

**Line 151**, before `CHECK(SmoothTurnStep(0.1f, 0.15f, 90.0f, 0.1f, 0.05f) == 0.0f);`:

Smooth turn: nothing in the deadzone, the full speed at full stick, half past the deadzone gives half, left is negative,
and a long gap counts as the cap.

**Line 163**, before `CHECK(CameraStateListed("bleedout,furniture", 11) && CameraStateListed("bleedout,furniture", 9));`:

[Camera] sFirstPersonStates: numbers or names, any case, spaces optional; nothing else matches.
