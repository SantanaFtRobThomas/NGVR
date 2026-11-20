#pragma once
// Prompts.h - the button prompts in the game's menus and HUD, for the VR controllers.

namespace ngvr::prompts
{
    // [Prompts] bEnabled: each frame, every button hint whose key or pad button a VR control presses shows that control's glyph.
    // Called from Present; the work is a UI task.
    void Update();

    // [Prompts] bFixAfterAdvance: hooks the AdvanceMovie of the menus hints are found in: as each has advanced, its hints are written
    // again (a hint the mouse has just gone onto or off redrew itself in the advance with the game's glyph), and the movie's captured
    // again if anything was, so the picture never shows the game's glyph.
    void Install();

    // [Debug] bDumpButtonHints: every open menu's button hints, and what they hold, into the log (on the UI thread, soon after).
    void DumpHints();
}
