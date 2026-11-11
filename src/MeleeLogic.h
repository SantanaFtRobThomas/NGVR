// MeleeLogic.h - the sums for a swing landing on someone. No game types, so it's tested off the game.
#pragma once

#include "MathLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

namespace ngvr::melee
{
    // What strikes, as a line from where it's held to its far end.
    struct Segment
    {
        math::Vec3 a, b;
    };

    inline math::Vec3 Along(const Segment& a_s, float a_t)
    {
        return math::Add(a_s.a, math::Scale(math::Sub(a_s.b, a_s.a), a_t));
    }

    // Where a line would be now if the hand had stayed put in the room: carried along by the player's walking and by a turn, which goes round the
    // camera. Speeds and rays go from here, so running with a bat held out or a snap turn with one isn't a swing.
    inline Segment Carried(const Segment& a_was, const math::Vec3& a_playerMoved, const math::Vec3& a_pivot, float a_turned)
    {
        const math::Mat3 turn = math::RotZ(a_turned);
        const auto carry = [&](const math::Vec3& p) { return math::Add(a_pivot, math::Mul(turn, math::Sub(math::Add(p, a_playerMoved), a_pivot))); };
        return { carry(a_was.a), carry(a_was.b) };
    }

    // How fast the far end has moved from where it was carried to, in units a second.
    inline float TipSpeed(const Segment& a_carried, const Segment& a_now, float a_dt)
    {
        if (a_dt <= 1e-5f) return 0;
        return math::Length(math::Sub(a_now.b, a_carried.b)) / a_dt;
    }

    // How much of the game's damage a swing does: a_atSlowest at the slowest that counts, a_atFastest from a_fastest up.
    inline float DamageScale(float a_speed, float a_slowest, float a_fastest, float a_atSlowest, float a_atFastest)
    {
        if (a_fastest <= a_slowest) return a_atFastest;
        const float t = std::clamp((a_speed - a_slowest) / (a_fastest - a_slowest), 0.0f, 1.0f);
        return a_atSlowest + (a_atFastest - a_atSlowest) * t;
    }

    // One blow to one target for each swing: a line through a body takes many frames to pass.
    class Cooldowns
    {
    public:
        // True, and starts it again, if this target can be struck now.
        bool Take(std::uint32_t a_target, float a_now, float a_seconds)
        {
            for (auto it = m_until.begin(); it != m_until.end();) it = it->second <= a_now ? m_until.erase(it) : std::next(it);
            if (m_until.contains(a_target)) return false;
            m_until[a_target] = a_now + a_seconds;
            return true;
        }

    private:
        std::map<std::uint32_t, float> m_until;
    };

    // [Melee] bSoftBodyFitJoints: a ragdoll's joints are a grown-up's, so on a skeleton of size a_size each joint's two pivots, each held
    // from its body's origin (the bone), want multiplying by the size. That's done only where the joints show it: the middle joint's gap,
    // as a share of its longer pivot, at least half what an unsized ragdoll's would be, |1 - a_size|. Not the widest joint's, since a
    // shoulder's gap goes with the clavicle's pose (13 to 29 % on a raider of size 1, sbj9); and not where the joints are sized already,
    // by NGVR or by a ragdoll made for that size. a_gaps: each joint's, as drs::JointGap gives it.
    inline constexpr float kJointSizeLeast = 0.01f;   // a size within this of 1 is 1, as the soft body's pose scaling takes it

    inline bool JointsWantSizing(std::vector<float> a_gaps, float a_size)
    {
        const float off = std::fabs(1.0f - a_size);
        if (off <= kJointSizeLeast || a_gaps.empty()) return false;
        const auto middle = a_gaps.begin() + static_cast<std::ptrdiff_t>(a_gaps.size() / 2);
        std::nth_element(a_gaps.begin(), middle, a_gaps.end());
        return *middle >= off * 0.5f;
    }
}
