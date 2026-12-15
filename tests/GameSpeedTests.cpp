#include "GameSpeedLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::gamespeed;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a_a, float a_b, float a_tolerance = 1e-6f) { return std::fabs(a_a - a_b) <= a_tolerance; }
}

int main()
{
    // at 90 Hz the game says 11 or 12 ms, the clock 11.11; the step is the clock's
    CHECK(Near(FractionalStep(0.01111f, 0.011f, 0.011f, 0.002f), 0.01111f));
    CHECK(Near(FractionalStep(0.01111f, 0.012f, 0.012f, 0.002f), 0.01111f));
    CHECK(Near(FractionalStep(0.01111f, 0.0055f, 0.011f, 0.002f), 0.005555f));
    CHECK(Near(FractionalStep(0.01111f, 0.0f, 0.0f, 0.002f), 0.0f));
    // the clocks disagree (a load, a hitch the game clamped, the first frame): the game's
    CHECK(Near(FractionalStep(0.5f, 0.166f, 0.166f, 0.002f), 0.166f));
    CHECK(Near(FractionalStep(0.0f, 0.011f, 0.011f, 0.002f), 0.011f));
    CHECK(Near(FractionalStep(-1.0f, 0.011f, 0.011f, 0.002f), 0.011f));
    CHECK(ClocksAgree(0.01111f, 0.011f, 0.002f));
    CHECK(!ClocksAgree(0.01111f, 0.0f, 0.002f));
    CHECK(!ClocksAgree(0.5f, 0.166f, 0.002f));
    {
        float game = 0, ours = 0, carry = 0;
        for (int i = 0; i < 900; ++i) {
            const float real = 1.0f / 90;
            carry += real * 1000;
            const float ms = std::floor(carry);
            carry -= ms;
            game += ms / 1000;
            ours += FractionalStep(real, ms / 1000, ms / 1000, 0.002f);
        }
        CHECK(std::fabs(game - ours) < 0.002f);
    }
    std::printf("GameSpeedTests passed\n");
    return 0;
}
