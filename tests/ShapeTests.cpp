// ShapeTests.cpp - half floats, the vertex layout, and a shape's box from its vertices.
#include "ShapeLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace ngvr;
using namespace ngvr::shape;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float tol = 1e-4f) { return std::fabs(a - b) <= tol; }

    void PutHalf(std::uint8_t* a_at, std::uint16_t a_h) { std::memcpy(a_at, &a_h, 2); }
}

int main()
{
    // Halves: 1, -2, 0.5, 65504 (the largest), the smallest subnormal, zero and minus zero, infinity.
    CHECK(HalfToFloat(0x3C00) == 1.0f);
    CHECK(HalfToFloat(0xC000) == -2.0f);
    CHECK(HalfToFloat(0x3800) == 0.5f);
    CHECK(HalfToFloat(0x7BFF) == 65504.0f);
    CHECK(Near(HalfToFloat(0x0001), 5.9604645e-8f, 1e-12f));
    CHECK(HalfToFloat(0x0000) == 0.0f && HalfToFloat(0x8000) == 0.0f);
    CHECK(std::isinf(HalfToFloat(0x7C00)) && std::isnan(HalfToFloat(0x7E00)));
    CHECK(Near(HalfToFloat(0x4248), 3.140625f));   // pi to a half's precision

    // The 10mm's descriptor (run shp4): flags 0x1b, stride 20, positions at 0, halves.
    const Layout gun = LayoutOf(0x1b00000430205ull);
    CHECK(gun.valid && gun.stride == 20 && gun.position == 0 && gun.flags == 0x1b && !gun.full);
    // Full precision: flag 0x400, stride 9 * 4.
    const Layout full = LayoutOf((0x401ull << 44) | 0x9);
    CHECK(full.valid && full.full && full.stride == 36);
    // No positions, or a stride too short for them: not valid.
    CHECK(!LayoutOf(0x1aull << 44 | 0x5).valid);
    CHECK(!LayoutOf(0x1ull << 44 | 0x1).valid);

    {   // Three half vertices at stride 20: the box round them.
        std::vector<std::uint8_t> data(3 * 20, 0);
        const std::uint16_t xyz[3][3] = { { 0x3C00, 0xC000, 0x0000 }, { 0x3800, 0x3C00, 0xBC00 }, { 0xBC00, 0x0000, 0x4000 } };   // (1 -2 0) (0.5 1 -1) (-1 0 2)
        for (int v = 0; v < 3; ++v) for (int a = 0; a < 3; ++a) PutHalf(&data[v * 20 + a * 2], xyz[v][a]);
        const Box b = BoundsOf(data.data(), data.size(), 3, gun);
        CHECK(b.points == 3);
        CHECK(b.lo.x == -1 && b.lo.y == -2 && b.lo.z == -1);
        CHECK(b.hi.x == 1 && b.hi.y == 1 && b.hi.z == 2);
        CHECK(Near(b.Centre().y, -0.5f) && Near(b.Half().z, 1.5f));
        // A buffer shorter than the count says: nothing.
        CHECK(BoundsOf(data.data(), data.size() - 1, 3, gun).Empty());
        // A vertex that isn't finite is left out.
        PutHalf(&data[20 + 0], 0x7C00);
        CHECK(BoundsOf(data.data(), data.size(), 3, gun).points == 2);
    }
    {   // Full-precision floats at stride 16.
        const Layout f16 = LayoutOf((0x401ull << 44) | 0x4);
        CHECK(f16.valid && f16.stride == 16);
        std::vector<std::uint8_t> data(2 * 16, 0);
        const float a[3] = { 3, -4, 5 }, b[3] = { -6, 7, -8 };
        std::memcpy(&data[0], a, 12);
        std::memcpy(&data[16], b, 12);
        const Box box = BoundsOf(data.data(), data.size(), 2, f16);
        CHECK(box.lo.x == -6 && box.hi.y == 7 && box.lo.z == -8 && box.hi.z == 5);
    }
    CHECK(Box{}.Empty());

    {   // A terminal's monitor (trm4, 'Screen:0'): flags 0x3b, stride 24, positions at 0, uv at 8; a vertex's uv read back.
        const Layout glass = LayoutOf(0x3b00005430206ull);
        CHECK(glass.valid && glass.hasUv && glass.stride == 24 && glass.position == 0 && glass.uv == 8 && !glass.full);
        CHECK(!gun.hasUv || gun.uv + 4 <= gun.stride);
        std::vector<std::uint8_t> data(2 * 24, 0);
        PutHalf(&data[24 + 8], 0x3800);    // 0.5
        PutHalf(&data[24 + 10], 0x3C00);   // 1
        float u = -1, v = -1;
        UvAt(data.data(), glass, 1, u, v);
        CHECK(u == 0.5f && v == 1.0f);
        // No VF_UV: none to read.
        CHECK(!LayoutOf(0x1ull << 44 | 0x0000000000000306ull).hasUv);
    }

    {   // PartsInBox: a ring (two triangles sharing an edge) inside the box, a body (two triangles joined only by a seam's twin corner)
        // with one corner outside it. Only the ring's triangles are taken.
        using ngvr::math::Vec3;
        const std::vector<Vec3> points{ { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 },        // the ring, 0-3
                                        { 5, 0, 0 }, { 6, 0, 0 }, { 5, 1, 0 }, { 6, 0, 0 }, { 9, 9, 9 }, { 6, 1, 0 } };   // the body, 4-9, 5 and 7 twins
        const std::vector<std::uint16_t> idx{ 0, 1, 2, 1, 3, 2, 4, 5, 6, 7, 9, 8 };
        const auto in = PartsInBox(points, idx, { -1, -1, -1 }, { 7, 2, 1 });
        CHECK(in.size() == 4 && in[0] == 1 && in[1] == 1 && in[2] == 0 && in[3] == 0);
        // The seam's twin joins the body's halves: without the far corner, all of it is taken.
        const auto all = PartsInBox(points, idx, { -1, -1, -1 }, { 10, 10, 10 });
        CHECK(all[0] && all[1] && all[2] && all[3]);
        // A box round the body's first half alone takes nothing of it, as the twin ties it to the far corner.
        const auto half = PartsInBox(points, idx, { 4, -1, -1 }, { 7, 2, 1 });
        CHECK(!half[2] && !half[3]);
        // PartsInBoxes: a part goes if one box holds all of it. Two boxes that share a part between them don't take it.
        const auto box = [](Vec3 a_lo, Vec3 a_hi) { Box b; b.lo = a_lo; b.hi = a_hi; return b; };
        const auto two = PartsInBoxes(points, idx, { box({ -1, -1, -1 }, { 2, 2, 1 }), box({ 4, -1, -1 }, { 10, 10, 10 }) });
        CHECK(two[0] && two[1] && two[2] && two[3]);
        const auto split = PartsInBoxes(points, idx, { box({ -1, -1, -1 }, { 0.5f, 2, 1 }), box({ 0.5f, -1, -1 }, { 7, 2, 1 }) });
        CHECK(!split[0] && !split[1] && !split[2] && !split[3]);
        CHECK(PartsInBoxes(points, idx, {}) == std::vector<char>(4, 0));
        CHECK(PartsInBoxes({}, {}, { box({ 0, 0, 0 }, { 1, 1, 1 }) }).empty());
    }

    {   // Box::Nearest and Merge ([Reload] fMagazineShapeReachUnits): the M249's spent belt link 57 units out and 28 down (m249w) is
        // about 63 from the origin at its nearest; a box round the origin is 0; merged boxes keep both and count every point.
        Box link;
        link.Add({ -0.4f, -58.7f, -28.9f });
        link.Add({ 1.4f, -56.8f, -28.1f });
        CHECK(Near(link.Nearest(), std::sqrt(56.8f * 56.8f + 28.1f * 28.1f), 1e-3f));
        Box drum;
        for (const auto& p : { ngvr::math::Vec3{ -7, -2, -1 }, ngvr::math::Vec3{ 1, 3, 7 }, ngvr::math::Vec3{ 0, 0, 0 } }) drum.Add(p);
        CHECK(drum.Nearest() == 0.0f);
        Box all;
        all.Merge(Box{});
        CHECK(all.Empty());
        all.Merge(drum);
        all.Merge(link);
        CHECK(all.points == 5 && all.lo.y == -58.7f && all.hi.z == 7.0f && all.lo.x == -7.0f);
    }

    std::printf("Shape tests passed\n");
    return 0;
}
