#include "BodyLogic.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace ngvr;
using namespace ngvr::body;

namespace
{
    bool Near(float a, float b) { return std::fabs(a - b) < 1e-3f; }
    bool Near(const math::Vec3& a, const math::Vec3& b) { return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z); }
}

int main()
{
    const float deg = 3.14159265f / 180;
    CHECK(Near(StepHeading(0, 10 * deg, 15 * deg, 90 * deg, 0.1f), 0));
    CHECK(Near(StepHeading(0, 20 * deg, 15 * deg, 90 * deg, 0.1f), 5 * deg));
    CHECK(Near(StepHeading(0, 90 * deg, 15 * deg, 90 * deg, 0.1f), 9 * deg));
    CHECK(Near(StepHeading(0, -90 * deg, 15 * deg, 90 * deg, 0.1f), -9 * deg));
    CHECK(Near(StepHeading(0, 90 * deg, 15 * deg, 0, 0.1f), 75 * deg));
    // the short way round, across south
    CHECK(Near(StepHeading(170 * deg, -170 * deg, 5 * deg, 0, 0.1f), -175 * deg));

    CHECK(Near(ScaleToHead(112, 120, 0.8f, 1.2f), 112.0f / 120));
    CHECK(Near(ScaleToHead(50, 120, 0.8f, 1.2f), 0.8f));
    CHECK(Near(ScaleToHead(200, 120, 0.8f, 1.2f), 1.2f));
    CHECK(Near(ScaleToHead(100, 0, 0.8f, 1.2f), 1));

    CHECK(Near(CrouchOf(100, 112, 40), 12));
    CHECK(Near(CrouchOf(120, 112, 40), 0));
    CHECK(Near(CrouchOf(10, 112, 40), 40));

    {
        const auto turned = TurnedBy(math::Mat3{}, { 1, 0, 0 }, { 0, 1, 0 });
        CHECK(Near(math::Column(turned, 0), { 0, 1, 0 }));
        CHECK(Near(math::Column(turned, 1), { -1, 0, 0 }));
        CHECK(Near(math::Column(turned, 2), { 0, 0, 1 }));
        const auto same = TurnedBy(turned, { 0, 1, 0 }, { 0, 2, 0 });
        CHECK(Near(math::Column(same, 0), { 0, 1, 0 }));
    }

    {
        WalkSettings ws;
        Walk w;
        math::Vec3 rest[2]{ { -12, 0, 0 }, { 12, 0, 0 } };
        StepFeet(w, rest, { 0, 0, 0 }, 0.01f, ws);
        CHECK(Near(w.foot[0].at, rest[0]));
        CHECK(Near(w.foot[1].at, rest[1]));
        math::Vec3 shifted[2]{ { -12, 8, 0 }, { 12, 8, 0 } };
        StepFeet(w, shifted, { 0, 0, 0 }, 0.01f, ws);
        CHECK(Near(w.foot[0].at, rest[0]));
        CHECK(w.foot[0].t >= 1 && w.foot[1].t >= 1);

        math::Vec3 further[2]{ { -12, 20, 0 }, { 12, 20, 0 } };
        StepFeet(w, further, { 0, 0, 0 }, 0.01f, ws);
        CHECK(w.foot[0].t < 1 && w.foot[1].t >= 1);
        float highest = 0;
        for (int i = 0; i < 100; ++i) { StepFeet(w, further, { 0, 0, 0 }, 0.01f, ws); if (w.foot[0].t < 1) highest = std::max(highest, w.foot[0].at.z); if (w.foot[0].t >= 1 && w.foot[1].t < 1) break; }
        CHECK(Near(w.foot[0].at, further[0]));
        CHECK(highest > 5 && highest < 8);
        for (int i = 0; i < 100; ++i) StepFeet(w, further, { 0, 0, 0 }, 0.01f, ws);
        CHECK(Near(w.foot[1].at, further[1]));
        CHECK(w.foot[0].t >= 1 && w.foot[1].t >= 1);

        math::Vec3 far[2]{ { 988, 20, 0 }, { 1012, 20, 0 } };
        StepFeet(w, far, { 0, 0, 0 }, 0.01f, ws);
        CHECK(Near(w.foot[0].at, far[0]));
        CHECK(Near(w.foot[1].at, far[1]));

        Walk walking;
        const math::Vec3 v{ 0, 130, 0 };
        float most = 0;
        int changes = 0;
        bool wasLeft = false;
        for (int i = 0; i < 300; ++i) {
            const float y = 130 * (i * 0.01f);
            math::Vec3 at[2]{ { -12, y, 0 }, { 12, y, 0 } };
            StepFeet(walking, at, v, 0.01f, ws);
            most = std::max(most, std::fabs(walking.foot[0].at.y - y));
            const bool left = walking.foot[0].t < 1;
            if (left != wasLeft) { ++changes; wasLeft = left; }
        }
        CHECK(most < 70);
        CHECK(changes >= 6);
    }

    CHECK(Near(WithinReach({ 0, 0, 60 }, { 0, 0, 0 }, 58), { 0, 0, 2 }));
    CHECK(Near(WithinReach({ 0, 0, 60 }, { 0, 0, 10 }, 58), { 0, 0, 10 }));

    CHECK(Near(FollowWithin({ 0, 0, 0 }, { 10, 0, 5 }, 18), { 0, 0, 5 }));
    CHECK(Near(FollowWithin({ 0, 0, 0 }, { 30, 0, 5 }, 18), { 12, 0, 5 }));
    CHECK(Near(FollowWithin({ 0, 0, 0 }, { 0, 0, 5 }, 18), { 0, 0, 5 }));

    {
        const math::Vec3 up{ 0, 0, 1 }, ahead{ 0, 1, 1 };
        CHECK(Near(math::Mul(LeanFrom(up, ahead, 3.14f), math::Normalized(up)), math::Normalized(ahead)));
        const auto limited = math::Mul(LeanFrom(up, { 0, 1, 0 }, 30 * deg), up);
        CHECK(std::fabs(math::Dot(limited, up) - std::cos(30 * deg)) < 0.08f);
        const auto half = HalfWay(up, ahead);
        CHECK(Near(math::Mul(half, math::Mul(half, up)), math::Normalized(ahead)));
    }

    const math::Vec3 head{ 100, 200, 500 };
    const auto selfie = SelfieOf(head, 90 * deg, 70);
    CHECK(Near(hands::Apply(selfie, head), { 170, 200, 500 }));
    CHECK(Near(hands::Apply(selfie, { 170, 200, 500 }), { 100, 200, 500 }));
    std::printf("BodyTests OK\n");
    {
        // the empty word is there to prove nothing is hidden by one
        const std::vector<std::string> words{ "Helm", "", "eyes" };
        CHECK(NameHasAny("PA_T60_Helmet:0", words));
        CHECK(NameHasAny("HELMETNECK:0", words));
        CHECK(NameHasAny("MaleEyesHumanHazel", words));
        CHECK(!NameHasAny("PA_T60_Body:0", words));
        CHECK(!NameHasAny("", words));
        CHECK(!NameHasAny("anything", {}));
    }
    {
        CHECK(Near(EyesOf({ 0, 0, 120.5f }, { -1.2f, -1.2f, 120.8f }, 20), 120.5f));
        CHECK(Near(EyesOf({ 0.6f, -0.9f, 140.9f }, { -2.4f, -2.4f, 138.2f }, 20), 140.9f));
        CHECK(Near(EyesOf({ -52.3f, -108.9f, 111.8f }, { 4.4f, 0.1f, 119.3f }, 20), 119.3f));
    }
    {
        CHECK(Near(GroundAbove(true, 112, 100, 30), 12.0f));
        CHECK(Near(GroundAbove(true, 88, 100, 30), -12.0f));
        CHECK(Near(GroundAbove(true, 200, 100, 30), 0.0f));
        CHECK(Near(GroundAbove(false, 112, 100, 30), 0.0f));
        CHECK(Near(HipDrop(-5, 20), 0.0f));
        CHECK(Near(HipDrop(7, 20), 7.0f));
        CHECK(Near(HipDrop(50, 20), 20.0f));
    }
    return 0;
}
