# Comments from tests/PredictTests.cpp

Every comment taken out of `tests/PredictTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PredictLogic.h"`:

PredictTests.cpp - PredictLogic.h.

**Line 16**, before `Horizon h;`:

A runtime that predicts 25 ms ahead: the waited place is the place now plus the velocity times 25 ms, whatever the velocity.

**Line 19**, after `CHECK(Near(h.Seconds(0.02, 0.01), 0.02));`: nothing learned yet: the fallback

**Line 28**, before `const float still[3]{ 0, 0, 0 }, noise[3]{ 0.003f, -0.002f, 0.001f };`:

A device held still adds nothing, however far its noise puts it.

**Line 33**, before `Horizon none;`:

No prediction at all: the waited place is the place now, so the horizon learned is 0.

**Line 37**, before `Horizon wild;`:

Kept to 0..100 ms.

**Line 42**, before `for (int i = 0; i < 2000; ++i) {`:

Decay forgets: after many frames of a 10 ms runtime, the 25 ms frames hardly count.

**Line 49**, before `for (int i = 0; i < 3000; ++i) { h.Decay(0.995); h.Add(noise, still); }`:

Then held still long enough for the fit to fade below trust: the learned 10 ms is kept, not the fallback.

**Line 55**, before `Lead lead;`:

The lead starts at its first sample and follows by the weight.

**Line 62**, before `const float a[3]{ 0, 1.6f, 0 }, b[3]{ 0.003f, 1.6f, 0.004f };`:

Distances and angles.

**Line 77**, before `{`:

Log and Exp undo each other, and Exp of a quarter turn about y is the yaw above.

**Line 88**, before `{`:

OwnHead: a head turning at a steady 300 degrees a second about a tilted axis, its samples every 7 ms, looked at three times a
13.9 ms frame (so each sample is seen up to a look late). Told 6 ms ahead of a look, at gain 1 it lands on the true head within
a little of the looks' lateness; at gain 0.75 it goes three quarters of the way.

**Line 107**, after `headAt(std::floor(t / sample) * sample, r);`: the newest sample the runtime has

**Line 124**, before `{`:

A head held still is told nowhere; one seen once has no rate.

**Line 133**, after `for (int i = 1; i < 10; ++i) CHECK(!held.Add(i * 0.0046, r));`: the same matrix again isn't a new sample
