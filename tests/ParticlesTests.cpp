// ParticlesTests.cpp - a particle sprite's axes without the head's roll: a level view is left alone, a rolled one comes back level, the
// view's own axis and handedness are kept, and near straight up or down the game's pair is kept.
#include "ParticlesLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::particles;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float tol = 1e-4f) { return std::fabs(a - b) <= tol; }
    bool Near(const math::Vec3& a, const math::Vec3& b, float tol = 1e-4f) { return Near(a.x, b.x, tol) && Near(a.y, b.y, tol) && Near(a.z, b.z, tol); }
    math::Vec3 Turn(const math::Vec3& a_v, const math::Vec3& a_axis, float a_deg)   // Rodrigues
    {
        const float r = a_deg * 3.14159265f / 180.0f, c = std::cos(r), s = std::sin(r);
        const math::Vec3 k = math::Normalized(a_axis);
        return math::Add(math::Add(math::Scale(a_v, c), math::Scale(math::Cross(k, a_v), s)), math::Scale(k, math::Dot(k, a_v) * (1 - c)));
    }
}

int main()
{
    // A view along +y, pitched 20 degrees up and turned 35 to the side: its level up and right.
    math::Vec3 view{ 0, 1, 0 }, up{ 0, 0, 1 };
    view = Turn(view, { 1, 0, 0 }, 20); up = Turn(up, { 1, 0, 0 }, 20);
    view = Turn(view, { 0, 0, 1 }, 35); up = Turn(up, { 0, 0, 1 }, 35);
    const math::Vec3 right = math::Cross(view, up);
    CHECK(Near(math::Normalized(math::Cross(up, right)), view));

    {   // Level: the same pair back.
        math::Vec3 u, r;
        UprightAxes(up, right, u, r);
        CHECK(Near(u, up));
        CHECK(Near(r, right));
    }
    for (float roll : { 30.0f, -30.0f, 75.0f, 170.0f }) {   // Rolled about the view: the level pair back, the view's axis kept.
        const math::Vec3 rolledUp = Turn(up, view, roll), rolledRight = Turn(right, view, roll);
        math::Vec3 u, r;
        UprightAxes(rolledUp, rolledRight, u, r);
        CHECK(Near(u, up, 1e-3f));
        CHECK(Near(r, right, 1e-3f));
        CHECK(Near(math::Normalized(math::Cross(u, r)), view, 1e-3f));
        CHECK(Near(math::Length(u), 1) && Near(math::Length(r), 1));
    }
    {   // Straight down, rolled: the game's pair, untouched.
        const math::Vec3 downView{ 0, 0, -1 }, downUp{ 0, 1, 0 };
        const math::Vec3 rolledUp = Turn(downUp, downView, 40), rolledRight = math::Cross(downView, rolledUp);
        math::Vec3 u, r;
        UprightAxes(rolledUp, rolledRight, u, r);
        CHECK(Near(u, rolledUp));
        CHECK(Near(r, rolledRight));
    }
    {   // In the fade (z 0.94, half way): between the two, still at right angles to the view and to each other.
        math::Vec3 steepView = math::Normalized({ 0, std::sqrt(1 - 0.94f * 0.94f), 0.94f });
        const math::Vec3 side{ 1, 0, 0 };
        const math::Vec3 steepUp = math::Normalized(math::Cross(side, steepView));
        const math::Vec3 rolledUp = Turn(steepUp, steepView, 40), rolledRight = math::Cross(steepView, rolledUp);
        math::Vec3 u, r;
        UprightAxes(rolledUp, rolledRight, u, r);
        CHECK(!Near(u, rolledUp, 1e-2f) && !Near(u, steepUp, 1e-2f));
        CHECK(Near(math::Dot(u, steepView), 0, 1e-3f) && Near(math::Dot(r, steepView), 0, 1e-3f) && Near(math::Dot(u, r), 0, 1e-3f));
    }
    std::printf("ParticlesTests: ok\n");
    return 0;
}
