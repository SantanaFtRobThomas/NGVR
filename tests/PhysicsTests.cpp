// PhysicsTests.cpp - keyframed bodies' velocities and the collision layer rows.
#include "PhysicsLogic.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }
static bool Near(const ngvr::math::Vec3& a, const ngvr::math::Vec3& b, float eps = 1e-3f) { return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps); }

int main()
{
    using namespace ngvr::physics;
    namespace m = ngvr::math;
    {
        // Half a unit in a hundredth of a second is 50 a second, and stays under the limit.
        const m::Mat3 same{};
        auto v = DriveTo({ 0, 0, 0 }, same, { 0.5f, 0, 0 }, same, 0.01f, 100);
        CHECK(Near(v.linear, m::Vec3{ 50, 0, 0 }));
        CHECK(Near(v.angular, m::Vec3{ 0, 0, 0 }));
        // Over the limit, it's the limit, the same way.
        v = DriveTo({ 0, 0, 0 }, same, { 0, 10, 0 }, same, 0.01f, 100);
        CHECK(Near(v.linear, m::Vec3{ 0, 100, 0 }));
        // No time: no speed, rather than infinity.
        v = DriveTo({ 0, 0, 0 }, same, { 1, 0, 0 }, same, 0, 100);
        CHECK(Near(v.linear, m::Vec3{ 0, 0, 0 }));
        // A quarter turn about z in a second.
        v = DriveTo({ 0, 0, 0 }, same, { 0, 0, 0 }, m::RotZ(m::Rad(90)), 1, 100);
        CHECK(Near(m::Length(v.angular), m::Rad(90)));
        CHECK(Near(m::Normalized(v.angular), m::Normalized(m::Vec3{ m::Column(m::RotZ(m::Rad(90)), 0).x * 0, 0, v.angular.z })));
        // Applying what it says takes the body there: a small turn in small time, from an arbitrary start.
        const m::Mat3 from = m::Mul(m::RotZ(m::Rad(40)), m::RotX(m::Rad(25)));
        const m::Mat3 to = m::Mul(m::RotZ(m::Rad(5)), from);
        v = DriveTo({ 0, 0, 0 }, from, { 0, 0, 0 }, to, 0.1f, 100);
        CHECK(Near(m::Length(v.angular), m::Rad(5) / 0.1f));
        // The short way round, past a half turn.
        v = DriveTo({ 0, 0, 0 }, same, { 0, 0, 0 }, m::RotZ(m::Rad(270)), 1, 100);
        CHECK(Near(m::Length(v.angular), m::Rad(90), 1e-2f));
    }
    {
        CHECK(LayerMask({ 0, 3, 63 }) == ((std::uint64_t{ 1 } << 0) | (std::uint64_t{ 1 } << 3) | (std::uint64_t{ 1 } << 63)));
        CHECK(LayerMask({ -1, 64 }) == 0);
        std::uint64_t rows[64]{};
        rows[2] = std::uint64_t{ 1 } << 5;    // a row in it already, to lose
        rows[4] = std::uint64_t{ 1 } << 9;    // a row that gains and keeps what it had
        SetLayerRow(rows, 5, LayerMask({ 1, 4 }));
        CHECK(rows[5] == LayerMask({ 1, 4 }));
        CHECK(rows[1] == LayerMask({ 5 }));
        CHECK(rows[4] == LayerMask({ 5, 9 }));
        CHECK(rows[2] == 0);
    }
    return 0;
}
