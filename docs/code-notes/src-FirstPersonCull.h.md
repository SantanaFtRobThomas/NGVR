# Comments from src/FirstPersonCull.h

Every comment taken out of `src/FirstPersonCull.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

FirstPersonCull.h - the first person's root (the hands and the held gun) kept culled or shown as the game last set it ([Game]
bGuardFirstPersonCull), and who hides it and shows it again, logged ([Debug] bLogFirstPersonCull).

**Line 7**, after `void Install();`: at load (1.11.240 only): the frame's start, and the game's queued hides and shows of the player's roots

**Line 8**, after `void Update();`: the game's thread, once a frame: the root's own SetAppCulled hooked once it's there, a new root taken up
