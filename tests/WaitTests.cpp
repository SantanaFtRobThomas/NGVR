// WaitTests.cpp - [VR] bWaitWhenLate's governor: on where the frames run late with the wait at the world's render, off where they
// hold, probes spaced out while they keep failing (or hold only for their first second), a load bringing the next probe forward, a
// hitch or a noisy hold not turning it on, a hitch not undoing the probes' spacing.
#include "WaitLogic.h"
#include <cstdio>
#include <cstdlib>
#include <random>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    using namespace ngvr::waitlogic;
    constexpr float kPeriod = 1000.0f / 72.0f;

    struct Run
    {
        int frames = 0, onFrames = 0, probes = 0, ons = 0, late = 0;
        float seconds = 0;
    };
    // a_off / a_on: the place's frame with the wait at the world's render / at the G-buffer (at least the period); a_noise: spread.
    // a_offHolds: frames after each switch off that hold the period anyway; a_hitchEvery: a long frame (a_hitch periods) every so many.
    void Play(Governor& a_g, Run& a_r, float a_seconds, float a_off, float a_on, std::mt19937& a_rng, float a_noise = 0.05f, int a_hitchEvery = 0,
        int a_offHolds = 0, float a_hitch = 3.0f)
    {
        std::normal_distribution<float> noise(0.0f, a_noise);
        const float end = a_r.seconds + a_seconds;
        int offFor = 0;
        while (a_r.seconds < end) {
            offFor = a_g.on ? 0 : offFor + 1;
            const float off = offFor <= a_offHolds ? kPeriod : a_off;
            float f = std::max(kPeriod * 0.9f, (a_g.on ? a_on : off) + noise(a_rng));   // the present's own jitter goes both ways
            if (a_hitchEvery > 0 && a_r.frames % a_hitchEvery == a_hitchEvery - 1) f = a_hitch * kPeriod;   // a long frame, not a load
            if (a_g.on) ++a_r.onFrames;
            if (f > kPeriod * 1.01f) ++a_r.late;
            ++a_r.frames;
            a_r.seconds += f / 1000.0f;
            switch (a_g.Add(f, kPeriod)) {
            case Step::kProbe: ++a_r.probes; break;
            case Step::kOn: ++a_r.ons; break;
            default: break;
            }
        }
    }

    void Heavy()
    {
        // Diamond City: 14.33 ms with the wait at the world's render, the period with it at the G-buffer.
        std::mt19937 rng(1);
        Governor g;
        Run r;
        Play(g, r, 120.0f, 14.33f, kPeriod, rng);
        std::printf("heavy: on %d of %d frames, %d probes, turned on %d times\n", r.onFrames, r.frames, r.probes, r.ons);
        CHECK(r.ons == 1);
        CHECK(r.onFrames > r.frames * 95 / 100);
        CHECK(r.probes >= 3 && r.probes <= 5);   // 5, 10, 20, 40 s apart
        CHECK(g.probeSeconds >= 40.0f);
    }

    void Light()
    {
        // Sanctuary: the period either way; noise and a long frame every 4 s don't turn it on.
        std::mt19937 rng(2);
        Governor g;
        Run r;
        Play(g, r, 120.0f, kPeriod + 0.02f, kPeriod, rng, 0.08f, 288);
        std::printf("light: on %d of %d frames, turned on %d times\n", r.onFrames, r.frames, r.ons);
        CHECK(r.ons == 0 && r.onFrames == 0);
    }

    void Marginal()
    {
        // Frames 0.4% over the period with a wide spread: under the 1% that's late, kept off nearly always.
        std::mt19937 rng(3);
        Governor g;
        Run r;
        Play(g, r, 120.0f, kPeriod * 1.004f, kPeriod, rng, 0.3f);
        std::printf("marginal: on %d of %d frames, turned on %d times\n", r.onFrames, r.frames, r.ons);
        CHECK(r.onFrames < r.frames / 20);
    }

    void PlaceChanges()
    {
        std::mt19937 rng(4);
        Governor g;
        Run r;
        // Heavy for 90 s: the probes are 40 s apart by then.
        Play(g, r, 90.0f, 14.33f, kPeriod, rng);
        CHECK(g.on && g.probeSeconds >= 40.0f);
        // A load, then a light place: off again within the first probe's 5 s and its windows.
        g.NewPlace();
        CHECK(g.on && g.probeSeconds == g.t.firstProbeSeconds);
        Run light;
        Play(g, light, 8.0f, kPeriod, kPeriod, rng);
        std::printf("place changes: off %.1f s after the load\n", light.onFrames * kPeriod / 1000.0f);
        CHECK(!g.on);
        CHECK(light.onFrames * kPeriod / 1000.0f < 5.5f);
        // Heavy again with no load (a menu, a crowd): on within about two windows.
        Run heavy;
        Play(g, heavy, 3.0f, 14.6f, kPeriod, rng);
        const int offFrames = heavy.frames - heavy.onFrames;
        std::printf("place changes: on %d frames after it got heavy\n", offFrames);
        CHECK(g.on && offFrames <= 3 * g.t.window + 2);   // a window part light, then two late
    }

    void FirstSecondHolds()
    {
        // Diamond City after a load (hgT1): a probe's first 60 frames hold the period, then 14.36 ms. The probes still space out.
        std::mt19937 rng(6);
        Governor g;
        Run r;
        Play(g, r, 120.0f, 14.36f, kPeriod, rng, 0.05f, 0, 60);
        std::printf("first second holds: on %d of %d frames, %d probes, turned on %d times\n", r.onFrames, r.frames, r.probes, r.ons);
        CHECK(r.onFrames > r.frames * 85 / 100);
        CHECK(r.probes <= 6);
    }

    void HitchesKeepSpacing()
    {
        // Diamond City with a 60 ms hitch every 10 s (hgD1 had two in a minute): they drop a window, not the probes' spacing.
        std::mt19937 rng(7);
        Governor g;
        Run r;
        Play(g, r, 120.0f, 14.33f, kPeriod, rng, 0.05f, 720, 0, 4.5f);
        std::printf("hitches: on %d of %d frames, %d probes\n", r.onFrames, r.frames, r.probes);
        CHECK(r.probes <= 5);
        CHECK(r.onFrames > r.frames * 95 / 100);
    }

    void Hz90()
    {
        // 90 Hz: the period is the headset's; the rule's the same.
        std::mt19937 rng(5);
        Governor g;
        const float p = 1000.0f / 90.0f;
        int on = 0, frames = 0;
        std::normal_distribution<float> noise(0.0f, 0.05f);
        for (int i = 0; i < 90 * 30; ++i) {
            const float f = (g.on ? p : 11.6f) + noise(rng);
            if (g.on) ++on;
            ++frames;
            g.Add(f, p);
        }
        std::printf("90 Hz: on %d of %d frames\n", on, frames);
        CHECK(on > frames * 9 / 10);
    }
}

int main()
{
    Heavy();
    Light();
    Marginal();
    PlaceChanges();
    FirstSecondHolds();
    HitchesKeepSpacing();
    Hz90();
    std::printf("wait tests passed\n");
    return 0;
}
