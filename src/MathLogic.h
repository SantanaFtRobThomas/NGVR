#pragma once
// row-major float[3][3] applied to column vectors, v' = M v: a matrix's columns are the images of the axes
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

    // the engine's own figure: 1 unit = 1.428 cm
    constexpr float kUnitsPerMetre = 70.0f;

    inline Vec3 TrackingToGame(const Vec3& t) { return { t.x, -t.z, t.y }; }   // right->east, forward(-z)->north, up->up

    struct Gaze { Vec3 forward, up, right; };
    inline Gaze GazeOf(const Mat3& a_trackingRot)
    {
        return { TrackingToGame(Mul(a_trackingRot, Vec3{ 0, 0, -1 })),
                 TrackingToGame(Mul(a_trackingRot, Vec3{ 0, 1, 0 })),
                 TrackingToGame(Mul(a_trackingRot, Vec3{ 1, 0, 0 })) };
    }

    // axes are stored as +-(index+1), index 0 x, 1 y, 2 z, negative for the opposite direction
    struct CameraAxes { int forward = 2, up = 3, right = 1; };  // the camera root node: forward +y, up +z, right +x (measured, see Camera.cpp)

    inline Vec3 AxisVec(int a_signedAxis)
    {
        const int i = (a_signedAxis < 0 ? -a_signedAxis : a_signedAxis) - 1;
        const float s = a_signedAxis < 0 ? -1.0f : 1.0f;
        return { i == 0 ? s : 0.0f, i == 1 ? s : 0.0f, i == 2 ? s : 0.0f };
    }

    inline Mat3 CameraRotation(const Gaze& g, const CameraAxes& a_axes)
    {
        const Mat3 L = FromColumns(AxisVec(a_axes.forward), AxisVec(a_axes.up), AxisVec(a_axes.right));
        const Mat3 W = FromColumns(g.forward, g.up, g.right);
        // since L is orthonormal, M L = W gives M = W L^T
        return Mul(W, Transpose(L));
    }

    // raw tangents are swapped: OpenVR's pfTop (negative) is the lower plane, pfBottom the upper (Driver_API_Documentation.md)
    struct EyeTangents { float left = 0, right = 0, up = 0, down = 0; };   // y up: left and down negative
    inline EyeTangents EyeTangentsFromRaw(float a_left, float a_right, float a_rawTop, float a_rawBottom)
    {
        return { a_left, a_right, a_rawBottom, a_rawTop };
    }

    // widened by a_margin for a head still turning between the cull and the render; 1 is no margin
    inline EyeTangents WholeView(const EyeTangents& a_one, const EyeTangents& a_other, float a_margin)
    {
        return { std::min(a_one.left, a_other.left) * a_margin, std::max(a_one.right, a_other.right) * a_margin,
                 std::max(a_one.up, a_other.up) * a_margin, std::min(a_one.down, a_other.down) * a_margin };
    }

    // eye images are asymmetric, so the eye's axis isn't the image centre: one image position in both eyes diverges
    struct ImagePoint { float u = 0, v = 0; };
    inline ImagePoint PointAheadInEye(const EyeTangents& a_eye, float a_eyeOffsetX, float a_depth)
    {
        const float x = a_depth > 0 ? -a_eyeOffsetX / a_depth : 0.0f;
        return { (x - a_eye.left) / (a_eye.right - a_eye.left), a_eye.up / (a_eye.up - a_eye.down) };
    }

    inline float WrapPi(float a_rad)
    {
        while (a_rad > kPi) a_rad -= 2 * kPi;
        while (a_rad < -kPi) a_rad += 2 * kPi;
        return a_rad;
    }

    // radians clockwise from above; a_seconds capped so a stall or a load doesn't come out as a jump
    inline float SmoothTurnStep(float a_stick, float a_deadzone, float a_degreesPerSecond, float a_seconds, float a_maxSeconds)
    {
        const float mag = std::fabs(a_stick);
        if (mag <= a_deadzone || a_seconds <= 0.0f) return 0.0f;
        const float amount = std::min(1.0f, (mag - a_deadzone) / (1.0f - a_deadzone));
        return Rad(a_degreesPerSecond) * amount * std::min(a_seconds, a_maxSeconds) * (a_stick < 0.0f ? -1.0f : 1.0f);
    }

    // clockwise from above under its transpose: forward (-z) goes to (sin a, 0, -cos a)
    inline Mat3 RotY(float a_yaw)
    {
        const float c = std::cos(a_yaw), s = std::sin(a_yaw);
        Mat3 r;
        r.m[0][0] = c; r.m[0][2] = s; r.m[2][0] = -s; r.m[2][2] = c;
        return r;
    }

    // positive pitch tips forward (-z) up, to (0, sin a, -cos a)
    inline Mat3 RotX(float a_pitch)
    {
        const float c = std::cos(a_pitch), s = std::sin(a_pitch);
        Mat3 r;
        r.m[1][1] = c; r.m[1][2] = -s; r.m[2][1] = s; r.m[2][2] = c;
        return r;
    }

    // clockwise from -z seen from above, radians
    inline float TrackingYaw(const Mat3& a_rot)
    {
        const Vec3 f = Mul(a_rot, Vec3{ 0, 0, -1 });
        return std::atan2(f.x, -f.z);
    }

    struct PlayAnchor { float yaw = 0, x = 0, z = 0; };
    inline PlayAnchor AnchorAt(float a_x, float a_z, const Mat3& a_rot) { return { TrackingYaw(a_rot), a_x, a_z }; }

    // heading clockwise from north; the result is x east, y north, with z 0
    inline Vec3 OffsetInWorld(const PlayAnchor& a_anchor, float a_x, float a_z, float a_heading, float a_unitsPerMetre)
    {
        const float dx = a_x - a_anchor.x, dz = a_z - a_anchor.z;
        const float cy = std::cos(a_anchor.yaw), sy = std::sin(a_anchor.yaw);
        const float right = dx * cy + dz * sy, forward = dx * sy - dz * cy;
        const float ch = std::cos(a_heading), sh = std::sin(a_heading);
        return { (right * ch + forward * sh) * a_unitsPerMetre, (-right * sh + forward * ch) * a_unitsPerMetre, 0 };
    }

    inline void RotateStick(float& a_x, float& a_y, float a_relative)
    {
        const float c = std::cos(a_relative), s = std::sin(a_relative);
        const float x = a_x * c + a_y * s, y = -a_x * s + a_y * c;
        a_x = x; a_y = y;
    }

    inline float HeadingOf(const Vec3& a_forward) { return std::atan2(a_forward.x, a_forward.y); }
    inline float PitchOf(const Vec3& a_forward) { return std::atan2(a_forward.z, std::sqrt(a_forward.x * a_forward.x + a_forward.y * a_forward.y)); }

    // exactly opposite ways give no turn: there's no telling which way round
    inline Mat3 TurnFromTo(const Vec3& a_from, const Vec3& a_to)
    {
        const Vec3 f = Normalized(a_from), t = Normalized(a_to);
        const Vec3 axis = Cross(f, t);
        const float s = Length(axis), c = Dot(f, t);
        if (s < 1e-6f) return Mat3{};
        const Vec3 u = Scale(axis, 1.0f / s);
        const auto turn = [&](const Vec3& v) {   // the Rodrigues rotation formula
            return Add(Add(Scale(v, c), Scale(Cross(u, v), s)), Scale(u, Dot(u, v) * (1 - c)));
        };
        return FromColumns(turn({ 1, 0, 0 }), turn({ 0, 1, 0 }), turn({ 0, 0, 1 }));
    }

    // indexed by the game's CameraState, 0 to 12
    inline constexpr const char* kCameraStateNames[13]{ "first person", "auto vanity", "VATS", "free", "iron sights", "transition", "tween",
        "animated", "third person", "furniture", "mount", "bleedout", "dialogue" };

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
