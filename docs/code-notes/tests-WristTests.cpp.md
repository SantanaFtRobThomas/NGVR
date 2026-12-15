# Comments from tests/WristTests.cpp

Every comment taken out of `tests/WristTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "WristLogic.h"`:

WristTests.cpp - the elbow turned round the line from the shoulder to the hand, for a wrist that can be made.

**Line 14**, before `Vec3 ElbowToward(const Vec3& a_shoulder, const Vec3& a_hand, float a_upper, float a_fore, const Vec3& a_pole)`:

An elbow for bones a_upper and a_fore, bent towards a_pole.

**Line 26**, before `Mat3 RestHand(const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand)`:

The forearm's rest frame for this elbow, as WristAt builds it, a quarter turn round for the right arm: a hand there is unbent and unrolled.

**Line 39**, after `const Vec3 shoulder{ 0, 0, 0 }, hand{ 4, 26, -8 };`: right arm, forward and a little down: z up, y forward, x right

**Line 40**, after `const Vec3 outward = ElbowToward(shoulder, hand, 18, 18.5f, { 1, -0.3f, -0.2f });`: the elbow out to the side, as wb6 had it

**Line 43**, after `{`: A hand at rest on this forearm: nothing to mend, so no turn.

**Line 49**, after `{`: The turn keeps both bones and the hand where they are.

**Line 54**, after `{`: The hand pointing up and forward, as a gun held up: bent far from a forearm that comes in from the side. Turned, the elbow goes

**Line 55**, before `const Vec3 x = math::Normalized({ 0, 0.5f, 1 });`:

under the hand and the bend comes down to what a wrist does.

**Line 57**, after `const Vec3 y = math::Normalized(math::Cross({ 1, 0, 0 }, x));`: its side

**Line 69**, after `CHECK(elbow.z < outward.z);`: lower

**Line 71**, after `{`: Rolled half round from the forearm's rest, not bent: the turn takes most of the roll away.

**Line 81**, after `{`: Last frame's turn holds it where two answers cost about the same, and the steps go the short way round.

**Line 86**, after `{`: [Hands] fTwoHandWrist*MostDegrees: the hand's bend in its own axes, palm -y, and the least turn back within the limits.

**Line 88**, after `const Vec3 bentBack{ std::cos(d), -std::sin(d), 0 };`: the forearm's way in the hand's axes for a hand bent back 30

**Line 90**, after `CHECK(Near(BentOf(Vec3{ std::cos(d), std::sin(d), 0 }).back, -30, 1e-2f));`: bent in, towards the palm

**Line 93**, after `CHECK(!LimitTurn(bentBack, Limit{ 40, 60, 25 }, turn, &was) && Near(was.back, 30, 1e-2f));`: within: no turn

**Line 95**, after `const Bent now = BentOf(math::Mul(turn, bentBack));`: the turn in the hand's axes takes the forearm's way to the limit

**Line 97**, before `const Mat3 handAxes = math::FromColumns(Vec3{ 0, 1, 0 }, Vec3{ -1, 0, 0 }, Vec3{ 0, 0, 1 });`:

The hand's axes after: its old times the turn's transpose, so the forearm in them is the limited way.

**Line 99**, after `const Vec3 forearm = math::Mul(handAxes, bentBack);`: the world's forearm way for that hand

**Line 102**, after `const Vec3 sideAndIn = math::Normalized(Vec3{ 1, 0.9f, -0.7f });`: in 42 and to the side 35

**Line 105**, after `CHECK(Near(both.back, BentOf(sideAndIn).back, 1e-1f) && Near(both.side, 25, 1e-1f));`: only the side past its limit is moved

**Line 107**, after `{`: fElbowInMostDegrees: run elf2's left hand on a forend, palm in, pointing ahead and a little down, 34 units out. Its wrist is

**Line 108**, before `const Vec3 sh{ 0, 0, 0 }, handL{ 8.1f, 29.7f, 13.3f }, forward{ 0, 1, 0 }, right{ 1, 0, 0 };`:

eased most with the elbow pointing in at the chest, which is where the turn put it with no body given; with the body's axes it
stays within fElbowInMostDegrees (30) in of hanging under the line, a little past it at most (the limit costs, it isn't a wall).

**Line 115**, after `const Vec3 inward = ElbowToward(sh, handL, 18, 18.5f, { 1, 0, -0.15f });`: the elbow at the chest, as elf2 drew it

**Line 128**, before `const Vec3 under = ElbowToward(sh, handL, 18, 18.5f, { 0.2f, 0, -1 });`:

The same arm with a palm-up hand: the elbow hangs under it, within the limits, which cost nothing there.

**Line 132**, before `const Vec3 raised = ElbowToward(sh, handL, 18, 18.5f, { -1, 0, 0.3f });   // the left elbow out and a little up`:

Out and up 30 degrees past straight out (the trigger arm's raised elbow) is within them too; straight up isn't.

**Line 133**, after `const Vec3 raised = ElbowToward(sh, handL, 18, 18.5f, { -1, 0, 0.3f });`: the left elbow out and a little up

**Line 140**, before `const Vec3 behind{ 10, -15, 30 };`:

A hand behind the head has no limit: the line points back.
