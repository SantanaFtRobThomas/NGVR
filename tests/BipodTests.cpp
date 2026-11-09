// BipodTests.cpp - the bipod's latch, its aim about the point it rests on, and its way back.
#include "BipodLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    namespace math = ngvr::math;
    using namespace ngvr::bipod;
    using ngvr::hands::Xform;
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }
    bool Near(const math::Vec3& a, const math::Vec3& b, float e = 1e-3f) { return Near(a.x, b.x, e) && Near(a.y, b.y, e) && Near(a.z, b.z, e); }
    bool Near(const Xform& a, const Xform& b, float e = 1e-3f)
    {
        for (int i = 0; i < 3; ++i) if (!Near(math::Column(a.r, i), math::Column(b.r, i), e)) return false;
        return Near(a.t, b.t, e) && Near(a.s, b.s, e);
    }

    // A gun along y, its palm at its origin, resting 30 units ahead of the palm and 3 below the barrel.
    struct Scene { Xform gun; math::Vec3 anchor{ 0, 130, 97 }; math::Vec3 grip{}; };

    void Latches()
    {
        Scene sc;
        sc.gun.t = { 0, 100, 100 };
        Rest rest;
        CHECK(Latch(rest, sc.gun, {}, sc.anchor, sc.grip, 0.25f));
        CHECK(rest.latched && Near(rest.support, math::Vec3{ 0, 30, -3 }));
        CHECK(Near(Rested(rest, sc.gun, 0.25f), sc.gun));   // not moved: it stays as it latched
        // The palm on the point it rests on gives no aim.
        Rest none;
        CHECK(!Latch(none, sc.gun, {}, sc.gun.t, sc.grip, 0.25f) && !none.latched);
        // Drawn pushed back from a wall as it latched: the controllers' gun unmoved is no pull, and moving it 20 right moves the palm on the
        // line as it would have from the gun as drawn.
        Rest pushed;
        const math::Vec3 push{ 0, -15, 0 };
        Xform drawn = sc.gun;
        drawn.t = math::Add(sc.gun.t, push);
        CHECK(Latch(pushed, sc.gun, push, sc.anchor, sc.grip, 0.25f));
        CHECK(Near(pushed.capture, drawn) && Near(pushed.support, math::Vec3{ 0, 45, -3 }));
        const Xform still = Rested(pushed, sc.gun, 0.25f);
        CHECK(Near(still, drawn) && Near(PulledOff(pushed, sc.gun, still), 0));
        Xform right = sc.gun;
        right.t.x += 20;
        const Xform swung = Rested(pushed, right, 0.25f);
        CHECK(Near(ngvr::hands::Apply(swung, pushed.support), sc.anchor));
        CHECK(Near(math::Normalized(math::Sub(ngvr::hands::Apply(swung, sc.grip), sc.anchor)), math::Normalized(math::Sub(math::Add(right.t, push), sc.anchor)), 1e-4f));
    }

    void Aims()
    {
        Scene sc;
        sc.gun.t = { 0, 100, 100 };
        Rest rest;
        Latch(rest, sc.gun, {}, sc.anchor, sc.grip, 0.25f);
        // The hand 20 to the right: the point stays, the palm lies on the line to the hand, as far from the point as it was; the barrel
        // swings left about the point.
        Xform wanted = sc.gun;
        wanted.t.x += 20;
        const Xform r = Rested(rest, wanted, 0.25f);
        CHECK(Near(ngvr::hands::Apply(r, rest.support), sc.anchor));
        const math::Vec3 palm = ngvr::hands::Apply(r, sc.grip);
        CHECK(Near(math::Normalized(math::Sub(palm, sc.anchor)), math::Normalized(math::Sub(wanted.t, sc.anchor)), 1e-4f));
        CHECK(Near(math::Length(math::Sub(palm, sc.anchor)), math::Length(math::Sub(sc.gun.t, sc.anchor))));
        CHECK(math::Column(r.r, 1).x < -0.3f);
        // Pulled back along the line by 10: 10 off.
        Xform back = sc.gun;
        back.t = math::Add(sc.gun.t, math::Scale(math::Normalized(math::Sub(sc.gun.t, sc.anchor)), 10));
        CHECK(Near(PulledOff(rest, back, Rested(rest, back, 0.25f)), 10, 1e-3f));
        // The palm onto the point: where it was last.
        Xform onIt = sc.gun;
        onIt.t = sc.anchor;
        CHECK(Near(Rested(rest, onIt, 0.25f), Rested(rest, back, 0.25f)));
    }

    void Delta()
    {
        Xform free;
        free.t = { 5, 6, 7 };
        free.r = math::FromColumns({ 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 });
        Xform rested;
        rested.t = { 1, 2, 3 };
        rested.r = math::FromColumns({ 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 });
        const Xform d = DeltaOf(free, rested);
        CHECK(Near(ngvr::hands::Compose(free, d), rested));
        // Moved only: the same delta puts it in the moved frame.
        Xform moved = free;
        moved.t.z += 50;
        Xform movedRested = rested;
        movedRested.t.z += 50;
        CHECK(Near(ngvr::hands::Compose(moved, d), movedRested));
        // Easing off: all of it, none of it, and part way.
        CHECK(Near(EaseOff(d, 0), d) && Near(EaseOff(d, 1), Xform{}));
        const Xform half = EaseOff(d, 0.5f);
        CHECK(Near(half.t, math::Scale(d.t, 0.5f)));
    }

    void Finds()
    {
        Under under[4];
        under[0] = { true, 4.0f, { 0, 0, 0 } };
        under[1] = { true, 1.5f, { 0, 1, 0 } };
        under[2] = { false, 0, {} };
        under[3] = { true, -3.0f, { 0, 3, 0 } };   // too far into it
        CHECK(RestsOn(under, -2.5f, 3.0f) == 1);
        CHECK(RestsOn(under, -2.5f, 1.0f) == -1);
        under[3].gap = -1;
        CHECK(RestsOn(under, -2.5f, 3.0f) == 3);
    }
}

int main()
{
    Latches();
    Aims();
    Delta();
    Finds();
    std::printf("BipodTests passed\n");
    return 0;
}
