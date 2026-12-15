#pragma once
// the inverse of HeadsetOpenVR.cpp's ApplyFakeInput
#include "MathLogic.h"
#include <algorithm>
#include <cmath>

namespace ngvr::where
{
    // as ApplyFakeInput builds them: RotY(-yaw) RotX(up) RotZ(-roll); a_playYaw in radians clockwise from -z, as TrackingYaw
    struct HeadAngles { float yaw = 0, up = 0, roll = 0; };
    inline HeadAngles HeadFrom(const math::Mat3& a_rot, float a_playYaw)
    {
        const math::Vec3 f = math::Mul(a_rot, math::Vec3{ 0, 0, -1 });
        const float yaw = std::atan2(f.x, -f.z);
        const float up = std::asin(std::clamp(f.y, -1.0f, 1.0f));
        const math::Mat3 noRoll = math::Mul(math::RotY(-yaw), math::RotX(up));
        const math::Mat3 rest = math::Mul(math::Transpose(noRoll), a_rot);
        return { math::Deg(math::WrapPi(yaw - a_playYaw)), math::Deg(up), -math::Deg(std::atan2(rest.m[1][0], rest.m[0][0])) };
    }

    // as ApplyFakeInput builds them: head B(yaw, pitch) RotZ(-roll), yaw left and pitch up of the head
    struct HandValues { float yaw = 0, pitch = 0, right = 0, up = 0, back = 0, roll = 0; };
    inline HandValues HandFrom(const math::Mat3& a_head, const math::Vec3& a_headPos, const math::Mat3& a_hand, const math::Vec3& a_handPos)
    {
        const math::Mat3 local = math::Mul(math::Transpose(a_head), a_hand);
        const math::Vec3 f = math::Mul(local, math::Vec3{ 0, 0, -1 });   // -column 2 of B: (-sin y cos p, sin p, -cos y cos p)
        const float pitch = std::asin(std::clamp(f.y, -1.0f, 1.0f));
        const float yaw = std::atan2(-f.x, -f.z);
        const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
        const math::Mat3 b = math::FromColumns({ cy, 0, -sy }, { sy * sp, cp, cy * sp }, { sy * cp, -sp, cy * cp });
        const math::Mat3 rest = math::Mul(math::Transpose(b), local);
        const math::Vec3 at = math::Mul(math::Transpose(a_head), math::Sub(a_handPos, a_headPos));
        return { math::Deg(yaw), math::Deg(pitch), at.x, at.y, at.z, -math::Deg(std::atan2(rest.m[1][0], rest.m[0][0])) };
    }
}
