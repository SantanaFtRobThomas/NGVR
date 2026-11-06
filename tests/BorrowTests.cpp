// BorrowTests.cpp - the matrix that takes a left-eye pixel to the right eye, and the first person's zone.
#include "BorrowLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(double a, double b, double eps = 1e-6) { return std::fabs(a - b) < eps; }

using namespace ngvr::borrow;

// The game's projection, row vectors: x and y scaled, the frustum's offset in the third row, which ends (x y 1 1), and (0 0 -3 0) under
// it: depth 0 three units out, 1 at infinity.
static void Projection(float* a_p, float a_sx, float a_sy, float a_ox, float a_oy)
{
    for (int i = 0; i < 16; ++i) a_p[i] = 0;
    a_p[0] = a_sx; a_p[5] = a_sy;
    a_p[8] = a_ox; a_p[9] = a_oy; a_p[10] = 1; a_p[11] = 1;
    a_p[14] = -3;
}

// World to view, row vectors: the view's right, up and forward axes as the columns.
static Mat4 View(double a_yaw)
{
    const double c = std::cos(a_yaw), s = std::sin(a_yaw);
    // forward (s, c, 0), right (c, -s, 0), up (0, 0, 1), as the game's z-up world
    return { c, 0, s, 0,
             -s, 0, c, 0,
             0, 1, 0, 0,
             0, 0, 0, 1 };
}

static void ToFloats(const Mat4& a_m, float* a_out) { for (int i = 0; i < 16; ++i) a_out[i] = static_cast<float>(a_m[i]); }

// A world point through one eye: normalised device coordinates and depth.
static Ndc Project(const float* a_viewProj, const float* a_pos, const double* a_point)
{
    const double v[4]{ a_point[0] - a_pos[0], a_point[1] - a_pos[1], a_point[2] - a_pos[2], 1.0 };
    double o[4]{};
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k < 4; ++k) o[c] += v[k] * a_viewProj[k * 4 + c];
    Ndc n;
    n.ok = o[3] > 0;
    n.x = o[0] / o[3]; n.y = o[1] / o[3]; n.depth = o[2] / o[3];
    return n;
}

int main()
{
    // Inverting.
    {
        const Mat4 m{ 2, 0, 0, 0, 0, 3, 0, 0, 1, 2, 1, 1, 0, 0, -3, 0 };
        Mat4 inv{};
        CHECK(Invert(m, inv));
        const Mat4 i = Mul(m, inv);
        for (int k = 0; k < 16; ++k) CHECK(Near(i[k], k % 5 == 0 ? 1.0 : 0.0, 1e-12));
        Mat4 singular{};
        CHECK(!Invert(singular, inv));
    }

    // Depth and distance.
    float projL[16], projR[16];
    Projection(projL, 0.9f, 0.85f, 0.07f, -0.01f);
    Projection(projR, 0.9f, 0.85f, -0.07f, -0.01f);
    CHECK(Near(DepthAt(projL, 3.0), 0.0));
    CHECK(Near(DepthAt(projL, 300.0), 0.99));
    CHECK(Near(ViewZ(projL, DepthAt(projL, 123.0)), 123.0, 1e-9));

    // Two eyes 4.42 units apart along the view's right axis, looking 30 degrees round.
    const double yaw = 0.5236;
    const Mat4 view = View(yaw);
    float vpL[16], vpR[16];
    ToFloats(Mul(view, FromFloats(projL)), vpL);
    ToFloats(Mul(view, FromFloats(projR)), vpR);
    const double right[3]{ std::cos(yaw), -std::sin(yaw), 0 };
    const float posL[3]{ 1000.0f, -2000.0f, 150.0f };
    const float posR[3]{ posL[0] + static_cast<float>(4.42 * right[0]), posL[1] + static_cast<float>(4.42 * right[1]), posL[2] };

    Mat4 toRight{}, toLeft{};
    CHECK(EyeToEye(vpL, posL, vpR, posR, toRight));
    CHECK(EyeToEye(vpR, posR, vpL, posL, toLeft));

    // Points near and far land in the right eye where the right eye's own projection puts them, and come back.
    const double fwd[3]{ std::sin(yaw), std::cos(yaw), 0 };
    for (const double dist : { 10.0, 40.0, 700.0, 50000.0 }) {
        for (const double side : { -0.6, 0.0, 0.4 }) {
            const double p[3]{ posL[0] + fwd[0] * dist + right[0] * side * dist, posL[1] + fwd[1] * dist + right[1] * side * dist, posL[2] + 0.2 * dist };
            const Ndc l = Project(vpL, posL, p), r = Project(vpR, posR, p);
            CHECK(l.ok && r.ok);
            const Ndc m = Apply(toRight, l.x, l.y, l.depth);
            CHECK(m.ok);
            CHECK(Near(m.x, r.x, 1e-5) && Near(m.y, r.y, 1e-5) && Near(m.depth, r.depth, 1e-6));
            const Ndc back = Apply(toLeft, m.x, m.y, m.depth);
            CHECK(back.ok && Near(back.x, l.x, 1e-5) && Near(back.y, l.y, 1e-5) && Near(back.depth, l.depth, 1e-6));
        }
    }

    // Infinity, depth 1: no parallax, only the frustums' difference, the left's offset less the right's.
    {
        const Ndc m = Apply(toRight, 0.0, 0.0, 1.0);
        CHECK(m.ok && Near(m.depth, 1.0, 1e-6));
        CHECK(Near(m.x, -0.07 + -0.07, 1e-5) && Near(m.y, 0.0, 1e-5));
    }

    // The shift at the left eye's centre, in pixels: at infinity the frustums' difference; nearer, the eyes' distance over the depth, to
    // the left, as the right eye sees a near thing further left.
    const int w = 2000, h = 2200;
    {
        const Shift far = ShiftAt(toRight, 1.0, w, h);
        CHECK(far.ok && Near(far.x, -0.14 * w / 2, 1e-2) && Near(far.y, 0.0, 1e-2));
        const double z = 14.0;   // 20 cm at 70 units a metre
        const Shift nearShift = ShiftAt(toRight, DepthAt(projL, z), w, h);
        CHECK(nearShift.ok && Near(nearShift.x, (-0.14 - 4.42 * 0.9 / z) * w / 2, 1e-2) && Near(nearShift.y, 0.0, 1e-2));
        const Zone zone = FirstPersonZone(toRight, projL, z, w, h, 16);
        CHECK(zone.ok);
        CHECK(zone.left == static_cast<int>(std::floor(nearShift.x)) - 16);
        CHECK(zone.right == static_cast<int>(std::ceil(far.x)) + 16);
        CHECK(zone.left < zone.right && zone.rows == 16);
    }

    std::printf("BorrowTests: all passed\n");
    return 0;
}
