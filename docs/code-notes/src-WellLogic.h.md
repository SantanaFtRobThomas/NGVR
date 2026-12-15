# Comments from src/WellLogic.h

Every comment taken out of `src/WellLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "ArmLogic.h"`:

WellLogic.h - a held magazine against the gun ([Reload] bCollide), with no game in it. Tested in tests/WellTests.cpp.

Measured ([Reload] bMeasureShapes), the gun is a box round each of its parts and the held magazine a box round its points; it can't
enter a part except up the well (MoveAgainst, below). Otherwise the gun is two capsules: its grip, round the line a seated magazine fills, and its slide and barrel. The held magazine is a capsule
down its own length from its top. It's pushed out of both, unless it's lined up with the well and its top is near the well's line:
then it goes up that line and nowhere else, straightening onto it as it goes in. What the last call gave (Memory) keeps the way in
to the mouth: a magazine is taken into the well only if it was in it or below the mouth before, so one pushed through the grip's
side isn't caught, and it's kept on the side it came from: pushed out there, and held there when the hand goes through to up to
twice the capsule's reach past the gun's line. A hand further past than that, or round an end, takes it.
Everything is in the gun's frame (+y to the muzzle, +z up), in units.

**Line 28**, before `inline void Nearest(const Vec3& p1, const Vec3& q1, const Vec3& p2, const Vec3& q2, float& a_s, float& a_t)`:

The nearest points of the segments p1 to q1 and p2 to q2, as fractions along each.

**Line 45**, before `struct Box3`:

---- Boxes ([Reload] bMeasureShapes) ----
The gun as a box round each of its parts and the held magazine as the box round its points, each in its own axes, so a long or a
drum magazine is its own size. The 10mm's magazine is 15.7 units long with its origin in its middle (run shp6), so a line from its
origin down missed its upper half.

**Line 50**, before `struct Box3`:

An oriented box: its middle, its axes as a turn's columns, and half its size along each.

**Line 58**, before `inline Box3 BoxOf(const Vec3& a_lo, const Vec3& a_hi, const Mat3& a_turn, const Vec3& a_at, float a_scale = 1)`:

The box a_lo to a_hi in a frame turned a_turn, its origin at a_at, scaled a_scale.

**Line 68**, before `inline float Reach(const Box3& b, const Vec3& a_axis)`:

How far a box reaches from its middle along a unit axis.

**Line 75**, before `inline int PartingAxes(const Box3& a, const Box3& b, Vec3 (&a_out)[15])`:

The axes that can part two boxes: each one's three, and the cross of each pair. How many.

**Line 100**, before `inline Vec3 PushOut(const Box3& a_m, const Box3& a_g, const Box3* a_was, float a_gap)`:

a_m out of a_g, as little as will do: along an axis a_was (where it was before) was clear of a_g on, back to that side, so it can't
be pushed through; with none (a_was was in it too, or there's no a_was), along the axis they overlap least on. The move: zero if
they're apart. a_gap is kept between them.

**Line 110**, before `const float push = Reach(a_m, a_axis) + Reach(a_g, a_axis) + a_gap - a_side * math::Dot(math::Sub(a_g.centre, a_m.centre), a_axis);`:

How far a_m goes along -a_side * a_axis to leave a_g on a_side of it, a_gap apart.

**Line 129**, before `inline std::size_t DropSeatParts(std::vector<Box3>& a_parts, const Box3& a_seated)`:

[Reload] bSeatClearsParts, cells only: the parts the cell overlaps where it sits seated are the slot's own pieces, or a part whose box
reaches over the slot (the automatic plasma rifle's receiver, over its cell). Left out, they can't push it out of its slot on its way
in. a_parts keeps the rest, in order; the count left out.

**Line 139**, before `inline float MouthAtParts(const Box3* a_parts, std::size_t a_count, const Box3& a_seated, const Vec3& a_top, const Vec3& a_down,`:

[Reload] bWellMouthAtParts: where the well opens. How far down its line from seated the magazine's origin is when its top has
just cleared the parts round its seat (the parts its seated box a_seated overlaps): 0 if none does. A pistol's grip holds its
magazine to the bottom, so this is about its length; a rifle's long magazine hangs below the receiver, and this is where the
receiver ends: the Handmade's 30-round magazine is 13.3 units long and the parts round its seat end 4.5 down (the user
couldn't reload it, 2026-11-16; in the harness, lined up 8 units down, hm0 never took it in and hm1 did). a_lo, a_hi its box
in its own axes, a_ownDown its way out.

**Line 165**, after `Vec3  top;`: where a seated magazine's top is

**Line 168**, after `float length = 8;`: a seated magazine's length, so the grip it fills runs from top to top + down * length

**Line 169**, after `bool  barrel = false;`: the slide and barrel's line is known

**Line 174**, after `float straightenShare = 0.3f;`: it's straight on the line by this share of its length in

**Line 175**, before `bool  straightenRoll = false;`:

[Reload] bWellStraightensRoll: by that share it's also rolled about the line to how it sits seated, seatedTurn (in the gun's
axes), not only its length straightened. A box magazine goes in one way round: WE2's WH-77 LSW's, which goes in from the
gun's left, was drawn going in a quarter turn about the line from its seat, its body 2 to 4 cm back and down of where it sits
(the user's weapon test of 10 December, 16:00:43). Not for a cell: bCellEitherEnd and bCellAnyRoll draw one in turned.

**Line 181**, before `bool  straightAtOnce = false;`:

[Reload] bCellGoesInStraight: taken in, it's drawn as it sits seated at once (seatedTurn, its length and its roll), however
it's held and however far up the line it was taken. A cell is taken in up to fCellCatchUnits above its mouth, where the
share above hadn't begun: WE2's XM73's coil, taken 8 units up and 30 degrees turned, slid down the line tilted as it was
held (the user's weapon test of 12 December, 14:46:26: "it goes in at 45 degrees from the right").

**Line 186**, before `bool  fromAnySide = false;`:

[Reload] bCellFromAnySide: taken in wherever the hand came from, not only coming down the line from beyond the mouth (cameUp
below). The XM73's coil sits on top of the gun; brought in from the side at the gun's height, it was pushed off the gun's parts
3.6 to 12 units and never taken (the same test).

**Line 190**, before `const Box3* parts = nullptr;    // the gun's parts, in its frame`:

Measured: with these, the capsules aren't used. "top" above is then the magazine's origin, wherever that is in it, and length
how far it goes from seated to clear of the mouth.

**Line 192**, after `const Box3* parts = nullptr;`: the gun's parts, in its frame

**Line 195**, after `float gap = 0.1f;`: kept between it and the parts

**Line 196**, after `float step = 0.5f;`: the most it moves at once on its way to the hand

**Line 197**, after `float letGo = 14;`: a hand this far from where the magazine is held back takes it at once, if it's clear there

**Line 198**, after `float mouth = 0;`: [Reload] bWellMouthAtParts: how far down the line it's taken in from (MouthAtParts); 0 = length

**Line 201**, before `inline const Vec3 kOwnDown{ 0, 0, -1 };`:

A magazine's length, top to bottom, in its own axes, as most guns' are.

**Line 204**, before `inline float ExtentAlong(const Vec3& a_lo, const Vec3& a_hi, const Vec3& a_way)`:

How long a box is along a way (unit length), in its own axes: each side's length times how much of the way runs along it. A way
slanted across two sides with signs that differ, as the Minigun's drum's (0.06 -0.86 0.51: back and up, as the game's reload
takes it out), counts both: the dot of the box's diagonal with it took one from the other, 4.2 units for the drum's 37.1.

**Line 213**, before `inline Vec3 FarthestFace(const Vec3& a_lo, const Vec3& a_hi)`:

The way a magazine runs from its origin, from its box in its own axes: towards the face farthest from the origin. A box magazine
runs down from its top (-z: the 10mm's reaches 14.95 down against 3.86 up); the Pipe's, on its side, runs out along -x (3.78 against
2.74, magpose's pmag-facts.txt and run pp2). Ties go to -z, then the order below.

**Line 226**, before `inline Vec3 HeldPoint(float a_units, const Vec3& a_lo, const Vec3& a_hi)`:

[Reload] fHeldAtMiddleUnits: the point of a magazine the reload holds it by, turns it about and runs up the well, in its own axes,
from its box: its origin, 0, which on the game's guns is in it or at its top (0.49 units out at most, the Chinese Grenade
Launcher's), or the box's middle where the origin is more than a_units outside it (Combined Arms' Steyr AUG's, 15.6 in front of
it). a_units 0: always the origin.

**Line 241**, after `Vec3  top;`: where the magazine's top goes

**Line 243**, after `Mat3  placedTurn;`: its rotation after that turn

**Line 245**, after `float depth = 0;`: in the well: how far its top is from seated, along the line

**Line 246**, after `float pushed = 0;`: out of it: how far the gun pushed it

**Line 247**, after `float along = 0, aside = 0, degrees = 0;`: where the hand had it against the well's line: up it from seated, off it, turned from it

**Line 248**, after `float roll = 0;`: in the well: how far the hand has it rolled about the line from how it sits seated, in degrees

**Line 251**, before `struct Memory`:

What the last call gave, for the next. Not known: the first, with nothing to go by.

**Line 256**, after `Mat3 turn = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });`: measured: its rotation

**Line 259**, before `inline Vec3 MoveAgainst(const Gun& g, const Vec3& a_top, const Mat3& a_turn, const Memory& a_last)`:

Measured: the held magazine on its way from where it was to where the hand has it, a_step at a time, pushed out of each part it
meets back to the side it was on (PushOut). A step that would still leave it in a part it wasn't in goes nowhere. Where it ends up,
turned as the hand has it.

**Line 268**, before `bool clear = true;`:

The hand far from where it's held back: it goes to the hand if it's clear of the gun there, and stays held back if not.

**Line 300**, before `inline void EndForEnd(const Vec3& a_ownDown, const Vec3& a_middle, Mat3& a_turn, Vec3& a_origin)`:

[Reload] bCellEitherEnd: a magazine turned end for end about its middle, so a near-symmetric cell can go in its far end first.
a_turn and a_origin: its rotation and origin on the gun's frame; a_middle: its middle in its own axes. The turn is half a turn about
an axis across a_ownDown, so its own down comes out reversed and its middle stays where it was.

**Line 317**, before `inline int RoundAxis(const Vec3& a_lo, const Vec3& a_hi, float a_share)`:

A round magazine's length: the own axis (0 x, 1 y, 2 z) its box is round about, its other two widths within a_share of each other
and its own more than a_share off them; -1 for none, or more than one (a cube). The Flamer's propellant tank, 7.3 by 13.3 by 7.2 in
its axes (the user's log, 2026-11-22 23:35), is round about y; the Gatling Laser's core, 5.4 by 5.4 by 14.3, about z.

**Line 335**, before `inline bool RollToWell(const Vec3& a_axis, const Vec3& a_ownDown, const Vec3& a_middle, const Vec3& a_wellDown, const Vec3& a_seatedAxis, bool a_eithe`:

A round magazine looks the same at any roll about its length: a_turn (its own axes into the gun's) and a_origin turned about the
line along a_axis through a_middle (both in its own axes) to the roll that brings its own down nearest the well's line, a_wellDown.
With a_eitherEnd, first end for end when its length points against a_seatedAxis (its length seated, in the gun's axes). False,
and nothing changed, when its own down runs within 30 degrees of its length (a roll changes nothing) or the well's line does.

**Line 355**, after `const Vec3 d = math::Mul(math::Transpose(turn), a_wellDown);`: the well's line in its own axes

**Line 363**, after `Mat3 roll;`: about a, from u to p

**Line 372**, before `inline Placed CollideTurned(const Gun& g, const Vec3& a_top, const Mat3& a_turn, const Memory& a_last = {})`:

a_top and a_turn: the held magazine's top and its rotation where the hand has it, its length along a_turn * g.ownDown.

**Line 392**, after `const float mouth = g.mouth > 0 ? std::min(g.mouth, g.length) : g.length;`: bWellMouthAtParts: where the gun's parts end

**Line 393**, after `const bool cameUp = g.fromAnySide || !a_last.known || a_last.inWell || lastAlong >= mouth - g.magazineRadius;`: in it, or at the mouth or below

**Line 395**, before `const bool held = g.parts && a_last.known && a_last.inWell && pastMouth && along >= -g.catchRadius && aside <= g.letGo;`:

Measured, the well is a hole in the gun's parts: once in, it stays on the line until its top is out of the mouth, however it's
turned, unless the hand goes right off.

**Line 405**, after `const Mat3 rest = math::Mul(g.seatedTurn, math::Transpose(math::Mul(straight, a_turn)));`: what's left once straight: about the line

**Line 428**, before `bool sided = false;`:

The side it was on, if it was outside: so it can't be pushed or carried through to the other.

**Line 449**, before `const Vec3 line = math::Normalized(math::Sub(a_to, a_from));`:

On the gun's line: out sideways from it, whichever way is across it.

**Line 466**, before `inline Placed Collide(const Gun& g, const Vec3& a_top, const Vec3& a_axis, const Memory& a_last = {})`:

The same with its length, a_axis, in place of its rotation: turned the least way from g.ownDown.

**Line 472**, before `inline bool CopyOf(const Vec3& a_lo, const Vec3& a_hi, const Vec3& a_magLo, const Vec3& a_magHi, float a_slack)`:

[Reload] bHideMagazineCopies: a part of the gun outside its magazine is a copy of it when its box, in the magazine's axes, is the
seated magazine's: every side within a_slack of the magazine's. The MK18's Quick magazines carry a second magazine on WeaponExtra3,
MagSecond, its box the same as Mag's on WeaponMagazine to 0.05 units, for the game's reload to swap in: left there, it showed in
the gun with the magazine out (the user's weapon test of 10 December, 16:05:03). Only inside the box, or most of its length, took
in parts that aren't the magazine in 816 builds of the user's guns (copysweep): the M1911's and TT-33's night sights (0.7 and 1.3
off at a side), Combined Arms' AKM magwells, the Gamma Gun's glow, the Mk.76's receiver.

**Line 489**, before `inline Memory Seated(const Vec3& a_top, const Mat3& a_turn) { return { true, true, a_top, a_turn }; }`:

A magazine sitting in the gun, as the last call would have left it: so the next takes it up the well.

**Line 492**, before `inline float PullBack(float a_along, float a_offset, float a_length)`:

[Reload] bPullOut: a magazine pulled out of the well by a hand that took it a_offset further out along the line than it sits
(negative: further in). How far back up the line to put it from where the hand would have it, a_along out from seated (negative:
down it): all of a_offset as the hand takes it, so it starts where it sat, and none once the hand is where it would have it at the
mouth, a_length out, so it has caught up with the hand as it leaves the well, without a jump either way. Never further in than it sat.
