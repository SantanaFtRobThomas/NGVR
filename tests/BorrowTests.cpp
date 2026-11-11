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

    // bBorrowEdgeParts: the rows a ball spans in an eye looking along +y with z up, tangents 1 either way, 1000 by 2000 pixels.
    {
        EyeView eye;   // at the origin, forward +y, up +z, right +x
        const int ew = 1000, eh = 2000;
        // A ball dead ahead, 10 out, radius 1: tangents within 1/9 either way, rows 1000 -+ 111.1, columns up to 555.6.
        Ball ahead{ { 0, 10, 0 }, 1 };
        RowSpan s = EdgeRows(&ahead, 1, eye, ew, eh, 500, 0);
        CHECK(s.Any() && s.first == static_cast<int>(std::floor(1000 - 1000.0 / 9)) && s.last == static_cast<int>(std::ceil(1000 + 1000.0 / 9)));
        // Its picture doesn't reach column 600, so nothing; with 5 rows either side it's 5 wider.
        CHECK(!EdgeRows(&ahead, 1, eye, ew, eh, 600, 0).Any());
        RowSpan wide = EdgeRows(&ahead, 1, eye, ew, eh, 500, 5);
        CHECK(wide.first == s.first - 5 && wide.last == s.last + 5);
        // The picture's bound holds every point of the ball: sample its surface and check each lands inside.
        Ball off{ { 6, 9, 4 }, 2.5 };
        RowSpan o = EdgeRows(&off, 1, eye, ew, eh, 0, 0);
        CHECK(o.Any());
        for (int i = 0; i < 64; ++i)
            for (int j = 0; j <= 32; ++j) {
                const double th = 6.283185307179586 * i / 64, ph = 3.141592653589793 * j / 32;
                const double p[3]{ off.c[0] + off.r * std::sin(ph) * std::cos(th), off.c[1] + off.r * std::sin(ph) * std::sin(th), off.c[2] + off.r * std::cos(ph) };
                const double row = (1 - p[2] / p[1]) / 2 * eh;
                CHECK(row >= o.first - 1e-9 && row <= o.last + 1e-9);
            }
        // Two balls: the union of their rows. One left of column 900 counts for nothing.
        Ball two[2]{ { { 9, 10, 5 }, 1 }, { { -3, 10, -5 }, 1 } };
        RowSpan u = EdgeRows(two, 2, eye, ew, eh, 900, 0);
        RowSpan first = EdgeRows(&two[0], 1, eye, ew, eh, 900, 0);
        CHECK(u.Any() && u.first == first.first && u.last == first.last);
        RowSpan both = EdgeRows(two, 2, eye, ew, eh, 0, 0);
        CHECK(both.first == first.first && both.last == EdgeRows(&two[1], 1, eye, ew, eh, 0, 0).last);
        // Above the view: nothing. Over the near plane at the eye's height and right of it: from the near plane out it spans every row.
        Ball above{ { 0, 10, 30 }, 1 };
        CHECK(!EdgeRows(&above, 1, eye, ew, eh, 0, 0).Any());
        Ball beside{ { 3, 0.5, 0 }, 2 };
        RowSpan all = EdgeRows(&beside, 1, eye, ew, eh, 900, 0);
        CHECK(all.first == 0 && all.last == eh - 1);
        // Behind the eye, or nearer than the near plane all through: nothing. Over the near plane but well below the eye, an elbow: nothing,
        // as what of it is past the near plane is below the view. Left of the eye, over the near plane: it doesn't reach column 500.
        Ball behind{ { 3, -10, 0 }, 2 }, tooNear{ { 3, 0.2, 0 }, 0.5 }, elbow{ { 3, 0.5, -10 }, 2 }, leftOf{ { -5, 0.5, 0 }, 2 };
        CHECK(!EdgeRows(&behind, 1, eye, ew, eh, 0, 0).Any() && !EdgeRows(&tooNear, 1, eye, ew, eh, 0, 0).Any());
        CHECK(!EdgeRows(&elbow, 1, eye, ew, eh, 0, 0).Any() && !EdgeRows(&leftOf, 1, eye, ew, eh, 500, 0).Any());
        // A ball over the near plane: every point of it past the plane lands inside its rows.
        Ball cut{ { 2, 1.5, -3 }, 2.5 };
        RowSpan c = EdgeRows(&cut, 1, eye, ew, eh, 0, 0);
        CHECK(c.Any());
        for (int i = 0; i < 64; ++i)
            for (int j = 0; j <= 32; ++j)
                for (double f : { 0.25, 0.5, 0.75, 1.0 }) {
                    const double th = 6.283185307179586 * i / 64, ph = 3.141592653589793 * j / 32;
                    const double p[3]{ cut.c[0] + f * cut.r * std::sin(ph) * std::cos(th), cut.c[1] + f * cut.r * std::sin(ph) * std::sin(th), cut.c[2] + f * cut.r * std::cos(ph) };
                    if (p[1] < 1.0) continue;
                    const double row = (1 - p[2] / p[1]) / 2 * eh;
                    if (row < 0 || row > eh) continue;
                    CHECK(row >= c.first - 1e-9 && row <= c.last + 1 + 1e-9);
                }
        // A turned eye: the same ball moved with it lands on the same rows.
        EyeView turned;
        turned.at[0] = 100; turned.at[1] = -50; turned.at[2] = 20;
        turned.forward[0] = 1; turned.forward[1] = 0; turned.right[0] = 0; turned.right[1] = -1;
        Ball moved{ { 100 + 10, -50 - 0, 20 + 0 }, 1 };
        RowSpan t = EdgeRows(&moved, 1, turned, ew, eh, 500, 0);
        CHECK(t.first == s.first && t.last == s.last);
    }

    // BoxBalls: a blade 60 long, 6 wide and 1 thick is ten balls along it, each holding its tenth; a cube is one; none past a_most.
    {
        const double lo[3]{ -3, 0, -0.5 }, hi[3]{ 3, 60, 0.5 };
        Ball balls[16];
        const int n = BoxBalls(lo, hi, balls, 16);
        CHECK(n == 10);
        for (int k = 0; k < n; ++k) {
            CHECK(Near(balls[k].c[0], 0) && Near(balls[k].c[1], 3 + 6 * k) && Near(balls[k].c[2], 0));
            CHECK(Near(balls[k].r, std::sqrt(9 + 9 + 0.25)));
        }
        // Every point of the box is in a ball.
        for (double x : { -3.0, 0.0, 3.0 })
            for (double y : { 0.0, 7.3, 29.9, 60.0 })
                for (double z : { -0.5, 0.5 }) {
                    bool in = false;
                    for (int k = 0; k < n; ++k) {
                        const double d = std::sqrt((x - balls[k].c[0]) * (x - balls[k].c[0]) + (y - balls[k].c[1]) * (y - balls[k].c[1]) + (z - balls[k].c[2]) * (z - balls[k].c[2]));
                        in = in || d <= balls[k].r + 1e-9;
                    }
                    CHECK(in);
                }
        CHECK(BoxBalls(lo, hi, balls, 4) == 4 && Near(balls[3].c[1], 52.5) && Near(balls[0].r, std::sqrt(9 + 7.5 * 7.5 + 0.25)));
        const double clo[3]{ 0, 0, 0 }, chi[3]{ 2, 2, 2 };
        CHECK(BoxBalls(clo, chi, balls, 16) == 1 && Near(balls[0].r, std::sqrt(3.0)) && Near(balls[0].c[0], 1));
        const double bad[3]{ 1, 1, 1 };
        CHECK(BoxBalls(chi, bad, balls, 16) == 0 && BoxBalls(lo, hi, balls, 0) == 0);
    }

    std::printf("BorrowTests: all passed\n");
    return 0;
}
