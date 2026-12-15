# Comments from tests/WellTests.cpp

The comments taken out of `tests/WellTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "WellLogic.h"`:

WellTests.cpp - a held magazine against the gun: pushed out of it, or taken up the well.

**Line 13**, before `static float FromSegment(const Vec3& p, const Vec3& a, const Vec3& b)`:

How far a point is from a segment.

**Line 21**, before `static float Apart(const Vec3& top, const Vec3& axis, float length, const Vec3& a, const Vec3& b)`:

The least distance between the magazine's length and a segment.

**Line 43**, after `{`: Nearest points: crossing segments meet in their middles; parallel ones take the first's start.

**Line 53**, after `{`: Far from the gun: left where the hand has it.

**Line 59**, after `{`: Lined up at the mouth, a little to one side: taken onto the well's line, not yet turned.

**Line 64**, after `{`: Further in: straight on the line once it's straightenShare of its length in.

**Line 68**, before `const Placed half = Collide(g, { 0, 0, -(8 - 0.15f * 8) }, Tilted(10));`:

Half way to straight at half of that.

**Line 74**, after `{`: Pushed past the seat: it stops seated.

**Line 78**, after `{`: Past the mouth it may lean twice as far and stay in; at the mouth that lean keeps it out.

**Line 82**, after `{`: Against the grip's side, lined up, from beside it: pushed off, never caught, even pushed right through.

**Line 97**, before `CHECK(Collide(g, { 1.8f, 0, -4 }, g.down).inWell);`:

Knowing nothing, a top that near the line is taken in.

**Line 100**, after `{`: From below the mouth, in one step up to the middle of the grip: in the well.

**Line 104**, before `CHECK(Collide(g, { 3.5f, 0, -3 }, g.down, Remember(p)).inWell);`:

In it, the hand can wander twice the catch off the line and it stays; further, and it's out.

**Line 109**, after `{`: Turned across at the mouth: it can't go in, and is kept off the grip's end.

**Line 116**, after `{`: Into the slide from the side: pushed out of it, and not into the grip.

**Line 122**, after `{`: Right on the gun's line, parallel: pushed out sideways, whichever way.

**Line 131**, after `{`: A box's middle and half sizes, turned and moved.

**Line 137**, after `{`: Overlap: apart, touching inside, and two corners that only a cross axis parts.

**Line 142**, before `CHECK(!Overlap(a, BoxOf({ -1, -1, -1 }, { 1, 1, 1 }, turned, { 2.5f, 0, 0 })));`:

Turned 45 degrees about z, its edge reaches sqrt(2) along x: clear at 2.5, in at 2.3.

**Line 146**, after `{`: Pushed out: the least way with nothing to go by; back to the side it was on when there is.

**Line 153**, after `CHECK(Near(back, { 2.0f, 0, 0 }));`: back out on the right, though left is nearer

**Line 175**, before `const auto sweep = [&](Memory& a_mem, const Vec3& a_from, const Vec3& a_to, int a_frames, const Mat3& a_turn, bool& a_everIn, bool& a_everInside) {`:

A hand moving from a_from to a_to over a_frames frames, the magazine turned a_turn; the last placing.

**Line 186**, after `{`: Far off: where the hand has it.

**Line 190**, after `{`: From beside the grip straight across it, its upper half at the grip and the receiver: held on the side it came from, all the way

**Line 191**, before `Memory mem;`:

to past the far side, and never in the well.

**Line 199**, before `p = sweep(mem, { -5, 0, -4 }, { -10, 0, -4 }, 10, none, in, inside);`:

The hand further across, still within the let-go: still there.

**Line 202**, before `p = sweep(mem, { -10, 0, -4 }, { -12, 0, -4 }, 4, none, in, inside);`:

Further: the hand takes it, clear on the far side.

**Line 206**, after `{`: From beside, down and round the grip's end, and up the far side: it goes round, nothing in the way.

**Line 215**, after `{`: From below, lined up: up the well and seated.

**Line 223**, after `{`: From below, a little off the line: stopped under the grip; brought onto the line, taken in.

**Line 232**, before `p = sweep(mem, { 1.0f, 0, -10 }, { 8.0f, 0, -10 }, 10, none, in, inside);`:

In the well the hand goes off sideways: it stays on the line until it's out of the mouth.

**Line 235**, before `p = sweep(mem, { 8.0f, 0, -10 }, { 8.0f, 0, -20 }, 20, none, in, inside);`:

Drawn down out of the mouth, the hand still off to the side: free, and pushed nowhere it shouldn't be.

**Line 239**, after `{`: Beside the grip, turned so its length would go into it: pushed back out on its side, not through.

**Line 248**, after `{`: Held back by a big part with the hand deep in it, past the let-go: still held back. The hand right through and clear: taken.

**Line 264**, after `{`: The old call, with an axis, on the boxes: the same.

**Line 268**, after `{`: bPullOut: pulled from the well, it starts where it sat and has caught up with the hand as it leaves the mouth (15 out).

**Line 274**, before `CHECK(PullBack(-7, -7, 15) == -7);`:

Taken by a hand further in than it sits (measured, pull1: 7 in): seated as it's taken, caught up at the mouth.

**Line 279**, before `for (const float offset : { 3.0f, -7.0f, 10.0f, -10.0f }) {`:

Where it's drawn, a_along - PullBack, is never further in than seated, never goes backwards as the hand goes out, and is the
hand's own at the mouth.

**Line 293**, after `{`: ExtentAlong: the Minigun's drum's box (28.9 by 24.02 by 28.9, measured) along the way its reload takes it out, back and up.

**Line 300**, after `{`: The way a magazine runs, from its box: down for a box magazine, out to the side for the Pipe's.

**Line 309**, after `{`: fHeldAtMiddleUnits: held by its origin where that's in the magazine or near it, by its box's middle where it's well outside.

**Line 318**, after `{`: A magazine that loads from the side takes the well as one that loads from below, turned: the same reach, offset and turn.

**Line 337**, after `{`: A round magazine's length: the Flamer's tank round about y, the Gatling Laser's core about z, a 10mm magazine and a cube none.

**Line 343**, after `{`: bCellAnyRoll: a tank that goes in from the gun's right (its own x), round about its length (y), held rolled 90 degrees about it.

**Line 360**, before `const Mat3 back = math::Mul(rolled, math::FromColumns({ 1, 0, 0 }, { 0, -1, 0 }, { 0, 0, -1 }));`:

End for end as well (its length to the muzzle reversed): only with bCellEitherEnd, about its middle.

**Line 371**, before `Mat3 t4 = rolled;`:

A core whose own down is its length: a roll changes nothing, so none is made.

**Line 377**, before `const Vec3 own{ 0, 0, -1 }, middle{ 0, 0, -4 };`:

bCellEitherEnd: end for end about its middle, its own down reversed, the middle kept; twice is where it began.

**Line 388**, before `Gun cg;`:

Held upside down under a well whose line is straight down: out; turned end for end, it goes in.

**Line 401**, after `{`: bWellStraightensRoll: the WH-77 LSW's magazine, in from the gun's left (its own -x), its box off its line (y 1.0 to 4.7, z -2.4

**Line 402**, before `Gun lsw;`:

to -0.6), held rolled a quarter turn about the line. In deep, it's drawn as it sits seated, its box where the seated one is.

**Line 419**, before `const float a = math::Rad(20);`:

Rolled and turned 20 degrees off the line as well: in deep, as seated all the same.

**Line 425**, before `const Placed atMouth = CollideTurned(lsw, { -10.6f, 0, 0.3f }, rolled);`:

At the mouth, none of the turn yet; held as seated, nothing to turn.

**Line 430**, before `lsw.seatedTurn = rolled;`:

A seat turned on the gun (the magazine's own axes not the gun's): the same, to that seat.

**Line 437**, before `const Vec3 lo{ -1.17f, -2.86f, -10.95f }, hi{ 1.21f, 3.84f, 3.84f };`:

a receiver part that reaches outside it.

**Line 439**, after `CHECK(CopyOf(lo, hi, lo, hi, 0.25f));`: MagSecond, MagTapeSecond and MagBullet together

**Line 443**, before `CHECK(!CopyOf({ -1.0f, -2.2f, -6.5f }, { 1.1f, 2.0f, 2.8f }, { -0.7f, -1.9f, -6.7f }, { 0.8f, 2.7f, 3.1f }, 0.25f));`:

The M1911's night sights in its magazine's box (copysweep): 0.91 of it on every axis, but 0.7 off at its top.

**Line 447**, after `{`: bCellGoesInStraight and bCellFromAnySide: the XM73's coil, on top of the gun, its well's line up (its own z), 5.3 long, taken

**Line 448**, before `Gun xm;`:

8 units off the line (fCellCatchUnits) and turned up to 45 degrees (the user's INI of 12 December).

**Line 471**, before `Memory beside;`:

From the side at the gun's height, 3 up the line, below the mouth (5.3): pushed aside off, taken on.

**Line 481**, before `const auto turnedBy = [](float a_deg) { const float r = math::Rad(a_deg); return math::FromColumns({ std::cos(r), 0, -std::sin(r) }, { 0, 1, 0 }, { st`:

The user's own refused tries (play log 2026-12-12 14:46:17.9 and 14:46:23.5), each after a frame against the gun below the
mouth: 3.8 below the seat, 3.3 off, 13 degrees (after 4.5 up, 8.3 off); 0.4 up, 1.5 off, 18 degrees (after 3.3 up, 6.5 off).

**Line 498**, after `{`: bSeatClearsParts: a part over the slot, that the seated cell overlaps, holds it back on its way down; left out, it goes in.

**Line 517**, after `{`: bWellMouthAtParts: a rifle's long magazine (13 long, its origin 2 below its top) under a receiver whose box ends 2 below the seat.

**Line 518**, before `const Mat3 I = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });`:

The parts end where the origin is 4 down; brought up from 7 down, lined up, it's taken in only with the mouth there.
