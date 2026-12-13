// GrabTests.cpp - holding a thing in the hand.
#include "GrabLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace ngvr;
using namespace ngvr::grab;

namespace
{
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }
    bool Near(const math::Vec3& a, const math::Vec3& b, float e = 1e-3f) { return Near(a.x, b.x, e) && Near(a.y, b.y, e) && Near(a.z, b.z, e); }

    Xform At(float a_x, float a_y, float a_z, float a_turn = 0, float a_s = 1)
    {
        Xform x;
        x.r = math::RotZ(a_turn);
        x.t = { a_x, a_y, a_z };
        x.s = a_s;
        return x;
    }

    void Held()
    {
        // Taken and not moved, it's where it was.
        const Xform hand = At(1, 2, 3, 0.7f), thing = At(4, -1, 2, -0.3f);
        const Xform held = HeldIn(hand, thing);
        const Xform back = HeldAt(hand, held);
        CHECK(Near(back.t, thing.t));
        CHECK(Near(math::Column(back.r, 0), math::Column(thing.r, 0)));

        // The hand turns a quarter about z: what was a metre along x from it is now a metre along y.
        const Xform flat = At(0, 0, 0), ahead = At(1, 0, 0);
        const Xform inFlat = HeldIn(flat, ahead);
        const Xform turned = HeldAt(At(0, 0, 0, 1.5707964f), inFlat);
        const math::Vec3 onY = math::Mul(math::RotZ(1.5707964f), math::Vec3{ 1, 0, 0 });
        CHECK(Near(turned.t, onY));

        // A scaled bone doesn't scale what's held.
        const Xform big = At(0, 0, 0, 0, 1.3f);
        const Xform inBig = HeldIn(big, ahead);
        CHECK(Near(inBig.t, math::Vec3{ 1, 0, 0 }));
        CHECK(Near(HeldAt(big, inBig).t, math::Vec3{ 1, 0, 0 }));
        CHECK(Near(HeldAt(big, inBig).s, 1));
    }

    void ServoAtTheCentre()
    {
        // The target's a metre along x with the same rotation: the same velocity whatever the centre's offset.
        const Xform now = At(0, 0, 0), wanted = At(1, 0, 0);
        auto v = Servo({ 0.5f, 0, 0 }, now, wanted, 0.5f, 100);
        CHECK(Near(v.linear, math::Vec3{ 2, 0, 0 }));
        CHECK(Near(v.angular, math::Vec3{}));

        // A half-turn about z with the origin staying put: a centre off to one side has to travel, to where the origin says it should be.
        const float turn = 1.5707964f;
        const Xform turned = At(0, 0, 0, turn);
        v = Servo({ 1, 0, 0 }, now, turned, 1, 100);
        const math::Vec3 wantedCentre = math::Mul(math::RotZ(turn), math::Vec3{ 1, 0, 0 });
        CHECK(Near(v.linear, math::Sub(wantedCentre, math::Vec3{ 1, 0, 0 })));
        CHECK(Near(math::Length(v.angular), turn));

        // Capped, and the direction stays.
        v = Servo({}, now, At(10, 0, 0), 0.1f, 5);
        CHECK(Near(v.linear, math::Vec3{ 5, 0, 0 }));
    }

    void Reach()
    {
        CHECK(Near(Gap({ 3, 0, 0 }, {}, 1), 2));
        CHECK(Near(Gap({ 0.5f, 0, 0 }, {}, 1), 0));   // inside
    }

    void Pull()
    {
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { 5, 0, 0 }, 10), 1));
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { -5, 0, 0 }, 10), -1));
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { 0, 5, 0 }, 10), 0));
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { 50, 0, 0 }, 10), -1));   // beyond the reach
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { 3, 4, 0 }, 10), 0.6f));
        // fPullRadiusUnits: within the cone, or within the radius of the line; off the line by so much.
        const float c6 = std::cos(6 * 0.017453292f);
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, 100, 5 }, 420, c6, 0) > 4.9f);    // 2.9 degrees: in the cone
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, 100, 20 }, 420, c6, 0) < 0);      // 11 degrees and no radius
        CHECK(Near(PullOffLine({}, { 0, 1, 0 }, { 0, 100, 20 }, 420, c6, 21), 20));   // 20 units off, within 21
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, 300, 25 }, 420, c6, 21) > 0);     // 25 units off but 4.8 degrees: the cone
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, -50, 1 }, 420, c6, 21) < 0);      // behind
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, 500, 0 }, 420, c6, 21) < 0);      // beyond the reach

        // Its centre of mass ends up at the palm, whichever way round it's held.
        const Xform held = At(0, 0, 0, 1.5707964f);
        const Xform there = ArrivingAt(held, { 1, 0, 0 }, { 5, 5, 0 });
        CHECK(Near(hands::Apply(there, { 1, 0, 0 }), math::Vec3{ 5, 5, 0 }));
    }

    void Flick()
    {
        // Toward the head counts, away from it is negative, across it is nothing.
        CHECK(Near(TowardHead({ 0, 0, 2 }, { 0, 0, -1 }, { 0, 0, 0 }), 2));
        CHECK(Near(TowardHead({ 0, 0, -2 }, { 0, 0, -1 }, { 0, 0, 0 }), -2));
        CHECK(Near(TowardHead({ 3, 0, 0 }, { 0, 0, -1 }, { 0, 0, 0 }), 0));
        CHECK(Near(TowardHead({ 0, 3, 4 }, { 0, 0, -1 }, { 0, 0, 0 }), 4));
        CHECK(Near(TowardHead({ 1, 1, 1 }, { 1, 2, 3 }, { 1, 2, 3 }), 0));   // the hand at the head: no direction, no flick
        // bFlickUp: the faster of toward the head and up; off, only toward the head.
        CHECK(Near(FlickSpeed(0.5f, 1.4f, true), 1.4f));
        CHECK(Near(FlickSpeed(1.3f, 0.2f, true), 1.3f));
        CHECK(Near(FlickSpeed(0.5f, 1.4f, false), 0.5f));
        CHECK(Near(FlickSpeed(-0.4f, -1.0f, true), -0.4f));
        // bFlickAway: away from the thing too, only when it's on.
        CHECK(Near(FlickSpeed(0.5f, 0.2f, false, 1.6f, true), 1.6f));
        CHECK(Near(FlickSpeed(0.5f, 0.2f, false, 1.6f, false), 0.5f));
        CHECK(Near(FlickSpeed(0.5f, 1.4f, true, 0.9f, true), 1.4f));
        // From the hand's recent places, as Update reads it: 0.2 m toward the head in 0.1 s is 2 m/s.
        Recent hand;
        for (int i = 0; i <= 10; ++i) hand.Push(i * 0.01f, { 0, 0, -0.5f + i * 0.02f });
        CHECK(Near(TowardHead(hand.Velocity(0.1f), { 0, 0, -0.3f }, {}), 2));
        // Held still a while after: no flick.
        for (int i = 11; i <= 30; ++i) hand.Push(i * 0.01f, { 0, 0, -0.3f });
        CHECK(Near(TowardHead(hand.Velocity(0.1f), { 0, 0, -0.3f }, {}), 0));

        CHECK(StepFlick(true, true, 1.0f, 1.2f) == FlickStep::kWait);
        CHECK(StepFlick(true, true, 1.3f, 1.2f) == FlickStep::kPull);
        CHECK(StepFlick(true, true, 1.2f, 1.2f) == FlickStep::kWait);    // the least itself isn't enough
        CHECK(StepFlick(false, true, 5.0f, 1.2f) == FlickStep::kCancel); // let go first, even mid-flick
        CHECK(StepFlick(true, false, 5.0f, 1.2f) == FlickStep::kCancel); // the thing's gone
    }

    void Arc()
    {
        // From where it set off to the hand, raised at the middle by the height, on the line at both ends.
        const math::Vec3 from{ 0, 0, 0 }, to{ 10, 0, 2 };
        CHECK(Near(ArcPoint(from, to, 0, 3), from));
        CHECK(Near(ArcPoint(from, to, 1, 3), to));
        CHECK(Near(ArcPoint(from, to, 0.5f, 3), math::Vec3{ 5, 0, 4 }));
        CHECK(Near(ArcPoint(from, to, 0.25f, 3), math::Vec3{ 2.5f, 0, 0.5f + 2.25f }));
        CHECK(Near(ArcPoint(from, to, 2, 3), to));       // held to the ends
        CHECK(Near(ArcPoint(from, to, -1, 3), from));
        CHECK(Near(ArcPoint(from, to, 0.5f, 0), math::Vec3{ 5, 0, 1 }));   // no height: the straight line
        // Its time: the straight line's with no height; a quarter of the span high is about 15% longer (a parabola's is 14.8%).
        CHECK(Near(ArcSeconds(100, 0, 500), 0.2f));
        CHECK(Near(ArcSeconds(100, 25, 500), 0.2309f));
        CHECK(Near(ArcSeconds(100, 25, 0), 0));
    }

    void Present()
    {
        // The long side of a box, and how many times the next it is: a wine bottle's bounds.
        float ratio = 0;
        CHECK(LongSide({ -3, -3, 0 }, { 3, 3, 25 }, ratio) == 2 && Near(ratio, 25.0f / 6));
        CHECK(LongSide({ -50, -1, -2 }, { 50, 1, 2 }, ratio) == 0 && Near(ratio, 25));
        CHECK(LongSide({ 0, 0, 0 }, { 4, 4, 4 }, ratio) == 0 && Near(ratio, 1));   // a cube: no long side to speak of
        CHECK(LongSide({ 0, 0, 0 }, { 0, 7, 0 }, ratio) == 1 && ratio > 1e6f);      // a stick with no thickness

        // The least turn onto a line, either way along it.
        const math::Vec3 z{ 0, 0, 1 };
        CHECK(Near(math::Mul(TurnOnto({ 1, 0, 0 }, z), math::Vec3{ 1, 0, 0 }), z));
        CHECK(Near(math::Mul(TurnOnto({ 0, 0, -1 }, z), math::Vec3{ 0, 0, -1 }), math::Vec3{ 0, 0, -1 }));   // already on it, backwards: no turn
        CHECK(Near(math::Mul(TurnOnto({ 0.1f, 0, -1 }, z), math::Vec3{ 0, 1, 0 }), math::Vec3{ 0, 1, 0 }));  // nearer backwards: a small turn, about y
        const math::Mat3 r = TurnOnto({ 1, 1, 0 }, { 0, 1, 1 });
        CHECK(Near(math::Mul(r, math::Normalized({ 1, 1, 0 })), math::Normalized({ 0, 1, 1 })));
        CHECK(Near(math::Dot(math::Column(r, 0), math::Column(r, 1)), 0) && Near(math::Length(math::Column(r, 2)), 1));   // still a rotation

        // The grip line: through the fist, z; the left bone's z is the other way; tilted toward the fingers.
        CHECK(Near(GripLine(1, 0), math::Vec3{ 0, 0, 1 }) && Near(GripLine(0, 0), math::Vec3{ 0, 0, -1 }));
        CHECK(Near(GripLine(1, 90), math::Vec3{ 1, 0, 0 }) && Near(GripLine(0, 90), math::Vec3{ 1, 0, 0 }));

        // A bottle along the hand (its z on the hand's x) is turned to lie along the grip line; turned already, it's left.
        const math::Mat3 along = math::FromColumns({ 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 });   // its z is the hand's x
        const math::Mat3 shown = Presented(along, { 0, 0, 1 }, GripLine(1, 0));
        CHECK(Near(OffLine(math::Mul(along, math::Vec3{ 0, 0, 1 }), GripLine(1, 0)), 90));
        CHECK(Near(OffLine(math::Mul(shown, math::Vec3{ 0, 0, 1 }), GripLine(1, 0)), 0, 0.01f));
        const math::Mat3 again = Presented(shown, { 0, 0, 1 }, GripLine(1, 0));
        for (int c = 0; c < 3; ++c) CHECK(Near(math::Column(again, c), math::Column(shown, c)));
        CHECK(Near(OffLine({ 0, 1, 1 }, { 0, 0, -1 }), 45, 0.01f));
    }

    void Mouth()
    {
        // In front of the head and below it, along the head's own axes: tilted back, the mouth goes up and forward with it.
        CHECK(Near(MouthAt({ 0, 0, 100 }, { 0, 1, 0 }, { 0, 0, 1 }, 7, 7), math::Vec3{ 0, 7, 93 }));
        const float c = std::cos(0.5f), s = std::sin(0.5f);
        CHECK(Near(MouthAt({ 0, 0, 100 }, { 0, c, s }, { 0, -s, c }, 7, 7), math::Vec3{ 0, 7 * c + 7 * s, 100 + 7 * s - 7 * c }));

        // A wine bottle's bounds, upright at (10, 0, 0): its side, its top, inside, and turned on its side and scaled.
        const math::Mat3 upright = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const math::Vec3 lo{ -3, -3, 0 }, hi{ 3, 3, 25 };
        CHECK(Near(BoxGap({ 20, 0, 10 }, upright, { 10, 0, 0 }, 1, lo, hi), 7));
        CHECK(Near(BoxGap({ 10, 0, 30 }, upright, { 10, 0, 0 }, 1, lo, hi), 5));
        CHECK(Near(BoxGap({ 11, 1, 12 }, upright, { 10, 0, 0 }, 1, lo, hi), 0));
        const math::Mat3 lying = math::FromColumns({ 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 });   // its z along the world's -x
        CHECK(Near(BoxGap({ 10 - 50 - 4, 0, 0 }, lying, { 10, 0, 0 }, 2, lo, hi), 4));          // twice the size, its top 50 out, 4 beyond it
        CHECK(Near(BoxGap({ 10 - 20, 0, 6 + 1 }, lying, { 10, 0, 0 }, 2, lo, hi), 1));          // beside it, 1 off its side

        // The time at the mouth builds while it's there and steady, and starts again when it leaves or moves fast.
        float held = 0;
        CHECK(!AtMouth(5, 5.5f, 10, 120, 0.05f, 0.08f, held) && Near(held, 0.05f));
        CHECK(AtMouth(0, 5.5f, 10, 120, 0.05f, 0.08f, held));
        CHECK(!AtMouth(0, 5.5f, 200, 120, 0.05f, 0.08f, held) && held == 0);
        CHECK(!AtMouth(6, 5.5f, 0, 120, 0.05f, 0.08f, held) && held == 0);
    }

    void Aid()
    {
        CHECK(IsInjector("fallout4.esm|023736") && IsInjector("fallout4.esm|0ec4f7") && !IsInjector("fallout4.esm|04835d") && !IsInjector("Fallout4.esm|023736"));
        CHECK(NeedsDrawn("fallout4.esm|023736") && !NeedsDrawn("fallout4.esm|033779") && !NeedsDrawn("fallout4.esm|023742"));
        CHECK(Near(NearestOnSegment({ 5, 3, 0 }, { 0, 0, 0 }, { 10, 0, 0 }), math::Vec3{ 5, 0, 0 }));
        CHECK(Near(NearestOnSegment({ -5, 3, 0 }, { 0, 0, 0 }, { 10, 0, 0 }), math::Vec3{ 0, 0, 0 }));
        // A stimpak's bounds (11 by 24 by 2), lying along the world's y at (0, 0, 0), against a forearm along x 10 above it.
        const math::Mat3 flat = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const math::Vec3 lo{ -5, -13, 0 }, hi{ 6, 11, 2 };
        CHECK(Near(SegmentBoxGap({ -20, 0, 12 }, { 20, 0, 12 }, flat, {}, 1, lo, hi), 10));
        CHECK(Near(SegmentBoxGap({ -20, 0, 1 }, { 20, 0, 1 }, flat, {}, 1, lo, hi), 0));
        // Its long side, y, against an axis above it: across it, 90; pointed at it, 0; at 45, 45; either end alike.
        CHECK(Near(IntoAngle({ 0, 1, 0 }, {}, { -20, 0, 12 }, { 20, 0, 12 }), 90, 0.01f));
        CHECK(Near(IntoAngle({ 0, 0, 1 }, {}, { -20, 0, 12 }, { 20, 0, 12 }), 0, 0.01f) && Near(IntoAngle({ 0, 0, -1 }, {}, { -20, 0, 12 }, { 20, 0, 12 }), 0, 0.01f));
        CHECK(Near(IntoAngle({ 0, 1, 1 }, {}, { -20, 0, 12 }, { 20, 0, 12 }), 45, 0.01f));
        float t = 0;
        CHECK(!HeldFor(true, 0.3f, 0.5f, t) && HeldFor(true, 0.3f, 0.5f, t) && !HeldFor(false, 0.3f, 0.5f, t) && t == 0);
    }

    void Fingers()
    {
        // A finger along x from 5 ahead of the hand, joints 3 and 2 long and a tip 2 past, each joint closing 90 degrees about z: x toward y.
        FingerChain c;
        c.at[0] = { 5, 0, 0 };
        c.at[1] = { 3, 0, 0 };
        c.at[2] = { 2, 0, 0 };
        const float h = 0.70710678f;
        for (int j = 0; j < 3; ++j) c.closed[j] = { h, 0, 0, h };
        auto p = FingerPoints(c, 0);
        CHECK(Near(p[0], math::Vec3{ 5, 0, 0 }) && Near(p[1], math::Vec3{ 8, 0, 0 }) && Near(p[2], math::Vec3{ 10, 0, 0 }) && Near(p[3], math::Vec3{ 12, 0, 0 }));
        p = FingerPoints(c, 1);   // a fist: up y, back along -x, then down -y
        CHECK(Near(p[0], math::Vec3{ 5, 0, 0 }) && Near(p[1], math::Vec3{ 5, 3, 0 }) && Near(p[2], math::Vec3{ 3, 3, 0 }) && Near(p[3], math::Vec3{ 3, 1, 0 }));
        // Nothing near: it closes all the way.
        Xform box;
        const math::Vec3 lo{ -1, -1, -1 }, hi{ 1, 1, 1 };
        box.t = { 0, 0, 50 };
        CHECK(Near(CurlToTouch(c, ShapeOf(box, lo, hi, 0), 0.5f, 1), 1));
        // A thing in the curl, a slab above the finger at y 2 and up: it stops short, clear at what it says and touching a step on.
        const math::Vec3 slabLo{ 0, 2, -1 }, slabHi{ 20, 10, 1 };
        box.t = {};
        const float stop = CurlToTouch(c, ShapeOf(box, slabLo, slabHi, 0), 0.5f, 1);
        CHECK(stop > 0 && stop < 1);
        const auto gap = [&](float a_curl) {
            const auto q = FingerPoints(c, a_curl);
            float least = 1e9f;
            for (int k = 0; k < 3; ++k) least = std::min(least, SegmentBoxGap(q[k], q[k + 1], box.r, box.t, box.s, slabLo, slabHi, 5));
            return least;
        };
        CHECK(gap(stop) > 0.5f && gap(stop + 1.0f / 24) <= 0.5f);
        // A thicker thing, nearer: it stops sooner.
        CHECK(CurlToTouch(c, ShapeOf(box, math::Vec3{ 0, 1, -1 }, slabHi, 0), 0.5f, 1) < stop);
        // All of it in the box when open: it closes as if nothing were held.
        CHECK(Near(CurlToTouch(c, ShapeOf(box, math::Vec3{ 0, -1, -1 }, slabHi, 0), 0.5f, 1), 1));
        // Only the first two bones in it (x 4 to 9): those say nothing, and the tip stops where it comes into the box.
        const float tipStop = CurlToTouch(c, ShapeOf(box, math::Vec3{ 4, -1, -1 }, math::Vec3{ 9, 3, 1 }, 0), 0.5f, 1);
        CHECK(tipStop > 0 && tipStop < 1);
        const auto tip = [&](float a_curl) { const auto q = FingerPoints(c, a_curl); return SegmentBoxGap(q[2], q[3], box.r, box.t, box.s, math::Vec3{ 4, -1, -1 }, math::Vec3{ 9, 3, 1 }, 5); };
        CHECK(tip(tipStop) > 0.5f && tip(tipStop + 1.0f / 24) <= 0.5f);
        // The box turned and scaled as a model's can be: the slab's half as big, on a frame turned 90 degrees about x, so its y is z.
        box.r = math::FromColumns({ 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 });
        box.s = 2;
        CHECK(Near(CurlToTouch(c, ShapeOf(box, math::Vec3{ 0, -0.5f, 1 }, math::Vec3{ 10, 0.5f, 5 }, 0), 0.5f, 1), 1));   // y -10 to -2, the side it doesn't close to: never met

        // Two segments: crossing apart, parallel, and end to end.
        CHECK(Near(SegmentGap({ -5, 0, 0 }, { 5, 0, 0 }, { 0, -5, 3 }, { 0, 5, 3 }), 3));
        CHECK(Near(SegmentGap({ 0, 0, 0 }, { 10, 0, 0 }, { 2, 4, 0 }, { 8, 4, 0 }), 4));
        CHECK(Near(SegmentGap({ 0, 0, 0 }, { 10, 0, 0 }, { 13, 4, 0 }, { 20, 4, 0 }), 5));
        // A can, 8 across and 21 long, its long side along z, its middle at (6, 6): round, a capsule of radius 4 from z 4 to z 17.
        box = {};
        const math::Vec3 canLo{ 2, 2, 0 }, canHi{ 10, 10, 21 };
        const HeldShape can = ShapeOf(box, canLo, canHi, 0.2f);
        CHECK(can.round && Near(can.radius, 4) && Near(can.a, math::Vec3{ 6, 6, 4 }) && Near(can.b, math::Vec3{ 6, 6, 17 }));
        CHECK(ShapeOf(box, canLo, math::Vec3{ 11, 10, 21 }, 0.2f).round && !ShapeOf(box, canLo, math::Vec3{ 12, 10, 21 }, 0.2f).round);   // 9 by 8 is; 10 by 8 isn't
        CHECK(!ShapeOf(box, canLo, canHi, 0).round);
        // The finger closes further round the can than round its box, whose corner it meets first, and stops clear of the can.
        const math::Vec3 lowLo{ 2, 2, -10 }, lowHi{ 10, 10, 11 };   // the same can, its middle level with the finger
        const float onBox = CurlToTouch(c, ShapeOf(box, lowLo, lowHi, 0), 0.5f, 1), onCan = CurlToTouch(c, ShapeOf(box, lowLo, lowHi, 0.2f), 0.5f, 1);
        CHECK(onBox > 0 && onCan > onBox && onCan < 1);
        const HeldShape low = ShapeOf(box, lowLo, lowHi, 0.2f);
        const auto clear = [&](float a_curl) { const auto q = FingerPoints(c, a_curl); float g = 1e9f; for (int k = 0; k < 3; ++k) g = std::min(g, ShapeGap(low, q[k], q[k + 1])); return g; };
        CHECK(clear(onCan) > 0.5f && clear(onCan + 1.0f / 24) <= 0.5f);
    }

    void Seat()
    {
        // The palm faces the bone's -y, both hands, a little toward the thumb's side: FRIK's closed index finger, measured in the table.
        const math::Vec3 right = PalmNormal(1), left = PalmNormal(0);
        CHECK(Near(right, math::Vec3{ 0, -0.99916f, -0.04096f }, 1e-4f) && Near(left, math::Vec3{ 0, -0.99916f, 0.04096f }, 1e-4f));
        // A can (8 by 8 by 21) through the hand, its axis along z at x 6 in the bone's plane, seated 1.5 in front of -y: it moves 5.5.
        Xform box;
        box.t = { 6, 0, -10 };
        const math::Vec3 lo{ -4, -4, 0 }, hi{ 4, 4, 21 };
        CHECK(Near(SeatDepth(box, lo, hi, math::Vec3{ 0, -1, 0 }, 1.5f), 5.5f));
        // Already well in front: not drawn in.
        box.t = { 6, -20, -10 };
        CHECK(SeatDepth(box, lo, hi, math::Vec3{ 0, -1, 0 }, 1.5f) == 0);
        // Turned and scaled as a model can be: the box's z along the hand's -y at half size, so it reaches y -1 to 9.5, and moves 11.
        box.r = math::FromColumns({ 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 });
        box.t = { 6, 9.5f, 0 };
        box.s = 0.5f;
        CHECK(Near(SeatDepth(box, lo, hi, math::Vec3{ 0, -1, 0 }, 1.5f), 11));
        // bSeatByMesh: a ball of radius 10 at the palm, as points round it, its box turned 45 degrees about z: the box's corner says 10 * 1.41
        // + 1.5 out; the points say 10 + 1.5.
        std::vector<math::Vec3> ball;
        for (int i = 0; i < 24; ++i)
            for (int j = 1; j < 12; ++j) {
                const float a = i * 0.2618f, b = j * 0.2618f;
                ball.push_back({ 10 * std::sin(b) * std::cos(a), 10 * std::sin(b) * std::sin(a), 10 * std::cos(b) });
            }
        ball.push_back({ 0, 0, 10 });
        ball.push_back({ 0, 0, -10 });
        Xform turned;
        turned.r = math::FromColumns({ 0.7071f, 0.7071f, 0 }, { -0.7071f, 0.7071f, 0 }, { 0, 0, 1 });
        turned.t = { 6, 0, 0 };
        CHECK(Near(SeatDepth(turned, { -10, -10, -10 }, { 10, 10, 10 }, math::Vec3{ 0, -1, 0 }, 1.5f), 15.64f, 0.02f));
        CHECK(Near(SeatDepthOfPoints(turned, ball, math::Vec3{ 0, -1, 0 }, 1.5f), 11.5f, 0.05f));
        CHECK(SeatDepthOfPoints(turned, {}, math::Vec3{ 0, -1, 0 }, 1.5f) == 0);
        // fSeatSlabUnits: a shovel along the grip line, its shaft (radius 1) through the palm and its blade 25 to 35 along, reaching 11 to the
        // back of the hand. By all its points it's seated 12.5 off; by the hand's slab, 4 each way, its shaft's 2.5.
        std::vector<math::Vec3> shovel;
        for (int k = -30; k <= 30; k += 2)
            for (int i = 0; i < 8; ++i) shovel.push_back({ std::cos(i * 0.785f), std::sin(i * 0.785f), static_cast<float>(k) });
        for (int k = 25; k <= 35; k += 2)
            for (int y = -1; y <= 11; ++y) shovel.push_back({ 0, static_cast<float>(y), static_cast<float>(k) });
        Xform shaft;
        shaft.t = { 6, 0, 0 };
        const math::Vec3 line = GripLine(0, 0);
        CHECK(Near(SeatDepthOfPoints(shaft, shovel, math::Vec3{ 0, -1, 0 }, 1.5f), 12.5f, 0.01f));
        CHECK(Near(SeatDepthNearPalm(shaft, shovel, math::Vec3{ 0, -1, 0 }, 1.5f, math::Vec3{ 6, 0, 0 }, line, 4), 2.5f, 0.01f));
        CHECK(Near(SeatDepthNearPalm(shaft, shovel, math::Vec3{ 0, -1, 0 }, 1.5f, math::Vec3{ 6, 0, 0 }, line, 0), 12.5f, 0.01f));
        // Held by the blade, the slab takes the blade; slid off the end, the 8 nearest are the blade's end, the widest of them first.
        shaft.t = { 6, 0, -30 };
        CHECK(Near(SeatDepthNearPalm(shaft, shovel, math::Vec3{ 0, -1, 0 }, 1.5f, math::Vec3{ 6, 0, 0 }, line, 4), 12.5f, 0.01f));
        shaft.t = { 6, 0, -60 };
        CHECK(Near(SeatDepthNearPalm(shaft, shovel, math::Vec3{ 0, -1, 0 }, 1.5f, math::Vec3{ 6, 0, 0 }, line, 4), 12.5f, 0.01f));
        // A handle's points only at its ends (rings at -30 and 20), none in the slab: the 8 nearest along the line, the ring at 20, seat it.
        std::vector<math::Vec3> sparse;
        for (int k : { -30, 20 })
            for (int i = 0; i < 8; ++i) sparse.push_back({ std::cos(i * 0.785f), std::sin(i * 0.785f), static_cast<float>(k) });
        for (int k = 25; k <= 35; k += 2)
            for (int y = -1; y <= 11; ++y) sparse.push_back({ 0, static_cast<float>(y), static_cast<float>(k) });
        shaft.t = { 6, 0, 0 };
        int used = 0;
        CHECK(Near(SeatDepthOfPoints(shaft, sparse, math::Vec3{ 0, -1, 0 }, 1.5f), 12.5f, 0.01f));
        CHECK(Near(SeatDepthNearPalm(shaft, sparse, math::Vec3{ 0, -1, 0 }, 1.5f, math::Vec3{ 6, 0, 0 }, line, 4, 4, &used), 2.5f, 0.01f));
        CHECK(used == 8);
        // bTakeDrawsIn: that ball 25 in front of the palm and 4 along: its nearest point comes to 1.5 in front of the palm.
        turned.t = { 10, -25, 0 };
        const math::Vec3 palm{ 6, 0, 0 };
        const math::Vec3 move = DrawIn(turned, ball, palm, math::Vec3{ 0, -1, 0 }, 1.5f);
        float nearest = 1e9f;
        for (const auto& p : ball) nearest = std::min(nearest, math::Length(math::Sub(math::Add(Apply(turned, p), move), math::Add(palm, math::Vec3{ 0, -1.5f, 0 }))));
        CHECK(nearest < 1e-3f && move.y > 10 && move.y < 15);
        CHECK(Near(DrawIn(turned, {}, palm, math::Vec3{ 0, -1, 0 }, 1.5f), math::Vec3{}, 1e-6f));
    }

    void TwoHands()
    {
        // A pole along x, held by the right hand 20 from its middle each way. Both hands where the holds say: it stays as it is.
        Xform pole;
        pole.t = { 0, 50, 100 };
        Xform handA, handB;
        handA.t = { -20, 50, 100 };
        handB.t = { 20, 50, 100 };
        handB.r = math::FromColumns({ 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 });   // turned, as a second hand is: its hold says so
        const Xform inA = HeldIn(handA, pole), inB = HeldIn(handB, pole);
        Xform t = TwoHandTarget(handA, inA, handB, inB, 1);
        CHECK(Near(t.t, pole.t) && Near(math::Column(t.r, 0), math::Vec3{ 1, 0, 0 }));
        CHECK(Near(OffItsPlace(handA, t, inA), 0) && Near(OffItsPlace(handB, t, inB), 0));
        // The right hand raised 40, turning nothing: the pole lies from one hand to the other, its middle between them.
        Xform raised = handB;
        raised.t.z += 40;
        t = TwoHandTarget(handA, inA, raised, inB, 1);
        const math::Vec3 along = math::Column(t.r, 0), want = math::Normalized(math::Vec3{ 40, 0, 40 });
        CHECK(Near(along, want, 1e-4f) && Near(t.t, math::Vec3{ 0, 50, 120 }, 1e-3f));
        CHECK(Near(OffItsPlace(handA, t, inA), OffItsPlace(raised, t, inB), 1e-3f));   // each off by the same, as the hands are further apart than the places
        // Pulled apart along the pole by 30: each hand 15 off its place.
        Xform apart = handB;
        apart.t.x += 30;
        t = TwoHandTarget(handA, inA, apart, inB, 1);
        CHECK(Near(OffItsPlace(handA, t, inA), 15, 1e-3f) && Near(OffItsPlace(apart, t, inB), 15, 1e-3f));
        // The two places together: the first hand's hold alone.
        const Xform close = HeldIn(handA, pole);
        t = TwoHandTarget(handA, inA, handA, close, 1);
        CHECK(Near(t.t, HeldAt(handA, inA).t));
        // A directed turn: x onto y, and nothing for exactly opposite.
        CHECK(Near(math::Column(math::TurnFromTo({ 1, 0, 0 }, { 0, 2, 0 }), 0), math::Vec3{ 0, 1, 0 }));
        CHECK(Near(math::Column(math::TurnFromTo({ 1, 0, 0 }, { -1, 0, 0 }), 0), math::Vec3{ 1, 0, 0 }));
    }

    void Throw()
    {
        Recent r;
        CHECK(Near(r.Velocity(0.1f), math::Vec3{}));
        r.Push(0, { 0, 0, 0 });
        CHECK(Near(r.Velocity(0.1f), math::Vec3{}));   // one sample says nothing
        for (int i = 1; i <= 20; ++i) r.Push(i * 0.01f, { i * 0.02f, 0, 0 });
        CHECK(Near(r.Velocity(0.1f), math::Vec3{ 2, 0, 0 }));

        // The arm stopped a while ago: only the window counts, not what came before it.
        Recent stopped;
        for (int i = 0; i <= 10; ++i) stopped.Push(i * 0.01f, { i * 0.02f, 0, 0 });
        for (int i = 11; i <= 30; ++i) stopped.Push(i * 0.01f, { 0.2f, 0, 0 });
        CHECK(Near(stopped.Velocity(0.1f), math::Vec3{}));

        // More samples than it keeps doesn't confuse it.
        Recent many;
        for (int i = 0; i < 500; ++i) many.Push(i * 0.01f, { i * 0.03f, 0, 0 });
        CHECK(Near(many.Velocity(0.1f), math::Vec3{ 3, 0, 0 }));

        // How it turns, the same way: 3 radians a second about z.
        RecentTurn turn;
        CHECK(Near(turn.Spin(0.1f), math::Vec3{}));
        for (int i = 0; i < 100; ++i) turn.Push(i * 0.01f, math::RotZ(i * 0.03f));
        CHECK(Near(turn.Spin(0.1f), math::Vec3{ 0, 0, 3 }));
        turn.Clear();
        CHECK(Near(turn.Spin(0.1f), math::Vec3{}));

        // A long frame is older than the window: there's nothing to go on, so no throw from it.
        Recent slow;
        slow.Push(0, {});
        slow.Push(1, { 5, 0, 0 });
        CHECK(Near(slow.Velocity(0.1f), math::Vec3{}));

        CHECK(Near(ThrowOf({ 2, 0, 0 }, 1.5f, 100), math::Vec3{ 3, 0, 0 }));
        CHECK(Near(ThrowOf({ 30, 40, 0 }, 1, 10), math::Vec3{ 6, 8, 0 }));
        CHECK(Near(ThrowOf({}, 1, 10), math::Vec3{}));
    }

    void Smashes()
    {
        const char* names = "Bottle,Beaker,Flask,Glass,Vase,Jar,Pitcher,Jug";
        const char* not_ = "BottleCap,FiberGlass,Component_";
        CHECK(SmashesByModel("SetDressing\\Kitchen\\BeerBottle01.nif", names, not_));
        CHECK(SmashesByModel("Props\\NukaColaBottleEmpty.nif", names, not_));
        CHECK(SmashesByModel("props/plateSetting/glass.nif", names, not_));
        CHECK(!SmashesByModel("Props\\BottleCapSingle.nif", names, not_));
        CHECK(!SmashesByModel("Props\\Component\\Component_Glass.nif", names, not_));
        CHECK(!SmashesByModel("Props\\Component\\Component_FiberGlass.nif", names, not_));
        CHECK(!SmashesByModel("Clutter\\Junk\\Toaster.nif", names, not_));
        // The folder doesn't count: a toaster under a Bottles folder doesn't smash.
        CHECK(!SmashesByModel("Bottles\\Toaster.nif", names, not_));
        CHECK(!SmashesByModel("", names, not_));
        CHECK(!SmashesByModel("BeerBottle01.nif", "", not_));
        CHECK(SmashesByModel("BeerBottle01.nif", " Bottle , Jar ", ""));
    }

    void PlannerSpeeds()
    {
        const std::array<float, 4> settler{ 0, 70, 280, 420 };
        CHECK(PlannerSpeed(0, settler) == 0);
        CHECK(PlannerSpeed(-5, settler) == 0);
        CHECK(std::fabs(PlannerSpeed(35, settler) - 0.5f) < 1e-5f);
        CHECK(std::fabs(PlannerSpeed(70, settler) - 1) < 1e-5f);
        CHECK(std::fabs(PlannerSpeed(175, settler) - 1.5f) < 1e-5f);
        CHECK(std::fabs(PlannerSpeed(350, settler) - 2.5f) < 1e-5f);
        CHECK(PlannerSpeed(1000, settler) == 3);
        // A movement type with one speed: 1 at it, 3 past it.
        const std::array<float, 4> noRun{ 0, 70, 70, 70 };
        CHECK(std::fabs(PlannerSpeed(70, noRun) - 1) < 1e-5f);
        CHECK(PlannerSpeed(71, noRun) == 3);
    }

    void Stretched()
    {
        CHECK(StretchAction(21.9f, 22, 5, 2) == Stretch::Hold);
        CHECK(StretchAction(22, 22, 5, 2) == Stretch::Hold);
        CHECK(StretchAction(22.5f, 22, 1.9f, 2) == Stretch::LetGo);   // walked off, or a slow pull
        CHECK(StretchAction(22.5f, 22, 2, 2) == Stretch::Knock);
        CHECK(StretchAction(140, 22, 9, 0) == Stretch::LetGo);        // fStretchYankMetresPerSecond 0: never knocked over
        // fStretchWalkingUnits (600) while the held walk walks them: a slow pull holds to 600, a fast one past 22 still knocks over.
        CHECK(StretchActionWalked(250, 22, 600, true, 0.5f, 2) == Stretch::Hold);
        CHECK(StretchActionWalked(601, 22, 600, true, 0.5f, 2) == Stretch::LetGo);
        CHECK(StretchActionWalked(23, 22, 600, true, 2.9f, 2) == Stretch::Knock);
        CHECK(StretchActionWalked(23, 22, 600, false, 0.5f, 2) == Stretch::LetGo);   // not walked: fStretchUnits as before
        CHECK(StretchActionWalked(21, 22, 600, true, 9, 2) == Stretch::Hold);
        CHECK(StretchAction(std::nanf(""), 22, 9, 2) == Stretch::Hold);
    }

    void Lost()
    {
        float t = 0;
        CHECK(!LostHold(5, 10, 0.1f, 0.25f, t));
        CHECK(t == 0);
        CHECK(!LostHold(20, 10, 0.1f, 0.25f, t));
        CHECK(!LostHold(20, 10, 0.1f, 0.25f, t));
        CHECK(LostHold(20, 10, 0.1f, 0.25f, t));
        t = 0.2f;
        CHECK(!LostHold(5, 10, 0.1f, 0.25f, t));   // back in reach starts it again
        CHECK(t == 0);
    }

    void Heavy()
    {
        CHECK(Near(HeavyShare(1, 10, 0.25f), 1));       // light: the full speed
        CHECK(Near(HeavyShare(10, 10, 0.25f), 1));
        CHECK(Near(HeavyShare(20, 10, 0.25f), 0.5f));   // twice as heavy, half as fast
        CHECK(Near(HeavyShare(100, 10, 0.25f), 0.25f)); // never under the least
        CHECK(Near(HeavyShare(100, 0, 0.25f), 1));      // 0 leaves weight out
        CHECK(Near(HeavyShare(100, 10, 2), 1));         // a least over 1 is 1
    }

    // [Grab] bKeepUpWithPlayer and bCarryContents.
    void ThrownByWeight()
    {
        // Damage grows with weight and Strength; the cost grows with weight and falls with Strength. At Strength 5, as the keys say.
        CHECK(Near(ThrownDamage(8, 5, 2.5f), 20));         // the bowling ball
        CHECK(Near(ThrownDamage(16, 5, 2.5f), 40));
        CHECK(Near(ThrownDamage(8, 10, 2.5f), 40));
        CHECK(Near(ThrowCost(8, 5, 2), 16));
        CHECK(Near(ThrowCost(16, 5, 2), 32));
        CHECK(Near(ThrowCost(8, 10, 2), 8));
        CHECK(ThrowCost(8, 10, 2) < ThrowCost(8, 5, 2) && ThrownDamage(8, 10, 2.5f) > ThrownDamage(8, 5, 2.5f));
        CHECK(Near(ThrownDamage(8, 0, 2.5f), 4) && Near(ThrowCost(8, -3, 2), 80));   // Strength under 1 counts as 1
        CHECK(ThrownDamage(0, 5, 2.5f) == 0 && ThrowCost(0, 5, 2) == 0 && ThrownDamage(-1, 5, 2.5f) == 0);
        CHECK(ThrowCost(8, 5, 0) == 0);                    // a free throw
        // Short of points: their share of the cost; enough or free: all of it.
        CHECK(Near(CostPaid(16, 8), 0.5f) && Near(CostPaid(16, 40), 1) && Near(CostPaid(16, 0), 0) && Near(CostPaid(0, 0), 1));
    }

    void Carry()
    {
        // The player's change of speed: nothing for the first two steps, then the change; a jump starts it over.
        PlayerMotion p;
        CHECK(Near(p.Step(0.00f, { 0, 0, 0 }, 0.05f, 150), math::Vec3{}));
        CHECK(!p.Known());
        CHECK(Near(p.Step(0.01f, { 0, 0, 0 }, 0.05f, 150), math::Vec3{}));
        CHECK(p.Known());
        CHECK(Near(p.Step(0.02f, { 0, 0, 0 }, 0.05f, 150), math::Vec3{}));   // standing
        // Sets off at 300 a second: the average over 0.05 s comes up to it, and the changes add up to it.
        math::Vec3 sum{};
        for (int i = 1; i <= 20; ++i) sum = math::Add(sum, p.Step(0.02f + i * 0.01f, { i * 3.0f, 0, 0 }, 0.05f, 150));
        CHECK(Near(sum, math::Vec3{ 300, 0, 0 }, 0.5f));
        CHECK(Near(p.velocity, math::Vec3{ 300, 0, 0 }, 0.5f));
        CHECK(Near(p.Step(0.23f, { 63, 0, 0 }, 0.05f, 150), math::Vec3{}, 0.5f));   // running on: no change
        // A door: 2000 units in a frame passes nothing on, and the next two steps nothing either.
        CHECK(Near(p.Step(0.24f, { 2063, 0, 0 }, 0.05f, 150), math::Vec3{}));
        CHECK(!p.Known());
        CHECK(Near(p.Step(0.25f, { 2066, 0, 0 }, 0.05f, 150), math::Vec3{}));
        CHECK(p.Known());
        // A window of 0 is the last frame alone: a change at once.
        PlayerMotion q;
        q.Step(0.00f, {}, 0, 150);
        q.Step(0.01f, {}, 0, 150);
        CHECK(Near(q.Step(0.02f, { 3, 0, 0 }, 0, 150), math::Vec3{ 300, 0, 0 }, 0.5f));

        // The cap counts from the player's speed: 400 forward with the player at 300 is 100 beside it, under a cap of 334.
        CHECK(Near(CapBeside({ 400, 0, 0 }, { 300, 0, 0 }, 334), math::Vec3{ 400, 0, 0 }));
        // Over the ground it would have been cut to 334; beside the player, 600 is cut to 300 + 334.
        CHECK(Near(CapBeside({ 900, 0, 0 }, { 300, 0, 0 }, 334), math::Vec3{ 634, 0, 0 }));
        CHECK(Near(CapBeside({ 0, 500, 0 }, {}, 100), math::Vec3{ 0, 100, 0 }));   // standing, as before
        // bLeadWithPlayer: caught up, the player's velocity alone; behind after a long frame (ct28's still: 9 units at 6 ms is 1500 a
        // second), the player's and 334 toward the hand; a sprint faster than the top speed still keeps the player's whole.
        CHECK(Near(LeadWith({}, { 300, 0, 0 }, 334), math::Vec3{ 300, 0, 0 }));
        CHECK(Near(LeadWith({ 1500, 0, 0 }, { 300, 0, 0 }, 334), math::Vec3{ 634, 0, 0 }));
        CHECK(Near(LeadWith({ 0, 0, 0 }, { 500, 0, 0 }, 334), math::Vec3{ 500, 0, 0 }));
        CHECK(Near(LeadWith({ -100, 0, 0 }, { 500, 0, 0 }, 334), math::Vec3{ 400, 0, 0 }));   // ahead of the hand: less than the player

        // A tray, 40 by 30 and 1 thick, level at (100, 0, 50).
        const math::Vec3 lo{ -20, -15, 0 }, hi{ 20, 15, 1 };
        const math::Mat3 level = math::RotZ(0);
        CHECK(RestsIn({ 100, 0, 53 }, level, { 100, 0, 50 }, 1, lo, hi, 12));     // a can lying on it
        CHECK(RestsIn({ 110, 5, 50.5f }, level, { 100, 0, 50 }, 1, lo, hi, 12));  // inside its bounds
        CHECK(!RestsIn({ 100, 0, 70 }, level, { 100, 0, 50 }, 1, lo, hi, 12));    // 19 above its top: falling, not resting
        CHECK(!RestsIn({ 125, 0, 53 }, level, { 100, 0, 50 }, 1, lo, hi, 12));    // beside it
        CHECK(!RestsIn({ 100, 0, 45 }, level, { 100, 0, 50 }, 1, lo, hi, 12));    // under it
        CHECK(!RestsIn({ 100, 0, 53 }, level, { 100, 0, 50 }, 1, lo, hi, 0));     // nothing above counts with 0
        // Turned 90 degrees about the up: its long side along y now.
        const math::Mat3 turned = math::RotZ(1.5707964f);
        CHECK(RestsIn({ 100, 18, 53 }, turned, { 100, 0, 50 }, 1, lo, hi, 12));
        CHECK(!RestsIn({ 118, 0, 53 }, turned, { 100, 0, 50 }, 1, lo, hi, 12));
        // Scaled 2: its bounds twice as big in the world.
        CHECK(RestsIn({ 135, 0, 53 }, level, { 100, 0, 50 }, 2, lo, hi, 12));
        // Tipped on its side about x: its own z is the world's -y, so its top faces away, and "above" is straight up the world.
        const math::Mat3 tipped = math::RotX(1.5707964f);
        const math::Vec3 colZ = math::Column(tipped, 2);
        CHECK(Near(std::fabs(colZ.y), 1.0f));
        // On its upper edge, which is 15 up; y -0.5 is the middle of its thickness, which is its own z from 0 to 1.
        CHECK(RestsIn({ 100, -0.5f, 50 + 15 + 5 }, tipped, { 100, 0, 50 }, 1, lo, hi, 12));
        CHECK(!RestsIn({ 100, -0.5f, 50 + 15 + 13 }, tipped, { 100, 0, 50 }, 1, lo, hi, 12));
    }

    void Filters()
    {
        CHECK(InGroup(0x00123F04u, 0x00770000u) == 0x00773F04u);
        CHECK(InGroup(0x00000004u, 0x00770000u) == 0x00770004u);
        CHECK(Near(FromHalf(0), 0));
        CHECK(Near(FromHalf(static_cast<std::int16_t>(0x3F80)), 1));      // 1.0f is 0x3F800000
        CHECK(Near(FromHalf(static_cast<std::int16_t>(0x4000)), 2));
    }
}

static void Hint()
{
    CHECK(FingerHintOn(true, 0.2f, 0.9f, -1, 0.3f));      // slow, in reach
    CHECK(!FingerHintOn(true, 0.9f, 0.9f, -1, 0.3f));     // at the limit: off, as HIGGS's < is
    CHECK(!FingerHintOn(false, 0.0f, 0.9f, -1, 0.3f));    // nothing near
    CHECK(FingerHintOn(false, 2.0f, 0.9f, 0.1f, 0.3f));   // just let go, however fast
    CHECK(!FingerHintOn(false, 0.0f, 0.9f, 0.3f, 0.3f));  // the hold after the let-go is over
    CHECK(!FingerHintOn(false, 0.0f, 0.9f, 0.1f, 0.0f));  // no hold after a let-go
}

static void TrapGap()
{
    // [Physics] bHandsSetOffTraps: a hand's capsule, its line less its radius, against a pressure plate's model bounds.
    using ngvr::math::Vec3;
    const auto I = ngvr::math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
    const Vec3 lo{ -20, -20, 0 }, hi{ 20, 20, 2 };   // a plate 40 across, 2 high, at the origin
    const auto gap = [&](Vec3 a_a, Vec3 a_b, Vec3 a_t) { return SegmentBoxGap(a_a, a_b, I, a_t, 1, lo, hi) - 1.5f; };
    CHECK(gap({ -3, 0, 4 }, { 4, 0, 4 }, {}) < 1.0f);         // a hand lying 2 above it: 0.5 off
    CHECK(gap({ 0, 0, 1 }, { 7, 0, 1 }, {}) < 0);             // pressed into it
    CHECK(gap({ 0, 0, 30 }, { 0, 0, 37 }, {}) > 25);          // well above it
    CHECK(gap({ 30, 0, 1 }, { 23, 0, 1 }, {}) < 1.6f);        // its tip just past the edge
    CHECK(gap({ 30, 0, 1 }, { 23, 0, 1 }, { 100, 0, 0 }) > 48);   // the plate moved away: its edge 50 off, less the radius
}

static void Landing()
{
    using ngvr::math::Vec3;
    CHECK(!Landed(Vec3{ 0, 0, -4.0f }, Vec3{ 0, 0, -4.33f }, 1));   // falling at 30 frames a second: gravity's change only
    CHECK(Landed(Vec3{ 0, 0, -4.4f }, Vec3{ 0, 0, 0.5f }, 1));      // stopped by the floor, a little bounce
    CHECK(Landed(Vec3{ 3, 0, 0 }, Vec3{ 0, 2.5f, 0 }, 1));          // turned by a wall
    CHECK(!Landed(Vec3{ 3, 0, 0 }, Vec3{ 2.5f, 0, 0 }, 1));         // slowed by less than the change
    CHECK(Landed(Vec3{ 3, 0, 0 }, Vec3{ 2, 0, 0 }, 1));             // at the change exactly
}

int main()
{
    Held();
    Hint();
    Landing();
    TrapGap();
    ServoAtTheCentre();
    Reach();
    Pull();
    Throw();
    Flick();
    Arc();
    Present();
    Mouth();
    Aid();
    Fingers();
    Seat();
    TwoHands();
    Stretched();
    PlannerSpeeds();
    Smashes();
    Lost();
    Heavy();
    Filters();
    ThrownByWeight();
    Carry();
    std::printf("grab tests passed\n");
    return 0;
}
