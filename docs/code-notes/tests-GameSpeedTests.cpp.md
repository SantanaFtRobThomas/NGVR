# Comments from tests/GameSpeedTests.cpp

Every comment taken out of `tests/GameSpeedTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "GameSpeedLogic.h"`:

GameSpeedTests.cpp - GameSpeedLogic.h.

**Line 16**, before `CHECK(Near(FractionalStep(0.01111f, 0.011f, 0.011f, 0.002f), 0.01111f));`:

90 Hz: the game says 11 or 12 ms, the clock 11.11; the step is the clock's.

**Line 19**, before `CHECK(Near(FractionalStep(0.01111f, 0.0055f, 0.011f, 0.002f), 0.005555f));`:

Slowed to a half (VATS, a slow-time effect): the clock's, halved.

**Line 21**, before `CHECK(Near(FractionalStep(0.01111f, 0.0f, 0.0f, 0.002f), 0.0f));`:

Paused: the game's delta is 0, so is the step.

**Line 23**, before `CHECK(Near(FractionalStep(0.5f, 0.166f, 0.166f, 0.002f), 0.166f));`:

The clocks disagree (a load, a hitch the game clamped, the first frame): the game's.

**Line 30**, before `{`:

A run of 90 Hz frames: the steps' sum stays with the game's.
