// BlockTests.cpp - [Melee] bRaiseToBlock's sums: a blade across in front of the face is a block, a swing through isn't, and a hit
// breaks it for the cooldown.
#include "BlockLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    namespace m = ngvr::math;
    using namespace ngvr::block;
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }
    constexpr float kU = 0.7f;   // units per cm

    void Frame()
    {
        // Looking north (+y), level: the game's head back axis is -y.
        m::Vec3 r, f;
        HeadingFrame({ 0, -1, 0 }, { 0, 0, 1 }, r, f);
        CHECK(Near(f.y, 1) && Near(r.x, 1));
        // Looking east and down 30 degrees: forward stays level, east.
        const float c = std::cos(0.5236f), s = std::sin(0.5236f);
        HeadingFrame({ -c, 0, s }, { s, 0, c }, r, f);
        CHECK(Near(f.x, 1) && Near(f.z, 0) && Near(r.y, -1));
        // Straight down: the head's up points where it faces.
        HeadingFrame({ 0, 0, 1 }, { 0, 1, 0 }, r, f);
        CHECK(Near(f.y, 1));
    }

    void Measures()
    {
        // Eyes at the origin looking north. A right hand's guard: hilt 15 cm right, tip 15 cm left, 30 cm ahead, 10 cm below the eyes.
        const m::Vec3 eyes{ 0, 0, 0 }, right{ 1, 0, 0 }, fwd{ 0, 1, 0 };
        const m::Vec3 hilt{ 15 * kU, 30 * kU, -10 * kU }, tip{ -15 * kU, 30 * kU, -10 * kU };
        const Pose p = Measure(eyes, right, fwd, hilt, tip, false, kU);
        CHECK(Near(p.yaw, -90, 0.01f) && Near(p.pitch, 0, 0.01f));
        CHECK(Near(p.forward, 30, 0.01f) && Near(p.up, -10, 0.01f) && Near(p.right, 0, 0.01f));
        CHECK(Inside(p, Params{}, 0));
        // Mirrored for a left hand: its guard points the tip right.
        const Pose l = Measure(eyes, right, fwd, tip, hilt, true, kU);
        CHECK(Near(l.yaw, -90, 0.01f) && Inside(l, Params{}, 0));
        // The same blade unmirrored in the left hand points the wrong way.
        CHECK(!Inside(Measure(eyes, right, fwd, tip, hilt, false, kU), Params{}, 0));
        // Pointing ahead (a thrust's pose) isn't a guard; nor upright; nor at the hip.
        CHECK(!Inside(Measure(eyes, right, fwd, { 0, 10 * kU, -10 * kU }, { 0, 50 * kU, -10 * kU }, false, kU), Params{}, 0));
        CHECK(!Inside(Measure(eyes, right, fwd, { 0, 30 * kU, -20 * kU }, { 0, 30 * kU, 10 * kU }, false, kU), Params{}, 0));
        CHECK(!Inside(Measure(eyes, right, fwd, { 30 * kU, 10 * kU, -70 * kU }, { 0, 10 * kU, -70 * kU }, false, kU), Params{}, 0));
        // Tilted 25 degrees: outside the 20, inside with the margin.
        const float t = std::tan(25 * 3.14159265f / 180) * 15;
        const Pose tilt = Measure(eyes, right, fwd, { 15 * kU, 30 * kU, (-10 - t) * kU }, { -15 * kU, 30 * kU, (-10 + t) * kU }, false, kU);
        CHECK(Near(tilt.pitch, 25, 0.05f) && !Inside(tilt, Params{}, 0) && Inside(tilt, Params{}, 10));
    }

    void Steps()
    {
        Params k;
        Pose in;
        in.yaw = -80; in.forward = 30; in.up = -5;
        Pose out = in;
        out.yaw = 0;
        State s;
        // Held 0.1 s at 60 Hz, slow: raised on the sixth frame.
        const float dt = 1.0f / 60;
        float now = 0;
        int frames = 0;
        while (!Step(s, true, in, 0.2f, now, dt, k) && frames < 100) { now += dt; ++frames; }
        CHECK(s.raised && frames == 5);
        // Stays raised while moving fast within the margin, drops outside it.
        Pose edge = in;
        edge.yaw = -35;   // 5 past yawMax, within the 10 margin
        CHECK(Step(s, true, edge, 4.0f, now, dt, k));
        CHECK(!Step(s, true, out, 0.1f, now, dt, k));
        // A swing through the pose, faster than maxSpeed, never raises it.
        State w;
        for (int i = 0; i < 30; ++i) CHECK(!Step(w, true, in, 3.0f, i * dt, dt, k));
        // The pose broken by a frame outside starts the hold again.
        State b;
        Step(b, true, in, 0.1f, 0, dt, k);
        Step(b, true, in, 0.1f, dt, dt, k);
        Step(b, true, out, 0.1f, 2 * dt, dt, k);
        CHECK(b.heldFor == 0);
        // Nothing measured (no weapon, a gun) drops it at once.
        State v;
        v.raised = true;
        CHECK(!Step(v, false, in, 0, 0, dt, k) && !v.raised);
    }

    void Hits()
    {
        Params k;
        Pose in;
        in.yaw = -80; in.forward = 30;
        State s;
        s.raised = true;
        CHECK(Broken(s, 10, k) && !s.raised);
        // No block for the cooldown, however long it's held; after it, the hold again.
        const float dt = 1.0f / 60;
        for (float t = 10; t < 11.99f; t += dt) CHECK(!Step(s, true, in, 0.1f, t, dt, k));
        float t = 12;
        while (!Step(s, true, in, 0.1f, t, dt, k)) t += dt;
        CHECK(t < 12.2f);
        // A hit while not raised changes nothing; a cooldown of 0 none.
        State n;
        CHECK(!Broken(n, 0, k) && n.coolUntil < 0);
        k.cooldown = 0;
        State z;
        z.raised = true;
        Broken(z, 5, k);
        for (int i = 0; i < 6; ++i) Step(z, true, in, 0.1f, 5 + i * dt, dt, k);
        CHECK(z.raised);
    }
}

namespace
{
    Pose P(float a_yaw, float a_pitch, float a_forward, float a_up, float a_right)
    {
        Pose p;
        p.yaw = a_yaw; p.pitch = a_pitch; p.forward = a_forward; p.up = a_up; p.right = a_right;
        return p;
    }

    // The user's play test of 2026-11-20 (13:16, [Melee] bLog): "I have to hold the weapon away from the face a fair distance". The
    // three times the block dropped with the blade still across, from its log, against the old limits (yaw -100, forward 10) and now.
    void UserPoses()
    {
        Params old;
        old.yawMin = -100; old.forwardMin = 10;
        const Params now;
        const Pose dropped[]{ P(-115, 28, 14, 10, -9), P(-116, -4, 9, -18, -18), P(-113, 16, 5, -9, -13) };
        for (const auto& p : dropped) {
            CHECK(!Inside(p, old, old.margin));   // the old limits dropped it: by the yaw, the forward still inside its margin
            CHECK(p.forward >= old.forwardMin - old.margin);
            CHECK(Inside(p, now, now.margin));    // now it stays raised
        }
        // Raised close to the face: 5 cm ahead, the tip angled back.
        const Pose close = P(-118, 5, 5, -10, -8);
        CHECK(!Inside(close, old, 0) && Inside(close, now, 0));
        // Still not a block: resting on the shoulder pointing back, wound up behind the head, pointing ahead.
        CHECK(!Inside(P(-170, 35, -5, -5, 15), now, now.margin));
        CHECK(!Inside(P(-150, 10, -15, 5, 10), now, now.margin));
        CHECK(!Inside(P(-10, 0, 40, -10, 0), now, now.margin));
    }
}

int main()
{
    Frame();
    Measures();
    Steps();
    Hits();
    UserPoses();
    std::printf("BlockTests passed\n");
    return 0;
}
