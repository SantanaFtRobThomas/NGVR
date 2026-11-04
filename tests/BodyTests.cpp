// BodyTests.cpp - where the body stands under the head.
#include "BodyLogic.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace ngvr;
using namespace ngvr::body;

namespace
{
    bool Near(float a, float b) { return std::fabs(a - b) < 1e-3f; }
    bool Near(const math::Vec3& a, const math::Vec3& b) { return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z); }
}

int main()
{
    const float deg = 3.14159265f / 180;
    // Inside the dead zone it stays; past it, it follows the excess, up to the rate.
    CHECK(Near(StepHeading(0, 10 * deg, 15 * deg, 90 * deg, 0.1f), 0));
    CHECK(Near(StepHeading(0, 20 * deg, 15 * deg, 90 * deg, 0.1f), 5 * deg));
    CHECK(Near(StepHeading(0, 90 * deg, 15 * deg, 90 * deg, 0.1f), 9 * deg));
    CHECK(Near(StepHeading(0, -90 * deg, 15 * deg, 90 * deg, 0.1f), -9 * deg));
    CHECK(Near(StepHeading(0, 90 * deg, 15 * deg, 0, 0.1f), 75 * deg));
    // The short way round, across south.
    CHECK(Near(StepHeading(170 * deg, -170 * deg, 5 * deg, 0, 0.1f), -175 * deg));

    // Heading east: y of the body runs along +x; the root is behind the head, on the floor.
    const auto root = RootUnderHead({ 100, 200, 500 }, 400, 90 * deg, 8, 1, 0.9f);
    CHECK(Near(root.t, { 92, 200, 401 }));
    CHECK(Near(math::Mul(root.r, math::Vec3{ 0, 1, 0 }), { 1, 0, 0 }));
    CHECK(Near(root.s, 0.9f));

    // Sized to the head, within limits.
    CHECK(Near(ScaleToHead(112, 120, 0.8f, 1.2f), 112.0f / 120));
    CHECK(Near(ScaleToHead(50, 120, 0.8f, 1.2f), 0.8f));
    CHECK(Near(ScaleToHead(200, 120, 0.8f, 1.2f), 1.2f));
    CHECK(Near(ScaleToHead(100, 0, 0.8f, 1.2f), 1));

    // The hips drop only for a lower head, and only so far.
    CHECK(Near(CrouchOf(100, 112, 40), 12));
    CHECK(Near(CrouchOf(120, 112, 40), 0));
    CHECK(Near(CrouchOf(10, 112, 40), 40));

    // A bone is turned the least: what it was along goes along the new way, and the axis of the turn stays.
    {
        const auto turned = TurnedBy(math::Mat3{}, { 1, 0, 0 }, { 0, 1, 0 });
        CHECK(Near(math::Column(turned, 0), { 0, 1, 0 }));
        CHECK(Near(math::Column(turned, 1), { -1, 0, 0 }));
        CHECK(Near(math::Column(turned, 2), { 0, 0, 1 }));
        const auto same = TurnedBy(turned, { 0, 1, 0 }, { 0, 2, 0 });
        CHECK(Near(math::Column(same, 0), { 0, 1, 0 }));
    }

    // The head goes ahead by that much, and what was ahead of the head comes back to it.
    const math::Vec3 head{ 100, 200, 500 };
    const auto selfie = SelfieOf(head, 90 * deg, 70);
    CHECK(Near(hands::Apply(selfie, head), { 170, 200, 500 }));
    CHECK(Near(hands::Apply(selfie, { 170, 200, 500 }), { 100, 200, 500 }));
    std::printf("BodyTests OK\n");
    return 0;
}
