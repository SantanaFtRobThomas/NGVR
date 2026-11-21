// LockpickTests.cpp - LockpickLogic.h: [Lockpick] bVR's pick angle and lock turn, FO4VR's mapping.
#include "LockpickLogic.h"
#include <cmath>
#include <cstring>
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
    // The wrists. A turn about the controller's z by t degrees (its columns its axes): rolled t the other way about its forward (-z),
    // clockwise as you look along it, whatever way it also points.
    {
        const auto rotZ = [](float a_deg, float a_out[3][3]) {
            const float c = std::cos(a_deg * 0.017453293f), s = std::sin(a_deg * 0.017453293f);
            const float m[3][3]{ { c, -s, 0 }, { s, c, 0 }, { 0, 0, 1 } };
            std::memcpy(a_out, m, sizeof m);
        };
        const auto rotY = [](float a_deg, float a_out[3][3]) {   // pointing elsewhere: a turn about up
            const float c = std::cos(a_deg * 0.017453293f), s = std::sin(a_deg * 0.017453293f);
            const float m[3][3]{ { c, 0, s }, { 0, 1, 0 }, { -s, 0, c } };
            std::memcpy(a_out, m, sizeof m);
        };
        const auto mul = [](const float x[3][3], const float y[3][3], float o[3][3]) {
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) o[i][j] = x[i][0] * y[0][j] + x[i][1] * y[1][j] + x[i][2] * y[2][j];
        };
        float id[3][3], r[3][3], yaw[3][3], both[3][3], ref[3][3];
        rotZ(0, id);
        rotZ(-30, r);   // RotZ(-roll), as the harness's RA rolls 30 right
        CHECK(Near(TwistDegrees(id, r, 0), 30));
        CHECK(Near(TwistDegrees(id, id, 0), 0));
        // the same roll after pointing 40 degrees left, from a reference already pointing elsewhere: still 30
        rotY(40, yaw);
        mul(yaw, r, both);
        CHECK(Near(TwistDegrees(yaw, both, 0), 30));
        rotY(-25, ref);
        mul(ref, r, both);
        CHECK(Near(TwistDegrees(ref, both, 0), 30));
        // about an axis 40 degrees down from forward, a roll about forward counts cos 40 of it
        const float t = TwistDegrees(id, r, -40);
        CHECK(t > 20 && t < 30);
        // the pick: clockwise points it right (negative), held within 90; the lock: 45 degrees clockwise turns it fully, none anticlockwise
        CHECK(Near(PickFromRoll(30, 1), -30) && Near(PickFromRoll(-200, 1), 90) && Near(PickFromRoll(10, 2), -20));
        CHECK(Near(TurnFromRoll(22.5f, 45), 0.5f) && TurnFromRoll(-20, 45) == 0 && Near(TurnFromRoll(90, 45), 1) && Near(TurnFromRoll(-22.5f, -45), 0.5f));
        CHECK(TurnFromRoll(10, 0) == 0);
        // easing: none at 0 s, 63% over one time constant, none with no time
        CHECK(Near(Ease(0, 10, 0.1f, 0), 10) && Near(Ease(0, 10, 0.2f, 0.2f), 6.3212f) && Near(Ease(4, 10, 0, 0.2f), 4));
    }
    std::printf("LockpickTests passed\n");
    return 0;
}
