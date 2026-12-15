# Comments from src/GameState.h

Every comment taken out of `src/GameState.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

GameState.h - what the whole plugin needs to know about the game's own comings and goings.

**Line 6**, before `inline std::atomic<bool> g_gameLoading{ false };`:

From F4SE's PreLoadGame until PostLoadGame. The load thread frees the player's 3D and rebuilds the cells meanwhile, while the render thread
carries on presenting a loading screen, so nothing that touches the scene may run. It crashed when the body code did.
