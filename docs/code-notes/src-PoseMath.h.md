# Comments from src/PoseMath.h

Every comment taken out of `src/PoseMath.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

PoseMath.h - a headset Pose (the head's, a controller's) as MathLogic's types, and an eye's place from the head's pose.

**Line 17**, before `inline math::Vec3 EyeAt(const Pose& a_head, const EyeInfo& a_eye)`:

Where an eye is in the room: the head's place, plus the eye's offset turned by the head.
