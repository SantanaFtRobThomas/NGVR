# Comments from src/Shake.cpp

Every comment taken out of `src/Shake.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 6**, before `namespace ngvr::shake`:

The game's shake in 1.11.240. ShakeCamera (ID 2214730, 0x140827370) takes a strength (0 to 1), the place it comes from and a time,
scales the strength by the camera's distance from that place, and sets two globals: the strength (4800904, 0x14326d360) and the
seconds left (4800905, 0x14326d364). Papyrus's Game.ShakeCamera (2252468) and three of the game's own callers use it, and a save's
load and a camera reset set the two straight (2214734). The shake itself (2214731, 0x1408274e0) plays the CameraShake.nif
controller for the frame's time, counts the seconds down, and returns how much of it to use; 2248391 (0x141028c30), which each
camera state's update calls, turns the camera by the shake's turn times that. With the strength at zero the shake clears both
globals and returns 0, and 2248391 turns nothing (0x1408279d7).
