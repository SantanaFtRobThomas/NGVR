#pragma once
// ThrowLogic.h - [Throw]: a throwable by hand, as the user designed it (2026-11-13): the on-hand reaches behind the back and holds
// grab, and the equipped throwable comes into it; the off-hand takes the pin and pulls it, which starts the cooking; letting go of
// grab throws it with the hand's motion. Let go before the pin is out, it goes back. No game types here, so it's tested on its own.
//
// The throw's speed, the cooking's budget, fuse and ticks are from the user's own FNV mod (nvvr-hands ThrowLogic.h, its post-fork
// code, the user's to reuse), in metres a second here rather than that game's units.
#include <cmath>

namespace ngvr::throwing
{
    struct Vec
    {
        float x = 0, y = 0, z = 0;
    };
    inline float Length(const Vec& a_v) { return std::sqrt(a_v.x * a_v.x + a_v.y * a_v.y + a_v.z * a_v.z); }
    inline bool  Finite(const Vec& a_v) { return std::isfinite(a_v.x) && std::isfinite(a_v.y) && std::isfinite(a_v.z); }

    // Where the on-hand reaches for it: behind the back. Centimetres from the headset along its own axes: no further forward than
    // forward (below 0 is behind the eyes), between belowMin and belowMax under them, no further to either side than side.
    struct Back
    {
        float forward = -8, belowMin = -30, belowMax = 25, side = 40;   // [Throw] sBack: over the shoulder
    };
    inline bool AtBack(float a_right, float a_forward, float a_up, const Back& a_b)
    {
        if (!std::isfinite(a_right) || !std::isfinite(a_forward) || !std::isfinite(a_up)) return false;
        return a_forward <= a_b.forward && a_up <= -a_b.belowMin && a_up >= -a_b.belowMax && std::fabs(a_right) <= a_b.side;
    }

    struct Settings
    {
        float strength = 1.0f;     // [Throw] fStrength: the hand's speed times this
        float minSpeed = 0.5f;     // slower than this is no throw: it's dropped where the hand is
        float fullSpeed = 3.0f;    // from here on the whole speed counts
        float maxSpeed = 40.0f;    // a tracking glitch is not a throw
        float pinReachCm = 12.0f;  // [Throw] fPinReachCm: the off-hand's grab takes the pin this near the throwable
        float pinPullCm = 6.0f;    // [Throw] fPinPullCm: and pulls it out once it's this much further off than where it took it
        float minCookSeconds = 0;  // [Throw] fMinCookSeconds: a shorter fuse burns this long in the hand
    };

    constexpr unsigned kHistoryFrames = 8;
    struct History
    {
        Vec      v[kHistoryFrames];
        unsigned count = 0;
    };
    inline void Push(History& a_h, const Vec& a_v)
    {
        if (a_h.count == kHistoryFrames) {
            for (unsigned i = 1; i < kHistoryFrames; ++i) a_h.v[i - 1] = a_h.v[i];
            --a_h.count;
        }
        a_h.v[a_h.count++] = a_v;
    }
    // 0.1 at rest to 1 at fullSpeed, smooth at both ends.
    inline float Ease(float a_speed, float a_fullSpeed)
    {
        float t = a_fullSpeed > 0 ? a_speed / a_fullSpeed : 1.0f;
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        return 0.1f + 0.9f * t * t * (3.0f - 2.0f * t);
    }
    // The velocity it leaves with: the fastest of the frames kept, eased and times strength; zero with none or too slow. A frame past
    // maxSpeed is a tracking glitch or a snap turn and doesn't count, so one such frame in the swing doesn't drop it at the feet.
    inline Vec Velocity(const History& a_h, const Settings& a_s)
    {
        if (!a_h.count || !(a_s.strength > 0)) return {};
        unsigned best = 0;
        float    bestLength = -1;
        for (unsigned i = 0; i < a_h.count; ++i) {
            if (!Finite(a_h.v[i])) continue;
            const float l = Length(a_h.v[i]);
            if (l > a_s.maxSpeed) continue;
            if (l > bestLength) { bestLength = l; best = i; }
        }
        if (bestLength < a_s.minSpeed) return {};
        const float k = Ease(bestLength, a_s.fullSpeed) * a_s.strength;
        return { a_h.v[best].x * k, a_h.v[best].y * k, a_h.v[best].z * k };
    }

    // [Throw] fKnifeHoldFromBack: where along its y a throwing knife is held, a_share of its length from its back (-y) end, from its model's box.
    // False if it's no knife: under 20 units (28 cm), or less than 4 times as long as it's wide or deep.
    template <class V>
    bool KnifeHoldAlong(const V& a_lo, const V& a_hi, float a_share, float& a_along)
    {
        const float length = a_hi.y - a_lo.y, wide = a_hi.x - a_lo.x, deep = a_hi.z - a_lo.z;
        if (!std::isfinite(length) || !std::isfinite(a_share) || !(length >= 20) || !(length >= 4 * wide) || !(length >= 4 * deep)) return false;
        a_along = a_lo.y + a_share * length;
        return true;
    }

    // The cooking. A fuse of 0 is none (it goes off when it hits): no cooking. In the hand it burns for the budget: its fuse, or
    // minimum if that's longer. Thrown after cooked seconds of the budget, it has that share of its own fuse left, and the game starts
    // the countdown at the launch, so that's shortened; minLeft keeps a frame's countdown so it still goes off.
    inline float CookBudget(float a_fuse, float a_minimum)
    {
        if (!std::isfinite(a_fuse) || !(a_fuse > 0)) return 0;
        return std::isfinite(a_minimum) && a_minimum > a_fuse ? a_minimum : a_fuse;
    }
    // [Throw] fCookFrom: the fuse that cooks in the hand: 0 for one shorter than a_from, which starts at the throw however long it's held.
    inline float FuseToCook(float a_fuse, float a_from) { return std::isfinite(a_fuse) && std::isfinite(a_from) && a_fuse >= a_from ? a_fuse : 0; }
    inline float FuseLeft(float a_fuse, float a_budget, float a_cooked, float a_minLeft = 0.01f)
    {
        if (!std::isfinite(a_fuse) || !(a_fuse > 0)) return a_fuse;
        if (!std::isfinite(a_budget) || !(a_budget > 0) || !std::isfinite(a_cooked) || !(a_cooked > 0)) return a_fuse;
        const float left = a_fuse * (1 - a_cooked / a_budget);
        return left > a_minLeft ? left : a_minLeft;
    }
    // Held past its budget, it goes off in the hand.
    inline bool CookedOff(float a_budget, float a_cooked) { return std::isfinite(a_budget) && a_budget > 0 && std::isfinite(a_cooked) && a_cooked >= a_budget; }
    // A tick in the hand as it burns: one a second, four a second in its last second. a_ticked: the ticks given so far (0 as it
    // starts); true when another is due now.
    inline bool CookTick(unsigned& a_ticked, float a_budget, float a_cooked)
    {
        if (!std::isfinite(a_budget) || !(a_budget > 0) || !std::isfinite(a_cooked) || a_cooked < 0) return false;
        const float    whole = std::floor(a_budget > 1 ? a_budget - 1 : 0);
        const float    last = a_cooked - (a_budget - 1 > 0 ? a_budget - 1 : 0);
        const unsigned due = a_cooked < whole ? static_cast<unsigned>(std::floor(a_cooked)) + 1 :
                                                static_cast<unsigned>(whole) + 1 + (last > 0 ? static_cast<unsigned>(std::floor(last * 4)) : 0);
        if (due > a_ticked) { a_ticked = due; return true; }
        return false;
    }
    // Off a surface it was found through, whose unit normal is a_n: what went into it turned back at a_back of it, the rest at a_along.
    inline Vec OffSurface(const Vec& a_v, const Vec& a_n, float a_back, float a_along)
    {
        const float into = a_v.x * a_n.x + a_v.y * a_n.y + a_v.z * a_n.z;
        if (into >= 0) return a_v;
        const Vec flat{ a_v.x - into * a_n.x, a_v.y - into * a_n.y, a_v.z - into * a_n.z };
        return { flat.x * a_along - into * a_back * a_n.x, flat.y * a_along - into * a_back * a_n.y, flat.z * a_along - into * a_back * a_n.z };
    }
    // Launch angles from a velocity, z up: yaw from +y towards +x, pitch positive down.
    inline bool Angles(const Vec& a_v, float& a_yaw, float& a_pitch)
    {
        const float flat = std::sqrt(a_v.x * a_v.x + a_v.y * a_v.y);
        if (!Finite(a_v) || !(flat > 0 || std::fabs(a_v.z) > 0)) return false;
        a_yaw = std::atan2(a_v.x, a_v.y);
        a_pitch = -std::atan2(a_v.z, flat);
        return std::isfinite(a_yaw) && std::isfinite(a_pitch);
    }

    // The hand's steps. Idle: nothing in it. Held: the throwable came into it, the pin in. Pinning: the off-hand has the pin.
    // Armed: the pin's out and the fuse burns.
    enum class Stage
    {
        kIdle,
        kHeld,
        kPinning,
        kArmed
    };
    struct State
    {
        Stage    stage = Stage::kIdle;
        bool     onWas = true, offWas = true;   // a grip already down when this starts isn't a press
        float    pinFrom = 0;                   // the off-hand's distance as it took the pin
        float    cooked = 0, budget = 0;
        unsigned ticked = 0;
        History  history;
    };
    struct Input
    {
        bool  onGrip = false;          // the on-hand's grab
        bool  atBack = false;          // the on-hand behind the back (AtBack)
        bool  free = true;             // the on-hand may take it: not holding anything else, no menu
        bool  have = false;            // a throwable equipped, with one or more in the inventory
        bool  offGrip = false;         // the off-hand's grab
        float offDistanceCm = 1e9f;    // the off-hand from the throwable in the on-hand
        bool  lit = false;             // a lighter's flame at its rag ([Throw] fLightReachCm): as the pin pulled, with no grab
        Vec   velocity;                // the on-hand's, metres a second
        float dt = 0;                  // seconds since the last step, in the game's time
        float fuse = 0;                // the throwable's fuse, seconds; 0 none
        // No pin to pull ([Throw] bMinesWithoutPin, bThrownWeaponsWithoutPin): it comes into the hand armed, with nothing to cook, so its
        // fuse starts at the throw; let go behind the back (atBack), it goes back, as one with its pin in does wherever it's let go.
        bool  pinless = false;
    };
    struct Step
    {
        bool  summon = false;   // into the hand
        bool  cancel = false;   // back to the inventory: let go before the pin was out (one with none: let go behind the back)
        bool  pin = false;      // the pin's out: the cooking starts
        bool  thrown = false;   // let go, or cooked off: launch it with velocity
        bool  cookedOff = false;
        bool  tick = false;     // a tick in the hand as it burns
        bool  none = false;     // reached for one with none to take
        Vec   velocity;         // metres a second; zero is dropped where the hand is
        float cooked = 0, budget = 0;
    };

    inline Step Update(State& a_st, const Input& a_in, const Settings& a_s)
    {
        Step       out{};
        const bool onPress = a_in.onGrip && !a_st.onWas, offPress = a_in.offGrip && !a_st.offWas;
        a_st.onWas = a_in.onGrip;
        a_st.offWas = a_in.offGrip;
        const float dt = std::isfinite(a_in.dt) && a_in.dt > 0 ? a_in.dt : 0;
        // The pin out (or the rag lit): the fuse starts.
        const auto arm = [&] {
            a_st.stage = Stage::kArmed;
            a_st.cooked = 0;
            a_st.budget = CookBudget(a_in.fuse, a_s.minCookSeconds);
            a_st.ticked = 0;
            a_st.history = {};
            out.pin = true;
            out.budget = a_st.budget;
        };
        switch (a_st.stage) {
        case Stage::kIdle:
            if (onPress && a_in.atBack && a_in.free) {
                if (!a_in.have) { out.none = true; break; }
                a_st.stage = a_in.pinless ? Stage::kArmed : Stage::kHeld;
                a_st.cooked = a_st.budget = 0;
                a_st.ticked = 0;
                a_st.history = {};
                out.summon = true;
            }
            break;
        case Stage::kHeld:
        case Stage::kPinning:
            if (!a_in.onGrip) {
                a_st.stage = Stage::kIdle;
                out.cancel = true;
                break;
            }
            if (a_in.lit) {
                arm();
                break;
            }
            if (a_st.stage == Stage::kHeld) {
                if (offPress && std::isfinite(a_in.offDistanceCm) && a_in.offDistanceCm <= a_s.pinReachCm) {
                    a_st.stage = Stage::kPinning;
                    a_st.pinFrom = a_in.offDistanceCm;
                }
                break;
            }
            if (!a_in.offGrip) { a_st.stage = Stage::kHeld; break; }   // let go of the pin before it came out
            if (std::isfinite(a_in.offDistanceCm) && a_in.offDistanceCm >= a_st.pinFrom + a_s.pinPullCm) arm();
            break;
        case Stage::kArmed:
            a_st.cooked += dt;
            if (Finite(a_in.velocity)) Push(a_st.history, a_in.velocity);
            out.cooked = a_st.cooked;
            out.budget = a_st.budget;
            if (CookedOff(a_st.budget, a_st.cooked)) {
                out.thrown = out.cookedOff = true;
                a_st.stage = Stage::kIdle;
                a_st.history = {};
                break;
            }
            if (!a_in.onGrip && a_in.pinless && a_in.atBack) {
                a_st.stage = Stage::kIdle;
                a_st.history = {};
                out.cancel = true;
                break;
            }
            if (!a_in.onGrip) {
                out.thrown = true;
                out.velocity = Velocity(a_st.history, a_s);
                a_st.stage = Stage::kIdle;
                a_st.history = {};
                break;
            }
            out.tick = CookTick(a_st.ticked, a_st.budget, a_st.cooked);
            break;
        }
        return out;
    }
}
