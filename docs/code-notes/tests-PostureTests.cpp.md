# Comments from tests/PostureTests.cpp

Every comment taken out of `tests/PostureTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PostureLogic.h"`:

PostureTests.cpp - FRIK's bend at the hips (PostureLogic.h): the pitch for a head below standing, and the hips back so the neck stays.

**Line 15**, before `CHECK(Near(posture::BodyPitch(0, 120, 0, false, s), 0));`:

Standing: no pitch. 15% down, level: 15.8 degrees, 13.2 out of power armor. Looking 30 degrees down adds 3 before the share.

**Line 20**, before `CHECK(Near(posture::BodyPitch(-10, 120, 0, false, s), 0));`:

Taller than standing doesn't bend it; all the way down is the whole of it; no height, no pitch.

**Line 25**, before `const float torso = 40, drop = 18, pitch = posture::BodyPitch(drop, 120, 0, false, s);`:

The hips for it, an upright torso: back by the torso's sine, and the drop less what pitching about the neck lifts them.

**Line 29**, before `for (const float forward : { 0.0f, -3.8f, 2.0f }) {`:

The neck stays where it was, upright or leaning back at rest as the game's does (5.5 degrees): the pivot, plus the rest torso
turned forward by the pitch, comes back to the rest neck lowered by the drop.

**Line 40**, before `const auto plain = posture::HipsFor(0, drop, -3.8f, torso);`:

No pitch is a plain crouch.
