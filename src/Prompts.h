#pragma once
// Prompts.h - the button prompts in the game's menus and HUD, for the VR controllers.

namespace ngvr::prompts
{
    // [Prompts] bEnabled: each frame, every button hint whose key or pad button a VR control presses shows that control's glyph.
    // Called from Present; the work is a UI task.
    void Update();

    // [Debug] bDumpButtonHints: every open menu's button hints, and what they hold, into the log (on the UI thread, soon after).
    void DumpHints();
}
