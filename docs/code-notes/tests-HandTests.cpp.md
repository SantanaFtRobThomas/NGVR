# Comments from tests/HandTests.cpp

The comments taken out of `tests/HandTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "HandLogic.h"`:

HandTests.cpp - controllers into the game's space, the arm solve, launch angles.

**Line 18**, after `{`: ToEulerDegrees undoes FromEulerDegrees, straight up and down in y included: the same matrix back.

**Line 33**, before `const math::Mat3 axes = FromEulerDegrees(13, -47, 71);`:

A grip's hold and back, through controller axes turned every way.

**Line 44**, before `CHECK(Near(TrackToGame(math::Vec3{ 1, 0, 0 }, 0, 0), { 1, 0, 0 }));`:

Facing the anchor at heading 0: right is east, forward is north, up is up.

**Line 48**, before `for (const float yaw : { 0.0f, 0.7f, -2.1f }) {`:

Back again, turned both ways.

**Line 56**, after `{`: The sight's dot faces the eye, square, and covers the same angle near or far.

**Line 65**, after `{`: From the headset in centimetres, along its own axes: level, then turned 90 degrees left.

**Line 71**, after `{`: From the head held level: a place 20 cm behind, 5 above and 15 right of the eyes in the room stays there however the head

**Line 72**, before `const math::Vec3 head{ 0, 1.6f, 0 }, point{ 0.15f, 1.65f, 0.2f };`:

pitches, and turns with its yaw; along the head's own axes it moves as the head looks down.

**Line 83**, before `CHECK(Near(TrackToGame(math::Vec3{ 0, 0, -1 }, 0, math::Rad(90)), { 1, 0, 0 }));`:

Heading 90 (east): forward in the room is east in the game.

**Line 85**, before `CHECK(Near(TrackToGame(math::Vec3{ 1, 0, 0 }, math::Rad(90), 0), { 0, 1, 0 }));`:

The head turned 90 right in the room and the anchor with it: its new forward (+x in tracking) lies along the heading.

**Line 87**, before `{`:

The same mapping as the head's: a forward through GazeOf gives the same as a direct map.

**Line 94**, before `{`:

Transforms: compose then invert gets back.

**Line 104**, before `{`:

The elbow keeps both bone lengths, and sticks out on the hint's side.

**Line 112**, before `{`:

Out of reach: straight towards the hand.

**Line 117**, before `{`:

A hint along the arm has no side to it, and still gives lengths right.

**Line 123**, before `{`:

Aiming a bone: +x lands on the direction and the matrix stays a rotation.

**Line 129**, before `const auto same = AimX(math::Mat3{}, { 1, 0, 0 });`:

Already there: unchanged. Opposite: flipped and still a right-handed rotation.

**Line 135**, before `{`:

Rolling brings an axis across, and RollBetween finds the angle.

**Line 146**, before `{`:

Launch angles, as the game has them.

**Line 158**, before `{`:

The kick: muzzle up, towards you.

**Line 171**, before `const m::Vec3 wrist{ 2, -6, -3 };`:

About the wrist, 6 behind and 3 below the origin: the wrist moves only by the push back, the origin swings round it.

**Line 179**, before `{`:

Per-weapon grips.

**Line 200**, before `const auto turnOf = [](const Grip& g) { return FromEulerDegrees(g.pitch, g.yaw, g.roll); };`:

TurnedGrip: nothing leaves the hold as it was; from no hold it's the change itself; and at a yaw of 90 degrees a pitch still
turns 10 degrees about the controller's x and a roll 10 about its z, two different turns, where the angles alone would be alike.

**Line 221**, before `const GripHold hold{ FromEulerDegrees(90.98f, -6.04f, -179.07f), { 4.51f, -2.63f, 31.75f } };`:

TurnedInHand: no turn leaves the hold; the pivot stays put; a pitch of 90 about the controller's right takes what's along its up
to its back (x right, y up, z back), wherever the controller's axes sit in the bone's; the frame turns by the same turn.

**Line 236**, before `{`:

The saved-grips file's settings the writer doesn't make: magpose's keys survive a grip saved in the game.

**Line 265**, before `const auto drum = KeptGripFileLines("[fallout4.esm|00463f]\r\nsMagazine=1,2,3,4,5,6\r\nsMagazine.fallout4.esm|18896f=7,8,9,0.1,0.2,0.3\r\n"`:

magpose's holds for one magazine mod: the key carries the mod's plugin|id, so it isn't the gun's own sMagazine.

**Line 274**, before `CHECK(std::fabs(StepCurl(0, 1, 0.1f, 0.01f) - 0.1f) < 1e-4f);`:

A finger's curl moves no faster than its time allows, and gets there.

**Line 279**, before `CHECK(FingerCurl(0, false, 0.35f) == 0);`:

From the animation's pose: none at the pose's own curl, open is back from it.
A finger: untouched is open, touched rests part way, the axis closes the rest.

**Line 286**, before `CHECK(ThumbCurl(false, false, false, 0.7f, 0.2f, 0.4f) == 0);`:

The thumb: A wins over B, and B over the stick.

**Line 291**, before `for (int side = 0; side < 2; ++side) for (int f = 0; f < 5; ++f) for (int j = 0; j < 3; ++j) {`:

FRIK's table: every rotation is one, and every finger bone closes from open.

**Line 304**, before `using namespace ngvr::hands;`:

Two hands on a sledgehammer: its line on its frame from 20 below the main hand to 40 above, along z.

**Line 315**, before `StepTwoHandOnLine(two, true, frame, a, b, { 101, 0, -2 }, 5, 0.01f, s);`:

Too near the main hand to take hold, then below it on the handle.

**Line 322**, before `const m::Vec3 palm{ 100, -15, 0 };`:

The off hand moved out in front: the handle's held place points at it, the hammer turning about the main hand.

**Line 327**, before `two = {};`:

Out of reach of the line, no hold.

**Line 333**, before `using namespace ngvr::hands;`:

The weapon hidden while a laser shows: at once, and back only after 3 frames running without one.

**Line 345**, before `using namespace ngvr::hands;`:

Two hands: a gun along +y, 40 long, at the origin.

**Line 351**, before `StepTwoHand(two, true, gun, 40, { 20, 20, 0 }, 0.01f, s);`:

Not close enough to take hold.

**Line 354**, before `StepTwoHand(two, true, gun, 40, { 2, 20, 0 }, 0.01f, s);`:

The grip has to be pressed in reach: already held doesn't count.

**Line 362**, before `const m::Vec3 palm{ 20, 20, 0 };`:

The barrel goes through the off hand, and the gun stays at the main hand.

**Line 367**, before `CHECK(Near(m::Column(held.r, 2), m::Vec3{ 0, 0, 1 }));`:

A level turn leaves the gun's up where it was: the main hand's roll stays.

**Line 369**, before `{`:

[Hands] bTurnsAtWrist: about the wrist, 7 behind the origin, the wrist stays and the held place points at the palm from it.

**Line 376**, before `TwoHand half = two;`:

Half on (the hold coming in): half the turn, the wrist still where it was.

**Line 380**, before `Xform moved;`:

A gun moved and turned: the wrist, in its axes, still stays put.

**Line 389**, before `for (int side = 0; side < 2; ++side) {`:

WristMove: a gun whose animation draws the hand 14 units off a pistol's place (the Steyr AUG), on either hand. Moved by it, the
drawn hand is where the controller has it however the controller's turned, and two hands turning the gun about the moved
pistol place leave it there.

**Line 416**, before `for (const float turn : { 0.0f, 35.0f, -70.0f }) {`:

[Hands] bTwoHandTurnsAtGrip with bWristMoveAlongBarrel: a gun moved 14.1 back along its barrel (the AUG) and turned about the
controller's gun point (minus the move, on the gun) aims as an unmoved gun turned about its origin: the barrel's line from that
point through the palm, whatever the controller's turn.

**Line 437**, before `{`:

sTwoHandGrips: a weapon's own place, beside the main hand and off the barrel's line, takes hold there, not where the palm is.

**Line 456**, before `const GripPlace handle{ { -20.7f, 1.8f, 0.7f }, { -20.7f, 11.8f, 0.7f } };`:

A stretch, the Minigun's handle: a palm 10 forward along it and 8 up, 12.2 from its back end, takes hold where it's nearest.

**Line 467**, before `StepTwoHand(two, true, gun, 40, { 0, 100, 0 }, 0.01f, s);`:

Hands too far apart let go, and so does the grip.

**Line 477**, before `s.toggle = true;`:

Toggled: the press takes hold, letting go of the grip doesn't let go of the gun, and the next press does.

**Line 485**, before `s.toggle = false; s.seconds = 0.1f;`:

Halfway through its swing the gun is halfway round.

**Line 494**, before `using namespace ngvr::hands;`:

[Hands] bTwoHandReachBox: a Junk Jet's box (as the user's log measured it) round a barrel down its middle.

**Line 503**, before `const m::Vec3 side{ -26, 40, 0 };`:

On its left side, 26 units from the barrel: out of the line's reach, in the box's.

**Line 514**, before `CHECK(Near(HeldByTwo(gun, two, side).r.m[0][0], 1.0f));`:

Held where the hand closed: the gun doesn't turn then, and turns with the hand after.

**Line 519**, before `two = {};`:

Too far off the box, or too near the gun hand along the barrel: no hold.

**Line 528**, before `two = {};`:

On the barrel's line, held on the line as before.

**Line 536**, before `{`:

The off hand between the controller and the animation's hold: ends exact, halfway turned half the angle and moved half the way.

**Line 548**, before `Xform fore;`:

The animation's left hand on a rifle's foregrip, 4 below the line 20 along it, is on the gun; one 30 off to the side isn't.

**Line 556**, before `{`:

NearHold: a near hold is used and kept; a far one gives the kept one; off, or nothing kept yet, gives the live one.

**Line 566**, before `Xform back;`:

Near again 6 units off, as in pbe5: a little way over each frame, there after the ease, not before.

**Line 574**, before `NearHold(far, kept, 15, 0.2f, 0.011f);`:

Far in the middle of going over: the hold where it had got to, and over again from there.

**Line 584**, before `KeptHold shot;`:

a_keep, as after a shot (rvt1: the Pipe Revolver's hold 3.2 units off for 0.7 s): the hold before it, then back over with the ease.

**Line 598**, after `{`: [Hands] bOffHandCarries: the gun hand's grip lets go of a gun both hands hold, the other carries it; back at the grip it's taken again

**Line 620**, before `Xform gun;`:

The retake zone: along the gun's x from the grip, either side, within the radius of that line.

**Line 631**, before `Xform off;`:

Drawn: carried as taken, then back to the held frame over the swing.

**Line 646**, after `{`: [Pipboy] bTapeSnaps: a tape 8 units across put on one 2 across, turned as it is: its middle on the other's, a quarter the size.

**Line 655**, after `{`: ReachTurns: a finger of three 2-long bones along x, its tip 1 past the last joint (7 from the base), to a goal it reaches bent.

**Line 661**, before `Vec3 j1 = m::Mul(turns[0], Vec3{ 2, 0, 0 });`:

Each joint's world turn carried those before it: the last bone's turn takes its own way onto where it went.
