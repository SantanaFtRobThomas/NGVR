#pragma once
// BipodLogic.h - [Physics] bBipod: a gun rested on something solid is latched there and aimed about the point it rests on, as on a bipod.
// ROCK's idea (its weapon surface support, WeaponSurfaceSupport.h and .cpp, GPL-3.0-only), and its 0.25 units, its 0.2 s back and its
// tenth of the kick; none of its code. ROCK latches what its gun's collision body touches. Here rays go down from the barrel. The gun
// turns the least that keeps the point it rests on where it latched and puts the gun hand's palm on the line from that point to where
// the controller has the palm.

#include "HandLogic.h"
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ngvr::bipod
{
    using hands::Xform;

    struct Rest
    {
        bool       latched = false;
        Xform      capture;
        math::Vec3 anchor;
        math::Vec3 support;
        math::Vec3 grip;
        math::Vec3 gripAt;
        Xform      last;
        math::Vec3 shift;
    };

    inline Xform Shifted(const Rest& a_rest, Xform a_wanted)
    {
        a_wanted.t = math::Add(a_wanted.t, a_rest.shift);
        return a_wanted;
    }

    // refused with the palm nearer the point than a_least, as that gives no aim
    inline bool Latch(Rest& a_rest, const Xform& a_wanted, const math::Vec3& a_shift, const math::Vec3& a_anchor, const math::Vec3& a_grip, float a_least)
    {
        Xform gun = a_wanted;
        gun.t = math::Add(gun.t, a_shift);
        const math::Vec3 gripAt = hands::Apply(gun, a_grip);
        if (math::Length(math::Sub(gripAt, a_anchor)) < a_least) return false;
        a_rest = { true, gun, a_anchor, hands::Apply(hands::Inverse(gun), a_anchor), a_grip, gripAt, gun, a_shift };
        return true;
    }

    inline Xform Rested(Rest& a_rest, const Xform& a_wanted, float a_least)
    {
        const math::Vec3 to = math::Sub(hands::Apply(Shifted(a_rest, a_wanted), a_rest.grip), a_rest.anchor);
        if (math::Length(to) < a_least) return a_rest.last;
        Xform out = a_rest.capture;
        out.r = math::Mul(math::TurnFromTo(math::Sub(a_rest.gripAt, a_rest.anchor), to), a_rest.capture.r);
        out.t = math::Sub(a_rest.anchor, math::Scale(math::Mul(out.r, a_rest.support), out.s));
        a_rest.last = out;
        return out;
    }

    // shifted as it latched, so a wall's push as it latched isn't read as pulling off
    inline float PulledOff(const Rest& a_rest, const Xform& a_wanted, const Xform& a_rested)
    {
        return math::Length(math::Sub(hands::Apply(Shifted(a_rest, a_wanted), a_rest.grip), hands::Apply(a_rested, a_rest.grip)));
    }

    // any frame differing from a_free by a move only can rebuild it: rested = Compose(free, DeltaOf(free, rested))
    inline Xform DeltaOf(const Xform& a_free, const Xform& a_rested) { return hands::Compose(hands::Inverse(a_free), a_rested); }

    inline Xform EaseOff(const Xform& a_delta, float a_share)
    {
        const float x = std::clamp(a_share, 0.0f, 1.0f);
        const float e = x * x * (3 - 2 * x);
        Xform out;
        out.r = math::MatOf(math::Slerp(math::QuatOf(a_delta.r), math::QuatOf(math::Mat3{}), e));
        out.t = math::Scale(a_delta.t, 1 - e);
        out.s = a_delta.s + (1 - a_delta.s) * e;
        return out;
    }

    struct Under
    {
        bool       hit = false;
        float      gap = 0;
        math::Vec3 point;
    };

    template <std::size_t N>
    int RestsOn(const Under (&a_under)[N], float a_least, float a_most)
    {
        int best = -1;
        for (int i = 0; i < static_cast<int>(N); ++i) {
            const auto& u = a_under[i];
            if (!u.hit || u.gap < a_least || u.gap > a_most) continue;
            if (best < 0 || u.gap < a_under[best].gap) best = i;
        }
        return best;
    }
}
