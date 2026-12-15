# Comments from src/BodyLogic.h

Every comment taken out of `src/BodyLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 6**, before `#include "HandLogic.h"`:

BodyLogic.h - where the body stands, given where the head is. Heading is clockwise from north in radians, as the player's, and a body with a
heading has the rotation RotZ(-heading), its y along that heading.

**Line 16**, before `inline float StepHeading(float a_body, float a_head, float a_deadzone, float a_rate, float a_dt)`:

The body's heading after a_dt: it stays until the head is more than a_deadzone off it, then follows no faster than a_rate per second.
A rate of 0 keeps up at once.

**Line 29**, before `inline float ScaleToHead(float a_headHeight, float a_modelEyes, float a_least, float a_most)`:

The model's size to have its eyes at the head's height, within limits. Below the lower one the body has to crouch for the rest.

**Line 36**, before `inline float CrouchOf(float a_headHeight, float a_eyes, float a_most)`:

How far the hips drop for a head below the model's eyes, within what the legs can do.

**Line 42**, before `inline math::Mat3 TurnedBy(const math::Mat3& a_rot, const Vec3& a_from, const Vec3& a_to)`:

a_rot turned the least that takes a_from along a_to. Any bone, whichever of its axes runs along it.

**Line 54**, before `inline float EyesOf(const Vec3& a_camera, const Vec3& a_head, float a_mostApart)`:

How high a model's eyes are, on its root. The camera bone says, unless it's off on a camera move of the game's own (it was a metre
and a half away after leaving power armor), when the head's the better guess.

**Line 62**, before `inline bool NameHasAny(std::string_view a_name, const std::vector<std::string>& a_words)`:

Does a_name have one of a_words in it, whatever the case?

**Line 72**, before `struct FootState { Vec3 at, from; float t = 1; };`:

The feet, since the game's third-person animation doesn't run in first person. The idea follows FRIK's Skeleton::walk (Fallout 4 VR Body, GPL-3.0):
a foot stays planted in the world until the place it would stand has moved away from it, then steps there along an arc. One at a time, unless one
has been left far behind. Written fresh.

**Line 79**, after `float threshold = 12;`: a foot steps when it's this far from where it would stand

**Line 80**, after `float stride = 45;`: a step takes the time to cover this at the body's speed

**Line 82**, after `float height = 7;`: how high it lifts

**Line 83**, after `float snap = 200;`: further than this and it's a teleport: the foot is simply there

**Line 91**, before `inline void StepFeet(Walk& a_walk, const Vec3 a_rest[2], const Vec3& a_velocity, float a_dt, const WalkSettings& a_s)`:

Moves the feet on by a_dt. a_rest is where each foot would stand now, for a body going at a_velocity. Afterwards a_walk.foot[i].at is where it is.

**Line 95**, before `Vec3 target[2];`:

Where a step lands, ahead of the body by half a step's travel.

**Line 124**, before `inline float GroundAbove(bool a_hit, float a_ground, float a_stand, float a_most)`:

How far the ground under a foot is above where the body stands. Further off than a_most, or nothing there, and it's a ledge or a gap: the
foot stays level with the body.

**Line 132**, before `inline float HipDrop(float a_lowerFootBelow, float a_most)`:

How far the hips go down so the lower foot still reaches the ground: the game holds the body up on its capsule on a slope or a stair.

**Line 138**, before `inline Vec3 WithinReach(const Vec3& a_hip, const Vec3& a_foot, float a_reach)`:

A foot wanted further than the leg reaches comes back along the line to the hip, so the leg stays whole.

**Line 147**, before `inline Vec3 FollowWithin(const Vec3& a_at, const Vec3& a_wanted, float a_radius)`:

a_at moved the least, along the floor, to be within a_radius of a_wanted. Lean past that and you take the body with you.

**Line 159**, before `inline math::Mat3 LeanFrom(const Vec3& a_from, const Vec3& a_to, float a_most)`:

The rotation that takes a_from towards a_to by at most a_most radians.

**Line 170**, before `inline math::Mat3 HalfWay(const Vec3& a_from, const Vec3& a_to)`:

Half of that same rotation's way, by direction: a turn split over two bones.

**Line 179**, before `inline Xform SelfieOf(const Vec3& a_head, float a_heading, float a_ahead)`:

Turns the body round to face you, this far ahead of the head: the world as seen in a mirror, without a mirror's flip. Test aid and a look at yourself.
