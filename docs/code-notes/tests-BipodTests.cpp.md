# Comments from tests/BipodTests.cpp

Every comment taken out of `tests/BipodTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "BipodLogic.h"`:

BipodTests.cpp - the bipod's latch, its aim about the point it rests on, and its way back.

**Line 22**, before `struct Scene { Xform gun; math::Vec3 anchor{ 0, 130, 97 }; math::Vec3 grip{}; };`:

A gun along y, its palm at its origin, resting 30 units ahead of the palm and 3 below the barrel.

**Line 32**, after `CHECK(Near(Rested(rest, sc.gun, 0.25f), sc.gun));`: not moved: it stays as it latched

**Line 33**, before `Rest none;`:

The palm on the point it rests on gives no aim.

**Line 36**, before `Rest pushed;`:

Drawn pushed back from a wall as it latched: the controllers' gun unmoved is no pull, and moving it 20 right moves the palm on the
line as it would have from the gun as drawn.

**Line 59**, before `Xform wanted = sc.gun;`:

The hand 20 to the right: the point stays, the palm lies on the line to the hand, as far from the point as it was; the barrel
swings left about the point.

**Line 69**, before `Xform back = sc.gun;`:

Pulled back along the line by 10: 10 off.

**Line 73**, before `Xform onIt = sc.gun;`:

The palm onto the point: where it was last.

**Line 89**, before `Xform moved = free;`:

Moved only: the same delta puts it in the moved frame.

**Line 95**, before `CHECK(Near(EaseOff(d, 0), d) && Near(EaseOff(d, 1), Xform{}));`:

Easing off: all of it, none of it, and part way.

**Line 107**, after `under[3] = { true, -3.0f, { 0, 3, 0 } };`: too far into it
