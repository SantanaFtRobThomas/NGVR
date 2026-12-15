# Comments from src/PredictLogic.h

Every comment taken out of `src/PredictLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

PredictLogic.h - [VR] bWaitAtGBuffer: how far ahead to ask the runtime for the poses a frame will be shown at, when they're
taken before the frame's wait, and how far they turned out from the wait's. Pure logic, unit tested (tests/PredictTests.cpp).

**Line 9**, before `struct Horizon`:

The runtime's own horizon at its wait's return: how far ahead the wait's poses are predicted. Learned from the waits, each
device's waited place against its place now (no horizon) along its velocity: a least-squares fit of the offset onto the
velocity over recent frames, so frames held still add nothing. Once learned it's kept through stillness, so the first turn
after a still spell doesn't start on the fallback and step to the learned value part way.

**Line 16**, after `double kept = -1;`: the last trusted fit; below 0 until there's been one

**Line 17**, before `void Decay(double a_keep) { num *= a_keep; den *= a_keep; }`:

Once a frame, before its devices are added: older frames count for less.

**Line 19**, before `void Add(const float a_offset[3], const float a_velocity[3])`:

a_offset: the waited place less the place now (metres); a_velocity: the device's velocity now (metres a second).

**Line 27**, before `bool   Known(double a_minDen) const { return den >= a_minDen; }`:

a_minDen: how much movement (squared speed summed over the kept frames) before the fit is trusted.

**Line 37**, before `struct Lead`:

The gap from the prediction to its wait's return, steadied over frames.

**Line 49**, before `inline float DistanceMm(const float a_a[3], const float a_b[3])`:

How far apart two poses are: the places in millimetres, the rotations (3x3, either order) in degrees.

**Line 57**, after `float trace = 0;`: of a * b's transpose

**Line 63**, before `inline void Log(const float a_r[3][3], float a_out[3])`:

Rotations as 3x3 (rows, as OpenVR's matrices: columns the device's axes in tracking space) and rotation vectors (axis times
angle, radians). Log and Exp are Rodrigues' both ways.

**Line 94**, before `struct OwnHead`:

[VR] bOwnHeadPrediction: the head's rotation told ahead from its own past samples, for a runtime that gives the headset no
velocity (ALVR), so its prediction does nothing and a frame drawn from poses taken before its wait shows the head as it was.
The samples are the head's poses with no horizon, each kept the first time it's seen (the runtime's samples arrive every 7 ms
or so, and NGVR looks three times a frame, so a sample's time is only as fine as the looks: the gaps are snapped to whole
sample periods). The turn rate is a least-squares fit through the newest sample over the last a_window seconds; the newest is
turned on by that rate times a_gain over its age plus a_ahead. On the user's logged turns of 24 November (headposes.py): the
drawn head against the wait's 0.60 degrees on average to 0.27 (95%: 2.72 to 1.07).

**Line 107**, after `double period = 0;`: the gap between samples, steadied; 0 until two are seen

**Line 109**, before `bool Add(double a_seconds, const float a_r[3][3])`:

a_seconds: when it was looked at (a steady clock); a_r the head's rotation then. True when it's a new sample.

**Line 127**, before `bool Rate(double a_window, float a_out[3]) const`:

The turn rate (tracking space, radians a second) over the last a_window seconds; false without two samples in it.

**Line 134**, after `float back[3][3];`: the newest's transpose

**Line 154**, before `bool Predict(double a_now, double a_ahead, float a_gain, double a_window, float a_out[3][3]) const`:

The head at a_now + a_ahead: the newest sample turned on at the fitted rate times a_gain. False (a_out untouched) without a rate.

**Line 168**, before `struct Spread`:

A mean and a most, over a log's frames.
