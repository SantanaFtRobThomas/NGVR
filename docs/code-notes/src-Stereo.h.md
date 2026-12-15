# Comments from src/Stereo.h

The comments taken out of `src/Stereo.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr`:

Stereo.h - what reaches the headset. Phase 1: the game's back buffer, copied once a frame at Present and shown to
both eyes (mono), with the runtime's pose fetched afterwards for the next frame's camera.
