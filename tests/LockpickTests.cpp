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
    CHECK(PickAngle(0, 1, a) && Near(a, 0));
    CHECK(PickAngle(1, 0, a) && Near(a, -90));
    CHECK(PickAngle(-1, 0, a) && Near(a, 90));
    CHECK(PickAngle(0.7071f, 0.7071f, a) && Near(a, -45));
    // below the middle counts as level, so down and right still reads -90
    CHECK(PickAngle(0.5f, -0.8f, a) && Near(a, -90));
    CHECK(PickAngle(-0.5f, -0.8f, a) && Near(a, 90));
    a = 7;
    CHECK(!PickAngle(0.1f, 0.2f, a) && a == 7);
    CHECK(Near(LockTurn(-0.6f, 0.2f, 0.1f), 0.6f));
    CHECK(Near(LockTurn(0.0f, 0.8f, 0.1f), 0.8f));
    CHECK(LockTurn(0.05f, 0.05f, 0.1f) == 0.0f);
    CHECK(Near(LockTurn(1.5f, 0.0f, 0.1f), 1.0f));
    {
        const auto rotZ = [](float a_deg, float a_out[3][3]) {
            const float c = std::cos(a_deg * 0.017453293f), s = std::sin(a_deg * 0.017453293f);
            const float m[3][3]{ { c, -s, 0 }, { s, c, 0 }, { 0, 0, 1 } };
            std::memcpy(a_out, m, sizeof m);
        };
        const auto rotY = [](float a_deg, float a_out[3][3]) {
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
        rotZ(-30, r);   // forward is -z, so a roll 30 right is a -30 turn about z, as the harness's RA does
        CHECK(Near(TwistDegrees(id, r, 0), 30));
        CHECK(Near(TwistDegrees(id, id, 0), 0));
        rotY(40, yaw);
        mul(yaw, r, both);
        CHECK(Near(TwistDegrees(yaw, both, 0), 30));
        rotY(-25, ref);
        mul(ref, r, both);
        CHECK(Near(TwistDegrees(ref, both, 0), 30));
        // about an axis 40 degrees down from forward, a roll about forward counts cos 40 of it
        const float t = TwistDegrees(id, r, -40);
        CHECK(t > 20 && t < 30);
        CHECK(Near(PickFromRoll(30, 1), -30) && Near(PickFromRoll(-200, 1), 90) && Near(PickFromRoll(10, 2), -20));
        CHECK(Near(TurnFromRoll(22.5f, 45), 0.5f) && TurnFromRoll(-20, 45) == 0 && Near(TurnFromRoll(90, 45), 1) && Near(TurnFromRoll(-22.5f, -45), 0.5f));
        CHECK(TurnFromRoll(10, 0) == 0);
        // one time constant covers 63% of the way, hence 6.3212
        CHECK(Near(Ease(0, 10, 0.1f, 0), 10) && Near(Ease(0, 10, 0.2f, 0.2f), 6.3212f) && Near(Ease(4, 10, 0, 0.2f), 4));
    }
    std::printf("LockpickTests passed\n");
    return 0;
}
