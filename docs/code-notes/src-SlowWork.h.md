# Comments from src/SlowWork.h

Every comment taken out of `src/SlowWork.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Config.h"`:

SlowWork.h - [Debug] fLogSlowWorkMs: each call of NGVR's per-frame work wrapped here that takes longer than this is logged with
its name and time, and the game's step (GameSpeed.cpp) when it's longer than three times this. To find whose work a hitch is
(play-test item 6 of 2026-11-20, "the camera move when unholstering a weapon"): in run drw3 physics::Update took 11.8 ms on the
frame the 10mm was drawn, building its parts' hulls. The harness's own stills make long steps of their own, once a second.
0, the default: nothing's timed.
