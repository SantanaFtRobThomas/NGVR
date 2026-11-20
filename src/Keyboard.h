#pragma once
// Keyboard.h - [Input] bKeyboard: SteamVR's keyboard for the text the game asks for (the weapon bench's Rename, the play test of
// 2026-11-20). Flat Fallout 4 asks for text through BSPCVirtualKeyboardDevice, which hands the request to Steam's gamepad keyboard
// only on a Steam Deck, and otherwise to nobody (rnm1). NGVR takes the request there instead: SteamVR's keyboard comes up with the
// text in it, as FO4VR's own (Fallout4VR.exe 1.2.72: IVROverlay::ShowKeyboardForOverlay at 0x140b3ba1b, the text read back at
// 0x140bca29a), and its Done gives the text to the game's callback in the request, which is what flat's Steam handler does with
// Steam's (0x1411c4440). [Debug] bLogTextInput logs each request. KeyboardLogic.h has the pure parts. [Input] bOwnKeyboard has NGVR's
// own keyboard instead, in its menu's picture (Menu.cpp OpenKeys), typed on with the laser: SteamVR's never drew on the user's PC.
#include "Headset.h"

namespace ngvr::keyboard
{
    // The hook on the game's text request, when [Input] bKeyboard or [Debug] bLogTextInput is on. Only for 1.11.240.
    void Install();

    // On the frame's thread, right after the headset's WaitFrame and before anything reads the frame: the keyboard's answer handed to
    // the game (on its main thread), the keyboard taken down if the menu that asked closes, and both controllers held from the game
    // while it's up (KeyboardLogic.h Filter).
    void Update(Frame& a_frame);

    // The keyboard is up. Any thread.
    bool Up();

    // [Input] bOwnKeyboard: a_frame (the latest, as Update held it from the game) with the controllers as they were, for NGVR's keyboard
    // in its menu, which the laser and trigger type on. Nothing changed for SteamVR's, or with none up. Any thread.
    void Unfilter(Frame& a_frame);
}
