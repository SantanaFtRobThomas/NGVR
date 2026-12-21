#pragma once

#include "MathLogic.h"

// input layer 0x84a lets fighting through, as FO4VR's VATSMenu has it; the flat game's is 0x80a
namespace ngvr::vats
{
    // after the camera's update, on its thread; that update stops after VATS's first frame
    void Update();

    // any thread; while true the trigger goes to the play controls, not to VATS's Pick
    bool TriggerFires();

    // render thread, before the first eye: the game culls the first person's root in VATS, so it's drawn again here
    void BeforeEyes();

    void Install();

    // render thread, after BeforeEyes; the head is body part Head1 of the target race's part data
    bool FloatAnchor(math::Vec3& a_at, math::Vec3& a_head);
    // any thread; only with [VATS] bFloatChance on
    bool TargetHead(math::Vec3& a_head);

    // any thread: the state BeforeEyes last saw
    bool MenuUp();

    // read at load; the launch it watches is TESObjectWEAP::Fire's, hooked in Throw.cpp
    bool CritWanted();
    // main thread; flag 0x1000000 is how VATS marks its own critical attack's projectile
    void Launched(RE::TESObjectREFR* a_projectile, RE::TESObjectREFR* a_shooter);
    // input thread; true keeps the press from the game until let go
    bool CritPress(int a_hand, bool a_held);
    // any thread; the one rule CritPress and the route (Why::VatsCrit) share
    bool CritTakes();
    // any thread
    bool CritArmed();

    // main thread: an armed critical, spent by the blow about to be set up
    bool TakeCritForBlow();
    // main thread, after the game made a blow with a_weapon: its AP, and its share of the critical meter
    void BlowLanded(const RE::BGSObjectInstance& a_weapon, RE::Actor* a_target);
}
