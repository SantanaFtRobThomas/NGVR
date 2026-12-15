# Comments from tests/InputTests.cpp

The comments taken out of `tests/InputTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "InputLogic.h"`:

InputTests.cpp - the stick clicks: alone the game's, both together NGVR's hold, and a quick tap still reaching the game.

**Line 13**, before `void Run(Sticks& a_s, bool a_left, bool a_right, int a_frames, int a_passed[2], float a_wait = kWait)`:

Runs a_frames polls with the clicks as given, and counts the polls on which each reached the game.

**Line 25**, after `{`: a hold of 0.4 s: a click held 0.3 s never counts; held 0.5 s it counts from 0.4 s on, once let go it stops; 0 counts at once

**Line 43**, after `{`: the left 0.1 s before the right, held 2 s, the right let go 0.3 s before the left: nothing reaches the game

**Line 136**, after `{`: Pad names, and the game's codes for them.

**Line 161**, after `{`: [Workshop] bHoldToEnter: a gated tap reaches the game on release for the tap's length; a hold fires once and never reaches it
