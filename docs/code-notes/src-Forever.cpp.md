# Comments from src/Forever.cpp

Every comment taken out of `src/Forever.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Forever.h"`:

Forever.cpp - what Forever<T> made, destroyed at NGVR.dll's unload only with [Game] bFixQuitHang=0 (Forever.h).

**Line 21**, before `struct AtUnload`:

It keeps nothing itself, so the order the DLL's statics are made in doesn't matter: the list above is constant-initialized,
and this only walks it at the unload.
