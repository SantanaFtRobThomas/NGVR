# Comments from tests/ParticlesTests.cpp

Every comment taken out of `tests/ParticlesTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ParticlesLogic.h"`:

ParticlesTests.cpp - a particle sprite's axes without the head's roll: a level view is left alone, a rolled one comes back level, the
view's own axis and handedness are kept, and near straight up or down the game's pair is kept.

**Line 15**, after `math::Vec3 Turn(const math::Vec3& a_v, const math::Vec3& a_axis, float a_deg)`: Rodrigues

**Line 25**, before `math::Vec3 view{ 0, 1, 0 }, up{ 0, 0, 1 };`:

A view along +y, pitched 20 degrees up and turned 35 to the side: its level up and right.

**Line 32**, after `{`: Level: the same pair back.

**Line 38**, after `for (float roll : { 30.0f, -30.0f, 75.0f, 170.0f }) {`: Rolled about the view: the level pair back, the view's axis kept.

**Line 47**, after `{`: Straight down, rolled: the game's pair, untouched.

**Line 55**, after `{`: In the fade (z 0.94, half way): between the two, still at right angles to the view and to each other.
