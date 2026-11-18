// CameraBlockLogic.h - single-pass stereo's first piece: the right eye's per-frame camera block (the game's constant buffer 12) made
// from the left eye's and the two eyes' differences, as NGVR places them. docs/SINGLE-PASS.md has the measurements.
//
// The block's rows, as float4s, as the game's G-buffer shaders read them:
//   0-3 WorldToView (rotation only), 4-7 ViewToClip (row 4 = (sx, 0, ox, 0), row 5 = (0, sy, oy, 0)), 8-11 WorldToClip,
//   12-15 ViewToWorld, 16-19 ClipToWorld, 20-23 ClipToView, 24-27 the first-person camera's ClipToView, 28-29 hair, 30 wetness,
//   31-34 the previous frame's WorldToClip, 35 PosAdjust (the camera's place), 36 the previous frame's PosAdjust, 37-40 unjittered.
#pragma once

#include <cstddef>
#include <vector>

namespace ngvr::camerablock
{
    inline constexpr int kRows = 36;   // the rows read or made here: 0 to 35

    // How many of a row's components are made from the left eye's: rows 0 to 23, 28 and 29 whole, PosAdjust's xyz. The rest keep the
    // game's own: rows 24 to 27 come from the first-person camera, which NGVR sets after the cull, so at the G-buffer they still hold
    // the other eye's (zqj3); row 30 is the weather's wetness on the game's clock; 31 to 34 and 36 are the previous frame's; 35's w
    // isn't the camera's.
    inline constexpr int MadeColumns(int a_row)
    {
        if (a_row < 0 || a_row >= kRows) return 0;
        if (a_row <= 23 || a_row == 28 || a_row == 29) return 4;
        if (a_row == 35) return 3;
        return 0;
    }

    // The right eye's block from the left eye's a_left: the projection's x and y offsets moved by a_dOx, a_dOy (ViewToClip rows 4 and
    // 5's z), and what follows from them: WorldToClip rows 8 and 9 (the offset times WorldToView's row 2), ClipToView rows 20 and 21's
    // w (less the offset over the scale), ClipToWorld rows 16 to 19's w (ViewToWorld's rows times that), and PosAdjust's xyz moved by
    // a_dPos (the eyes' distance, in the world). The rotation and scale are the same in both eyes. Only MadeColumns' parts change.
    inline std::vector<float> MakeRight(const std::vector<float>& a_left, float a_dOx, float a_dOy, const float a_dPos[3])
    {
        std::vector<float> m = a_left;
        if (m.size() < static_cast<std::size_t>(kRows) * 4) return m;
        auto at = [&](int a_row, int a_col) -> float& { return m[a_row * 4 + a_col]; };
        auto left = [&](int a_row, int a_col) { return a_left[a_row * 4 + a_col]; };
        const float sx = left(4, 0), sy = left(5, 1);
        at(4, 2) += a_dOx;
        at(5, 2) += a_dOy;
        for (int c = 0; c < 4; ++c) {
            at(8, c) += a_dOx * left(2, c);
            at(9, c) += a_dOy * left(2, c);
        }
        const float cx = sx != 0 ? -a_dOx / sx : 0, cy = sy != 0 ? -a_dOy / sy : 0;
        at(20, 3) += cx;
        at(21, 3) += cy;
        for (int i = 0; i < 4; ++i) at(16 + i, 3) += left(12 + i, 0) * cx + left(12 + i, 1) * cy;
        for (int c = 0; c < 3; ++c) at(35, c) += a_dPos[c];
        return m;
    }

    // a_made's MadeColumns written over a_out (a block of at least kRows rows); the rest of a_out kept.
    inline void PutMade(const std::vector<float>& a_made, float* a_out)
    {
        if (a_made.size() < static_cast<std::size_t>(kRows) * 4) return;
        for (int row = 0; row < kRows; ++row)
            for (int c = 0; c < MadeColumns(row); ++c) a_out[row * 4 + c] = a_made[row * 4 + c];
    }
}
