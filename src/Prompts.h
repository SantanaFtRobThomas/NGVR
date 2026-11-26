#pragma once
// Prompts.h - the button prompts in the game's menus and HUD, for the VR controllers.
#include "GlyphLogic.h"

#include <string>
#include <string_view>

namespace ngvr::prompts
{
    // A prompt NGVR draws itself, for a pad button the game takes: what a hint of the game's for it would show.
    struct PadMark
    {
        bool          hidden = false;                   // [Prompts] bTrueHints: no control presses it here
        glyphs::Glyph glyph = glyphs::Glyph::None;      // the control's glyph, NVVR's (GlyphLogic.h)
        std::string   word;                             // or, where it has none, a word, such as R MENU
    };
    // a_pad as [Prompts] sMarks names a pad button ("A"): the control whose press reaches the game as that button now, by the route the
    // hints show (bTrueHints), or by [Input]'s map. With [Prompts] bEnabled off, the pad button's own. On the UI thread.
    PadMark MarkOfPad(std::string_view a_pad);

    // The glyph a hand's A control ([Input] sRightA, sLeftA) has on the controllers in your hands (sController, sMarks): Touch's X on
    // the left, the Frame's d-pad down; None where it has none (the wands). Any thread.
    glyphs::Glyph AImage(int a_hand);

    // [Prompts] bEnabled: each frame, every button hint whose key or pad button a VR control presses shows that control's glyph.
    // Called from Present; the work is a UI task.
    void Update();

    // [Prompts] bFixAfterAdvance: hooks the AdvanceMovie of the menus hints are found in: as each has advanced, its hints are written
    // again (a hint the mouse has just gone onto or off redrew itself in the advance with the game's glyph), and the movie's captured
    // again if anything was, so the picture never shows the game's glyph.
    void Install();

    // [Debug] bDumpButtonHints: every open menu's button hints, and what they hold, into the log (on the UI thread, soon after).
    void DumpHints();

    // [Looks] bNoFaceScreen: LooksMenu is on its first screen, where its FACE hint shows (its data's ButtonVisible) and A does only FACE,
    // with no message box over it. Input.cpp's route then gives A to nothing there. Any thread; the UI thread's last frame.
    bool LooksFaceUp();
}
