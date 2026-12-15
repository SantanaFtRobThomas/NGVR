# Comments from tests/MirrorTests.cpp

Every comment taken out of `tests/MirrorTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "MirrorLogic.h"`:

MirrorTests.cpp - [Hands] bMirrorByShape: a hold of the right hand's for the left (MirrorLogic.h): what's held looks there as it does in
the right, seen in a mirror, and the plane that takes is found from the model's triangles.

**Line 20**, before `Xform HandOnGun(int a_side)`:

Hands.cpp's HandOnGun: the hand's bone on a pistol's frame, each side.

**Line 46**, after `{`: What it means: each point of the model, in the right hand, seen in the mirror, is where the point across the model's plane is in the left.

**Line 64**, after `{`: With no plane of its own it's a gun's, MirrorHandOnGun's, which every melee weapon had.

**Line 69**, after `{`: The palms face each other across the same mirror, so a throwable's place from the right palm is the left's after it.

**Line 73**, after `{`: The fingers: the two hands' own poses (FRIK's, open and closed) are each other's, joint by joint, the table's rows being the turn's columns.

**Line 83**, after `{`: A stick grenade across the palm, its head up by the thumb: by the same numbers it was head down in the left hand.

**Line 98**, after `{`: A sledge modelled with its flat side along z and its head 15 off: the plane is z, not x.

**Line 105**, after `{`: A lever, a small part of a grenade, counts: the plane keeps it where it is. And a plane off the axes, off the origin, is found.

**Line 120**, after `{`: As good in its x as in any: its x, through the origin, as it was. The same answer every time. And nothing to read.

**Line 127**, before `bat.indices.insert(bat.indices.end(), { 0u, 1u, 4000u });`:

A triangle past the points, or a point that isn't a number, is left out.
