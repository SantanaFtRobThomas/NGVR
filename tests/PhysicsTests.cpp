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
    {
        // A ray 2 past a line 10 long.
        CHECK(Near(Beyond({ 0, 0, 0 }, { 10, 0, 0 }, 2), m::Vec3{ 12, 0, 0 }));
        CHECK(Near(Beyond({ 5, 5, 5 }, { 5, 5, 5 }, 2), m::Vec3{ 5, 5, 5 }));
        // Nothing hit, nothing to do.
        CHECK(Near(ComeBack({ 0, 0, 0 }, { 10, 0, 0 }, 2, 1), m::Vec3{}));
        // Hit halfway along that 12: come back the other 6, which leaves the margin clear of the surface at 6.
        CHECK(Near(ComeBack({ 0, 0, 0 }, { 10, 0, 0 }, 2, 0.5f), m::Vec3{ -6, 0, 0 }));
        CHECK(Near(ComeBack({ 0, 0, 0 }, { 10, 0, 0 }, 2, 0), m::Vec3{ -12, 0, 0 }));
        // Any line: after coming back, the tip plus its margin is where the ray hit.
        const m::Vec3 from{ 3, -4, 7 }, to{ 8, 9, -2 };
        const float f = 0.3f;
        const m::Vec3 end = Beyond(from, to, 2);
        const m::Vec3 surface = m::Add(from, m::Scale(m::Sub(end, from), f));
        CHECK(Near(m::Add(end, ComeBack(from, to, 2, f)), surface));

        // Back at once, out again slowly.
        CHECK(Near(StepPush({ -1, 0, 0 }, { -5, 0, 0 }, 0.01f, 0.1f), m::Vec3{ -5, 0, 0 }));
        CHECK(Near(StepPush({ -5, 0, 0 }, { 0, 0, 0 }, 0.01f, 0.1f), m::Vec3{ -4.5f, 0, 0 }));
        CHECK(Near(StepPush({ -5, 0, 0 }, { 0, 0, 0 }, 1, 0.1f), m::Vec3{ 0, 0, 0 }));
        CHECK(Near(StepPush({ -5, 0, 0 }, { 0, 0, 0 }, 0.01f, 0), m::Vec3{ 0, 0, 0 }));

        // A bat's bound: centre 20 along, radius 22, so 42 from the grip.
        CHECK(Near(TipOfBound({ 0, 20, 0 }, 22), m::Vec3{ 0, 42, 0 }));
        CHECK(Near(TipOfBound({ 0, 0, 0 }, 5), m::Vec3{ 0, 5, 0 }));
        // [Physics] bWeaponLineFromMeshes: a blade's points reach 70 along the line though its bound reaches 144; none ahead, 0.
        const std::vector<std::vector<m::Vec3>> blade{ { { 0, -5, 0 }, { 1, 40, 2 } }, { { 0, 70, -3 }, { 2, 20, 0 } } };
        CHECK(Near(FarthestAlong(blade, { 0, 0, 0 }, { 0, 144, 0 }), 70));
        CHECK(Near(FarthestAlong({ { { 0, -5, 0 } } }, { 0, 0, 0 }, { 0, 144, 0 }), 0));
        CHECK(Near(FarthestAlong(blade, { 0, 0, 0 }, { 0, 0, 0 }), 0));
    }
    {
        // A rifle's parts: a barrel 30 long, a stock 20, a round 2, a triangle (too few points) and a receiver 12.
        const auto box = [](float a_x, float a_y, float a_z) {
            return std::vector<m::Vec3>{ { 0, 0, 0 }, { a_x, 0, 0 }, { 0, a_y, 0 }, { 0, 0, a_z }, { a_x, a_y, a_z } };
        };
        const std::vector<std::vector<m::Vec3>> parts{ box(1, 30, 1), box(3, 20, 6), box(0.5f, 2, 0.5f), { { 0, 0, 0 }, { 40, 0, 0 }, { 0, 40, 0 } }, box(3, 12, 4) };
        CHECK(Near(LongestSide(parts[1]), 20));
        CHECK(LongestSide({}) == 0);
        const auto all = BiggestParts(parts, 3, 8);
        CHECK(all.size() == 3 && all[0] == 0 && all[1] == 1 && all[2] == 4);
        const auto two = BiggestParts(parts, 3, 2);
        CHECK(two.size() == 2 && two[0] == 0 && two[1] == 1);
        CHECK(BiggestParts(parts, 50, 8).empty());
    }
    {   // [Physics] iWeaponHullDirections: a cube's 8 corners kept out of a grid through it; few points or 0 directions, all of them
        std::vector<ngvr::math::Vec3> grid;
        for (int x = 0; x <= 10; ++x)
            for (int y = 0; y <= 10; ++y)
                for (int z = 0; z <= 10; ++z) grid.push_back({ static_cast<float>(x), static_cast<float>(y), static_cast<float>(z) });
        const auto kept = ExtremePoints(grid, 256);
        int corners = 0;
        for (const auto& p : kept) {
            const bool onEdge = (p.x == 0 || p.x == 10) && (p.y == 0 || p.y == 10) && (p.z == 0 || p.z == 10);
            corners += onEdge ? 1 : 0;
        }
        CHECK(corners == 8);
        CHECK(kept.size() == 8);   // a cube's hull is its corners: every direction's furthest is one
        CHECK(ExtremePoints(grid, 0).size() == grid.size());
        const std::vector<ngvr::math::Vec3> few{ { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        CHECK(ExtremePoints(few, 16).size() == 4);
        // A sphere's points: each kept one is as far out as any (all on its hull), and a direction's furthest is found.
        std::vector<ngvr::math::Vec3> ball;
        for (int i = 0; i < 4000; ++i) {
            const float z = 1.0f - 2.0f * (i + 0.5f) / 4000.0f, r = std::sqrt(1 - z * z), a = 2.39996323f * i;
            ball.push_back({ 5 * r * std::cos(a), 5 * r * std::sin(a), 5 * z });
            ball.push_back({ 2 * r * std::cos(a), 2 * r * std::sin(a), 2 * z });   // inside: never kept
        }
        const auto out = ExtremePoints(ball, 128);
        CHECK(out.size() <= 128 && out.size() >= 100);
        for (const auto& p : out) CHECK(std::fabs(std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z) - 5.0f) < 1e-3f);
    }
    return 0;
}
