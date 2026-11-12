// TerminalTests.cpp - where a line meets a terminal's glass, and the picture's point there.
#include "TerminalLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::terminal;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float tol = 1e-4f) { return std::fabs(a - b) <= tol; }

    // A flat glass as trm4's 'Screen:0' lies: x across (u 0 to 1 over -14.4 to 14.4), z up (v 0 at 11.5, 1 at -11.5), facing -y,
    // as two triangles.
    Glass FlatGlass(float a_y = 0)
    {
        Glass g;
        g.points = { { -14.4f, a_y, 11.5f }, { 14.4f, a_y, 11.5f }, { -14.4f, a_y, -11.5f }, { 14.4f, a_y, -11.5f } };
        g.uv = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } };
        g.triangles = { { 0, 1, 2 }, { 2, 1, 3 } };
        return g;
    }
}

int main()
{
    {   // Straight on at the middle: half and half, 50 units on.
        const auto h = HitGlass(FlatGlass(), { 0, -50, 0 }, { 0, 1, 0 });
        CHECK(h.hit && Near(h.u, 0.5f) && Near(h.v, 0.5f) && Near(h.along, 50));
    }
    {   // The top left corner's quarter: u a quarter, v a quarter.
        const auto h = HitGlass(FlatGlass(), { -7.2f, -50, 5.75f }, { 0, 1, 0 });
        CHECK(h.hit && Near(h.u, 0.25f) && Near(h.v, 0.25f));
    }
    {   // From the side at an angle: the point the line crosses the glass at.
        const math::Vec3 at{ 7.2f, 0, -5.75f }, from{ -20, -40, 10 };
        const auto along = math::Sub(at, from);
        const auto h = HitGlass(FlatGlass(), from, along);
        CHECK(h.hit && Near(h.u, 0.75f) && Near(h.v, 0.75f) && Near(h.along, 1));
    }
    {   // From behind: the glass either face. Pointing away, or off its edge: nothing.
        CHECK(HitGlass(FlatGlass(), { 0, 50, 0 }, { 0, -1, 0 }).hit);
        CHECK(!HitGlass(FlatGlass(), { 0, -50, 0 }, { 0, -1, 0 }).hit);
        CHECK(!HitGlass(FlatGlass(), { 20, -50, 0 }, { 0, 1, 0 }).hit);
        CHECK(!HitGlass(FlatGlass(), { 0, -50, 0 }, { 1, 0, 0 }).hit);   // along the glass
    }
    {   // Two layers: the nearer one is met.
        Glass g = FlatGlass(0);
        const Glass back = FlatGlass(5);
        const auto n = static_cast<std::uint16_t>(g.points.size());
        for (std::size_t i = 0; i < back.points.size(); ++i) { g.points.push_back(back.points[i]); g.uv.push_back({ 0.9f, 0.9f }); }
        for (const auto& t : back.triangles) g.triangles.push_back({ static_cast<std::uint16_t>(t[0] + n), static_cast<std::uint16_t>(t[1] + n), static_cast<std::uint16_t>(t[2] + n) });
        auto h = HitGlass(g, { 0, -50, 0 }, { 0, 1, 0 });
        CHECK(h.hit && Near(h.along, 50) && Near(h.u, 0.5f));
        h = HitGlass(g, { 0, 50, 0 }, { 0, -1, 0 });
        CHECK(h.hit && Near(h.along, 45) && Near(h.u, 0.9f));
    }
    {   // A bad index is skipped, not read.
        Glass g = FlatGlass();
        g.triangles.push_back({ 0, 1, 99 });
        CHECK(HitGlass(g, { 0, -50, 0 }, { 0, 1, 0 }).hit);
        g.triangles = { { 0, 1, 99 } };
        CHECK(!HitGlass(g, { 0, -50, 0 }, { 0, 1, 0 }).hit);
    }
    {   // A point of the picture back to the glass, and the line to it meets the glass there.
        math::Vec3 p;
        CHECK(PointAtUv(FlatGlass(), 0.75f, 0.25f, p) && Near(p.x, 7.2f) && Near(p.y, 0) && Near(p.z, 5.75f));
        CHECK(PointAtUv(FlatGlass(), 0, 0, p) && Near(p.x, -14.4f) && Near(p.z, 11.5f));
        CHECK(!PointAtUv(FlatGlass(), 1.2f, 0.5f, p));
        const math::Vec3 from{ 3, -40, -2 };
        CHECK(PointAtUv(FlatGlass(), 0.3f, 0.6f, p));
        const auto h = HitGlass(FlatGlass(), from, math::Sub(p, from));
        CHECK(h.hit && Near(h.u, 0.3f) && Near(h.v, 0.6f));
    }
    // The glass's span against a button's, and the screen's texture by name.
    CHECK(Near(UvSpan(FlatGlass().uv), 1));
    CHECK(Near(UvSpan({ { 0.1f, 0.2f }, { 0.3f, 0.45f } }), 0.05f));
    CHECK(UvSpan({}) == 0);
    CHECK(IsScreenTexture("textures\\AnimObjects\\PipBoy\\PipBoyScreen_d.dds"));
    CHECK(IsScreenTexture("TEXTURES/ANIMOBJECTS/PIPBOY/PIPBOYSCREEN_D.DDS"));
    CHECK(!IsScreenTexture("Textures\\SetDressing\\Office\\ComputerTerminalWall01_d.dds"));
    CHECK(!IsScreenTexture(""));

    std::printf("Terminal tests passed\n");
    return 0;
}
