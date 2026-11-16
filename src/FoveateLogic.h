#pragma once
// FoveateLogic.h - [Stereo] bFoveatedShading's sums, apart from D3D11 (Foveate.h).
#include <cmath>
#include <cstdint>

namespace ngvr::foveate
{
    // One texel of the shading-rate image covers 16 by 16 pixels: the size NGVR's DXVK attaches it at.
    constexpr std::uint32_t kTexel = 16;
    // Fragment sizes as the image stores them, Vulkan's encoding: (log2 width << 2) | log2 height.
    constexpr std::uint8_t kRate1x1 = 0, kRate2x2 = 5, kRate4x4 = 10;

    inline std::uint32_t Tiles(std::uint32_t a_pixels) { return (a_pixels + kTexel - 1) / kTexel; }

    // A tile's rate. a_u, a_v: its centre as fractions of the eye's image from the top left; a_cu, a_cv: where the eye's own axis
    // meets the image. Distance is in half-images, so 1 reaches the image's edge from a central axis; the corners are about 1.4.
    inline std::uint8_t RateAt(float a_u, float a_v, float a_cu, float a_cv, float a_inner, float a_outer)
    {
        const float dx = (a_u - a_cu) * 2.0f, dy = (a_v - a_cv) * 2.0f;
        const float d = std::sqrt(dx * dx + dy * dy);
        return d < a_inner ? kRate1x1 : d < a_outer ? kRate2x2 : kRate4x4;
    }
}
