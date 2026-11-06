#pragma once
// SightLogic.h - the laser sight's shapes, as NVVR draws them: a beam as wide to the eye at both ends, and a spot the size a real one is.
#include "MathLogic.h"

#include <algorithm>
#include <cmath>

namespace ngvr::sight
{
    // A strip from a_from to a_to, turned to a_eye and a_degrees wide as the eye sees each end, in Blit's corner order: the far end's two,
    // then the near end's. halfWidth[i]: corner i's end's half-width in metres. Blit::DrawGlow takes them to keep the strip's profile
    // even across it as it narrows, which interpolating across a quad of unequal ends doesn't.
    struct Strip
    {
        math::Vec3 corner[4];
        float      halfWidth[4]{};
    };
    inline bool BeamStrip(const math::Vec3& a_from, const math::Vec3& a_to, const math::Vec3& a_eye, float a_degrees, Strip& a_out)
    {
        const auto along = math::Sub(a_to, a_from);
        const auto across = math::Cross(along, math::Sub(a_eye, a_from));
        if (math::Length(along) < 1e-5f || math::Length(across) < 1e-9f || !(a_degrees > 0)) return false;
        const auto side = math::Normalized(across);
        const float t = std::tan(math::Rad(a_degrees) * 0.5f);
        const float hTo = math::Length(math::Sub(a_eye, a_to)) * t, hFrom = math::Length(math::Sub(a_eye, a_from)) * t;
        a_out.corner[0] = math::Sub(a_to, math::Scale(side, hTo));
        a_out.corner[1] = math::Add(a_to, math::Scale(side, hTo));
        a_out.corner[2] = math::Sub(a_from, math::Scale(side, hFrom));
        a_out.corner[3] = math::Add(a_from, math::Scale(side, hFrom));
        a_out.halfWidth[0] = a_out.halfWidth[1] = hTo;
        a_out.halfWidth[2] = a_out.halfWidth[3] = hFrom;
        return true;
    }

    // How wide a spot a_metres across looks a_distance away, in degrees, kept within a_minDegrees and a_maxDegrees: a fixed size to the
    // eye looked huge far off, and a real size vanishes.
    inline float SpotDegrees(float a_distance, float a_metres, float a_minDegrees, float a_maxDegrees)
    {
        if (!(a_distance > 1e-4f)) return a_maxDegrees;
        const float d = 2.0f * std::atan(a_metres * 0.5f / a_distance) * 180.0f / 3.14159265f;
        return std::clamp(d, a_minDegrees, std::max(a_minDegrees, a_maxDegrees));
    }
}
