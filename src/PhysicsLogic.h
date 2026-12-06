// PhysicsLogic.h - the sums for physics bodies that follow your hands. No game types, so it's tested off the game.
#pragma once

#include "MathLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <string_view>
#include <vector>

namespace ngvr::physics
{
    struct Velocities
    {
        math::Vec3 linear, angular;   // per second
    };

    // What a keyframed body needs to go from one pose to another in a_dt. Havok moves it: a body told where to go rather than how fast
    // would pass through what's in the way and push nothing. a_most caps the speed, and anything further is a teleport for the caller.
    inline Velocities DriveTo(const math::Vec3& a_fromAt, const math::Mat3& a_fromRot, const math::Vec3& a_toAt, const math::Mat3& a_toRot, float a_dt, float a_most)
    {
        Velocities out;
        if (a_dt <= 1e-5f) return out;
        out.linear = math::Scale(math::Sub(a_toAt, a_fromAt), 1.0f / a_dt);
        const float speed = math::Length(out.linear);
        if (speed > a_most && speed > 0) out.linear = math::Scale(out.linear, a_most / speed);

        const math::Quat q = math::QuatOf(math::Mul(a_toRot, math::Transpose(a_fromRot)));
        const float sign = q.w < 0 ? -1.0f : 1.0f;   // the short way round
        const math::Vec3 axis{ q.x * sign, q.y * sign, q.z * sign };
        const float s = math::Length(axis);
        if (s > 1e-6f) out.angular = math::Scale(axis, 2.0f * std::atan2(s, q.w * sign) / (s * a_dt));
        return out;
    }

    // A ray along a line, a_margin past its far end, so that what's about to touch is found before it does.
    inline math::Vec3 Beyond(const math::Vec3& a_from, const math::Vec3& a_to, float a_margin)
    {
        const math::Vec3 along = math::Sub(a_to, a_from);
        const float length = math::Length(along);
        return length > 1e-5f ? math::Add(a_to, math::Scale(along, a_margin / length)) : a_to;
    }

    // How far the line's far end must come back along it, when that ray hit a_fraction of the way. Nothing at 1, the ray's whole length at 0.
    inline math::Vec3 ComeBack(const math::Vec3& a_from, const math::Vec3& a_to, float a_margin, float a_fraction)
    {
        if (a_fraction >= 1) return {};
        return math::Scale(math::Sub(a_from, Beyond(a_from, a_to, a_margin)), 1.0f - std::max(a_fraction, 0.0f));
    }

    // At once when it has further to come back, since it would be through the wall otherwise, and easing out again.
    inline math::Vec3 StepPush(const math::Vec3& a_now, const math::Vec3& a_wanted, float a_dt, float a_seconds)
    {
        if (math::Length(a_wanted) >= math::Length(a_now)) return a_wanted;
        const float step = a_seconds > 0 ? std::clamp(a_dt / a_seconds, 0.0f, 1.0f) : 1.0f;
        return math::Add(a_now, math::Scale(math::Sub(a_wanted, a_now), step));
    }

    // The far end of a thing whose bound is known, from the node it hangs off: a bat's centre is halfway along it, and its radius the rest.
    inline math::Vec3 TipOfBound(const math::Vec3& a_centre, float a_radius)
    {
        const float away = math::Length(a_centre);
        return away > 1e-5f ? math::Scale(a_centre, (away + a_radius) / away) : math::Vec3{ 0, a_radius, 0 };
    }

    // [Physics] bWeaponLineFromMeshes: how far the points reach along the line from a_a towards a_b, past a_a; 0 with none ahead of it.
    inline float FarthestAlong(const std::vector<std::vector<math::Vec3>>& a_parts, const math::Vec3& a_a, const math::Vec3& a_b)
    {
        const math::Vec3 ab = math::Sub(a_b, a_a);
        const float length = math::Length(ab);
        if (length < 1e-5f) return 0;
        const math::Vec3 way = math::Scale(ab, 1.0f / length);
        float most = 0;
        for (const auto& part : a_parts)
            for (const auto& p : part) most = std::max(most, math::Dot(math::Sub(p, a_a), way));
        return most;
    }

    // The point of a_parts farthest from a_a (a_a itself with none): a blade's tip from where it's held.
    inline math::Vec3 FarthestFrom(const std::vector<std::vector<math::Vec3>>& a_parts, const math::Vec3& a_a)
    {
        math::Vec3 best = a_a;
        float most = 0;
        for (const auto& part : a_parts)
            for (const auto& p : part)
                if (const float d = math::Length(math::Sub(p, a_a)); d > most) { most = d; best = p; }
        return best;
    }

    // A collision-layer row: a bit for each layer in the list.
    inline std::uint64_t LayerMask(const std::vector<int>& a_layers)
    {
        std::uint64_t mask = 0;
        for (const int layer : a_layers) if (layer >= 0 && layer < 64) mask |= std::uint64_t{ 1 } << layer;
        return mask;
    }

    // The game's matrix is symmetric: row a's bit b and row b's bit a. This puts a_layer's row in, and takes it out of every other row it
    // isn't in. a_rows has 64 entries.
    inline void SetLayerRow(std::uint64_t* a_rows, int a_layer, std::uint64_t a_mask)
    {
        a_rows[a_layer] = a_mask;
        for (int other = 0; other < 64; ++other) {
            if (other == a_layer) continue;
            const std::uint64_t bit = std::uint64_t{ 1 } << a_layer;
            if ((a_mask >> other) & 1) a_rows[other] |= bit;
            else a_rows[other] &= ~bit;
        }
    }

    // The longest side of the box round some points; 0 for none.
    inline float LongestSide(const std::vector<math::Vec3>& a_points)
    {
        if (a_points.empty()) return 0;
        math::Vec3 lo = a_points[0], hi = a_points[0];
        for (const auto& p : a_points) {
            lo = { std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z) };
            hi = { std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z) };
        }
        return std::max({ hi.x - lo.x, hi.y - lo.y, hi.z - lo.z });
    }

    // [Physics] bWeaponShape: which of a weapon's parts get a body of their own. Those with at least 4 points whose box's longest side is
    // a_least or more (a round inside a magazine isn't), the longest first, at most a_most of them.
    inline std::vector<std::size_t> BiggestParts(const std::vector<std::vector<math::Vec3>>& a_parts, float a_least, int a_most)
    {
        std::vector<std::pair<float, std::size_t>> sized;
        for (std::size_t i = 0; i < a_parts.size(); ++i) {
            const float side = LongestSide(a_parts[i]);
            if (a_parts[i].size() >= 4 && side >= a_least) sized.push_back({ side, i });
        }
        std::stable_sort(sized.begin(), sized.end(), [](const auto& a_a, const auto& a_b) { return a_a.first > a_b.first; });
        std::vector<std::size_t> out;
        for (const auto& [side, i] : sized) {
            if (static_cast<int>(out.size()) >= a_most) break;
            out.push_back(i);
        }
        return out;
    }

    // [Physics] iWeaponHullDirections: a part's points thinned before its hull's built, to the one furthest along each of a_directions
    // directions spread evenly over the sphere (a Fibonacci lattice), each kept once, in their first order. Every one is on the points'
    // hull, so the hull round them lies inside it, touching it in each of those directions. The game's builder keeps at most 252
    // vertices of a hull anyway; given all 6709 points of the 10mm's receiver it took 9.4 ms (run drw4), a hitch as the gun's drawn.
    // Fewer points than directions, or a_directions 0: all of them.
    inline std::vector<math::Vec3> ExtremePoints(const std::vector<math::Vec3>& a_points, int a_directions)
    {
        if (a_directions <= 0 || a_points.size() <= static_cast<std::size_t>(a_directions)) return a_points;
        const std::size_t k = static_cast<std::size_t>(a_directions);
        std::vector<math::Vec3> dirs(k);
        const float golden = 2.39996323f;   // pi * (3 - sqrt 5)
        for (std::size_t i = 0; i < k; ++i) {
            const float z = 1.0f - 2.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(k);
            const float r = std::sqrt(std::max(0.0f, 1.0f - z * z)), a = golden * static_cast<float>(i);
            dirs[i] = { r * std::cos(a), r * std::sin(a), z };
        }
        std::vector<float> best(k, -std::numeric_limits<float>::infinity());
        std::vector<std::size_t> at(k, 0);
        for (std::size_t p = 0; p < a_points.size(); ++p) {
            const math::Vec3& v = a_points[p];
            for (std::size_t d = 0; d < k; ++d) {
                const float along = v.x * dirs[d].x + v.y * dirs[d].y + v.z * dirs[d].z;
                if (along > best[d]) { best[d] = along; at[d] = p; }
            }
        }
        std::sort(at.begin(), at.end());
        at.erase(std::unique(at.begin(), at.end()), at.end());
        std::vector<math::Vec3> out;
        out.reserve(at.size());
        for (const std::size_t p : at) out.push_back(a_points[p]);
        return out;
    }
}
