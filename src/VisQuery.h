// VisQuery.h - [Debug] bTraceVisQuery: the game's culling for the frame (its visibility query, bDoMultithreadedVisQuery) timed. The
// render thread kicks it as four jobs, does about half a millisecond of other work, then waits for the slowest (0.70 ms a frame in
// Diamond City with the late wait at the G-buffer). Logged every 600 frames: the kick, when the jobs start and how long they run,
// the wait, and how many things the merge found.
#pragma once

namespace ngvr::visquery
{
    void Install();     // at load; nothing unless bTraceVisQuery is on and the game's code is as 1.11.240 has it
    void FrameDone();   // the render thread, once a frame: the log every 600 frames
}
