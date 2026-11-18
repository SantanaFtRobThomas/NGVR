// SinglePassLogic.h - [Debug] iSinglePassTest: one shader's G-buffer draws drawn once with their instances doubled into a target
// twice an eye's width (the left eye in the left half, the right in the right, by instance), and drawn again as each eye draws them into
// a reference target of the eye's own size. Here: the two compared, pixel for pixel, half by half, as ShaderSwap.cpp reads them back.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace ngvr::singlepass
{
    inline constexpr int kBands = 8;   // column bands across an eye: the cull's differences show at the outer edge

    struct DepthStats
    {
        std::uint64_t both = 0;       // pixels drawn in both
        std::uint64_t equal = 0;      // of them, the same depth to the bit
        std::uint64_t within = 0;       // of them, within a_nearUnits (equal included)
        std::uint64_t refOnly = 0;    // drawn in the reference only
        std::uint64_t sideOnly = 0;   // drawn in the side target's half only
        std::array<std::uint64_t, kBands> bandBoth{}, bandWithin{}, bandRefOnly{}, bandSideOnly{};
        std::vector<std::uint8_t> same;   // per reference pixel: 1 where both drew within a_nearUnits, where their targets are compared
    };

    // A pixel's depth: its first four bytes, masked (a 24-bit depth leaves the stencil's byte out). Drawn when it isn't the clear's.
    inline std::uint32_t DepthAt(const std::uint8_t* a_row, int a_x, int a_bytes, std::uint32_t a_mask)
    {
        std::uint32_t v = 0;
        std::memcpy(&v, a_row + static_cast<std::size_t>(a_x) * a_bytes, sizeof v);
        return v & a_mask;
    }

    // The side target's half a_half (0 left, 1 right; the side target is 2 * a_width wide) against an eye's reference (a_width wide).
    // Depths are compared as integers: a 24-bit unorm's units, or a positive float's steps.
    inline DepthStats CompareDepth(const std::uint8_t* a_side, std::size_t a_sidePitch, const std::uint8_t* a_ref, std::size_t a_refPitch, int a_width,
        int a_height, int a_half, int a_bytes, std::uint32_t a_mask, std::uint32_t a_clear, std::uint32_t a_nearUnits)
    {
        DepthStats s;
        if (!a_side || !a_ref || a_width <= 0 || a_height <= 0 || a_bytes < 4) return s;
        s.same.assign(static_cast<std::size_t>(a_width) * a_height, 0);
        const std::uint32_t clear = a_clear & a_mask;
        for (int y = 0; y < a_height; ++y) {
            const std::uint8_t* sideRow = a_side + static_cast<std::size_t>(y) * a_sidePitch;
            const std::uint8_t* refRow = a_ref + static_cast<std::size_t>(y) * a_refPitch;
            for (int x = 0; x < a_width; ++x) {
                const std::uint32_t r = DepthAt(refRow, x, a_bytes, a_mask), d = DepthAt(sideRow, x + a_half * a_width, a_bytes, a_mask);
                const bool refDrawn = r != clear, sideDrawn = d != clear;
                const int band = x * kBands / a_width;
                if (refDrawn && sideDrawn) {
                    ++s.both;
                    ++s.bandBoth[band];
                    const std::uint32_t diff = r > d ? r - d : d - r;
                    if (diff == 0) ++s.equal;
                    if (diff <= a_nearUnits) {
                        ++s.within;
                        ++s.bandWithin[band];
                        s.same[static_cast<std::size_t>(y) * a_width + x] = 1;
                    }
                } else if (refDrawn) {
                    ++s.refOnly;
                    ++s.bandRefOnly[band];
                } else if (sideDrawn) {
                    ++s.sideOnly;
                    ++s.bandSideOnly[band];
                }
            }
        }
        return s;
    }

    // How a target's pixel is compared, component by component: bytes and 16-bit unorms by their integer steps, floats by value.
    enum class Kind { Bytes, Unorm16, Half, Float32 };

    inline float HalfToFloat(std::uint16_t a_h)
    {
        const int sign = a_h >> 15, exponent = (a_h >> 10) & 31, mantissa = a_h & 1023;
        float v;
        if (exponent == 0) v = static_cast<float>(mantissa) * (1.0f / 16777216.0f);   // 2^-24 a step below the normals
        else if (exponent == 31) v = mantissa ? 0.0f : 65504.0f * 2;                   // NaN as 0, infinity as past the largest
        else {
            v = 1.0f + static_cast<float>(mantissa) / 1024.0f;
            for (int e = exponent - 15; e > 0; --e) v *= 2;
            for (int e = exponent - 15; e < 0; ++e) v *= 0.5f;
        }
        return sign ? -v : v;
    }

    struct TargetStats
    {
        std::uint64_t compared = 0;   // pixels both drew at the same depth
        std::uint64_t equal = 0;      // of them, every byte the same
        std::uint64_t within = 0;     // of them, every component within rounding: one step, or for a float 2^-10 of its size (2^-20 near 0)
        double worst = 0;             // the largest component difference: steps, or a float's value
        // pixels by their largest component difference in rounding units (a step; for a float 2^-10 of its size, 2^-20 near 0):
        // within 1 (equal included), 16, 256, and past
        std::array<std::uint64_t, 4> buckets{};
    };

    // A colour target's half against the reference, where a_same (CompareDepth's) says both drew the same surface.
    inline TargetStats CompareTarget(const std::uint8_t* a_side, std::size_t a_sidePitch, const std::uint8_t* a_ref, std::size_t a_refPitch, int a_width,
        int a_height, int a_half, int a_bytes, Kind a_kind, const std::vector<std::uint8_t>& a_same)
    {
        TargetStats s;
        if (!a_side || !a_ref || a_width <= 0 || a_height <= 0 || a_bytes <= 0 || a_same.size() < static_cast<std::size_t>(a_width) * a_height) return s;
        const int part = a_kind == Kind::Bytes ? 1 : a_kind == Kind::Float32 ? 4 : 2;
        if (a_bytes % part) return s;
        for (int y = 0; y < a_height; ++y) {
            const std::uint8_t* sideRow = a_side + static_cast<std::size_t>(y) * a_sidePitch + static_cast<std::size_t>(a_half) * a_width * a_bytes;
            const std::uint8_t* refRow = a_ref + static_cast<std::size_t>(y) * a_refPitch;
            for (int x = 0; x < a_width; ++x) {
                if (!a_same[static_cast<std::size_t>(y) * a_width + x]) continue;
                ++s.compared;
                const std::uint8_t* a = sideRow + static_cast<std::size_t>(x) * a_bytes;
                const std::uint8_t* b = refRow + static_cast<std::size_t>(x) * a_bytes;
                if (std::memcmp(a, b, a_bytes) == 0) { ++s.equal; ++s.within; ++s.buckets[0]; continue; }
                double units = 0;   // the pixel's largest difference in rounding units
                for (int c = 0; c < a_bytes; c += part) {
                    double diff = 0, unit = 1;
                    if (a_kind == Kind::Bytes) {
                        diff = a[c] > b[c] ? a[c] - b[c] : b[c] - a[c];
                    } else if (a_kind == Kind::Unorm16) {
                        std::uint16_t u = 0, v = 0;
                        std::memcpy(&u, a + c, 2);
                        std::memcpy(&v, b + c, 2);
                        diff = u > v ? u - v : v - u;
                    } else {
                        float u = 0, v = 0;
                        if (a_kind == Kind::Half) {
                            std::uint16_t hu = 0, hv = 0;
                            std::memcpy(&hu, a + c, 2);
                            std::memcpy(&hv, b + c, 2);
                            u = HalfToFloat(hu);
                            v = HalfToFloat(hv);
                        } else {
                            std::memcpy(&u, a + c, 4);
                            std::memcpy(&v, b + c, 4);
                        }
                        diff = u > v ? static_cast<double>(u) - v : static_cast<double>(v) - u;
                        const double size = (u < 0 ? -u : u) > (v < 0 ? -v : v) ? (u < 0 ? -u : u) : (v < 0 ? -v : v);
                        unit = size > 1.0 / 1024 ? size / 1024 : 1.0 / 1048576;
                    }
                    if (diff / unit > units) units = diff / unit;
                    if (diff > s.worst) s.worst = diff;
                }
                if (units <= 1) ++s.within;
                ++s.buckets[units <= 1 ? 0 : units <= 16 ? 1 : units <= 256 ? 2 : 3];
            }
        }
        return s;
    }
}
