#pragma once

#include "MathLogic.h"
#include <cmath>

namespace ngvr::aim
{
    // right is level; up is square to the line and right, so an upward line's up tilts back
    struct Miss
    {
        float along = 0;
        float right = 0;
        float up = 0;
        float rightDegrees = 0;
        float upDegrees = 0;
    };

    // the world's up is +z; a line straight up or down has no level right, so +x stands in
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

    // the game's launch angles: heading a_z from north (+y) toward east (+x), pitch a_x down; HandLogic's AnglesFor reversed
    inline math::Vec3 WayOf(float a_z, float a_x)
    {
        return { std::sin(a_z) * std::cos(a_x), std::cos(a_z) * std::cos(a_x), -std::sin(a_x) };
    }
}
