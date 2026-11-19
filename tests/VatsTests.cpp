// VatsTests.cpp - [VATS] bGunPick: the target the gun's line picks, and the change delay.
#include "VatsLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-2f) { return std::fabs(a - b) < eps; }

int main()
{
    using namespace ngvr::vats;
    const ngvr::math::Vec3 from{ 0, 0, 0 }, ahead{ 0, 1, 0 };
    {
        // Straight at it: 0. 300 units off to the side at 300 ahead is 45 degrees to its middle, less its 30-unit radius's 4.05.
        CHECK(Near(DegreesOff(from, ahead, { { 0, 300, 0 }, 30 }), 0));
        CHECK(Near(DegreesOff(from, ahead, { { 300, 300, 0 }, 30 }), 45 - 4.05f, 0.05f));
        // Behind, or on top of the gun: never.
        CHECK(DegreesOff(from, ahead, { { 0, -300, 0 }, 30 }) > 1000);
        CHECK(DegreesOff(from, ahead, { { 0, 0.5f, 0 }, 30 }) > 1000);
        // Inside its bound: 0.
        CHECK(Near(DegreesOff(from, ahead, { { 0, 20, 0 }, 30 }), 0));
    }
    {
        // Two raiders 4.3 m out, 30 degrees apart (the vgp test): the gun on either picks it.
        const float r = 300;
        const std::vector<Candidate> two{ { { 0, r, 0 }, 40 }, { { r * 0.5f, r * 0.866f, 0 }, 40 } };
        CHECK(Pick(from, ahead, two, 5) == 0);
        CHECK(Pick(from, { 0.5f, 0.866f, 0 }, two, 5) == 1);
        // Halfway between, 15 degrees from each, 7.3 outside each bound: neither within 5.
        CHECK(Pick(from, { std::sin(0.2618f), std::cos(0.2618f), 0 }, two, 5) == -1);
        // Nothing to pick from.
        CHECK(Pick(from, ahead, {}, 5) == -1);
        // One in front of a bigger one behind it, both on the line: the nearer one, which a shot would meet first.
        const std::vector<Candidate> stacked{ { { 0, 1000, 0 }, 200 }, { { 10, 300, 0 }, 40 } };
        CHECK(Pick(from, ahead, stacked, 5) == 1);
    }
    {
        // The menu's targets by ID against the places the main thread published: in the menu's order, and one with no place yet
        // (published later, or ID 0) is behind the gun, never picked.
        const float r = 300;
        const std::vector<Placed> placed{ { 0xFF001031, { { r * 0.5f, r * 0.866f, 0 }, 40 } }, { 0xFF001030, { { 0, r, 0 }, 40 } } };
        const auto c = FromPlaced({ 0xFF001030, 0xFF001031, 0xFF001032, 0 }, placed, from, ahead);
        CHECK(c.size() == 4);
        CHECK(Near(c[0].center.y, r) && Near(c[0].center.x, 0) && Near(c[0].radius, 40));
        CHECK(Near(c[1].center.x, r * 0.5f));
        CHECK(DegreesOff(from, ahead, c[2]) > 1000 && DegreesOff(from, ahead, c[3]) > 1000);
        CHECK(Pick(from, ahead, c, 5) == 0);
        CHECK(Pick(from, { 0.5f, 0.866f, 0 }, c, 5) == 1);
        // Nothing published yet: nothing picked, whatever the gun is on.
        const auto none = FromPlaced({ 0xFF001030, 0xFF001031 }, {}, from, ahead);
        CHECK(Pick(from, ahead, none, 5) == -1 && Pick(from, { 0.5f, 0.866f, 0 }, none, 5) == -1);
        CHECK(FromPlaced({}, placed, from, ahead).empty());
    }
    {
        // The change delay, 0.25 s in steps of 0.1 s.
        Hold h;
        CHECK(Settle(h, 0, 0, 0.1f, 0.25f) == -1);   // already selected
        CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == -1);   // first seen on the other: 0 s
        CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == -1);   // 0.1 s
        CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == -1);   // 0.2 s
        CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == 1);    // 0.3 s: change
        CHECK(Settle(h, 1, 1, 0.1f, 0.25f) == -1);
        // A glance across: back before the delay, no change, and the next glance starts again from nothing.
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 1, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == 0);
        // Nothing picked: leave it, and forget any count.
        CHECK(Settle(h, 2, 0, 0.2f, 0.25f) == -1);
        CHECK(Settle(h, 2, 0, 0.2f, 0.25f) == -1);
        CHECK(Settle(h, -1, 0, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 2, 0, 0.2f, 0.25f) == -1);
        CHECK(Settle(h, 2, 0, 0.2f, 0.25f) == -1);
        CHECK(Settle(h, 2, 0, 0.1f, 0.25f) == 2);
        // A delay of 0 changes at once, on the look that first sees it.
        CHECK(Settle(h, 1, 2, 0.1f, 0) == 1);
    }
    {
        // bGunPart: the part nearest the gun's line in angle; parts with no node and parts behind are skipped.
        const std::vector<ngvr::math::Vec3> parts{ { 0, 300, 60 }, { 0, 300, 0 }, { 20, 300, -40 }, { 0, -300, 0 } };
        CHECK(PickPart(from, ahead, parts, { true, true, true, true }) == 1);   // the torso, dead ahead
        CHECK(PickPart(from, ahead, parts, { true, false, true, true }) == 2);  // no torso node: the nearer of the head and the leg
        CHECK(PickPart(from, { 0, 0.98f, 0.2f }, parts, { true, true, true, true }) == 0);   // raised to the head
        CHECK(PickPart(from, { 0, -1, 0 }, parts, { true, true, true, true }) == 3);   // only the one behind is ahead now
        CHECK(PickPart(from, ahead, { { 0, -300, 0 } }, { true }) == -1);   // all behind
        CHECK(PickPart(from, ahead, {}, {}) == -1);
        // fGunPartKeepDegrees: aimed 5.7 degrees up, the head (5.6 off) is a little nearer than the torso (5.7 off).
        const ngvr::math::Vec3 between = ngvr::math::Normalized({ 0, 0.995f, 0.1f });
        CHECK(PickPart(from, between, parts, { true, true, true, true }) == 0);
        CHECK(PickPart(from, between, parts, { true, true, true, true }, 1, 3) == 1);   // the torso kept: the head isn't 3 degrees nearer
        CHECK(PickPart(from, between, parts, { true, true, true, true }, 1, 0) == 0);   // no margin: the head
        CHECK(PickPart(from, { 0, 0.98f, 0.2f }, parts, { true, true, true, true }, 1, 3) == 0);   // straight at the head: it wins anyway
        CHECK(PickPart(from, between, parts, { true, false, true, true }, 1, 3) == 0);  // the kept part has no node: the nearest
        // fGunPartKeepShare: the same piece of the body at any range. A head 60 above a torso, aimed up from the torso at 0.4, 0.5 and
        // 0.6 of the way: with a fifth's share the head takes over at 0.6 only (0.444 is where it starts to), at 300 as at 3000 away.
        for (const float far : { 300.0f, 3000.0f }) {
            const std::vector<ngvr::math::Vec3> pair{ { 0, far, 60 }, { 0, far, 0 } };
            const auto at = [far](float a_up) { return ngvr::math::Normalized({ 0, far, 60 * a_up }); };
            CHECK(PickPart(from, at(0.4f), pair, { true, true }, 1, 0, 0.2f) == 1);
            CHECK(PickPart(from, at(0.5f), pair, { true, true }, 1, 0, 0.2f) == 1);   // the middle: the torso kept
            CHECK(PickPart(from, at(0.6f), pair, { true, true }, 1, 0, 0.2f) == 0);
            CHECK(PickPart(from, at(0.6f), pair, { true, true }, 0, 0, 0.2f) == 0);   // and back down, the head kept at 0.5
            CHECK(PickPart(from, at(0.5f), pair, { true, true }, 0, 0, 0.2f) == 0);
            CHECK(PickPart(from, at(0.4f), pair, { true, true }, 0, 0, 0.2f) == 1);
        }
        // 1.5 degrees at 3000 away (60 is 1.15 degrees there): the head never takes over short of it, the old keep's stickiness.
        {
            const std::vector<ngvr::math::Vec3> pair{ { 0, 3000, 60 }, { 0, 3000, 0 } };
            CHECK(PickPart(from, ngvr::math::Normalized({ 0, 3000, 54 }), pair, { true, true }, 1, 1.5f, 0) == 1);   // 0.9 of the way: still the torso
            CHECK(PickPart(from, ngvr::math::Normalized({ 0, 3000, 54 }), pair, { true, true }, 1, 0, 0.2f) == 0);
        }
    }
    std::printf("VatsTests ok\n");
    return 0;
}
