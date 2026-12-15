# Comments from tests/WhereTests.cpp

Every comment taken out of `tests/WhereTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "WhereLogic.h"`:

WhereTests.cpp - the head's and a controller's poses back into sFakeInput's terms: built as ApplyFakeInput builds them (HeadsetOpenVR.cpp),
then read back, they come out as given, the head's yaw against the play space's forward.

**Line 15**, before `math::Mat3 FakeHead(float v, float up, float roll)`:

As ApplyFakeInput's Hy (v is right of the room's -z, as the fake headset has no anchor of its own).

**Line 20**, before `void FakeHand(const math::Mat3& head, const math::Vec3& headPos, const HandValues& v, math::Mat3& rot, math::Vec3& pos)`:

As ApplyFakeInput's RA, given the head.

**Line 32**, before `for (const auto& h : { HeadAngles{ 0, 0, 0 }, HeadAngles{ 30, -35, 0 }, HeadAngles{ -120, 20, 15 }, HeadAngles{ 170, -60, -25 } }) {`:

The head, play space forward at 0.

**Line 37**, before `{`:

The play space's forward turned 40 degrees right: a head 70 right of the room is 30 right of it.

**Line 42**, before `{`:

Across the wrap: 170 right of a forward at -170 is -20.

**Line 47**, before `const math::Mat3 head = FakeHead(25, -30, 10);`:

The hands, under a turned and tilted head.
