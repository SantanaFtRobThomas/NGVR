#pragma once
// no game types here, so it's tested alone; speed, budget, fuse and ticks from the user's post-fork nvvr-hands ThrowLogic.h
#include <cmath>

namespace ngvr::throwing
{
    struct Vec
    {
        float x = 0, y = 0, z = 0;
    };
    inline float Length(const Vec& a_v) { return std::sqrt(a_v.x * a_v.x + a_v.y * a_v.y + a_v.z * a_v.z); }
    inline bool  Finite(const Vec& a_v) { return std::isfinite(a_v.x) && std::isfinite(a_v.y) && std::isfinite(a_v.z); }

    // centimetres from the headset along its own axes; forward below 0 is behind the eyes
    struct Back
    {
        float forward = -8, belowMin = -30, belowMax = 25, side = 40;
    };
    inline bool AtBack(float a_right, float a_forward, float a_up, const Back& a_b)
    {
        if (!std::isfinite(a_right) || !std::isfinite(a_forward) || !std::isfinite(a_up)) return false;
        return a_forward <= a_b.forward && a_up <= -a_b.belowMin && a_up >= -a_b.belowMax && std::fabs(a_right) <= a_b.side;
    }

    struct Settings
    {
        float strength = 1.0f;
        float minSpeed = 0.5f;
        float fullSpeed = 3.0f;
        float maxSpeed = 40.0f;    // a tracking glitch is not a throw
        float pinReachCm = 12.0f;
        float pinPullCm = 6.0f;
        float minCookSeconds = 0;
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
    inline float Ease(float a_speed, float a_fullSpeed)
    {
        float t = a_fullSpeed > 0 ? a_speed / a_fullSpeed : 1.0f;
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        return 0.1f + 0.9f * t * t * (3.0f - 2.0f * t);
    }
    // frames past maxSpeed are tracking glitches or snap turns, skipped so one doesn't drop it at the feet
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

    template <class V>
    bool KnifeHoldAlong(const V& a_lo, const V& a_hi, float a_share, float& a_along)
    {
        const float length = a_hi.y - a_lo.y, wide = a_hi.x - a_lo.x, deep = a_hi.z - a_lo.z;
        if (!std::isfinite(length) || !std::isfinite(a_share) || !(length >= 20) || !(length >= 4 * wide) || !(length >= 4 * deep)) return false;
        a_along = a_lo.y + a_share * length;
        return true;
    }

    inline float CookBudget(float a_fuse, float a_minimum)
    {
        if (!std::isfinite(a_fuse) || !(a_fuse > 0)) return 0;
        return std::isfinite(a_minimum) && a_minimum > a_fuse ? a_minimum : a_fuse;
    }
    inline float FuseToCook(float a_fuse, float a_from) { return std::isfinite(a_fuse) && std::isfinite(a_from) && a_fuse >= a_from ? a_fuse : 0; }
    // the game starts the fuse at launch, so FuseLeft shortens it, keeping a frame's countdown so it still goes off
    inline float FuseLeft(float a_fuse, float a_budget, float a_cooked, float a_minLeft = 0.01f)
    {
        if (!std::isfinite(a_fuse) || !(a_fuse > 0)) return a_fuse;
        if (!std::isfinite(a_budget) || !(a_budget > 0) || !std::isfinite(a_cooked) || !(a_cooked > 0)) return a_fuse;
        const float left = a_fuse * (1 - a_cooked / a_budget);
        return left > a_minLeft ? left : a_minLeft;
    }
    inline bool CookedOff(float a_budget, float a_cooked) { return std::isfinite(a_budget) && a_budget > 0 && std::isfinite(a_cooked) && a_cooked >= a_budget; }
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
    // the normal must be of unit length
    inline Vec OffSurface(const Vec& a_v, const Vec& a_n, float a_back, float a_along)
    {
        const float into = a_v.x * a_n.x + a_v.y * a_n.y + a_v.z * a_n.z;
        if (into >= 0) return a_v;
        const Vec flat{ a_v.x - into * a_n.x, a_v.y - into * a_n.y, a_v.z - into * a_n.z };
        return { flat.x * a_along - into * a_back * a_n.x, flat.y * a_along - into * a_back * a_n.y, flat.z * a_along - into * a_back * a_n.z };
    }
    // z up; yaw from +y towards +x, pitch positive down
    inline bool Angles(const Vec& a_v, float& a_yaw, float& a_pitch)
    {
        const float flat = std::sqrt(a_v.x * a_v.x + a_v.y * a_v.y);
        if (!Finite(a_v) || !(flat > 0 || std::fabs(a_v.z) > 0)) return false;
        a_yaw = std::atan2(a_v.x, a_v.y);
        a_pitch = -std::atan2(a_v.z, flat);
        return std::isfinite(a_yaw) && std::isfinite(a_pitch);
    }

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
        float    pinFrom = 0;
        float    cooked = 0, budget = 0;
        unsigned ticked = 0;
        History  history;
    };
    struct Input
    {
        bool  onGrip = false;
        bool  atBack = false;
        bool  free = true;
        bool  have = false;
        bool  offGrip = false;
        float offDistanceCm = 1e9f;
        bool  lit = false;
        Vec   velocity;                // the on-hand's, metres a second
        float dt = 0;                  // seconds since the last step, in the game's time
        float fuse = 0;                // the throwable's fuse, seconds; 0 none
        bool  pinless = false;
    };
    struct Step
    {
        bool  summon = false;
        bool  cancel = false;
        bool  pin = false;
        bool  thrown = false;
        bool  cookedOff = false;
        bool  tick = false;
        bool  none = false;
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
            if (!a_in.offGrip) { a_st.stage = Stage::kHeld; break; }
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
