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
        const m::Vec3 hilt{ 0, 0, 0 }, tip{ 0, 30, 0 };
        CHECK(IsThrust({ 0, 20, 0 }, hilt, tip, 35));
        CHECK(!IsThrust({ 10, 30, 0 }, hilt, tip, 35));
        const float d20 = 20 * 3.14159265f / 180, d50 = 50 * 3.14159265f / 180;
        CHECK(IsThrust(m::Sub(tip, { std::sin(d20), std::cos(d20), 0 }), hilt, tip, 35));
        CHECK(!IsThrust(m::Sub(tip, { std::sin(d50), std::cos(d50), 0 }), hilt, tip, 35));
        CHECK(!IsThrust({ 0, 40, 0 }, hilt, tip, 35));
        CHECK(!IsThrust(tip, hilt, tip, 35));
        CHECK(Near(ThrustDegrees(m::Sub(tip, { std::sin(d20), std::cos(d20), 0 }), hilt, tip), 20, 0.01f));
        CHECK(Near(ThrustDegrees({ 0, 40, 0 }, hilt, tip), 180, 0.01f));
        CHECK(Near(ThrustDegrees({ 0, -2, 0 }, hilt, tip, true), 0, 0.01f));
        CHECK(ThrustDegrees(tip, hilt, tip) < 0);
        // a 137-unit blade pushed 2 along while turned 1.5 degrees down: tip 61 degrees off, hilt straight along
        const m::Vec3 longTip{ 0, 139, 0 }, wasHilt{ 0, -2, 0 };
        const float turn = 1.5f * 3.14159265f / 180;
        const m::Vec3 wasTip{ 0, -2 + 137 * std::cos(turn), 137 * std::sin(turn) };
        CHECK(!IsThrust(wasTip, { 0, 0, 0 }, { 0, 137, 0 }, 35));
        CHECK(IsThrust(wasHilt, { 0, 0, 0 }, { 0, 137, 0 }, 35, true));
        CHECK(!IsThrust({ 0, 2, 0 }, { 0, 0, 0 }, longTip, 35, true));
        CHECK(!IsThrust({ 3, 0, 0 }, { 0, 0, 0 }, longTip, 35, true));

        CHECK(Near(TurnShare(wasHilt, wasTip, { 0, 0, 0 }, { 0, 137, 0 }, 30), 137 * std::sin(turn) * 30 / 137 / 2, 0.01f));
        CHECK(IsPush(wasHilt, wasTip, { 0, 0, 0 }, { 0, 137, 0 }, 75, 1, 30));
        const float d56 = 56 * 3.14159265f / 180;
        const m::Vec3 knifeTip{ 0, 19 * std::cos(d56), -19 * std::sin(d56) }, push{ 0, 3, 0 };
        CHECK(!IsThrust(m::Sub(knifeTip, push), { 0, 0, 0 }, knifeTip, 35));
        CHECK(Near(TurnShare(m::Sub({ 0, 0, 0 }, push), m::Sub(knifeTip, push), { 0, 0, 0 }, knifeTip, 30), 0, 1e-4f));
        CHECK(IsPush(m::Sub({ 0, 0, 0 }, push), m::Sub(knifeTip, push), { 0, 0, 0 }, knifeTip, 75, 1, 30));
        CHECK(!IsPush(m::Sub({ 0, 0, 0 }, push), m::Sub(knifeTip, push), { 0, 0, 0 }, knifeTip, 50, 1, 30));
        // the Chinese Greatsword's slash: the hilt alone read as a thrust and stuck in; with the turn it's a slash
        const float d13 = 13 * 3.14159265f / 180;
        const m::Vec3 swordTip{ 0, 140, 0 }, hiltMove{ 0.89f * std::sin(d13), 0.89f * std::cos(d13), 0 };
        const m::Vec3 tipMove = m::Add(hiltMove, { 6.8f, 0, 0 });
        CHECK(IsThrust(m::Scale(hiltMove, -1), { 0, 0, 0 }, swordTip, 35, true));
        const float slashShare = TurnShare(m::Scale(hiltMove, -1), m::Sub(swordTip, tipMove), { 0, 0, 0 }, swordTip, 30);
        CHECK(slashShare > 1.5f);
        CHECK(!IsPush(m::Scale(hiltMove, -1), m::Sub(swordTip, tipMove), { 0, 0, 0 }, swordTip, 75, 1, 30));
        CHECK(!IsPush({ 0, 2, 0 }, { 0, 139, 0 }, { 0, 0, 0 }, { 0, 137, 0 }, 75, 1, 30));
        CHECK(TurnShare({ 0, 0, 0 }, { 0, 137, 0 }, { 0, 0, 0 }, { 0, 137, 0 }, 30) < 0);
    }

    Pin Stuck() { return PinAt(At(0, 0, 0), At(0, 25, 0), { 0, 25, 0 }, { 0, 0, 0 }, { 0, 30, 0 }, 0.5f); }

    void Pins()
    {
        const Pin p = Stuck();
        CHECK(Near(p.depth, 5) && Near(p.most, 15) && Near(p.onNode.t, { 0, -25, 0 }));
        CHECK(Near(PinAt(At(0, 0, 0), At(0, 25, 0), { 0, 40, 0 }, { 0, 0, 0 }, { 0, 30, 0 }, 0.5f).depth, 0));
        CHECK(Near(PinAt(At(0, 0, 0), At(0, 0, 0), { 0, 0, 0 }, { 0, 0, 0 }, { 0, 30, 0 }, 0.5f).depth, 15));
    }

    void Holds()
    {
        const Pin p = Stuck();
        const Held h = HeldAt(p, At(10, 25, 0), At(0, 5, 0));
        CHECK(Near(h.depth, 10) && Near(h.weapon.t, { 10, 5, 0 }) && Near(h.off, 10) && !Out(h, 25));
        CHECK(Out(h, 8));
        const Held deep = HeldAt(p, At(0, 25, 0), At(0, 50, 0));
        CHECK(Near(deep.depth, 15) && Near(deep.weapon.t, { 0, 10, 0 }));
        const Held pulled = HeldAt(p, At(0, 25, 0), At(0, -10, 0));
        CHECK(pulled.depth < 0 && Out(pulled, 25));
        const Held still = HeldAt(p, At(0, 25, 0), At(0, 0, 0));
        CHECK(Near(still.depth, 5) && Near(still.weapon.t, { 0, 0, 0 }) && Near(still.off, 0));
    }

    void Slack()
    {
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
        const Held none = HeldAt(p, At(0, 25, 0), At(0, -3.5f, 0));
        CHECK(Near(none.blade, 1.5f) && Near(none.weapon.t, { 0, -3.5f, 0 }) && !Out(none, 25));
        CHECK(Out(HeldAt(p, At(0, 25, 0), At(30, 5, 0), 8), 25, 8));
    }

    void Turns()
    {
        const Pin p = Stuck();
        Xform node = At(0, 25, 0);
        node.r = m::RotZ(3.14159265f / 2);
        const Xform hand = ngvr::hands::Compose(node, p.onNode);
        const Held h = HeldAt(p, node, hand);
        CHECK(Near(ngvr::hands::Apply(h.weapon, { 0, 30, 0 }), { -5, 25, 0 }) && Near(h.depth, 5) && Near(h.off, 0));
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
