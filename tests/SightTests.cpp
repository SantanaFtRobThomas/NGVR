// SightTests.cpp - the laser sight's beam strip and spot size.
#include "SightLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }
}

int main()
{
    using namespace ngvr;
    {   // a beam straight ahead of an eye 0.1 m above it: as wide to the eye at both ends, so ten times wider at ten times the distance
        sight::Strip s;
        const math::Vec3 eye{ 0, 0.1f, 0 }, from{ 0, 0, -0.3f }, to{ 0, 0, -10.0f };
        CHECK(sight::BeamStrip(from, to, eye, 1.0f, s));
        const float t = std::tan(0.5f * 3.14159265f / 180.0f);
        CHECK(Near(s.halfWidth[2], math::Length(math::Sub(eye, from)) * t));
        CHECK(Near(s.halfWidth[0], math::Length(math::Sub(eye, to)) * t));
        CHECK(Near(s.halfWidth[0], s.halfWidth[1]) && Near(s.halfWidth[2], s.halfWidth[3]));
        // the far end's corners first, either side of it across the view (x), the near end's after
        CHECK(Near(s.corner[0].z, -10) && Near(s.corner[1].z, -10) && Near(s.corner[2].z, -0.3f) && Near(s.corner[3].z, -0.3f));
        CHECK(Near(std::fabs(s.corner[0].x - s.corner[1].x), 2 * s.halfWidth[0]) && Near(s.corner[0].y, 0) && Near(s.corner[2].y, 0));
        CHECK(s.corner[0].x * s.corner[2].x > 0);   // the same side first at both ends, so the strip doesn't twist
        // pointing at the eye there's no strip to turn to it
        CHECK(!sight::BeamStrip(math::Vec3{ 0, 0, -1 }, math::Vec3{ 0, 0, -2 }, math::Vec3{ 0, 0, 0 }, 1.0f, s));
        CHECK(!sight::BeamStrip(from, from, eye, 1.0f, s));
    }
    {   // down the sights: the muzzle 5 cm right of and below the eye, aiming straight ahead, nearly along the line from the eye.
        // The strip still comes out, edge-on to nothing: its width runs square to the line from the eye at both ends.
        sight::Strip s;
        const math::Vec3 eye{ 0, 0, 0 }, from{ 0.05f, -0.05f, -0.3f }, to{ 0.05f, -0.05f, -20.0f };
        CHECK(sight::BeamStrip(from, to, eye, 0.6f, s));
        for (const auto& c : s.corner) CHECK(std::isfinite(c.x) && std::isfinite(c.y) && std::isfinite(c.z));
        const auto farSide = math::Normalized(math::Sub(s.corner[1], s.corner[0])), nearSide = math::Normalized(math::Sub(s.corner[3], s.corner[2]));
        CHECK(Near(math::Dot(farSide, math::Normalized(math::Sub(eye, to))), 0, 1e-3f));
        CHECK(Near(math::Dot(nearSide, math::Normalized(math::Sub(eye, from))), 0, 1e-3f));
        CHECK(math::Dot(farSide, nearSide) > 0.999f);
        CHECK(s.halfWidth[0] > 50 * s.halfWidth[2]);   // 20 m off against 0.3 m
    }
    {   // the spot: 1.5 cm at 2 m is about 0.43 degrees; nearer it stops growing, farther it stops shrinking
        CHECK(Near(sight::SpotDegrees(2.0f, 0.015f, 0.1f, 0.5f), 0.4297f, 1e-3f));
        CHECK(Near(sight::SpotDegrees(0.5f, 0.015f, 0.1f, 0.5f), 0.5f));
        CHECK(Near(sight::SpotDegrees(50.0f, 0.015f, 0.1f, 0.5f), 0.1f));
        CHECK(Near(sight::SpotDegrees(0.0f, 0.015f, 0.1f, 0.5f), 0.5f));
    }
    std::printf("SightTests: all passed\n");
    return 0;
}
