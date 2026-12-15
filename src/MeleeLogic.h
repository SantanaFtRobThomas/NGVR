#pragma once

#include "MathLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

namespace ngvr::melee
{
    struct Segment
    {
        math::Vec3 a, b;
    };

    inline math::Vec3 Along(const Segment& a_s, float a_t)
    {
        return math::Add(a_s.a, math::Scale(math::Sub(a_s.b, a_s.a), a_t));
    }

    // speeds and rays go from here, so running or a snap turn with a bat held out isn't a swing
    inline Segment Carried(const Segment& a_was, const math::Vec3& a_playerMoved, const math::Vec3& a_pivot, float a_turned)
    {
        const math::Mat3 turn = math::RotZ(a_turned);
        const auto carry = [&](const math::Vec3& p) { return math::Add(a_pivot, math::Mul(turn, math::Sub(math::Add(p, a_playerMoved), a_pivot))); };
        return { carry(a_was.a), carry(a_was.b) };
    }

    inline float TipSpeed(const Segment& a_carried, const Segment& a_now, float a_dt)
    {
        if (a_dt <= 1e-5f) return 0;
        return math::Length(math::Sub(a_now.b, a_carried.b)) / a_dt;
    }

    inline float DamageScale(float a_speed, float a_slowest, float a_fastest, float a_atSlowest, float a_atFastest)
    {
        if (a_fastest <= a_slowest) return a_atFastest;
        const float t = std::clamp((a_speed - a_slowest) / (a_fastest - a_slowest), 0.0f, 1.0f);
        return a_atSlowest + (a_atFastest - a_atSlowest) * t;
    }

    // one blow per target per swing, as a line through a body takes many frames to pass
    class Cooldowns
    {
    public:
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

    // sizing reads the median gap: the widest, a shoulder's, goes with the clavicle's pose (13 to 29% at size 1)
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
