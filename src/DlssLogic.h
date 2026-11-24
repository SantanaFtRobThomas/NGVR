#pragma once
// The sums behind the temporal jitter, kept free of the game and of D3D so they can be tested.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ngvr::dlss
{
    // The Halton low-discrepancy sequence, in [0, 1). a_index starts at 1.
    inline float Halton(std::uint32_t a_index, std::uint32_t a_base)
    {
        float f = 1.0f, r = 0.0f;
        while (a_index > 0) {
            f /= static_cast<float>(a_base);
            r += f * static_cast<float>(a_index % a_base);
            a_index /= a_base;
        }
        return r;
    }

    // The share of the output's width and height each mode renders: NVIDIA's slDLSSGetOptimalSettings at 2144x2337 gives 1429x1558,
    // 1244x1355 and 1072x1169. a_override above 0 wins, kept to what the mode takes, as those settings' least and largest input give
    // it at 2099x2288 (batch-1208): DLAA its whole size, Quality, Balanced and Performance half to whole, UltraPerformance a third
    // only. Outside that every evaluate fails (0xbad00005) and the eyes are black (drU0: UltraPerformance at 1).
    inline float RenderFraction(std::string_view a_mode, float a_override)
    {
        float own = 1.0f, lo = 1.0f, hi = 1.0f;
        if (a_mode == "Quality") { own = 2.0f / 3.0f; lo = 0.5f; }
        else if (a_mode == "Balanced") { own = 0.58f; lo = 0.5f; }
        else if (a_mode == "Performance") { own = 0.5f; lo = 0.5f; }
        else if (a_mode == "UltraPerformance") own = lo = hi = 1.0f / 3.0f;
        return a_override > 0 ? std::clamp(a_override, lo, hi) : own;
    }

    // The texture LOD bias while DLSS runs, added to the game's own. NVIDIA's DLSS Programming Guide (310.6.0, section 3.5) asks for
    // log2(render width / output width) - 1: -1 at DLAA, where the jittered frames still add up to more than one sample a pixel, and -2
    // at Performance. a_override other than 0 wins.
    inline float MipBias(float a_fraction, float a_override)
    {
        if (a_override != 0) return a_override;
        if (!(a_fraction > 0)) return 0;
        return std::log2(a_fraction) - 1.0f;
    }

    // A 16-bit float as the GPU stores it, for reading a target's pixels back in a trace.
    inline float HalfToFloat(std::uint16_t a_half)
    {
        const int e = (a_half >> 10) & 0x1f, f = a_half & 0x3ff;
        const float v = e == 0 ? std::ldexp(static_cast<float>(f), -24) : e == 31 ? 1e9f : std::ldexp(static_cast<float>(f | 0x400), e - 25);
        return (a_half & 0x8000) ? -v : v;
    }

    struct Jitter
    {
        float pixelX = 0, pixelY = 0;   // where the sample sits in its pixel, -0.5 to 0.5, x right and y down: what DLSS is told
        float clipX = 0, clipY = 0;     // what the projection adds in clip space, x right and y up: BSGraphics::State's offsetX and offsetY
    };

    // One view's jitter for its a_frame'th frame, from Halton(2, 3) over a_phases steps.
    inline Jitter JitterFor(std::uint64_t a_frame, std::uint32_t a_phases, std::uint32_t a_width, std::uint32_t a_height)
    {
        if (a_phases == 0 || a_width == 0 || a_height == 0) return {};
        const auto i = static_cast<std::uint32_t>(a_frame % a_phases) + 1;
        Jitter j;
        j.pixelX = Halton(i, 2) - 0.5f;
        j.pixelY = Halton(i, 3) - 0.5f;
        j.clipX = 2.0f * j.pixelX / static_cast<float>(a_width);
        j.clipY = -2.0f * j.pixelY / static_cast<float>(a_height);
        return j;
    }
}
