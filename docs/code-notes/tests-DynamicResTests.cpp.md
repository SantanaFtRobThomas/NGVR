# Comments from tests/DynamicResTests.cpp

Every comment taken out of `tests/DynamicResTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "DynamicResLogic.h"`:

DynamicResTests.cpp - [DLSS] bDynamic's controller: down when the GPU holds the frame, back up with headroom, a step down undone
when the frame isn't the GPU's, kept at the knee where the render thread takes over, hitches dropped, a hold ended by a heavier scene.

**Line 18**, before `float FrameMs(float a_gpu, float a_cpu) { const float need = std::max(a_gpu, a_cpu); return need <= kPeriod ? kPeriod : 2 * kPeriod; }`:

A headset paced at 90 Hz: a frame whose GPU work or CPU work runs past the period is shown a period later.

**Line 23**, before `Controller c;`:

GPU work: 4 ms that doesn't go with the pixels, 10 that does, at the whole target: 14 ms, late every frame at 1.0.

**Line 32**, before `std::printf("gpu-bound: ratio %.2f, late %d of the last 1000\n", c.ratio, late);`:

It settles where the GPU fits (4 + 10 r^2 <= 11.1: r <= 0.84), not at the floor.

**Line 40**, before `Controller c;`:

The render thread takes 13 ms whatever the ratio; the GPU's span 10.5 (it waits on the CPU). Steps down are tried and undone.

**Line 48**, before `std::printf("cpu-bound: ratio %.2f, at the whole target %d of the last 3000 frames\n", c.ratio, atWhole);`:

A try now and then, longer apart each time: at the whole target nearly always once the holds have grown.

**Line 55**, before `Controller c;`:

Started low with a light scene: back up to the whole target.

**Line 67**, before `Controller c;`:

Never under the floor, however late. A GPU too slow at any ratio, its frames shown a period late each, gains nothing there:
it goes back to the whole size.

**Line 79**, before `Controller d;`:

Frames that shorten all the way down: it keeps the floor, never under.

**Line 95**, before `float RigFrame(float a_gpu, float a_cpu) { return std::max({ kPeriod, a_cpu, a_gpu + 0.8f }); }`:

The paced rig as batch-1205 found it: the frame the longer of the render thread's 12 ms and the GPU's span plus 0.8, the span
5 ms that doesn't go with the pixels and 8.8 that does. Steps past where the render thread holds the frame buy nothing: it keeps
the ratio whose frames were shortest, not the whole size, and not the floor.

**Line 104**, after `const float gpu = 5.0f + 8.8f * c.ratio * c.ratio;`: 13.8 at the whole size: frames 14.6

**Line 116**, before `Controller c;`:

Held low as RigHeld, then the scene lightens: the GPU's span 3 + 4 r^2, the render thread still 12 ms, so frames stay late
whatever the ratio. Probes walk it back to the whole size.

**Line 128**, before `Controller c;`:

A load's frame of 600 ms in the first window, and one every 2000 frames: the windows with them are dropped, so the first
descent isn't measured from a 25 ms mean and kept after one step.

**Line 142**, before `Controller c;`:

Held at the rig's knee, then the GPU's work grows 20%, in a hold or not: it steps down within 5 s.

**Line 151**, before `void Noisy(char a_model, unsigned a_seed)`:

The rig with its noise: each frame jittered (sd 0.15 ms), each 2 s window of the scene drifting (sd 0.5%), and one frame in a
thousand 20 to 40 ms long. a: as batches 1205 to 1207 found it, the GPU's work 9.95 + 2.75 r^2 ms, its span never under 10.75,
the render thread 11.65, the frame the longer of that and the GPU's work plus 0.85: the knee at 0.56, and the floor no shorter.
b: RigHeld's, the knee at 0.84. Over 60000 frames it stays about the knee: not the floor for nothing, not long frames.

**Line 187**, before `Controller c;`:

Without the GPU's span no step is taken.

**Line 196**, before `void Ultra()`:

[DLSS] bDynamicUltra: a GPU too slow at the floor (half a side) goes on to UltraPerformance's third and stays there while the GPU is
heavy; a lighter scene brings it back up through the floor.

**Line 206**, after `const float gpu = 4.0f + 40.0f * c.ratio * c.ratio;`: 14 ms at the floor, 8.4 at a third

**Line 215**, before `for (int i = 0; i < 20000; ++i) {`:

Lighter: 2 + 12 r^2 fits at 0.87 a side. A step up to the floor to see, then the usual steps up.

**Line 222**, before `Controller d;`:

No rung under a floor already at a third or less, and none at 0.

**Line 227**, before `Controller e;`:

The render thread's frames: the ultra rung gains nothing, so it's undone as any step is.

**Line 243**, before `void UltraOnlyFromHalf()`:

No ultra rung under a floor above about half the eye (sMode=DLAA's whole size, a high fDynamicMin): a third would be a cliff from it,
and back up from a third to the whole eye a jump no span can be judged for.

**Line 255**, before `Controller h;`:

A floor a little over half (DLSS's least input rounds up a pixel: 1169 of 2337) keeps it.

**Line 262**, before `void LadderDearerAbove()`:

The rung above dearer at any ratio (the play test of 3 December: Default, M in Performance, made at the whole input, 15.3 ms at
0.70 as at 1.0; M's rung made at half 8.5 at 0.65): the descent ends in the lower rung, and the way back up is a try once a hold,
the holds doubling, not a crossing every judgement (it switched every 1.5 to 3 s). A lighter scene later: back in the top rung.

**Line 291**, before `void Ladder()`:

[DLSS] fDynamicModelBelow: a model under 0.667 that costs 4 ms more than the one above (M against K, lad1). K at 0.70 is late, M late
to the floor, the ultra rung fits. It goes on down to the ultra rung, not back and forth across 0.667 (lad1: every 15 s).

**Line 309**, before `int tries = 0;`:

At the ultra rung a frame in 15 late (over the late share), the GPU too heavy for the floor: no tries up (lad3 tried every hold).

**Line 319**, before `int lateLight = 0, switchesLight = 0;`:

Then lighter: K fits at 0.75 (2 + 6.75 ms), M at 0.5 (9 ms) but no higher (0.55: 9.6, over the step up's 85%). Out of the ultra
rung to M's floor, then up into K over M's extra, not stuck at M's 0.5 (the step up's estimate grows M's 4 ms with the pixels).

**Line 331**, before `Controller e;`:

Down to the ultra rung, then a load where K fits at 0.70 (4.2 + 5.9 ms) but M's least ratio doesn't (4.2 + 3 + 4 = 11.2, late):
straight from the ultra rung into K, not tries at M every hold (lad4: M at 0.50 16.3 ms, K at 0.70 13.5).

**Line 348**, before `Controller u;`:

A new ask live at the ultra rung (fRenderFraction 1 to 0.67): the ratio is a share of the ask, so the third moves with it.

**Line 362**, before `const bool wasUltra2 = u.AtUltra();`:

And back to 1 asked: the third again.

**Line 368**, before `const bool wasUltra3 = u.AtUltra();`:

sMode Quality to DLAA live at the ultra rung, the same share asked: DLAA's floor is the whole eye, so no ultra rung, and the whole.

**Line 375**, before `Controller v;`:

Away from it: a ratio under the new floor goes up to the floor, not down to the third (half the eye drawn: M's rung).

**Line 387**, before `Controller d;`:

Without the dearer model's rung the cheaper one goes to the floor (6 + 3 = 9 ms fits): no ultra rung needed.
