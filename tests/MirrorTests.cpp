// MirrorTests.cpp - [Hands] bMirrorByShape: a hold of the right hand's for the left (MirrorLogic.h): what's held looks there as it does in
// the right, seen in a mirror, and the plane that takes is found from the model's triangles.
#include "MirrorLogic.h"
#include "GrabLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using hands::Xform;
using math::Vec3;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    float Far(const Vec3& a, const Vec3& b) { return math::Length(math::Sub(a, b)); }
    float Det(const math::Mat3& m) { return math::Dot(math::Column(m, 0), math::Cross(math::Column(m, 1), math::Column(m, 2))); }
    Vec3  Across(const Vec3& v) { return { -v.x, v.y, v.z }; }   // the mirror between the hands: the gun's right
    Vec3  In(const mirror::Plane& p, const Vec3& v) { return math::Sub(v, math::Scale(p.n, 2 * (math::Dot(p.n, v) - p.d))); }

    // Hands.cpp's HandOnGun: the hand's bone on a pistol's frame, each side.
    Xform HandOnGun(int a_side)
    {
        Xform weaponInHand;
        weaponInHand.t = { 6.39f, -2.10f, -3.13f };
        weaponInHand.r = math::FromColumns({ 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, -1 });
        const Xform handInGun = hands::Inverse(weaponInHand);
        return a_side == 0 ? hands::MirrorHandOnGun(handInGun) : handInGun;
    }

    struct Mesh { std::vector<Vec3> points; std::vector<std::uint32_t> indices; };
    void Box(Mesh& m, const Vec3& lo, const Vec3& hi, const Xform& at = {})
    {
        const auto first = static_cast<std::uint32_t>(m.points.size());
        for (int i = 0; i < 8; ++i) m.points.push_back(hands::Apply(at, { (i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z }));
        for (const auto i : { 0, 1, 3, 0, 3, 2, 4, 7, 5, 4, 6, 7, 0, 5, 1, 0, 4, 5, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3 }) m.indices.push_back(first + static_cast<std::uint32_t>(i));
    }
    bool Along(const Vec3& a, const Vec3& b, float e = 0.02f) { return std::fabs(std::fabs(math::Dot(a, b)) - 1) < e * e; }
}

int main()
{
    Xform hold;
    hold.r = hands::FromEulerDegrees(89.563f, -6.294f, -178.404f);
    hold.t = { 5.47f, -2.21f, -1.67f };

    {   // What it means: each point of the model, in the right hand, seen in the mirror, is where the point across the model's plane is in the left.
        for (const auto& n : { Vec3{ 1, 0, 0 }, Vec3{ 0, 0, 1 }, math::Normalized(Vec3{ 0.787f, 0.002f, -0.618f }) })
            for (const float d : { 0.0f, 3.5f })
                for (const float scale : { 1.0f, 0.4f }) {
                    const mirror::Plane plane{ n, d };
                    Xform right = hold;
                    right.s = scale;
                    const Xform left = mirror::OtherHand(right, plane);
                    CHECK(std::fabs(Det(left.r) - 1) < 1e-4f && left.s == scale);   // a turn: a model can't be drawn as its own reflection
                    for (const Vec3& p : { Vec3{ 0, 0, 0 }, Vec3{ 4, 1, 2 }, Vec3{ -3, 20, 0.5f } }) {
                        const Vec3 inRight = hands::Apply(HandOnGun(1), hands::Apply(right, p));
                        const Vec3 inLeft = hands::Apply(HandOnGun(0), hands::Apply(left, In(plane, p)));
                        CHECK(Far(Across(inRight), inLeft) < 1e-3f);
                    }
                    const Xform back = mirror::OtherHand(left, plane);   // and the left's for the right is the right's
                    CHECK(Far(back.t, right.t) < 1e-3f && Far(hands::Apply(back, { 1, 2, 3 }), hands::Apply(right, { 1, 2, 3 })) < 1e-3f);
                }
    }
    {   // With no plane of its own it's a gun's, MirrorHandOnGun's, which every melee weapon had.
        const Xform was = hands::Inverse(hands::MirrorHandOnGun(hands::Inverse(hold))), now = mirror::OtherHand(hold);
        CHECK(Far(was.t, now.t) < 1e-4f);
        for (int c = 0; c < 3; ++c) CHECK(Far(math::Column(was.r, c), math::Column(now.r, c)) < 1e-4f);
    }
    {   // The palms face each other across the same mirror, so a throwable's place from the right palm is the left's after it.
        const Vec3 l = grab::PalmNormal(0), r = grab::PalmNormal(1);
        CHECK(Far({ r.x, r.y, -r.z }, l) < 5e-3f);
    }
    {   // The fingers: the two hands' own poses (FRIK's, open and closed) are each other's, joint by joint, the table's rows being the turn's columns.
        const auto turn = [](const float* a_rows) { return math::FromColumns({ a_rows[0], a_rows[1], a_rows[2] }, { a_rows[3], a_rows[4], a_rows[5] }, { a_rows[6], a_rows[7], a_rows[8] }); };
        for (int f = 0; f < 5; ++f)
            for (int j = 0; j < 3; ++j)
                for (const bool closed : { false, true }) {
                    const auto &l = hands::kFingerPoses[0][f][j], &r = hands::kFingerPoses[1][f][j];
                    const math::Mat3 left = turn(closed ? l.closed : l.open), other = mirror::OtherFinger(turn(closed ? r.closed : r.open));
                    for (int c = 0; c < 3; ++c) CHECK(Far(math::Column(left, c), math::Column(other, c)) < 0.02f);
                }
    }
    {   // A stick grenade across the palm, its head up by the thumb: by the same numbers it was head down in the left hand.
        Mesh stick;
        Box(stick, { -0.8f, -9, -0.8f }, { 0.8f, 5, 0.8f });
        Box(stick, { -2, 5, -2 }, { 2, 11, 2 });
        Xform right;
        right.r = hands::FromEulerDegrees(-90, 180, 0);
        right.t = { 3, -3, 0 };
        const mirror::Plane plane = mirror::PlaneOf(stick.points, stick.indices);
        CHECK(plane.found && plane.off < 0.2f && std::fabs(plane.n.y) < 0.05f);   // never across its length: its ends stay
        const Vec3 head{ 0, 8, 0 };
        const float up = hands::Apply(HandOnGun(1), hands::Apply(right, head)).z - hands::Apply(HandOnGun(1), right.t).z;
        const float upLeft = hands::Apply(HandOnGun(0), hands::Apply(mirror::OtherHand(right, plane), head)).z - hands::Apply(HandOnGun(0), mirror::OtherHand(right, plane).t).z;
        const float upSame = hands::Apply(HandOnGun(0), hands::Apply(right, head)).z - hands::Apply(HandOnGun(0), right.t).z;
        CHECK(std::fabs(up) > 5 && std::fabs(up - upLeft) < 0.5f && up * upSame < 0);
    }
    {   // A sledge modelled with its flat side along z and its head 15 off: the plane is z, not x.
        Mesh sledge;
        Box(sledge, { 14, -20, -1 }, { 16, 40, 1 });
        Box(sledge, { 2, 36, -5 }, { 34, 46, 5 });
        const mirror::Plane plane = mirror::PlaneOf(sledge.points, sledge.indices);
        CHECK(plane.off < 0.2f && Along(plane.n, { 0, 0, 1 }) && std::fabs(plane.d) < 0.1f);
    }
    {   // A lever, a small part of a grenade, counts: the plane keeps it where it is. And a plane off the axes, off the origin, is found.
        Mesh grenade;
        Box(grenade, { -2.2f, -3, -2.2f }, { 2.2f, 4, 2.2f });
        Box(grenade, { -0.4f, -1, 2.4f }, { 0.4f, 5.5f, 3.4f });
        CHECK(Along(mirror::PlaneOf(grenade.points, grenade.indices).n, { 1, 0, 0 }));
        Xform turned;
        turned.r = hands::FromEulerDegrees(0, 38, 0);
        turned.t = { 4, 1, -2 };
        Mesh other;
        for (const Vec3& p : grenade.points) other.points.push_back(hands::Apply(turned, p));
        other.indices = grenade.indices;
        const mirror::Plane plane = mirror::PlaneOf(other.points, other.indices);
        const Vec3 n = math::Column(turned.r, 0);
        CHECK(Along(plane.n, n) && std::fabs(std::fabs(plane.d) - std::fabs(math::Dot(n, turned.t))) < 0.1f);
    }
    {   // As good in its x as in any: its x, through the origin, as it was. The same answer every time. And nothing to read.
        Mesh bat;
        Box(bat, { -1.5f, -10, -1.5f }, { 1.5f, 50, 1.5f });
        const mirror::Plane a = mirror::PlaneOf(bat.points, bat.indices), b = mirror::PlaneOf(bat.points, bat.indices);
        CHECK(a.found && a.n.x == 1 && a.d == 0 && b.n.x == a.n.x && b.d == a.d && a.off == b.off);
        const mirror::Plane none = mirror::PlaneOf(std::vector<Vec3>{}, std::vector<std::uint32_t>{});
        CHECK(!none.found && none.n.x == 1 && none.d == 0);
        // A triangle past the points, or a point that isn't a number, is left out.
        bat.indices.insert(bat.indices.end(), { 0u, 1u, 4000u });
        bat.points.push_back({ NAN, 0, 0 });
        bat.indices.insert(bat.indices.end(), { 0u, 1u, 8u });
        CHECK(mirror::PlaneOf(bat.points, bat.indices).n.x == 1);
    }
    std::printf("Mirror tests passed\n");
    return 0;
}
