#pragma once
// SeatLogic.h - [Camera] bSeatMovesView: the view's feet in a seat, eased over the game's jumps. Pure, for the tests.
#include "MathLogic.h"
#include <algorithm>

namespace ngvr::seat
{
    // A step of the target (where the body's head puts the feet, or the player's place) further than this in one update is a jump of
    // the game's, not the body moving: the way in moved the player and the body 48 units in one frame (fur0), and the way out's first
    // frame had the seated head left stale 38 units off. The body's own walk and turn move the head about a unit an update.
    constexpr float kJumpUnits = 10.0f;

    struct Glide
    {
        math::Vec3 target{};   // the last target
        math::Vec3 offset{};   // what of the jumps isn't eased out yet: the feet shown are target + offset
        bool       seen = false;
    };

    // One update: a_target this update, a_from where the view was as the seat began (used on the first update only), a_dt seconds since
    // the last, a_speed units a second the offset eases out at. Returns the feet to show. A jump goes into the offset, so the feet shown
    // don't move with it; the offset then shrinks along its length at a_speed.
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

    // bFadeIntoSitting: how black, from the phase and the seconds in it. 1 and 3 fade out (into the seat, out of it), 2 and 4 back in.
    inline float FadeAlpha(int a_phase, float a_seconds, float a_fade)
    {
        if (a_phase <= 0 || a_fade <= 0) return 0;
        const float t = std::clamp(a_seconds / a_fade, 0.0f, 1.0f);
        return a_phase == 1 || a_phase == 3 ? t : 1.0f - t;
    }
}
