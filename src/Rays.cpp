// Rays.cpp - the game's pick. Its own callers (0x140d73d5c and 0x1405c536f in 1.11.240) go as the player's collision group in the top
// 16 bits and a layer in the low 7, so the player's own bodies don't get in the way, and call TESObjectCELL::Pick, which finds the world.
#include "Rays.h"

namespace ngvr::rays
{
    Hit Cast(const math::Vec3& a_from, const math::Vec3& a_to, std::uint32_t a_layer)
    {
        Hit out;
        out.point = a_to;
        auto* const me = RE::PlayerCharacter::GetSingleton();
        auto* const cell = me ? me->GetParentCell() : nullptr;
        if (!cell) return out;

        RE::bhkPickData pick;
        pick.SetStartEnd(RE::NiPoint3{ a_from.x, a_from.y, a_from.z }, RE::NiPoint3{ a_to.x, a_to.y, a_to.z });
        pick.castQuery.m_filterData.m_collisionFilterInfo = (me->GetCollisionFilter().GetSystemGroup() << 16) | a_layer;
        pick.allowFailedPicks = false;   // or a frame's pick budget, spent by the game, can make this one miss
        out.object = cell->Pick(pick);
        if (!pick.HasHit()) { out.object = nullptr; return out; }

        out.hit = true;
        out.fraction = pick.GetHitFraction();
        out.point = math::Add(a_from, math::Scale(math::Sub(a_to, a_from), out.fraction));
        const auto& n = pick.result.normal;
        const math::Vec3 normal{ n[0], n[1], n[2] };
        const float length = math::Length(normal);
        if (length > 1e-4f) out.normal = math::Scale(normal, 1.0f / length);
        out.layer = static_cast<std::uint32_t>(pick.result.hitBodyInfo.shapeCollisionFilterInfo.storage.GetCollisionLayer());
        out.body = pick.result.hitBodyInfo.bodyId.m_value;
        return out;
    }
}
