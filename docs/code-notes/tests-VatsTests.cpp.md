# Comments from tests/VatsTests.cpp

Every comment taken out of `tests/VatsTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "VatsLogic.h"`:

VatsTests.cpp - [VATS] bGunPick: the target the gun's line picks, and the change delay.

**Line 15**, before `CHECK(Near(DegreesOff(from, ahead, { { 0, 300, 0 }, 30 }), 0));`:

Straight at it: 0. 300 units off to the side at 300 ahead is 45 degrees to its middle, less its 30-unit radius's 4.05.

**Line 18**, before `CHECK(DegreesOff(from, ahead, { { 0, -300, 0 }, 30 }) > 1000);`:

Behind, or on top of the gun: never.

**Line 21**, before `CHECK(Near(DegreesOff(from, ahead, { { 0, 20, 0 }, 30 }), 0));`:

Inside its bound: 0.

**Line 25**, before `const float r = 300;`:

Two raiders 4.3 m out, 30 degrees apart (the vgp test): the gun on either picks it.

**Line 30**, before `CHECK(Pick(from, { std::sin(0.2618f), std::cos(0.2618f), 0 }, two, 5) == -1);`:

Halfway between, 15 degrees from each, 7.3 outside each bound: neither within 5.

**Line 32**, before `CHECK(Pick(from, ahead, {}, 5) == -1);`:

Nothing to pick from.

**Line 34**, before `const std::vector<Candidate> stacked{ { { 0, 1000, 0 }, 200 }, { { 10, 300, 0 }, 40 } };`:

One in front of a bigger one behind it, both on the line: the nearer one, which a shot would meet first.

**Line 39**, before `const float r = 300;`:

The menu's targets by ID against the places the main thread published: in the menu's order, and one with no place yet
(published later, or ID 0) is behind the gun, never picked.

**Line 50**, before `const auto none = FromPlaced({ 0xFF001030, 0xFF001031 }, {}, from, ahead);`:

Nothing published yet: nothing picked, whatever the gun is on.

**Line 56**, before `Hold h;`:

The change delay, 0.25 s in steps of 0.1 s.

**Line 58**, after `CHECK(Settle(h, 0, 0, 0.1f, 0.25f) == -1);`: already selected

**Line 59**, after `CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == -1);`: first seen on the other: 0 s

**Line 60**, after `CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == -1);`: 0.1 s

**Line 61**, after `CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == -1);`: 0.2 s

**Line 62**, after `CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == 1);`: 0.3 s: change

**Line 64**, before `CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);`:

A glance across: back before the delay, no change, and the next glance starts again from nothing.

**Line 72**, before `CHECK(Settle(h, 2, 0, 0.2f, 0.25f) == -1);`:

Nothing picked: leave it, and forget any count.

**Line 79**, before `CHECK(Settle(h, 1, 2, 0.1f, 0) == 1);`:

A delay of 0 changes at once, on the look that first sees it.

**Line 83**, before `const std::vector<ngvr::math::Vec3> parts{ { 0, 300, 60 }, { 0, 300, 0 }, { 20, 300, -40 }, { 0, -300, 0 } };`:

bGunPart: the part nearest the gun's line in angle; parts with no node and parts behind are skipped.

**Line 85**, after `CHECK(PickPart(from, ahead, parts, { true, true, true, true }) == 1);`: the torso, dead ahead

**Line 86**, after `CHECK(PickPart(from, ahead, parts, { true, false, true, true }) == 2);`: no torso node: the nearer of the head and the leg

**Line 87**, after `CHECK(PickPart(from, { 0, 0.98f, 0.2f }, parts, { true, true, true, true }) == 0);`: raised to the head

**Line 88**, after `CHECK(PickPart(from, { 0, -1, 0 }, parts, { true, true, true, true }) == 3);`: only the one behind is ahead now

**Line 89**, after `CHECK(PickPart(from, ahead, { { 0, -300, 0 } }, { true }) == -1);`: all behind

**Line 91**, before `const ngvr::math::Vec3 between = ngvr::math::Normalized({ 0, 0.995f, 0.1f });`:

fGunPartKeepDegrees: aimed 5.7 degrees up, the head (5.6 off) is a little nearer than the torso (5.7 off).

**Line 95**, after `CHECK(PickPart(from, between, parts, { true, true, true, true }, 1, 0) == 0);`: no margin: the head

**Line 96**, after `CHECK(PickPart(from, { 0, 0.98f, 0.2f }, parts, { true, true, true, true }, 1, 3) == 0);`: straight at the head: it wins anyway

**Line 98**, before `for (const float far : { 300.0f, 3000.0f }) {`:

fGunPartKeepShare: the same piece of the body at any range. A head 60 above a torso, aimed up from the torso at 0.4, 0.5 and
0.6 of the way: with a fifth's share the head takes over at 0.6 only (0.444 is where it starts to), at 300 as at 3000 away.

**Line 104**, after `CHECK(PickPart(from, at(0.5f), pair, { true, true }, 1, 0, 0.2f) == 1);`: the middle: the torso kept

**Line 106**, after `CHECK(PickPart(from, at(0.6f), pair, { true, true }, 0, 0, 0.2f) == 0);`: and back down, the head kept at 0.5

**Line 110**, before `{`:

1.5 degrees at 3000 away (60 is 1.15 degrees there): the head never takes over short of it, the old keep's stickiness.

**Line 113**, after `CHECK(PickPart(from, ngvr::math::Normalized({ 0, 3000, 54 }), pair, { true, true }, 1, 1.5f, 0) == 1);`: 0.9 of the way: still the torso
