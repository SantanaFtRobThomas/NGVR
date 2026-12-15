# Comments from tests/BlockTests.cpp

Every comment taken out of `tests/BlockTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "BlockLogic.h"`:

BlockTests.cpp - [Melee] bRaiseToBlock's sums: a blade across in front of the face is a block, a swing through isn't, and a hit
breaks it for the cooldown.

**Line 19**, before `m::Vec3 r, f;`:

Looking north (+y), level: the game's head back axis is -y.

**Line 23**, before `const float c = std::cos(0.5236f), s = std::sin(0.5236f);`:

Looking east and down 30 degrees: forward stays level, east.

**Line 27**, before `HeadingFrame({ 0, 0, 1 }, { 0, 1, 0 }, r, f);`:

Straight down: the head's up points where it faces.

**Line 34**, before `const m::Vec3 eyes{ 0, 0, 0 }, right{ 1, 0, 0 }, fwd{ 0, 1, 0 };`:

Eyes at the origin looking north. A right hand's guard: hilt 15 cm right, tip 15 cm left, 30 cm ahead, 10 cm below the eyes.

**Line 41**, before `const Pose l = Measure(eyes, right, fwd, tip, hilt, true, kU);`:

Mirrored for a left hand: its guard points the tip right.

**Line 44**, before `CHECK(!Inside(Measure(eyes, right, fwd, tip, hilt, false, kU), Params{}, 0));`:

The same blade unmirrored in the left hand points the wrong way.

**Line 46**, before `CHECK(!Inside(Measure(eyes, right, fwd, { 0, 10 * kU, -10 * kU }, { 0, 50 * kU, -10 * kU }, false, kU), Params{}, 0));`:

Pointing ahead (a thrust's pose) isn't a guard; nor upright; nor at the hip.

**Line 50**, before `const float t = std::tan(25 * 3.14159265f / 180) * 15;`:

Tilted 25 degrees: outside the 20, inside with the margin.

**Line 64**, before `const float dt = 1.0f / 60;`:

Held 0.1 s at 60 Hz, slow: raised on the sixth frame.

**Line 70**, before `Pose edge = in;`:

Stays raised while moving fast within the margin, drops outside it.

**Line 75**, before `State w;`:

A swing through the pose, faster than maxSpeed, never raises it.

**Line 78**, before `State b;`:

The pose broken by a frame outside starts the hold again.

**Line 84**, before `State v;`:

Nothing measured (no weapon, a gun) drops it at once.

**Line 98**, before `const float dt = 1.0f / 60;`:

No block for the cooldown, however long it's held; after it, the hold again.

**Line 104**, before `State n;`:

A hit while not raised changes nothing; a cooldown of 0 none.

**Line 125**, before `void UserPoses()`:

The user's play test of 2026-11-20 (13:16, [Melee] bLog): "I have to hold the weapon away from the face a fair distance". The
three times the block dropped with the blade still across, from its log, against the old limits (yaw -100, forward 10) and now.

**Line 136**, after `CHECK(Inside(p, now, now.margin));`: now it stays raised

**Line 138**, before `const Pose close = P(-118, 5, 5, -10, -8);`:

Raised close to the face: 5 cm ahead, the tip angled back.

**Line 141**, before `CHECK(!Inside(P(-170, 35, -5, -5, 15), now, now.margin));`:

Still not a block: resting on the shoulder pointing back, wound up behind the head, pointing ahead.
