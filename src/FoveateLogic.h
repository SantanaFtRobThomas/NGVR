#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ngvr::foveate
{
    // 16 by 16 pixels a texel, the size NGVR's DXVK attaches the image at
    constexpr std::uint32_t kTexel = 16;
    // as the image stores them, Vulkan's encoding: (log2 width << 2) | log2 height
    constexpr std::uint8_t kRate1x1 = 0, kRate2x2 = 5, kRate4x4 = 10;

    inline std::uint32_t Tiles(std::uint32_t a_pixels) { return (a_pixels + kTexel - 1) / kTexel; }

    // distance is in half-images: 1 reaches the edge from a central axis, the corners about 1.4
    inline std::uint8_t RateAt(float a_u, float a_v, float a_cu, float a_cv, float a_inner, float a_outer)
    {
        const float dx = (a_u - a_cu) * 2.0f, dy = (a_v - a_cv) * 2.0f;
        const float d = std::sqrt(dx * dx + dy * dy);
        return d < a_inner ? kRate1x1 : d < a_outer ? kRate2x2 : kRate4x4;
    }

    // each texel is an index into NVAPI's viewport table, so the image above serves both backends unchanged
    constexpr int kNvX1PerPixel = 5, kNvX1Per2x2 = 8, kNvX1Per4x4 = 11;
    inline int NvRateAt(std::uint32_t a_index) { return a_index == kRate2x2 ? kNvX1Per2x2 : a_index == kRate4x4 ? kNvX1Per4x4 : kNvX1PerPixel; }

    // as DXVK sizes a render pass from its targets, so NVAPI foveates exactly the passes NGVR's DXVK would
    struct PassSize
    {
        std::uint32_t w = 0, h = 0, layers = 0;
        bool any = false;
    };
    inline void AddTarget(PassSize& a_pass, std::uint32_t a_w, std::uint32_t a_h, std::uint32_t a_layers)
    {
        if (!a_pass.any) a_pass = { a_w, a_h, a_layers, true };
        else a_pass = { std::min(a_pass.w, a_w), std::min(a_pass.h, a_h), std::min(a_pass.layers, a_layers), true };
    }
    inline bool PassTakesImage(const PassSize& a_pass, std::uint32_t a_w, std::uint32_t a_h)
    {
        return a_pass.any && a_pass.layers == 1 && a_pass.w == a_w && a_pass.h == a_h;
    }
}
