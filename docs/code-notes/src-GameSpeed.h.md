# Comments from src/GameSpeed.h

The comments taken out of `src/GameSpeed.h` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 9**, before `bool  InstallFractionalStep();`:

[Game] bPhysicsStepFractional: Havok's step from the frame's real length, not the game's whole milliseconds.

**Line 11**, before `void SampleHavokStep();`:

Each frame, on the present hook's thread: what Havok did that frame, for HavokStepInfo.

**Line 13**, before `std::string HavokStepInfo();`:

The last frame's substeps and step, and since the last call how many substeps each frame took and how long they were.

**Line 15**, before `float GameClockRate();`:

Game seconds per real second since the last call (expect the timescale, 20 by default); -1 when unknown.
