# Comments from src/VisQuery.cpp

Every comment taken out of `src/VisQuery.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "VisQuery.h"`:

VisQuery.cpp - see VisQuery.h.

The game's code (1.11.240, read in the disassembly, every site's bytes checked before anything is written):
- The kick, ID 2317367 (0x1421b1c00), called at 0x140c3410c and 0x140c376da with the query object [0x1430e8b40]. Its two loops
  (`lea r13d,[r14+4]` at 0x1421b1cae and 0x1421b1e15) queue one job per block of the array at the object's +0x108, through
  0x141688350 (at 0x1421b1d9f and 0x1421b1f11): the job function 0x1421b3b70, the block its argument.
- The job calls the query (0x14226b5f0) with its block's index (+0x19214) and the count (`mov dword [rsp+0x40],4` at 0x1421b3c02).
  The query takes counts 1 to 16 and an index below the count (0x14226b67d to 0x14226b6a2) and does that share.
- The wait, ID 2317368 (0x1421b1f80), called at 0x1421f230f and 0x1421f9e10 (Render_PreUI): it waits for the jobs (0x1421b216e),
  then merges blocks 1 to 3 into block 0 (`mov r14d,3` at 0x1421b218c): their visibility (0x142265860), their bit sets, their status.
- The array is made by ID 2317361 as `new Block[4]` (0x64888 bytes: a count, then 0x19220 bytes a block) and freed by the
  vector-deleting destructor 0x1421b7230, which reads the count.

iVisQueryJobs N: at the object's first kick, on the render thread with no job running, an array of N blocks is made as ID 2317361
makes its four and put in place of them, the four are freed by 0x1421b7230, and the four counts become N, N, N and N-1. A query
object made later is widened at its own first kick, before the game's kick runs. If a widening fails, the counts go back to four,
which an array of any size serves. The game queues blocks 0 to 3 as before; blocks 4 on go to NGVR's own threads, one each, and
the wait waits for them before the game's merge. (Queued with the game, they waited for its threads: batch-1249.)

**Line 46**, before `struct Count { std::uintptr_t at; std::uint8_t bytes[8]; std::size_t length; std::size_t number; int minus; };`:

The counts, as the game has them, and where in each the number is.

**Line 66**, after `int g_jobs = 4;`: [Game] iVisQueryJobs, 4 when off

**Line 67**, after `int g_counts = 4;`: what the counts say now

**Line 82**, before `std::uint8_t* MakeBlocks(int a_jobs)`:

A new Block[a_jobs], made as ID 2317361 makes its four (0x1421b1391 to 0x1421b146b).

**Line 107**, before `void Widen(std::uint8_t* a_query)`:

The render thread, before the game's kick: the object's blocks made a_jobs, and the counts with them.

**Line 139**, before `double g_msPerTick = 0.0;`:

[Debug] bTraceVisQuery

**Line 165**, before `struct Work { void* block = nullptr; void* arg = nullptr; };`:

The blocks past the fourth run on NGVR's own threads: the game's job threads that take this list are six, and about two of them
are busy with DuringMainRenderJobList's jobs then, so a fifth job queued with the game waits for one of the first four (batch-1249:
eight jobs, the last started 0.65 ms after the kick). g_left counts the blocks given out plus one held by the kick while it queues,
so g_done can't be set before the last is given out.

**Line 225**, after `WaitForSingleObject(g_done, INFINITE);`: NGVR's blocks done before the game's merge reads them

**Line 256**, before `if (const auto* blocks = *reinterpret_cast<std::uint8_t* const*>(static_cast<std::uint8_t*>(a) + 0x108)) {`:

What the merge found: the bits set in block 0's set (+0x19200, +0x19218 bits), which the wait reads after the merge.

**Line 262**, after `std::uint64_t hash = 0xcbf29ce484222325ull;`: FNV-1a over the set's words: the same set, the same hash

**Line 267**, after `if (g_sums.hashes == 0 || hash != g_sums.hash) ++g_sums.hashes;`: a new set (of frames in a row)
