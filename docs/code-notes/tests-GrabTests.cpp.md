# Comments from tests/GrabTests.cpp

Every comment taken out of `tests/GrabTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "GrabLogic.h"`:

GrabTests.cpp - holding a thing in the hand.

**Line 29**, before `const Xform hand = At(1, 2, 3, 0.7f), thing = At(4, -1, 2, -0.3f);`:

Taken and not moved, it's where it was.

**Line 36**, before `const Xform flat = At(0, 0, 0), ahead = At(1, 0, 0);`:

The hand turns a quarter about z: what was a metre along x from it is now a metre along y.

**Line 43**, before `const Xform big = At(0, 0, 0, 0, 1.3f);`:

A scaled bone doesn't scale what's held.

**Line 53**, before `const Xform now = At(0, 0, 0), wanted = At(1, 0, 0);`:

The target's a metre along x with the same rotation: the same velocity whatever the centre's offset.

**Line 59**, before `const float turn = 1.5707964f;`:

A half-turn about z with the origin staying put: a centre off to one side has to travel, to where the origin says it should be.

**Line 67**, before `v = Servo({}, now, At(10, 0, 0), 0.1f, 5);`:

Capped, and the direction stays.

**Line 75**, after `CHECK(Near(Gap({ 0.5f, 0, 0 }, {}, 1), 0));`: inside

**Line 83**, after `CHECK(Near(Pointing({}, { 1, 0, 0 }, { 50, 0, 0 }, 10), -1));`: beyond the reach

**Line 85**, before `const float c6 = std::cos(6 * 0.017453292f);`:

fPullRadiusUnits: within the cone, or within the radius of the line; off the line by so much.

**Line 89**, after `CHECK(Near(PullOffLine({}, { 0, 1, 0 }, { 0, 100, 20 }, 420, c6, 21), 20));`: 20 units off, within 21

**Line 91**, after `CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, -50, 1 }, 420, c6, 21) < 0);`: behind

**Line 92**, after `CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, 500, 0 }, 420, c6, 21) < 0);`: beyond the reach

**Line 94**, before `const Xform held = At(0, 0, 0, 1.5707964f);`:

Its centre of mass ends up at the palm, whichever way round it's held.

**Line 102**, before `CHECK(Near(TowardHead({ 0, 0, 2 }, { 0, 0, -1 }, { 0, 0, 0 }), 2));`:

Toward the head counts, away from it is negative, across it is nothing.

**Line 107**, after `CHECK(Near(TowardHead({ 1, 1, 1 }, { 1, 2, 3 }, { 1, 2, 3 }), 0));`: the hand at the head: no direction, no flick

**Line 108**, before `CHECK(Near(FlickSpeed(0.5f, 1.4f, true), 1.4f));`:

bFlickUp: the faster of toward the head and up; off, only toward the head.

**Line 113**, before `CHECK(Near(FlickSpeed(0.5f, 0.2f, false, 1.6f, true), 1.6f));`:

bFlickAway: away from the thing too, only when it's on.

**Line 117**, before `Recent hand;`:

From the hand's recent places, as Update reads it: 0.2 m toward the head in 0.1 s is 2 m/s.

**Line 121**, before `for (int i = 11; i <= 30; ++i) hand.Push(i * 0.01f, { 0, 0, -0.3f });`:

Held still a while after: no flick.

**Line 127**, after `CHECK(StepFlick(true, true, 1.2f, 1.2f) == FlickStep::kWait);`: the least itself isn't enough

**Line 128**, after `CHECK(StepFlick(false, true, 5.0f, 1.2f) == FlickStep::kCancel);`: let go first, even mid-flick

**Line 129**, after `CHECK(StepFlick(true, false, 5.0f, 1.2f) == FlickStep::kCancel);`: the thing's gone

**Line 134**, before `const math::Vec3 from{ 0, 0, 0 }, to{ 10, 0, 2 };`:

From where it set off to the hand, raised at the middle by the height, on the line at both ends.

**Line 140**, after `CHECK(Near(ArcPoint(from, to, 2, 3), to));`: held to the ends

**Line 142**, after `CHECK(Near(ArcPoint(from, to, 0.5f, 0), math::Vec3{ 5, 0, 1 }));`: no height: the straight line

**Line 143**, before `CHECK(Near(ArcSeconds(100, 0, 500), 0.2f));`:

Its time: the straight line's with no height; a quarter of the span high is about 15% longer (a parabola's is 14.8%).

**Line 151**, before `float ratio = 0;`:

The long side of a box, and how many times the next it is: a wine bottle's bounds.

**Line 155**, after `CHECK(LongSide({ 0, 0, 0 }, { 4, 4, 4 }, ratio) == 0 && Near(ratio, 1));`: a cube: no long side to speak of

**Line 156**, after `CHECK(LongSide({ 0, 0, 0 }, { 0, 7, 0 }, ratio) == 1 && ratio > 1e6f);`: a stick with no thickness

**Line 158**, before `const math::Vec3 z{ 0, 0, 1 };`:

The least turn onto a line, either way along it.

**Line 161**, after `CHECK(Near(math::Mul(TurnOnto({ 0, 0, -1 }, z), math::Vec3{ 0, 0, -1 }), math::Vec3{ 0, 0, -1 }));`: already on it, backwards: no turn

**Line 162**, after `CHECK(Near(math::Mul(TurnOnto({ 0.1f, 0, -1 }, z), math::Vec3{ 0, 1, 0 }), math::Vec3{ 0, 1, 0 }));`: nearer backwards: a small turn, about y

**Line 165**, after `CHECK(Near(math::Dot(math::Column(r, 0), math::Column(r, 1)), 0) && Near(math::Length(math::Column(r, 2)), 1));`: still a rotation

**Line 167**, before `CHECK(Near(GripLine(1, 0), math::Vec3{ 0, 0, 1 }) && Near(GripLine(0, 0), math::Vec3{ 0, 0, -1 }));`:

The grip line: through the fist, z; the left bone's z is the other way; tilted toward the fingers.

**Line 171**, before `const math::Mat3 along = math::FromColumns({ 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 });   // its z is the hand's x`:

A bottle along the hand (its z on the hand's x) is turned to lie along the grip line; turned already, it's left.

**Line 172**, after `const math::Mat3 along = math::FromColumns({ 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 });`: its z is the hand's x

**Line 183**, before `CHECK(Near(MouthAt({ 0, 0, 100 }, { 0, 1, 0 }, { 0, 0, 1 }, 7, 7), math::Vec3{ 0, 7, 93 }));`:

In front of the head and below it, along the head's own axes: tilted back, the mouth goes up and forward with it.

**Line 188**, before `const math::Mat3 upright = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });`:

A wine bottle's bounds, upright at (10, 0, 0): its side, its top, inside, and turned on its side and scaled.

**Line 194**, after `const math::Mat3 lying = math::FromColumns({ 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 });`: its z along the world's -x

**Line 195**, after `CHECK(Near(BoxGap({ 10 - 50 - 4, 0, 0 }, lying, { 10, 0, 0 }, 2, lo, hi), 4));`: twice the size, its top 50 out, 4 beyond it

**Line 196**, after `CHECK(Near(BoxGap({ 10 - 20, 0, 6 + 1 }, lying, { 10, 0, 0 }, 2, lo, hi), 1));`: beside it, 1 off its side

**Line 198**, before `float held = 0;`:

The time at the mouth builds while it's there and steady, and starts again when it leaves or moves fast.

**Line 212**, before `const math::Mat3 flat = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });`:

A stimpak's bounds (11 by 24 by 2), lying along the world's y at (0, 0, 0), against a forearm along x 10 above it.

**Line 217**, before `CHECK(Near(IntoAngle({ 0, 1, 0 }, {}, { -20, 0, 12 }, { 20, 0, 12 }), 90, 0.01f));`:

Its long side, y, against an axis above it: across it, 90; pointed at it, 0; at 45, 45; either end alike.

**Line 227**, before `FingerChain c;`:

A finger along x from 5 ahead of the hand, joints 3 and 2 long and a tip 2 past, each joint closing 90 degrees about z: x toward y.

**Line 236**, after `p = FingerPoints(c, 1);`: a fist: up y, back along -x, then down -y

**Line 238**, before `Xform box;`:

Nothing near: it closes all the way.

**Line 243**, before `const math::Vec3 slabLo{ 0, 2, -1 }, slabHi{ 20, 10, 1 };`:

A thing in the curl, a slab above the finger at y 2 and up: it stops short, clear at what it says and touching a step on.

**Line 255**, before `CHECK(CurlToTouch(c, ShapeOf(box, math::Vec3{ 0, 1, -1 }, slabHi, 0), 0.5f, 1) < stop);`:

A thicker thing, nearer: it stops sooner.

**Line 257**, before `CHECK(Near(CurlToTouch(c, ShapeOf(box, math::Vec3{ 0, -1, -1 }, slabHi, 0), 0.5f, 1), 1));`:

All of it in the box when open: it closes as if nothing were held.

**Line 259**, before `const float tipStop = CurlToTouch(c, ShapeOf(box, math::Vec3{ 4, -1, -1 }, math::Vec3{ 9, 3, 1 }, 0), 0.5f, 1);`:

Only the first two bones in it (x 4 to 9): those say nothing, and the tip stops where it comes into the box.

**Line 264**, before `box.r = math::FromColumns({ 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 });`:

The box turned and scaled as a model's can be: the slab's half as big, on a frame turned 90 degrees about x, so its y is z.

**Line 269**, before `CHECK(Near(SegmentGap({ -5, 0, 0 }, { 5, 0, 0 }, { 0, -5, 3 }, { 0, 5, 3 }), 3));`:

Two segments: crossing apart, parallel, and end to end.

**Line 273**, before `box = {};`:

A can, 8 across and 21 long, its long side along z, its middle at (6, 6): round, a capsule of radius 4 from z 4 to z 17.

**Line 280**, before `const math::Vec3 lowLo{ 2, 2, -10 }, lowHi{ 10, 10, 11 };   // the same can, its middle level with the finger`:

The finger closes further round the can than round its box, whose corner it meets first, and stops clear of the can.

**Line 281**, after `const math::Vec3 lowLo{ 2, 2, -10 }, lowHi{ 10, 10, 11 };`: the same can, its middle level with the finger

**Line 291**, before `const math::Vec3 right = PalmNormal(1), left = PalmNormal(0);`:

The palm faces the bone's -y, both hands, a little toward the thumb's side: FRIK's closed index finger, measured in the table.

**Line 294**, before `Xform box;`:

A can (8 by 8 by 21) through the hand, its axis along z at x 6 in the bone's plane, seated 1.5 in front of -y: it moves 5.5.

**Line 299**, before `box.t = { 6, -20, -10 };`:

Already well in front: not drawn in.

**Line 302**, before `box.r = math::FromColumns({ 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 });`:

Turned and scaled as a model can be: the box's z along the hand's -y at half size, so it reaches y -1 to 9.5, and moves 11.

**Line 307**, before `std::vector<math::Vec3> ball;`:

bSeatByMesh: a ball of radius 10 at the palm, as points round it, its box turned 45 degrees about z: the box's corner says 10 * 1.41
+ 1.5 out; the points say 10 + 1.5.

**Line 323**, before `std::vector<math::Vec3> shovel;`:

fSeatSlabUnits: a shovel along the grip line, its shaft (radius 1) through the palm and its blade 25 to 35 along, reaching 11 to the
back of the hand. By all its points it's seated 12.5 off; by the hand's slab, 4 each way, its shaft's 2.5.

**Line 336**, before `shaft.t = { 6, 0, -30 };`:

Held by the blade, the slab takes the blade; slid off the end, the 8 nearest are the blade's end, the widest of them first.

**Line 341**, before `std::vector<math::Vec3> sparse;`:

A handle's points only at its ends (rings at -30 and 20), none in the slab: the 8 nearest along the line, the ring at 20, seat it.

**Line 352**, before `turned.t = { 10, -25, 0 };`:

bTakeDrawsIn: that ball 25 in front of the palm and 4 along: its nearest point comes to 1.5 in front of the palm.

**Line 364**, before `Xform pole;`:

A pole along x, held by the right hand 20 from its middle each way. Both hands where the holds say: it stays as it is.

**Line 370**, after `handB.r = math::FromColumns({ 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 });`: turned, as a second hand is: its hold says so

**Line 375**, before `Xform raised = handB;`:

The right hand raised 40, turning nothing: the pole lies from one hand to the other, its middle between them.

**Line 382**, before `Xform apart = handB;`:

Pulled apart along the pole by 30: each hand 15 off its place.

**Line 387**, before `const Xform close = HeldIn(handA, pole);`:

The two places together: the first hand's hold alone.

**Line 391**, before `CHECK(Near(math::Column(math::TurnFromTo({ 1, 0, 0 }, { 0, 2, 0 }), 0), math::Vec3{ 0, 1, 0 }));`:

A directed turn: x onto y, and nothing for exactly opposite.

**Line 401**, after `CHECK(Near(r.Velocity(0.1f), math::Vec3{}));`: one sample says nothing

**Line 405**, before `Recent stopped;`:

The arm stopped a while ago: only the window counts, not what came before it.

**Line 411**, before `Recent many;`:

More samples than it keeps doesn't confuse it.

**Line 416**, before `RecentTurn turn;`:

How it turns, the same way: 3 radians a second about z.

**Line 424**, before `Recent slow;`:

A long frame is older than the window: there's nothing to go on, so no throw from it.

**Line 446**, before `CHECK(!SmashesByModel("Bottles\\Toaster.nif", names, not_));`:

The folder doesn't count: a toaster under a Bottles folder doesn't smash.

**Line 463**, before `const std::array<float, 4> noRun{ 0, 70, 70, 70 };`:

A movement type with one speed: 1 at it, 3 past it.

**Line 473**, after `CHECK(StretchAction(22.5f, 22, 1.9f, 2) == Stretch::LetGo);`: walked off, or a slow pull

**Line 475**, after `CHECK(StretchAction(140, 22, 9, 0) == Stretch::LetGo);`: fStretchYankMetresPerSecond 0: never knocked over

**Line 476**, before `CHECK(StretchActionWalked(250, 22, 600, true, 0.5f, 2) == Stretch::Hold);`:

fStretchWalkingUnits (600) while the held walk walks them: a slow pull holds to 600, a fast one past 22 still knocks over.

**Line 480**, after `CHECK(StretchActionWalked(23, 22, 600, false, 0.5f, 2) == Stretch::LetGo);`: not walked: fStretchUnits as before

**Line 494**, after `CHECK(!LostHold(5, 10, 0.1f, 0.25f, t));`: back in reach starts it again

**Line 500**, after `CHECK(Near(HeavyShare(1, 10, 0.25f), 1));`: light: the full speed

**Line 502**, after `CHECK(Near(HeavyShare(20, 10, 0.25f), 0.5f));`: twice as heavy, half as fast

**Line 503**, after `CHECK(Near(HeavyShare(100, 10, 0.25f), 0.25f));`: never under the least

**Line 504**, after `CHECK(Near(HeavyShare(100, 0, 0.25f), 1));`: 0 leaves weight out

**Line 505**, after `CHECK(Near(HeavyShare(100, 10, 2), 1));`: a least over 1 is 1

**Line 508**, before `void ThrownByWeight()`:

[Grab] bKeepUpWithPlayer and bCarryContents.

**Line 511**, before `CHECK(Near(ThrownDamage(8, 5, 2.5f), 20));         // the bowling ball`:

Damage grows with weight and Strength; the cost grows with weight and falls with Strength. At Strength 5, as the keys say.

**Line 512**, after `CHECK(Near(ThrownDamage(8, 5, 2.5f), 20));`: the bowling ball

**Line 519**, after `CHECK(Near(ThrownDamage(8, 0, 2.5f), 4) && Near(ThrowCost(8, -3, 2), 80));`: Strength under 1 counts as 1

**Line 521**, after `CHECK(ThrowCost(8, 5, 0) == 0);`: a free throw

**Line 522**, before `CHECK(Near(CostPaid(16, 8), 0.5f) && Near(CostPaid(16, 40), 1) && Near(CostPaid(16, 0), 0) && Near(CostPaid(0, 0), 1));`:

Short of points: their share of the cost; enough or free: all of it.

**Line 528**, before `PlayerMotion p;`:

The player's change of speed: nothing for the first two steps, then the change; a jump starts it over.

**Line 534**, after `CHECK(Near(p.Step(0.02f, { 0, 0, 0 }, 0.05f, 150), math::Vec3{}));`: standing

**Line 535**, before `math::Vec3 sum{};`:

Sets off at 300 a second: the average over 0.05 s comes up to it, and the changes add up to it.

**Line 540**, after `CHECK(Near(p.Step(0.23f, { 63, 0, 0 }, 0.05f, 150), math::Vec3{}, 0.5f));`: running on: no change

**Line 541**, before `CHECK(Near(p.Step(0.24f, { 2063, 0, 0 }, 0.05f, 150), math::Vec3{}));`:

A door: 2000 units in a frame passes nothing on, and the next two steps nothing either.

**Line 546**, before `PlayerMotion q;`:

A window of 0 is the last frame alone: a change at once.

**Line 552**, before `CHECK(Near(CapBeside({ 400, 0, 0 }, { 300, 0, 0 }, 334), math::Vec3{ 400, 0, 0 }));`:

The cap counts from the player's speed: 400 forward with the player at 300 is 100 beside it, under a cap of 334.

**Line 554**, before `CHECK(Near(CapBeside({ 900, 0, 0 }, { 300, 0, 0 }, 334), math::Vec3{ 634, 0, 0 }));`:

Over the ground it would have been cut to 334; beside the player, 600 is cut to 300 + 334.

**Line 556**, after `CHECK(Near(CapBeside({ 0, 500, 0 }, {}, 100), math::Vec3{ 0, 100, 0 }));`: standing, as before

**Line 557**, before `CHECK(Near(LeadWith({}, { 300, 0, 0 }, 334), math::Vec3{ 300, 0, 0 }));`:

bLeadWithPlayer: caught up, the player's velocity alone; behind after a long frame (ct28's still: 9 units at 6 ms is 1500 a
second), the player's and 334 toward the hand; a sprint faster than the top speed still keeps the player's whole.

**Line 562**, after `CHECK(Near(LeadWith({ -100, 0, 0 }, { 500, 0, 0 }, 334), math::Vec3{ 400, 0, 0 }));`: ahead of the hand: less than the player

**Line 564**, before `const math::Vec3 lo{ -20, -15, 0 }, hi{ 20, 15, 1 };`:

A tray, 40 by 30 and 1 thick, level at (100, 0, 50).

**Line 567**, after `CHECK(RestsIn({ 100, 0, 53 }, level, { 100, 0, 50 }, 1, lo, hi, 12));`: a can lying on it

**Line 568**, after `CHECK(RestsIn({ 110, 5, 50.5f }, level, { 100, 0, 50 }, 1, lo, hi, 12));`: inside its bounds

**Line 569**, after `CHECK(!RestsIn({ 100, 0, 70 }, level, { 100, 0, 50 }, 1, lo, hi, 12));`: 19 above its top: falling, not resting

**Line 570**, after `CHECK(!RestsIn({ 125, 0, 53 }, level, { 100, 0, 50 }, 1, lo, hi, 12));`: beside it

**Line 571**, after `CHECK(!RestsIn({ 100, 0, 45 }, level, { 100, 0, 50 }, 1, lo, hi, 12));`: under it

**Line 572**, after `CHECK(!RestsIn({ 100, 0, 53 }, level, { 100, 0, 50 }, 1, lo, hi, 0));`: nothing above counts with 0

**Line 573**, before `const math::Mat3 turned = math::RotZ(1.5707964f);`:

Turned 90 degrees about the up: its long side along y now.

**Line 577**, before `CHECK(RestsIn({ 135, 0, 53 }, level, { 100, 0, 50 }, 2, lo, hi, 12));`:

Scaled 2: its bounds twice as big in the world.

**Line 579**, before `const math::Mat3 tipped = math::RotX(1.5707964f);`:

Tipped on its side about x: its own z is the world's -y, so its top faces away, and "above" is straight up the world.

**Line 583**, before `CHECK(RestsIn({ 100, -0.5f, 50 + 15 + 5 }, tipped, { 100, 0, 50 }, 1, lo, hi, 12));`:

On its upper edge, which is 15 up; y -0.5 is the middle of its thickness, which is its own z from 0 to 1.

**Line 600**, after `CHECK(FingerHintOn(true, 0.2f, 0.9f, -1, 0.3f));`: slow, in reach

**Line 602**, after `CHECK(!FingerHintOn(false, 0.0f, 0.9f, -1, 0.3f));`: nothing near

**Line 603**, after `CHECK(FingerHintOn(false, 2.0f, 0.9f, 0.1f, 0.3f));`: just let go, however fast

**Line 604**, after `CHECK(!FingerHintOn(false, 0.0f, 0.9f, 0.3f, 0.3f));`: the hold after the let-go is over

**Line 605**, after `CHECK(!FingerHintOn(false, 0.0f, 0.9f, 0.1f, 0.0f));`: no hold after a let-go

**Line 610**, before `using ngvr::math::Vec3;`:

[Physics] bHandsSetOffTraps: a hand's capsule, its line less its radius, against a pressure plate's model bounds.

**Line 613**, after `const Vec3 lo{ -20, -20, 0 }, hi{ 20, 20, 2 };`: a plate 40 across, 2 high, at the origin

**Line 615**, after `CHECK(gap({ -3, 0, 4 }, { 4, 0, 4 }, {}) < 1.0f);`: a hand lying 2 above it: 0.5 off

**Line 616**, after `CHECK(gap({ 0, 0, 1 }, { 7, 0, 1 }, {}) < 0);`: pressed into it

**Line 617**, after `CHECK(gap({ 0, 0, 30 }, { 0, 0, 37 }, {}) > 25);`: well above it

**Line 618**, after `CHECK(gap({ 30, 0, 1 }, { 23, 0, 1 }, {}) < 1.6f);`: its tip just past the edge

**Line 619**, after `CHECK(gap({ 30, 0, 1 }, { 23, 0, 1 }, { 100, 0, 0 }) > 48);`: the plate moved away: its edge 50 off, less the radius

**Line 626**, after `CHECK(Landed(Vec3{ 0, 0, -4.4f }, Vec3{ 0, 0, 0.5f }, 1));`: stopped by the floor, a little bounce

**Line 627**, after `CHECK(Landed(Vec3{ 3, 0, 0 }, Vec3{ 0, 2.5f, 0 }, 1));`: turned by a wall

**Line 628**, after `CHECK(!Landed(Vec3{ 3, 0, 0 }, Vec3{ 2.5f, 0, 0 }, 1));`: slowed by less than the change

**Line 629**, after `CHECK(Landed(Vec3{ 3, 0, 0 }, Vec3{ 2, 0, 0 }, 1));`: at the change exactly
