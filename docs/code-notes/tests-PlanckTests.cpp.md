# Comments from tests/PlanckTests.cpp

Every comment taken out of `tests/PlanckTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PlanckLogic.h"`:

PlanckTests.cpp - what NGVR took from PLANCK as code (PlanckLogic.h).

**Line 16**, after `{`: PLANCK's numbers: 0.45 across, 0.35 up and down, 0.9 a joint, 8 joints.

**Line 29**, after `{`: A yank is faster than the least, not at it.

**Line 38**, after `{`: A foot held 3 along its bone's x: on its animated place, nothing; the bone turned a quarter about z, the point swings to y.

**Line 48**, after `{`: Fallout 4's settings: 1Mass 20 (Fallout4.esm), damage 1, speed base 1, mult 0.0001, least 500.

**Line 49**, after `CHECK(Near(ThrownDamage(0.2f, 650, 20, 1, 0, 1, 0.0001f, 500), 0.01f * 1.065f));`: a bowling ball, fast

**Line 50**, after `CHECK(Near(ThrownDamage(10, 250, 20, 1, 0, 1, 0.0001f, 500), 0.5f * 0.525f));`: light and slow

**Line 51**, after `CHECK(Near(ThrownDamage(70, 249, 20, 1, 5, 1, 0.0001f, 500), 5 * (0.498f + 0.0249f)));`: a typewriter, slow

**Line 57**, after `{`: Aggression at PLANCK's settings, stepped at 0.1 s.

**Line 60**, after `{`: Held: somewhat miffed past 0.5 s with a bump at once, the next 2 s later; very miffed past 4.5; the alarm past 9.

**Line 83**, after `{`: Not while in furniture when somewhat miffed; very miffed, it bumps them out of it.

**Line 94**, after `{`: A knock-down from normal: 10 at once, past all three, so the alarm in the same step.

**Line 101**, after `{`: Shoves: 2.5 each, three very miffed, the fourth the alarm.

**Line 113**, after `{`: It goes back down only 10 s after the last, a second a second; 20 at most; nothing adds up when exempt.

**Line 132**, after `{`: Hostile already: nothing; once it isn't, back to normal from nothing.

**Line 146**, after `{`: Assaulted: forgiven 1600 units away, never at 0.

**Line 164**, after `{`: SolvePlanarYaw: a set turned 30 degrees counter-clockwise about the origin and moved (5, -3) is fitted back exactly.

**Line 172**, before `Vec moved[4];`:

Moved only: no turn, the move itself.

**Line 177**, before `Vec pulled[4]{ moved[0], moved[1], moved[2], { 200, 200, 0 } };`:

One point pulled far, its weight 0: as if it weren't there.

**Line 182**, before `CHECK(!SolvePlanarYaw(std::span<const Vec>(rest, 3), phys, w).fitted);`:

Sizes that differ, or no weight: not fitted.
