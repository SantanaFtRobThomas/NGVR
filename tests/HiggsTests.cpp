// HiggsTests.cpp - what NGVR took from HIGGS as code (HiggsLogic.h).
#include "HiggsLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::higgs;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a_a, float a_b, float a_tolerance = 1e-3f) { return std::fabs(a_a - a_b) <= a_tolerance; }
}

int main()
{
    {   // HIGGS's curve: 0.3 s from the hand, 0.5 s from a metre, near 0.716 s from far off; longer the further.
        const float a = 0.715619f, b = -0.415619f, c = 0.656256f;
        CHECK(Near(PullSeconds(0, a, b, c), 0.3f));
        CHECK(Near(PullSeconds(1, a, b, c), 0.5000f));
        CHECK(Near(PullSeconds(6, a, b, c), 0.7076f));
        CHECK(Near(PullSeconds(100, a, b, c), 0.715619f));
        float last = 0;
        for (float d = 0; d <= 10; d += 0.25f) {
            const float t = PullSeconds(d, a, b, c);
            CHECK(t > last);
            last = t;
        }
    }
    {   // HIGGS's pull velocity: flown under gravity for the time, it's where it was sent.
        const float from[3]{ 1, 2, 3 }, to[3]{ 4, -2, 2 };
        for (const float t : { 0.3f, 0.5f, 0.716f }) {
            float v[3];
            PullVelocity(from, to, t, 9.81f, v);
            CHECK(Near(from[0] + v[0] * t, to[0]));
            CHECK(Near(from[1] + v[1] * t, to[1]));
            CHECK(Near(from[2] + v[2] * t - 0.5f * 9.81f * t * t, to[2]));
        }
        float v[3];
        PullVelocity(from, from, 0.5f, 9.81f, v);   // to itself: straight up and back down
        CHECK(Near(v[0], 0) && Near(v[1], 0) && Near(v[2], 2.4525f));
    }
    {   // HIGGS's slowing: 0.675 % a kg, up to 75 %; nothing for nothing held.
        CHECK(Near(HeavySlowPercent(10, 0.675f, 1, 75), 6.75f));
        CHECK(Near(HeavySlowPercent(100, 0.675f, 1, 75), 67.5f));
        CHECK(Near(HeavySlowPercent(200, 0.675f, 1, 75), 75));
        CHECK(HeavySlowPercent(0, 0.675f, 1, 75) == 0);
        CHECK(HeavySlowPercent(-3, 0.675f, 1, 75) == 0);
        CHECK(Near(HeavySlowPercent(4, 1, 0.5f, 75), 2));
        // The fade: all of it at first, 60 % after 2 s of 5, none from 5 s on, none with no fade time.
        CHECK(Near(FadedSlow(50, 0, 5), 50));
        CHECK(Near(FadedSlow(50, 2, 5), 30));
        CHECK(FadedSlow(50, 5, 5) == 0);
        CHECK(FadedSlow(50, 9, 5) == 0);
        CHECK(FadedSlow(50, 1, 0) == 0);
    }
    {   // HIGGS's pick-up pulse: 0.25 + 0.06 kg^0.6, up to 1.
        CHECK(Near(GrabHapticStrength(1, 0.25f, 0.06f, 0.6f), 0.31f));
        CHECK(Near(GrabHapticStrength(10, 0.25f, 0.06f, 0.6f), 0.489f));
        CHECK(Near(GrabHapticStrength(40, 0.25f, 0.06f, 0.6f), 0.799f));
        CHECK(Near(GrabHapticStrength(0, 0.25f, 0.06f, 0.6f), 0.25f));
        CHECK(GrabHapticStrength(1000, 0.25f, 0.06f, 0.6f) == 1);
    }
    {   // HIGGS's bands: under 5 kg silent, under 10 normal, under 50 loud, and very loud from there.
        CHECK(SoundLevelByMass(1, 5, 10, 50) == 0);
        CHECK(SoundLevelByMass(5, 5, 10, 50) == 50);
        CHECK(SoundLevelByMass(9.9f, 5, 10, 50) == 50);
        CHECK(SoundLevelByMass(10, 5, 10, 50) == 100);
        CHECK(SoundLevelByMass(45, 5, 10, 50) == 100);
        CHECK(SoundLevelByMass(50, 5, 10, 50) == 200);
        CHECK(SoundLevelByMass(1e9f, 5, 10, 50) == 200);
    }
    {   // HIGGS's throw spin: 0.6 of it, and the centre of mass round the palm at 5 m/s at most.
        CHECK(Near(ThrowSpinShare(10, 0.1f, 0.6f, 5), 0.6f));       // 6 rad/s at 0.1 m: 0.6 m/s, kept
        CHECK(Near(ThrowSpinShare(20, 0.5f, 0.6f, 5), 0.5f));       // 12 rad/s at 0.5 m would be 6 m/s: cut to 10 rad/s
        CHECK(Near(ThrowSpinShare(20, 0.5f, 1, 0), 1));             // no limit, all of it
        CHECK(Near(ThrowSpinShare(0, 0.5f, 0.6f, 5), 0.6f));        // no spin
        CHECK(Near(ThrowSpinShare(20, 0, 0.6f, 5), 0.6f));          // centre of mass on the axis
    }
    {   // HIGGS's rule: what's hit is damaged if the dropped thing is at least as heavy; a bottle on a bottle, both.
        CHECK(DamagesWhatItHits(1, 1));
        CHECK(DamagesWhatItHits(45, 1.5f));
        CHECK(!DamagesWhatItHits(1, 45));
        CHECK(!DamagesWhatItHits(45, 1e9f));   // a static, as MassOf reads one
    }
    std::printf("HiggsTests: all passed\n");
    return 0;
}
