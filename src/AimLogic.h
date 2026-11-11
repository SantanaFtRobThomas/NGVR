#pragma once
// AimLogic.h - [Debug] bLogAim: where a shot was aimed against where it hit. Pure sums, tested (tests/AimTests.cpp).

#include "MathLogic.h"
#include <cmath>

namespace ngvr::aim
{
    // A hit measured against a line: how far along the line it is, and how far off it to the line's right and up, in the line's units;
    // and the same off as angles seen from the line's start, in degrees. Right is level; up is square to the line and to right, so a
    // line pointed upwards has its up tilted back.
    struct Miss
    {
        float along = 0;
        float right = 0;
        float up = 0;
        float rightDegrees = 0;
        float upDegrees = 0;
    };

    // a_from and a_way (any length) give the line, a_hit where the shot hit. The world's up is +z. A line straight up or down has no
    // level right: the world's +x stands in.
    inline Miss Measure(const math::Vec3& a_from, const math::Vec3& a_way, const math::Vec3& a_hit)
    {
        const math::Vec3 way = math::Normalized(a_way);
        math::Vec3 right = math::Cross(way, math::Vec3{ 0, 0, 1 });
        right = math::Length(right) > 1e-6f ? math::Normalized(right) : math::Vec3{ 1, 0, 0 };
        const math::Vec3 up = math::Cross(right, way);
        const math::Vec3 off = math::Sub(a_hit, a_from);
        Miss m;
        m.along = math::Dot(off, way);
        m.right = math::Dot(off, right);
        m.up = math::Dot(off, up);
        m.rightDegrees = math::Deg(std::atan2(m.right, m.along));
        m.upDegrees = math::Deg(std::atan2(m.up, m.along));
        return m;
    }

    // The way a shot goes for the game's launch angles: heading a_z from north (+y) towards east (+x), pitch a_x down. HandLogic's
    // AnglesFor, the other way round.
    inline math::Vec3 WayOf(float a_z, float a_x)
    {
        return { std::sin(a_z) * std::cos(a_x), std::cos(a_z) * std::cos(a_x), -std::sin(a_x) };
    }
}
