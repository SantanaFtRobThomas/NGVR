// MathTests.cpp - frames and rotations: tracking space into the game, camera rotation from a gaze.
#include "MathLogic.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) < eps; }
static bool Near(const ngvr::math::Vec3& a, const ngvr::math::Vec3& b) { return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z); }

int main()
{
    using namespace ngvr::math;
    // Identity tracking rotation: looking along -z in tracking space is north in the game.
    Gaze g = GazeOf(Mat3{});
    CHECK(Near(g.forward, { 0, 1, 0 }));
    CHECK(Near(g.up, { 0, 0, 1 }));
    CHECK(Near(g.right, { 1, 0, 0 }));
    CHECK(Near(HeadingOf(g.forward), 0.0f));
    CHECK(Near(PitchOf(g.forward), 0.0f));

    // Turning the head 90 degrees to the left (about tracking +y) makes the forward -x in tracking, which is west.
    const float c = 0, s = 1;  // cos 90, sin 90
    Mat3 yawLeft; yawLeft.m[0][0] = c; yawLeft.m[0][2] = s; yawLeft.m[2][0] = -s; yawLeft.m[2][2] = c;
    g = GazeOf(yawLeft);
    CHECK(Near(g.forward, { -1, 0, 0 }));
    CHECK(Near(Deg(HeadingOf(g.forward)), -90.0f));

    // Looking up 30 degrees (about tracking +x): forward gains +y in tracking, which is +z (up) in the game.
    const float c30 = std::cos(Rad(30)), s30 = std::sin(Rad(30));
    Mat3 pitchUp; pitchUp.m[1][1] = c30; pitchUp.m[1][2] = -s30; pitchUp.m[2][1] = s30; pitchUp.m[2][2] = c30;
    g = GazeOf(pitchUp);
    CHECK(Near(Deg(PitchOf(g.forward)), 30.0f));
    CHECK(Near(g.forward.y, c30));

    // CameraRotation: whatever the node's axis convention, applying the result to the local forward axis gives the gaze.
    const CameraAxes conventions[]{ CameraAxes{ 2, 3, 1 }, CameraAxes{ 1, 3, -2 }, CameraAxes{ -3, 2, 1 } };
    // The default convention must be right-handed (forward x up = right), or CameraRotation is a reflection.
    {
        const CameraAxes d{};
        CHECK(Near(Cross(AxisVec(d.forward), AxisVec(d.up)), AxisVec(d.right)));
    }
    for (const CameraAxes& axes : conventions) {
        const Mat3 M = CameraRotation(g, axes);
        CHECK(Near(Mul(M, AxisVec(axes.forward)), g.forward));
        CHECK(Near(Mul(M, AxisVec(axes.up)), g.up));
        CHECK(Near(Mul(M, AxisVec(axes.right)), g.right));
        // orthonormal
        const Mat3 I = Mul(M, Transpose(M));
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) CHECK(Near(I.m[i][j], i == j ? 1.0f : 0.0f));
    }

    // RotZ turns east towards north.
    CHECK(Near(Mul(RotZ(Rad(90)), Vec3{ 1, 0, 0 }), { 0, 1, 0 }));
    CHECK(Near(TrackingToGame({ 0, 0, -2 }), { 0, 2, 0 }));
    std::puts("MathTests: ok");
    return 0;
}
