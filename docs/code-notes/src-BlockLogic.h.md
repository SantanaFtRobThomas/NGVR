# Comments from src/BlockLogic.h

Every comment taken out of `src/BlockLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

BlockLogic.h - [Melee] bRaiseToBlock: a melee weapon held across in front of the face is a block. The sums, no game types; tested in
tests/BlockTests.cpp.

FO4VR's own rule (Fallout4VR.exe 1.2.72, re/text.asm 0x140ef8685 to 0x140ef87b8, the PlayerCharacter's update): with a weapon of type
6 or below (fists or melee) out and not cooling down, the weapon's yaw less the player's heading between fBlockingWandYawMin and
YawMax:VRInput (-100 and -40 degrees, mirrored for left-handed mode) and its pitch between fBlockingWandPitchMin and Max (-15 and 15)
is a block: its PlayerCharacter answers GetBlocking from that (vtable slot 291, 0x140efa010), and a hit that does damage ends it and
starts fBlockCooldown (2 s; slot 271, 0x140ef8ec0). It has no test of where the weapon is. Here the angles are the blade's, hilt to
tip, against the head's heading, and the blade's middle has to be in front of the face as well.

**Line 21**, before `struct Pose`:

The blade against the head: its yaw (degrees, + to the right of where the head faces, level), pitch (+ up), and its middle's place
from the eyes in cm: right, up and forward, on the head's heading with the world's up.

**Line 31**, after `float yawMin = -135, yawMax = -40, pitchMin = -20, pitchMax = 20;`: degrees; FO4VR's yaw (its -100 widened: a blade held close angles back), its ±15 pitch widened: its is the controller's

**Line 37**, after `float cooldown = 2;`: seconds after a hit that does damage; 0 none

**Line 40**, before `inline void HeadingFrame(const m::Vec3& a_headBack, const m::Vec3& a_headUp, m::Vec3& a_right, m::Vec3& a_forward)`:

The head's heading as a frame: forward level, the world's up (+z), right across. From the head's back axis (its z, the game's) or, if
the head looks almost straight up or down, its up axis.

**Line 46**, before `f = { a_headUp.x, a_headUp.y, 0 };`:

Looking down, the head's up points forward; looking up, back.

**Line 54**, before `inline Pose Measure(const m::Vec3& a_eyes, const m::Vec3& a_right, const m::Vec3& a_forward, const m::Vec3& a_hilt, const m::Vec3& a_tip,`:

The pose of a blade from hilt to tip (world units) against the eyes at a_eyes. a_mirror: the weapon's in the left hand, so the
yaw and the side are mirrored (a right hand's guard points its tip left, a left hand's right).

**Line 77**, before `inline bool Inside(const Pose& a_p, const Params& a_k, float a_widen)`:

In the pose, with the ranges a_widen wider each way (degrees for the angles, cm for the place).

**Line 90**, after `float coolUntil = -1e9f;`: no block before then

**Line 93**, before `inline bool Step(State& a_s, bool a_valid, const Pose& a_p, float a_speed, float a_now, float a_dt, const Params& a_k)`:

One frame. a_valid: a melee weapon is out and its blade measured; a_speed its middle's speed in m/s. Returns whether it's a block.
Raised: stays so while the pose holds within the margin, whatever the speed. Not: the pose held a_k.hold seconds, each frame slower
than a_k.maxSpeed, and not cooling down.

**Line 119**, before `inline bool Broken(State& a_s, float a_now, const Params& a_k)`:

A hit that did damage while raised: the guard is broken, for a_k.cooldown seconds. True if it was raised.
