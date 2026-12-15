# Comments from src/MathLogic.h

Every comment taken out of `src/MathLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

MathLogic.h - small 3x3/vector maths with no game or Windows dependency, tested in tests/MathTests.cpp.
Matrices are row-major float[3][3] applied to column vectors: v' = M v, so M's columns are the images of the axes.

**Line 43**, before `inline Mat3 FromColumns(const Vec3& c0, const Vec3& c1, const Vec3& c2)`:

A matrix whose columns are the given vectors.

**Line 61**, before `struct Quat { float w = 1, x = 0, y = 0, z = 0; };`:

Rotation about the game's up axis (z), positive turning x towards y (counter-clockwise seen from above).
A rotation as a quaternion, for blending two of them. QuatOf and MatOf convert with Mat3 as Mul uses it.

**Line 97**, before `inline Quat Slerp(const Quat& a, Quat b, float a_t)`:

a_t of the way from a to b, the short way round.

**Line 119**, before `constexpr float kUnitsPerMetre = 70.0f;`:

--- Frames ---------------------------------------------------------------------------------------------------
OpenVR tracking space: x right, y up, -z forward, metres.
Game world: x east, y north, z up, 70 units per metre (the engine's own figure, 1 unit = 1.428 cm).
A headset pose is converted by taking its forward, up and right vectors into the game frame and rebuilding a
rotation from them, so no Euler convention has to be matched. How the game's camera node expresses "looking
along forward with up" is a convention of its own (CameraAxes), learnt from the running game and tested.

**Line 129**, before `struct Gaze { Vec3 forward, up, right; };`:

Where the headset looks and which way is up, in the game frame, for a tracking-space rotation.

**Line 138**, before `struct CameraAxes { int forward = 2, up = 3, right = 1; };  // the camera root node: forward +y, up +z, right +x (measured, see Camera.cpp)`:

Which local axes of the game's camera node mean forward, up and right. Each is a signed axis index: 0 x, 1 y, 2 z,
negative for the opposite direction (stored as +-(index+1)).

**Line 149**, before `inline Mat3 CameraRotation(const Gaze& g, const CameraAxes& a_axes)`:

The camera node's rotation (world) that looks along g.forward with g.up, for a node whose local axes are a_axes.
M maps local axes to world: M * localForward = forward, etc. Solve for M given three axis pairs.

**Line 153**, before `const Mat3 L = FromColumns(AxisVec(a_axes.forward), AxisVec(a_axes.up), AxisVec(a_axes.right));`:

Build the local basis matrix L (columns = local forward/up/right axes) and world basis W (columns = the gaze vectors).

**Line 156**, before `return Mul(W, Transpose(L));`:

M L = W  =>  M = W L^T  (L is orthonormal)

**Line 160**, before `struct EyeTangents { float left = 0, right = 0, up = 0, down = 0; };   // y up: left and down negative`:

Yaw of a horizontal direction in the game frame, radians, 0 = north (+y), increasing towards east (+x): the
engine's heading convention. Pitch positive looking up.
OpenVR's GetProjectionRaw names its vertical tangents the other way round: pfTop (negative) is the lower clipping
plane and pfBottom (positive) the upper one (the SDK's Driver_API_Documentation.md). SteamVR's own
GetProjectionMatrix agrees: on the Quest 2 through ALVR, upper +1.1106, lower -1.1918 (measured 2026-11-05).

**Line 171**, before `inline EyeTangents WholeView(const EyeTangents& a_one, const EyeTangents& a_other, float a_margin)`:

What both eyes can see, from the head between them: the outermost of their tangents, and a_margin more for a head that's
still turning between the cull and the render. a_margin 1 is no margin.

**Line 179**, before `struct ImagePoint { float u = 0, v = 0; };`:

Where a point a_depth metres straight ahead of the head lands in an eye's image, as fractions from the image's top
left. a_eyeOffsetX: the eye's distance right of the head, in metres. a_depth <= 0 means infinitely far: the eye's own
axis. A headset's eye images are asymmetric, so that axis is not the image's centre: anything drawn at the same
image position in both eyes makes them diverge.

**Line 190**, before `inline float WrapPi(float a_rad)`:

---- The play space -------------------------------------------------------------------------------------------------------
Tracking space has x right, y up, -z forward, but "forward" there is whatever the runtime picked. The anchor says which way and
where the player stands in it: straight ahead and the spot under the camera, set at a load or by recentring.

**Line 200**, before `inline float SmoothTurnStep(float a_stick, float a_deadzone, float a_degreesPerSecond, float a_seconds, float a_maxSeconds)`:

[Input] bSmoothTurn: how far the right stick at a_stick (-1 to 1, right positive) turns the player in a_seconds. Nothing inside the
deadzone, then evenly more up to a_degreesPerSecond with the stick all the way over. a_seconds is capped at a_maxSeconds, so a stall
or a load doesn't come out as a jump. Radians, clockwise from above positive, as the engine's heading.

**Line 211**, before `inline Mat3 RotY(float a_yaw)`:

Turning by a_yaw about the up axis, clockwise seen from above: forward, -z, goes to (sin a, 0, -cos a) under its transpose.

**Line 220**, before `inline Mat3 RotX(float a_pitch)`:

Tipping by a_pitch about the right axis: forward, -z, goes to (0, sin a, -cos a), up for a positive pitch.

**Line 229**, before `inline float TrackingYaw(const Mat3& a_rot)`:

The way a device faces in tracking space: clockwise from -z seen from above, in radians.

**Line 239**, before `inline Vec3 OffsetInWorld(const PlayAnchor& a_anchor, float a_x, float a_z, float a_heading, float a_unitsPerMetre)`:

How far a point in tracking space is from the anchor, in the world (x east, y north), for a player whose heading is
a_heading (clockwise from north). z of the result is 0.

**Line 250**, before `inline void RotateStick(float& a_x, float& a_y, float a_relative)`:

A stick pushed relative to something facing a_relative clockwise of the player, as a push relative to the player.

**Line 261**, before `inline Mat3 TurnFromTo(const Vec3& a_from, const Vec3& a_to)`:

The least turn that takes a_from's way onto a_to's. Exactly opposite, none: there's no telling which way round.

**Line 269**, after `const auto turn = [&](const Vec3& v) {`: Rodrigues

**Line 275**, before `inline constexpr const char* kCameraStateNames[13]{ "first person", "auto vanity", "VATS", "free", "iron sights", "transition", "tween",`:

The game's camera states by number (CameraState, 0 to 12), as the log names them.

**Line 279**, before `inline bool CameraStateListed(std::string_view a_list, int a_state)`:

[Camera] sFirstPersonStates: whether a_state is on a_list, comma-separated, each a state's number or its name as
kCameraStateNames has it, any case, with or without its spaces ("bleedout", "Furniture", "thirdperson", "9").
