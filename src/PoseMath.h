#pragma once
// PoseMath.h - a headset Pose (the head's, a controller's) as MathLogic's types, and an eye's place from the head's pose.

#include "Headset.h"
#include "MathLogic.h"

namespace ngvr
{
    inline math::Mat3 MatOf(const Pose& a_p)
    {
        math::Mat3 m;
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) m.m[r][c] = a_p.rot[r][c];
        return m;
    }
    inline math::Vec3 PosOf(const Pose& a_p) { return { a_p.pos[0], a_p.pos[1], a_p.pos[2] }; }

    // Where an eye is in the room: the head's place, plus the eye's offset turned by the head.
    inline math::Vec3 EyeAt(const Pose& a_head, const EyeInfo& a_eye)
    {
        return math::Add(PosOf(a_head), math::Mul(MatOf(a_head), math::Vec3{ a_eye.toHead[0][3], a_eye.toHead[1][3], a_eye.toHead[2][3] }));
    }
}
