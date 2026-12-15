#pragma once

#include "MathLogic.h"

namespace ngvr::havok
{
    constexpr float kPerUnit = 0.0142875f;   // metres per game unit in Havok: 0x142468474, id 2332645

    inline RE::hknpBSWorld* WorldOf(const RE::TESObjectREFR* a_ref, RE::bhkWorld** a_bhk = nullptr)
    {
        auto* const cell = a_ref ? a_ref->GetParentCell() : nullptr;
        auto* const bhk = cell ? cell->GetbhkWorld() : nullptr;
        if (a_bhk) *a_bhk = bhk;
        return bhk ? bhk->m_worldNP.get() : nullptr;
    }
    inline RE::hknpBSWorld* PlayerWorld() { return WorldOf(RE::PlayerCharacter::GetSingleton()); }

    // read as bhkNPCollisionObject::Getbhk does (+0x20); not checked to be in use
    inline RE::hknpBody* BodyAt(RE::hknpWorld* a_world, std::uint32_t a_id)
    {
        auto* const bodies = *reinterpret_cast<RE::hknpBody**>(reinterpret_cast<std::byte*>(a_world) + 0x20);
        return bodies + a_id;
    }

    inline RE::hknpBodyId IdOf(std::uint32_t a_id) { RE::hknpBodyId id; id.m_value = a_id; return id; }
    inline RE::hkVector4f ToHk(const math::Vec3& a_v) { return RE::hkVector4f{ a_v.x, a_v.y, a_v.z, 0 }; }
}
