#pragma once
// HighlightLogic.h - [Grab] bHighlight: which things to light with the game's VATS highlight, from what the two hands would take, and
// whether to give the highlight's colour back. No game types, so it's tested. The game calls are Highlight.cpp's.
#include <algorithm>
#include <array>
#include <cstdint>

namespace ngvr::highlight
{
    // A lit thing, by its 3D root's address: a thing whose 3D is swapped is a new thing to light. 0 is nothing.
    using Key = std::uintptr_t;

    // What to stop lighting, then what to start.
    struct Plan
    {
        std::array<Key, 2> stop{};
        std::array<Key, 2> start{};
    };

    // From what each hand wants lit and what's lit now (two at most). Both hands on the same thing light it once. While the game has
    // targets of its own in (VATS, the workshop) nothing's started and what's lit is stopped: the effect and its colour are the game's then.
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

    // The override the game's VATS target shader reads, as it sits in memory: whether it's on, and its red, green and blue.
    struct Override
    {
        bool  on = false;
        float rgb[3]{};
        bool  operator==(const Override&) const = default;
    };

    // What was there before ours goes back only while ours is still what's there. Anything else was set since, by the game, and is its.
    inline bool ShouldRestore(const Override& a_now, const Override& a_ours) { return a_now == a_ours; }

    // The colour handed to the game's setter: each channel times the intensity, held to 0 to 1. The setter raises each to 2.2 itself.
    inline std::array<float, 3> Scaled(const float (&a_rgb)[3], float a_intensity)
    {
        std::array<float, 3> out{};
        for (int i = 0; i < 3; ++i) out[i] = std::clamp(a_rgb[i] * a_intensity, 0.0f, 1.0f);
        return out;
    }
}
