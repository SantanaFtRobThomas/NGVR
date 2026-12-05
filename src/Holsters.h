// Holsters.h - [Holsters]: weapons put away on your body and drawn from it by hand (HolstersLogic.h; VirtualHolsters' design).
#pragma once
#include "Body.h"

namespace RE { class NiAVObject; }

namespace ngvr::holsters
{
    // The camera's update, on the game's thread: the gun hand against the slots, the button's press, the equip.
    void Update();
    // Whether a_side's holster button is the holsters' and not the game's: from a press begun in a slot that acts, to its let-go.
    bool OwnsButton(int a_side, unsigned a_bit);
    // Whether a_side's hand is in a slot that would act on a press now (Throw leaves such a press alone).
    bool AtSlotThatActs(int a_side);
    // [Holsters] bShow, Body.cpp's update on the render thread, the body posed for this frame: each full slot's weapon put on a_third
    // (the body's root) at its slot, from a_bones (the bones as drawn now). Only here are those copies attached and detached.
    void ShowOnBody(RE::NiAVObject* a_third, const body::Anchors& a_bones);
    // The same thread, the body not shown this frame (another camera, power armor without it): those copies are hidden.
    void HideOnBody();
    // Whether a_object is one of those copies of a weapon's model (named as the model is). Any thread.
    bool IsBodyCopy(const RE::NiAVObject* a_object);
    // [Holsters] iShowSlots: the slots to draw now, as Update found them: each one's middle from the player's feet in the game's units,
    // its radius in centimetres, and whether a press there would act. Any thread.
    struct Shown
    {
        bool  on = false;
        float at[3]{};
        float radiusCm = 0;   // [Holsters] bZones: half the square's width
        bool  acts = false;
        bool  square = false;   // [Holsters] bZones: a square, not a ring
    };
    inline constexpr int kShown = 5;
    void ShownSlots(Shown (&a_out)[kShown]);
}
