# Comments from src/LockpickLogic.h

The comments taken out of `src/LockpickLogic.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

LockpickLogic.h - [Lockpick] bVR's pure parts, as FO4VR's LockpickingMenu thumbstick and trigger handlers have them. Lockpick.cpp
has the hooks; tests/LockpickTests.cpp these.

**Line 9**, before `inline bool PickAngle(float a_x, float a_y, float& a_out)`:

The pick's angle from its hand's stick, in the menu's degrees: the stick's direction on its upper half, -90 at the right, 0 up,
90 at the left (pushed below the middle, the nearer side). False with the stick under a quarter of the way out: the pick stays.

**Line 18**, before `inline float TwistDegrees(const float a_ref[3][3], const float a_now[3][3], float a_axisPitch)`:

[Lockpick] bWrists: how far a controller has rolled since a_ref, in degrees, clockwise as you look along it: the twist of the turn
from a_ref to a_now about the controller's own axis a_axisPitch degrees up from its forward (OpenVR's -z, up +y), so a hand that
also points elsewhere keeps its roll. Each a rotation whose columns are the controller's axes in the room's (Headset.h's Pose).

**Line 33**, before `inline float Ease(float a_now, float a_target, float a_dt, float a_seconds)`:

a_now eased toward a_target over a_dt seconds, a_seconds the time it takes to get most (63%) of the way. 0 = at once.

**Line 39**, before `inline float PickFromRoll(float a_twist, float a_gain) { return std::clamp(-a_twist * a_gain, -90.0f, 90.0f); }`:

The pick's angle from its hand's roll: clockwise (the hand's top to the right) points it right, the menu's negative; a_gain degrees
of pick for each degree of roll, within 90 either way.

**Line 42**, before `inline float TurnFromRoll(float a_twist, float a_full)`:

How hard the lock's hand turns the lock, 0 to 1, from its roll: a_full degrees of it clockwise turns it fully (negative: anticlockwise).

**Line 49**, before `inline float LockTurn(float a_stickX, float a_trigger, float a_deadzone)`:

How hard the lock's hand turns the lock, 0 to 1: its stick either way or its trigger, whichever is further; 0 under the deadzone.
