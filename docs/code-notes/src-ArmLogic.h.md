# Comments from src/ArmLogic.h

Every comment taken out of `src/ArmLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 27**, after `float shoulderReach = 0.15f;`: how far the shoulder follows a reaching hand, as a share of the arm's length (FRIK's fArmShoulderReachFraction)

**Line 28**, after `float shoulderDownwardDamp = 0.4f;`: and how much of that it keeps when the reach is downwards

**Line 30**, after `float maxFlexionDegrees = 145;`: and folds at most this much; nearer than that the upper arm shortens

**Line 31**, after `float twistWindowMinDegrees = 15;`: the narrowest range the wrist can steer the elbow over

**Line 32**, after `bool  smoothBlends = true;`: the blends between poses round their corners, so the elbow doesn't jump

**Line 33**, after `float twistRetention = 0.75f;`: the wrist's turn keeps this much of last frame's a frame at 90 Hz, against elbow shake

**Line 34**, after `float zoneScale = 1;`: FRIK's distances, in units, for behind, across and above the body

**Line 37**, before `struct Twist`:

One arm's smoothing between frames, kept by whoever solves it, once a frame.

**Line 44**, before `inline float MoveFraction(float a_retentionAt90Hz, float a_dt)`:

How much of the way to the new value to go this frame, for a retention given at 90 Hz, the same at any frame rate.

**Line 52**, before `inline float SmoothMax(float a, float b, float k)`:

max and min with their corner rounded over a band k, so a blend's rate doesn't step where its inputs cross.

**Line 60**, before `struct Damped`:

[Hands] bHandDamping: a controller's pose taken part of the way to where it is now each frame, against the shake of a hand held still.
FRIK's Skeleton::dampenHand, done in the headset's tracking space here, so the player's own moving and turning don't need taking out
of it as FRIK does in the world.

**Line 81**, before `inline Vec3 RotateXY(const Vec3& a_v, float a_radians)`:

a_v turned about the up axis by a_radians, counter-clockwise seen from above.

**Line 88**, before `inline Vec3 RotateAbout(const Vec3& a_v, const Vec3& a_axis, float a_radians)`:

a_v turned about the unit a_axis by a_radians, right-handed.

**Line 95**, before `inline Mat3 TurnBetween(const Vec3& a_from, const Vec3& a_to)`:

The least turn that takes the direction a_from to a_to, as a matrix to multiply on the left.

**Line 111**, before `inline Vec3 ShoulderReach(const Vec3& a_shoulder, const Vec3& a_hand, float a_armLength, const Settings& a_s)`:

How far the shoulder moves after the hand. Nothing until the hand is half the arm's length away; then up to shoulderReach of the
length, along the way to the hand, by the time it's 1.35 lengths away; less of it downwards.

**Line 131**, before `inline Elbow FrikElbow(int a_side, const Vec3& a_shoulder, const Vec3& a_collar, const Mat3& a_handRot, const Vec3& a_hand, float a_upper, float a_for`:

The elbow for a hand. a_side 0 left, 1 right. a_shoulder is the upper arm bone's place (after the reach), a_collar the collarbone's,
which the body's planes are measured from. a_handRot is the hand bone's world rotation (columns its axes: x along the hand away from
the wrist, y its side), a_hand its place. a_upper and a_fore are the bones' lengths, a_forward the body's way, a_chestZ the chest
bone's height, all in the same world with z up. Steps a_twist by a_dt seconds.

**Line 146**, before `const float minFlexion = Rad(a_s.minFlexionDegrees);`:

Reach. With a floor on the bend, the bones stretch so the hand is reached with the elbow still bent that much.

**Line 161**, before `float triangle = hsLen;`:

Near the shoulder the elbow bends at most the ceiling: the triangle is solved for that reach, and the upper arm comes out shorter.

**Line 170**, after `const Vec3 sideways = math::Scale(rightOfBody, negLeft);`: out from the body on this arm's side

**Line 172**, before `const Vec3 handBack = math::Scale(math::Column(a_handRot, 0), -1);`:

The wrist's turn, from where the back of the hand points and where its side points, blended towards the first as it points down.

**Line 183**, before `const float size = a_s.zoneScale;`:

Where the hand is against the body, each 0 to 1.

**Line 195**, before `constexpr float kAmountBand = 0.1f;`:

The range the wrist's turn can steer the elbow over: raised by a hand behind or across, lowered by one across or high.

**Line 207**, before `const Vec3 bendDown = RotateAbout(forward, rightOfBody, twistLimit);`:

The way the elbow points: the body's forward tipped by that about the body's right, up for more (FRIK's
getRotationAxisAngle(right, twistLimitAngle), whose transpose turns a vector the right-handed way), so the low end of the
range points it down; then swung round behind and out, less so across the chest or behind the head. Turned the other way, a
palm held up lifted the elbow above the line to the hand, the arm bent backwards (item 4 of 4 December, the Remington).

**Line 226**, before `float cosWrist = (fore * fore + triangle * triangle - upper * upper) / (2 * fore * triangle);`:

The angle at the wrist between the forearm and the line to the shoulder, by the law of cosines. If there's still no triangle,
the two bones share their length.

**Line 239**, before `inline bool HangingPose(const math::Vec3& a_headPos, const math::Mat3& a_headRot, int a_side, const math::Vec3& a_place, math::Vec3& a_pos, math::Mat3`:

[Hands] bUntrackedAtSide: where a hand whose controller has lost tracking hangs, in tracking space (metres, y up, OpenVR's axes:
a controller aims along its -z with its top along y). From the head turned by its heading alone: a_place's x out to the hand's side
(a_side 0 left, 1 right), y up, z forward. Aimed straight down (its -z) with its -y, where NGVR's hand has its palm (a controller
aimed ahead shows the palm down), toward the body's middle: the palm against the thigh. a_headRot's columns are the head's axes.
False when the head looks straight up or down, which leaves no heading.

**Line 246**, after `const math::Vec3 back{ a_headRot.m[0][2], 0, a_headRot.m[2][2] };`: the head's z column, flattened

**Line 259**, before `inline void BlendPose(const math::Vec3& a_fromPos, const math::Mat3& a_fromRot, const math::Vec3& a_toPos, const math::Mat3& a_toRot, float a_t,`:

From a_from to a_to by a_t (0 to 1): places in a line, axes turned between and made square again.
