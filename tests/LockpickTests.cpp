// LockpickTests.cpp - LockpickLogic.h: [Lockpick] bVR's pick angle and lock turn, FO4VR's mapping.
#include "LockpickLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::lockpick;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b) { return std::abs(a - b) < 0.01f; }
}

int main()
{
    float a = 123;
    // Up, right, left: 0, -90, 90.
    CHECK(PickAngle(0, 1, a) && Near(a, 0));
    CHECK(PickAngle(1, 0, a) && Near(a, -90));
    CHECK(PickAngle(-1, 0, a) && Near(a, 90));
    // Up and to the right, halfway: -45.
    CHECK(PickAngle(0.7071f, 0.7071f, a) && Near(a, -45));
    // Below the middle counts as level: down and right is -90, down and left 90.
    CHECK(PickAngle(0.5f, -0.8f, a) && Near(a, -90));
    CHECK(PickAngle(-0.5f, -0.8f, a) && Near(a, 90));
    // Under a quarter of the way out: the pick stays.
    a = 7;
    CHECK(!PickAngle(0.1f, 0.2f, a) && a == 7);
    // The lock: either way on the stick, or the trigger, the further; nothing under the deadzone.
    CHECK(Near(LockTurn(-0.6f, 0.2f, 0.1f), 0.6f));
    CHECK(Near(LockTurn(0.0f, 0.8f, 0.1f), 0.8f));
    CHECK(LockTurn(0.05f, 0.05f, 0.1f) == 0.0f);
    CHECK(Near(LockTurn(1.5f, 0.0f, 0.1f), 1.0f));
    std::printf("LockpickTests passed\n");
    return 0;
}
