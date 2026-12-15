#pragma once
#include "MathLogic.h"
#include <algorithm>

namespace ngvr::seat
{
    // the game's seat jumps moved 48 and 38 units a frame; the body's own walk moves about one an update
    constexpr float kJumpUnits = 10.0f;

    struct Glide
    {
        math::Vec3 target{};
        math::Vec3 offset{};   // what of the jumps isn't eased out yet: the feet shown are target + offset
        bool       seen = false;
    };

    // only the first update reads a_from; a jump goes into the offset, so the feet shown don't move with it
    inline math::Vec3 Step(Glide& a_g, const math::Vec3& a_target, const math::Vec3& a_from, float a_dt, float a_speed, bool* a_jumped = nullptr)
    {
        if (a_jumped) *a_jumped = false;
        if (!a_g.seen) {
            a_g.offset = math::Sub(a_from, a_target);
            a_g.seen = true;
        } else if (math::Length(math::Sub(a_target, a_g.target)) > kJumpUnits) {
            a_g.offset = math::Add(a_g.offset, math::Sub(a_g.target, a_target));
            if (a_jumped) *a_jumped = true;
        }
        a_g.target = a_target;
        const float len = math::Length(a_g.offset), step = std::max(0.0f, a_speed * a_dt);
        a_g.offset = len <= step ? math::Vec3{} : math::Scale(a_g.offset, 1.0f - step / len);
        return math::Add(a_target, a_g.offset);
    }

    // phases 1 and 3 fade out (into the seat, out of it), 2 and 4 back in
    inline float FadeAlpha(int a_phase, float a_seconds, float a_fade)
    {
        if (a_phase <= 0 || a_fade <= 0) return 0;
        const float t = std::clamp(a_seconds / a_fade, 0.0f, 1.0f);
        return a_phase == 1 || a_phase == 3 ? t : 1.0f - t;
    }
}
