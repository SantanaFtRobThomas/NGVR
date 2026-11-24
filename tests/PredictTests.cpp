// PredictTests.cpp - PredictLogic.h.
#include "PredictLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::predict;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(double a_a, double a_b, double a_tolerance = 1e-6) { return std::fabs(a_a - a_b) <= a_tolerance; }
}

int main()
{
    // A runtime that predicts 25 ms ahead: the waited place is the place now plus the velocity times 25 ms, whatever the velocity.
    Horizon h;
    CHECK(!h.Known(0.01));
    CHECK(Near(h.Seconds(0.02, 0.01), 0.02));   // nothing learned yet: the fallback
    const float vs[][3]{ { 0.5f, 0, 0 }, { 0, -1.2f, 0.3f }, { 0.1f, 0.1f, 0.1f } };
    for (const auto& v : vs) {
        h.Decay(0.99);
        const float offset[3]{ v[0] * 0.025f, v[1] * 0.025f, v[2] * 0.025f };
        h.Add(offset, v);
    }
    CHECK(h.Known(0.01));
    CHECK(Near(h.Seconds(0.02, 0.01), 0.025, 1e-6));
    // A device held still adds nothing, however far its noise puts it.
    const float still[3]{ 0, 0, 0 }, noise[3]{ 0.003f, -0.002f, 0.001f };
    const double before = h.Seconds(0.02, 0.01);
    h.Add(noise, still);
    CHECK(Near(h.Seconds(0.02, 0.01), before));
    // No prediction at all: the waited place is the place now, so the horizon learned is 0.
    Horizon none;
    for (const auto& v : vs) none.Add(still, v);
    CHECK(Near(none.Seconds(0.02, 0.01), 0.0));
    // Kept to 0..100 ms.
    Horizon wild;
    const float far[3]{ 10, 0, 0 }, slow[3]{ 1, 0, 0 };
    wild.Add(far, slow);
    CHECK(Near(wild.Seconds(0.02, 0.01), 0.1));
    // Decay forgets: after many frames of a 10 ms runtime, the 25 ms frames hardly count.
    for (int i = 0; i < 2000; ++i) {
        h.Decay(0.995);
        const float v[3]{ 0.4f, 0, 0 }, offset[3]{ 0.004f, 0, 0 };
        h.Add(offset, v);
    }
    CHECK(Near(h.Seconds(0.02, 0.01), 0.010, 1e-4));
    // Then held still long enough for the fit to fade below trust: the learned 10 ms is kept, not the fallback.
    for (int i = 0; i < 3000; ++i) { h.Decay(0.995); h.Add(noise, still); }
    CHECK(!h.Known(0.01));
    CHECK(h.Learned());
    CHECK(Near(h.Seconds(0.02, 0.01), 0.010, 1e-4));

    // The lead starts at its first sample and follows by the weight.
    Lead lead;
    lead.Add(0.006, 0.1);
    CHECK(Near(lead.seconds, 0.006));
    lead.Add(0.016, 0.1);
    CHECK(Near(lead.seconds, 0.007));

    // Distances and angles.
    const float a[3]{ 0, 1.6f, 0 }, b[3]{ 0.003f, 1.6f, 0.004f };
    CHECK(Near(DistanceMm(a, b), 5.0, 1e-3));
    const float id[3][3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    const float yaw90[3][3]{ { 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 } };
    CHECK(Near(AngleDeg(id, id), 0.0, 1e-2));
    CHECK(Near(AngleDeg(id, yaw90), 90.0, 1e-3));
    CHECK(Near(AngleDeg(yaw90, id), 90.0, 1e-3));

    Spread sp;
    sp.Add(1); sp.Add(3);
    CHECK(Near(sp.Mean(), 2.0) && sp.most == 3.0f && sp.n == 2);
    sp.Reset();
    CHECK(sp.n == 0 && sp.Mean() == 0.0);

    std::printf("predict tests passed\n");
    return 0;
}
