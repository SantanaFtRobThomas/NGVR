// VisQuery.h - the game's culling for the frame (its visibility query, bDoMultithreadedVisQuery). The render thread kicks it as four
// jobs, does about half a millisecond of other work, then waits for the slowest job (0.70 ms a frame in Diamond City).
// [Game] iVisQueryJobs splits it into more jobs: the query takes a job's index and the count (1 to 16) and does that share, and the
// render thread merges the jobs' lists. The game's job threads keep four; the rest run on NGVR's own threads, as a fifth queued with
// the game's waited for a free thread (batch-1249). Off by default. [Debug] bTraceVisQuery times the kick, the jobs and the wait.
#pragma once

namespace ngvr::visquery
{
    void Install();     // at load; nothing unless one of the two is on and the game's code is as 1.11.240 has it
    void FrameDone();   // the render thread, once a frame: the trace's log every 600 frames
}
