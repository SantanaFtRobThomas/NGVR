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
    Horizon h;
    CHECK(!h.Known(0.01));
    CHECK(Near(h.Seconds(0.02, 0.01), 0.02));
    const float vs[][3]{ { 0.5f, 0, 0 }, { 0, -1.2f, 0.3f }, { 0.1f, 0.1f, 0.1f } };
    for (const auto& v : vs) {
        h.Decay(0.99);
        const float offset[3]{ v[0] * 0.025f, v[1] * 0.025f, v[2] * 0.025f };
        h.Add(offset, v);
    }
    CHECK(h.Known(0.01));
    CHECK(Near(h.Seconds(0.02, 0.01), 0.025, 1e-6));
    const float still[3]{ 0, 0, 0 }, noise[3]{ 0.003f, -0.002f, 0.001f };
    const double before = h.Seconds(0.02, 0.01);
    h.Add(noise, still);
    CHECK(Near(h.Seconds(0.02, 0.01), before));
    Horizon none;
    for (const auto& v : vs) none.Add(still, v);
    CHECK(Near(none.Seconds(0.02, 0.01), 0.0));
    Horizon wild;
    const float far[3]{ 10, 0, 0 }, slow[3]{ 1, 0, 0 };
    wild.Add(far, slow);
    CHECK(Near(wild.Seconds(0.02, 0.01), 0.1));
    for (int i = 0; i < 2000; ++i) {
        h.Decay(0.995);
        const float v[3]{ 0.4f, 0, 0 }, offset[3]{ 0.004f, 0, 0 };
        h.Add(offset, v);
    }
    CHECK(Near(h.Seconds(0.02, 0.01), 0.010, 1e-4));
    for (int i = 0; i < 3000; ++i) { h.Decay(0.995); h.Add(noise, still); }
    CHECK(!h.Known(0.01));
    CHECK(h.Learned());
    CHECK(Near(h.Seconds(0.02, 0.01), 0.010, 1e-4));

    Lead lead;
    lead.Add(0.006, 0.1);
    CHECK(Near(lead.seconds, 0.006));
    lead.Add(0.016, 0.1);
    CHECK(Near(lead.seconds, 0.007));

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

    {
        const float v[3]{ 0.3f, -0.2f, 0.5f };
        float m[3][3], back[3];
        Exp(v, m);
        Log(m, back);
        for (int i = 0; i < 3; ++i) CHECK(Near(back[i], v[i], 1e-5));
        const float quarter[3]{ 0, 1.5707963f, 0 };
        Exp(quarter, m);
        CHECK(Near(AngleDeg(m, yaw90), 0.0, 0.05));
    }
    {
        const float axis[3]{ 0.2f, 0.95f, 0.1f };
        const float n = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
        const double rate = 300.0 * 3.14159265 / 180.0;
        const auto headAt = [&](double a_t, float a_out[3][3]) {
            const float v[3]{ static_cast<float>(axis[0] / n * rate * a_t), static_cast<float>(axis[1] / n * rate * a_t), static_cast<float>(axis[2] / n * rate * a_t) };
            Exp(v, a_out);
        };
        OwnHead own;
        const double sample = 0.007, frame = 1.0 / 72.0;
        float worst1 = 0, worst75 = 0, asIs = 0;
        int told = 0;
        for (int f = 0; f < 60; ++f)
            for (int look = 0; look < 3; ++look) {
                const double t = f * frame + look * 0.0046;
                float r[3][3];
                headAt(std::floor(t / sample) * sample, r);
                own.Add(t, r);
                if (f < 5 || look != 0) continue;
                float truth[3][3], p1[3][3], p75[3][3];
                headAt(t + 0.006, truth);
                CHECK(own.Predict(t, 0.006, 1.0f, 0.040, p1));
                CHECK(own.Predict(t, 0.006, 0.75f, 0.040, p75));
                worst1 = std::max(worst1, AngleDeg(p1, truth));
                worst75 = std::max(worst75, AngleDeg(p75, truth));
                asIs = std::max(asIs, AngleDeg(r, truth));
                ++told;
            }
        CHECK(told == 55);
        CHECK(asIs > 3.0f);        // not told ahead: 6 ms and the sample's age at 300 degrees a second
        CHECK(worst1 < 1.8f);      // what's left is a sample's age when first seen (up to a look, 4.6 ms: 1.4 degrees at this rate)
        CHECK(worst75 < asIs);
    }
    {
        OwnHead held;
        const float r[3][3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        float out[3][3];
        held.Add(0.0, r);
        CHECK(!held.Predict(0.0, 0.006, 1.0f, 0.040, out));
        float w[3];
        CHECK(!held.Rate(0.040, w));
        for (int i = 1; i < 10; ++i) CHECK(!held.Add(i * 0.0046, r));
        CHECK(held.count == 1);
    }

    std::printf("predict tests passed\n");
    return 0;
}
