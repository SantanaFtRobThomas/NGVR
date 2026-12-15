#pragma once
// drawn by Menu.cpp beside the menu's strip; hidden under NGVR's settings menu, which uses the whole picture
#include "Headset.h"
#include "MathLogic.h"
#include "UiLogic.h"

#include <string_view>

namespace ngvr::palette
{
    // render thread, each frame before the menu's picture; pokes switch settings as the quick menu's Workshop section does
    void Update(const Frame& a_frame, bool a_hidden);
    bool Shown();

    // call inside an ImGui frame; draws into its background draw list
    ui::Rect Build(float a_x, float a_y, float a_w, float a_h);

    bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose);
    bool TipShown(const Frame& a_frame, math::Vec3& a_tip);

    // shared with [GunPalette]; a_finger true when the drawn forefinger's tip, not sPaletteTip's offset, gave it
    math::Vec3 FingerTip(const Frame& a_frame, int a_hand, bool& a_finger);

    // for [Debug] sFakeInput's RP entries; read from the off hand, so place that hand first
    bool PokePose(const Frame& a_frame, std::string_view a_label, float a_depth, int& a_hand, math::Vec3& a_pos, math::Mat3& a_rot);
}
