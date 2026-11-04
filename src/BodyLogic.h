#pragma once
// BodyLogic.h - where the body stands, given where the head is. Heading is clockwise from north in radians, as the player's, and a body with a
// heading has the rotation RotZ(-heading), its y along that heading.
#include "HandLogic.h"
#include <algorithm>

namespace ngvr::body
{
    using hands::Xform;
    using math::Vec3;

    // The body's heading after a_dt: it stays until the head is more than a_deadzone off it, then follows no faster than a_rate per second.
    // A rate of 0 keeps up at once.
    inline float StepHeading(float a_body, float a_head, float a_deadzone, float a_rate, float a_dt)
    {
        const float off = math::WrapPi(a_head - a_body);
        const float excess = off > a_deadzone ? off - a_deadzone : off < -a_deadzone ? off + a_deadzone : 0.0f;
        if (a_rate <= 0) return math::WrapPi(a_body + excess);
        const float most = a_rate * a_dt;
        return math::WrapPi(a_body + std::clamp(excess, -most, most));
    }

    inline Vec3 ForwardOf(float a_heading) { return { std::sin(a_heading), std::cos(a_heading), 0 }; }

    // The model's root: on the floor below the head, set back so the eyes are ahead of the neck.
    inline Xform RootUnderHead(const Vec3& a_head, float a_floorZ, float a_heading, float a_back, float a_up, float a_scale)
    {
        Xform x;
        x.r = math::RotZ(-a_heading);
        const Vec3 forward = ForwardOf(a_heading);
        x.t = { a_head.x - forward.x * a_back, a_head.y - forward.y * a_back, a_floorZ + a_up };
        x.s = a_scale;
        return x;
    }

    // The model's size to have its eyes at the head's height, within limits. Below the lower one the body has to crouch for the rest.
    inline float ScaleToHead(float a_headHeight, float a_modelEyes, float a_least, float a_most)
    {
        if (a_modelEyes <= 0 || a_headHeight <= 0) return 1;
        return std::clamp(a_headHeight / a_modelEyes, a_least, a_most);
    }

    // How far the hips drop for a head below the model's eyes, within what the legs can do.
    inline float CrouchOf(float a_headHeight, float a_eyes, float a_most)
    {
        return std::clamp(a_eyes - a_headHeight, 0.0f, std::max(a_most, 0.0f));
    }

    // a_rot turned the least that takes a_from along a_to. Any bone, whichever of its axes runs along it.
    inline math::Mat3 TurnedBy(const math::Mat3& a_rot, const Vec3& a_from, const Vec3& a_to)
    {
        const Vec3 from = math::Normalized(a_from), to = math::Normalized(a_to);
        const Vec3 axis = math::Cross(from, to);
        const float c = math::Dot(from, to), sn = math::Length(axis);
        if (sn < 1e-5f) return a_rot;   // along it already, or exactly opposite, which a knee never asks for
        const Vec3 u = math::Scale(axis, 1.0f / sn);
        const auto turn = [&](const Vec3& v) { return math::Add(math::Add(math::Scale(v, c), math::Scale(math::Cross(u, v), sn)), math::Scale(u, math::Dot(u, v) * (1 - c))); };
        return math::FromColumns(turn(math::Column(a_rot, 0)), turn(math::Column(a_rot, 1)), turn(math::Column(a_rot, 2)));
    }

    // Turns the body round to face you, this far ahead of the head: the world as seen in a mirror, without a mirror's flip. Test aid and a look at yourself.
    inline Xform SelfieOf(const Vec3& a_head, float a_heading, float a_ahead)
    {
        Xform x;
        x.r = math::RotZ(3.14159265f);
        const Vec3 forward = ForwardOf(a_heading);
        const Vec3 to{ a_head.x + forward.x * a_ahead, a_head.y + forward.y * a_ahead, a_head.z };
        x.t = math::Sub(to, math::Mul(x.r, a_head));
        return x;
    }
}
