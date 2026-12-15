# Comments from tests/StabTests.cpp

Every comment taken out of `tests/StabTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "StabLogic.h"`:

StabTests.cpp - [Melee] bStab's sums: a thrust told from a slash, and a blade held where it went in.

**Line 20**, before `const m::Vec3 hilt{ 0, 0, 0 }, tip{ 0, 30, 0 };`:

A blade along +y: the tip moving along it is a thrust, across it a slash, and the cone's edge decides between.

**Line 27**, after `CHECK(!IsThrust({ 0, 40, 0 }, hilt, tip, 35));`: pulled back

**Line 28**, after `CHECK(!IsThrust(tip, hilt, tip, 35));`: no move

**Line 29**, before `CHECK(Near(ThrustDegrees(m::Sub(tip, { std::sin(d20), std::cos(d20), 0 }), hilt, tip), 20, 0.01f));`:

bLogThrusts: the same tests as angles.

**Line 34**, before `const m::Vec3 longTip{ 0, 139, 0 }, wasHilt{ 0, -2, 0 };`:

bStabByHilt: a 137-unit blade (the Super Mutant Shishkebab) pushed 2 units along its way while the wrist turns it 1.5 degrees
down: the tip goes 3.6 down and 2 along, 61 degrees off, not a thrust; the hilt went straight along it, which is one.

**Line 41**, after `CHECK(!IsThrust({ 0, 2, 0 }, { 0, 0, 0 }, longTip, 35, true));`: the hilt pulled back

**Line 42**, after `CHECK(!IsThrust({ 3, 0, 0 }, { 0, 0, 0 }, longTip, 35, true));`: the hilt across

**Line 44**, before `CHECK(Near(TurnShare(wasHilt, wasTip, { 0, 0, 0 }, { 0, 137, 0 }, 30), 137 * std::sin(turn) * 30 / 137 / 2, 0.01f));`:

fStabHiltConeDegrees, fStabHiltMostTurn: that same push is a push. Its tip turned 3.6 units about the hilt for the hilt's 2, taken
as at 30 units along the 137: 0.39 of the hilt's move.

**Line 48**, before `const float d56 = 56 * 3.14159265f / 180;`:

A knife (19 units) pushed straight ahead with its blade tipped 56 degrees down from that way (tlh0, the -25 Calibrate pitch): the
whole blade moved, no turn. Not the tip's thrust at 35 degrees; a push at 75.

**Line 55**, after `CHECK(!IsPush(m::Sub({ 0, 0, 0 }, push), m::Sub(knifeTip, push), { 0, 0, 0 }, knifeTip, 50, 1, 30));`: a narrower cone

**Line 56**, before `const float d13 = 13 * 3.14159265f / 180;`:

The Chinese Greatsword's slash at 19:47:55.776 (6 December): a 140-unit blade, the hilt 1.15 m/s 13 degrees off it, the tip
8.8 m/s across. Per frame at 90 a second: the hilt 0.89 units along, the tip 6.8 across. The hilt alone was a thrust (it stuck in);
with the turn it's a slash.

**Line 66**, before `CHECK(!IsPush({ 0, 2, 0 }, { 0, 139, 0 }, { 0, 0, 0 }, { 0, 137, 0 }, 75, 1, 30));`:

The hilt pommel first, however little it turns: no push.

**Line 68**, after `CHECK(TurnShare({ 0, 0, 0 }, { 0, 137, 0 }, { 0, 0, 0 }, { 0, 137, 0 }, 30) < 0);`: the hilt still

**Line 71**, before `Pin Stuck() { return PinAt(At(0, 0, 0), At(0, 25, 0), { 0, 25, 0 }, { 0, 0, 0 }, { 0, 30, 0 }, 0.5f); }`:

A 30-unit blade, hilt at the weapon's origin, going 5 in at a node 25 along.

**Line 78**, before `CHECK(Near(PinAt(At(0, 0, 0), At(0, 25, 0), { 0, 40, 0 }, { 0, 0, 0 }, { 0, 30, 0 }, 0.5f).depth, 0));`:

A contact past the tip is no depth; the depth never passes the most.

**Line 86**, before `const Held h = HeldAt(p, At(10, 25, 0), At(0, 5, 0));`:

The node moved 10 east and the hand pushed 5 further in: the blade goes with the node, 5 deeper, and the hand is 10 off it.

**Line 90**, before `const Held deep = HeldAt(p, At(0, 25, 0), At(0, 50, 0));`:

Pushed far: no deeper than the most.

**Line 93**, before `const Held pulled = HeldAt(p, At(0, 25, 0), At(0, -10, 0));`:

Pulled back past where it went in: out.

**Line 96**, before `const Held still = HeldAt(p, At(0, 25, 0), At(0, 0, 0));`:

The hand still: it stays as it went in.

**Line 103**, before `Pin p = Stuck();`:

fStabPullUnits 8: pushed 5 further in, the blade holds at 10 when the hand comes back to where it went in (5 back off it),
and only comes out with the hand 8 back from it.

**Line 116**, before `const Held none = HeldAt(p, At(0, 25, 0), At(0, -3.5f, 0));`:

Without the slack the blade goes back with the hand, and out only past where it went in.

**Line 119**, before `CHECK(Out(HeldAt(p, At(0, 25, 0), At(30, 5, 0), 8), 25, 8));`:

A sideways pull still breaks it at a_break.

**Line 125**, before `const Pin p = Stuck();`:

The node turned a quarter round z (its +y now the world's -x): the blade turns with it about the node.

**Line 129**, after `const Xform hand = ngvr::hands::Compose(node, p.onNode);`: a hand holding the blade as it's turned

**Line 132**, before `CHECK(Out(HeldAt(p, node, At(25, 25, 0)), 25));`:

The hand not turned with it, its blade pointing north: its tip is 30 back along the stuck blade's way (west), so it's out.
