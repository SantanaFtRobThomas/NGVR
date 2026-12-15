#pragma once
// flat asks Steam's keyboard only on a Steam Deck, else nobody; FO4VR 1.2.72 shows SteamVR's at 0x140b3ba1b, reads back 0x140bca29a
#include "Headset.h"

namespace ngvr::keyboard
{
    // only for 1.11.240
    void Install();

    // frame's thread, right after WaitFrame, before anything reads the frame: it holds both controllers from the game while up
    void Update(Frame& a_frame);

    // any thread
    bool Up();

    // any thread; for bOwnKeyboard, whose laser and trigger need the controllers Update held from the game
    void Unfilter(Frame& a_frame);
}
