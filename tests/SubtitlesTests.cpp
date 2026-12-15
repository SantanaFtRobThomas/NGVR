// SubtitlesLogic.h: the panel's lagging turn, and when a line can be skipped.
#include "SubtitlesLogic.h"

#include <cmath>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

using namespace ngvr::subtitles;

namespace
{
    constexpr float kDeg = 3.14159265358979f / 180.0f;
    bool Near(float a, float b, float tol = 1e-3f) { return std::abs(a - b) <= tol; }
}

int main()
{
    const float mn = 2.5f * kDeg, mx = 45 * kDeg, acc = 20 * kDeg, top = 45 * kDeg;

    // The first step takes the head's turn.
    Lag lag;
    StepLag(lag, 0.3f, mn, mx, acc, top, 0.01f);
    CHECK(lag.set && Near(lag.yaw, 0.3f) && !lag.moving);

    // Within the dead zone it stays put.
    lag = Lag{ 0, 0, false, true };
    for (int i = 0; i < 100; ++i) StepLag(lag, 2 * kDeg, mn, mx, acc, top, 0.01f);
    CHECK(Near(lag.yaw, 0) && !lag.moving);

    // Past it, it sets off, slowly at first, and comes all the way to the head, then stops.
    lag = Lag{ 0, 0, false, true };
    StepLag(lag, 10 * kDeg, mn, mx, acc, top, 0.1f);
    CHECK(lag.moving && lag.yaw > 0 && lag.yaw < 1 * kDeg);
    for (int i = 0; i < 200 && lag.moving; ++i) StepLag(lag, 10 * kDeg, mn, mx, acc, top, 0.02f);
    CHECK(!lag.moving && Near(lag.yaw, 10 * kDeg));

    // Its speed never passes the top.
    lag = Lag{ 0, 0, false, true };
    for (int i = 0; i < 100; ++i) StepLag(lag, 40 * kDeg, mn, mx, acc, top, 0.05f);
    CHECK(lag.speed <= top + 1e-5f);

    // Never more than the most behind: a snap turn of 90 degrees leaves it 45 behind at once.
    lag = Lag{ 0, 0, false, true };
    StepLag(lag, 90 * kDeg, mn, mx, acc, top, 0.0f);
    CHECK(Near(lag.yaw, 45 * kDeg));
    lag = Lag{ 0, 0, false, true };
    StepLag(lag, -90 * kDeg, mn, mx, acc, top, 0.0f);
    CHECK(Near(lag.yaw, -45 * kDeg));

    // Across the back, the short way round.
    lag = Lag{ 179 * kDeg, 0, false, true };
    for (int i = 0; i < 400 && (lag.moving || i == 0); ++i) StepLag(lag, -175 * kDeg, mn, mx, acc, top, 0.02f);
    CHECK(Near(ngvr::math::WrapPi(lag.yaw - (-175 * kDeg)), 0, 1e-3f));

    // Skipping: a conversation, a line, and the choices not up.
    CHECK(Skippable(true, true, 0));
    CHECK(!Skippable(true, true, 1));
    CHECK(!Skippable(true, false, 0));
    CHECK(!Skippable(false, true, 0));

    std::printf("SubtitlesTests passed\n");
    return 0;
}
