# Comments from src/Where.cpp

Every comment taken out of `src/Where.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Where.h"`:

Where.cpp - [Debug] bWhereOnF10. tools/f10shot.py takes the headset's picture on F10 from outside the game; this puts the moment in
NGVR.log beside it, so the picture can be made again in the harness: the cell, where the player stands and faces, the time and weather,
what's in hand, the menus, and the head and controllers as sFakeInput's own entries (WhereLogic.h turns the poses back into them).

**Line 58**, before `input += std::format("1:Hp0,{:.2f},0 1:Hy{:.1f},{:.1f},{:.1f}", f.head.pos[1] - 1.6f, h.yaw, h.up, h.roll);`:

The fake head stands 1.6 m up at the room's middle; only the height is put back, the room's floor place isn't the harness's.

**Line 68**, before `for (int i = 0; i < 2; ++i)`:

The presses held, after both poses: a left grip held makes it a two-handed hold, which aims the gun from the right hand to
the left. Without them a replay of the play test's F10 of 23:28:58 (psr2) aimed the plasma rifle 22 degrees left and 22 up of
where the user's scope looked. A replay that draws the gun after these should press them again once it's out.

**Line 79**, before `std::string go;`:

For a run: tools/testrun.sh's sStartupCommands (coc by the cell's editor ID, or by its form for an exterior's cell), then these
as sLoadedCommands, and the fake input. The head's yaw is from the play space's forward, which the body's heading carries.
