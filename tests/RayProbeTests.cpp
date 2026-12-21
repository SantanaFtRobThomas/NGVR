#include "RayProbeLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    using namespace ngvr::rayprobe;

    // row vectors as the game keeps them: looking along +y, z up, depth 0 at near and 1 at infinity
    void ViewProj(float a_out[16])
    {
        const double n = 10.0, f = 1.0 / std::tan(0.5 * 1.6);   // near 10 units, about 92 degrees across
        const double view[16]{ 1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 1 };   // x right, z up to y up, y ahead to z ahead
        const double proj[16]{ f, 0, 0, 0, 0, f, 0, 0, 0, 0, 1, 1, 0, 0, -n, 0 };
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c) {
                double s = 0;
                for (int k = 0; k < 4; ++k) s += view[r * 4 + k] * proj[k * 4 + c];
                a_out[r * 4 + c] = static_cast<float>(s);
            }
    }

    void RoundTrip()
    {
        float vp[16];
        ViewProj(vp);
        const float eye[3]{ 1000.0f, -2000.0f, 300.0f }, anchor[3]{ 990.0f, -2010.0f, 300.0f };
        Constants c;
        CHECK(Fill(c, vp, eye, anchor, 1000, 800, false, true));
        CHECK(c.eyeFromAnchor[0] == 10.0f && c.eyeFromAnchor[1] == 10.0f && c.eyeFromAnchor[2] == 0.0f);
        CHECK(c.info[0] == 1000.0f && c.info[1] == 800.0f && c.info[2] == 0.0f && c.info[3] == 1.0f);
        // a point 500 ahead, 100 right and 50 up of the eye, projected as the game draws it, comes back
        const double rel[4]{ 100, 500, 50, 1 };
        double clip[4]{};
        for (int col = 0; col < 4; ++col)
            for (int k = 0; k < 4; ++k) clip[col] += rel[k] * vp[k * 4 + col];
        const double ndcX = clip[0] / clip[3], ndcY = clip[1] / clip[3], depth = clip[2] / clip[3];
        CHECK(depth > 0 && depth < 1);
        const double px = (ndcX + 1) * 0.5 * 1000 - 0.5, py = (1 - ndcY) * 0.5 * 800 - 0.5;
        const auto back = PixelToAnchored(c, px, py, depth);
        CHECK(std::abs(back[0] - 110) < 0.05 && std::abs(back[1] - 510) < 0.05 && std::abs(back[2] - 50) < 0.05);
        // nearer depth is nearer the eye
        const auto closer = PixelToAnchored(c, px, py, depth * 0.5);
        CHECK(closer[1] < back[1]);
        float singular[16]{};
        CHECK(!Fill(c, singular, eye, anchor, 1, 1, false, false));
        CHECK(!Fill(c, nullptr, eye, anchor, 1, 1, false, false));
    }

    // the game's row-vector view-projection for an eye turned a_yaw degrees about the vertical
    void Turned(double a_yaw, float a_out[16])
    {
        float vp[16];
        ViewProj(vp);
        const double r = a_yaw * 3.14159265358979 / 180, c = std::cos(r), s = std::sin(r);
        const double turn[16]{ c, -s, 0, 0, s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) {
                double sum = 0;
                for (int k = 0; k < 4; ++k) sum += turn[i * 4 + k] * vp[k * 4 + j];
                a_out[i * 4 + j] = static_cast<float>(sum);
            }
    }

    void Project(const float a_vp[16], const double a_rel[3], double& a_x, double& a_y, double& a_depth)
    {
        double clip[4]{};
        for (int col = 0; col < 4; ++col)
            for (int k = 0; k < 4; ++k) clip[col] += (k < 3 ? a_rel[k] : 1.0) * a_vp[k * 4 + col];
        a_x = clip[0] / clip[3];
        a_y = clip[1] / clip[3];
        a_depth = clip[2] / clip[3];
    }

    void History()
    {
        // last frame's eye, then this frame's: stepped 30 right and 50 ahead and turned 12 degrees
        float past[16], now[16], nowInv[16];
        Turned(0, past);
        Turned(12, now);
        const double pastEye[3]{ 1000, -2000, 300 }, eye[3]{ 1030, -1950, 300 }, move[3]{ 30, 50, 0 };
        Constants c;
        const float eyeF[3]{ 1030, -1950, 300 };
        CHECK(Fill(c, now, eyeF, eyeF, 2144, 2337, false, false));
        std::copy(std::begin(c.clipToRel), std::end(c.clipToRel), nowInv);
        for (const double w : { -0.3, 0.0, 0.4 }) {
            const double world[3]{ 1100 + 400 * w, -1300, 300 + 120 * w };
            const double relNow[3]{ world[0] - eye[0], world[1] - eye[1], world[2] - eye[2] };
            const double relPast[3]{ world[0] - pastEye[0], world[1] - pastEye[1], world[2] - pastEye[2] };
            double x, y, d, px, py, pd, gotX, gotY;
            Project(now, relNow, x, y, d);
            Project(past, relPast, px, py, pd);
            CHECK(Reproject(nowInv, past, move, x, y, d, gotX, gotY));
            CHECK(std::abs(gotX - px) < 1e-4 && std::abs(gotY - py) < 1e-4);
            CHECK(std::abs(x - px) > 0.05);
        }
        // standing still, each half-size texel's own pixel comes back to it at the odd height, the bottom row too
        for (const int row : { 0, 600, 1167, 1168 }) {
            const double y = 1 - (row * 2 + 0.5) / 2337 * 2, x = (535 * 2 + 0.5) / 2144 * 2 - 1;
            const auto at = PastSpot(x, y, 2144, 2337);
            CHECK(std::abs(at[0] - 535) < 1e-6 && std::abs(at[1] - row) < 1e-6);
        }
        // dynamic DLSS drew last frame at 0.95 a side and this one at 0.9
        {
            const double u = (400 * 2 + 0.5) / 1930, v = (500 * 2 + 0.5) / 2104;
            const auto at = PastSpot(u * 2 - 1, 1 - v * 2, 2037, 2221);
            CHECK(std::abs((at[0] * 2 + 0.5) / 2037 - u) < 1e-9 && std::abs((at[1] * 2 + 0.5) / 2221 - v) < 1e-9);
        }
        // the whole target taken for a picture 0.95 of it: a wall comes out past the rays' lift of 2.6
        {
            Constants right, wrong;
            CHECK(Fill(right, past, eyeF, eyeF, 2037, 2221, false, false));
            CHECK(Fill(wrong, past, eyeF, eyeF, 2144, 2337, false, false));
            const double spot[3]{ 150, 400, 60 };
            double x, y, d;
            Project(past, spot, x, y, d);
            const double px = (x * 0.5 + 0.5) * 2037 - 0.5, py = (0.5 - y * 0.5) * 2221 - 0.5;
            const auto a = PixelToAnchored(right, px, py, d), b = PixelToAnchored(wrong, px, py, d);
            const auto off = [&](const auto& a_p) { return std::sqrt((a_p[0] - spot[0]) * (a_p[0] - spot[0]) + (a_p[1] - spot[1]) * (a_p[1] - spot[1]) + (a_p[2] - spot[2]) * (a_p[2] - spot[2])); };
            CHECK(off(a) < 0.05);
            CHECK(off(b) > 10);
        }
        // the view creeps a tenth of a texel a frame, so after 40 frames the shade sits four texels over
        std::array<double, 64> held{}, nearest{};
        held[40] = nearest[40] = 1;
        for (int frame = 0; frame < 40; ++frame) {
            std::array<double, 64> a{}, b{};
            for (int h = 0; h < 63; ++h) {
                const double u = (h * 2 + 0.5 + 0.2) / 128;   // where pixel 2h was, a fifth of a pixel along
                const double spot = PastSpot(u * 2 - 1, 0, 128, 128)[0];
                const int low = static_cast<int>(std::floor(spot));
                a[h] = held[low] * (1 - (spot - low)) + held[std::min(low + 1, 63)] * (spot - low);
                b[h] = nearest[static_cast<int>(std::floor(spot + 0.5))];
            }
            held = a;
            nearest = b;
        }
        const auto middle = [](const auto& a_row) {
            double at = 0, sum = 0;
            for (std::size_t i = 0; i < a_row.size(); ++i) { at += a_row[i] * static_cast<double>(i); sum += a_row[i]; }
            return at / sum;
        };
        CHECK(std::abs(middle(held) - 36) < 0.01);
        CHECK(middle(nearest) == 40);   // the nearest texel alone never moves: the shade sticks to the screen
    }

    void Planes()
    {
        float m[16];
        Turned(0, m);
        const auto planes = PlanesOf(m);
        // straight ahead is +y here; walk right until the picture's edge, then past it
        const float ahead[3]{ 0, 500, 0 }, behind[3]{ 0, -500, 0 };
        CHECK(planes.Any(ahead, 0) && planes.Whole(ahead, 10));
        CHECK(!planes.Any(behind, 10));
        float edge = 0;
        for (float x = 0; x < 5000; x += 1) {
            const double rel[3]{ x, 500, 0 };
            double cx, cy, d;
            Project(m, rel, cx, cy, d);
            if (cx > 1) { edge = x; break; }
        }
        CHECK(edge > 50);
        const float in[3]{ edge - 5, 500, 0 }, out[3]{ edge + 60, 500, 0 };
        CHECK(planes.Any(in, 0) && !planes.Whole(in, 50));
        CHECK(!planes.Any(out, 0) && planes.Any(out, 100) && !planes.Whole(out, 1));
    }

    void Boxes()
    {
        const auto boxes = ProbeBoxes();
        CHECK(boxes.size() == 48);
        int low = 0;
        for (const auto& b : boxes) {
            const double r = std::hypot(b.x, b.y);
            CHECK(r > 200 && r < 900);
            CHECK(b.size >= 40 && b.size <= 85);
            low += b.z < 0;
        }
        CHECK(low == 24);
        const auto rows = InstanceRows(boxes[5]);
        CHECK(rows[0] == boxes[5].size && rows[5] == boxes[5].size && rows[10] == boxes[5].size);
        CHECK(rows[3] == boxes[5].x && rows[7] == boxes[5].y && rows[11] == boxes[5].z);
        CHECK(rows[1] == 0 && rows[4] == 0 && rows[8] == 0);
        for (auto i : CubeIndices()) CHECK(i < 8);
        CHECK(ClampLevel(-1) == kOff && ClampLevel(9) == kScene && ClampLevel(5) == kShown && ClampLevel(3) == kFenceTrip);
    }

    void Ao()
    {
        // the AO's level is past every probe level, and iProbe can't reach it
        CHECK(FrameLevel(0, true) == kAo && FrameLevel(6, true) == kAo && FrameLevel(9, false) == kScene && FrameLevel(2, false) == kDepthCopy);
        static_assert(kAo > kScene && kAo >= kShown);
        Constants c{};
        FillAo(c, 1072, 1169, 100, 65537, 2, 3000);
        CHECK(c.mode[0] == 2 && c.mode[1] == 1072 && c.mode[2] == 1169 && c.mode[3] == 3000);
        CHECK(c.light[0] == 100 && c.light[1] == 1 && c.light[2] == 2 && c.light[3] > 0);
    }
}

int main()
{
    RoundTrip();
    Boxes();
    Ao();
    History();
    Planes();
    std::printf("RayProbeTests passed\n");
    return 0;
}
