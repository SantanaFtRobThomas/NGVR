#pragma once

// [VATS]: the game's own VATS, changed where FO4VR changed it. FO4VR keeps the flat game's VATSMenu and its slow time (the world at
// x0.04 while you pick, the player at full speed), and lets the trigger fire the gun there: its menu's input layer lets fighting through
// (0x84a against the flat game's 0x80a), so a shot is a shot, aimed by hand, not an attack queued for VATS's playback.
namespace ngvr::vats
{
    // Main thread, each frame after the camera's update: while VATSMenu is up and [VATS] bFire is on, fighting is let through its input
    // layer, once for each menu.
    void Update();

    // True while VATSMenu is up with fighting let through: the trigger's action then goes to the play controls as in play, not to the
    // pad, where VATS's map has it as Pick. Any thread.
    bool TriggerFires();

    // [VATS] bShowHands: from the render, before the first eye is drawn. The game culls the first person's root later in the frame than
    // Update runs (vsh1: never culled there, culled at Present), so it's drawn again here, where the eyes will draw it. Main thread.
    void BeforeEyes();

    // Once, at the start: with [VATS] fShotAPMult, the hook on VATSMenu's weapon-fired sink that takes each shot's AP.
    void Install();
}
