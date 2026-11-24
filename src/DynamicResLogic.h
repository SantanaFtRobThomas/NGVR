#pragma once
// DynamicResLogic.h - [DLSS] bDynamic's controller, apart from the renderer: how much of each side of the eye's targets the world
// draws next, so the GPU keeps to the headset's rate. Stereo.cpp gives it each frame's time and the GPU's span, and sets its ratio as
// the renderer's own dynamic resolution; DLSS upscales the drawn corner to the whole eye.
//
// Frames are judged in windows of iDynamicWindow. At a window's end:
// - A descent: more than fDynamicLateShare of the window's frames late (past 1.05 periods) with the GPU's span over fDynamicDownShare
//   of the period steps down, never under the floor, and each window after judges the step. With the late frames gone the descent
//   ends there. Still late, it steps again if the step made the frames 1% shorter, or the GPU's span 2% shorter while still over
//   that share (frames a headset shows a whole period late don't shorten until the GPU fits). Otherwise it stops: at the ratio whose
//   window was shortest if that was 3% shorter than where it began, else back where it began. Either way no descent for the hold,
//   twice as long each time in a row, up to 8 times; a window 5% longer than the one the hold began at ends it (the scene got heavier).
// - A window with a hitch in it (a frame over 4 periods: a load, a menu's first frame) is dropped, not judged.
// - A step up: no frame late and the GPU's span, grown by the next step's pixels, under fDynamicUpShare of the period.
// - A probe: frames late, under the whole size, no descent due: one step up, judged by the next window; 1% longer frames and it's
//   back down with the hold. The frames may no longer be the GPU's, and then the smaller picture buys nothing.
#include <algorithm>
#include <utility>

namespace ngvr::dynres
{
    struct Tuning
    {
        float floor = 0.5f;       // the least share of a side drawn
        float step = 0.05f;
        float lateShare = 0.05f;  // a window's share of late frames past which it may step down
        float downShare = 0.9f;   // the GPU's span over the period past which it may step down
        float upShare = 0.85f;    // the GPU's span expected at the step up, over the period, under which it steps up
        int   window = 45;        // frames
        int   holdFrames = 450;   // no descent or probe for this many frames after one ends, doubling
    };

    enum class Step { kNone, kDown, kUp, kKept, kUndone, kProbe, kProbeBack };

    struct Controller
    {
        Tuning t;
        float ratio = 1.0f;

        // The window being added up.
        int n = 0, late = 0, gpuN = 0;
        double frameSum = 0, gpuSum = 0;
        bool hitch = false;
        // A descent: where it began and the window there, the last window's, and the shortest window's ratio.
        bool descending = false;
        float start = 1.0f, best = 1.0f;
        double startMean = 0, lastMean = 0, lastGpuStep = 0, bestMean = 0;
        // A probe up: the ratio before it and the window there.
        bool probing = false;
        float probeFrom = 1.0f;
        double probeMean = 0;
        int hold = 0;
        double holdMean = 0;   // the window's mean when the hold began
        int ended = 0;   // descents and probes ended in a row without a step that stayed, for the hold's doubling
        // The last whole window, for the log.
        double windowMean = 0, windowGpu = -1;
        int windowLate = 0;

        // One frame: its time frame to frame, the GPU's span for a recent frame (below 0: none came back this frame) and the headset's
        // period, all in ms. What happened, at a window's end; kNone between.
        Step Add(float a_frameMs, float a_gpuMs, float a_periodMs)
        {
            if (hold > 0) --hold;
            ++n;
            frameSum += a_frameMs;
            if (a_frameMs > a_periodMs * 4.0f) hitch = true;
            if (a_frameMs > a_periodMs * 1.05f) ++late;
            if (a_gpuMs >= 0) { gpuSum += a_gpuMs; ++gpuN; }
            if (n < std::max(1, t.window)) return Step::kNone;
            const double mean = frameSum / n;
            const double gpu = gpuN ? gpuSum / gpuN : -1.0;
            const int frames = n;
            windowMean = mean; windowGpu = gpu; windowLate = late;
            const bool lateWindow = late > t.lateShare * frames;
            n = 0; late = 0; gpuN = 0; frameSum = 0; gpuSum = 0;
            if (std::exchange(hitch, false) || gpu < 0) return Step::kNone;
            const float lo = std::clamp(t.floor, 0.05f, 1.0f);
            auto holdNow = [&](double a_mean) { hold = t.holdFrames << std::min(ended, 3); holdMean = a_mean; ++ended; };
            if (hold > 0 && mean > holdMean * 1.05) { hold = 0; ended = 0; }

            if (std::exchange(probing, false)) {
                if (mean > probeMean * 1.01 && lateWindow) { ratio = probeFrom; holdNow(probeMean); return Step::kProbeBack; }
                ended = 0;
                return Step::kNone;
            }
            if (descending) {
                if (mean < bestMean) { bestMean = mean; best = ratio; }
                if (!lateWindow) { descending = false; ended = 0; return Step::kNone; }   // the steps took the late frames away
                const bool shorter = mean < lastMean * 0.99;
                const bool gpuShorter = gpu < lastGpuStep * 0.98 && gpu > t.downShare * a_periodMs;
                if ((shorter || gpuShorter) && ratio > lo + 1e-4f) {
                    lastMean = mean;
                    lastGpuStep = gpu;
                    ratio = std::max(lo, ratio - t.step);
                    return Step::kDown;
                }
                descending = false;
                if (bestMean < startMean * 0.97) { ratio = best; holdNow(bestMean); return Step::kKept; }
                ratio = start;
                holdNow(startMean);
                return Step::kUndone;
            }
            if (lateWindow && gpu > t.downShare * a_periodMs && hold == 0 && ratio > lo + 1e-4f) {
                descending = true;
                start = best = ratio;
                startMean = lastMean = bestMean = mean;
                lastGpuStep = gpu;
                ratio = std::max(lo, ratio - t.step);
                return Step::kDown;
            }
            if (ratio < 1.0f - 1e-4f) {
                const float next = std::min(1.0f, ratio + t.step);
                const double grown = gpu * (next / ratio) * (next / ratio);   // as if all of it went with the pixels: errs high
                if (!lateWindow && grown < t.upShare * a_periodMs) { ratio = next; ended = 0; return Step::kUp; }
                if (lateWindow && hold == 0) {
                    probing = true;
                    probeFrom = ratio;
                    probeMean = mean;
                    ratio = next;
                    return Step::kProbe;
                }
            }
            return Step::kNone;
        }
    };
}
