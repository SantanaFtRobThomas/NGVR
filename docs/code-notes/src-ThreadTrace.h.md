# Comments from src/ThreadTrace.h

The comments taken out of `src/ThreadTrace.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

ThreadTrace.h - [Debug] bTraceWaits, bTraceD3dCalls and bTraceDepth: what the render thread blocks on, how many D3D calls it makes a frame, and each stage's depth states.
They answer whether the render thread's work could move to other cores. Slow enough to skew timing, so off to play and to measure.
