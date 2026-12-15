# Comments from src/PixelTrace.h

The comments taken out of `src/PixelTrace.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

PixelTrace.h - [Debug] sPixelTrace: follows one pixel through one eye of one frame and logs every draw that changes its colour or depth.
It stalls on the GPU for each draw of that frame, so it's only for finding what paints what.
