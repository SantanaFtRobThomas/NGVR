#pragma once
#include "MathLogic.h"

#include <string>

namespace RE
{
    class TESObjectREFR;
}

namespace ngvr::hands { struct Grip; struct Xform; }

namespace ngvr::grab
{
    // on the game's update thread, after the hands' bodies have moved
    void Update();

    // any thread; while true the game doesn't get the press
    bool OwnsGrip(int a_side);

    // any thread; its centre of mass in the game's world, in units
    bool Marked(int a_side, math::Vec3& a_world);

    // any thread; 0 open to 1 closed
    float FingerHint(int a_side);

    // any thread; also true while the equipping press is still down; the game doesn't get the trigger then
    bool OwnsTrigger(int a_side);

    // any thread; in units, in hands::WorldHand's hand frame, from the hold it's meant to be in
    bool FingerBox(int a_side, hands::Xform& a_box, math::Vec3& a_min, math::Vec3& a_max);

    // game's update thread only
    bool Holding(int a_side);
    // game's update thread only
    bool Dragging(int a_side);
    // game's update thread only, in units; false while it's still being pulled in
    bool HeldLine(int a_side, math::Vec3& a_from, math::Vec3& a_to, std::uint32_t& a_formId);

    // game's update thread only, units a second; a grenade's flight is its body's velocity, not its projectile's
    bool BodyVelocity(RE::TESObjectREFR* a_ref, math::Vec3& a_out);
    bool SetBodyVelocity(RE::TESObjectREFR* a_ref, const math::Vec3& a_velocity);
    // game's update thread only; a_at must be the middle's last clear spot; the normal faces where it came from
    float WentThrough(const math::Vec3& a_at, const math::Vec3& a_nowAt, math::Vec3& a_point, math::Vec3& a_normal);
    // game's update thread only; a_was and a_now are velocities in units a second
    RE::NiPointer<RE::Actor> WhomItMet(RE::TESObjectREFR* a_thing, const math::Vec3& a_was, const math::Vec3& a_now, const math::Vec3& a_at,
        const math::Vec3& a_nowAt, float a_dt, math::Vec3& a_point, bool& a_onWay);
    // world units for a_root; a_spin in radians a second about world axes; a_layer over 0 sets a COL_LAYER
    bool PlaceBody(RE::TESObjectREFR* a_ref, const hands::Xform& a_root, const math::Vec3& a_velocity, const math::Vec3& a_spin, std::uint32_t a_layer = 0);

    // any thread; the off hand wins when both hold something
    int HoldingSide();
    // the hold comes back in that controller's axes; while adjusting, the hand keeps it with the grip let go
    bool BeginAdjust(int a_side, hands::Grip& a_grip, std::string& a_name);
    void SetAdjust(const hands::Grip& a_grip);
    bool AdjustStillHeld();
    std::string SaveAdjust();
    void CancelAdjust();

    // at GameDataReady; a load empties the worlds behind our back, so the load calls below drop every hold
    void InstallHooks();

    void OnLoadStarting();
    void OnLoadDone();

    // main thread; the player's speed cut is lifted from PreSaveGame (true) to PostSaveGame (false) so no save keeps it
    void OnSaving(bool a_starting);
    void OnNewGame();
}
