// StabTests.cpp - [Melee] bStab's sums: a thrust told from a slash, and a blade held where it went in.
#include "StabLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    namespace m = ngvr::math;
    using ngvr::hands::Xform;
    using namespace ngvr::stab;
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }
    bool Near(const m::Vec3& a, const m::Vec3& b, float e = 1e-3f) { return Near(a.x, b.x, e) && Near(a.y, b.y, e) && Near(a.z, b.z, e); }
    Xform At(float x, float y, float z) { Xform f; f.t = { x, y, z }; return f; }

    void Thrusts()
    {
        // A blade along +y: the tip moving along it is a thrust, across it a slash, and the cone's edge decides between.
        const m::Vec3 hilt{ 0, 0, 0 }, tip{ 0, 30, 0 };
        CHECK(IsThrust({ 0, 20, 0 }, hilt, tip, 35));
        CHECK(!IsThrust({ 10, 30, 0 }, hilt, tip, 35));
        const float d20 = 20 * 3.14159265f / 180, d50 = 50 * 3.14159265f / 180;
        CHECK(IsThrust(m::Sub(tip, { std::sin(d20), std::cos(d20), 0 }), hilt, tip, 35));
        CHECK(!IsThrust(m::Sub(tip, { std::sin(d50), std::cos(d50), 0 }), hilt, tip, 35));
        CHECK(!IsThrust({ 0, 40, 0 }, hilt, tip, 35));   // pulled back
        CHECK(!IsThrust(tip, hilt, tip, 35));             // no move
        // bLogThrusts: the same tests as angles.
        CHECK(Near(ThrustDegrees(m::Sub(tip, { std::sin(d20), std::cos(d20), 0 }), hilt, tip), 20, 0.01f));
        CHECK(Near(ThrustDegrees({ 0, 40, 0 }, hilt, tip), 180, 0.01f));
        CHECK(Near(ThrustDegrees({ 0, -2, 0 }, hilt, tip, true), 0, 0.01f));
        CHECK(ThrustDegrees(tip, hilt, tip) < 0);
        // bStabByHilt: a 137-unit blade (the Super Mutant Shishkebab) pushed 2 units along its way while the wrist turns it 1.5 degrees
        // down: the tip goes 3.6 down and 2 along, 61 degrees off, not a thrust; the hilt went straight along it, which is one.
        const m::Vec3 longTip{ 0, 139, 0 }, wasHilt{ 0, -2, 0 };
        const float turn = 1.5f * 3.14159265f / 180;
        const m::Vec3 wasTip{ 0, -2 + 137 * std::cos(turn), 137 * std::sin(turn) };
        CHECK(!IsThrust(wasTip, { 0, 0, 0 }, { 0, 137, 0 }, 35));
        CHECK(IsThrust(wasHilt, { 0, 0, 0 }, { 0, 137, 0 }, 35, true));
        CHECK(!IsThrust({ 0, 2, 0 }, { 0, 0, 0 }, longTip, 35, true));   // the hilt pulled back
        CHECK(!IsThrust({ 3, 0, 0 }, { 0, 0, 0 }, longTip, 35, true));   // the hilt across

        // fStabHiltConeDegrees, fStabHiltMostTurn: that same push is a push. Its tip turned 3.6 units about the hilt for the hilt's 2, taken
        // as at 30 units along the 137: 0.39 of the hilt's move.
        CHECK(Near(TurnShare(wasHilt, wasTip, { 0, 0, 0 }, { 0, 137, 0 }, 30), 137 * std::sin(turn) * 30 / 137 / 2, 0.01f));
        CHECK(IsPush(wasHilt, wasTip, { 0, 0, 0 }, { 0, 137, 0 }, 75, 1, 30));
        // A knife (19 units) pushed straight ahead with its blade tipped 56 degrees down from that way (tlh0, the -25 Calibrate pitch): the
        // whole blade moved, no turn. Not the tip's thrust at 35 degrees; a push at 75.
        const float d56 = 56 * 3.14159265f / 180;
        const m::Vec3 knifeTip{ 0, 19 * std::cos(d56), -19 * std::sin(d56) }, push{ 0, 3, 0 };
        CHECK(!IsThrust(m::Sub(knifeTip, push), { 0, 0, 0 }, knifeTip, 35));
        CHECK(Near(TurnShare(m::Sub({ 0, 0, 0 }, push), m::Sub(knifeTip, push), { 0, 0, 0 }, knifeTip, 30), 0, 1e-4f));
        CHECK(IsPush(m::Sub({ 0, 0, 0 }, push), m::Sub(knifeTip, push), { 0, 0, 0 }, knifeTip, 75, 1, 30));
        CHECK(!IsPush(m::Sub({ 0, 0, 0 }, push), m::Sub(knifeTip, push), { 0, 0, 0 }, knifeTip, 50, 1, 30));   // a narrower cone
        // The Chinese Greatsword's slash at 19:47:55.776 (6 December): a 140-unit blade, the hilt 1.15 m/s 13 degrees off it, the tip
        // 8.8 m/s across. Per frame at 90 a second: the hilt 0.89 units along, the tip 6.8 across. The hilt alone was a thrust (it stuck in);
        // with the turn it's a slash.
        const float d13 = 13 * 3.14159265f / 180;
        const m::Vec3 swordTip{ 0, 140, 0 }, hiltMove{ 0.89f * std::sin(d13), 0.89f * std::cos(d13), 0 };
        const m::Vec3 tipMove = m::Add(hiltMove, { 6.8f, 0, 0 });
        CHECK(IsThrust(m::Scale(hiltMove, -1), { 0, 0, 0 }, swordTip, 35, true));
        const float slashShare = TurnShare(m::Scale(hiltMove, -1), m::Sub(swordTip, tipMove), { 0, 0, 0 }, swordTip, 30);
        CHECK(slashShare > 1.5f);
        CHECK(!IsPush(m::Scale(hiltMove, -1), m::Sub(swordTip, tipMove), { 0, 0, 0 }, swordTip, 75, 1, 30));
        // The hilt pommel first, however little it turns: no push.
        CHECK(!IsPush({ 0, 2, 0 }, { 0, 139, 0 }, { 0, 0, 0 }, { 0, 137, 0 }, 75, 1, 30));
        CHECK(TurnShare({ 0, 0, 0 }, { 0, 137, 0 }, { 0, 0, 0 }, { 0, 137, 0 }, 30) < 0);   // the hilt still
    }

    // A 30-unit blade, hilt at the weapon's origin, going 5 in at a node 25 along.
    Pin Stuck() { return PinAt(At(0, 0, 0), At(0, 25, 0), { 0, 25, 0 }, { 0, 0, 0 }, { 0, 30, 0 }, 0.5f); }

    void Pins()
    {
        const Pin p = Stuck();
        CHECK(Near(p.depth, 5) && Near(p.most, 15) && Near(p.onNode.t, { 0, -25, 0 }));
        // A contact past the tip is no depth; the depth never passes the most.
        CHECK(Near(PinAt(At(0, 0, 0), At(0, 25, 0), { 0, 40, 0 }, { 0, 0, 0 }, { 0, 30, 0 }, 0.5f).depth, 0));
        CHECK(Near(PinAt(At(0, 0, 0), At(0, 0, 0), { 0, 0, 0 }, { 0, 0, 0 }, { 0, 30, 0 }, 0.5f).depth, 15));
    }

    void Holds()
    {
        const Pin p = Stuck();
        // The node moved 10 east and the hand pushed 5 further in: the blade goes with the node, 5 deeper, and the hand is 10 off it.
        const Held h = HeldAt(p, At(10, 25, 0), At(0, 5, 0));
        CHECK(Near(h.depth, 10) && Near(h.weapon.t, { 10, 5, 0 }) && Near(h.off, 10) && !Out(h, 25));
        CHECK(Out(h, 8));
        // Pushed far: no deeper than the most.
        const Held deep = HeldAt(p, At(0, 25, 0), At(0, 50, 0));
        CHECK(Near(deep.depth, 15) && Near(deep.weapon.t, { 0, 10, 0 }));
        // Pulled back past where it went in: out.
        const Held pulled = HeldAt(p, At(0, 25, 0), At(0, -10, 0));
        CHECK(pulled.depth < 0 && Out(pulled, 25));
        // The hand still: it stays as it went in.
        const Held still = HeldAt(p, At(0, 25, 0), At(0, 0, 0));
        CHECK(Near(still.depth, 5) && Near(still.weapon.t, { 0, 0, 0 }) && Near(still.off, 0));
    }

    void Slack()
    {
        // fStabPullUnits 8: pushed 5 further in, the blade holds at 10 when the hand comes back to where it went in (5 back off it),
        // and only comes out with the hand 8 back from it.
        Pin p = Stuck();
        const Held in = HeldAt(p, At(0, 25, 0), At(0, 5, 0), 8);
        CHECK(Near(in.depth, 10) && Near(in.blade, 10) && !Out(in, 25, 8));
        Reach(p, in);
        CHECK(Near(p.reached, 10));
        const Held back = HeldAt(p, At(0, 25, 0), At(0, 0, 0), 8);
        CHECK(Near(back.depth, 5) && Near(back.blade, 10) && Near(back.weapon.t, { 0, 5, 0 }) && Near(back.off, 5) && !Out(back, 25, 8));
        Reach(p, back);
        CHECK(Near(p.reached, 10));
        const Held out = HeldAt(p, At(0, 25, 0), At(0, -3.5f, 0), 8);
        CHECK(Near(out.depth, 1.5f) && PulledOut(out, 8) && Out(out, 25, 8));
        // Without the slack the blade goes back with the hand, and out only past where it went in.
        const Held none = HeldAt(p, At(0, 25, 0), At(0, -3.5f, 0));
        CHECK(Near(none.blade, 1.5f) && Near(none.weapon.t, { 0, -3.5f, 0 }) && !Out(none, 25));
        // A sideways pull still breaks it at a_break.
        CHECK(Out(HeldAt(p, At(0, 25, 0), At(30, 5, 0), 8), 25, 8));
    }

    void Turns()
    {
        // The node turned a quarter round z (its +y now the world's -x): the blade turns with it about the node.
        const Pin p = Stuck();
        Xform node = At(0, 25, 0);
        node.r = m::RotZ(3.14159265f / 2);
        const Xform hand = ngvr::hands::Compose(node, p.onNode);   // a hand holding the blade as it's turned
        const Held h = HeldAt(p, node, hand);
        CHECK(Near(ngvr::hands::Apply(h.weapon, { 0, 30, 0 }), { -5, 25, 0 }) && Near(h.depth, 5) && Near(h.off, 0));
        // The hand not turned with it, its blade pointing north: its tip is 30 back along the stuck blade's way (west), so it's out.
        CHECK(Out(HeldAt(p, node, At(25, 25, 0)), 25));
    }
}

int main()
{
    Thrusts();
    Pins();
    Holds();
    Slack();
    Turns();
    std::printf("StabTests passed\n");
    return 0;
}
