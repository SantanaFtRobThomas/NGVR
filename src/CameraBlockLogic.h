// rows as the game's G-buffer shaders read constant buffer 12; docs/SINGLE-PASS.md has the measurements
#pragma once

#include <cstddef>
#include <vector>

namespace ngvr::camerablock
{
    inline constexpr int kRows = 47;

    // kept as the game's: 24-27, the first-person camera, still hold the other eye's at the G-buffer; 30 is wetness
    inline constexpr int MadeColumns(int a_row, bool a_previous)
    {
        if (a_row < 0 || a_row >= kRows) return 0;
        if (a_row <= 23 || a_row == 28 || a_row == 29 || a_row >= 37) return 4;
        if (a_row == 35) return 3;
        if (a_previous && a_row >= 31 && a_row <= 34) return 4;
        if (a_previous && a_row == 36) return 3;
        return 0;
    }

    // the jitter, rotation, scale and fog are the same in both eyes, so only the offsets and place move
    inline std::vector<float> MakeRight(const std::vector<float>& a_left, float a_dOx, float a_dOy, const float a_dPos[3],
        const std::vector<float>* a_lastRight = nullptr)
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
            at(37, c) += a_dOx * left(2, c);
            at(38, c) += a_dOy * left(2, c);
        }
        const float cx = sx != 0 ? -a_dOx / sx : 0, cy = sy != 0 ? -a_dOy / sy : 0;
        at(20, 3) += cx;
        at(21, 3) += cy;
        for (int i = 0; i < 4; ++i) at(16 + i, 3) += left(12 + i, 0) * cx + left(12 + i, 1) * cy;
        for (int c = 0; c < 3; ++c) at(35, c) += a_dPos[c];
        if (a_lastRight && a_lastRight->size() >= static_cast<std::size_t>(kRows) * 4) {
            const auto& last = *a_lastRight;
            for (int i = 0; i < 4; ++i)
                for (int c = 0; c < 4; ++c) at(31 + i, c) = last[(37 + i) * 4 + c];
            for (int c = 0; c < 3; ++c) at(36, c) = last[35 * 4 + c];
        }
        return m;
    }

    inline void PutMade(const std::vector<float>& a_made, float* a_out, bool a_previous)
    {
        if (a_made.size() < static_cast<std::size_t>(kRows) * 4) return;
        for (int row = 0; row < kRows; ++row)
            for (int c = 0; c < MadeColumns(row, a_previous); ++c) a_out[row * 4 + c] = a_made[row * 4 + c];
    }
}
