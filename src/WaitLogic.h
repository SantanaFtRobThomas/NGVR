#pragma once
// WaitLogic.h - [VR] bWaitWhenLate: with bWaitAtGBuffer, which frames make their pose wait at the left eye's G-buffer.
//
// The wait made as the world's render starts draws the head as the wait returns; made at the left eye's G-buffer, the render thread's
// setup and culls run while the GPU finishes the frame before, so the frame is shorter (Diamond City on the headset, 25 November:
// 14.23 to 14.46 ms against 13.89, batch-1305), but the head is drawn from before them, and a warp to the newest head turns the
// picture further on quick turns. So the wait is made at the world's render while the frames hold the headset's period that way, and
// at the G-buffer only while they don't.
//
// Off (the wait at the world's render): the frames are judged in windows. A window's mean, its longest few left out (a hitch or two),
// over the period by more than lateShare is late; two late windows in a row turn the G-buffer wait on.
// On: after a while it's tried off again (a probe). A probe holds when its first probeWindows windows all hold; one late window turns
// it back on, and the next probe waits twice as long (to maxProbeSeconds). Turned on again within recentSeconds of a probe that held
// counts as a failed probe too: a probe's first windows can hold where the frames run late a second later (Diamond City after a load,
// hgT1, batch-1306) or ten seconds later (hjD1, batch-1308). A frame over four periods drops the window it's in. A new place (a load: NewPlace) brings the next probe forward to
// firstProbeSeconds.
#include <algorithm>
#include <array>

namespace ngvr::waitlogic
{
    struct Tuning
    {
        int   window = 36;                // frames judged together
        int   trim = 3;                   // a window's longest frames left out of its mean
        float lateShare = 0.01f;          // a window's mean over the period by more than this share of it: late (72 Hz: 14.03 ms)
        int   lateWindows = 2;            // late windows in a row that turn the G-buffer wait on
        int   probeWindows = 2;           // windows a probe must hold
        float firstProbeSeconds = 5.0f;   // on, this long before it's tried off
        float maxProbeSeconds = 60.0f;    // each failed probe doubles the time to the next, to this
        float recentSeconds = 30.0f;      // on again this soon after a probe held: that probe failed (hjD1: 11 s at Diamond City)
        int   settle = 4;                 // frames after a switch left out
    };

    enum class Step { kNone, kOn, kProbe, kProbeLate, kProbeHeld };

    struct Governor
    {
        static constexpr int kMaxWindow = 128;
        Tuning t;
        bool   on = false;          // the wait at the left eye's G-buffer this frame
        int    probeLeft = 0;       // off on a probe: windows still to hold
        float  probeSeconds = 0;    // how long on before the next probe
        float  onSeconds = 0;       // on: how long since it was turned on or a probe failed
        float  offSeconds = 1e9f;   // off: how long since a probe held (large: no probe has)
        int    settle = 0;
        int    lateRun = 0;         // late windows in a row
        int    n = 0;
        float  lastMean = 0;        // the last judged window's mean, for the log
        std::array<float, kMaxWindow> frames{};

        // One world frame: its time frame to frame and the headset's period, in ms. What changed; kNone when nothing.
        Step Add(float a_frameMs, float a_periodMs)
        {
            const int window = std::clamp(t.window, 4, kMaxWindow);
            if (a_frameMs > a_periodMs * 4.0f) { n = 0; return Step::kNone; }   // a hitch: its window isn't judged
            if (settle > 0) { --settle; return Step::kNone; }
            if (on) {
                onSeconds += a_frameMs / 1000.0f;
                if (onSeconds < probeSeconds) return Step::kNone;
                Switch(false);
                probeLeft = std::max(1, t.probeWindows);
                return Step::kProbe;
            }
            offSeconds += a_frameMs / 1000.0f;
            frames[n++] = a_frameMs;
            if (n < window) return Step::kNone;
            n = 0;
            std::sort(frames.begin(), frames.begin() + window);
            const int kept = std::max(1, window - std::clamp(t.trim, 0, window / 4));
            float sum = 0;
            for (int i = 0; i < kept; ++i) sum += frames[i];
            lastMean = sum / kept;
            const bool late = lastMean > a_periodMs * (1.0f + t.lateShare);
            if (probeLeft > 0) {
                if (late) {
                    probeLeft = 0;
                    Backoff();
                    Switch(true);
                    return Step::kProbeLate;
                }
                if (--probeLeft > 0) return Step::kNone;
                offSeconds = 0;
                return Step::kProbeHeld;
            }
            lateRun = late ? lateRun + 1 : 0;
            if (lateRun < std::max(1, t.lateWindows)) return Step::kNone;
            if (offSeconds < t.recentSeconds) Backoff();   // the probe that held didn't
            else probeSeconds = t.firstProbeSeconds;
            Switch(true);
            return Step::kOn;
        }
        // A load: the place may be lighter, so the next probe comes after firstProbeSeconds.
        void NewPlace()
        {
            n = 0;
            lateRun = 0;
            offSeconds = 1e9f;
            if (on) { probeSeconds = t.firstProbeSeconds; onSeconds = 0; }
        }

    private:
        void Backoff() { probeSeconds = std::min(t.maxProbeSeconds, std::max(t.firstProbeSeconds, probeSeconds * 2.0f)); }
        void Switch(bool a_on)
        {
            on = a_on;
            onSeconds = 0;
            settle = t.settle;
            lateRun = 0;
            n = 0;
        }
    };
}
