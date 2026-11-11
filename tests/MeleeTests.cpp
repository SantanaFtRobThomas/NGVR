// MeleeTests.cpp - swing speed, damage by speed, and one blow to a swing.
#include "MeleeLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

int main()
{
    using namespace ngvr::melee;
    namespace m = ngvr::math;
    {
        const Segment s{ { 0, 0, 0 }, { 0, 10, 0 } };
        CHECK(Near(Along(s, 0).y, 0));
        CHECK(Near(Along(s, 0.5f).y, 5));
        CHECK(Near(Along(s, 1).y, 10));
    }
    {
        const Segment was{ { 0, 0, 0 }, { 0, 10, 0 } };
        // The tip moved 2 in a tenth of a second.
        CHECK(Near(TipSpeed(was, { { 0, 0, 0 }, { 2, 10, 0 } }, 0.1f), 20));
        // The whole player moved that far: no swing at all.
        CHECK(Near(TipSpeed(Carried(was, { 2, 0, 0 }, {}, 0), { { 2, 0, 0 }, { 2, 10, 0 } }, 0.1f), 0));
        // No time gone: no speed, rather than infinity.
        CHECK(Near(TipSpeed(was, { { 0, 0, 0 }, { 2, 10, 0 } }, 0), 0));
        // A snap turn takes the bat round with you: a quarter turn anticlockwise about (0, 0, 0) from y to -x, which is no swing either.
        const float quarter = 3.14159265f / 2;
        const Segment turned = Carried(was, {}, {}, quarter);
        CHECK(Near(turned.b.x, -10));
        CHECK(Near(turned.b.y, 0));
        CHECK(Near(TipSpeed(turned, { { 0, 0, 0 }, { -10, 0, 0 } }, 0.01f), 0));
        // Round the pivot, not the world's origin.
        const Segment round = Carried(was, {}, { 0, 10, 0 }, quarter);
        CHECK(Near(round.b.x, 0));
        CHECK(Near(round.b.y, 10));
        // Walked and turned in one frame: walks first, then turns about where the camera is now.
        const Segment both = Carried(was, { 0, 5, 0 }, { 0, 5, 0 }, quarter);
        CHECK(Near(both.a.x, 0));
        CHECK(Near(both.a.y, 5));
        CHECK(Near(both.b.x, -10));
        CHECK(Near(both.b.y, 5));
    }
    {
        CHECK(Near(DamageScale(100, 100, 300, 0.5f, 1.5f), 0.5f));
        CHECK(Near(DamageScale(200, 100, 300, 0.5f, 1.5f), 1.0f));
        CHECK(Near(DamageScale(300, 100, 300, 0.5f, 1.5f), 1.5f));
        // Outside the range it stays at the ends.
        CHECK(Near(DamageScale(50, 100, 300, 0.5f, 1.5f), 0.5f));
        CHECK(Near(DamageScale(900, 100, 300, 0.5f, 1.5f), 1.5f));
        // A range of nothing doesn't divide by nothing.
        CHECK(Near(DamageScale(100, 100, 100, 0.5f, 1.5f), 1.5f));
    }
    {
        Cooldowns c;
        CHECK(c.Take(7, 10.0f, 0.5f));
        CHECK(!c.Take(7, 10.2f, 0.5f));    // the same swing, still passing through
        CHECK(c.Take(8, 10.2f, 0.5f));     // someone else in the way
        CHECK(c.Take(7, 10.6f, 0.5f));     // the next swing
    }
    {   // Joints sized to the skeleton: only off 1, and only where the middle joint shows the ragdoll's grown-up size.
        std::vector<float> unsized(15, 0.2f);
        unsized.push_back(0.23f);
        unsized.push_back(0.26f);                                  // sbj8's Sturges at 0.8: 17 joints 20 to 26 % apart
        CHECK(JointsWantSizing(unsized, 0.8f));
        CHECK(JointsWantSizing(unsized, 1.2f));
        CHECK(!JointsWantSizing(unsized, 1.0f));
        CHECK(!JointsWantSizing(unsized, 0.995f));                 // within kJointSizeLeast
        std::vector<float> sized(15, 0.01f);
        sized.push_back(0.11f);
        sized.push_back(0.29f);                                    // sized already: only the shoulders, with the pose
        CHECK(!JointsWantSizing(sized, 0.8f));
        CHECK(!JointsWantSizing({}, 0.8f));
        CHECK(JointsWantSizing({ 0.02f, 0.02f, 0.14f }, 0.98f));   // a raider of 0.98, its joints 2 % apart: sized, which is right
        CHECK(!JointsWantSizing({ 0.0f, 0.0f, 0.14f }, 0.98f));
    }
    std::printf("melee tests passed\n");
    return 0;
}
