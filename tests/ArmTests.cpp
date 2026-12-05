// ArmTests.cpp - FRIK's shoulder and elbow (ArmLogic.h): lengths kept, the elbow down and out, left the right's mirror, the wrist steering it.
#include "ArmLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

using namespace ngvr;
using math::Mat3;
using math::Vec3;

static Vec3 Mirror(const Vec3& a_v) { return { -a_v.x, a_v.y, a_v.z }; }

// A left bone is the right's with x and y mirrored, and z mirrored and negated.
static Mat3 MirrorHand(const Mat3& a_r)
{
    return math::FromColumns(Mirror(math::Column(a_r, 0)), Mirror(math::Column(a_r, 1)), math::Scale(Mirror(math::Column(a_r, 2)), -1));
}

static float Distance(const Vec3& a, const Vec3& b) { return math::Length(math::Sub(a, b)); }

// The elbow's height above the straight line from shoulder to hand, at its own place along the line.
static float AboveLine(const Vec3& a_shoulder, const Vec3& a_hand, const Vec3& a_elbow)
{
    const Vec3 along = math::Normalized(math::Sub(a_hand, a_shoulder));
    const Vec3 onLine = math::Add(a_shoulder, math::Scale(along, math::Dot(math::Sub(a_elbow, a_shoulder), along)));
    return a_elbow.z - onLine.z;
}

int main()
{
    const arm::Settings s;
    const float upper = 18.0f, fore = 18.5f;
    const Vec3 forward{ 0, 1, 0 };
    const float chestZ = 130;
    // The right arm: collarbone, then the upper arm bone 10 units out. The hand held out in front, a pistol's hold: x forward, y right, z down.
    const Vec3 collarR{ 5, 0, 140 }, shoulderR{ 15, 0, 140 }, handR{ 15, 25, 125 };
    const Mat3 holdR = math::FromColumns({ 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, -1 });

    // Helpers.
    CHECK(Near(arm::MoveFraction(0.75f, 1.0f / 90), 0.25f));
    CHECK(Near(arm::MoveFraction(0.75f, 2.0f / 90), 1 - 0.75f * 0.75f));
    CHECK(Near(arm::MoveFraction(0.75f, 0), 0));
    CHECK(Near(arm::MoveFraction(0.75f, 1.0f), 1 - std::pow(0.75f, 3.0f)));   // a long frame counts as three
    CHECK(Near(arm::SmoothMax(1, 5, 0.1f), 5) && Near(arm::SmoothMax(2, 2, 0.4f), 2.1f) && Near(arm::SmoothMin(2, 2, 0.4f), 1.9f));
    // Hand damping: the first pose as it is, then a share of the rest of the way each 90 Hz frame, more for a longer frame.
    {
        arm::Damped d;
        arm::Damp(d, { 1, 2, 3 }, math::RotZ(0.3f), 0.6f, 0.6f, 1.0f / 90);
        CHECK(d.seeded && Near(d.at.x, 1) && Near(d.at.y, 2) && Near(d.at.z, 3) && Near(math::Column(d.rot, 0).y, std::sin(0.3f), 1e-5f));
        arm::Damped e;
        arm::Damp(e, {}, Mat3{}, 0.6f, 0.6f, 1.0f / 90);
        for (int n = 1; n <= 5; ++n) {
            arm::Damp(e, { 0.2f, 0, 0 }, math::RotZ(math::Rad(90)), 0.6f, 0.6f, 1.0f / 90);
            CHECK(Near(e.at.x, 0.2f * (1 - std::pow(0.6f, float(n))), 1e-5f) && Near(e.at.y, 0) && Near(e.at.z, 0));
            const float turned = std::atan2(math::Column(e.rot, 0).y, math::Column(e.rot, 0).x);
            CHECK(Near(turned, math::Rad(90) * (1 - std::pow(0.6f, float(n))), 1e-4f));
        }
        arm::Damped f;
        arm::Damp(f, {}, Mat3{}, 0.6f, 0.6f, 1.0f / 90);
        arm::Damp(f, { 0.2f, 0, 0 }, Mat3{}, 0.6f, 0.6f, 2.0f / 90);   // a frame at 45 Hz goes as far as two at 90
        CHECK(Near(f.at.x, 0.2f * 0.64f, 1e-5f));
        arm::Damped g;
        arm::Damp(g, {}, Mat3{}, 0, 0, 1.0f / 90);
        arm::Damp(g, { 0.2f, 0, 0 }, math::RotZ(1), 0, 0, 1.0f / 90);   // nothing kept: the controller as it is
        CHECK(Near(g.at.x, 0.2f, 1e-6f) && Near(math::Column(g.rot, 0).y, std::sin(1.0f), 1e-5f));
    }
    {
        const Vec3 r = arm::RotateXY({ 0, 1, 0.5f }, math::Rad(90));
        CHECK(Near(r.x, -1) && Near(r.y, 0) && Near(r.z, 0.5f));
        const Vec3 a = arm::RotateAbout({ 0, 1, 0 }, { 1, 0, 0 }, math::Rad(90));   // forward about right: up
        CHECK(Near(a.x, 0) && Near(a.y, 0) && Near(a.z, 1));
        for (const Vec3 to : { Vec3{ 0, 0, 1 }, Vec3{ -1, 0, 0 }, Vec3{ 0.3f, -0.9f, 0.1f } }) {
            const Vec3 got = math::Mul(arm::TurnBetween({ 1, 0, 0 }, to), Vec3{ 1, 0, 0 });
            const Vec3 want = math::Normalized(to);
            CHECK(Near(got.x, want.x) && Near(got.y, want.y) && Near(got.z, want.z));
        }
    }

    // The shoulder's reach: nothing for a near hand; the full share, along the way, for one well out; less of it downwards.
    {
        const float length = upper + fore;
        const Vec3 none = arm::ShoulderReach(shoulderR, math::Add(shoulderR, { 0, length * 0.4f, 0 }), length, s);
        CHECK(Near(math::Length(none), 0));
        const Vec3 out = arm::ShoulderReach(shoulderR, math::Add(shoulderR, { 0, length * 1.5f, 0 }), length, s);
        CHECK(Near(out.y, length * s.shoulderReach) && Near(out.x, 0) && Near(out.z, 0));
        const Vec3 half = arm::ShoulderReach(shoulderR, math::Add(shoulderR, { 0, length * (0.5f + 0.85f / 2), 0 }), length, s);
        CHECK(Near(half.y, length * s.shoulderReach / 2));
        const Vec3 down = arm::ShoulderReach(shoulderR, math::Add(shoulderR, { 0, 0, -length * 1.5f }), length, s);
        CHECK(Near(down.z, -length * s.shoulderReach * s.shoulderDownwardDamp));
    }

    // Held out in front: the forearm keeps its length, the upper arm too, and the elbow is below the line to the hand, out to the side
    // and behind the hand.
    arm::Twist twist;
    const arm::Elbow e = arm::FrikElbow(1, shoulderR, collarR, holdR, handR, upper, fore, forward, chestZ, 1.0f / 90, twist, s);
    CHECK(e.ok);
    CHECK(Near(Distance(e.at, handR), fore));
    CHECK(Near(Distance(e.at, shoulderR), upper, 0.01f));
    CHECK(AboveLine(shoulderR, handR, e.at) < -1);
    CHECK(e.at.x > shoulderR.x);
    CHECK(e.at.y < handR.y);
    std::printf("right elbow, hand ahead: (%.2f %.2f %.2f), %.2f below the line\n", e.at.x, e.at.y, e.at.z, -AboveLine(shoulderR, handR, e.at));

    // The left arm is the right's mirror.
    {
        arm::Twist twistL;
        const arm::Elbow l = arm::FrikElbow(0, Mirror(shoulderR), Mirror(collarR), MirrorHand(holdR), Mirror(handR), upper, fore, forward, chestZ, 1.0f / 90, twistL, s);
        CHECK(l.ok);
        CHECK(Near(l.at.x, -e.at.x) && Near(l.at.y, e.at.y) && Near(l.at.z, e.at.z));
        CHECK(Near(twistL.angle, twist.angle));
    }

    // The wrist steers the elbow. Rolled about the hand's own x so its -y side (the palm) points up, the elbow drops; rolled the other
    // way, it lifts. FRIK turns its forward about the body's right by the twist the right-handed way, up for more.
    {
        const float c = std::cos(math::Rad(45)), sn = std::sin(math::Rad(45));
        const Mat3 sideUp = math::FromColumns({ 0, 1, 0 }, { c, 0, -sn }, math::Cross({ 0, 1, 0 }, { c, 0, -sn }));
        const Mat3 sideDown = math::FromColumns({ 0, 1, 0 }, { c, 0, sn }, math::Cross({ 0, 1, 0 }, { c, 0, sn }));
        arm::Twist t1, t2;
        const arm::Elbow up = arm::FrikElbow(1, shoulderR, collarR, sideUp, handR, upper, fore, forward, chestZ, 1.0f / 90, t1, s);
        const arm::Elbow down = arm::FrikElbow(1, shoulderR, collarR, sideDown, handR, upper, fore, forward, chestZ, 1.0f / 90, t2, s);
        CHECK(up.ok && down.ok);
        CHECK(t1.angle < twist.angle && twist.angle < t2.angle);
        CHECK(up.at.z < e.at.z - 1 && down.at.z > e.at.z + 1);
        std::printf("wrist side up: elbow at %.2f, level %.2f, side down %.2f\n", up.at.z, e.at.z, down.at.z);

        // The turn is smoothed: from level to side up in one 90 Hz frame goes a quarter of the way.
        arm::Twist t3 = twist;
        arm::FrikElbow(1, shoulderR, collarR, sideUp, handR, upper, fore, forward, chestZ, 1.0f / 90, t3, s);
        CHECK(Near(t3.angle, twist.angle + (t1.angle - twist.angle) * 0.25f));
    }

    // The off hand under a rifle's forend at shoulder height, palm up (the Remington of 4 December's item 4, run rmc7): the elbow hangs
    // under the line to the hand, within reach and past it. Palm down, it points out to the side.
    {
        const Vec3 shoulderL = Mirror(shoulderR), collarL = Mirror(collarR);
        const Vec3 along = math::Normalized({ 0.3f, 0.95f, 0.1f });
        const Vec3 palmUp = math::Normalized(math::Sub({ 0, 0, 1 }, math::Scale(along, along.z)));
        for (const Vec3 reach : { Vec3{ 4, 30, 3 }, Vec3{ 3.8f, 41.9f, 8.2f } }) {
            const Vec3 hand = math::Add(shoulderL, reach);
            for (const float palm : { 1.0f, -1.0f }) {
                const Vec3 y = math::Scale(palmUp, -palm);   // the palm is the hand's -y
                arm::Twist t;
                const arm::Elbow l = arm::FrikElbow(0, shoulderL, collarL, math::FromColumns(along, y, math::Cross(along, y)), hand, upper, fore, forward, chestZ,
                    1.0f / 90, t, s);
                CHECK(l.ok);
                const Vec3 line = math::Normalized(math::Sub(hand, shoulderL));
                const Vec3 off = math::Normalized(math::Sub(math::Sub(l.at, shoulderL), math::Scale(line, math::Dot(math::Sub(l.at, shoulderL), line))));
                std::printf("left hand ahead at (%.1f %.1f %.1f), palm %s: the elbow's way off the line up %.2f, out %.2f\n", reach.x, reach.y, reach.z,
                    palm > 0 ? "up" : "down", off.z, -off.x);
                if (palm > 0) CHECK(off.z < -0.7f);
                else CHECK(-off.x > 0.8f && std::fabs(off.z) < 0.5f);
            }
        }
    }

    // A hand at the arm's full length: the bones stretch so the elbow stays bent by the floor, 10 degrees.
    {
        const Vec3 far = math::Add(shoulderR, { 0, upper + fore, 0 });
        arm::Twist t;
        const arm::Elbow f = arm::FrikElbow(1, shoulderR, collarR, holdR, far, upper, fore, forward, chestZ, 1.0f / 90, t, s);
        CHECK(f.ok);
        const Vec3 a = math::Normalized(math::Sub(shoulderR, f.at)), b = math::Normalized(math::Sub(far, f.at));
        const float bend = 180 - math::Deg(std::acos(std::clamp(math::Dot(a, b), -1.0f, 1.0f)));
        CHECK(Near(bend, s.minFlexionDegrees, 0.05f));
    }

    // A hand right at the shoulder still gets an elbow, the forearm's length from the hand.
    {
        const Vec3 nearHand = math::Add(shoulderR, { 0, 2, -1 });
        arm::Twist t;
        const arm::Elbow n = arm::FrikElbow(1, shoulderR, collarR, holdR, nearHand, upper, fore, forward, chestZ, 1.0f / 90, t, s);
        CHECK(n.ok && Near(Distance(n.at, nearHand), fore));
    }

    // Too far to trust: some other solve.
    {
        arm::Twist t;
        CHECK(!arm::FrikElbow(1, shoulderR, collarR, holdR, math::Add(shoulderR, { 0, 90, 0 }), upper, fore, forward, chestZ, 1.0f / 90, t, s).ok);
    }

    // Behind the back, the elbow swings forward of where it is with the hand in front.
    {
        const Vec3 behind{ 15, -25, 125 };
        arm::Twist t;
        const arm::Elbow b = arm::FrikElbow(1, shoulderR, collarR, holdR, behind, upper, fore, forward, chestZ, 1.0f / 90, t, s);
        CHECK(b.ok && Near(Distance(b.at, behind), fore));
        std::printf("right elbow, hand behind: (%.2f %.2f %.2f)\n", b.at.x, b.at.y, b.at.z);
    }

    // [Hands] bUntrackedAtSide: hanging beside the body, aimed down, the head's pitch and roll left out.
    {
        Mat3 head = math::FromColumns({ 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 });   // turned 90 degrees right: looking along +x
        Vec3 pos; Mat3 rot;
        CHECK(arm::HangingPose({ 1, 1.7f, 2 }, head, 1, { 0.2f, -0.6f, 0.05f }, pos, rot));
        // forward is +x, right is cross(forward, up) = (0, 0, 1)
        CHECK(Near(pos.x, 1 + 0.05f) && Near(pos.y, 1.1f) && Near(pos.z, 2 + 0.2f));
        CHECK(Near(rot.m[1][2], 1) && Near(rot.m[2][1], 1));     // z (back along the aim) up, so it aims down; -y, the palm, inward (-z here)
        CHECK(Near(rot.m[0][0], -1));                            // x back, so the axes are right-handed
        CHECK(arm::HangingPose({ 1, 1.7f, 2 }, head, 0, { 0.2f, -0.6f, 0.05f }, pos, rot) && Near(pos.z, 2 - 0.2f));   // the left on the other side
        CHECK(Near(rot.m[2][1], -1) && Near(rot.m[0][0], 1) && Near(rot.m[1][2], 1));   // its palm inward too (+z here), x forward
        CHECK(arm::HangingPose({ 1, 1.7f, 2 }, head, 1, { 0.2f, -0.6f, 0.05f }, pos, rot));
        const float c = std::cos(0.6f), sn = std::sin(0.6f);   // pitched down 0.6 rad as well: the same place
        Mat3 pitched = math::FromColumns({ 0, 0, 1 }, { sn, c, 0 }, { -c, sn, 0 });
        Vec3 pp; Mat3 pr;
        CHECK(arm::HangingPose({ 1, 1.7f, 2 }, pitched, 1, { 0.2f, -0.6f, 0.05f }, pp, pr) && Near(pp.x, 1.05f) && Near(pp.z, 2.2f));
        CHECK(!arm::HangingPose({ 0, 0, 0 }, math::FromColumns({ 1, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 }), 1, { 0.2f, -0.6f, 0 }, pos, rot));   // straight up
        // Blended halfway: the place between, the axes square.
        Vec3 bp; Mat3 br;
        arm::BlendPose({ 0, 0, 0 }, math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }), { 2, 0, 0 }, rot, 0.5f, bp, br);
        CHECK(Near(bp.x, 1));
        const Vec3 bx{ br.m[0][0], br.m[1][0], br.m[2][0] }, by{ br.m[0][1], br.m[1][1], br.m[2][1] };
        CHECK(Near(math::Length(bx), 1) && Near(math::Length(by), 1) && Near(math::Dot(bx, by), 0));
        arm::BlendPose({ 0, 0, 0 }, head, { 2, 0, 0 }, rot, 1.0f, bp, br);
        CHECK(Near(br.m[1][2], 1) && Near(bp.x, 2));
    }

    std::printf("ArmTests: all passed\n");
    return 0;
}
