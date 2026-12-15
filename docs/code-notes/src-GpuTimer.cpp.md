# Comments from src/GpuTimer.cpp

Every comment taken out of `src/GpuTimer.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "GpuTimer.h"`:

GpuTimer.cpp - see GpuTimer.h. Results come back a few frames late, so there's a ring of frames and a frame still in flight
when its turn comes is simply skipped. A stretch's time is when the GPU reached one mark after the last, so it includes
any time the GPU spent idle waiting for work: compare the total with the frame time to see which side is the limit.

**Line 43**, after `float g_span = -1.0f;`: TakeSpanMs

**Line 44**, after `float g_lastSpan = -1.0f;`: LastSpanMs

**Line 93**, before `namespace passes`:

[Debug] bTraceGpuPasses: a ring of whole frames, each a run of marks with their labels.

**Line 113**, after `std::string g_section = "frame start";`: the last of the frame's main marks, which the other marks' names start with

**Line 143**, before `if (static bool s_ordered = false; !s_ordered && g_frames == 299) {`:

Once a run, the 300th frame's marks in their order, a run of the same name as one line: which pass comes after which.

**Line 170**, before `void FrameStart()`:

At the frame's start: the frame before ends here, and a new one opens.

**Line 186**, after `if (f.inFlight) { ++g_leftOut; return; }`: the ring is full: this frame left out
