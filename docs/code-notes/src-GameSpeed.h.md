# Comments from src/GameSpeed.h

Every comment taken out of `src/GameSpeed.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr`:

GameSpeed.h - the game's speed against the headset's frame rate. The engine's frame timer clamps each frame's delta
to at least 8 ms, so above 125 fps the game runs fast; [Game] bUntieSpeedFromFPS removes the clamp (the one-byte
patch High FPS Physics Fix, MIT, calls "untie game speed"). Also a game-clock rate for the timing log.

**Line 9**, before `bool  InstallFractionalStep();`:

[Game] bPhysicsStepFractional: Havok's step from the frame's real length, not the game's whole milliseconds.

**Line 11**, before `void SampleHavokStep();`:

Each frame, on the present hook's thread: what Havok did that frame, for HavokStepInfo.

**Line 13**, before `std::string HavokStepInfo();`:

The last frame's substeps and step, and since the last call how many substeps each frame took and how long they were.

**Line 15**, before `float GameClockRate();`:

Game seconds per real second since the last call (expect the timescale, 20 by default); -1 when unknown.
