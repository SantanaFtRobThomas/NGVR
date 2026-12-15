#pragma once

#include "MathLogic.h"

namespace ngvr::rays
{
    // the layer sets what a ray can hit; the game's own line-of-sight rays go as kSight
    inline constexpr std::uint32_t kSight = 41;   // the game's COL_LAYER kLOS
    inline constexpr std::uint32_t kPath = 42;    // the one its pathing uses

    struct Hit
    {
        bool            hit = false;
        float           fraction = 1;          // how far along the line, 0 to 1
        math::Vec3      point{};               // in game units
        math::Vec3      normal{};              // on an actor's body it reads (0, 1, 0) whatever the ray's way, so don't rely on it there
        std::uint32_t   layer = 0;             // what it hit, a COL_LAYER
        RE::NiAVObject* object = nullptr;
        std::uint32_t   body = 0x7FFFFFFF;     // its Havok body's id; 0x7FFFFFFF, none
    };

    // any thread, as it takes the world's lock the game's own way; the player is ignored
    Hit Cast(const math::Vec3& a_from, const math::Vec3& a_to, std::uint32_t a_layer);
}
