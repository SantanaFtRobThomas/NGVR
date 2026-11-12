#pragma once
// ShapeLogic.h - a mesh's size from its vertices as the game keeps them on the CPU: the box round a tri shape's points in its own frame.
// Tested in tests/ShapeTests.cpp.
//
// The layout is a BSGraphics::VertexDesc (CommonLibF4's BSGraphics.h): the stride is the low four bits times 4, an attribute's offset is
// (desc >> (4 * attribute + 2)) & 0x3C with the position attribute 0, and the flags are desc >> 44, VF_VERTEX 0x1, VF_SKINNED 0x40 and
// VF_FULLPREC 0x400. Without VF_FULLPREC a position is three half floats. The 10mm's shapes agree: flags 0x1b, stride 20, and each
// vertex buffer's size is its vertex count times 20 (run shp4).
#include "MathLogic.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace ngvr::shape
{
    // An IEEE half float as a float.
    inline float HalfToFloat(std::uint16_t a_half)
    {
        const int exponent = (a_half >> 10) & 0x1F;
        const int mantissa = a_half & 0x3FF;
        float value;
        if (exponent == 0) value = std::ldexp(static_cast<float>(mantissa), -24);   // subnormal
        else if (exponent == 31) value = mantissa ? std::numeric_limits<float>::quiet_NaN() : std::numeric_limits<float>::infinity();
        else value = std::ldexp(static_cast<float>(mantissa | 0x400), exponent - 25);
        return (a_half & 0x8000) ? -value : value;
    }

    constexpr std::uint32_t kVertexFlag = 0x1, kUvFlag = 0x2, kSkinnedFlag = 0x40, kFullPrecisionFlag = 0x400;

    struct Layout
    {
        std::uint32_t stride = 0, position = 0, uv = 0, flags = 0;
        bool          full = false;   // float positions, not half
        bool          valid = false;  // has positions, and they fit in the stride
        bool          hasUv = false;  // has texture coordinates, two half floats at uv, and they fit in the stride
    };

    // The texture coordinates are attribute 1 (VF_UV 0x2): (desc >> 6) & 0x3C. A terminal's monitor, flags 0x3b, stride 24, has them at
    // 8 (run trm4: 'Screen:0', desc 0x3b00005430206).
    inline Layout LayoutOf(std::uint64_t a_desc)
    {
        Layout l;
        l.stride = static_cast<std::uint32_t>(a_desc & 0xF) * 4;
        l.position = static_cast<std::uint32_t>((a_desc >> 2) & 0x3C);
        l.uv = static_cast<std::uint32_t>((a_desc >> 6) & 0x3C);
        l.flags = static_cast<std::uint32_t>((a_desc >> 44) & 0xFFFF);
        l.full = (l.flags & kFullPrecisionFlag) != 0;
        l.valid = (l.flags & kVertexFlag) && l.stride > 0 && l.position + (l.full ? 12u : 6u) <= l.stride;
        l.hasUv = l.valid && (l.flags & kUvFlag) && l.uv + 4u <= l.stride;
        return l;
    }

    // Vertex a_index's texture coordinates. The caller has checked hasUv and that it's in the buffer.
    inline void UvAt(const std::uint8_t* a_data, const Layout& a_layout, std::uint32_t a_index, float& a_u, float& a_v)
    {
        std::uint16_t h[2];
        std::memcpy(h, a_data + static_cast<std::size_t>(a_index) * a_layout.stride + a_layout.uv, sizeof h);
        a_u = HalfToFloat(h[0]);
        a_v = HalfToFloat(h[1]);
    }

    // Vertex a_index's position, from a_data laid out as a_layout. The caller has checked it's in the buffer.
    inline math::Vec3 PositionAt(const std::uint8_t* a_data, const Layout& a_layout, std::uint32_t a_index)
    {
        const std::uint8_t* p = a_data + static_cast<std::size_t>(a_index) * a_layout.stride + a_layout.position;
        if (a_layout.full) {
            float f[3];
            std::memcpy(f, p, sizeof f);
            return { f[0], f[1], f[2] };
        }
        std::uint16_t h[3];
        std::memcpy(h, p, sizeof h);
        return { HalfToFloat(h[0]), HalfToFloat(h[1]), HalfToFloat(h[2]) };
    }

    // An axis-aligned box. Empty until it has a point.
    struct Box
    {
        math::Vec3 lo{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max() };
        math::Vec3 hi{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max() };
        std::uint32_t points = 0;

        [[nodiscard]] bool Empty() const { return points == 0; }
        void Add(const math::Vec3& a_p)
        {
            lo = { std::fmin(lo.x, a_p.x), std::fmin(lo.y, a_p.y), std::fmin(lo.z, a_p.z) };
            hi = { std::fmax(hi.x, a_p.x), std::fmax(hi.y, a_p.y), std::fmax(hi.z, a_p.z) };
            ++points;
        }
        [[nodiscard]] math::Vec3 Centre() const { return math::Scale(math::Add(lo, hi), 0.5f); }
        [[nodiscard]] math::Vec3 Half() const { return math::Scale(math::Sub(hi, lo), 0.5f); }
    };

    // Each of a_count vertices in a_size bytes at a_data, to a_each. None if the layout has no positions or the buffer is short; points that
    // aren't finite, or are further than a_far from the origin, are left out. How many were given.
    template <class F>
    std::uint32_t EachPosition(const std::uint8_t* a_data, std::size_t a_size, std::uint32_t a_count, const Layout& a_layout, F&& a_each, float a_far = 1.0e5f)
    {
        if (!a_data || !a_layout.valid || a_count == 0 || static_cast<std::size_t>(a_count) * a_layout.stride > a_size) return 0;
        std::uint32_t given = 0;
        for (std::uint32_t i = 0; i < a_count; ++i) {
            const math::Vec3 p = PositionAt(a_data, a_layout, i);
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
            if (std::fabs(p.x) > a_far || std::fabs(p.y) > a_far || std::fabs(p.z) > a_far) continue;
            a_each(p);
            ++given;
        }
        return given;
    }

    // The box round them.
    inline Box BoundsOf(const std::uint8_t* a_data, std::size_t a_size, std::uint32_t a_count, const Layout& a_layout, float a_far = 1.0e5f)
    {
        Box box;
        EachPosition(a_data, a_size, a_count, a_layout, [&](const math::Vec3& a_p) { box.Add(a_p); }, a_far);
        return box;
    }
}
