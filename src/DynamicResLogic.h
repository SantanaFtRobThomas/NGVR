#pragma once
// DynamicResLogic.h - [DLSS] bDynamic's controller, apart from the renderer: how much of each side of the eye's targets the world
// draws next, so the GPU keeps to the headset's rate. Stereo.cpp gives it each frame's time and the GPU's span, and sets its ratio as
// the renderer's own dynamic resolution; DLSS upscales the drawn corner to the whole eye.
//
// Frames are added up in windows of iDynamicWindow, and a ratio is judged on two windows at it at least: one window's mean moves about
// 1% on the rig at a steady scene (batch-1207), as much as a step changes it. A ratio's frames are late when more than
// fDynamicLateShare of them run past 1.05 periods. Then:
// - A descent: late, the GPU's span over fDynamicDownShare of the period, no hold, and a step down due (the first try, or the one after
//   a step up): one step down at a time while each makes the frames 0.5% shorter, or the GPU's span 1% shorter while still over that
//   share (frames a headset shows a whole period late don't shorten until the GPU fits). Once the frames aren't late it stays. Else it
//   ends at the highest ratio whose frames came within 1% of the shortest, if those are 2% shorter than where it began, else back
//   there: under the knee where the render thread takes over, a smaller picture buys nothing.
// - A step up to see: late, no hold, and a step up due (the try after a descent ended, or with no step down possible): one step up,
//   kept if the frames are no more than 0.5% longer, and then another. So below the knee it climbs back to it.
// - A try that ends without a step kept starts the hold, fDynamicHoldSeconds and twice as long each time in a row, up to 8 times;
//   a ratio's frames 5% longer than the hold's first (a heavier scene) end it, with a step down next.
// - Not late: one step up when the GPU's span, grown by the step's pixels, stays under fDynamicUpShare of the period.
// - A window with a hitch in it (a frame over 4 periods: a load, a menu's first frame) is dropped.
// - [DLSS] bDynamicUltra: a rung under the floor (UltraPerformance's third, t.ultra), the step after the floor in a descent. Up from it to
//   the floor when not late and the GPU's span, grown by the side's ratio (not its square: the model and much else don't go with the
//   pixels), fits under fDynamicUpShare: a step up to see, back down if late, the holds doubling as for any try.
// - [DLSS] fDynamicModelBelow (t.modelBelow): under it another model runs, which may cost more than the share it saves (M against K:
//   batch-1974's 13.7 ms frames went to 18.0). A descent's step into a lower rung (that model, or the ultra rung) starts the descent
//   again from there, judged on its own frames, so it goes on down rather than back up into the cheaper model (it went 0.70 to 0.65 and
//   back every 15 s, lad1). Back up into a higher rung by the steps up, or a step up to see. From that model's rung into the one above:
//   what it adds, measured where the descent crossed down (its span less the cheaper one's grown by the square), is taken off the span,
//   and when the rest grown by the side's ratio fits, a step up to see to the ratio it crossed from (the steps up alone grew the whole
//   span with the pixels, the dearer model's part too, and stayed at its least ratio where the cheaper one fitted at 0.75). From the
//   ultra rung straight to that ratio when the span measured there, grown as the ultra rung's has since the descent reached it, fits:
//   the dearer model's least ratio can cost more than the cheaper one's above it (lad4: M at 0.50 16.3 ms, K at 0.70 13.5), so a load
//   between them would otherwise stay at a third, trying the floor every hold.
// - The rung above can cost more than this one's whole span, wherever its ratio: a DLSS made for a larger input costs about what it would
//   at that input (the play test of 3 December: Default, M in Performance, at 0.70 of rung 0 15.3 ms of GPU, as at 1.0; M at 0.65 of
//   rung 1 8.5 ms). When the descent left the rung above late, the way back into it is a step up to see once the hold is over (back if
//   late, the hold doubling), the hold starting where the descent ended in this rung; not the plain steps up, which crossed back every
//   judgement (a rung switch, and DLSS's history started again, every 1.5 to 3 s).
#include <algorithm>
#include <utility>

namespace ngvr::dynres
{
    struct Tuning
    {
        float floor = 0.5f;       // the least share of a side drawn
        float step = 0.05f;
        float lateShare = 0.05f;  // a ratio's share of late frames past which it's late
        float downShare = 0.9f;   // the GPU's span over the period past which a descent may start
        float upShare = 0.85f;    // the GPU's span expected at the step up, over the period, under which it steps up when not late
        int   window = 45;        // frames
        int   holdFrames = 450;   // no try for this many frames after one ends with nothing kept, doubling
        float ultra = 0;          // a rung under the floor, as a ratio ([DLSS] bDynamicUltra); 0 = none
        float modelBelow = 0;     // under this ratio another model runs ([DLSS] fDynamicModelBelow); 0 = none
    };

    enum class Step { kNone, kDown, kUp, kKept, kUndone, kProbe, kProbeBack };

    struct Controller
    {
        static constexpr int kJudge = 2;   // windows at a ratio before it's judged

        Tuning t;
        float ratio = 1.0f;

        // The window being added up.
        int n = 0, late = 0, gpuN = 0;
        double frameSum = 0, gpuSum = 0;
        bool hitch = false;
        // The windows at this ratio since it was set.
        int baseN = 0, baseFrames = 0, baseLate = 0;
        double baseSum = 0, baseGpu = 0;
        // A descent: where it began, the last ratio's frames and span, and the highest ratio within 1% of the shortest frames.
        bool descending = false;
        float start = 1.0f, best = 1.0f;
        double startMean = 0, lastMean = 0, lastGpu = 0, bestMean = 0;
        // A step up to see: the ratio before it and its frames.
        bool probing = false;
        float probeFrom = 1.0f;
        double probeMean = 0;
        bool downNext = true;   // which try comes next while late
        bool crossed = false;   // a descent's last step went into a lower rung
        // Where a descent last went from the top rung into t.modelBelow's: the ratio it came from and the span there, what that model added
        // to the span (-1 unknown; measured at the next judgement, costNext), and the span when a descent last reached the ultra rung.
        float crossFrom = 0;
        double crossGpu = -1, modelCost = -1, ultraGpu = -1;
        bool costNext = false;
        int hold = 0;
        double holdMean = 0;    // the frames when the hold began
        int ended = 0;          // tries ended in a row with nothing kept, for the hold's doubling
        // The last judgement, for the log.
        double windowMean = 0, windowGpu = -1;
        int windowLate = 0, windowFrames = 0;

        float Lo() const { return std::clamp(t.floor, 0.05f, 1.0f); }
        // Only right under a floor at about half the eye (Quality, Balanced or Performance at their least: a third is two thirds of its side);
        // from a higher floor (DLAA's whole size, a high fDynamicMin) a third is a cliff, and the way back a jump no span can be judged for.
        // 1.52: DLSS's least input rounds up a pixel (1169 of 2337).
        bool HasUltra() const { return t.ultra > 0 && t.ultra < Lo() - 1e-4f && Lo() <= t.ultra * 1.52f; }
        bool AtUltra() const { return HasUltra() && ratio < Lo() - 1e-4f; }
        bool CanDown() const { return ratio > Lo() + 1e-4f || (HasUltra() && ratio > t.ultra + 1e-4f); }
        float NextDown() const { return ratio > Lo() + 1e-4f ? std::max(Lo(), ratio - t.step) : t.ultra; }
        float NextUp() const { return AtUltra() ? Lo() : std::min(1.0f, ratio + t.step); }
        // 0 the top model, 1 the one under t.modelBelow, 2 the ultra rung.
        int Rung(float a_ratio) const
        {
            if (HasUltra() && a_ratio < Lo() - 1e-4f) return 2;
            return t.modelBelow > 0 && a_ratio < t.modelBelow - 1e-4f ? 1 : 0;
        }
        int Rung() const { return Rung(ratio); }

        void SetRatio(float a_ratio)
        {
            ratio = a_ratio;
            baseN = baseFrames = baseLate = 0;
            baseSum = baseGpu = 0;
        }

        // Once a frame after the tuning's set: the ratio inside it. At the ultra rung its third, a share of what's asked, so a new ask
        // ([DLSS] sMode or fRenderFraction live) moves it (1 to 0.67 asked left a third of the old ask: 0.22 of the eye drawn, DLSS told a
        // third); else within the floor and the whole.
        void Fit()
        {
            if (AtUltra() && ratio < (t.ultra + Lo()) * 0.5f) {   // nearer the third than the floor: the ultra rung
                if (ratio < t.ultra - 1e-4f || ratio > t.ultra + 1e-4f) SetRatio(t.ultra);
                return;
            }
            if (const float r = std::clamp(ratio, std::min(Lo(), 1.0f), 1.0f); r != ratio) SetRatio(r);
        }
        // A new ask, the tuning already set for it; a_atUltra: at the ultra rung on the last one's. Where the ladder crossed is in ratios
        // of the old ask, so forgotten, and a descent or a step up to see ends. The ultra rung stays the ultra rung, its new third (or
        // the floor if the new ask has none); any other ratio under the new floor goes to it.
        void NewAsk(bool a_atUltra)
        {
            crossFrom = 0;
            crossGpu = modelCost = ultraGpu = -1;
            costNext = crossed = descending = probing = false;
            if (a_atUltra) SetRatio(HasUltra() ? t.ultra : Lo());
            else SetRatio(std::clamp(ratio, std::min(Lo(), 1.0f), 1.0f));
        }

        // One frame: its time frame to frame, the GPU's span for a recent frame (below 0: none came back this frame) and the headset's
        // period, all in ms. What happened, at a judgement; kNone between.
        Step Add(float a_frameMs, float a_gpuMs, float a_periodMs)
        {
            if (hold > 0) --hold;
            ++n;
            frameSum += a_frameMs;
            if (a_frameMs > a_periodMs * 4.0f) hitch = true;
            if (a_frameMs > a_periodMs * 1.05f) ++late;
            if (a_gpuMs >= 0) { gpuSum += a_gpuMs; ++gpuN; }
            if (n < std::max(1, t.window)) return Step::kNone;
            const bool dropped = std::exchange(hitch, false) || gpuN == 0;
            if (!dropped) {
                ++baseN;
                baseFrames += n;
                baseLate += late;
                baseSum += frameSum;
                baseGpu += gpuSum / gpuN;
            }
            n = 0; late = 0; gpuN = 0; frameSum = 0; gpuSum = 0;
            if (dropped || baseN < kJudge) return Step::kNone;

            const double mean = baseSum / baseFrames;
            const double gpu = baseGpu / baseN;
            windowMean = mean; windowGpu = gpu; windowLate = baseLate; windowFrames = baseFrames;
            const bool isLate = baseLate > t.lateShare * baseFrames;
            const bool gpuHeavy = gpu > t.downShare * a_periodMs;
            auto holdNow = [&](double a_mean) { hold = t.holdFrames << std::min(ended, 3); holdMean = a_mean; ++ended; };
            if (hold > 0 && mean > holdMean * 1.05) { hold = 0; ended = 0; downNext = true; }

            if (probing) {
                if (isLate && mean > probeMean * 1.005) {
                    probing = false;
                    downNext = true;
                    holdNow(probeMean);
                    SetRatio(probeFrom);
                    return Step::kProbeBack;
                }
                ended = 0;
                if (!isLate || ratio >= 1.0f - 1e-4f) { probing = false; ResetBase(); return Step::kNone; }
                probeFrom = ratio;
                probeMean = mean;
                SetRatio(NextUp());
                return Step::kProbe;
            }
            if (descending && std::exchange(crossed, false)) {   // into a lower rung: the descent starts again from here
                if (std::exchange(costNext, false) && Rung() == 1) {   // what the dearer model adds: its span less the cheaper one's, by the square
                    const double r = ratio / crossFrom;
                    modelCost = std::max(0.0, gpu - crossGpu * r * r);
                }
                if (Rung() == 2) ultraGpu = gpu;
                start = best = ratio;
                startMean = lastMean = bestMean = mean;
                lastGpu = gpu;
                if (!isLate) {
                    descending = false;
                    ended = 0;
                    if (Rung() == 1 && AboveLate(std::min(1.0f, ratio + t.step), a_periodMs)) { hold = t.holdFrames; holdMean = mean; }
                    ResetBase();
                    return Step::kNone;
                }
                if (CanDown()) {
                    StepDown(gpu);
                    return Step::kDown;
                }
                descending = false;
                downNext = false;
                holdNow(mean);
                ResetBase();
                return Step::kNone;
            }
            if (descending) {
                if (mean < bestMean * 0.99) { bestMean = mean; best = ratio; }
                if (!isLate) { descending = false; ended = 0; ResetBase(); return Step::kNone; }   // the steps took the late frames away
                const bool shorter = mean < lastMean * 0.995;
                const bool gpuShorter = gpuHeavy && gpu < lastGpu * 0.99;
                if ((shorter || gpuShorter) && CanDown()) {
                    lastMean = mean;
                    lastGpu = gpu;
                    StepDown(gpu);
                    return Step::kDown;
                }
                descending = false;
                downNext = false;
                if (bestMean < startMean * 0.98) {
                    if (best != ratio) SetRatio(best); else ResetBase();
                    hold = t.holdFrames;   // a step kept: the hold doesn't grow
                    holdMean = bestMean;
                    ended = 0;
                    return Step::kKept;
                }
                holdNow(startMean);
                SetRatio(start);
                return Step::kUndone;
            }
            if (isLate && hold == 0) {
                // Out of the ultra rung only when the GPU's span, grown by the side's ratio, fits the period: from the floor it's a jump,
                // and a third's frames a little late (5 of 90, lad3) would try it every hold, each a second and a half of the floor's.
                const bool canDown = gpuHeavy && CanDown(),
                           canUp = ratio < 1.0f - 1e-4f && (!AtUltra() || gpu * (Lo() / ratio) < t.upShare * a_periodMs);
                if (canDown && (downNext || !canUp)) {
                    descending = true;
                    start = best = ratio;
                    startMean = lastMean = bestMean = mean;
                    lastGpu = gpu;
                    StepDown(gpu);
                    return Step::kDown;
                }
                if (canUp) {
                    probing = true;
                    probeFrom = ratio;
                    probeMean = mean;
                    SetRatio(NextUp());
                    return Step::kProbe;
                }
            }
            if (!isLate && AtUltra() && hold == 0) {
                // Straight into the top rung where the descent left it, when its span there, grown as this rung's has since, fits.
                const bool top = modelCost >= 0 && crossGpu >= 0 && ultraGpu > 0 && crossFrom > Lo() + 1e-4f &&
                                 crossGpu * (gpu / ultraGpu) < t.upShare * a_periodMs;
                if (top || gpu * (Lo() / ratio) < t.upShare * a_periodMs) {   // the side's ratio, not its square: see the top
                    probing = true;
                    probeFrom = ratio;
                    probeMean = mean;
                    SetRatio(top ? crossFrom : Lo());
                    return Step::kProbe;
                }
            }
            if (!isLate && ratio < 1.0f - 1e-4f && !AtUltra()) {
                const float next = std::min(1.0f, ratio + t.step);
                const double grown = gpu * (next / ratio) * (next / ratio);   // as if all of it went with the pixels: errs high
                if (Rung(next) < Rung() && AboveLate(next, a_periodMs)) {   // into a rung the descent left late: a step up to see
                    if (hold == 0) {
                        probing = true;
                        probeFrom = ratio;
                        probeMean = mean;
                        SetRatio(next);
                        return Step::kProbe;
                    }
                } else if (grown < t.upShare * a_periodMs) { SetRatio(next); ended = 0; return Step::kUp; }
                // In t.modelBelow's rung: up into the cheaper model as a step up to see, when the span without what this one adds fits there.
                if (Rung() == 1 && hold == 0 && modelCost >= 0 && crossFrom > ratio + 1e-4f &&
                    (gpu - modelCost) * (crossFrom / ratio) < t.upShare * a_periodMs) {
                    probing = true;
                    probeFrom = ratio;
                    probeMean = mean;
                    SetRatio(crossFrom);
                    return Step::kProbe;
                }
            }
            ResetBase();
            return Step::kNone;
        }

    private:
        // The top rung's span where a descent last left it for t.modelBelow's, at a_ratio, over the step up's share: it was late there.
        bool AboveLate(float a_ratio, float a_periodMs) const
        {
            if (crossGpu < 0 || crossFrom <= 0) return false;
            const double r = a_ratio / crossFrom;
            return crossGpu * r * r >= t.upShare * a_periodMs;
        }
        // A descent's step, noting a crossing into a lower rung, and where it left the top one for t.modelBelow's.
        void StepDown(double a_gpu)
        {
            const int was = Rung();
            const float from = ratio;
            SetRatio(NextDown());
            crossed = Rung() > was;
            if (was == 0 && Rung() == 1) { crossFrom = from; crossGpu = a_gpu; costNext = true; }
        }
        // Judged and nothing changed: the next judgement on fresh windows, so a scene that changes is seen within two.
        void ResetBase() { SetRatio(ratio); }
    };
}
