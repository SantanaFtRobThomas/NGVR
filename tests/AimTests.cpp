// AimTests.cpp - [Debug] bLogAim's sums: a hit measured against the line a shot was aimed along.
#include "AimLogic.h"
#include "HandLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    namespace math = ngvr::math;
    using ngvr::aim::Measure;
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }

    void North()
    {
        // Aimed north (+y) from (5, 10, 100): a hit 1000 on, 10 east and 5 down is 10 right and 5 under.
        const auto m = Measure({ 5, 10, 100 }, { 0, 2, 0 }, { 15, 1010, 95 });
        CHECK(Near(m.along, 1000) && Near(m.right, 10) && Near(m.up, -5));
        CHECK(Near(m.rightDegrees, math::Deg(std::atan2(10.0f, 1000.0f))) && Near(m.upDegrees, math::Deg(std::atan2(-5.0f, 1000.0f))));
    }

    void East()
    {
        // Facing east (+x), the right is south (-y).
        const auto m = Measure({ 0, 0, 0 }, { 1, 0, 0 }, { 500, -20, 0 });
        CHECK(Near(m.along, 500) && Near(m.right, 20) && Near(m.up, 0));
    }

    void Pitched()
    {
        // Aimed 45 degrees up to the north: a hit on the line is no miss; one straight above the line's point is up and nothing right.
        const auto on = Measure({ 0, 0, 0 }, { 0, 1, 1 }, { 0, 300, 300 });
        CHECK(Near(on.right, 0) && Near(on.up, 0) && Near(on.along, 300 * std::sqrt(2.0f)));
        const auto above = Measure({ 0, 0, 0 }, { 0, 1, 1 }, { 0, 300, 310 });
        CHECK(Near(above.right, 0) && above.up > 0 && Near(above.up, 10 / std::sqrt(2.0f)));
    }

    void Straight()
    {
        // Straight down: no level right, so +x stands in, and nothing breaks.
        const auto m = Measure({ 0, 0, 100 }, { 0, 0, -1 }, { 3, 0, 0 });
        CHECK(Near(m.along, 100) && Near(m.right, 3) && std::isfinite(m.up));
    }

    void Angles()
    {
        // The game's launch angles back to a way, and round again through HandLogic's AnglesFor.
        const math::Vec3 ways[] = { { 0, 1, 0 }, { 1, 0, 0 }, { -0.3f, 0.5f, 0.2f }, { 0.1f, -0.9f, -0.4f } };
        for (const auto& w : ways) {
            const auto a = ngvr::hands::AnglesFor(w);
            const auto back = ngvr::aim::WayOf(a.z, a.x);
            const auto n = math::Normalized(w);
            CHECK(Near(back.x, n.x) && Near(back.y, n.y) && Near(back.z, n.z));
        }
    }

    void Behind()
    {
        // A hit behind the start reads as negative along, and its angle past 90 degrees.
        const auto m = Measure({ 0, 0, 0 }, { 0, 1, 0 }, { 10, -100, 0 });
        CHECK(m.along < 0 && m.rightDegrees > 90);
    }
}

int main()
{
    North();
    East();
    Pitched();
    Straight();
    Behind();
    Angles();
    std::printf("AimTests passed\n");
    return 0;
}
