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
            const auto at = PastTexel(x, y, 2144, 2337);
            CHECK(at[0] == 535 && at[1] == row);
        }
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
    std::printf("RayProbeTests passed\n");
    return 0;
}
