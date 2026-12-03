// SeatTests.cpp - SeatLogic.h: the seat view's feet over the game's jumps, and bFadeIntoSitting's alpha.
#include "SeatLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }
static bool Near(const ngvr::math::Vec3& a, const ngvr::math::Vec3& b, float eps = 1e-3f) { return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps); }

int main()
{
    using ngvr::math::Vec3;
    namespace seat = ngvr::seat;
    {   // The first update shows where the view was, whatever the target; then the gap eases out at the speed given.
        seat::Glide g;
        const Vec3 from{ 4000, -1296, 0 }, target{ 4002.6f, -1294.3f, 0 };
        CHECK(Near(seat::Step(g, target, from, 0.011f, 70), from, 0.8f));
        Vec3 shown{};
        for (int i = 0; i < 20; ++i) shown = seat::Step(g, target, from, 0.011f, 70);
        CHECK(Near(shown, target));
    }
    {   // fur0's way in: the head as it was before the move, then 48 units on at once. The view doesn't jump, and the 48 ease out in
        // about 0.7 s at 70 units a second.
        seat::Glide g;
        const Vec3 from{ 4000, -1296.2f, 0 };
        Vec3 shown = seat::Step(g, { 4002.6f, -1294.3f, 0.0f }, from, 0.011f, 70);
        bool jumped = false;
        const Vec3 before = shown;
        shown = seat::Step(g, { 4004.6f, -1246.2f, 0.0f }, from, 0.011f, 70, &jumped);
        CHECK(jumped);
        CHECK(ngvr::math::Length(ngvr::math::Sub(shown, before)) < 1.0f);
        int updates = 0;
        while (ngvr::math::Length(g.offset) > 0 && updates < 1000) { shown = seat::Step(g, { 4004.6f, -1246.2f, 0.0f }, from, 0.011f, 70); ++updates; }
        CHECK(updates > 55 && updates < 70);   // 48 units at 0.77 units an update
        CHECK(Near(shown, { 4004.6f, -1246.2f, 0.0f }));
    }
    {   // fur0's way out: a stale frame 38 units off, then the head 2.2 units from the seated place. The view stays within a step of
        // the seated place through both, and only the 2.2 is left to ease out.
        seat::Glide g;
        const Vec3 seated{ 4002.8f, -1199.1f, -40.8f }, out{ 4001.5f, -1200.8f, -41.1f };
        seat::Step(g, seated, seated, 0.011f, 70);
        bool jumped = false;
        const Vec3 a = seat::Step(g, { 4003.2f, -1160.7f, -41 }, seated, 0.011f, 70, &jumped);
        CHECK(jumped && Near(a, seated, 0.8f));
        const Vec3 b = seat::Step(g, out, seated, 0.011f, 70, &jumped);
        CHECK(jumped);
        CHECK(Near(b, seated, 1.6f));
        CHECK(ngvr::math::Length(g.offset) < ngvr::math::Length(ngvr::math::Sub(seated, out)) + 0.8f);
        Vec3 shown = b;
        for (int i = 0; i < 5; ++i) shown = seat::Step(g, out, seated, 0.011f, 70);
        CHECK(Near(shown, out));
    }
    {   // The body's own movement, about a unit an update, is followed, not eased.
        seat::Glide g;
        Vec3 t{ 0, 0, 0 };
        seat::Step(g, t, t, 0.011f, 70);
        for (int i = 0; i < 50; ++i) {
            t.y -= 1.0f;
            bool jumped = true;
            CHECK(Near(seat::Step(g, t, t, 0.011f, 70, &jumped), t));
            CHECK(!jumped);
        }
    }
    {   // bFadeIntoSitting's alpha: out over the fade in phases 1 and 3, back in over it in 2 and 4, none at 0.
        CHECK(Near(seat::FadeAlpha(0, 5, 0.3f), 0));
        CHECK(Near(seat::FadeAlpha(1, 0.15f, 0.3f), 0.5f));
        CHECK(Near(seat::FadeAlpha(1, 1, 0.3f), 1));
        CHECK(Near(seat::FadeAlpha(2, 0, 0.3f), 1));
        CHECK(Near(seat::FadeAlpha(2, 0.3f, 0.3f), 0));
        CHECK(Near(seat::FadeAlpha(3, 0.075f, 0.3f), 0.25f));
        CHECK(Near(seat::FadeAlpha(4, 0.225f, 0.3f), 0.25f));
    }
    std::printf("SeatTests passed\n");
    return 0;
}
