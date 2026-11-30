// GetUpLogic.h - [Melee] bGetUpOnGround's choices, apart from the game, so they can be tested.
#pragma once

#include <algorithm>
#include <cstdint>

namespace ngvr::getup
{
    // The game's KNOCK_STATE_ENUM, as kgu1 (batch-1891) saw a push go: 2, 1 while the ragdoll lies (the root 13 units over the ground),
    // 5 for half a second (the root dropped 68 units in one frame, 55 under the ground), 6 for 2.5 s (climbing back out), 0.
    inline constexpr std::uint32_t kExplode = 1, kOut = 3, kOutLeadIn = 4, kQueued = 5, kGetUp = 6, kDown = 7, kWaitForTaskQueue = 8;

    // Its ragdoll is in the world, lying where it fell.
    inline bool Lying(std::uint32_t a_knock) { return a_knock == kExplode || a_knock == kOut || a_knock == kOutLeadIn || a_knock == kDown; }

    // On its way up from the ragdoll: where the game has the root under the ground.
    inline bool GettingUp(std::uint32_t a_knock) { return a_knock == kQueued || a_knock == kGetUp || a_knock == kWaitForTaskQueue; }

    inline constexpr float kBelowUnits = 2.0f;      // under the ground by more than this is lifted
    inline constexpr float kAboveLyingUnits = 30.0f;  // the ground is looked for from this far over where the root lay
    inline constexpr float kAboveRootUnits = 60.0f;   // or over the root, the higher of the two

    // Where the ray for the ground under the root starts: over the root's last height while it lay (a_lay, if a_lain), or over the root.
    inline float RayFrom(float a_root, bool a_lain, float a_lay)
    {
        return a_lain ? std::max(a_lay + kAboveLyingUnits, a_root + kAboveRootUnits) : a_root + kAboveRootUnits;
    }

    // Whether a root at a_root in knock state a_knock, with the ground at a_ground under it, is put on the ground.
    inline bool Lifts(std::uint32_t a_knock, float a_root, float a_ground) { return GettingUp(a_knock) && a_root < a_ground - kBelowUnits; }
}
