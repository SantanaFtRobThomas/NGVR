// SoftBody.h - [Melee] bSoftBody: the body part a blow of NGVR's lands on gives, and is pulled back to its animation.
#pragma once

#include "MathLogic.h"

namespace ngvr::softbody
{
    // After a blow of NGVR's, on the game thread: the Havok body the weapon touched (0x7FFFFFFF: not known) and where, in game units, the
    // swing's direction, and the blow's damage. The reaction starts on the next Update. With [Melee] bLog, the body is logged for two
    // seconds whether bSoftBody is on or not, so the two can be compared. a_scale, 0 or more: the push's scale given, not the damage's
    // ([Grab] bThrownPushes, by a thrown thing's momentum).
    void Struck(RE::Actor* a_actor, std::uint32_t a_body, const math::Vec3& a_point, const math::Vec3& a_along, float a_damage, float a_scale = -1);

    // Each frame, on the game thread.
    void Update();

    // [Melee] bShove: why a_actor can't be shoved, or nothing: a living human, ghoul or super mutant (not a child) on its feet, not in
    // power armor, furniture, a paired animation, a kill move or interacting. NGVR's own set, bTouch's; PLANCK's ShouldShoveActor
    // refuses a ghost, a ragdoll, one in furniture, a child and a large race.
    const char* WhyNotShoved(RE::Actor* a_actor);

    // [Grab] bStanding: a living actor's ragdoll is in the world now, its bodies moved by physics, by [Melee] bTouch or a blow, so a hand
    // can hold a part of it.
    bool Solid(RE::Actor* a_actor);

    // [Grab] bStanding: a hand holds a part of it: it stays in the world, at fTouchStiffness, for fTouchSeconds more. Each frame it's held,
    // on the game thread.
    void Hold(RE::Actor* a_actor);

    // [Grab] bYank: a hand let go of a part of it moving faster than fYankMetresPerSecond in the room: its ragdoll's bodies are given the
    // hand's velocity (a_handUnits, game units a second), scaled for their joints from body a_held, and it's knocked down. Game thread,
    // after the grip's let go.
    void Yank(RE::Actor* a_actor, std::uint32_t a_held, const math::Vec3& a_handUnits, float a_roomSpeed);

    // At GameDataReady, with bSoftBody on. Nothing when DynamicRagdollSystem.dll is loaded: DRS reacts to NGVR's blows as to any hit.
    void InstallHooks();

    // A load is starting: every reaction is ended.
    void OnLoadStarting();
}
