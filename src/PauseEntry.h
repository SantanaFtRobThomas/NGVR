#pragma once
// PauseEntry.h - [Menu] bPauseMenuEntry: an entry in the game's pause menu that opens NGVR's menu (PauseEntryLogic.h).

namespace ngvr::pauseentry
{
    // Each frame, called from Present; the work is a UI task. While the pause menu is open: the entry put in its list if it isn't there,
    // and its press listened for. After a press: NGVR's menu opened once the pause menu has gone.
    void Update();
}
