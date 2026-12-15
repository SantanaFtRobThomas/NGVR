#pragma once
// the game's marker projection and the overlay's draw are both linear in tangent, so one frustum maps straight between them
#include "MathLogic.h"

#include <cmath>

namespace ngvr::markers
{
    // as NiFrustum's sides: tangents at distance 1, left and bottom negative
    struct Frustum { float left = 0, right = 0, top = 0, bottom = 0; };

    // fHudDepth's convergence is left out: it's the same for every point, and the caller averages both eyes
    inline Frustum OverlayFrustum(const math::EyeTangents& a_eye, float a_eyeW, float a_eyeH, float a_hudScale, float a_offX, float a_offY,
                                  float a_stageW, float a_stageH)
    {
        const float spanX = a_eye.right - a_eye.left, spanY = a_eye.up - a_eye.down;
        const float halfW = 0.5f * a_hudScale;
        const float halfH = 0.5f * a_hudScale * a_eyeW * (a_stageH / a_stageW) / a_eyeH;
        return { (a_offX - halfW) * spanX, (a_offX + halfW) * spanX, (halfH - a_offY) * spanY, (-halfH - a_offY) * spanY };
    }

    inline Frustum Average(const Frustum& a_one, const Frustum& a_other)
    {
        return { 0.5f * (a_one.left + a_other.left), 0.5f * (a_one.right + a_other.right), 0.5f * (a_one.top + a_other.top),
                 0.5f * (a_one.bottom + a_other.bottom) };
    }

    // row 0 is (2 right - (r + l) dir) / (r - l), row 1 the same with up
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

    // unit and square only when the matrix was built from that frustum, which the remix relies on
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

    // as NiCamera::WorldPtToScreenPt3 (0x1416d2440) with the port 0 to 1: x across, y up, z negative behind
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
