#pragma once
#include "Headset.h"
#include "UiLogic.h"

#include <cstdint>

namespace ngvr::nudgebox
{
    // render thread, each frame before the menu's picture; a_hidden while NGVR's settings menu is open
    void Update(bool a_hidden);
    bool Shown();

    float PixelsHigh(float a_w);

    // inside an ImGui frame; a_glyphs 0 writes the trigger's name in words instead of its glyph
    ui::Rect Build(float a_x, float a_y, float a_w, float a_h, std::uint64_t a_glyphs);

    bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose);
}
