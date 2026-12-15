# Comments from src/Forever.h

Every comment taken out of `src/Forever.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Forever.h - statics and globals that hold game things (NiPointer, BSFixedString, hkRefPtr, and structs of them) are made with
Forever<T>(...), so they're never destroyed. The game's own exit ([Game] bQuickExit=0) frees the world, its models and its strings
before NGVR.dll is unloaded, and a destructor run at the unload let go of things already freed: the runtime's "R6025 pure virtual
call" box, and a game that never closed (2026-11-18, batch-656 and 657, a gun drawn at Sanctuary and Diamond City).
[Game] bFixQuitHang=0 destroys them at the unload as before, the last made first.
