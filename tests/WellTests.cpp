#include "WellLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::reload::well;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }
static bool Near(const Vec3& a, const Vec3& b, float e = 1e-3f) { return Near(a.x, b.x, e) && Near(a.y, b.y, e) && Near(a.z, b.z, e); }

static float FromSegment(const Vec3& p, const Vec3& a, const Vec3& b)
{
    float s = 0, t = 0;
    Nearest(p, p, a, b, s, t);
    return math::Length(math::Sub(p, Lerp(a, b, t)));
}

static float Apart(const Vec3& top, const Vec3& axis, float length, const Vec3& a, const Vec3& b)
{
    const Vec3 bottom = math::Add(top, math::Scale(math::Normalized(axis), length));
    float s = 0, t = 0;
    Nearest(top, bottom, a, b, s, t);
    return math::Length(math::Sub(Lerp(top, bottom, s), Lerp(a, b, t)));
}

static Vec3 Tilted(float degrees) { const float r = math::Rad(degrees); return { 0, std::sin(r), -std::cos(r) }; }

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

    {
        float s = 0, t = 0;
        Nearest({ -1, 0, 0 }, { 1, 0, 0 }, { 0, -1, 1 }, { 0, 1, 1 }, s, t);
        CHECK(Near(s, 0.5f) && Near(t, 0.5f));
        Nearest({ 0, 0, 0 }, { 0, 0, 1 }, { 1, 0, 0 }, { 1, 0, 1 }, s, t);
        CHECK(Near(s, 0) && Near(t, 0));
        Nearest({ 0, 0, 0 }, { 0, 0, 1 }, { 1, 0, 5 }, { 1, 0, 6 }, s, t);
        CHECK(Near(s, 1) && Near(t, 0));
        CHECK(Near(FromSegment({ 0, 0, 3 }, { 0, 0, 0 }, { 0, 0, 1 }), 2));
    }
    {
        const Vec3 top{ 20, 0, -5 };
        const Placed p = Collide(g, top, g.down);
        CHECK(!p.inWell && p.pushed == 0 && Near(p.top, top));
        CHECK(Near(math::Column(p.turn, 0), { 1, 0, 0 }) && Near(math::Column(p.turn, 2), { 0, 0, 1 }));
    }
    {
        const Placed p = Collide(g, { 1.8f, 0, -8.5f }, Tilted(10));
        CHECK(p.inWell && Near(p.top, { 0, 0, -8.5f }) && Near(p.depth, 8.5f));
        CHECK(Near(math::Mul(p.turn, Tilted(10)), Tilted(10)));
    }
    {
        const Placed p = Collide(g, { 0.5f, 0.3f, -4 }, Tilted(15));
        CHECK(p.inWell && Near(p.top, { 0, 0, -4 }) && Near(p.depth, 4));
        CHECK(Near(math::Mul(p.turn, Tilted(15)), g.down));
        const Placed half = Collide(g, { 0, 0, -(8 - 0.15f * 8) }, Tilted(10));
        CHECK(half.inWell);
        const Vec3 turned = math::Mul(half.turn, Tilted(10));
        CHECK(Near(std::acos(math::Dot(turned, g.down)), math::Rad(5), 1e-2f));
    }
    {
        const Placed p = Collide(g, { 0, 0, 1 }, g.down);
        CHECK(p.inWell && Near(p.depth, 0) && Near(p.top, g.top));
    }
    {
        CHECK(Collide(g, { 0, 0, -3 }, Tilted(30)).inWell);
        CHECK(!Collide(g, { 0, 0, -8.5f }, Tilted(30)).inWell);
    }
    {
        const Memory beside{ true, false, { 2.5f, 0, -4 } };
        Placed p = Collide(g, { 1.8f, 0, -4 }, g.down, beside);
        CHECK(!p.inWell && p.pushed > 0 && Near(p.top, { 2.0f, 0, -4 }));
        CHECK(Apart(p.top, g.down, g.length, g.top, gripBottom) >= g.gripRadius + g.magazineRadius - 1e-3f);
        p = Collide(g, { 0.3f, 0, -4 }, g.down, Remember(p));
        CHECK(!p.inWell && Near(p.top, { 2.0f, 0, -4 }));
        p = Collide(g, { -0.5f, 0, -4 }, g.down, Remember(p));
        CHECK(!p.inWell && Near(p.top, { 2.0f, 0, -4 }));
        p = Collide(g, { -3.0f, 0, -4 }, g.down, Remember(p));
        CHECK(!p.inWell && Near(p.top, { 2.0f, 0, -4 }));
        const Placed gone = Collide(g, { -4.5f, 0, -4 }, g.down, Remember(p));
        CHECK(gone.pushed == 0 && Near(gone.top, { -4.5f, 0, -4 }));
        const Placed under = Collide(g, { -3.0f, 0, -12 }, g.down, Remember(p));
        CHECK(under.pushed == 0 && Near(under.top, { -3.0f, 0, -12 }));
        CHECK(Collide(g, { 1.8f, 0, -4 }, g.down).inWell);
    }
    {
        const Memory below{ true, false, { 0.3f, 0, -9 } };
        Placed p = Collide(g, { 0.4f, 0, -3 }, g.down, below);
        CHECK(p.inWell && Near(p.top, { 0, 0, -3 }));
        CHECK(Collide(g, { 3.5f, 0, -3 }, g.down, Remember(p)).inWell);
        CHECK(!Collide(g, { 4.5f, 0, -3 }, g.down, Remember(p)).inWell);
        CHECK(!Collide(g, { 3.5f, 0, -3 }, g.down, below).inWell);
    }
    {
        CHECK(Collide(g, { -1, 0, -8.5f }, { 1, 0, 0 }).degrees > 89);
        const Vec3 across{ 1, 0, 0 };
        const Placed p = Collide(g, { -1, 0, -8.5f }, across);
        CHECK(!p.inWell && p.pushed > 0);
        CHECK(Apart(p.top, across, g.length, g.top, gripBottom) >= g.gripRadius + g.magazineRadius - 1e-3f);
    }
    {
        const Vec3 across{ 1, 0, 0 };
        const Placed p = Collide(g, { -4, 5, 2.2f }, across);
        CHECK(!p.inWell && p.pushed > 0);
        CHECK(Apart(p.top, across, g.length, g.barrelFrom, g.barrelTo) >= g.barrelRadius + g.magazineRadius - 1e-3f);
    }
    {
        const Placed p = Collide(g, { 0, -2, 2.5f }, { 0, 1, 0 });
        CHECK(p.pushed > 0);
        CHECK(Apart(p.top, { 0, 1, 0 }, g.length, g.barrelFrom, g.barrelTo) >= g.barrelRadius + g.magazineRadius - 1e-3f);
    }
    (void)mouth;

    const Mat3 none = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
    {
        const Mat3 quarter = math::FromColumns({ 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 });
        const Box3 b = BoxOf({ 0, -1, -2 }, { 2, 1, 2 }, quarter, { 10, 0, 0 });
        CHECK(Near(b.centre, { 10, 1, 0 }) && Near(b.half, { 1, 1, 2 }));
        CHECK(Near(Reach(b, { 1, 0, 0 }), 1) && Near(Reach(b, { 0, 0, 1 }), 2));
    }
    {
        const Box3 a = BoxOf({ -1, -1, -1 }, { 1, 1, 1 }, none, {});
        CHECK(!Overlap(a, BoxOf({ -1, -1, -1 }, { 1, 1, 1 }, none, { 2.1f, 0, 0 })));
        CHECK(Overlap(a, BoxOf({ -1, -1, -1 }, { 1, 1, 1 }, none, { 1.9f, 0.5f, 0 })));
        const Mat3 turned = arm::TurnBetween({ 1, 0, 0 }, math::Normalized({ 1, 1, 0 }));
        // at 45 degrees about z, its edge reaches sqrt(2) along x: clear at 2.5, in at 2.3
        CHECK(!Overlap(a, BoxOf({ -1, -1, -1 }, { 1, 1, 1 }, turned, { 2.5f, 0, 0 })));
        CHECK(Overlap(a, BoxOf({ -1, -1, -1 }, { 1, 1, 1 }, turned, { 2.3f, 0, 0 })));
    }
    {
        const Box3 g0 = BoxOf({ -1, -3, -3 }, { 1, 3, 3 }, none, {});
        const Box3 m = BoxOf({ -0.5f, -0.5f, -0.5f }, { 0.5f, 0.5f, 0.5f }, none, { -0.4f, 0, 0 });
        const Vec3 least = PushOut(m, g0, nullptr, 0.1f);
        CHECK(Near(least, { -1.2f, 0, 0 }));                                                   // out the near side, x, the thin way
        const Box3 wasRight = BoxOf({ -0.5f, -0.5f, -0.5f }, { 0.5f, 0.5f, 0.5f }, none, { 1.6f, 0, 0 });
        const Vec3 back = PushOut(m, g0, &wasRight, 0.1f);
        CHECK(Near(back, { 2.0f, 0, 0 }));                                                     // out on the right where it was, though left is nearer
        CHECK(Near(PushOut(BoxOf({ -0.5f, -0.5f, -0.5f }, { 0.5f, 0.5f, 0.5f }, none, { 5, 0, 0 }), g0, &wasRight, 0.1f), {}));
    }

    const Box3 parts[2] = {
        BoxOf({ -1.6f, -2.5f, -7 }, { 1.6f, 2.5f, 0 }, none, {}),
        BoxOf({ -1.5f, -3, 0 }, { 1.5f, 13, 6 }, none, {}),
    };
    Gun b = g;
    b.barrel = false;
    b.parts = parts;
    b.partCount = 2;
    b.magazineLo = { -1, -1.5f, -7.5f };
    b.magazineHi = { 1, 1.5f, 7.5f };
    b.length = 15;   // seated to clear of the mouth: its whole length
    b.gap = 0.1f;
    b.letGo = 14;
    const auto apartFromGun = [&](const Vec3& a_top, const Mat3& a_turn) {
        const Box3 m = BoxOf(b.magazineLo, b.magazineHi, a_turn, a_top);
        return !Overlap(m, parts[0]) && !Overlap(m, parts[1]);
    };
    const auto sweep = [&](Memory& a_mem, const Vec3& a_from, const Vec3& a_to, int a_frames, const Mat3& a_turn, bool& a_everIn, bool& a_everInside) {
        Placed p;
        for (int f = 1; f <= a_frames; ++f) {
            p = CollideTurned(b, Lerp(a_from, a_to, static_cast<float>(f) / a_frames), a_turn, a_mem);
            a_mem = Remember(p);
            a_everIn = a_everIn || p.inWell;
            a_everInside = a_everInside || (!p.inWell && !apartFromGun(p.top, p.placedTurn));
        }
        return p;
    };
    {
        const Placed p = CollideTurned(b, { 20, 0, -5 }, none);
        CHECK(!p.inWell && p.pushed == 0 && Near(p.top, { 20, 0, -5 }));
    }
    {
        Memory mem;
        bool in = false, inside = false;
        Placed p = sweep(mem, { 6, 0, -4 }, { 6, 0, -4 }, 1, none, in, inside);
        CHECK(Near(p.top, { 6, 0, -4 }));
        p = sweep(mem, { 6, 0, -4 }, { -5, 0, -4 }, 40, none, in, inside);
        CHECK(!in && !inside);
        CHECK(Near(p.top.x, 1.6f + 1 + 0.1f, 2e-3f) && Near(p.top.z, -4));   // against the grip's side, the gap kept
        p = sweep(mem, { -5, 0, -4 }, { -10, 0, -4 }, 10, none, in, inside);
        CHECK(Near(p.top.x, 2.7f, 2e-3f) && !inside);
        p = sweep(mem, { -10, 0, -4 }, { -12, 0, -4 }, 4, none, in, inside);
        CHECK(Near(p.top, { -12, 0, -4 }) && p.pushed == 0);
    }
    {
        Memory mem;
        bool in = false, inside = false;
        Placed p = sweep(mem, { 6, 0, -4 }, { 6, 0, -4 }, 1, none, in, inside);
        p = sweep(mem, { 6, 0, -4 }, { 6, 0, -26 }, 30, none, in, inside);
        p = sweep(mem, { 6, 0, -26 }, { -5, 0, -26 }, 30, none, in, inside);
        p = sweep(mem, { -5, 0, -26 }, { -5, 0, -4 }, 30, none, in, inside);
        CHECK(!in && !inside && Near(p.top, { -5, 0, -4 }) && p.pushed == 0);
    }
    {
        Memory mem;
        bool in = false, inside = false;
        Placed p = sweep(mem, { 0.5f, 0, -30 }, { 0.5f, 0, -30 }, 1, none, in, inside);
        p = sweep(mem, { 0.5f, 0, -30 }, { 0.3f, 0, 0 }, 60, none, in, inside);
        CHECK(p.inWell && Near(p.depth, 0) && Near(p.top, b.top));
        CHECK(!inside);
    }
    {
        Memory mem;
        bool in = false, inside = false;
        Placed p = sweep(mem, { 2.4f, 0, -30 }, { 2.4f, 0, -30 }, 1, none, in, inside);
        p = sweep(mem, { 2.4f, 0, -30 }, { 2.4f, 0, -10 }, 40, none, in, inside);
        CHECK(!in && !inside);
        CHECK(Near(p.top.z, -7 - 7.5f - 0.1f, 2e-3f) && Near(p.top.x, 2.4f));   // its top under the grip's end
        p = sweep(mem, { 2.4f, 0, -10 }, { 1.0f, 0, -10 }, 8, none, in, inside);
        CHECK(p.inWell && Near(p.top, { 0, 0, -10 }));
        p = sweep(mem, { 1.0f, 0, -10 }, { 8.0f, 0, -10 }, 10, none, in, inside);
        CHECK(p.inWell && Near(p.top, { 0, 0, -10 }));
        p = sweep(mem, { 8.0f, 0, -10 }, { 8.0f, 0, -20 }, 20, none, in, inside);
        CHECK(!p.inWell && !inside);
    }
    {
        Memory mem;
        bool in = false, inside = false;
        Placed p = sweep(mem, { 3, 0, -4 }, { 3, 0, -4 }, 1, none, in, inside);
        CHECK(Near(p.top, { 3, 0, -4 }));
        const Mat3 lying = arm::TurnBetween({ 0, 0, -1 }, { -1, 0, 0 });
        p = CollideTurned(b, { 3, 0, -4 }, lying, mem);
        CHECK(!p.inWell && apartFromGun(p.top, p.placedTurn) && p.top.x > 3);
    }
    {
        const Box3 block[1] = { BoxOf({ -10, -10, -10 }, { 10, 10, 10 }, none, {}) };
        Gun big = b;
        big.parts = block;
        big.partCount = 1;
        big.letGo = 14;
        Memory mem;
        Placed p;
        for (int f = 0; f <= 20; ++f) { p = CollideTurned(big, { 30.0f - 1.5f * f, 0, 0 }, none, mem); mem = Remember(p); }
        CHECK(Near(p.top.x, 10 + 1 + 0.1f, 2e-3f) && !Overlap(BoxOf(big.magazineLo, big.magazineHi, none, p.top), block[0]));
        p = CollideTurned(big, { -9, 0, 0 }, none, mem);
        CHECK(Near(p.top.x, 11.1f, 2e-3f));
        mem = Remember(p);
        p = CollideTurned(big, { -25, 0, 0 }, none, mem);
        CHECK(Near(p.top, { -25, 0, 0 }));
    }
    {
        const Placed p = Collide(b, { 20, 0, -5 }, { 0, 0, -1 });
        CHECK(Near(p.top, { 20, 0, -5 }) && Near(math::Column(p.placedTurn, 2), { 0, 0, 1 }));
    }
    {
        CHECK(PullBack(3, 3, 15) == 3);
        CHECK(std::fabs(PullBack(9, 3, 15) - 1.5f) < 1e-5f);
        CHECK(PullBack(15, 3, 15) == 0 && PullBack(40, 3, 15) == 0);
        CHECK(PullBack(1, 3, 15) == 1 && PullBack(-4, 3, 15) == -4);
        CHECK(PullBack(5, 0, 15) == 0 && PullBack(5, 3, 0) == 0 && PullBack(5, 16, 15) == 0);
        CHECK(PullBack(-7, -7, 15) == -7);
        CHECK(PullBack(15, -7, 15) == 0 && PullBack(20, -7, 15) == 0);
        CHECK(std::fabs(PullBack(4, -7, 15) - -3.5f) < 1e-5f);
        CHECK(PullBack(-9, -7, 15) == -9);
        for (const float offset : { 3.0f, -7.0f, 10.0f, -10.0f }) {
            float last = 0;
            for (float a = -15; a < 30; a += 0.25f) {
                const float at = a - PullBack(a, offset, 15);
                CHECK(at >= 0 && at >= last - 1e-5f);
                last = at;
            }
            CHECK(PullBack(15, offset, 15) == 0);
        }
        const Memory m = Seated({ 1, 2, 3 }, math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }));
        CHECK(m.known && m.inWell && m.top.z == 3);
    }
    {   // the Minigun drum's measured box, along the way its reload takes it out: back and up
        const Vec3 lo{ -14.45f, -0.78f, -14.45f }, hi{ 14.45f, 23.24f, 14.45f };
        const Vec3 way = math::Normalized({ 0.06f, -0.86f, 0.51f });
        CHECK(std::abs(ExtentAlong(lo, hi, way) - 37.07f) < 0.1f);                     // not the diagonal's dot, 4.2
        CHECK(std::abs(ExtentAlong(lo, hi, { 0, 0, -1 }) - 28.9f) < 1e-3f);
        CHECK(std::abs(ExtentAlong(lo, hi, math::Normalized({ 0.71f, 0, 0.71f })) - 40.87f) < 0.1f);   // the Baseball Launcher's way, signs alike
    }
    {
        CHECK(Near(FarthestFace({ -0.45f, -2.78f, -14.95f }, { 0.59f, 2.83f, 3.86f }), kOwnDown));     // the Nail Gun's, as the 10mm's
        CHECK(Near(FarthestFace({ -1.15f, -2.55f, -10.98f }, { 1.17f, 7.19f, 2.32f }), kOwnDown));     // the Handmade's, curved forward
        CHECK(Near(FarthestFace({ -4.55f, -3.65f, -10.33f }, { 4.87f, 3.48f, -0.49f }), kOwnDown));    // the Chinese Grenade Launcher's
        CHECK(Near(FarthestFace({ -3.78f, -2.49f, -0.76f }, { 2.74f, 2.50f, 0.62f }), { -1, 0, 0 }));  // the Pipe's short straight one
        CHECK(Near(FarthestFace({ -9.20f, -2.49f, -0.76f }, { 2.74f, 2.50f, 0.62f }), { -1, 0, 0 }));  // the Pipe's large one
        CHECK(Near(FarthestFace({ -2.53f, -3.0f, -9.22f }, { 6.47f, 3.0f, 0.57f }), kOwnDown));        // the Pipe's drum, under the receiver
        CHECK(Near(FarthestFace({ -1, -1, -1 }, { 1, 1, 1 }), kOwnDown));
    }
    {
        CHECK(Near(HeldPoint(5, { -0.45f, -2.78f, -14.95f }, { 0.59f, 2.83f, 3.86f }), { 0, 0, 0 }));      // the 10mm's: in it
        CHECK(Near(HeldPoint(5, { -4.55f, -3.65f, -10.33f }, { 4.87f, 3.48f, -0.49f }), { 0, 0, 0 }));     // the Chinese Grenade Launcher's: 0.49 above it
        CHECK(Near(HeldPoint(5, { -0.9f, -19.57f, -11.47f }, { 1.0f, -15.62f, 2.37f }), { 0.05f, -17.595f, -4.55f }));   // the Steyr AUG's: 15.62 in front
        CHECK(Near(HeldPoint(5, { -1.5f, -35.07f, -7.2f }, { 1.5f, -25.59f, 0.95f }), { 0, -30.33f, -3.125f }));         // the BR55's: 25.59
        CHECK(Near(HeldPoint(5, { 3, 4, -1 }, { 4, 5, 1 }), { 0, 0, 0 }));
        CHECK(Near(HeldPoint(5, { 3, 4.1f, -1 }, { 4, 5, 1 }), { 3.5f, 4.55f, 0 }));
        CHECK(Near(HeldPoint(0, { -0.9f, -19.57f, -11.47f }, { 1.0f, -15.62f, 2.37f }), { 0, 0, 0 }));
    }
    {
        Gun below;
        below.length = 8;
        const Mat3 level = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const Placed fromBelow = CollideTurned(below, { 0.5f, 0, -6 }, level);
        CHECK(fromBelow.inWell && Near(fromBelow.along, 6) && Near(fromBelow.aside, 0.5f) && Near(fromBelow.degrees, 0));
        Gun side = below;
        side.down = { -1, 0, 0 };
        side.ownDown = { -1, 0, 0 };
        const Placed fromSide = CollideTurned(side, { -6, 0, -0.5f }, level);
        CHECK(fromSide.inWell && Near(fromSide.along, fromBelow.along) && Near(fromSide.aside, fromBelow.aside) && Near(fromSide.degrees, fromBelow.degrees));
        CHECK(Near(fromSide.top, { -6, 0, 0 }));
        const Placed byAxis = Collide(side, { -6, 0, -0.5f }, { -1, 0, 0 });
        CHECK(byAxis.inWell && Near(byAxis.degrees, 0));
        Gun wrong = side;
        wrong.ownDown = kOwnDown;
        const Placed wrongWay = CollideTurned(wrong, { -6, 0, -0.5f }, level);
        CHECK(!wrongWay.inWell && Near(wrongWay.degrees, 90));
    }
    {
        CHECK(RoundAxis({ -3.66f, -0.44f, -3.63f }, { 3.61f, 12.87f, 3.59f }, 0.1f) == 1);
        CHECK(RoundAxis({ -2.72f, -2.71f, -7.14f }, { 2.72f, 2.71f, 7.14f }, 0.1f) == 2);
        CHECK(RoundAxis({ -0.6f, -1.9f, -14.95f }, { 0.6f, 1.9f, 3.86f }, 0.1f) == -1);
        CHECK(RoundAxis({ -1, -1, -1 }, { 1, 1, 1 }, 0.1f) == -1);
    }
    {
        Gun tank;
        tank.length = 8;
        tank.down = { 1, 0, 0 };
        tank.ownDown = { 1, 0, 0 };
        const float r = math::Rad(90);
        const Mat3 rolled = math::FromColumns({ std::cos(r), 0, -std::sin(r) }, { 0, 1, 0 }, { std::sin(r), 0, std::cos(r) });
        const Vec3 at{ 5, 0, 0.3f };
        const Placed as = CollideTurned(tank, at, rolled);
        CHECK(!as.inWell && Near(as.degrees, 90));
        Mat3 turn = rolled;
        Vec3 origin = at;
        CHECK(RollToWell({ 0, 1, 0 }, tank.ownDown, { 0, 6, 0 }, tank.down, { 0, 1, 0 }, false, turn, origin));
        CHECK(Near(math::Mul(turn, tank.ownDown), tank.down) && Near(math::Mul(turn, Vec3{ 0, 1, 0 }), { 0, 1, 0 }));
        CHECK(Near(origin, at));
        const Placed taken = CollideTurned(tank, origin, turn);
        CHECK(taken.inWell && Near(taken.degrees, 0));
        const Mat3 back = math::Mul(rolled, math::FromColumns({ 1, 0, 0 }, { 0, -1, 0 }, { 0, 0, -1 }));
        Mat3 t2 = back;
        Vec3 o2{ 5, 12, 0 };
        CHECK(RollToWell({ 0, 1, 0 }, tank.ownDown, { 0, 6, 0 }, tank.down, { 0, 1, 0 }, true, t2, o2));
        CHECK(Near(math::Mul(t2, Vec3{ 0, 1, 0 }), { 0, 1, 0 }) && Near(math::Mul(t2, tank.ownDown), tank.down));
        CHECK(Near(o2, { 5, 0, 0 }));
        Mat3 t3 = back;
        Vec3 o3{ 5, 12, 0 };
        CHECK(RollToWell({ 0, 1, 0 }, tank.ownDown, { 0, 6, 0 }, tank.down, { 0, 1, 0 }, false, t3, o3));
        CHECK(Near(math::Mul(t3, Vec3{ 0, 1, 0 }), { 0, -1, 0 }));
        Mat3 t4 = rolled;
        Vec3 o4 = at;
        CHECK(!RollToWell({ 0, 0, 1 }, kOwnDown, { 0, 0, 0 }, tank.down, { 0, 0, 1 }, true, t4, o4) && Near(o4, at));
    }
    {
        const Vec3 own{ 0, 0, -1 }, middle{ 0, 0, -4 };
        Mat3 turn = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        Vec3 origin{ 1, 2, 3 };
        const Vec3 midWas = math::Add(origin, math::Mul(turn, middle));
        EndForEnd(own, middle, turn, origin);
        CHECK(Near(math::Mul(turn, own), { 0, 0, 1 }));
        CHECK(Near(math::Add(origin, math::Mul(turn, middle)), midWas));
        CHECK(Near(origin, { 1, 2, -5 }));                              // its top now 8 below where it was, at the far end
        EndForEnd(own, middle, turn, origin);
        CHECK(Near(origin, { 1, 2, 3 }) && Near(math::Mul(turn, own), own));
        Gun cg;
        cg.top = { 0, 0, 0 };
        cg.down = { 0, 0, -1 };
        cg.ownDown = own;
        cg.length = 8;
        Mat3 flipped = math::FromColumns({ 1, 0, 0 }, { 0, -1, 0 }, { 0, 0, -1 });
        Vec3 top{ 0.5f, 0, -14 };
        CHECK(!CollideTurned(cg, top, flipped).inWell);
        EndForEnd(own, middle, flipped, top);
        const Placed in = CollideTurned(cg, top, flipped);
        CHECK(in.inWell && Near(in.along, 6) && Near(in.degrees, 0));
    }
    {   // the WH-77 LSW's magazine, in from the gun's left: its box spans y 1.0 to 4.7, z -2.4 to -0.6
        Gun lsw;
        lsw.length = 10.7f;
        lsw.down = { -1, 0, 0 };
        lsw.ownDown = { -1, 0, 0 };
        const Mat3 I = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const float q = math::Rad(90);
        const Mat3 rolled = math::FromColumns({ 1, 0, 0 }, { 0, std::cos(q), std::sin(q) }, { 0, -std::sin(q), std::cos(q) });
        const Vec3 deep{ -2, 0, 0.3f }, middle{ -5.2f, 2.86f, -1.5f };
        const Placed kept = CollideTurned(lsw, deep, rolled);
        CHECK(kept.inWell && Near(kept.degrees, 0) && Near(kept.roll, 90, 0.05f));
        CHECK(Near(math::Mul(kept.placedTurn, Vec3{ 0, 1, 0 }), { 0, 0, 1 }));
        lsw.straightenRoll = true;
        const Placed seat = CollideTurned(lsw, deep, rolled);
        CHECK(seat.inWell && Near(seat.roll, 90, 0.05f));
        CHECK(Near(math::Mul(seat.placedTurn, Vec3{ 1, 0, 0 }), { 1, 0, 0 }) && Near(math::Mul(seat.placedTurn, Vec3{ 0, 1, 0 }), { 0, 1, 0 }));
        CHECK(Near(math::Add(seat.top, math::Mul(seat.placedTurn, middle)), math::Add({ -2, 0, 0 }, middle)));
        const float a = math::Rad(20);
        const Mat3 off = math::Mul(math::FromColumns({ std::cos(a), std::sin(a), 0 }, { -std::sin(a), std::cos(a), 0 }, { 0, 0, 1 }), rolled);
        const Placed both = CollideTurned(lsw, deep, off);
        CHECK(both.inWell && Near(both.degrees, 20, 0.05f) && Near(both.roll, 90, 0.05f));
        CHECK(Near(math::Mul(both.placedTurn, Vec3{ 0, 1, 0 }), { 0, 1, 0 }) && Near(math::Mul(both.placedTurn, Vec3{ 0, 0, 1 }), { 0, 0, 1 }));
        const Placed atMouth = CollideTurned(lsw, { -10.6f, 0, 0.3f }, rolled);
        CHECK(atMouth.inWell && Near(math::Mul(atMouth.placedTurn, Vec3{ 0, 1, 0 }), { 0, 0, 1 }, 0.1f));
        const Placed as = CollideTurned(lsw, deep, I);
        CHECK(as.inWell && Near(as.roll, 0, 0.05f) && Near(math::Mul(as.placedTurn, Vec3{ 0, 1, 0 }), { 0, 1, 0 }));
        lsw.seatedTurn = rolled;
        lsw.down = math::Mul(rolled, lsw.ownDown);
        const Placed other = CollideTurned(lsw, deep, I);
        CHECK(other.inWell && Near(other.roll, 90, 0.05f) && Near(math::Mul(other.placedTurn, Vec3{ 0, 1, 0 }), math::Mul(rolled, Vec3{ 0, 1, 0 })));
    }
    {   // the PUNISHER's measured boxes: its magazine, MagBullet and a receiver part
        const Vec3 lo{ -1.17f, -2.86f, -10.95f }, hi{ 1.21f, 3.84f, 3.84f };
        CHECK(CopyOf(lo, hi, lo, hi, 0.25f));
        CHECK(CopyOf({ -1.2f, -2.9f, -11.0f }, { 1.2f, 3.8f, 3.8f }, lo, hi, 0.25f));               // as measured offline, to 0.05
        CHECK(!CopyOf({ -0.6f, -2.4f, 3.0f }, { 0.2f, 2.1f, 3.7f }, lo, hi, 0.25f));                // the round alone
        CHECK(!CopyOf({ -1.4f, -11.9f, -2.6f }, { 2.8f, 3.1f, 6.4f }, lo, hi, 0.25f));              // the receiver
        // the M1911's night sights: 0.91 of its magazine's box on every axis, but 0.7 off at its top
        CHECK(!CopyOf({ -1.0f, -2.2f, -6.5f }, { 1.1f, 2.0f, 2.8f }, { -0.7f, -1.9f, -6.7f }, { 0.8f, 2.7f, 3.1f }, 0.25f));
        CHECK(!CopyOf({ -0.2f, -0.2f, -0.2f }, { 0.2f, 0.2f, 0.2f }, { 0, 0, 0 }, { 0, 0, 0 }, 0.25f));
    }
    {   // the XM73's coil: on top of the gun, its well's line up, 5.3 long
        Gun xm;
        xm.length = 5.3f;
        xm.down = { 0, 0, 1 };
        xm.ownDown = { 0, 0, 1 };
        xm.catchRadius = 8;
        xm.alignDegrees = 45;
        const Mat3 I = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const float a = math::Rad(30);
        const Mat3 tilted = math::FromColumns({ std::cos(a), 0, -std::sin(a) }, { 0, 1, 0 }, { std::sin(a), 0, std::cos(a) });
        const Vec3 above{ 7.7f, 0, 9.1f };   // where the coil was taken in play: 9.1 up the line, 7.7 off it
        const Placed asHeld = CollideTurned(xm, above, tilted);
        CHECK(asHeld.inWell && Near(asHeld.top, { 0, 0, 9.1f }) && Near(asHeld.degrees, 30, 0.05f));
        CHECK(Near(math::Mul(asHeld.placedTurn, Vec3{ 0, 0, 1 }), math::Mul(tilted, Vec3{ 0, 0, 1 })));
        xm.straightAtOnce = true;
        const Placed straight = CollideTurned(xm, above, tilted);
        CHECK(straight.inWell && Near(straight.top, { 0, 0, 9.1f }));
        CHECK(Near(math::Mul(straight.placedTurn, Vec3{ 1, 0, 0 }), { 1, 0, 0 }) && Near(math::Mul(straight.placedTurn, Vec3{ 0, 0, 1 }), { 0, 0, 1 }));
        xm.seatedTurn = tilted;
        xm.down = math::Mul(tilted, xm.ownDown);
        CHECK(Near(math::Mul(CollideTurned(xm, math::Scale(xm.down, 4), I).placedTurn, Vec3{ 1, 0, 0 }), math::Mul(tilted, Vec3{ 1, 0, 0 })));
        xm.seatedTurn = I;
        xm.down = { 0, 0, 1 };
        Memory beside;
        beside.known = true;
        beside.top = { 9, 0, 3 };
        beside.turn = I;
        CHECK(!CollideTurned(xm, { 6, 0, 3 }, I, beside).inWell);
        xm.fromAnySide = true;
        const Placed side = CollideTurned(xm, { 6, 0, 3 }, I, beside);
        CHECK(side.inWell && Near(side.top, { 0, 0, 3 }) && Near(side.depth, 3));
        CHECK(!CollideTurned(xm, { 9, 0, 3 }, I, beside).inWell);
        // refused tries from a play log, each after a frame against the gun below the mouth
        const auto turnedBy = [](float a_deg) { const float r = math::Rad(a_deg); return math::FromColumns({ std::cos(r), 0, -std::sin(r) }, { 0, 1, 0 }, { std::sin(r), 0, std::cos(r) }); };
        const struct { Vec3 was, now; float deg; } tries[]{ { { 8.3f, 0, 4.5f }, { 3.3f, 0, -3.8f }, 13 }, { { 6.5f, 0, 3.3f }, { 1.5f, 0, 0.4f }, 18 } };
        for (const auto& t : tries) {
            Memory m;
            m.known = true;
            m.top = t.was;
            m.turn = turnedBy(t.deg);
            xm.fromAnySide = false;
            CHECK(!CollideTurned(xm, t.now, turnedBy(t.deg), m).inWell);
            xm.fromAnySide = true;
            const Placed taken = CollideTurned(xm, t.now, turnedBy(t.deg), m);
            CHECK(taken.inWell && Near(math::Mul(taken.placedTurn, Vec3{ 0, 0, 1 }), { 0, 0, 1 }));
        }
    }
    std::printf("WellTests passed\n");
    {
        const Mat3 I = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        std::vector<Box3> slotParts{ BoxOf({ -5, -5, -0.5f }, { 5, 5, 8.5f }, I, {}), BoxOf({ -5, -5, -10 }, { 5, 5, -6 }, I, {}) };
        Gun sg;
        sg.magazineLo = { -1, -1, -4 };
        sg.magazineHi = { 1, 1, 0 };
        sg.letGo = 100;
        sg.parts = slotParts.data();
        sg.partCount = slotParts.size();
        Memory from;
        from.known = true;
        from.top = { 0, 0, 14 };
        from.turn = I;
        CHECK(MoveAgainst(sg, {}, I, from).z > 12);
        CHECK(DropSeatParts(slotParts, BoxOf(sg.magazineLo, sg.magazineHi, I, {})) == 1 && slotParts.size() == 1);
        sg.parts = slotParts.data();
        sg.partCount = slotParts.size();
        CHECK(Near(MoveAgainst(sg, {}, I, from), {}));
    }
    {
        const Mat3 I = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const Box3 receiver[1]{ BoxOf({ -1.5f, -3, -2 }, { 1.5f, 13, 6 }, I, {}) };
        Gun r;
        r.top = {};
        r.down = { 0, 0, -1 };
        r.length = 13;
        r.magazineLo = { -1, -1.5f, -11 };
        r.magazineHi = { 1, 1.5f, 2 };
        r.parts = receiver;
        r.partCount = 1;
        r.catchRadius = 4;
        r.letGo = 100;
        const Box3 seated = BoxOf(r.magazineLo, r.magazineHi, I, {});
        CHECK(Near(MouthAtParts(receiver, 1, seated, r.top, r.down, r.magazineLo, r.magazineHi, kOwnDown, 1), 4));
        CHECK(MouthAtParts(receiver, 1, BoxOf(r.magazineLo, r.magazineHi, I, { 0, 0, -20 }), r.top, r.down, r.magazineLo, r.magazineHi, kOwnDown, 1) == 0);
        Memory from;
        from.known = true;
        from.top = { 0.5f, 0, -7 };
        from.turn = I;
        CHECK(!CollideTurned(r, { 0.5f, 0, -6.5f }, I, from).inWell);
        r.mouth = 4;
        const Placed p = CollideTurned(r, { 0.5f, 0, -6.5f }, I, from);
        CHECK(p.inWell && Near(p.top, { 0, 0, -6.5f }));
        from.top = { 0.5f, 0, -2.5f };
        CHECK(!CollideTurned(r, { 0.5f, 0, -2 }, I, from).inWell);
    }
    return 0;
}
