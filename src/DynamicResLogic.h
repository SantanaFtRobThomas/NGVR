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
        int hold = 0;
        double holdMean = 0;    // the frames when the hold began
        int ended = 0;          // tries ended in a row with nothing kept, for the hold's doubling
        // The last judgement, for the log.
        double windowMean = 0, windowGpu = -1;
        int windowLate = 0, windowFrames = 0;

        void SetRatio(float a_ratio)
        {
            ratio = a_ratio;
            baseN = baseFrames = baseLate = 0;
            baseSum = baseGpu = 0;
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
            const float lo = std::clamp(t.floor, 0.05f, 1.0f);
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
                SetRatio(std::min(1.0f, ratio + t.step));
                return Step::kProbe;
            }
            if (descending) {
                if (mean < bestMean * 0.99) { bestMean = mean; best = ratio; }
                if (!isLate) { descending = false; ended = 0; ResetBase(); return Step::kNone; }   // the steps took the late frames away
                const bool shorter = mean < lastMean * 0.995;
                const bool gpuShorter = gpuHeavy && gpu < lastGpu * 0.99;
                if ((shorter || gpuShorter) && ratio > lo + 1e-4f) {
                    lastMean = mean;
                    lastGpu = gpu;
                    SetRatio(std::max(lo, ratio - t.step));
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
                const bool canDown = gpuHeavy && ratio > lo + 1e-4f, canUp = ratio < 1.0f - 1e-4f;
                if (canDown && (downNext || !canUp)) {
                    descending = true;
                    start = best = ratio;
                    startMean = lastMean = bestMean = mean;
                    lastGpu = gpu;
                    SetRatio(std::max(lo, ratio - t.step));
                    return Step::kDown;
                }
                if (canUp) {
                    probing = true;
                    probeFrom = ratio;
                    probeMean = mean;
                    SetRatio(std::min(1.0f, ratio + t.step));
                    return Step::kProbe;
                }
            }
            if (!isLate && ratio < 1.0f - 1e-4f) {
                const float next = std::min(1.0f, ratio + t.step);
                const double grown = gpu * (next / ratio) * (next / ratio);   // as if all of it went with the pixels: errs high
                if (grown < t.upShare * a_periodMs) { SetRatio(next); ended = 0; return Step::kUp; }
            }
            ResetBase();
            return Step::kNone;
        }

    private:
        // Judged and nothing changed: the next judgement on fresh windows, so a scene that changes is seen within two.
        void ResetBase() { SetRatio(ratio); }
    };
}
