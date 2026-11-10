// Rays.h - asks the game's physics what a line hits, in the player's cell.
#pragma once

#include "MathLogic.h"

namespace ngvr::rays
{
    // What a ray can hit is set by the layer it goes as. The game's own line-of-sight rays go as kSight.
    inline constexpr std::uint32_t kSight = 41;   // COL_LAYER kLOS
    inline constexpr std::uint32_t kPath = 42;    // the one its pathing uses

    struct Hit
    {
        bool            hit = false;
        float           fraction = 1;          // how far along the line, 0 to 1
        math::Vec3      point{};               // in game units
        math::Vec3      normal{};              // unit length, off the surface. On an actor's body it reads (0, 1, 0) however the ray arrives: don't rely on it there
        std::uint32_t   layer = 0;             // what it hit, a COL_LAYER
        RE::NiAVObject* object = nullptr;      // its 3D, if it has any
        std::uint32_t   body = 0x7FFFFFFF;     // its Havok body's id; 0x7FFFFFFF, none
    };

    // The first thing between two points, ignoring the player. Any thread, in the game's own way (it takes the world's lock).
    Hit Cast(const math::Vec3& a_from, const math::Vec3& a_to, std::uint32_t a_layer);
}
