# Comments from tests/LockpickTests.cpp

Every comment taken out of `tests/LockpickTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "LockpickLogic.h"`:

LockpickTests.cpp - LockpickLogic.h: [Lockpick] bVR's pick angle and lock turn, FO4VR's mapping.

**Line 18**, before `CHECK(PickAngle(0, 1, a) && Near(a, 0));`:

Up, right, left: 0, -90, 90.

**Line 22**, before `CHECK(PickAngle(0.7071f, 0.7071f, a) && Near(a, -45));`:

Up and to the right, halfway: -45.

**Line 24**, before `CHECK(PickAngle(0.5f, -0.8f, a) && Near(a, -90));`:

Below the middle counts as level: down and right is -90, down and left 90.

**Line 27**, before `a = 7;`:

Under a quarter of the way out: the pick stays.

**Line 30**, before `CHECK(Near(LockTurn(-0.6f, 0.2f, 0.1f), 0.6f));`:

The lock: either way on the stick, or the trigger, the further; nothing under the deadzone.

**Line 35**, before `{`:

The wrists. A turn about the controller's z by t degrees (its columns its axes): rolled t the other way about its forward (-z),
clockwise as you look along it, whatever way it also points.

**Line 43**, after `const auto rotY = [](float a_deg, float a_out[3][3]) {`: pointing elsewhere: a turn about up

**Line 54**, after `rotZ(-30, r);`: RotZ(-roll), as the harness's RA rolls 30 right

**Line 57**, before `rotY(40, yaw);`:

the same roll after pointing 40 degrees left, from a reference already pointing elsewhere: still 30

**Line 67**, before `CHECK(Near(PickFromRoll(30, 1), -30) && Near(PickFromRoll(-200, 1), 90) && Near(PickFromRoll(10, 2), -20));`:

the pick: clockwise points it right (negative), held within 90; the lock: 45 degrees clockwise turns it fully, none anticlockwise

**Line 71**, before `CHECK(Near(Ease(0, 10, 0.1f, 0), 10) && Near(Ease(0, 10, 0.2f, 0.2f), 6.3212f) && Near(Ease(4, 10, 0, 0.2f), 4));`:

easing: none at 0 s, 63% over one time constant, none with no time
