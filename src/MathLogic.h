#pragma once
// MathLogic.h - small 3x3/vector maths with no game or Windows dependency, tested in tests/MathTests.cpp.
// Matrices are row-major float[3][3] applied to column vectors: v' = M v, so M's columns are the images of the axes.
#include <cmath>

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

    inline float HeadingOf(const Vec3& a_forward) { return std::atan2(a_forward.x, a_forward.y); }
    inline float PitchOf(const Vec3& a_forward) { return std::atan2(a_forward.z, std::sqrt(a_forward.x * a_forward.x + a_forward.y * a_forward.y)); }
}
