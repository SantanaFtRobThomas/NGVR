#pragma once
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

    struct GunAction
    {
        std::string   label;   // empty: nothing on that side
        std::uint32_t key = 0;
        bool operator==(const GunAction&) const = default;
    };
    using GunActions = std::array<GunAction, 4>;   // up, right, down, left
    // actions and act run on the game's main thread; each menu side takes the first source with an action there
    struct ActionSource
    {
        std::string                                               id;
        std::function<bool(std::uint32_t, GunActions&)>           actions;
        std::function<std::string(std::uint32_t, std::uint32_t)> act;
        std::function<bool()>                                     off;
    };
    void AddActionSource(ActionSource a_source);

    int  StickMenuHand();
    bool StickMenuReady();
    void StickMenu(bool a_open, float a_x, float a_y);
    void SetGripLeftToThrow(bool a_left);
    bool GripLeftToThrow();

    // game thread, each frame after the gun is posed
    void Watch(bool a_drawn);

    // render thread, each frame before the menu's picture
    void Update(const Frame& a_frame, bool a_hidden);
    bool Shown();

    // call inside an ImGui frame: it draws into the background draw list
    ui::Rect Build(float a_x, float a_y, float a_w, float a_h);

    bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose);
    bool TipShown(const Frame& a_frame, math::Vec3& a_tip);

    // for [Debug] sFakeInput RP entries; place the gun hand first, as the pose is taken from it
    bool PokePose(const Frame& a_frame, std::string_view a_label, float a_depth, int& a_hand, math::Vec3& a_pos, math::Mat3& a_rot);
}
