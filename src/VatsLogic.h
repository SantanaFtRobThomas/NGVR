#pragma once
// as FO4VR's VatsMenuObj picks along the gun; only its two timings are used, not its code
#include "MathLogic.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ngvr::vats
{
    struct Candidate
    {
        math::Vec3 center;
        float      radius = 0;
    };

    inline float DegreesOff(const math::Vec3& a_from, const math::Vec3& a_along, const Candidate& a_c)
    {
        constexpr float kDeg = 57.29578f;
        const math::Vec3 to = math::Sub(a_c.center, a_from);
        const float dist = math::Length(to);
        if (!(dist > 1)) return 1e9f;
        const float cosA = std::clamp(math::Dot(to, a_along) / dist, -1.0f, 1.0f);
        if (cosA <= 0) return 1e9f;
        const float angle = std::acos(cosA) * kDeg;
        const float half = a_c.radius >= dist ? 90.0f : std::asin(std::max(a_c.radius, 0.0f) / dist) * kDeg;
        return std::max(angle - half, 0.0f);
    }

    // ties go to the nearest, as the shot meets it first: a target before a bigger one stays pickable
    inline int Pick(const math::Vec3& a_from, const math::Vec3& a_along, const std::vector<Candidate>& a_candidates, float a_maxDegrees)
    {
        int best = -1;
        float bestOff = 0, bestDist = 0;
        for (int i = 0; i < static_cast<int>(a_candidates.size()); ++i) {
            const float off = DegreesOff(a_from, a_along, a_candidates[i]);
            if (off > a_maxDegrees) continue;
            const float dist = math::Length(math::Sub(a_candidates[i].center, a_from));
            if (best < 0 || off < bestOff || (off == bestOff && dist < bestDist)) {
                best = i;
                bestOff = off;
                bestDist = dist;
            }
        }
        return best;
    }

    // at range a target's parts are a degree or two apart: the head took over without a keep margin
    inline int PickPart(const math::Vec3& a_from, const math::Vec3& a_along, const std::vector<math::Vec3>& a_parts, const std::vector<bool>& a_have,
        int a_current = -1, float a_keepDegrees = 0, float a_keepShare = 0)
    {
        int best = -1;
        float bestOff = 0, currentOff = -1;
        for (int i = 0; i < static_cast<int>(a_parts.size()); ++i) {
            if (i < static_cast<int>(a_have.size()) && !a_have[i]) continue;
            const float off = DegreesOff(a_from, a_along, Candidate{ a_parts[i], 0 });
            if (off >= 1e8f) continue;
            if (i == a_current) currentOff = off;
            if (best < 0 || off < bestOff) {
                best = i;
                bestOff = off;
            }
        }
        if (best >= 0 && best != a_current && currentOff >= 0) {
            if (a_keepDegrees > 0 && bestOff + a_keepDegrees >= currentOff) return a_current;
            if (a_keepShare > 0 && bestOff >= currentOff * (1 - a_keepShare)) return a_current;
        }
        return best;
    }

    // the main thread publishes places by form id; the menu's thread, in its own target order, only looks them up
    struct Placed
    {
        std::uint32_t id = 0;
        Candidate     where;
    };
    inline std::vector<Candidate> FromPlaced(const std::vector<std::uint32_t>& a_ids, const std::vector<Placed>& a_placed, const math::Vec3& a_from,
        const math::Vec3& a_along)
    {
        std::vector<Candidate> out;
        out.reserve(a_ids.size());
        const Candidate behind{ math::Sub(a_from, a_along), 0 };
        for (const auto id : a_ids) {
            const auto it = id ? std::ranges::find(a_placed, id, &Placed::id) : a_placed.end();
            out.push_back(it != a_placed.end() ? it->where : behind);
        }
        return out;
    }

    struct Hold
    {
        int   candidate = -1;
        float held = 0;
    };
    inline int Settle(Hold& a_hold, int a_best, int a_current, float a_dt, float a_delay)
    {
        if (a_best < 0 || a_best == a_current) {
            a_hold = {};
            return -1;
        }
        if (a_best != a_hold.candidate)
            a_hold = { a_best, 0 };   // first seen now: its time starts here, not at the last look
        else
            a_hold.held += std::max(a_dt, 0.0f);
        if (a_hold.held + 1e-4f < a_delay) return -1;
        a_hold = {};
        return a_best;
    }
}
