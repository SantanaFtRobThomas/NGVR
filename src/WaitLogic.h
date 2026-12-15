#pragma once
// waiting at the G-buffer shortens frames but draws an older head that the warp turns further, so only while late
#include <algorithm>
#include <array>

namespace ngvr::waitlogic
{
    struct Tuning
    {
        int   window = 36;
        int   trim = 3;
        float lateShare = 0.01f;
        int   lateWindows = 2;
        int   probeWindows = 2;
        float firstProbeSeconds = 5.0f;
        float maxProbeSeconds = 60.0f;
        float recentSeconds = 30.0f;      // a probe's first windows can hold where frames run late 11 s later (Diamond City)
        int   settle = 4;
    };

    enum class Step { kNone, kOn, kProbe, kProbeLate, kProbeHeld };

    struct Governor
    {
        static constexpr int kMaxWindow = 128;
        Tuning t;
        bool   on = false;
        int    probeLeft = 0;
        float  probeSeconds = 0;
        float  onSeconds = 0;
        float  offSeconds = 1e9f;   // off: how long since a probe held (large: no probe has)
        int    settle = 0;
        int    lateRun = 0;
        int    n = 0;
        float  lastMean = 0;        // the last judged window's mean, for the log
        std::array<float, kMaxWindow> frames{};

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
        // a load's new place may be lighter, so the next probe comes early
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
