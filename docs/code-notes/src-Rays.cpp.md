# Comments from src/Rays.cpp

The comments taken out of `src/Rays.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Rays.h"`:

Rays.cpp - the game's pick. Its own callers (0x140d73d5c and 0x1405c536f in 1.11.240) go as the player's collision group in the top
16 bits and a layer in the low 7, so the player's own bodies don't get in the way, and call TESObjectCELL::Pick, which finds the world.
