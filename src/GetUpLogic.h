#pragma once

#include <algorithm>
#include <cstdint>

namespace ngvr::getup
{
    // the game's KNOCK_STATE_ENUM; a push went 2, 1 while lying, 5 for 0.5 s, 6 for 2.5 s, then 0
    inline constexpr std::uint32_t kExplode = 1, kOut = 3, kOutLeadIn = 4, kQueued = 5, kGetUp = 6, kDown = 7, kWaitForTaskQueue = 8;

    inline bool Lying(std::uint32_t a_knock) { return a_knock == kExplode || a_knock == kOut || a_knock == kOutLeadIn || a_knock == kDown; }

    // where the game has the root under the ground
    inline bool GettingUp(std::uint32_t a_knock) { return a_knock == kQueued || a_knock == kGetUp || a_knock == kWaitForTaskQueue; }

    inline constexpr float kBelowUnits = 2.0f;
    inline constexpr float kAboveLyingUnits = 30.0f;
    inline constexpr float kAboveRootUnits = 60.0f;

    inline float RayFrom(float a_root, bool a_lain, float a_lay)
    {
        return a_lain ? std::max(a_lay + kAboveLyingUnits, a_root + kAboveRootUnits) : a_root + kAboveRootUnits;
    }

    inline bool Lifts(std::uint32_t a_knock, float a_root, float a_ground) { return GettingUp(a_knock) && a_root < a_ground - kBelowUnits; }
}
