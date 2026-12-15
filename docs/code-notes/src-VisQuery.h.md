# Comments from src/VisQuery.h

The comments taken out of `src/VisQuery.h` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

VisQuery.h - the game's culling for the frame (its visibility query, bDoMultithreadedVisQuery). The render thread kicks it as four
jobs, does about half a millisecond of other work, then waits for the slowest job (0.70 ms a frame in Diamond City).
[Game] iVisQueryJobs splits it into more jobs: the query takes a job's index and the count (1 to 16) and does that share, and the
render thread merges the jobs' lists. The game's job threads keep four; the rest run on NGVR's own threads, as a fifth queued with
the game's waited for a free thread (batch-1249). Off by default. [Debug] bTraceVisQuery times the kick, the jobs and the wait.
