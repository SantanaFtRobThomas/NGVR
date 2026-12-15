#pragma once
#include "Body.h"

namespace RE { class NiAVObject; }

namespace ngvr::holsters
{
    // from the camera's update, on the game's thread
    void Update();
    bool OwnsButton(int a_side, unsigned a_bit);
    bool AtSlotThatActs(int a_side);
    // from Body.cpp's update on the render thread; the only place the body copies are attached and detached
    void ShowOnBody(RE::NiAVObject* a_third, const body::Anchors& a_bones);
    // render thread, when the body isn't shown this frame (another camera, power armor without it)
    void HideOnBody();
    // any thread; the copies are named as the model is
    bool IsBodyCopy(const RE::NiAVObject* a_object);
    // any thread; at is from the player's feet in game units, radius in centimetres
    struct Shown
    {
        bool  on = false;
        float at[3]{};
        float radiusCm = 0;   // [Holsters] bZones: half the square's width
        bool  acts = false;
        bool  square = false;
    };
    inline constexpr int kShown = 5;
    void ShownSlots(Shown (&a_out)[kShown]);
}
