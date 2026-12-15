# Comments from src/GameSpeedLogic.h

Every comment taken out of `src/GameSpeedLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cmath>`:

GameSpeedLogic.h - the plain arithmetic of GameSpeed.cpp, so it's tested.

**Line 8**, before `inline bool ClocksAgree(float a_measured, float a_gameReal, float a_within)`:

[Game] bPhysicsStepFractional: Havok's step from a precise clock, not the game's whole milliseconds. The game's timer (BSTimer) takes
each frame's length in whole ms, so at 90 Hz its steps go 11, 11, 12 ms, adding up to the right time but each up to 9 % off.
a_measured is the real time since the last step, in seconds, from the steady clock (QueryPerformanceCounter); a_gameScaled what the game hands the step
(its delta times the time multiplier, BSTimer +0x10); a_gameReal its delta before the multiplier (+0x14). The step is a_measured times
the same multiplier, while the two clocks agree within a_within seconds. Otherwise, as after a load, a pause or on the first frame,
it's the game's own. Both clocks follow real time, so over many frames the steps add up to what the game's would.
