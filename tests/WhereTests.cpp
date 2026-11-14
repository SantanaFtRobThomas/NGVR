// WhereTests.cpp - the head's and a controller's poses back into sFakeInput's terms: built as ApplyFakeInput builds them (HeadsetOpenVR.cpp),
// then read back, they come out as given, the head's yaw against the play space's forward.
#include "WhereLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::where;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float tol = 1e-3f) { return std::fabs(a - b) <= tol; }

    // As ApplyFakeInput's Hy (v is right of the room's -z, as the fake headset has no anchor of its own).
    math::Mat3 FakeHead(float v, float up, float roll)
    {
        return math::Mul(math::Mul(math::RotY(-math::Rad(v)), math::RotX(math::Rad(up))), math::RotZ(-math::Rad(roll)));
    }
    // As ApplyFakeInput's RA, given the head.
    void FakeHand(const math::Mat3& head, const math::Vec3& headPos, const HandValues& v, math::Mat3& rot, math::Vec3& pos)
    {
        const float cosY = std::cos(math::Rad(v.yaw)), sinY = std::sin(math::Rad(v.yaw)), cosP = std::cos(math::Rad(v.pitch)), sinP = std::sin(math::Rad(v.pitch));
        rot = math::Mul(math::Mul(head, math::FromColumns({ cosY, 0, -sinY }, { sinY * sinP, cosP, cosY * sinP }, { sinY * cosP, -sinP, cosY * cosP })),
            math::RotZ(-math::Rad(v.roll)));
        pos = math::Add(headPos, math::Mul(head, math::Vec3{ v.right, v.up, v.back }));
    }
}

int main()
{
    // The head, play space forward at 0.
    for (const auto& h : { HeadAngles{ 0, 0, 0 }, HeadAngles{ 30, -35, 0 }, HeadAngles{ -120, 20, 15 }, HeadAngles{ 170, -60, -25 } }) {
        const auto back = HeadFrom(FakeHead(h.yaw, h.up, h.roll), 0);
        CHECK(Near(back.yaw, h.yaw) && Near(back.up, h.up) && Near(back.roll, h.roll));
    }
    // The play space's forward turned 40 degrees right: a head 70 right of the room is 30 right of it.
    {
        const auto back = HeadFrom(FakeHead(70, -10, 5), math::Rad(40));
        CHECK(Near(back.yaw, 30) && Near(back.up, -10) && Near(back.roll, 5));
    }
    // Across the wrap: 170 right of a forward at -170 is -20.
    {
        const auto back = HeadFrom(FakeHead(170, 0, 0), math::Rad(-170));
        CHECK(Near(back.yaw, -20));
    }
    // The hands, under a turned and tilted head.
    const math::Mat3 head = FakeHead(25, -30, 10);
    const math::Vec3 headPos{ 0.1f, 1.55f, -0.2f };
    for (const auto& v : { HandValues{ 0, 40, 0.15f, -0.2f, -0.3f, 0 }, HandValues{ -20, 10, -0.25f, -0.3f, -0.3f, 30 }, HandValues{ 35, -50, 0.3f, 0.05f, -0.45f, -70 } }) {
        math::Mat3 rot; math::Vec3 pos;
        FakeHand(head, headPos, v, rot, pos);
        const auto back = HandFrom(head, headPos, rot, pos);
        CHECK(Near(back.yaw, v.yaw) && Near(back.pitch, v.pitch) && Near(back.roll, v.roll));
        CHECK(Near(back.right, v.right) && Near(back.up, v.up) && Near(back.back, v.back));
    }
    std::printf("WhereTests passed\n");
    return 0;
}
