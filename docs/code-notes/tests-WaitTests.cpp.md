# Comments from tests/WaitTests.cpp

Every comment taken out of `tests/WaitTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "WaitLogic.h"`:

WaitTests.cpp - [VR] bWaitWhenLate's governor: on where the frames run late with the wait at the world's render, off where they
hold, probes spaced out while they keep failing (or hold only for their first second), a load bringing the next probe forward, a
hitch or a noisy hold not turning it on, a hitch not undoing the probes' spacing.

**Line 21**, before `void Play(Governor& a_g, Run& a_r, float a_seconds, float a_off, float a_on, std::mt19937& a_rng, float a_noise = 0.05f, int a_hitchEvery = 0,`:

a_off / a_on: the place's frame with the wait at the world's render / at the G-buffer (at least the period); a_noise: spread.
a_offHolds: frames after each switch off that hold the period anyway; a_hitchEvery: a long frame (a_hitch periods) every so many.

**Line 48**, before `std::mt19937 rng(1);`:

Diamond City: 14.33 ms with the wait at the world's render, the period with it at the G-buffer.

**Line 62**, before `std::mt19937 rng(2);`:

Sanctuary: the period either way; noise and a long frame every 4 s don't turn it on.

**Line 73**, before `std::mt19937 rng(3);`:

Frames 0.4% over the period with a wide spread: under the 1% that's late, kept off nearly always.

**Line 87**, before `Play(g, r, 90.0f, 14.33f, kPeriod, rng);`:

Heavy for 90 s: the probes are 40 s apart by then.

**Line 90**, before `g.NewPlace();`:

A load, then a light place: off again within the first probe's 5 s and its windows.

**Line 98**, before `Run heavy;`:

Heavy again with no load (a menu, a crowd): on within about two windows.

**Line 108**, before `std::mt19937 rng(6);`:

Diamond City after a load (hgT1): a probe's first 60 frames hold the period, then 14.36 ms. The probes still space out.

**Line 120**, before `std::mt19937 rng(7);`:

Diamond City with a 60 ms hitch every 10 s (hgD1 had two in a minute): they drop a window, not the probes' spacing.

**Line 132**, before `std::mt19937 rng(5);`:

90 Hz: the period is the headset's; the rule's the same.
