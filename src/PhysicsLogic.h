// PhysicsLogic.h - the sums for physics bodies that follow your hands. No game types, so it's tested off the game.
#pragma once

#include "MathLogic.h"
#include <cmath>
#include <cstdint>
#include <initializer_list>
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
}
