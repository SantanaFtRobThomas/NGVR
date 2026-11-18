// SinglePassTests.cpp - [Debug] iSinglePassTest's comparison: a side target twice an eye's width against each eye's reference.
#include "SinglePassLogic.h"
#include <cstdio>
#include <algorithm>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace ngvr::singlepass;

namespace
{
    constexpr int W = 16, H = 4;
    constexpr std::uint32_t kClear24 = 0x00FFFFFF, kMask24 = 0x00FFFFFF;

    // 24-bit depth with a stencil byte on top, 4 bytes a pixel
    void Put(std::vector<std::uint8_t>& a_img, int a_pitchPixels, int a_x, int a_y, std::uint32_t a_v)
    {
        std::memcpy(a_img.data() + (static_cast<std::size_t>(a_y) * a_pitchPixels + a_x) * 4, &a_v, 4);
    }

    void Depth()
    {
        std::vector<std::uint8_t> side(2 * W * H * 4), left(W * H * 4), right(W * H * 4);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < 2 * W; ++x) Put(side, 2 * W, x, y, kClear24 | 0x55000000);   // the stencil byte differs: masked out
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) { Put(left, W, x, y, kClear24); Put(right, W, x, y, kClear24); }
        // left half: the same depth at (2,1), one unit off at (3,1); the reference alone at (15,3), the side alone at (0,0)
        Put(side, 2 * W, 2, 1, 1000); Put(left, W, 2, 1, 1000);
        Put(side, 2 * W, 3, 1, 1001); Put(left, W, 3, 1, 1000);
        Put(left, W, 15, 3, 500);
        Put(side, 2 * W, 0, 0, 700);
        // right half: (5,2) of the right eye is the side's (W+5,2)
        Put(side, 2 * W, W + 5, 2, 2000); Put(right, W, 5, 2, 2000);
        Put(side, 2 * W, 5, 2, 9999);   // the left half's (5,2) isn't the right eye's

        const auto l = CompareDepth(side.data(), 2 * W * 4, left.data(), W * 4, W, H, 0, 4, kMask24, kClear24, 1);
        CHECK(l.both == 2 && l.equal == 1 && l.within == 2);
        CHECK(l.refOnly == 1 && l.sideOnly == 2);   // (15,3), and (0,0) and (5,2)
        CHECK(l.bandRefOnly[kBands - 1] == 1 && l.bandSideOnly[0] == 1);
        CHECK(l.same[1 * W + 2] == 1 && l.same[1 * W + 3] == 1 && l.same[0] == 0);
        const auto exact = CompareDepth(side.data(), 2 * W * 4, left.data(), W * 4, W, H, 0, 4, kMask24, kClear24, 0);
        CHECK(exact.within == 1 && exact.same[1 * W + 3] == 0);

        const auto r = CompareDepth(side.data(), 2 * W * 4, right.data(), W * 4, W, H, 1, 4, kMask24, kClear24, 0);
        CHECK(r.both == 1 && r.equal == 1 && r.refOnly == 0 && r.sideOnly == 0);
        CHECK(r.same[2 * W + 5] == 1);
        // the halves crossed (the control): nothing lines up
        const auto crossed = CompareDepth(side.data(), 2 * W * 4, right.data(), W * 4, W, H, 0, 4, kMask24, kClear24, 0);
        CHECK(crossed.equal == 0);
        CHECK(CompareDepth(nullptr, 0, right.data(), W * 4, W, H, 0, 4, kMask24, kClear24, 0).both == 0);
    }

    void Target()
    {
        // 8 bytes a pixel (a half-float RGBA), the right half
        std::vector<std::uint8_t> side(2 * W * H * 8, 0), ref(W * H * 8, 0);
        std::vector<std::uint8_t> same(W * H, 0);
        same[0] = same[1] = same[2] = 1;
        auto at = [&](std::vector<std::uint8_t>& a_img, int a_pitch, int a_x, int a_y) { return a_img.data() + (static_cast<std::size_t>(a_y) * a_pitch + a_x) * 8; };
        at(side, 2 * W, W + 0, 0)[3] = 7; at(ref, W, 0, 0)[3] = 7;    // equal
        at(side, 2 * W, W + 1, 0)[0] = 8; at(ref, W, 1, 0)[0] = 7;    // within 1
        at(side, 2 * W, W + 2, 0)[5] = 20; at(ref, W, 2, 0)[5] = 7;   // 13 off
        at(side, 2 * W, W + 3, 0)[0] = 99;                            // not compared: same[3] is 0
        at(side, 2 * W, 0, 0)[0] = 50;                                // the left half: not this one
        const auto s = CompareTarget(side.data(), 2 * W * 8, ref.data(), W * 8, W, H, 1, 8, Kind::Bytes, same);
        CHECK(s.compared == 3 && s.equal == 1 && s.within == 2 && s.worst == 13);
        CHECK(s.buckets[0] == 2 && s.buckets[1] == 1 && s.buckets[3] == 0);
        const std::vector<std::uint8_t> shortSame(3, 1);
        CHECK(CompareTarget(side.data(), 2 * W * 8, ref.data(), W * 8, W, H, 1, 8, Kind::Bytes, shortSame).compared == 0);
    }

    // 16-bit components: one step across a byte's edge is one step; a half float's sign at a tiny value is rounding, 1 against 1.01 isn't
    void Components()
    {
        std::vector<std::uint8_t> same(W * H, 0);
        same[0] = same[1] = same[2] = 1;
        std::vector<std::uint8_t> side(2 * W * H * 4, 0), ref(W * H * 4, 0);
        auto put16 = [](std::vector<std::uint8_t>& a_img, std::size_t a_at, std::uint16_t a_v) { std::memcpy(a_img.data() + a_at, &a_v, 2); };
        put16(side, 0, 0x00FF); put16(ref, 0, 0x0100);   // pixel 0 of the left half
        put16(side, 4, 0x1000); put16(ref, 4, 0x1003);   // pixel 1: 3 steps
        const auto u = CompareTarget(side.data(), 2 * W * 4, ref.data(), W * 4, W, H, 0, 4, Kind::Unorm16, same);
        CHECK(u.compared == 3 && u.equal == 1 && u.within == 2 && u.worst == 3);
        CHECK(u.buckets[0] == 2 && u.buckets[1] == 1 && u.buckets[2] == 0 && u.buckets[3] == 0);
        const auto bytes = CompareTarget(side.data(), 2 * W * 4, ref.data(), W * 4, W, H, 0, 4, Kind::Bytes, same);
        CHECK(bytes.worst == 255 && bytes.within == 1);   // the misreading Kind::Unorm16 is for
        // half floats: +tiny against -tiny (0x0001 and 0x8001), and 1.0 (0x3C00) against 1.0107 (0x3C0B)
        std::fill(side.begin(), side.end(), static_cast<std::uint8_t>(0));
        std::fill(ref.begin(), ref.end(), static_cast<std::uint8_t>(0));
        put16(side, 0, 0x0001); put16(ref, 0, 0x8001);
        put16(side, 4, 0x3C00); put16(ref, 4, 0x3C0B);
        const auto h = CompareTarget(side.data(), 2 * W * 4, ref.data(), W * 4, W, H, 0, 4, Kind::Half, same);
        CHECK(h.compared == 3 && h.equal == 1 && h.within == 2);
        CHECK(h.buckets[0] == 2 && h.buckets[1] == 1);   // 1.0107 against 1.0 is 11 of 1.0107/1024
        CHECK(h.worst > 0.01 && h.worst < 0.011);
        CHECK(HalfToFloat(0x3C00) == 1.0f && HalfToFloat(0xC000) == -2.0f && HalfToFloat(0x3555) > 0.333f && HalfToFloat(0x3555) < 0.3334f);
    }
}

int main()
{
    Depth();
    Target();
    Components();
    std::printf("SinglePassTests: all passed\n");
    return 0;
}
