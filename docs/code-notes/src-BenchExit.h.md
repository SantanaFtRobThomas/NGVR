# Comments from src/BenchExit.h

Every comment taken out of `src/BenchExit.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::benchexit`:

BenchExit.h - [UI] bBenchQuickExit: a weapons or armor bench (ExamineMenu) left before the game has finished sitting the player
at it closes at once. ExamineMenu's AdvanceMovie (0x140a5e301) hides the menu for an asked exit (+0x2f1, set by the confirm's
Exit and by B) only once the player's sit state (ActorState vfunc +0x120) is 3, sitting; activation puts it at 2, waiting to sit,
for about 6.5 s, the flat game's furniture entry (bxh3: 2 from 10 s to 16-17 s, NGVR off; bxs1 6.35 s with NGVR). The flat
game's camera walk to the bench hides that wait; in the headset the bench is usable at once, and an exit in those seconds did
nothing until the sit ended (the user's play test, 2026-11-20 18:10: Exit by the laser 1.4 s in, the bench closing 7.5 s in).
This reads that one sit state as 3 while it's 1 or 2, and then the teardown's (0x140b276e0, at 0x140b27774) once too, so the game
also stands the player up there and then (the furniture's Activate by the player, 0x14044ca40): without it the early exit left the
player seated at the bench with no menu until they moved (bqe1). Only for 1.11.240; read at load.
