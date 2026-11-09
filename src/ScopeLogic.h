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

    // An eye's camera as it drew: where it is, its axes, and its frustum's tangents (left and bottom negative), all in one space.
    struct EyeCamera
    {
        Vec3  at, forward, up, right;
        float left = -1, right_ = 1, top = 1, bottom = -1;
    };

    // The eyepiece's disc, a square of a_radius round a_middle facing back along a_forward, as a quad in the eye's clip space (x, y, z, w;
    // top left, top right, bottom left, bottom right as the scope's camera sees them, so the picture lands the right way up). False with
    // the eye in front of the disc's plane, which would see it through the scope, or a corner not in front of the eye by a_nearest.
    inline bool DiscClip(const Vec3& a_middle, const Vec3& a_forward, const Vec3& a_up, float a_radius, const EyeCamera& a_eye, float a_out[4][4],
        float a_nearest = 0.1f)
    {
        const Axes s = LookAxes(a_forward, a_up);
        if (math::Dot(math::Sub(a_eye.at, a_middle), s.forward) >= 0) return false;
        const Vec3 r = math::Scale(s.right, a_radius), u = math::Scale(s.up, a_radius);
        const Vec3 corner[4]{ math::Add(math::Sub(a_middle, r), u), math::Add(math::Add(a_middle, r), u), math::Sub(math::Sub(a_middle, r), u),
                              math::Sub(math::Add(a_middle, r), u) };
        for (int i = 0; i < 4; ++i) {
            const Vec3 d = math::Sub(corner[i], a_eye.at);
            const float z = math::Dot(d, a_eye.forward);
            if (z < a_nearest) return false;
            const float x = math::Dot(d, a_eye.right) / z, y = math::Dot(d, a_eye.up) / z;
            a_out[i][0] = (2 * x - (a_eye.right_ + a_eye.left)) / (a_eye.right_ - a_eye.left) * z;
            a_out[i][1] = (2 * y - (a_eye.top + a_eye.bottom)) / (a_eye.top - a_eye.bottom) * z;
            a_out[i][2] = 0.5f * z;   // inside the depth range; nothing tests it
            a_out[i][3] = z;          // so the picture is laid on in perspective
        }
        return true;
    }

    // An eye on the scope's frame: x right of the eyepiece's middle, y up, z how far behind its plane.
    struct EyeOnScope { float x = 0, y = 0, z = 0; };
    inline EyeOnScope EyeOn(const Vec3& a_middle, const Vec3& a_forward, const Vec3& a_up, const Vec3& a_eye)
    {
        const Axes s = LookAxes(a_forward, a_up);
        const Vec3 d = math::Sub(a_eye, a_middle);
        return { math::Dot(d, s.right), math::Dot(d, s.up), -math::Dot(d, s.forward) };
    }

    // The eyepiece as an eye sees through it, in the gun's units.
    struct Eyepiece
    {
        float radius = 1;                   // the disc's
        float tanField = 0.176f;            // the tangent of half the field the eye sees: the field stop
        float tanX = 0.176f, tanY = 0.176f; // the picture's half extents as the eye sees them: its frustum's tangents times the magnification
        float relief = 6;                   // how far behind the eyepiece the exit pupil is
        float pupil = 1;                    // its radius
        float edge = 0.75f;                 // how far across its edge fades
    };

    // fEyeRelief 0: where the eyepiece's rim and the field stop meet for an eye on the axis, its radius over the field's tangent.
    inline float Relief(float a_setting, float a_radius, float a_tanField)
    {
        return a_setting > 0 ? a_setting : a_radius / std::fmax(a_tanField, 1e-4f);
    }

    // One point on the disc, a_px right of its middle and a_py up, as a_eye sees it through a real scope. The ray from the eye through the
    // point, as tangents off the scope's axis, sees what the scope's camera sees at those tangents over the magnification. So where the
    // picture is read depends on the ray's direction alone, as through a real scope, whose picture is at infinity: it's as magnified however
    // far the eye is, and the crosshair, at tangent 0, stays where the scope points. The field stop is the circle of tanField. The ray,
    // followed to the exit pupil's plane, has to land inside the pupil for light to come through: off the axis that darkens one side, and
    // too far back or too near it narrows the picture to a tunnel. Blit.cpp's PSScope is the same, line for line.
    struct DiscSample
    {
        float u = 0.5f, v = 0.5f;   // where in the picture: u right, v down
        float tx = 0, ty = 0;       // the ray's tangents, right and up
        float lit = 0;              // 0 to 1: how much of it comes through the pupil
        bool  inField = false;
        bool  onDisc = false;
    };
    inline DiscSample SampleDisc(const EyeOnScope& a_eye, const Eyepiece& a_e, float a_px, float a_py)
    {
        DiscSample o;
        o.onDisc = a_px * a_px + a_py * a_py <= a_e.radius * a_e.radius;
        if (a_eye.z <= 0) return o;
        o.tx = (a_px - a_eye.x) / a_eye.z;
        o.ty = (a_py - a_eye.y) / a_eye.z;
        o.u = 0.5f + 0.5f * o.tx / a_e.tanX;
        o.v = 0.5f - 0.5f * o.ty / a_e.tanY;
        o.inField = o.tx * o.tx + o.ty * o.ty <= a_e.tanField * a_e.tanField;
        const float s = a_eye.z - a_e.relief;   // from the eye forward to the pupil's plane; less than 0 when it's behind the eye
        const float cx = a_eye.x + o.tx * s, cy = a_eye.y + o.ty * s;
        const float lit = (a_e.pupil - std::sqrt(cx * cx + cy * cy)) / std::fmax(a_e.edge, 1e-4f) + 0.5f;
        o.lit = lit < 0 ? 0 : lit > 1 ? 1 : lit;
        return o;
    }

    // Whether any light through the eyepiece reaches a_eye: SampleDisc on a grid a_steps a side over the disc, its middle and rim among
    // them. False draws nothing, so the gun's own eyepiece shows: to the other eye, or with the gun held low.
    inline bool AnyLight(const EyeOnScope& a_eye, const Eyepiece& a_e, int a_steps = 9)
    {
        if (a_eye.z <= 0 || a_steps < 2) return false;
        for (int i = 0; i < a_steps; ++i)
            for (int j = 0; j < a_steps; ++j) {
                const float px = a_e.radius * (2.0f * static_cast<float>(i) / static_cast<float>(a_steps - 1) - 1.0f);
                const float py = a_e.radius * (2.0f * static_cast<float>(j) / static_cast<float>(a_steps - 1) - 1.0f);
                const DiscSample d = SampleDisc(a_eye, a_e, px, py);
                if (d.onDisc && d.inField && d.lit > 0) return true;
            }
        return false;
    }

    // Where a direction lands in an eye's picture, as the eye's normalized device coordinates (x right, y up, -1 to 1 across its frustum):
    // the scope's axis, for where the crosshair should be. False when it points behind the eye.
    inline bool DirectionInEye(const Vec3& a_direction, const EyeCamera& a_eye, float& a_x, float& a_y)
    {
        const float z = math::Dot(a_direction, a_eye.forward);
        if (z <= 1e-6f) return false;
        const float x = math::Dot(a_direction, a_eye.right) / z, y = math::Dot(a_direction, a_eye.up) / z;
        a_x = (2 * x - (a_eye.right_ + a_eye.left)) / (a_eye.right_ - a_eye.left);
        a_y = (2 * y - (a_eye.top + a_eye.bottom)) / (a_eye.top - a_eye.bottom);
        return true;
    }
}
