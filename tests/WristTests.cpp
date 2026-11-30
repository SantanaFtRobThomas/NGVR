// WristTests.cpp - the elbow turned round the line from the shoulder to the hand, for a wrist that can be made.
#include "WristLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::arm::wrist;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }

    // An elbow for bones a_upper and a_fore, bent towards a_pole.
    Vec3 ElbowToward(const Vec3& a_shoulder, const Vec3& a_hand, float a_upper, float a_fore, const Vec3& a_pole)
    {
        const Vec3 line = math::Sub(a_hand, a_shoulder);
        const float d = math::Length(line);
        const Vec3 along = math::Scale(line, 1.0f / d);
        const float a = (a_upper * a_upper - a_fore * a_fore + d * d) / (2 * d);
        const float h = std::sqrt(std::max(a_upper * a_upper - a * a, 0.0f));
        const Vec3 side = math::Normalized(math::Sub(a_pole, math::Scale(along, math::Dot(a_pole, along))));
        return math::Add(a_shoulder, math::Add(math::Scale(along, a), math::Scale(side, h)));
    }

    // The forearm's rest frame for this elbow, as WristAt builds it, a quarter turn round for the right arm: a hand there is unbent and unrolled.
    Mat3 RestHand(const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand)
    {
        const Vec3 ux = math::Normalized(math::Sub(a_elbow, a_shoulder)), fx = math::Normalized(math::Sub(a_hand, a_elbow));
        const Vec3 inner = math::Normalized(math::Sub(fx, math::Scale(ux, math::Dot(fx, ux))));
        const Vec3 hinge = math::Cross(ux, inner);
        return hands::RollX(math::FromColumns(fx, math::Cross(hinge, fx), hinge), math::Rad(90));
    }
}

int main()
{
    const Settings s;
    const Vec3 shoulder{ 0, 0, 0 }, hand{ 4, 26, -8 };   // right arm, forward and a little down: z up, y forward, x right
    const Vec3 outward = ElbowToward(shoulder, hand, 18, 18.5f, { 1, -0.3f, -0.2f });   // the elbow out to the side, as wb6 had it
    CHECK(Near(math::Length(math::Sub(outward, shoulder)), 18, 1e-2f) && Near(math::Length(math::Sub(hand, outward)), 18.5f, 1e-2f));

    {   // A hand at rest on this forearm: nothing to mend, so no turn.
        const Mat3 rest = RestHand(shoulder, outward, hand);
        const Wrist w = WristAt(1, shoulder, outward, hand, rest);
        CHECK(Near(w.bend, 0, 0.05f) && Near(w.roll, 0, 0.05f));
        CHECK(Near(BestTurn(1, shoulder, outward, hand, rest, 0, s), 0, 1e-4f));
    }
    {   // The turn keeps both bones and the hand where they are.
        const Vec3 turned = TurnedElbow(shoulder, outward, hand, math::Rad(70));
        CHECK(Near(math::Length(math::Sub(turned, shoulder)), 18, 1e-2f) && Near(math::Length(math::Sub(hand, turned)), 18.5f, 1e-2f));
        CHECK(math::Length(math::Sub(turned, outward)) > 5);
    }
    {   // The hand pointing up and forward, as a gun held up: bent far from a forearm that comes in from the side. Turned, the elbow goes
        // under the hand and the bend comes down to what a wrist does.
        const Vec3 x = math::Normalized({ 0, 0.5f, 1 });
        const Vec3 y = math::Normalized(math::Cross({ 1, 0, 0 }, x));   // its side
        const Mat3 up = math::FromColumns(x, y, math::Cross(x, y));
        const Wrist before = WristAt(1, shoulder, outward, hand, up);
        std::printf("up before: bend %.1f roll %.1f\n", before.bend, before.roll);
        CHECK(before.bend > 60);
        const float turn = BestTurn(1, shoulder, outward, hand, up, 0, s);
        const Vec3 elbow = TurnedElbow(shoulder, outward, hand, turn);
        const Wrist after = WristAt(1, shoulder, elbow, hand, up);
        std::printf("up: bend %.0f roll %.0f, turned %.0f degrees: bend %.0f roll %.0f, the elbow at (%.1f %.1f %.1f)\n", before.bend, before.roll, math::Deg(turn), after.bend,
            after.roll, elbow.x, elbow.y, elbow.z);
        CHECK(after.bend < before.bend - 20);
        CHECK(Cost(after, s) < Cost(before, s) * 0.5f);
        CHECK(elbow.z < outward.z);   // lower
    }
    {   // Rolled half round from the forearm's rest, not bent: the turn takes most of the roll away.
        const Mat3 rolled = hands::RollX(RestHand(shoulder, outward, hand), math::Rad(160));
        const Wrist before = WristAt(1, shoulder, outward, hand, rolled);
        CHECK(Near(std::fabs(before.roll), 160, 0.5f) && before.bend < 1);
        const float turn = BestTurn(1, shoulder, outward, hand, rolled, 0, s);
        const Wrist after = WristAt(1, shoulder, TurnedElbow(shoulder, outward, hand, turn), hand, rolled);
        std::printf("rolled: roll %.0f, turned %.0f degrees: bend %.0f roll %.0f\n", before.roll, math::Deg(turn), after.bend, after.roll);
        CHECK(Cost(after, s) < Cost(before, s) * 0.5f);
        CHECK(std::fabs(after.roll) < std::fabs(before.roll) - 40);
    }
    {   // Last frame's turn holds it where two answers cost about the same, and the steps go the short way round.
        CHECK(Near(Toward(0, 1, 0.25f), 0.25f));
        CHECK(Near(std::fabs(Toward(3.0f, -3.0f, 0.5f)), math::kPi, 1e-3f));   // across pi, not back through 0
        CHECK(Near(Wrapped(3 * math::kPi), math::kPi, 1e-4f) || Near(Wrapped(3 * math::kPi), -math::kPi, 1e-4f));
    }
    {   // [Hands] fTwoHandWrist*MostDegrees: the hand's bend in its own axes, palm -y, and the least turn back within the limits.
        const float d = math::Rad(30);
        const Vec3 bentBack{ std::cos(d), -std::sin(d), 0 };   // the forearm's way in the hand's axes for a hand bent back 30
        CHECK(Near(BentOf(bentBack).back, 30, 1e-2f) && Near(BentOf(bentBack).side, 0, 1e-2f));
        CHECK(Near(BentOf(Vec3{ std::cos(d), std::sin(d), 0 }).back, -30, 1e-2f));   // bent in, towards the palm
        Mat3 turn;
        Bent was;
        CHECK(!LimitTurn(bentBack, Limit{ 40, 60, 25 }, turn, &was) && Near(was.back, 30, 1e-2f));   // within: no turn
        CHECK(LimitTurn(bentBack, Limit{ 15, 60, 25 }, turn));
        const Bent now = BentOf(math::Mul(turn, bentBack));   // the turn in the hand's axes takes the forearm's way to the limit
        CHECK(Near(now.back, 15, 1e-2f) && Near(now.side, 0, 1e-2f));
        // The hand's axes after: its old times the turn's transpose, so the forearm in them is the limited way.
        const Mat3 handAxes = math::FromColumns(Vec3{ 0, 1, 0 }, Vec3{ -1, 0, 0 }, Vec3{ 0, 0, 1 });
        const Vec3 forearm = math::Mul(handAxes, bentBack);   // the world's forearm way for that hand
        const Mat3 after = math::Mul(handAxes, math::Transpose(turn));
        CHECK(Near(BentOf(math::Mul(math::Transpose(after), forearm)).back, 15, 1e-2f));
        const Vec3 sideAndIn = math::Normalized(Vec3{ 1, 0.9f, -0.7f });   // in 42 and to the side 35
        CHECK(LimitTurn(sideAndIn, Limit{ 15, 60, 25 }, turn));
        const Bent both = BentOf(math::Mul(turn, sideAndIn));
        CHECK(Near(both.back, BentOf(sideAndIn).back, 1e-1f) && Near(both.side, 25, 1e-1f));   // only the side past its limit is moved
    }
    std::printf("Wrist tests passed\n");
    return 0;
}
