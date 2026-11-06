// WellTests.cpp - a held magazine against the gun: pushed out of it, or taken up the well.
#include "WellLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::reload::well;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }
static bool Near(const Vec3& a, const Vec3& b, float e = 1e-3f) { return Near(a.x, b.x, e) && Near(a.y, b.y, e) && Near(a.z, b.z, e); }

// How far a point is from a segment.
static float FromSegment(const Vec3& p, const Vec3& a, const Vec3& b)
{
    float s = 0, t = 0;
    Nearest(p, p, a, b, s, t);
    return math::Length(math::Sub(p, Lerp(a, b, t)));
}

// The least distance between the magazine's length and a segment.
static float Apart(const Vec3& top, const Vec3& axis, float length, const Vec3& a, const Vec3& b)
{
    const Vec3 bottom = math::Add(top, math::Scale(math::Normalized(axis), length));
    float s = 0, t = 0;
    Nearest(top, bottom, a, b, s, t);
    return math::Length(math::Sub(Lerp(top, bottom, s), Lerp(a, b, t)));
}

static Vec3 Tilted(float degrees) { const float r = math::Rad(degrees); return { 0, std::sin(r), -std::cos(r) }; }   // down, leaning to the muzzle

int main()
{
    Gun g;
    g.top = { 0, 0, 0 };
    g.down = { 0, 0, -1 };
    g.length = 8;
    g.barrel = true;
    g.barrelFrom = { 0, -3, 2.5f };
    g.barrelTo = { 0, 10, 2.5f };
    const Vec3 mouth = math::Add(g.top, math::Scale(g.down, g.length)), gripBottom = mouth;

    {   // Nearest points: crossing segments meet in their middles; parallel ones take the first's start.
        float s = 0, t = 0;
        Nearest({ -1, 0, 0 }, { 1, 0, 0 }, { 0, -1, 1 }, { 0, 1, 1 }, s, t);
        CHECK(Near(s, 0.5f) && Near(t, 0.5f));
        Nearest({ 0, 0, 0 }, { 0, 0, 1 }, { 1, 0, 0 }, { 1, 0, 1 }, s, t);
        CHECK(Near(s, 0) && Near(t, 0));
        Nearest({ 0, 0, 0 }, { 0, 0, 1 }, { 1, 0, 5 }, { 1, 0, 6 }, s, t);   // past the end: end to start
        CHECK(Near(s, 1) && Near(t, 0));
        CHECK(Near(FromSegment({ 0, 0, 3 }, { 0, 0, 0 }, { 0, 0, 1 }), 2));
    }
    {   // Far from the gun: left where the hand has it.
        const Vec3 top{ 20, 0, -5 };
        const Placed p = Collide(g, top, g.down);
        CHECK(!p.inWell && p.pushed == 0 && Near(p.top, top));
        CHECK(Near(math::Column(p.turn, 0), { 1, 0, 0 }) && Near(math::Column(p.turn, 2), { 0, 0, 1 }));
    }
    {   // Lined up at the mouth, a little to one side: taken onto the well's line, not yet turned.
        const Placed p = Collide(g, { 1.8f, 0, -8.5f }, Tilted(10));
        CHECK(p.inWell && Near(p.top, { 0, 0, -8.5f }) && Near(p.depth, 8.5f));
        CHECK(Near(math::Mul(p.turn, Tilted(10)), Tilted(10)));
    }
    {   // Further in: straight on the line once it's straightenShare of its length in.
        const Placed p = Collide(g, { 0.5f, 0.3f, -4 }, Tilted(15));
        CHECK(p.inWell && Near(p.top, { 0, 0, -4 }) && Near(p.depth, 4));
        CHECK(Near(math::Mul(p.turn, Tilted(15)), g.down));
        // Half way to straight at half of that.
        const Placed half = Collide(g, { 0, 0, -(8 - 0.15f * 8) }, Tilted(10));
        CHECK(half.inWell);
        const Vec3 turned = math::Mul(half.turn, Tilted(10));
        CHECK(Near(std::acos(math::Dot(turned, g.down)), math::Rad(5), 1e-2f));
    }
    {   // Pushed past the seat: it stops seated.
        const Placed p = Collide(g, { 0, 0, 1 }, g.down);
        CHECK(p.inWell && Near(p.depth, 0) && Near(p.top, g.top));
    }
    {   // Past the mouth it may lean twice as far and stay in; at the mouth that lean keeps it out.
        CHECK(Collide(g, { 0, 0, -3 }, Tilted(30)).inWell);
        CHECK(!Collide(g, { 0, 0, -8.5f }, Tilted(30)).inWell);
    }
    {   // Against the grip's side, lined up, from beside it: pushed off, never caught, even pushed right through.
        const Memory beside{ true, false, { 2.5f, 0, -4 } };
        Placed p = Collide(g, { 1.8f, 0, -4 }, g.down, beside);
        CHECK(!p.inWell && p.pushed > 0 && Near(p.top, { 2.0f, 0, -4 }));
        CHECK(Apart(p.top, g.down, g.length, g.top, gripBottom) >= g.gripRadius + g.magazineRadius - 1e-3f);
        p = Collide(g, { 0.3f, 0, -4 }, g.down, Remember(p));     // on the well's line, but not by its mouth
        CHECK(!p.inWell && Near(p.top, { 2.0f, 0, -4 }));
        p = Collide(g, { -0.5f, 0, -4 }, g.down, Remember(p));    // past it: back out on the side it came from
        CHECK(!p.inWell && Near(p.top, { 2.0f, 0, -4 }));
        p = Collide(g, { -3.0f, 0, -4 }, g.down, Remember(p));    // right through the grip in one step: still held on that side
        CHECK(!p.inWell && Near(p.top, { 2.0f, 0, -4 }));
        const Placed gone = Collide(g, { -4.5f, 0, -4 }, g.down, Remember(p));   // further than twice the reach: the hand takes it
        CHECK(gone.pushed == 0 && Near(gone.top, { -4.5f, 0, -4 }));
        const Placed under = Collide(g, { -3.0f, 0, -12 }, g.down, Remember(p));   // round the grip's end: nothing in the way
        CHECK(under.pushed == 0 && Near(under.top, { -3.0f, 0, -12 }));
        // Knowing nothing, a top that near the line is taken in.
        CHECK(Collide(g, { 1.8f, 0, -4 }, g.down).inWell);
    }
    {   // From below the mouth, in one step up to the middle of the grip: in the well.
        const Memory below{ true, false, { 0.3f, 0, -9 } };
        Placed p = Collide(g, { 0.4f, 0, -3 }, g.down, below);
        CHECK(p.inWell && Near(p.top, { 0, 0, -3 }));
        // In it, the hand can wander twice the catch off the line and it stays; further, and it's out.
        CHECK(Collide(g, { 3.5f, 0, -3 }, g.down, Remember(p)).inWell);
        CHECK(!Collide(g, { 4.5f, 0, -3 }, g.down, Remember(p)).inWell);
        CHECK(!Collide(g, { 3.5f, 0, -3 }, g.down, below).inWell);
    }
    {   // Turned across at the mouth: it can't go in, and is kept off the grip's end.
        CHECK(Collide(g, { -1, 0, -8.5f }, { 1, 0, 0 }).degrees > 89);
        const Vec3 across{ 1, 0, 0 };
        const Placed p = Collide(g, { -1, 0, -8.5f }, across);
        CHECK(!p.inWell && p.pushed > 0);
        CHECK(Apart(p.top, across, g.length, g.top, gripBottom) >= g.gripRadius + g.magazineRadius - 1e-3f);
    }
    {   // Into the slide from the side: pushed out of it, and not into the grip.
        const Vec3 across{ 1, 0, 0 };
        const Placed p = Collide(g, { -4, 5, 2.2f }, across);
        CHECK(!p.inWell && p.pushed > 0);
        CHECK(Apart(p.top, across, g.length, g.barrelFrom, g.barrelTo) >= g.barrelRadius + g.magazineRadius - 1e-3f);
    }
    {   // Right on the gun's line, parallel: pushed out sideways, whichever way.
        const Placed p = Collide(g, { 0, -2, 2.5f }, { 0, 1, 0 });
        CHECK(p.pushed > 0);
        CHECK(Apart(p.top, { 0, 1, 0 }, g.length, g.barrelFrom, g.barrelTo) >= g.barrelRadius + g.magazineRadius - 1e-3f);
    }
    (void)mouth;
    std::printf("WellTests passed\n");
    return 0;
}
