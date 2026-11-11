#pragma once
#include "MathLogic.h"
#include <string_view>

namespace RE
{
    class AimModel;
}

// [Debug] bLogAim: each shot the player fires, where it was aimed, and where it landed against that. For the scope's
// aim (play-test item 33) and anything else that sends a shot somewhere it wasn't pointed. The test cell's range (tools/testcell,
// coc NGVRTestCell) is where to run it: the dummies there take hits at known distances.
namespace ngvr::aimlog
{
    // A shot of the player's leaving: a_from along a_way (world units), and with a scope, the line through its eyepiece (a_eye along
    // a_eyeWay); a_how says whose aim it is (NGVR's from the muzzle, or the game's own). a_cone, the player's copy of the gun's aim model,
    // for the cone the game spreads the shot in; null if there's none.
    void Fired(const RE::AimModel* a_cone, const math::Vec3& a_from, const math::Vec3& a_way, const math::Vec3* a_eye, const math::Vec3* a_eyeWay,
        std::string_view a_how);

    // GameDataReady: with bLogAim on, the hooks on the projectiles' impacts.
    void OnGameData();
}
