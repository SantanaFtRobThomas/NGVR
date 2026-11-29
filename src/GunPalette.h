#pragma once
// GunPalette.h - [GunPalette]: a column of buttons beside the drawn gun, each a mod's own aid item, such as Loads of Ammo's
// [Scope - Zoom In]. Poking one with the other hand's fingertip uses the item, as choosing it in the Pip-Boy would, and the mod's script
// does the rest. A button shows while you carry its item and the gun has what it needs. Menu.cpp draws it into a strip of its picture
// as it does [Workshop] bPalette; this file has which buttons, where, and what a poke does.
#include "Headset.h"
#include "MathLogic.h"
#include "UiLogic.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace ngvr::gunpalette
{
    // ---- [GunPalette] bStickMenu: hold the gun hand's grip with a gun drawn that has actions, and push the stick to a side ----

    struct GunAction
    {
        std::string   label;   // empty: nothing on that side
        std::uint32_t key = 0;
        bool operator==(const GunAction&) const = default;
    };
    using GunActions = std::array<GunAction, 4>;   // up, right, down, left
    // Where a gun's actions come from: compatibility patches through NGVR's API (AddGunActions), such as NGVR-LoadsOfAmmo.dll's zoom, and
    // NGVR's own laser switch (GunLaser.h). Each side of the menu is the first source's that has an action there.
    // actions fills the gun's (its form id) and says whether it has any; act does one and returns a line for the log. Both on the
    // game's main thread. off: the source is turned off now ([Patches]), asked each time.
    struct ActionSource
    {
        std::string                                               id;
        std::function<bool(std::uint32_t, GunActions&)>           actions;
        std::function<std::string(std::uint32_t, std::uint32_t)> act;
        std::function<bool()>                                     off;
    };
    void AddActionSource(ActionSource a_source);

    // Input.cpp, each poll. StickMenuHand: the hand whose grip opens it and whose stick picks (sStickMenuHand); StickMenuReady: the
    // gun drawn now has actions, so that grip waits for fStickMenuHoldSeconds; StickMenu: open while that grip's held past it, with
    // that hand's stick.
    int  StickMenuHand();
    bool StickMenuReady();
    void StickMenu(bool a_open, float a_x, float a_y);
    // [GunPalette] bStickMenuLeavesThrow: Input.cpp says, each poll, whether that grip is left to the game's held-Melee throw, so the
    // menu can't open; GunLaser asks, as no gun's beam can be turned back on then.
    void SetGripLeftToThrow(bool a_left);
    bool GripLeftToThrow();

    // On the game's thread each frame, after the gun is posed: which buttons show for the gun drawn now; a_drawn false, none.
    void Watch(bool a_drawn);

    // On the render thread, each frame before the menu's picture: whether it's up, and the fingertip's pokes. a_hidden: NGVR's menu is
    // open.
    void Update(const Frame& a_frame, bool a_hidden);
    bool Shown();

    // Draws it into ImGui's background draw list, inside an ImGui frame, as big as fits in a_w by a_h pixels from a_x, a_y keeping its
    // shape; returns where it went.
    ui::Rect Build(float a_x, float a_y, float a_w, float a_h);

    // Where it is for a_frame's hands; false when it isn't up or the gun hand isn't tracked.
    bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose);
    // The poking fingertip in the room, while it's near the palette, for a dot to show where it is.
    bool TipShown(const Frame& a_frame, math::Vec3& a_tip);

    // [Debug] sFakeInput's RP entries, when [Workshop] bPalette has no button of that label: where the poking hand's controller goes for
    // its fingertip to be a_depth metres in front of the middle of this palette's button with that label, pointing straight in. From
    // a_frame's gun hand, so that hand must be placed first. False with no such button shown, or the hand untracked.
    bool PokePose(const Frame& a_frame, std::string_view a_label, float a_depth, int& a_hand, math::Vec3& a_pos, math::Mat3& a_rot);
}
