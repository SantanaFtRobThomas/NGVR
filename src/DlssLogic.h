#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ngvr::dlss
{
    // counted from 1, in [0, 1)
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

    // from slDLSSGetOptimalSettings at 2144x2337; outside lo..hi every evaluate fails (0xbad00005) and the eyes go black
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

    // at least the mode's least input so it can always run, at most 1: DLSS input can't exceed its output
    inline float TargetShare(std::string_view a_mode, float a_fraction, float a_max)
    {
        const float want = a_max > 0 ? a_max : RenderFraction(a_mode, a_fraction);
        return std::clamp(std::max(want, SharesOf(a_mode).lo), 0.1f, 1.0f);
    }

    // 0 when the mode's least input exceeds the targets, as DLAA on targets under the eye's size
    inline float FrameShare(std::string_view a_mode, float a_fraction, float a_target)
    {
        if (SharesOf(a_mode).lo > a_target + 1e-4f) return 0;
        return std::min(RenderFraction(a_mode, a_fraction), a_target);
    }

    // rung 3 (Quality's) as fallback: UltraPerformance takes a third only, so DLSS would see a whole frame's top left third
    inline int WholeRung(std::string_view a_mode, float a_target)
    {
        if (SharesOf(a_mode).hi >= a_target - 1e-4f) return 0;
        return SharesOf("Quality").lo <= a_target + 1e-4f ? 3 : -1;
    }

    // rounded up: the game's viewport drops a part pixel (0.746 of 1436 drew 1071), under DLSS's least input
    inline float CornerRatio(float a_share, std::uint32_t a_eyeW, std::uint32_t a_eyeH, std::uint32_t a_targetW, std::uint32_t a_targetH)
    {
        if (!a_eyeW || !a_eyeH || !a_targetW || !a_targetH) return a_share;
        const float w = std::ceil(a_share * static_cast<float>(a_eyeW) - 1e-3f) / static_cast<float>(a_targetW);
        const float h = std::ceil(a_share * static_cast<float>(a_eyeH) - 1e-3f) / static_cast<float>(a_targetH);
        return std::max(w, h) + 1e-5f;
    }

    // per the DLSS Programming Guide 310.6.0 section 3.5: log2(render / output width) - 1, added to the game's bias
    inline float MipBias(float a_fraction, float a_override)
    {
        if (a_override != 0) return a_override;
        if (!(a_fraction > 0)) return 0;
        return std::log2(a_fraction) - 1.0f;
    }

    struct Jitter
    {
        float pixelX = 0, pixelY = 0;   // where the sample sits in its pixel, -0.5 to 0.5, x right and y down: what DLSS is told
        float clipX = 0, clipY = 0;     // what the projection adds in clip space, x right and y up: BSGraphics::State's offsetX and offsetY
    };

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
