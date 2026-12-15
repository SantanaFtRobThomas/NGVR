# Comments from src/WhereLogic.h

Every comment taken out of `src/WhereLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

WhereLogic.h - [Debug] bWhereOnF10: the head's and controllers' poses turned back into [Debug] sFakeInput's own terms (Hy, Hp, RA, LA),
so a moment in the headset can be put back in the harness. The inverse of HeadsetOpenVR.cpp's ApplyFakeInput.

**Line 10**, before `struct HeadAngles { float yaw = 0, up = 0, roll = 0; };`:

Hy<yaw>,<up>,<roll>: the head turned yaw degrees right of the play space's forward (a_playYaw, radians, clockwise from -z, as
TrackingYaw), up degrees up and rolled roll degrees right. ApplyFakeInput builds RotY(-yaw) RotX(up) RotZ(-roll) from them.

**Line 19**, after `const math::Mat3 rest = math::Mul(math::Transpose(noRoll), a_rot);`: RotZ(-roll)

**Line 23**, before `struct HandValues { float yaw = 0, pitch = 0, right = 0, up = 0, back = 0, roll = 0; };`:

RA<yaw>,<pitch>,<right>,<up>,<back>,<roll>: the controller aims yaw degrees left and pitch up of the head, rolled roll degrees right
about where it aims, at right, up and back metres in the head's axes. ApplyFakeInput builds head B(yaw, pitch) RotZ(-roll), B's
columns (cos y, 0, -sin y), (sin y sin p, cos p, cos y sin p), (sin y cos p, -sin p, cos y cos p).

**Line 35**, after `const math::Mat3 rest = math::Mul(math::Transpose(b), local);`: RotZ(-roll)
