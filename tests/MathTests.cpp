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
    // The raw projection's vertical names are swapped: its "top" is the lower plane (the Quest 2's values through ALVR).
    {
        const EyeTangents l = EyeTangentsFromRaw(-1.1504f, 1.0f, -1.1918f, 1.1106f);
        const EyeTangents r = EyeTangentsFromRaw(-1.0f, 1.1504f, -1.1918f, 1.1106f);
        {   // The cull's view holds both eyes, and the margin goes outwards on every side.
            const EyeTangents all = WholeView(l, r, 1.0f);
            CHECK(all.left == -1.1504f && all.right == 1.1504f && all.up == 1.1106f && all.down == -1.1918f);
            const EyeTangents wide = WholeView(l, r, 2.0f);
            CHECK(wide.left == -2.3008f && wide.right == 2.3008f && wide.up == 2.2212f && wide.down == -2.3836f);
        }
        CHECK(Near(l.up, 1.1106f));
        CHECK(Near(l.down, -1.1918f));
        CHECK(l.up > 0 && l.down < 0);

        // Parallel lines of sight at any infinite depth: the same direction (no divergence) in both eyes.
        auto tangentAt = [](const EyeTangents& e, const ImagePoint& p) { return e.left + p.u * (e.right - e.left); };
        const ImagePoint fl = PointAheadInEye(l, -0.0315f, 0), fr = PointAheadInEye(r, 0.0315f, 0);
        CHECK(Near(tangentAt(l, fl), 0));
        CHECK(Near(tangentAt(r, fr), 0));
        CHECK(!Near(fl.u, 0.5f));   // the axis is not the image's centre on this headset
        CHECK(Near(fl.u + fr.u, 1.0f));

        // At a finite depth the two lines of sight meet at that depth, straight ahead of the head.
        const float depth = 2.0f;
        const ImagePoint nl = PointAheadInEye(l, -0.0315f, depth), nr = PointAheadInEye(r, 0.0315f, depth);
        CHECK(Near(-0.0315f + tangentAt(l, nl) * depth, 0));
        CHECK(Near(0.0315f + tangentAt(r, nr) * depth, 0));
        CHECK(nl.u > fl.u);   // converging: the left eye looks a little to the right of its axis
        CHECK(nr.u < fr.u);

        // Vertically, the point is at the same height in both eyes, on the axis measured down from the upper plane.
        CHECK(Near(nl.v, nr.v));
        CHECK(Near(l.up - nl.v * (l.up - l.down), 0));
    }

    std::puts("MathTests: ok");
    {   // The play space.
        namespace math = ngvr::math;
        const float q = math::kPi / 2;
        math::Mat3 I;
        CHECK(Near(math::TrackingYaw(I), 0));
        // A head turned 90 degrees right: its forward is +x. Its matrix's columns are its axes: right +z, up +y, back -x.
        const math::Mat3 rightTurn = math::FromColumns({ 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 });
        CHECK(Near(math::TrackingYaw(rightTurn), q));
        // RotY of that yaw takes its forward back to -z: the anchor's own direction is straight ahead.
        const auto ahead = math::Mul(math::Mul(math::RotY(q), rightTurn), math::Vec3{ 0, 0, -1 });
        CHECK(Near(ahead.x, 0)); CHECK(Near(ahead.z, -1));
        CHECK(Near(math::WrapPi(3 * q + q + q), q));   // 450 degrees is 90
        // Anchored at (1, 2) facing -z, heading north: a step right is east, a step forward (-z) is north.
        const auto a = math::AnchorAt(1, 2, I);
        auto o = math::OffsetInWorld(a, 2, 2, 0, 70);
        CHECK(Near(o.x, 70)); CHECK(Near(o.y, 0));
        o = math::OffsetInWorld(a, 1, 1, 0, 70);
        CHECK(Near(o.x, 0)); CHECK(Near(o.y, 70));
        // The same forward step with the player heading east goes east.
        o = math::OffsetInWorld(a, 1, 1, q, 70);
        CHECK(Near(o.x, 70)); CHECK(Near(o.y, 0));
        // Anchored facing +x (the room's right): a step along +x is forward. Heading north: north.
        const auto b = math::AnchorAt(0, 0, rightTurn);
        o = math::OffsetInWorld(b, 1, 0, 0, 1);
        CHECK(Near(o.x, 0)); CHECK(Near(o.y, 1));
        // A step along +z, facing +x, is to the right: east.
        o = math::OffsetInWorld(b, 0, 1, 0, 1);
        CHECK(Near(o.x, 1)); CHECK(Near(o.y, 0));
        // A stick pushed forward relative to something facing right of the player is a push to the player's right.
        float x = 0, y = 1;
        math::RotateStick(x, y, q);
        CHECK(Near(x, 1)); CHECK(Near(y, 0));
        x = 1; y = 0;                                   // and its right is the player's back
        math::RotateStick(x, y, q);
        CHECK(Near(x, 0)); CHECK(Near(y, -1));
    }
    {
        // RotX of a positive pitch tips forward up, and up back.
        CHECK(Near(Mul(RotX(Rad(90)), Vec3{ 0, 0, -1 }), { 0, 1, 0 }));
        CHECK(Near(Mul(RotX(Rad(90)), Vec3{ 0, 1, 0 }), { 0, 0, 1 }));
    }
    {
        // A rotation survives being a quaternion, however it's turned (each branch of QuatOf).
        const Mat3 turns[]{ Mat3{}, RotZ(Rad(40)), RotX(Rad(170)), RotY(Rad(175)), RotZ(Rad(178)), Mul(RotX(Rad(100)), RotZ(Rad(120))) };
        for (const auto& turn : turns) {
            const Mat3 back = MatOf(QuatOf(turn));
            for (const Vec3& v : { Vec3{ 1, 0, 0 }, Vec3{ 0, 1, 0 }, Vec3{ 0, 0, 1 } }) CHECK(Near(Mul(back, v), Mul(turn, v)));
        }
        // Slerp ends where it should, and the middle of a turn is half of it.
        const Quat a = QuatOf(RotZ(Rad(10))), b = QuatOf(RotZ(Rad(70)));
        CHECK(Near(Mul(MatOf(Slerp(a, b, 0)), Vec3{ 1, 0, 0 }), Mul(RotZ(Rad(10)), Vec3{ 1, 0, 0 })));
        CHECK(Near(Mul(MatOf(Slerp(a, b, 1)), Vec3{ 1, 0, 0 }), Mul(RotZ(Rad(70)), Vec3{ 1, 0, 0 })));
        CHECK(Near(Mul(MatOf(Slerp(a, b, 0.5f)), Vec3{ 1, 0, 0 }), Mul(RotZ(Rad(40)), Vec3{ 1, 0, 0 })));
        // The short way round, and two nearly equal rotations don't divide by nothing.
        const Quat far = QuatOf(RotZ(Rad(170))), over = QuatOf(RotZ(Rad(-170)));
        CHECK(Near(Mul(MatOf(Slerp(far, over, 0.5f)), Vec3{ 1, 0, 0 }), Vec3{ -1, 0, 0 }));
        CHECK(Near(Mul(MatOf(Slerp(a, a, 0.5f)), Vec3{ 1, 0, 0 }), Mul(RotZ(Rad(10)), Vec3{ 1, 0, 0 })));
    }
    {
        // Smooth turn: nothing in the deadzone, the full speed at full stick, half past the deadzone gives half, left is negative,
        // and a long gap counts as the cap.
        CHECK(SmoothTurnStep(0.1f, 0.15f, 90.0f, 0.1f, 0.05f) == 0.0f);
        CHECK(SmoothTurnStep(0.15f, 0.15f, 90.0f, 0.01f, 0.05f) == 0.0f);
        CHECK(std::fabs(SmoothTurnStep(1.0f, 0.15f, 90.0f, 0.01f, 0.05f) - Rad(0.9f)) < 1e-6f);
        CHECK(std::fabs(SmoothTurnStep(0.575f, 0.15f, 90.0f, 0.01f, 0.05f) - Rad(0.45f)) < 1e-6f);
        CHECK(std::fabs(SmoothTurnStep(-1.0f, 0.15f, 120.0f, 0.02f, 0.05f) + Rad(2.4f)) < 1e-6f);
        CHECK(std::fabs(SmoothTurnStep(1.0f, 0.15f, 90.0f, 2.0f, 0.05f) - Rad(4.5f)) < 1e-6f);
        CHECK(SmoothTurnStep(1.0f, 0.15f, 90.0f, 0.0f, 0.05f) == 0.0f);
        CHECK(SmoothTurnStep(1.2f, 0.15f, 90.0f, 0.01f, 0.05f) == SmoothTurnStep(1.0f, 0.15f, 90.0f, 0.01f, 0.05f));
    }
    {
        // [Camera] sFirstPersonStates: numbers or names, any case, spaces optional; nothing else matches.
        CHECK(CameraStateListed("bleedout,furniture", 11) && CameraStateListed("bleedout,furniture", 9));
        CHECK(!CameraStateListed("bleedout,furniture", 0) && !CameraStateListed("bleedout,furniture", 8));
        CHECK(CameraStateListed(" 11 , 9", 9) && CameraStateListed("2", 2) && !CameraStateListed("12", 2) && !CameraStateListed("1", 11));
        CHECK(CameraStateListed("ThirdPerson", 8) && CameraStateListed("third person", 8) && CameraStateListed("third_person", 8) && CameraStateListed("vats", 2));
        CHECK(!CameraStateListed("third", 8) && !CameraStateListed("bleedouts", 11) && !CameraStateListed("", 11) && !CameraStateListed(",,", 0));
        CHECK(!CameraStateListed("furniture", -1) && !CameraStateListed("furniture", 13) && !CameraStateListed("99999", 11));
    }
    return 0;
}
