#pragma once

#include "MathLogic.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::softbody
{
    // on the game thread; a_body 0x7FFFFFFF is not known; a_scale 0 or more sets the push's scale, not the damage
    void Struck(RE::Actor* a_actor, std::uint32_t a_body, const math::Vec3& a_point, const math::Vec3& a_along, float a_damage, float a_scale = -1);

    // each frame, on the game thread
    void Update();

    const char* WhyNotShoved(RE::Actor* a_actor);

    // actors bTouch and bStanding refuse only for furniture: the game's quick furniture stop would free them
    bool HeldByFurniture(RE::Actor* a_actor);

    bool Solid(RE::Actor* a_actor);
    // limb bodies a ray can meet, solid or following the animation
    bool HasLimbs(RE::Actor* a_actor);

    // read from the pose the graph hands the ragdoll driver, as the bones themselves follow the ragdoll's bodies
    bool AnimatedBone(RE::Actor* a_actor, std::string_view a_bone, math::Vec3& a_at, math::Mat3& a_turn, float a_newerThan = 0.25f);

    bool AnimatedBones(RE::Actor* a_actor, std::span<const std::string> a_bones, std::vector<math::Vec3>& a_at, std::vector<std::uint8_t>& a_known,
        float a_newerThan = 0.25f);

    // game's update thread; the inSyncAnim bit can stay set (as on a just-placed actor), so the sync manager confirms it
    bool InPairedAnimation(RE::Actor* a_actor);

    bool IsTripBone(std::string_view a_bone);

    // call each frame it's held, on the game thread
    void Hold(RE::Actor* a_actor);

    // game thread, after the let go; a_handUnits in game units a second
    void Yank(RE::Actor* a_actor, std::uint32_t a_held, const math::Vec3& a_handUnits, float a_roomSpeed, std::string_view a_past);

    // game thread, after the grip's let go
    void Trip(RE::Actor* a_actor, std::uint32_t a_held, const math::Vec3& a_handUnits, float a_pulled);

    // at GameDataReady; does nothing with DynamicRagdollSystem.dll loaded, as DRS reacts to NGVR's blows like any hit
    void InstallHooks();

    void OnLoadStarting();
}
