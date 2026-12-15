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
        // 300 to the side at 300 ahead is 45 degrees to its middle, less 4.05 for its 30-unit radius
        CHECK(Near(DegreesOff(from, ahead, { { 0, 300, 0 }, 30 }), 0));
        CHECK(Near(DegreesOff(from, ahead, { { 300, 300, 0 }, 30 }), 45 - 4.05f, 0.05f));
        // behind, or on top of the gun: never picked
        CHECK(DegreesOff(from, ahead, { { 0, -300, 0 }, 30 }) > 1000);
        CHECK(DegreesOff(from, ahead, { { 0, 0.5f, 0 }, 30 }) > 1000);
        CHECK(Near(DegreesOff(from, ahead, { { 0, 20, 0 }, 30 }), 0));
    }
    {
        const float r = 300;
        const std::vector<Candidate> two{ { { 0, r, 0 }, 40 }, { { r * 0.5f, r * 0.866f, 0 }, 40 } };
        CHECK(Pick(from, ahead, two, 5) == 0);
        CHECK(Pick(from, { 0.5f, 0.866f, 0 }, two, 5) == 1);
        // halfway between, 15 degrees from each, 7.3 outside each bound: neither within 5
        CHECK(Pick(from, { std::sin(0.2618f), std::cos(0.2618f), 0 }, two, 5) == -1);
        CHECK(Pick(from, ahead, {}, 5) == -1);
        // both on the line: the nearer one wins, as a shot would meet it first
        const std::vector<Candidate> stacked{ { { 0, 1000, 0 }, 200 }, { { 10, 300, 0 }, 40 } };
        CHECK(Pick(from, ahead, stacked, 5) == 1);
    }
    {
        // one with no place yet (published later, or id 0) is behind the gun, never picked
        const float r = 300;
        const std::vector<Placed> placed{ { 0xFF001031, { { r * 0.5f, r * 0.866f, 0 }, 40 } }, { 0xFF001030, { { 0, r, 0 }, 40 } } };
        const auto c = FromPlaced({ 0xFF001030, 0xFF001031, 0xFF001032, 0 }, placed, from, ahead);
        CHECK(c.size() == 4);
        CHECK(Near(c[0].center.y, r) && Near(c[0].center.x, 0) && Near(c[0].radius, 40));
        CHECK(Near(c[1].center.x, r * 0.5f));
        CHECK(DegreesOff(from, ahead, c[2]) > 1000 && DegreesOff(from, ahead, c[3]) > 1000);
        CHECK(Pick(from, ahead, c, 5) == 0);
        CHECK(Pick(from, { 0.5f, 0.866f, 0 }, c, 5) == 1);
        const auto none = FromPlaced({ 0xFF001030, 0xFF001031 }, {}, from, ahead);
        CHECK(Pick(from, ahead, none, 5) == -1 && Pick(from, { 0.5f, 0.866f, 0 }, none, 5) == -1);
        CHECK(FromPlaced({}, placed, from, ahead).empty());
    }
    {
        Hold h;
        CHECK(Settle(h, 0, 0, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 1, 0, 0.1f, 0.25f) == 1);
        CHECK(Settle(h, 1, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 1, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 0, 1, 0.1f, 0.25f) == 0);
        CHECK(Settle(h, 2, 0, 0.2f, 0.25f) == -1);
        CHECK(Settle(h, 2, 0, 0.2f, 0.25f) == -1);
        CHECK(Settle(h, -1, 0, 0.1f, 0.25f) == -1);
        CHECK(Settle(h, 2, 0, 0.2f, 0.25f) == -1);
        CHECK(Settle(h, 2, 0, 0.2f, 0.25f) == -1);
        CHECK(Settle(h, 2, 0, 0.1f, 0.25f) == 2);
        CHECK(Settle(h, 1, 2, 0.1f, 0) == 1);
    }
    {
        const std::vector<ngvr::math::Vec3> parts{ { 0, 300, 60 }, { 0, 300, 0 }, { 20, 300, -40 }, { 0, -300, 0 } };
        CHECK(PickPart(from, ahead, parts, { true, true, true, true }) == 1);
        CHECK(PickPart(from, ahead, parts, { true, false, true, true }) == 2);
        CHECK(PickPart(from, { 0, 0.98f, 0.2f }, parts, { true, true, true, true }) == 0);
        CHECK(PickPart(from, { 0, -1, 0 }, parts, { true, true, true, true }) == 3);
        CHECK(PickPart(from, ahead, { { 0, -300, 0 } }, { true }) == -1);
        CHECK(PickPart(from, ahead, {}, {}) == -1);
        // aimed 5.7 degrees up, the head (5.6 off) is a little nearer than the torso (5.7 off)
        const ngvr::math::Vec3 between = ngvr::math::Normalized({ 0, 0.995f, 0.1f });
        CHECK(PickPart(from, between, parts, { true, true, true, true }) == 0);
        CHECK(PickPart(from, between, parts, { true, true, true, true }, 1, 3) == 1);   // the torso kept: the head isn't 3 degrees nearer
        CHECK(PickPart(from, between, parts, { true, true, true, true }, 1, 0) == 0);
        CHECK(PickPart(from, { 0, 0.98f, 0.2f }, parts, { true, true, true, true }, 1, 3) == 0);
        CHECK(PickPart(from, between, parts, { true, false, true, true }, 1, 3) == 0);  // the kept part has no node: the nearest
        // with a fifth's share the head takes over at 0.6 only, at 300 as at 3000 away
        for (const float far : { 300.0f, 3000.0f }) {
            const std::vector<ngvr::math::Vec3> pair{ { 0, far, 60 }, { 0, far, 0 } };
            const auto at = [far](float a_up) { return ngvr::math::Normalized({ 0, far, 60 * a_up }); };
            CHECK(PickPart(from, at(0.4f), pair, { true, true }, 1, 0, 0.2f) == 1);
            CHECK(PickPart(from, at(0.5f), pair, { true, true }, 1, 0, 0.2f) == 1);
            CHECK(PickPart(from, at(0.6f), pair, { true, true }, 1, 0, 0.2f) == 0);
            CHECK(PickPart(from, at(0.6f), pair, { true, true }, 0, 0, 0.2f) == 0);
            CHECK(PickPart(from, at(0.5f), pair, { true, true }, 0, 0, 0.2f) == 0);
            CHECK(PickPart(from, at(0.4f), pair, { true, true }, 0, 0, 0.2f) == 1);
        }
        // 1.5 degrees at 3000 away is more than the 1.15 degrees between head and torso: the head never takes over
        {
            const std::vector<ngvr::math::Vec3> pair{ { 0, 3000, 60 }, { 0, 3000, 0 } };
            CHECK(PickPart(from, ngvr::math::Normalized({ 0, 3000, 54 }), pair, { true, true }, 1, 1.5f, 0) == 1);
            CHECK(PickPart(from, ngvr::math::Normalized({ 0, 3000, 54 }), pair, { true, true }, 1, 0, 0.2f) == 0);
        }
    }
    std::printf("VatsTests ok\n");
    return 0;
}
