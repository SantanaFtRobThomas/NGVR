#pragma once
#include "GlyphLogic.h"

#include <string>
#include <string_view>

namespace ngvr::prompts
{
    struct PadMark
    {
        bool          hidden = false;                   // [Prompts] bTrueHints: no control presses it here
        glyphs::Glyph glyph = glyphs::Glyph::None;
        std::string   word;                             // shown where the control has no glyph, such as R MENU
    };
    // only on the UI thread
    PadMark MarkOfPad(std::string_view a_pad);

    // any thread; None on controllers without one, such as the wands
    glyphs::Glyph AImage(int a_hand);

    // called from Present, but the work runs as a UI task
    void Update();

    // hints rewritten after AdvanceMovie: a hint the mouse just entered or left redraws itself there with the game's glyph
    void Install();

    // the dump runs soon after, on the UI thread
    void DumpHints();

    // any thread, as of the UI thread's last frame; when true Input.cpp's route gives A to nothing
    bool LooksFaceUp();
}
