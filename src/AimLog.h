#pragma once
#include "MathLogic.h"
#include <string_view>

namespace RE
{
    class AimModel;
}

namespace ngvr::aimlog
{
    void Fired(const RE::AimModel* a_cone, const math::Vec3& a_from, const math::Vec3& a_way, const math::Vec3* a_eye, const math::Vec3* a_eyeWay,
        std::string_view a_how);

    void OnGameData();

    // any thread: one VATS hit's share of the critical meter, with [VATS] bFireFillsCrit
    void CritCharge(RE::TESObjectREFR* a_what);
}
