// SideTests.cpp - [Hands] bLeftHanded: a hand by its job against the hand itself, and things mirrored onto the other hand.
#include "SideLogic.h"
#include "HandHudLogic.h"
#include "UiLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::hands;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }
    bool Near(const Vec3& a, const Vec3& b, float e = 1e-4f) { return Near(a.x, b.x, e) && Near(a.y, b.y, e) && Near(a.z, b.z, e); }
    bool Near(const Mat3& a, const Mat3& b, float e = 1e-4f)
    {
        for (int c = 0; c < 3; ++c) if (!Near(math::Column(a, c), math::Column(b, c), e)) return false;
        return true;
    }
    float Det(const Mat3& m) { return math::Dot(math::Column(m, 0), math::Cross(math::Column(m, 1), math::Column(m, 2))); }
    Vec3 Flip(const Vec3& v) { return { -v.x, v.y, v.z }; }
    Mat3 Flip(const Mat3& m)   // the mirror across x on both sides: what a turn becomes seen in a mirror
    {
        const Mat3 s = math::FromColumns({ -1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        return math::Mul(math::Mul(s, m), s);
    }
}

int main()
{
    // Right-handed, a hand's job is the hand; left-handed, the other.
    CHECK(Physical(1, false) == 1 && Physical(0, false) == 0);
    CHECK(Physical(1, true) == 0 && Physical(0, true) == 1);

    {   // A control's hand: only one that swaps changes, and only left-handed. Each has a twin on the other hand, and that twin's twin is it.
        CHECK(OnHand(1, true, true) == 0 && OnHand(1, false, true) == 1 && OnHand(0, true, false) == 0);
        for (int i = 0; i < 12; ++i) {
            CHECK(kControlTwin[kControlTwin[i]] == i);
            CHECK(kControlHand[kControlTwin[i]] == 1 - kControlHand[i]);
        }
    }
    {   // The hand on a gun, mirrored: as Hands.cpp's HandOnGun(0) had it inline, a turn and not a reflection, and back again.
        Xform weaponInHand;
        weaponInHand.t = { 6.39f, -2.10f, -3.13f };
        weaponInHand.r = math::FromColumns({ 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, -1 });
        const Xform right = Inverse(weaponInHand);
        Xform was = right;   // the old code
        was.t.x = -was.t.x;
        const auto mirror = [](const Vec3& v) { return Vec3{ -v.x, v.y, v.z }; };
        was.r = math::FromColumns(mirror(math::Column(right.r, 0)), mirror(math::Column(right.r, 1)), math::Scale(mirror(math::Column(right.r, 2)), -1));
        const Xform left = MirrorHandOnGun(right);
        CHECK(Near(left.t, was.t) && Near(left.r, was.r));
        CHECK(Near(Det(left.r), 1));
        const Xform back = MirrorHandOnGun(left);
        CHECK(Near(back.t, right.t) && Near(back.r, right.r));
        // A gun held in the left hand that way: the hand's on its left, as the right hand is on its right.
        CHECK(right.t.x * left.t.x < 0);
    }
    {   // A grip mirrored is the same turn seen in a mirror, and the move to the right reversed.
        const Grip g{ -40, 12, 25, 0.02f, -0.01f, 0.03f };
        const Grip m = MirrorGrip(g);
        CHECK(Near(FromEulerDegrees(m.pitch, m.yaw, m.roll), Flip(FromEulerDegrees(g.pitch, g.yaw, g.roll))));
        CHECK(Near(m.right, -g.right) && Near(m.up, g.up) && Near(m.back, g.back));
        const Grip twice = MirrorGrip(m);
        CHECK(Near(twice.yaw, g.yaw) && Near(twice.roll, g.roll) && Near(twice.right, g.right));
    }
    {   // A panel on a wrist, mirrored onto the other: where it is, its up and its face all mirrored, so it reads the right way round.
        const Mount3 on{ { 0.04f, 0.03f, 0.12f }, -30, 20, 15 };
        const Mount3 other = MirrorMount(on);
        const auto a = ui::WristPanel({ 0, 0, 0 }, Mat3{}, on.offset, on.pitch, on.yaw, on.roll, 0.2f, 1.25f);
        const auto b = ui::WristPanel({ 0, 0, 0 }, Mat3{}, other.offset, other.pitch, other.yaw, other.roll, 0.2f, 1.25f);
        CHECK(Near(b.centre, Flip(a.centre)) && Near(b.up, Flip(a.up)));
        CHECK(Near(math::Cross(b.right, b.up), Flip(math::Cross(a.right, a.up))));   // its face
        const auto c = handhud::PieceOn({ 0, 0, 0 }, Mat3{}, { on.offset.x, on.offset.y, on.offset.z, on.pitch, on.yaw, on.roll }, 0.1f, 0.05f);
        const auto d = handhud::PieceOn({ 0, 0, 0 }, Mat3{}, { other.offset.x, other.offset.y, other.offset.z, other.pitch, other.yaw, other.roll }, 0.1f, 0.05f);
        CHECK(Near(d.centre, Flip(c.centre)) && Near(d.up, Flip(c.up)) && Near(math::Cross(d.right, d.up), Flip(math::Cross(c.right, c.up))));
    }
    std::printf("Side tests passed\n");
    return 0;
}
