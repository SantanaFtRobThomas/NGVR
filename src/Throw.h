#pragma once


#include "MathLogic.h"

#include <array>

namespace RE
{
    class ProjectileLaunchData;
}
namespace ngvr::hands { struct Xform; }

namespace ngvr::throwing
{
    // main thread, from the camera's update, before Grab's
    void Update();
    // before a load, while the old skeleton the throwable hangs on is still there
    void OnLoadStarting();

    // the on-hand's grip is owned behind the back too, so the press isn't the game's bash first; any thread
    bool OwnsGrip(int a_side);
    bool OwnsTrigger(int a_side);
    // any thread; as of the last update
    bool Claims(int a_side);
    // on the hand's frame, as grab::FingerBox gives one; main thread
    bool FingerBox(int a_side, hands::Xform& a_box, math::Vec3& a_min, math::Vec3& a_max);
    // thumb to little, root to tip; any thread
    bool SavedFingers(int a_side, std::array<float, 15>& a_out);
    // pitch, yaw, roll degrees, the saved left's mirrored for the right; any thread
    bool SavedThumb(int a_side, float (&a_degrees)[3]);
    // any thread
    bool Active();
    // so [Grab] doesn't point at or light it as it leaves the hand; any thread
    bool JustThrown(const RE::TESObjectREFR* a_ref);

    // main thread, from the fire's launch preparation in Hands.cpp; true tells the gun's aiming to leave it alone
    bool TakeLaunch(RE::ProjectileLaunchData* a_data);
    bool LaunchHooked();   // [VATS] bFireCrit spends its press only through this hook

    // once, at the start
    void Install();
}
