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
    struct ModeShares { float own = 1.0f, lo = 1.0f, hi = 1.0f; };
    inline ModeShares SharesOf(std::string_view a_mode)
    {
        if (a_mode == "Quality") return { 2.0f / 3.0f, 0.5f, 1.0f };
        if (a_mode == "Balanced") return { 0.58f, 0.5f, 1.0f };
        if (a_mode == "Performance") return { 0.5f, 0.5f, 1.0f };
        if (a_mode == "UltraPerformance") return { 1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f };
        return {};
    }
    inline float RenderFraction(std::string_view a_mode, float a_override)
    {
        const auto m = SharesOf(a_mode);
        return a_override > 0 ? std::clamp(a_override, m.lo, m.hi) : m.own;
    }

    // [DLSS] fRenderFractionMax: the share of the eye's sides the render targets are made at, for the session. a_max 0 = what the start's
    // sMode and fRenderFraction draw. Never under what that sMode takes, so it can always run, nor over 1: DLSS's input can't be larger
    // than its output.
    inline float TargetShare(std::string_view a_mode, float a_fraction, float a_max)
    {
        const float want = a_max > 0 ? a_max : RenderFraction(a_mode, a_fraction);
        return std::clamp(std::max(want, SharesOf(a_mode).lo), 0.1f, 1.0f);
    }

    // The share a frame draws at sMode and fRenderFraction, live, on targets made at a_target: what they ask, kept to the targets. 0 when
    // the mode can't run on them (its least input is larger: DLAA on targets under the eye's size).
    inline float FrameShare(std::string_view a_mode, float a_fraction, float a_target)
    {
        if (SharesOf(a_mode).lo > a_target + 1e-4f) return 0;
        return std::min(RenderFraction(a_mode, a_fraction), a_target);
    }

    // The rung a whole-size guard's frame runs (sDynamicWholeMenus, bDynamicWholeWithScope, bBorrowRightEye draw the targets' whole size):
    // 0 when the frame's mode takes that size; 3, Quality's, when it doesn't but Quality does (a live UltraPerformance on larger targets
    // takes its third only, so DLSS would have been told the top left third of a whole frame); -1 when no mode does (targets under half
    // the eye, made with UltraPerformance): the corner stays.
    inline int WholeRung(std::string_view a_mode, float a_target)
    {
        if (SharesOf(a_mode).hi >= a_target - 1e-4f) return 0;
        return SharesOf("Quality").lo <= a_target + 1e-4f ? 3 : -1;
    }

    // The renderer's ratio that draws a_share of each side of an a_eyeW x a_eyeH output as a corner of a_targetW x a_targetH targets: the
    // corner's pixels at least the share's, rounded up, on both sides, as DLSS's least input is (Performance at 2144x2337: 1072x1169). The
    // game's viewport drops a part pixel: 0.5 of the eye on 0.67 targets, 0.746 of 1436, drew 1071 (lrf1). One ratio for both sides.
    inline float CornerRatio(float a_share, std::uint32_t a_eyeW, std::uint32_t a_eyeH, std::uint32_t a_targetW, std::uint32_t a_targetH)
    {
        if (!a_eyeW || !a_eyeH || !a_targetW || !a_targetH) return a_share;
        const float w = std::ceil(a_share * static_cast<float>(a_eyeW) - 1e-3f) / static_cast<float>(a_targetW);
        const float h = std::ceil(a_share * static_cast<float>(a_eyeH) - 1e-3f) / static_cast<float>(a_targetH);
        return std::max(w, h) + 1e-5f;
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
