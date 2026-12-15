#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace ngvr::highlight
{
    // a thing whose 3D is swapped is a new thing to light; 0 is nothing
    using Key = std::uintptr_t;

    struct Plan
    {
        std::array<Key, 2> stop{};
        std::array<Key, 2> start{};
    };

    // while the game has targets of its own (VATS, the workshop) the effect and its colour are the game's
    inline Plan PlanFor(std::array<Key, 2> a_want, const std::array<Key, 2>& a_lit, bool a_gameHasTargets)
    {
        if (a_gameHasTargets) a_want = {};
        if (a_want[1] == a_want[0]) a_want[1] = 0;
        Plan plan;
        int stops = 0, starts = 0;
        for (const Key key : a_lit)
            if (key && std::find(a_want.begin(), a_want.end(), key) == a_want.end()) plan.stop[stops++] = key;
        for (const Key key : a_want)
            if (key && std::find(a_lit.begin(), a_lit.end(), key) == a_lit.end()) plan.start[starts++] = key;
        return plan;
    }

    // laid out as the game's VATS target shader override sits in memory: on, then red, green, blue
    struct Override
    {
        bool  on = false;
        float rgb[3]{};
        bool  operator==(const Override&) const = default;
    };

    // anything else was set since by the game, and is its
    inline bool ShouldRestore(const Override& a_now, const Override& a_ours) { return a_now == a_ours; }

    // the game's setter raises each channel to 2.2 itself
    inline std::array<float, 3> Scaled(const float (&a_rgb)[3], float a_intensity)
    {
        std::array<float, 3> out{};
        for (int i = 0; i < 3; ++i) out[i] = std::clamp(a_rgb[i] * a_intensity, 0.0f, 1.0f);
        return out;
    }
}
