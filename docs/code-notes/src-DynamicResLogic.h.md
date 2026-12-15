# Comments from src/DynamicResLogic.h

Every comment taken out of `src/DynamicResLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

DynamicResLogic.h - [DLSS] bDynamic's controller, apart from the renderer: how much of each side of the eye's targets the world
draws next, so the GPU keeps to the headset's rate. Stereo.cpp gives it each frame's time and the GPU's span, and sets its ratio as
the renderer's own dynamic resolution; DLSS upscales the drawn corner to the whole eye.

Frames are added up in windows of iDynamicWindow, and a ratio is judged on two windows at it at least: one window's mean moves about
1% on the rig at a steady scene (batch-1207), as much as a step changes it. A ratio's frames are late when more than
fDynamicLateShare of them run past 1.05 periods. Then:
- A descent: late, the GPU's span over fDynamicDownShare of the period, no hold, and a step down due (the first try, or the one after
  a step up): one step down at a time while each makes the frames 0.5% shorter, or the GPU's span 1% shorter while still over that
  share (frames a headset shows a whole period late don't shorten until the GPU fits). Once the frames aren't late it stays. Else it
  ends at the highest ratio whose frames came within 1% of the shortest, if those are 2% shorter than where it began, else back
  there: under the knee where the render thread takes over, a smaller picture buys nothing.
- A step up to see: late, no hold, and a step up due (the try after a descent ended, or with no step down possible): one step up,
  kept if the frames are no more than 0.5% longer, and then another. So below the knee it climbs back to it.
- A try that ends without a step kept starts the hold, fDynamicHoldSeconds and twice as long each time in a row, up to 8 times;
  a ratio's frames 5% longer than the hold's first (a heavier scene) end it, with a step down next.
- Not late: one step up when the GPU's span, grown by the step's pixels, stays under fDynamicUpShare of the period.
- A window with a hitch in it (a frame over 4 periods: a load, a menu's first frame) is dropped.
- [DLSS] bDynamicUltra: a rung under the floor (UltraPerformance's third, t.ultra), the step after the floor in a descent. Up from it to
  the floor when not late and the GPU's span, grown by the side's ratio (not its square: the model and much else don't go with the
  pixels), fits under fDynamicUpShare: a step up to see, back down if late, the holds doubling as for any try.
- [DLSS] fDynamicModelBelow (t.modelBelow): under it another model runs, which may cost more than the share it saves (M against K:
  batch-1974's 13.7 ms frames went to 18.0). A descent's step into a lower rung (that model, or the ultra rung) starts the descent
  again from there, judged on its own frames, so it goes on down rather than back up into the cheaper model (it went 0.70 to 0.65 and
  back every 15 s, lad1). Back up into a higher rung by the steps up, or a step up to see. From that model's rung into the one above:
  what it adds, measured where the descent crossed down (its span less the cheaper one's grown by the square), is taken off the span,
  and when the rest grown by the side's ratio fits, a step up to see to the ratio it crossed from (the steps up alone grew the whole
  span with the pixels, the dearer model's part too, and stayed at its least ratio where the cheaper one fitted at 0.75). From the
  ultra rung straight to that ratio when the span measured there, grown as the ultra rung's has since the descent reached it, fits:
  the dearer model's least ratio can cost more than the cheaper one's above it (lad4: M at 0.50 16.3 ms, K at 0.70 13.5), so a load
  between them would otherwise stay at a third, trying the floor every hold.
- The rung above can cost more than this one's whole span, wherever its ratio: a DLSS made for a larger input costs about what it would
  at that input (the play test of 3 December: Default, M in Performance, at 0.70 of rung 0 15.3 ms of GPU, as at 1.0; M at 0.65 of
  rung 1 8.5 ms). When the descent left the rung above late, the way back into it is a step up to see once the hold is over (back if
  late, the hold doubling), the hold starting where the descent ended in this rung; not the plain steps up, which crossed back every
  judgement (a rung switch, and DLSS's history started again, every 1.5 to 3 s).

**Line 45**, after `float floor = 0.5f;`: the least share of a side drawn

**Line 47**, after `float lateShare = 0.05f;`: a ratio's share of late frames past which it's late

**Line 48**, after `float downShare = 0.9f;`: the GPU's span over the period past which a descent may start

**Line 49**, after `float upShare = 0.85f;`: the GPU's span expected at the step up, over the period, under which it steps up when not late

**Line 50**, after `int   window = 45;`: frames

**Line 51**, after `int   holdFrames = 450;`: no try for this many frames after one ends with nothing kept, doubling

**Line 52**, after `float ultra = 0;`: a rung under the floor, as a ratio ([DLSS] bDynamicUltra); 0 = none

**Line 53**, after `float modelBelow = 0;`: under this ratio another model runs ([DLSS] fDynamicModelBelow); 0 = none

**Line 60**, after `static constexpr int kJudge = 2;`: windows at a ratio before it's judged

**Line 65**, before `int n = 0, late = 0, gpuN = 0;`:

The window being added up.

**Line 69**, before `int baseN = 0, baseFrames = 0, baseLate = 0;`:

The windows at this ratio since it was set.

**Line 72**, before `bool descending = false;`:

A descent: where it began, the last ratio's frames and span, and the highest ratio within 1% of the shortest frames.

**Line 76**, before `bool probing = false;`:

A step up to see: the ratio before it and its frames.

**Line 80**, after `bool downNext = true;`: which try comes next while late

**Line 81**, after `bool crossed = false;`: a descent's last step went into a lower rung

**Line 82**, before `float crossFrom = 0;`:

Where a descent last went from the top rung into t.modelBelow's: the ratio it came from and the span there, what that model added
to the span (-1 unknown; measured at the next judgement, costNext), and the span when a descent last reached the ultra rung.

**Line 88**, after `double holdMean = 0;`: the frames when the hold began

**Line 89**, after `int ended = 0;`: tries ended in a row with nothing kept, for the hold's doubling

**Line 90**, before `double windowMean = 0, windowGpu = -1;`:

The last judgement, for the log.

**Line 95**, before `bool HasUltra() const { return t.ultra > 0 && t.ultra < Lo() - 1e-4f && Lo() <= t.ultra * 1.52f; }`:

Only right under a floor at about half the eye (Quality, Balanced or Performance at their least: a third is two thirds of its side);
from a higher floor (DLAA's whole size, a high fDynamicMin) a third is a cliff, and the way back a jump no span can be judged for.
1.52: DLSS's least input rounds up a pixel (1169 of 2337).

**Line 103**, before `int Rung(float a_ratio) const`:

0 the top model, 1 the one under t.modelBelow, 2 the ultra rung.

**Line 118**, before `void Fit()`:

Once a frame after the tuning's set: the ratio inside it. At the ultra rung its third, a share of what's asked, so a new ask
([DLSS] sMode or fRenderFraction live) moves it (1 to 0.67 asked left a third of the old ask: 0.22 of the eye drawn, DLSS told a
third); else within the floor and the whole.

**Line 123**, after `if (AtUltra() && ratio < (t.ultra + Lo()) * 0.5f) {`: nearer the third than the floor: the ultra rung

**Line 129**, before `void NewAsk(bool a_atUltra)`:

A new ask, the tuning already set for it; a_atUltra: at the ultra rung on the last one's. Where the ladder crossed is in ratios
of the old ask, so forgotten, and a descent or a step up to see ends. The ultra rung stays the ultra rung, its new third (or
the floor if the new ask has none); any other ratio under the new floor goes to it.

**Line 141**, before `Step Add(float a_frameMs, float a_gpuMs, float a_periodMs)`:

One frame: its time frame to frame, the GPU's span for a recent frame (below 0: none came back this frame) and the headset's
period, all in ms. What happened, at a judgement; kNone between.

**Line 186**, after `if (descending && std::exchange(crossed, false)) {`: into a lower rung: the descent starts again from here

**Line 187**, after `if (std::exchange(costNext, false) && Rung() == 1) {`: what the dearer model adds: its span less the cheaper one's, by the square

**Line 214**, after `if (!isLate) { descending = false; ended = 0; ResetBase(); return Step::kNone; }`: the steps took the late frames away

**Line 237**, before `const bool canDown = gpuHeavy && CanDown(),`:

Out of the ultra rung only when the GPU's span, grown by the side's ratio, fits the period: from the floor it's a jump,
and a third's frames a little late (5 of 90, lad3) would try it every hold, each a second and a half of the floor's.

**Line 258**, before `const bool top = modelCost >= 0 && crossGpu >= 0 && ultraGpu > 0 && crossFrom > Lo() + 1e-4f &&`:

Straight into the top rung where the descent left it, when its span there, grown as this rung's has since, fits.

**Line 261**, after `if (top || gpu * (Lo() / ratio) < t.upShare * a_periodMs) {`: the side's ratio, not its square: see the top

**Line 272**, after `if (Rung(next) < Rung() && AboveLate(next, a_periodMs)) {`: into a rung the descent left late: a step up to see

**Line 281**, before `if (Rung() == 1 && hold == 0 && modelCost >= 0 && crossFrom > ratio + 1e-4f &&`:

In t.modelBelow's rung: up into the cheaper model as a step up to see, when the span without what this one adds fits there.

**Line 296**, before `bool AboveLate(float a_ratio, float a_periodMs) const`:

The top rung's span where a descent last left it for t.modelBelow's, at a_ratio, over the step up's share: it was late there.

**Line 303**, before `void StepDown(double a_gpu)`:

A descent's step, noting a crossing into a lower rung, and where it left the top one for t.modelBelow's.

**Line 312**, before `void ResetBase() { SetRatio(ratio); }`:

Judged and nothing changed: the next judgement on fresh windows, so a scene that changes is seen within two.
