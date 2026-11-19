#pragma once
// VatsLogic.h - [VATS] bGunPick: VATS's target is the one the gun points at, as in FO4VR, whose VatsMenuObj picks it along the gun
// every fVATSTargetUpdateSec:VATS (0.1 s there, 1 s in the flat game) and changes it only once the gun has stayed on another for
// fVATSTargetChangeDelay:VATS (0.25 s, FO4VR's alone). Its code isn't used, only those two numbers. No game types, so it's tested.
#include "MathLogic.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ngvr::vats
{
    // A target as the line sees it: the middle of its bound and its radius, in units.
    struct Candidate
    {
        math::Vec3 center;
        float      radius = 0;
    };

    // How far, in degrees, the line from a_from along the unit a_along passes outside a_c's bound, as seen from a_from: 0 through it,
    // and a large number for one behind or on top of a_from.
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

    // The candidate the line passes nearest, within a_maxDegrees of its bound; -1 if none. Of those it passes through, the nearest
    // one wins, as the shot would meet it first: a target in front of a bigger one behind it is still pickable.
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

    // [VATS] bGunPart: the part the gun points at, of a target's parts at a_parts (their nodes' places): the one the line from a_from
    // along the unit a_along passes nearest in angle; -1 if none is ahead of a_from. A part with no place is skipped (a_have false).
    // [VATS] fGunPartKeepDegrees: a_current, the part selected now, stays the pick unless another is nearer the line by more than
    // a_keepDegrees. [VATS] fGunPartKeepShare: nor unless the other is nearer by a_keepShare of the selected one's angle. Degrees kept
    // the head from taking over at range, where a target's parts are a degree or two apart (the user's play test, 2026-11-19); a share
    // of the angle keeps the same piece of the body at any range.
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

    // Across threads. The main thread finds each target's place (its skeleton's COM: a walk of its scene graph) and publishes it by
    // form ID; the menu's thread, which has the targets in its own order, only looks the IDs up. The candidates for a_ids in their
    // order: each one's published place, or, for an ID with none (0, or not published yet), a point behind the gun, never picked.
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

    // The change delay. Each look: a_best the target the gun picks now (-1 none), a_current the one selected. Returns the one to
    // select now, or -1 to leave it: a new one only after the gun has picked it for a_delay seconds running. Nothing picked leaves
    // the selection as it is.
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
