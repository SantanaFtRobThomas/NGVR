# Comments from tests/ArmTests.cpp

Every comment taken out of `tests/ArmTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ArmLogic.h"`:

ArmTests.cpp - FRIK's shoulder and elbow (ArmLogic.h): lengths kept, the elbow down and out, left the right's mirror, the wrist steering it.

**Line 16**, before `static Mat3 MirrorHand(const Mat3& a_r)`:

A left bone is the right's with x and y mirrored, and z mirrored and negated.

**Line 24**, before `static float AboveLine(const Vec3& a_shoulder, const Vec3& a_hand, const Vec3& a_elbow)`:

The elbow's height above the straight line from shoulder to hand, at its own place along the line.

**Line 38**, before `const Vec3 collarR{ 5, 0, 140 }, shoulderR{ 15, 0, 140 }, handR{ 15, 25, 125 };`:

The right arm: collarbone, then the upper arm bone 10 units out. The hand held out in front, a pistol's hold: x forward, y right, z down.

**Line 42**, before `CHECK(Near(arm::MoveFraction(0.75f, 1.0f / 90), 0.25f));`:

Helpers.

**Line 48**, before `{`:

Hand damping: the first pose as it is, then a share of the rest of the way each 90 Hz frame, more for a longer frame.

**Line 82**, before `{`:

The shoulder's reach: nothing for a near hand; the full share, along the way, for one well out; less of it downwards.

**Line 95**, before `arm::Twist twist;`:

Held out in front: the forearm keeps its length, the upper arm too, and the elbow is below the line to the hand, out to the side
and behind the hand.

**Line 107**, before `{`:

The left arm is the right's mirror.

**Line 116**, before `{`:

The wrist steers the elbow. Rolled about the hand's own x so its -y side (the palm) points up, the elbow drops; rolled the other
way, it lifts. FRIK turns its forward about the body's right by the twist the right-handed way, up for more.

**Line 130**, before `arm::Twist t3 = twist;`:

The turn is smoothed: from level to side up in one 90 Hz frame goes a quarter of the way.

**Line 136**, before `{`:

The off hand under a rifle's forend at shoulder height, palm up (the Remington of 4 December's item 4, run rmc7): the elbow hangs
under the line to the hand, within reach and past it. Palm down, it points out to the side.

**Line 160**, before `{`:

A hand at the arm's full length: the bones stretch so the elbow stays bent by the floor, 10 degrees.

**Line 171**, before `{`:

A hand right at the shoulder still gets an elbow, the forearm's length from the hand.

**Line 179**, before `{`:

Too far to trust: some other solve.

**Line 185**, before `{`:

Behind the back, the elbow swings forward of where it is with the hand in front.

**Line 194**, before `{`:

[Hands] bUntrackedAtSide: hanging beside the body, aimed down, the head's pitch and roll left out.

**Line 203**, after `CHECK(arm::HangingPose({ 1, 1.7f, 2 }, head, 0, { 0.2f, -0.6f, 0.05f }, pos, rot) && Near(pos.z, 2 - 0.2f));`: the left on the other side

**Line 211**, before `Vec3 bp; Mat3 br;`:

Blended halfway: the place between, the axes square.
