#pragma once
// MathLogic.h - small 3x3/vector maths with no game or Windows dependency, tested in tests/MathTests.cpp.
// Matrices are row-major float[3][3] applied to column vectors: v' = M v, so M's columns are the images of the axes.
#include <algorithm>
#include <cmath>
#include <string_view>

namespace ngvr::math
{
    struct Vec3 { float x = 0, y = 0, z = 0; };
    struct Mat3 { float m[3][3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }; };

    constexpr float kPi = 3.14159265358979f;
    inline float Deg(float a_rad) { return a_rad * 180.0f / kPi; }
    inline float Rad(float a_deg) { return a_deg * kPi / 180.0f; }

    inline Vec3 Mul(const Mat3& a, const Vec3& v)
    {
        return { a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z,
                 a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
                 a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z };
    }

    inline Mat3 Mul(const Mat3& a, const Mat3& b)
    {
        Mat3 r;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
        return r;
    }

    inline Mat3 Transpose(const Mat3& a)
    {
        Mat3 r;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) r.m[i][j] = a.m[j][i];
        return r;
    }

    inline Vec3 Column(const Mat3& a, int c) { return { a.m[0][c], a.m[1][c], a.m[2][c] }; }

    // A matrix whose columns are the given vectors.
    inline Mat3 FromColumns(const Vec3& c0, const Vec3& c1, const Vec3& c2)
    {
        Mat3 r;
        r.m[0][0] = c0.x; r.m[1][0] = c0.y; r.m[2][0] = c0.z;
        r.m[0][1] = c1.x; r.m[1][1] = c1.y; r.m[2][1] = c1.z;
        r.m[0][2] = c2.x; r.m[1][2] = c2.y; r.m[2][2] = c2.z;
        return r;
    }

    inline Vec3 Cross(const Vec3& a, const Vec3& b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
    inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    inline float Length(const Vec3& a) { return std::sqrt(Dot(a, a)); }
    inline Vec3 Normalized(const Vec3& a) { const float l = Length(a); return l > 0 ? Vec3{ a.x / l, a.y / l, a.z / l } : a; }
    inline Vec3 Scale(const Vec3& a, float s) { return { a.x * s, a.y * s, a.z * s }; }
    inline Vec3 Add(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    inline Vec3 Sub(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }

    // Rotation about the game's up axis (z), positive turning x towards y (counter-clockwise seen from above).
    // A rotation as a quaternion, for blending two of them. QuatOf and MatOf convert with Mat3 as Mul uses it.
    struct Quat { float w = 1, x = 0, y = 0, z = 0; };

    inline Quat QuatOf(const Mat3& a)
    {
        const auto& m = a.m;
        const float trace = m[0][0] + m[1][1] + m[2][2];
        Quat q;
        if (trace > 0) {
            const float s = std::sqrt(trace + 1) * 2;
            q = { s / 4, (m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s };
        } else if (m[0][0] >= m[1][1] && m[0][0] >= m[2][2]) {
            const float s = std::sqrt(1 + m[0][0] - m[1][1] - m[2][2]) * 2;
            q = { (m[2][1] - m[1][2]) / s, s / 4, (m[0][1] + m[1][0]) / s, (m[0][2] + m[2][0]) / s };
        } else if (m[1][1] >= m[2][2]) {
            const float s = std::sqrt(1 + m[1][1] - m[0][0] - m[2][2]) * 2;
            q = { (m[0][2] - m[2][0]) / s, (m[0][1] + m[1][0]) / s, s / 4, (m[1][2] + m[2][1]) / s };
        } else {
            const float s = std::sqrt(1 + m[2][2] - m[0][0] - m[1][1]) * 2;
            q = { (m[1][0] - m[0][1]) / s, (m[0][2] + m[2][0]) / s, (m[1][2] + m[2][1]) / s, s / 4 };
        }
        return q;
    }

    inline Mat3 MatOf(const Quat& q)
    {
        const float n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
        const float w = q.w / n, x = q.x / n, y = q.y / n, z = q.z / n;
        Mat3 r;
        r.m[0][0] = 1 - 2 * (y * y + z * z); r.m[0][1] = 2 * (x * y - w * z);     r.m[0][2] = 2 * (x * z + w * y);
        r.m[1][0] = 2 * (x * y + w * z);     r.m[1][1] = 1 - 2 * (x * x + z * z); r.m[1][2] = 2 * (y * z - w * x);
        r.m[2][0] = 2 * (x * z - w * y);     r.m[2][1] = 2 * (y * z + w * x);     r.m[2][2] = 1 - 2 * (x * x + y * y);
        return r;
    }

    // a_t of the way from a to b, the short way round.
    inline Quat Slerp(const Quat& a, Quat b, float a_t)
    {
        float cosine = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
        if (cosine < 0) { cosine = -cosine; b = { -b.w, -b.x, -b.y, -b.z }; }
        float fromA = 1 - a_t, fromB = a_t;
        if (cosine < 0.9995f) {
            const float angle = std::acos(cosine), sine = std::sin(angle);
            fromA = std::sin((1 - a_t) * angle) / sine;
            fromB = std::sin(a_t * angle) / sine;
        }
        return { fromA * a.w + fromB * b.w, fromA * a.x + fromB * b.x, fromA * a.y + fromB * b.y, fromA * a.z + fromB * b.z };
    }

    inline Mat3 RotZ(float a_rad)
    {
        const float c = std::cos(a_rad), s = std::sin(a_rad);
        Mat3 r;
        r.m[0][0] = c; r.m[0][1] = -s; r.m[1][0] = s; r.m[1][1] = c;
        return r;
    }

    // --- Frames ---------------------------------------------------------------------------------------------------
    // OpenVR tracking space: x right, y up, -z forward, metres.
    // Game world: x east, y north, z up, 70 units per metre (the engine's own figure, 1 unit = 1.428 cm).
    // A headset pose is converted by taking its forward, up and right vectors into the game frame and rebuilding a
    // rotation from them, so no Euler convention has to be matched. How the game's camera node expresses "looking
    // along forward with up" is a convention of its own (CameraAxes), learnt from the running game and tested.
    constexpr float kUnitsPerMetre = 70.0f;

    inline Vec3 TrackingToGame(const Vec3& t) { return { t.x, -t.z, t.y }; }   // right->east, forward(-z)->north, up->up

    // Where the headset looks and which way is up, in the game frame, for a tracking-space rotation.
    struct Gaze { Vec3 forward, up, right; };
    inline Gaze GazeOf(const Mat3& a_trackingRot)
    {
        return { TrackingToGame(Mul(a_trackingRot, Vec3{ 0, 0, -1 })),
                 TrackingToGame(Mul(a_trackingRot, Vec3{ 0, 1, 0 })),
                 TrackingToGame(Mul(a_trackingRot, Vec3{ 1, 0, 0 })) };
    }

    // Which local axes of the game's camera node mean forward, up and right. Each is a signed axis index: 0 x, 1 y, 2 z,
    // negative for the opposite direction (stored as +-(index+1)).
    struct CameraAxes { int forward = 2, up = 3, right = 1; };  // the camera root node: forward +y, up +z, right +x (measured, see Camera.cpp)

    inline Vec3 AxisVec(int a_signedAxis)
    {
        const int i = (a_signedAxis < 0 ? -a_signedAxis : a_signedAxis) - 1;
        const float s = a_signedAxis < 0 ? -1.0f : 1.0f;
        return { i == 0 ? s : 0.0f, i == 1 ? s : 0.0f, i == 2 ? s : 0.0f };
    }

    // The camera node's rotation (world) that looks along g.forward with g.up, for a node whose local axes are a_axes.
    // M maps local axes to world: M * localForward = forward, etc. Solve for M given three axis pairs.
    inline Mat3 CameraRotation(const Gaze& g, const CameraAxes& a_axes)
    {
        // Build the local basis matrix L (columns = local forward/up/right axes) and world basis W (columns = the gaze vectors).
        const Mat3 L = FromColumns(AxisVec(a_axes.forward), AxisVec(a_axes.up), AxisVec(a_axes.right));
        const Mat3 W = FromColumns(g.forward, g.up, g.right);
        // M L = W  =>  M = W L^T  (L is orthonormal)
        return Mul(W, Transpose(L));
    }

    // Yaw of a horizontal direction in the game frame, radians, 0 = north (+y), increasing towards east (+x): the
    // engine's heading convention. Pitch positive looking up.
    // OpenVR's GetProjectionRaw names its vertical tangents the other way round: pfTop (negative) is the lower clipping
    // plane and pfBottom (positive) the upper one (the SDK's Driver_API_Documentation.md). SteamVR's own
    // GetProjectionMatrix agrees: on the Quest 2 through ALVR, upper +1.1106, lower -1.1918 (measured 2026-11-05).
    struct EyeTangents { float left = 0, right = 0, up = 0, down = 0; };   // y up: left and down negative
    inline EyeTangents EyeTangentsFromRaw(float a_left, float a_right, float a_rawTop, float a_rawBottom)
    {
        return { a_left, a_right, a_rawBottom, a_rawTop };
    }

    // What both eyes can see, from the head between them: the outermost of their tangents, and a_margin more for a head that's
    // still turning between the cull and the render. a_margin 1 is no margin.
    inline EyeTangents WholeView(const EyeTangents& a_one, const EyeTangents& a_other, float a_margin)
    {
        return { std::min(a_one.left, a_other.left) * a_margin, std::max(a_one.right, a_other.right) * a_margin,
                 std::max(a_one.up, a_other.up) * a_margin, std::min(a_one.down, a_other.down) * a_margin };
    }

    // Where a point a_depth metres straight ahead of the head lands in an eye's image, as fractions from the image's top
    // left. a_eyeOffsetX: the eye's distance right of the head, in metres. a_depth <= 0 means infinitely far: the eye's own
    // axis. A headset's eye images are asymmetric, so that axis is not the image's centre: anything drawn at the same
    // image position in both eyes makes them diverge.
    struct ImagePoint { float u = 0, v = 0; };
    inline ImagePoint PointAheadInEye(const EyeTangents& a_eye, float a_eyeOffsetX, float a_depth)
    {
        const float x = a_depth > 0 ? -a_eyeOffsetX / a_depth : 0.0f;
        return { (x - a_eye.left) / (a_eye.right - a_eye.left), a_eye.up / (a_eye.up - a_eye.down) };
    }

    // ---- The play space -------------------------------------------------------------------------------------------------------
    // Tracking space has x right, y up, -z forward, but "forward" there is whatever the runtime picked. The anchor says which way and
    // where the player stands in it: straight ahead and the spot under the camera, set at a load or by recentring.
    inline float WrapPi(float a_rad)
    {
        while (a_rad > kPi) a_rad -= 2 * kPi;
        while (a_rad < -kPi) a_rad += 2 * kPi;
        return a_rad;
    }

    // [Input] bSmoothTurn: how far the right stick at a_stick (-1 to 1, right positive) turns the player in a_seconds. Nothing inside the
    // deadzone, then evenly more up to a_degreesPerSecond with the stick all the way over. a_seconds is capped at a_maxSeconds, so a stall
    // or a load doesn't come out as a jump. Radians, clockwise from above positive, as the engine's heading.
    inline float SmoothTurnStep(float a_stick, float a_deadzone, float a_degreesPerSecond, float a_seconds, float a_maxSeconds)
    {
        const float mag = std::fabs(a_stick);
        if (mag <= a_deadzone || a_seconds <= 0.0f) return 0.0f;
        const float amount = std::min(1.0f, (mag - a_deadzone) / (1.0f - a_deadzone));
        return Rad(a_degreesPerSecond) * amount * std::min(a_seconds, a_maxSeconds) * (a_stick < 0.0f ? -1.0f : 1.0f);
    }

    // Turning by a_yaw about the up axis, clockwise seen from above: forward, -z, goes to (sin a, 0, -cos a) under its transpose.
    inline Mat3 RotY(float a_yaw)
    {
        const float c = std::cos(a_yaw), s = std::sin(a_yaw);
        Mat3 r;
        r.m[0][0] = c; r.m[0][2] = s; r.m[2][0] = -s; r.m[2][2] = c;
        return r;
    }

    // Tipping by a_pitch about the right axis: forward, -z, goes to (0, sin a, -cos a), up for a positive pitch.
    inline Mat3 RotX(float a_pitch)
    {
        const float c = std::cos(a_pitch), s = std::sin(a_pitch);
        Mat3 r;
        r.m[1][1] = c; r.m[1][2] = -s; r.m[2][1] = s; r.m[2][2] = c;
        return r;
    }

    // The way a device faces in tracking space: clockwise from -z seen from above, in radians.
    inline float TrackingYaw(const Mat3& a_rot)
    {
        const Vec3 f = Mul(a_rot, Vec3{ 0, 0, -1 });
        return std::atan2(f.x, -f.z);
    }

    struct PlayAnchor { float yaw = 0, x = 0, z = 0; };
    inline PlayAnchor AnchorAt(float a_x, float a_z, const Mat3& a_rot) { return { TrackingYaw(a_rot), a_x, a_z }; }

    // How far a point in tracking space is from the anchor, in the world (x east, y north), for a player whose heading is
    // a_heading (clockwise from north). z of the result is 0.
    inline Vec3 OffsetInWorld(const PlayAnchor& a_anchor, float a_x, float a_z, float a_heading, float a_unitsPerMetre)
    {
        const float dx = a_x - a_anchor.x, dz = a_z - a_anchor.z;
        const float cy = std::cos(a_anchor.yaw), sy = std::sin(a_anchor.yaw);
        const float right = dx * cy + dz * sy, forward = dx * sy - dz * cy;
        const float ch = std::cos(a_heading), sh = std::sin(a_heading);
        return { (right * ch + forward * sh) * a_unitsPerMetre, (-right * sh + forward * ch) * a_unitsPerMetre, 0 };
    }

    // A stick pushed relative to something facing a_relative clockwise of the player, as a push relative to the player.
    inline void RotateStick(float& a_x, float& a_y, float a_relative)
    {
        const float c = std::cos(a_relative), s = std::sin(a_relative);
        const float x = a_x * c + a_y * s, y = -a_x * s + a_y * c;
        a_x = x; a_y = y;
    }

    inline float HeadingOf(const Vec3& a_forward) { return std::atan2(a_forward.x, a_forward.y); }
    inline float PitchOf(const Vec3& a_forward) { return std::atan2(a_forward.z, std::sqrt(a_forward.x * a_forward.x + a_forward.y * a_forward.y)); }

    // The least turn that takes a_from's way onto a_to's. Exactly opposite, none: there's no telling which way round.
    inline Mat3 TurnFromTo(const Vec3& a_from, const Vec3& a_to)
    {
        const Vec3 f = Normalized(a_from), t = Normalized(a_to);
        const Vec3 axis = Cross(f, t);
        const float s = Length(axis), c = Dot(f, t);
        if (s < 1e-6f) return Mat3{};
        const Vec3 u = Scale(axis, 1.0f / s);
        const auto turn = [&](const Vec3& v) {   // Rodrigues
            return Add(Add(Scale(v, c), Scale(Cross(u, v), s)), Scale(u, Dot(u, v) * (1 - c)));
        };
        return FromColumns(turn({ 1, 0, 0 }), turn({ 0, 1, 0 }), turn({ 0, 0, 1 }));
    }

    // The game's camera states by number (CameraState, 0 to 12), as the log names them.
    inline constexpr const char* kCameraStateNames[13]{ "first person", "auto vanity", "VATS", "free", "iron sights", "transition", "tween",
        "animated", "third person", "furniture", "mount", "bleedout", "dialogue" };

    // [Camera] sFirstPersonStates: whether a_state is on a_list, comma-separated, each a state's number or its name as
    // kCameraStateNames has it, any case, with or without its spaces ("bleedout", "Furniture", "thirdperson", "9").
    inline bool CameraStateListed(std::string_view a_list, int a_state)
    {
        const auto same = [](std::string_view a_entry, std::string_view a_name) {
            std::size_t i = 0;
            for (const char c : a_name) {
                if (c == ' ') continue;
                while (i < a_entry.size() && (a_entry[i] == ' ' || a_entry[i] == '_' || a_entry[i] == '\t')) ++i;
                if (i == a_entry.size() || (a_entry[i] | 0x20) != (c | 0x20)) return false;
                ++i;
            }
            while (i < a_entry.size() && (a_entry[i] == ' ' || a_entry[i] == '_' || a_entry[i] == '\t')) ++i;
            return i == a_entry.size();
        };
        while (!a_list.empty()) {
            const auto comma = a_list.find(',');
            std::string_view entry = a_list.substr(0, comma);
            a_list.remove_prefix(comma == std::string_view::npos ? a_list.size() : comma + 1);
            while (!entry.empty() && (entry.front() == ' ' || entry.front() == '\t')) entry.remove_prefix(1);
            while (!entry.empty() && (entry.back() == ' ' || entry.back() == '\t')) entry.remove_suffix(1);
            if (entry.empty()) continue;
            if (entry.find_first_not_of("0123456789") == std::string_view::npos) {
                if (entry.size() < 4) {
                    int n = 0;
                    for (const char c : entry) n = n * 10 + (c - '0');
                    if (n == a_state) return true;
                }
                continue;
            }
            if (a_state >= 0 && a_state < 13 && same(entry, kCameraStateNames[a_state])) return true;
        }
        return false;
    }
}
