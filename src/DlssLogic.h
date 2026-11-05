#pragma once
// The sums behind the temporal jitter, kept free of the game and of D3D so they can be tested.
#include <cstdint>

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
