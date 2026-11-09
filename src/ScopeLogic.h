#pragma once
#include "MathLogic.h"
#include <cmath>
#include <vector>

// [Scope]: the pure parts of NGVR's own scope (Scope.cpp), tested in ScopeTests.cpp.
namespace ngvr::scope
{
    using math::Vec3;

    // A shape under the scope as a box on the gun's frame (+y along the barrel, +z up), and whether its name says it's a lens.
    struct ShapeBox
    {
        Vec3 lo, hi;
        bool lens = false;
    };

    // The eyepiece's lens on the gun: its middle and radius, in the gun's units. The scope looks along the gun's +y.
    struct Lens
    {
        bool  found = false;
        bool  byName = false;   // a lens shape, not the back of the scope's points
        Vec3  middle;
        float radius = 0;
    };

    // The rearmost lens shape thinner along the barrel than a_thinUnits: See-Through Scopes' HuntingScopeGlass:1, 0.2 units thick at
    // the back of the tube (its HuntingScopeGlass:0 runs the tube's length, so isn't one). Its middle, and the smaller of its half width
    // and half height.
    inline Lens LensByName(const std::vector<ShapeBox>& a_shapes, float a_thinUnits)
    {
        Lens out;
        const ShapeBox* best = nullptr;
        for (const auto& s : a_shapes) {
            if (!s.lens || s.hi.y - s.lo.y > a_thinUnits) continue;
            if (!best || s.lo.y + s.hi.y < best->lo.y + best->hi.y) best = &s;
        }
        if (!best) return out;
        out.found = out.byName = true;
        out.middle = math::Scale(math::Add(best->lo, best->hi), 0.5f);
        out.radius = 0.5f * std::fmin(best->hi.x - best->lo.x, best->hi.z - best->lo.z);
        return out;
    }

    // With no lens shape (the game's own scopes name none): the back of the scope, from its points on the gun. The points within
    // a_sliceUnits of the rearmost are the eyepiece's ring, so a turret or a mount further forward doesn't pull the middle off the tube's
    // axis, as a box round every shape would. The ring's middle, at the rearmost point, and a_rimShare of its smaller half size, since
    // its edge is the tube's outside.
    inline Lens RearRing(const std::vector<Vec3>& a_points, float a_sliceUnits, float a_rimShare)
    {
        Lens out;
        if (a_points.empty()) return out;
        float back = a_points[0].y;
        for (const auto& p : a_points) back = std::fmin(back, p.y);
        Vec3 lo{ 1e30f, back, 1e30f }, hi{ -1e30f, back, -1e30f };
        for (const auto& p : a_points) {
            if (p.y > back + a_sliceUnits) continue;
            lo.x = std::fmin(lo.x, p.x); lo.z = std::fmin(lo.z, p.z);
            hi.x = std::fmax(hi.x, p.x); hi.z = std::fmax(hi.z, p.z);
        }
        out.found = true;
        out.middle = { 0.5f * (lo.x + hi.x), back, 0.5f * (lo.z + hi.z) };
        out.radius = a_rimShare * 0.5f * std::fmin(hi.x - lo.x, hi.z - lo.z);
        return out;
    }

    inline Lens ChooseLens(const std::vector<ShapeBox>& a_shapes, const std::vector<Vec3>& a_points, float a_thinUnits = 1.0f, float a_sliceUnits = 0.5f,
        float a_rimShare = 0.75f)
    {
        const Lens named = LensByName(a_shapes, a_thinUnits);
        return named.found ? named : RearRing(a_points, a_sliceUnits, a_rimShare);
    }

    // The tangent of half the angle the scope's picture covers: a_fieldDegrees, the whole angle the eyepiece is taken to fill at the eye,
    // over the magnification, as a ray through the lens at some angle sees the world at that angle over the magnification. The game's
    // field-of-view multiplier divides its view's tangent the same way.
    inline float PictureTanHalf(float a_fieldDegrees, float a_magnification)
    {
        const float m = a_magnification > 1.0f ? a_magnification : 1.0f;
        return std::tan(0.5f * a_fieldDegrees * 3.14159265f / 180.0f) / m;
    }

    // The frustum's tangents for a picture a_width by a_height, so the circle of a_tanHalf fits inside it: the longer side reaches further.
    struct Tangents { float x = 0, y = 0; };
    inline Tangents PictureTangents(float a_tanHalf, float a_width, float a_height)
    {
        if (a_width <= 0 || a_height <= 0) return { a_tanHalf, a_tanHalf };
        return a_width >= a_height ? Tangents{ a_tanHalf * a_width / a_height, a_tanHalf } : Tangents{ a_tanHalf, a_tanHalf * a_height / a_width };
    }

    // A camera's axes looking along a_forward with a_up as near as can be: up made square to forward, right as forward x up, the game's
    // frame being right-handed (north x up = east).
    struct Axes { Vec3 forward, up, right; };
    inline Axes LookAxes(const Vec3& a_forward, const Vec3& a_up)
    {
        const Vec3 f = math::Normalized(a_forward);
        const Vec3 u = math::Normalized(math::Sub(a_up, math::Scale(f, math::Dot(f, a_up))));
        return { f, u, math::Cross(f, u) };
    }
}
