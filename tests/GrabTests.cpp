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
        const Xform hand = At(1, 2, 3, 0.7f), thing = At(4, -1, 2, -0.3f);
        const Xform held = HeldIn(hand, thing);
        const Xform back = HeldAt(hand, held);
        CHECK(Near(back.t, thing.t));
        CHECK(Near(math::Column(back.r, 0), math::Column(thing.r, 0)));

        const Xform flat = At(0, 0, 0), ahead = At(1, 0, 0);
        const Xform inFlat = HeldIn(flat, ahead);
        const Xform turned = HeldAt(At(0, 0, 0, 1.5707964f), inFlat);
        const math::Vec3 onY = math::Mul(math::RotZ(1.5707964f), math::Vec3{ 1, 0, 0 });
        CHECK(Near(turned.t, onY));

        const Xform big = At(0, 0, 0, 0, 1.3f);
        const Xform inBig = HeldIn(big, ahead);
        CHECK(Near(inBig.t, math::Vec3{ 1, 0, 0 }));
        CHECK(Near(HeldAt(big, inBig).t, math::Vec3{ 1, 0, 0 }));
        CHECK(Near(HeldAt(big, inBig).s, 1));
    }

    void ServoAtTheCentre()
    {
        const Xform now = At(0, 0, 0), wanted = At(1, 0, 0);
        auto v = Servo({ 0.5f, 0, 0 }, now, wanted, 0.5f, 100);
        CHECK(Near(v.linear, math::Vec3{ 2, 0, 0 }));
        CHECK(Near(v.angular, math::Vec3{}));

        const float turn = 1.5707964f;
        const Xform turned = At(0, 0, 0, turn);
        v = Servo({ 1, 0, 0 }, now, turned, 1, 100);
        const math::Vec3 wantedCentre = math::Mul(math::RotZ(turn), math::Vec3{ 1, 0, 0 });
        CHECK(Near(v.linear, math::Sub(wantedCentre, math::Vec3{ 1, 0, 0 })));
        CHECK(Near(math::Length(v.angular), turn));

        v = Servo({}, now, At(10, 0, 0), 0.1f, 5);
        CHECK(Near(v.linear, math::Vec3{ 5, 0, 0 }));
    }

    void Reach()
    {
        CHECK(Near(Gap({ 3, 0, 0 }, {}, 1), 2));
        CHECK(Near(Gap({ 0.5f, 0, 0 }, {}, 1), 0));
    }

    void Pull()
    {
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { 5, 0, 0 }, 10), 1));
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { -5, 0, 0 }, 10), -1));
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { 0, 5, 0 }, 10), 0));
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { 50, 0, 0 }, 10), -1));
        CHECK(Near(Pointing({}, { 1, 0, 0 }, { 3, 4, 0 }, 10), 0.6f));
        const float c6 = std::cos(6 * 0.017453292f);
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, 100, 5 }, 420, c6, 0) > 4.9f);    // 2.9 degrees: in the cone
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, 100, 20 }, 420, c6, 0) < 0);      // 11 degrees and no radius
        CHECK(Near(PullOffLine({}, { 0, 1, 0 }, { 0, 100, 20 }, 420, c6, 21), 20));
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, 300, 25 }, 420, c6, 21) > 0);     // 25 units off but 4.8 degrees: the cone
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, -50, 1 }, 420, c6, 21) < 0);
        CHECK(PullOffLine({}, { 0, 1, 0 }, { 0, 500, 0 }, 420, c6, 21) < 0);

        const Xform held = At(0, 0, 0, 1.5707964f);
        const Xform there = ArrivingAt(held, { 1, 0, 0 }, { 5, 5, 0 });
        CHECK(Near(hands::Apply(there, { 1, 0, 0 }), math::Vec3{ 5, 5, 0 }));
    }

    void Flick()
    {
        CHECK(Near(TowardHead({ 0, 0, 2 }, { 0, 0, -1 }, { 0, 0, 0 }), 2));
        CHECK(Near(TowardHead({ 0, 0, -2 }, { 0, 0, -1 }, { 0, 0, 0 }), -2));
        CHECK(Near(TowardHead({ 3, 0, 0 }, { 0, 0, -1 }, { 0, 0, 0 }), 0));
        CHECK(Near(TowardHead({ 0, 3, 4 }, { 0, 0, -1 }, { 0, 0, 0 }), 4));
        CHECK(Near(TowardHead({ 1, 1, 1 }, { 1, 2, 3 }, { 1, 2, 3 }), 0));
        CHECK(Near(FlickSpeed(0.5f, 1.4f, true), 1.4f));
        CHECK(Near(FlickSpeed(1.3f, 0.2f, true), 1.3f));
        CHECK(Near(FlickSpeed(0.5f, 1.4f, false), 0.5f));
        CHECK(Near(FlickSpeed(-0.4f, -1.0f, true), -0.4f));
        CHECK(Near(FlickSpeed(0.5f, 0.2f, false, 1.6f, true), 1.6f));
        CHECK(Near(FlickSpeed(0.5f, 0.2f, false, 1.6f, false), 0.5f));
        CHECK(Near(FlickSpeed(0.5f, 1.4f, true, 0.9f, true), 1.4f));
        Recent hand;
        for (int i = 0; i <= 10; ++i) hand.Push(i * 0.01f, { 0, 0, -0.5f + i * 0.02f });
        CHECK(Near(TowardHead(hand.Velocity(0.1f), { 0, 0, -0.3f }, {}), 2));
        for (int i = 11; i <= 30; ++i) hand.Push(i * 0.01f, { 0, 0, -0.3f });
        CHECK(Near(TowardHead(hand.Velocity(0.1f), { 0, 0, -0.3f }, {}), 0));

        CHECK(StepFlick(true, true, 1.0f, 1.2f) == FlickStep::kWait);
        CHECK(StepFlick(true, true, 1.3f, 1.2f) == FlickStep::kPull);
        CHECK(StepFlick(true, true, 1.2f, 1.2f) == FlickStep::kWait);
        CHECK(StepFlick(false, true, 5.0f, 1.2f) == FlickStep::kCancel);
        CHECK(StepFlick(true, false, 5.0f, 1.2f) == FlickStep::kCancel);
    }

    void Arc()
    {
        const math::Vec3 from{ 0, 0, 0 }, to{ 10, 0, 2 };
        CHECK(Near(ArcPoint(from, to, 0, 3), from));
        CHECK(Near(ArcPoint(from, to, 1, 3), to));
        CHECK(Near(ArcPoint(from, to, 0.5f, 3), math::Vec3{ 5, 0, 4 }));
        CHECK(Near(ArcPoint(from, to, 0.25f, 3), math::Vec3{ 2.5f, 0, 0.5f + 2.25f }));
        CHECK(Near(ArcPoint(from, to, 2, 3), to));
        CHECK(Near(ArcPoint(from, to, -1, 3), from));
        CHECK(Near(ArcPoint(from, to, 0.5f, 0), math::Vec3{ 5, 0, 1 }));
        // a quarter of the span high is about 15% longer; a true parabola's is 14.8%
        CHECK(Near(ArcSeconds(100, 0, 500), 0.2f));
        CHECK(Near(ArcSeconds(100, 25, 500), 0.2309f));
        CHECK(Near(ArcSeconds(100, 25, 0), 0));
    }

    void Present()
    {
        float ratio = 0;
        CHECK(LongSide({ -3, -3, 0 }, { 3, 3, 25 }, ratio) == 2 && Near(ratio, 25.0f / 6));
        CHECK(LongSide({ -50, -1, -2 }, { 50, 1, 2 }, ratio) == 0 && Near(ratio, 25));
        CHECK(LongSide({ 0, 0, 0 }, { 4, 4, 4 }, ratio) == 0 && Near(ratio, 1));
        CHECK(LongSide({ 0, 0, 0 }, { 0, 7, 0 }, ratio) == 1 && ratio > 1e6f);

        const math::Vec3 z{ 0, 0, 1 };
        CHECK(Near(math::Mul(TurnOnto({ 1, 0, 0 }, z), math::Vec3{ 1, 0, 0 }), z));
        CHECK(Near(math::Mul(TurnOnto({ 0, 0, -1 }, z), math::Vec3{ 0, 0, -1 }), math::Vec3{ 0, 0, -1 }));
        CHECK(Near(math::Mul(TurnOnto({ 0.1f, 0, -1 }, z), math::Vec3{ 0, 1, 0 }), math::Vec3{ 0, 1, 0 }));
        const math::Mat3 r = TurnOnto({ 1, 1, 0 }, { 0, 1, 1 });
        CHECK(Near(math::Mul(r, math::Normalized({ 1, 1, 0 })), math::Normalized({ 0, 1, 1 })));
        CHECK(Near(math::Dot(math::Column(r, 0), math::Column(r, 1)), 0) && Near(math::Length(math::Column(r, 2)), 1));

        CHECK(Near(GripLine(1, 0), math::Vec3{ 0, 0, 1 }) && Near(GripLine(0, 0), math::Vec3{ 0, 0, -1 }));
        CHECK(Near(GripLine(1, 90), math::Vec3{ 1, 0, 0 }) && Near(GripLine(0, 90), math::Vec3{ 1, 0, 0 }));

        const math::Mat3 along = math::FromColumns({ 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 });
        const math::Mat3 shown = Presented(along, { 0, 0, 1 }, GripLine(1, 0));
        CHECK(Near(OffLine(math::Mul(along, math::Vec3{ 0, 0, 1 }), GripLine(1, 0)), 90));
        CHECK(Near(OffLine(math::Mul(shown, math::Vec3{ 0, 0, 1 }), GripLine(1, 0)), 0, 0.01f));
        const math::Mat3 again = Presented(shown, { 0, 0, 1 }, GripLine(1, 0));
        for (int c = 0; c < 3; ++c) CHECK(Near(math::Column(again, c), math::Column(shown, c)));
        CHECK(Near(OffLine({ 0, 1, 1 }, { 0, 0, -1 }), 45, 0.01f));
    }

    void Mouth()
    {
        CHECK(Near(MouthAt({ 0, 0, 100 }, { 0, 1, 0 }, { 0, 0, 1 }, 7, 7), math::Vec3{ 0, 7, 93 }));
        const float c = std::cos(0.5f), s = std::sin(0.5f);
        CHECK(Near(MouthAt({ 0, 0, 100 }, { 0, c, s }, { 0, -s, c }, 7, 7), math::Vec3{ 0, 7 * c + 7 * s, 100 + 7 * s - 7 * c }));

        const math::Mat3 upright = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const math::Vec3 lo{ -3, -3, 0 }, hi{ 3, 3, 25 };
        CHECK(Near(BoxGap({ 20, 0, 10 }, upright, { 10, 0, 0 }, 1, lo, hi), 7));
        CHECK(Near(BoxGap({ 10, 0, 30 }, upright, { 10, 0, 0 }, 1, lo, hi), 5));
        CHECK(Near(BoxGap({ 11, 1, 12 }, upright, { 10, 0, 0 }, 1, lo, hi), 0));
        const math::Mat3 lying = math::FromColumns({ 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 });
        CHECK(Near(BoxGap({ 10 - 50 - 4, 0, 0 }, lying, { 10, 0, 0 }, 2, lo, hi), 4));
        CHECK(Near(BoxGap({ 10 - 20, 0, 6 + 1 }, lying, { 10, 0, 0 }, 2, lo, hi), 1));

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
        const math::Mat3 flat = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const math::Vec3 lo{ -5, -13, 0 }, hi{ 6, 11, 2 };
        CHECK(Near(SegmentBoxGap({ -20, 0, 12 }, { 20, 0, 12 }, flat, {}, 1, lo, hi), 10));
        CHECK(Near(SegmentBoxGap({ -20, 0, 1 }, { 20, 0, 1 }, flat, {}, 1, lo, hi), 0));
        CHECK(Near(IntoAngle({ 0, 1, 0 }, {}, { -20, 0, 12 }, { 20, 0, 12 }), 90, 0.01f));
        CHECK(Near(IntoAngle({ 0, 0, 1 }, {}, { -20, 0, 12 }, { 20, 0, 12 }), 0, 0.01f) && Near(IntoAngle({ 0, 0, -1 }, {}, { -20, 0, 12 }, { 20, 0, 12 }), 0, 0.01f));
        CHECK(Near(IntoAngle({ 0, 1, 1 }, {}, { -20, 0, 12 }, { 20, 0, 12 }), 45, 0.01f));
        float t = 0;
        CHECK(!HeldFor(true, 0.3f, 0.5f, t) && HeldFor(true, 0.3f, 0.5f, t) && !HeldFor(false, 0.3f, 0.5f, t) && t == 0);
    }

    void Fingers()
    {
        FingerChain c;
        c.at[0] = { 5, 0, 0 };
        c.at[1] = { 3, 0, 0 };
        c.at[2] = { 2, 0, 0 };
        const float h = 0.70710678f;
        for (int j = 0; j < 3; ++j) c.closed[j] = { h, 0, 0, h };
        auto p = FingerPoints(c, 0);
        CHECK(Near(p[0], math::Vec3{ 5, 0, 0 }) && Near(p[1], math::Vec3{ 8, 0, 0 }) && Near(p[2], math::Vec3{ 10, 0, 0 }) && Near(p[3], math::Vec3{ 12, 0, 0 }));
        p = FingerPoints(c, 1);
        CHECK(Near(p[0], math::Vec3{ 5, 0, 0 }) && Near(p[1], math::Vec3{ 5, 3, 0 }) && Near(p[2], math::Vec3{ 3, 3, 0 }) && Near(p[3], math::Vec3{ 3, 1, 0 }));
        Xform box;
        const math::Vec3 lo{ -1, -1, -1 }, hi{ 1, 1, 1 };
        box.t = { 0, 0, 50 };
        CHECK(Near(CurlToTouch(c, ShapeOf(box, lo, hi, 0), 0.5f, 1), 1));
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
        CHECK(CurlToTouch(c, ShapeOf(box, math::Vec3{ 0, 1, -1 }, slabHi, 0), 0.5f, 1) < stop);
        CHECK(Near(CurlToTouch(c, ShapeOf(box, math::Vec3{ 0, -1, -1 }, slabHi, 0), 0.5f, 1), 1));
        const float tipStop = CurlToTouch(c, ShapeOf(box, math::Vec3{ 4, -1, -1 }, math::Vec3{ 9, 3, 1 }, 0), 0.5f, 1);
        CHECK(tipStop > 0 && tipStop < 1);
        const auto tip = [&](float a_curl) { const auto q = FingerPoints(c, a_curl); return SegmentBoxGap(q[2], q[3], box.r, box.t, box.s, math::Vec3{ 4, -1, -1 }, math::Vec3{ 9, 3, 1 }, 5); };
        CHECK(tip(tipStop) > 0.5f && tip(tipStop + 1.0f / 24) <= 0.5f);
        box.r = math::FromColumns({ 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 });
        box.s = 2;
        CHECK(Near(CurlToTouch(c, ShapeOf(box, math::Vec3{ 0, -0.5f, 1 }, math::Vec3{ 10, 0.5f, 5 }, 0), 0.5f, 1), 1));   // y -10 to -2, the side it doesn't close to: never met

        CHECK(Near(SegmentGap({ -5, 0, 0 }, { 5, 0, 0 }, { 0, -5, 3 }, { 0, 5, 3 }), 3));
        CHECK(Near(SegmentGap({ 0, 0, 0 }, { 10, 0, 0 }, { 2, 4, 0 }, { 8, 4, 0 }), 4));
        CHECK(Near(SegmentGap({ 0, 0, 0 }, { 10, 0, 0 }, { 13, 4, 0 }, { 20, 4, 0 }), 5));
        box = {};
        const math::Vec3 canLo{ 2, 2, 0 }, canHi{ 10, 10, 21 };
        const HeldShape can = ShapeOf(box, canLo, canHi, 0.2f);
        CHECK(can.round && Near(can.radius, 4) && Near(can.a, math::Vec3{ 6, 6, 4 }) && Near(can.b, math::Vec3{ 6, 6, 17 }));
        CHECK(ShapeOf(box, canLo, math::Vec3{ 11, 10, 21 }, 0.2f).round && !ShapeOf(box, canLo, math::Vec3{ 12, 10, 21 }, 0.2f).round);   // 9 by 8 is; 10 by 8 isn't
        CHECK(!ShapeOf(box, canLo, canHi, 0).round);
        const math::Vec3 lowLo{ 2, 2, -10 }, lowHi{ 10, 10, 11 };
        const float onBox = CurlToTouch(c, ShapeOf(box, lowLo, lowHi, 0), 0.5f, 1), onCan = CurlToTouch(c, ShapeOf(box, lowLo, lowHi, 0.2f), 0.5f, 1);
        CHECK(onBox > 0 && onCan > onBox && onCan < 1);
        const HeldShape low = ShapeOf(box, lowLo, lowHi, 0.2f);
        const auto clear = [&](float a_curl) { const auto q = FingerPoints(c, a_curl); float g = 1e9f; for (int k = 0; k < 3; ++k) g = std::min(g, ShapeGap(low, q[k], q[k + 1])); return g; };
        CHECK(clear(onCan) > 0.5f && clear(onCan + 1.0f / 24) <= 0.5f);
    }

    void Seat()
    {
        // the palm faces the bone's -y, a little toward the thumb: FRIK's closed index finger, as the table has it
        const math::Vec3 right = PalmNormal(1), left = PalmNormal(0);
        CHECK(Near(right, math::Vec3{ 0, -0.99916f, -0.04096f }, 1e-4f) && Near(left, math::Vec3{ 0, -0.99916f, 0.04096f }, 1e-4f));
        Xform box;
        box.t = { 6, 0, -10 };
        const math::Vec3 lo{ -4, -4, 0 }, hi{ 4, 4, 21 };
        CHECK(Near(SeatDepth(box, lo, hi, math::Vec3{ 0, -1, 0 }, 1.5f), 5.5f));
        box.t = { 6, -20, -10 };
        CHECK(SeatDepth(box, lo, hi, math::Vec3{ 0, -1, 0 }, 1.5f) == 0);
        box.r = math::FromColumns({ 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 });
        box.t = { 6, 9.5f, 0 };
        box.s = 0.5f;
        CHECK(Near(SeatDepth(box, lo, hi, math::Vec3{ 0, -1, 0 }, 1.5f), 11));
        // the box's corner gives 10 * 1.41 + 1.5, the points 10 + 1.5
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
        shaft.t = { 6, 0, -30 };
        CHECK(Near(SeatDepthNearPalm(shaft, shovel, math::Vec3{ 0, -1, 0 }, 1.5f, math::Vec3{ 6, 0, 0 }, line, 4), 12.5f, 0.01f));
        shaft.t = { 6, 0, -60 };
        CHECK(Near(SeatDepthNearPalm(shaft, shovel, math::Vec3{ 0, -1, 0 }, 1.5f, math::Vec3{ 6, 0, 0 }, line, 4), 12.5f, 0.01f));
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
        Xform pole;
        pole.t = { 0, 50, 100 };
        Xform handA, handB;
        handA.t = { -20, 50, 100 };
        handB.t = { 20, 50, 100 };
        handB.r = math::FromColumns({ 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 });
        const Xform inA = HeldIn(handA, pole), inB = HeldIn(handB, pole);
        Xform t = TwoHandTarget(handA, inA, handB, inB, 1);
        CHECK(Near(t.t, pole.t) && Near(math::Column(t.r, 0), math::Vec3{ 1, 0, 0 }));
        CHECK(Near(OffItsPlace(handA, t, inA), 0) && Near(OffItsPlace(handB, t, inB), 0));
        Xform raised = handB;
        raised.t.z += 40;
        t = TwoHandTarget(handA, inA, raised, inB, 1);
        const math::Vec3 along = math::Column(t.r, 0), want = math::Normalized(math::Vec3{ 40, 0, 40 });
        CHECK(Near(along, want, 1e-4f) && Near(t.t, math::Vec3{ 0, 50, 120 }, 1e-3f));
        CHECK(Near(OffItsPlace(handA, t, inA), OffItsPlace(raised, t, inB), 1e-3f));   // each off by the same, as the hands are further apart than the places
        Xform apart = handB;
        apart.t.x += 30;
        t = TwoHandTarget(handA, inA, apart, inB, 1);
        CHECK(Near(OffItsPlace(handA, t, inA), 15, 1e-3f) && Near(OffItsPlace(apart, t, inB), 15, 1e-3f));
        const Xform close = HeldIn(handA, pole);
        t = TwoHandTarget(handA, inA, handA, close, 1);
        CHECK(Near(t.t, HeldAt(handA, inA).t));
        CHECK(Near(math::Column(math::TurnFromTo({ 1, 0, 0 }, { 0, 2, 0 }), 0), math::Vec3{ 0, 1, 0 }));
        CHECK(Near(math::Column(math::TurnFromTo({ 1, 0, 0 }, { -1, 0, 0 }), 0), math::Vec3{ 1, 0, 0 }));
    }

    void Throw()
    {
        Recent r;
        CHECK(Near(r.Velocity(0.1f), math::Vec3{}));
        r.Push(0, { 0, 0, 0 });
        CHECK(Near(r.Velocity(0.1f), math::Vec3{}));
        for (int i = 1; i <= 20; ++i) r.Push(i * 0.01f, { i * 0.02f, 0, 0 });
        CHECK(Near(r.Velocity(0.1f), math::Vec3{ 2, 0, 0 }));

        Recent stopped;
        for (int i = 0; i <= 10; ++i) stopped.Push(i * 0.01f, { i * 0.02f, 0, 0 });
        for (int i = 11; i <= 30; ++i) stopped.Push(i * 0.01f, { 0.2f, 0, 0 });
        CHECK(Near(stopped.Velocity(0.1f), math::Vec3{}));

        Recent many;
        for (int i = 0; i < 500; ++i) many.Push(i * 0.01f, { i * 0.03f, 0, 0 });
        CHECK(Near(many.Velocity(0.1f), math::Vec3{ 3, 0, 0 }));

        RecentTurn turn;
        CHECK(Near(turn.Spin(0.1f), math::Vec3{}));
        for (int i = 0; i < 100; ++i) turn.Push(i * 0.01f, math::RotZ(i * 0.03f));
        CHECK(Near(turn.Spin(0.1f), math::Vec3{ 0, 0, 3 }));
        turn.Clear();
        CHECK(Near(turn.Spin(0.1f), math::Vec3{}));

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
        const std::array<float, 4> noRun{ 0, 70, 70, 70 };
        CHECK(std::fabs(PlannerSpeed(70, noRun) - 1) < 1e-5f);
        CHECK(PlannerSpeed(71, noRun) == 3);
    }

    void Stretched()
    {
        CHECK(StretchAction(21.9f, 22, 5, 2) == Stretch::Hold);
        CHECK(StretchAction(22, 22, 5, 2) == Stretch::Hold);
        CHECK(StretchAction(22.5f, 22, 1.9f, 2) == Stretch::LetGo);
        CHECK(StretchAction(22.5f, 22, 2, 2) == Stretch::Knock);
        CHECK(StretchAction(140, 22, 9, 0) == Stretch::LetGo);
        CHECK(StretchActionWalked(250, 22, 600, true, 0.5f, 2) == Stretch::Hold);
        CHECK(StretchActionWalked(601, 22, 600, true, 0.5f, 2) == Stretch::LetGo);
        CHECK(StretchActionWalked(23, 22, 600, true, 2.9f, 2) == Stretch::Knock);
        CHECK(StretchActionWalked(23, 22, 600, false, 0.5f, 2) == Stretch::LetGo);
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
        CHECK(!LostHold(5, 10, 0.1f, 0.25f, t));
        CHECK(t == 0);
    }

    void Heavy()
    {
        CHECK(Near(HeavyShare(1, 10, 0.25f), 1));
        CHECK(Near(HeavyShare(10, 10, 0.25f), 1));
        CHECK(Near(HeavyShare(20, 10, 0.25f), 0.5f));
        CHECK(Near(HeavyShare(100, 10, 0.25f), 0.25f));
        CHECK(Near(HeavyShare(100, 0, 0.25f), 1));
        CHECK(Near(HeavyShare(100, 10, 2), 1));
    }

    void ThrownByWeight()
    {
        CHECK(Near(ThrownDamage(8, 5, 2.5f), 20));
        CHECK(Near(ThrownDamage(16, 5, 2.5f), 40));
        CHECK(Near(ThrownDamage(8, 10, 2.5f), 40));
        CHECK(Near(ThrowCost(8, 5, 2), 16));
        CHECK(Near(ThrowCost(16, 5, 2), 32));
        CHECK(Near(ThrowCost(8, 10, 2), 8));
        CHECK(ThrowCost(8, 10, 2) < ThrowCost(8, 5, 2) && ThrownDamage(8, 10, 2.5f) > ThrownDamage(8, 5, 2.5f));
        CHECK(Near(ThrownDamage(8, 0, 2.5f), 4) && Near(ThrowCost(8, -3, 2), 80));
        CHECK(ThrownDamage(0, 5, 2.5f) == 0 && ThrowCost(0, 5, 2) == 0 && ThrownDamage(-1, 5, 2.5f) == 0);
        CHECK(ThrowCost(8, 5, 0) == 0);
        CHECK(Near(CostPaid(16, 8), 0.5f) && Near(CostPaid(16, 40), 1) && Near(CostPaid(16, 0), 0) && Near(CostPaid(0, 0), 1));
    }

    void Carry()
    {
        PlayerMotion p;
        CHECK(Near(p.Step(0.00f, { 0, 0, 0 }, 0.05f, 150), math::Vec3{}));
        CHECK(!p.Known());
        CHECK(Near(p.Step(0.01f, { 0, 0, 0 }, 0.05f, 150), math::Vec3{}));
        CHECK(p.Known());
        CHECK(Near(p.Step(0.02f, { 0, 0, 0 }, 0.05f, 150), math::Vec3{}));
        math::Vec3 sum{};
        for (int i = 1; i <= 20; ++i) sum = math::Add(sum, p.Step(0.02f + i * 0.01f, { i * 3.0f, 0, 0 }, 0.05f, 150));
        CHECK(Near(sum, math::Vec3{ 300, 0, 0 }, 0.5f));
        CHECK(Near(p.velocity, math::Vec3{ 300, 0, 0 }, 0.5f));
        CHECK(Near(p.Step(0.23f, { 63, 0, 0 }, 0.05f, 150), math::Vec3{}, 0.5f));
        CHECK(Near(p.Step(0.24f, { 2063, 0, 0 }, 0.05f, 150), math::Vec3{}));
        CHECK(!p.Known());
        CHECK(Near(p.Step(0.25f, { 2066, 0, 0 }, 0.05f, 150), math::Vec3{}));
        CHECK(p.Known());
        PlayerMotion q;
        q.Step(0.00f, {}, 0, 150);
        q.Step(0.01f, {}, 0, 150);
        CHECK(Near(q.Step(0.02f, { 3, 0, 0 }, 0, 150), math::Vec3{ 300, 0, 0 }, 0.5f));

        CHECK(Near(CapBeside({ 400, 0, 0 }, { 300, 0, 0 }, 334), math::Vec3{ 400, 0, 0 }));
        CHECK(Near(CapBeside({ 900, 0, 0 }, { 300, 0, 0 }, 334), math::Vec3{ 634, 0, 0 }));
        CHECK(Near(CapBeside({ 0, 500, 0 }, {}, 100), math::Vec3{ 0, 100, 0 }));
        // the 1500 below: a still showed 9 units behind after a 6 ms frame
        CHECK(Near(LeadWith({}, { 300, 0, 0 }, 334), math::Vec3{ 300, 0, 0 }));
        CHECK(Near(LeadWith({ 1500, 0, 0 }, { 300, 0, 0 }, 334), math::Vec3{ 634, 0, 0 }));
        CHECK(Near(LeadWith({ 0, 0, 0 }, { 500, 0, 0 }, 334), math::Vec3{ 500, 0, 0 }));
        CHECK(Near(LeadWith({ -100, 0, 0 }, { 500, 0, 0 }, 334), math::Vec3{ 400, 0, 0 }));

        const math::Vec3 lo{ -20, -15, 0 }, hi{ 20, 15, 1 };
        const math::Mat3 level = math::RotZ(0);
        CHECK(RestsIn({ 100, 0, 53 }, level, { 100, 0, 50 }, 1, lo, hi, 12));
        CHECK(RestsIn({ 110, 5, 50.5f }, level, { 100, 0, 50 }, 1, lo, hi, 12));
        CHECK(!RestsIn({ 100, 0, 70 }, level, { 100, 0, 50 }, 1, lo, hi, 12));
        CHECK(!RestsIn({ 125, 0, 53 }, level, { 100, 0, 50 }, 1, lo, hi, 12));
        CHECK(!RestsIn({ 100, 0, 45 }, level, { 100, 0, 50 }, 1, lo, hi, 12));
        CHECK(!RestsIn({ 100, 0, 53 }, level, { 100, 0, 50 }, 1, lo, hi, 0));
        const math::Mat3 turned = math::RotZ(1.5707964f);
        CHECK(RestsIn({ 100, 18, 53 }, turned, { 100, 0, 50 }, 1, lo, hi, 12));
        CHECK(!RestsIn({ 118, 0, 53 }, turned, { 100, 0, 50 }, 1, lo, hi, 12));
        CHECK(RestsIn({ 135, 0, 53 }, level, { 100, 0, 50 }, 2, lo, hi, 12));
        const math::Mat3 tipped = math::RotX(1.5707964f);
        const math::Vec3 colZ = math::Column(tipped, 2);
        CHECK(Near(std::fabs(colZ.y), 1.0f));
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
    CHECK(FingerHintOn(true, 0.2f, 0.9f, -1, 0.3f));
    CHECK(!FingerHintOn(true, 0.9f, 0.9f, -1, 0.3f));     // at the limit: off, as HIGGS's < is
    CHECK(!FingerHintOn(false, 0.0f, 0.9f, -1, 0.3f));
    CHECK(FingerHintOn(false, 2.0f, 0.9f, 0.1f, 0.3f));
    CHECK(!FingerHintOn(false, 0.0f, 0.9f, 0.3f, 0.3f));
    CHECK(!FingerHintOn(false, 0.0f, 0.9f, 0.1f, 0.0f));
}

static void TrapGap()
{
    using ngvr::math::Vec3;
    const auto I = ngvr::math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
    const Vec3 lo{ -20, -20, 0 }, hi{ 20, 20, 2 };
    const auto gap = [&](Vec3 a_a, Vec3 a_b, Vec3 a_t) { return SegmentBoxGap(a_a, a_b, I, a_t, 1, lo, hi) - 1.5f; };
    CHECK(gap({ -3, 0, 4 }, { 4, 0, 4 }, {}) < 1.0f);
    CHECK(gap({ 0, 0, 1 }, { 7, 0, 1 }, {}) < 0);
    CHECK(gap({ 0, 0, 30 }, { 0, 0, 37 }, {}) > 25);
    CHECK(gap({ 30, 0, 1 }, { 23, 0, 1 }, {}) < 1.6f);
    CHECK(gap({ 30, 0, 1 }, { 23, 0, 1 }, { 100, 0, 0 }) > 48);
}

static void Landing()
{
    using ngvr::math::Vec3;
    CHECK(!Landed(Vec3{ 0, 0, -4.0f }, Vec3{ 0, 0, -4.33f }, 1));   // falling at 30 frames a second: gravity's change only
    CHECK(Landed(Vec3{ 0, 0, -4.4f }, Vec3{ 0, 0, 0.5f }, 1));
    CHECK(Landed(Vec3{ 3, 0, 0 }, Vec3{ 0, 2.5f, 0 }, 1));
    CHECK(!Landed(Vec3{ 3, 0, 0 }, Vec3{ 2.5f, 0, 0 }, 1));
    CHECK(Landed(Vec3{ 3, 0, 0 }, Vec3{ 2, 0, 0 }, 1));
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
