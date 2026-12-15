# Comments from src/Stereo.h

Every comment taken out of `src/Stereo.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr`:

Stereo.h - what reaches the headset. Phase 1: the game's back buffer, copied once a frame at Present and shown to
both eyes (mono), with the runtime's pose fetched afterwards for the next frame's camera.

**Line 7**, after `bool MenuDrawHooked();`: [Scope] bGameReticle: the menus' draw hooked (Stereo.cpp's OwnMenuRender)
