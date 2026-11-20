#pragma once
// NudgeBox.h - [Workshop] bNudgeBox: while nudge mode is on in workshop mode, a box by the pointing hand that says so, and what to do:
// "Nudge Mode: Nothing Selected." over "Squeeze [the trigger's glyph] to select an item", or the name of what's taken to nudge (the play
// test of 2026-11-19, item 2, and the user's words of 2026-11-20). Not while a new thing from the build menu is held that nudge mode
// leaves to the pointer. Menu.cpp draws it into the strip of its picture beside the menu's,
// below [Workshop] bPalette's, and onto the eyes; this file has whether it's up, what it says, and where.
#include "Headset.h"
#include "UiLogic.h"

#include <cstdint>

namespace ngvr::nudgebox
{
    // On the render thread, each frame before the menu's picture: whether it's up now. a_hidden: NGVR's settings menu is open.
    void Update(bool a_hidden);
    bool Shown();

    // Its picture's height for a_w pixels wide, keeping fNudgeBoxWidth by its height in metres.
    float PixelsHigh(float a_w);

    // Draws it into ImGui's background draw list, inside an ImGui frame, a_w by a_h pixels from a_x, a_y. a_glyphs: the glyph atlas
    // (GlyphLogic.h) as an ImGui texture, or 0 for the trigger's name in words.
    ui::Rect Build(float a_x, float a_y, float a_w, float a_h, std::uint64_t a_glyphs);

    // Where it is for a_frame's hands; false when it isn't up or the pointing hand isn't tracked.
    bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose);
}
