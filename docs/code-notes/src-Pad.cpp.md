# Comments from src/Pad.cpp

The comments taken out of `src/Pad.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Pad.h"`:

Pad.cpp - [Input] sPadRegions: each frame's touchpads counted by region (PadLogic.h), before anything reads the frame.

**Line 27**, before `struct Maps`:

The settings' maps, read again when they change (the frame's thread only).

**Line 98**, before `const auto gate = input::StepSticks(s_gate, click[0], click[1], dt, s.stickClickWaitSeconds);`:

A push waits for the other pad as the clicks do (Input.cpp's own StepSticks): both pressed is NGVR's hold, and turns nothing.

**Line 111**, before `if (gate.pass[h]) c.buttons |= c.clickAs & ~kStickClick;`:

A region that's the hand's A, B or menu button presses it once the click passes, so all that reads the frame has it (the
activate routing, the workshop, grip adjust, the thumb's curl); the click's own bit stays for the two-pad hold.
