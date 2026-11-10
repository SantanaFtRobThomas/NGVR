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
    std::printf("HiggsTests: all passed\n");
    return 0;
}
