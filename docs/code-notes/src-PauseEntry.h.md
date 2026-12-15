# Comments from src/PauseEntry.h

Every comment taken out of `src/PauseEntry.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::pauseentry`:

PauseEntry.h - [Menu] bPauseMenuEntry: an entry in the game's pause menu that opens NGVR's menu (PauseEntryLogic.h).

**Line 6**, before `void Update();`:

Each frame, called from Present; the work is a UI task. While the pause menu is open: the entry put in its list if it isn't there,
and its press listened for. After a press: NGVR's menu opened once the pause menu has gone.
