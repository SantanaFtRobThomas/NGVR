#pragma once
// MarkersLogic.h - the frustum the HUD's floating markers are projected through, so each lands on the overlay over its target.
// Tested in tests/MarkersTests.cpp.
//
// The game places a floating quest marker by projecting its target through a copy of the world camera (HUDMenuUtils::
// WorldPtToScreenPt3, 0x140a37c90, reading what 0x140a37b20 copied from the camera's worldToCam and port), as x and y from 0 to 1
// across the movie's visible frame, y up. The overlay then draws the HUD's layer into each eye, fHudScale of the eye's width,
// centred where a point fHudDepth ahead lands and shifted by fHudOffsetX and Y. Both maps are linear in the tangent of the
// direction, so one frustum takes a direction straight to where the overlay shows it in the eye.
#include "MathLogic.h"

#include <cmath>

namespace ngvr::markers
{
    // NiFrustum's sides: tangents at distance 1, left and bottom negative.
    struct Frustum { float left = 0, right = 0, top = 0, bottom = 0; };

    // The frustum whose picture, drawn as the overlay draws the HUD, puts a direction where this eye sees it. The overlay's own
    // convergence (fHudDepth) is left out: that's the same for every point on it, and both eyes are averaged by the caller.
    // a_eyeW, a_eyeH: the eye's image in pixels; a_stageW, a_stageH: the part of the HUD's layer the overlay takes (the window).
    inline Frustum OverlayFrustum(const math::EyeTangents& a_eye, float a_eyeW, float a_eyeH, float a_hudScale, float a_offX, float a_offY,
                                  float a_stageW, float a_stageH)
    {
        const float spanX = a_eye.right - a_eye.left, spanY = a_eye.up - a_eye.down;
        const float halfW = 0.5f * a_hudScale;                                            // of the eye's width
        const float halfH = 0.5f * a_hudScale * a_eyeW * (a_stageH / a_stageW) / a_eyeH;   // of the eye's height
        return { (a_offX - halfW) * spanX, (a_offX + halfW) * spanX, (halfH - a_offY) * spanY, (-halfH - a_offY) * spanY };
    }

    inline Frustum Average(const Frustum& a_one, const Frustum& a_other)
    {
        return { 0.5f * (a_one.left + a_other.left), 0.5f * (a_one.right + a_other.right), 0.5f * (a_one.top + a_other.top),
                 0.5f * (a_one.bottom + a_other.bottom) };
    }

    // A camera's world-to-screen matrix (NiCamera::worldToCam), built for a_from, as it would be for a_to. Row 0 is
    // (2 right - (r + l) dir) / (r - l) and row 1 the same with up, top and bottom, row 3 the direction, so the remix needs
    // neither the camera's axes nor its place. Rows 2 and 3, the depth, stay.
    inline void Refrustum(const float a_m[4][4], const Frustum& a_from, const Frustum& a_to, float a_out[4][4])
    {
        const float ax = (a_from.right - a_from.left) / (a_to.right - a_to.left);
        const float bx = ((a_from.right + a_from.left) - (a_to.right + a_to.left)) / (a_to.right - a_to.left);
        const float ay = (a_from.top - a_from.bottom) / (a_to.top - a_to.bottom);
        const float by = ((a_from.top + a_from.bottom) - (a_to.top + a_to.bottom)) / (a_to.top - a_to.bottom);
        for (int c = 0; c < 4; ++c) {
            a_out[0][c] = ax * a_m[0][c] + bx * a_m[3][c];
            a_out[1][c] = ay * a_m[1][c] + by * a_m[3][c];
            a_out[2][c] = a_m[2][c];
            a_out[3][c] = a_m[3][c];
        }
    }

    // The camera's own right, up and forward rows, recovered from its matrix and frustum: unit length and square to each other
    // when the matrix was built from that frustum, which is what the remix relies on. a_out: |right|, |up|, |forward|, right.up,
    // right.forward, up.forward.
    inline void Axes(const float a_m[4][4], const Frustum& a_f, float (&a_out)[6])
    {
        float r[3], u[3], d[3];
        for (int c = 0; c < 3; ++c) {
            r[c] = 0.5f * ((a_f.right - a_f.left) * a_m[0][c] + (a_f.right + a_f.left) * a_m[3][c]);
            u[c] = 0.5f * ((a_f.top - a_f.bottom) * a_m[1][c] + (a_f.top + a_f.bottom) * a_m[3][c]);
            d[c] = a_m[3][c];
        }
        const auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
        a_out[0] = std::sqrt(dot(r, r));
        a_out[1] = std::sqrt(dot(u, u));
        a_out[2] = std::sqrt(dot(d, d));
        a_out[3] = dot(r, u);
        a_out[4] = dot(r, d);
        a_out[5] = dot(u, d);
    }

    inline bool AxesSquare(const float (&a_axes)[6], float a_tolerance)
    {
        for (int i = 0; i < 3; ++i) if (std::fabs(a_axes[i] - 1.0f) > a_tolerance) return false;
        for (int i = 3; i < 6; ++i) if (std::fabs(a_axes[i]) > a_tolerance) return false;
        return true;
    }

    // NiCamera::WorldPtToScreenPt3 (0x1416d2440) with the port 0 to 1: x across, y up, z negative behind.
    inline bool Project(const float a_m[4][4], const float a_p[3], float& a_x, float& a_y, float& a_z)
    {
        const auto row = [&](int r) { return a_m[r][0] * a_p[0] + a_m[r][1] * a_p[1] + a_m[r][2] * a_p[2] + a_m[r][3]; };
        const float w = std::fabs(row(3));
        if (w <= 1e-5f) return false;
        a_x = 0.5f * row(0) / w + 0.5f;
        a_y = 0.5f * row(1) / w + 0.5f;
        a_z = row(2) / w;
        return true;
    }
}
