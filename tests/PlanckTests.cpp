// PlanckTests.cpp - what NGVR took from PLANCK as code (PlanckLogic.h).
#include "PlanckLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::planck;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a_a, float a_b, float a_tolerance = 1e-4f) { return std::fabs(a_a - a_b) <= a_tolerance; }
}

int main()
{
    {   // PLANCK's numbers: 0.45 across, 0.35 up and down, 0.9 a joint, 8 joints.
        const Vec hand{ 2, -4, 1 };
        const Vec held = YankSpeedChange(hand, 0, 0.45f, 0.35f, 0.35f, 0.9f, 8);
        CHECK(Near(held.x, 0.9f) && Near(held.y, -1.8f) && Near(held.z, 0.35f));
        const Vec two = YankSpeedChange(hand, 2, 0.45f, 0.35f, 0.35f, 0.9f, 8);
        CHECK(Near(two.x, 0.9f * 0.81f) && Near(two.y, -1.8f * 0.81f) && Near(two.z, 0.35f * 0.81f));
        const Vec down = YankSpeedChange({ 0, 0, -2 }, 0, 0.45f, 0.35f, 0.5f, 0.9f, 8);
        CHECK(Near(down.z, -1.0f));
        const Vec far = YankSpeedChange(hand, 9, 0.45f, 0.35f, 0.35f, 0.9f, 8);
        CHECK(far.x == 0 && far.y == 0 && far.z == 0);
        const Vec none = YankSpeedChange(hand, -1, 0.45f, 0.35f, 0.35f, 0.9f, 8);
        CHECK(none.x == 0 && none.y == 0 && none.z == 0);
    }
    {   // A yank is faster than the least, not at it.
        CHECK(IsYank(4.1f, 4));
        CHECK(!IsYank(4, 4));
        CHECK(!IsYank(0, 4));
    }
    {   // Fallout 4's settings: 1Mass 20 (Fallout4.esm), damage 1, speed base 1, mult 0.0001, least 500.
        CHECK(Near(ThrownDamage(0.2f, 650, 20, 1, 0, 1, 0.0001f, 500), 0.01f * 1.065f));      // a bowling ball, fast
        CHECK(Near(ThrownDamage(10, 250, 20, 1, 0, 1, 0.0001f, 500), 0.5f * 0.525f));         // light and slow
        CHECK(Near(ThrownDamage(70, 249, 20, 1, 5, 1, 0.0001f, 500), 5 * (0.498f + 0.0249f))); // a typewriter, slow
        CHECK(Near(ThrownDamage(70, 854, 20, 1, 5, 1, 0.0001f, 500), 5 * 1.0854f));            // fast: the game's own
        CHECK(ThrownDamage(0, 650, 20, 1, 0, 1, 0.0001f, 500) == 0);
        CHECK(ThrownDamage(5, 0, 20, 1, 0, 1, 0.0001f, 500) == 0);
        CHECK(ThrownDamage(5, 650, 0, 1, 0, 1, 0.0001f, 500) == 0);
    }
    std::printf("PlanckTests: all passed\n");
    return 0;
}
