// PerfMeterTests.cpp - [PerfMeter]'s figures: no reprojections at a held rate, the right count when frames run long or one hitches,
// the window kept to 30 s, means over the last frames, the nearest DLSS mode, the meter's fill and colour bands.
#include "PerfMeterLogic.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    using namespace ngvr::perfmeter;
    constexpr double kPeriod = 1000.0 / 72.0;

    void Held()
    {
        Presents p;
        double t = 0;
        for (int i = 0; i < 72 * 40; ++i) { t += (kPeriod + ((i % 2) ? 0.3 : -0.3)) / 1000.0; p.Add(t, 30.0); }   // jitter both ways
        std::printf("held: %d reprojected over %.1f s\n", p.Reprojected(kPeriod), p.Span());
        CHECK(p.Reprojected(kPeriod) == 0);
        CHECK(p.Span() <= 30.0 && p.Span() > 29.9);
    }

    void Long()
    {
        // 14.3 ms frames at 72 Hz: 30 s holds 2160 refreshes and 2098 frames, so 62 shown again.
        Presents p;
        double t = 0;
        for (int i = 0; i < 72 * 40; ++i) { t += 14.3 / 1000.0; p.Add(t, 30.0); }
        const int n = p.Reprojected(kPeriod);
        std::printf("14.3 ms frames: %d reprojected\n", n);
        CHECK(n >= 60 && n <= 64);
    }

    void Hitch()
    {
        // A held rate with one 250 ms frame: 17 refreshes without a new frame.
        Presents p;
        double t = 0;
        for (int i = 0; i < 72 * 10; ++i) { t += (i == 300 ? 250.0 : kPeriod) / 1000.0; p.Add(t, 30.0); }
        const int n = p.Reprojected(kPeriod);
        std::printf("a 250 ms hitch: %d reprojected\n", n);
        CHECK(n == 17);
    }

    void MeansAndModes()
    {
        Recent r;
        CHECK(!r.Any() && r.Mean() == 0);
        for (int i = 0; i < 100; ++i) r.Add(i < 64 ? 20.0f : 10.0f);   // the last 36 are 10
        CHECK(std::fabs(r.Mean() - 10.0f) < 1e-4f);
        CHECK(ModeNear(1.0f) == "DLAA" && ModeNear(0.667f) == "Quality" && ModeNear(0.6f) == "Balanced");
        CHECK(ModeNear(0.52f) == "Performance" && ModeNear(0.34f) == "Ultra Performance" && ModeNear(0.75f) == "Quality");
        CHECK(Fill(6.945f, 13.89f) == 0.5f && Fill(30.0f, 13.89f) == 1.25f && Fill(5.0f, 0.0f) == 0.0f);
        CHECK(BandOf(0.5f) == Band::kGood && BandOf(0.9f) == Band::kTight && BandOf(1.05f) == Band::kOver);
    }
}

int main()
{
    Held();
    Long();
    Hitch();
    MeansAndModes();
    std::printf("perf meter tests passed\n");
    return 0;
}
