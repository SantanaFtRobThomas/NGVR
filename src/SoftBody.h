// SoftBody.h - [Melee] bSoftBody: the body part a blow of NGVR's lands on gives, and is pulled back to its animation.
#pragma once

#include "MathLogic.h"

namespace ngvr::softbody
{
    // After a blow of NGVR's, on the game thread: the Havok body the weapon touched (0x7FFFFFFF: not known) and where, in game units, the
    // swing's direction, and the blow's damage. The reaction starts on the next Update. With [Melee] bLog, the body is logged for two
    // seconds whether bSoftBody is on or not, so the two can be compared.
    void Struck(RE::Actor* a_actor, std::uint32_t a_body, const math::Vec3& a_point, const math::Vec3& a_along, float a_damage);

    // Each frame, on the game thread.
    void Update();

    // At GameDataReady, with bSoftBody on. Nothing when DynamicRagdollSystem.dll is loaded: DRS reacts to NGVR's blows as to any hit.
    void InstallHooks();

    // A load is starting: every reaction is ended.
    void OnLoadStarting();
}
