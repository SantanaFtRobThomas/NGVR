# Comments from src/SavedDraw.h

Every comment taken out of `src/SavedDraw.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <d3d11.h>`:

SavedDraw.h - the graphics pipeline state a full-screen draw of NGVR's touches, saved and put back: the game caches its own state and
never expects anyone else to draw. Header-only; needs <d3d11.h> before it.

**Line 10**, before `struct SavedDraw`:

The graphics pipeline state a full-screen draw touches, saved and put back. Output merger first on the way back, so a
shader resource the game had bound isn't refused for being our output still.
