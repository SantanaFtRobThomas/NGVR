# Comments from src/WristLogic.h

Every comment taken out of `src/WristLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "HandLogic.h"`:

WristLogic.h - [Hands] bWristAwareElbow: the elbow turned about the line from the shoulder to the hand until the wrist it leaves is one
a wrist can make. Whatever solves the elbow, FRIK's way or NGVR's, picks its direction from the body and where the hand is; nothing
there looks at the bend and roll that leaves between the forearm and the hand. A hand held up in front of the chest, the gun pointing
up, came out bent 102 degrees from its forearm and rolled 161 (run wb6). Turning the elbow round that line keeps both bones' lengths and
the hand where it is, and changes only the forearm's line and its roll. No game types; tested in tests/WristTests.cpp.

**Line 20**, after `float bendFreeDegrees = 35;`: the hand's bend from the forearm's line that costs nothing

**Line 21**, after `float rollFreeDegrees = 70;`: its roll about that line that costs nothing; the forearm takes most of a roll

**Line 22**, after `float rollWeight = 0.5f;`: a degree of roll past that against a degree of bend past its own

**Line 23**, after `float stayWeight = 0.02f;`: per degree squared of turn from the solved elbow, and from last frame's turn

**Line 24**, after `float retention = 0.8f;`: how much of last frame's turn is kept each frame at 90 Hz, against a jump

**Line 25**, before `float elbowInMostDegrees = 30, elbowOutMostDegrees = 120;`:

[Hands] fElbowInMostDegrees, fElbowOutMostDegrees, fElbowPastWeight: for a hand ahead of the body, the way the elbow may point
round the line from the shoulder to the hand, from hanging straight under it: this far in towards the body, this far out and
on up (90 straight out to the side, 120 a third of the way up from there). Past either costs this per degree squared, against
the wrist's own. Without it the turn put an elbow pointing in at the chest, or up, wherever that eased the wrist (run elf2).

**Line 33**, before `inline Vec3 Turned(const Vec3& a_v, const Vec3& a_axis, float a_radians)`:

a_v turned about the unit a_axis by a_radians.

**Line 40**, before `inline float Wrapped(float a_radians)`:

An angle in radians brought into -pi to pi.

**Line 48**, after `float bend = 0;`: degrees between the forearm's line and the hand's length

**Line 49**, after `float roll = 0;`: degrees the hand is rolled from the forearm's rest, either way

**Line 52**, before `inline Wrist WristAt(int a_side, const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, const Mat3& a_handRot)`:

The hand against the forearm for an elbow at a_elbow, as BoneTree's PoseArm lays the bones: the forearm from the elbow to the hand,
hinged across the upper arm and the forearm, the hand at rest a quarter turn round from it (right +, left -). a_handRot's columns are
the hand's axes, x along it from the wrist.

**Line 76**, before `inline Vec3 TurnedElbow(const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, float a_radians)`:

The elbow a_elbow turned by a_radians about the line from the shoulder to the hand.

**Line 85**, before `inline bool ElbowWay(int a_side, const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, const Vec3& a_forward, const Vec3& a_right,`:

Where an elbow points round the line from the shoulder to the hand, in degrees from hanging straight under it: + out to the side
(a_right is the body's right, a_side 0 left, 1 right), 180 straight up, - in towards the body. And how much that counts, 0 to 1, in
a_weight: all of it for a hand ahead of the body (a_forward), none for one beside or behind it, nor for a line near upright, which
has no under. False with no body given.

**Line 109**, before `inline float ElbowCost(int a_side, const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, const Vec3& a_forward, const Vec3& a_right, const `:

ElbowWay's degrees past fElbowInMostDegrees or fElbowOutMostDegrees, the shorter way round to the nearer, times its weight, squared
and weighed (fElbowPastWeight). 0 within them.

**Line 121**, before `inline float BestTurn(int a_side, const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, const Mat3& a_handRot, float a_last, const Settings`:

The turn, in radians from -pi to pi, that leaves the wrist least past what it can do, held near none and near a_last, last frame's.
a_forward and a_right, the body's, keep the elbow within fElbowInMostDegrees and fElbowOutMostDegrees (ElbowCost); none given, no such limit.

**Line 136**, after `for (int i = -36; i < 36; ++i) consider(math::Rad(5.0f * static_cast<float>(i)));`: every 5 degrees round

**Line 139**, after `for (int i = -10; i <= 10; ++i) consider(coarse + math::Rad(0.5f * static_cast<float>(i)));`: then every half degree near the best

**Line 143**, before `struct Limit`:

[Hands] fTwoHandWristBackMostDegrees, fTwoHandWristInMostDegrees, fTwoHandWristSideMostDegrees: how far a hand may bend from its
forearm's line each way, in the hand's own axes. Its length is its x, and its palm faces its -y on both hands: the fingers close
that way (HandPoseData.h's closed index finger, as grab::PalmNormal reads it). Back is towards the back of the hand, in towards the
palm, and the sides along its z. 180 = no limit that way.

**Line 152**, before `struct Bent`:

How a hand's bent from its forearm, in degrees: back + (towards the back of the hand) or - (in, towards the palm), and to its +z
side or its -z. a_local is the forearm's way, from the elbow to the wrist, in the hand's axes: a hand bent back has it towards -y.

**Line 163**, before `inline bool LimitTurn(const Vec3& a_local, const Limit& a_limit, Mat3& a_turn, Bent* a_was = nullptr)`:

The turn, in the hand's axes, that brings a hand bent past a_limit back to it the least way: the forearm's way in the hand's axes,
a_local, onto the nearest way within the limit, into a_turn. False, and a_turn untouched, if it is within it. A hand's new axes are
its old times a_turn's transpose.

**Line 179**, before `inline float Toward(float a_from, float a_to, float a_fraction)`:

The turn a_from moved a_fraction of the way to a_to, the short way round.
