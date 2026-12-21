#pragma once
#include <algorithm>
#include <cmath>

namespace ngvr::sungrid
{
    // one cascade's texel grid: where its lines lie along the light's three directions, less whole texels
    struct Grid
    {
        double axes[3][3]{};
        double phase[3]{};
        double texel = 0;
    };

    inline double Wrap(double a_v, double a_texel) { return a_v - a_texel * std::floor(a_v / a_texel + 0.5); }

    // the desc's whole number: texels of that many units, or that many texels to the unit when negative
    inline double TexelOf(int a_n) { return a_n > 0 ? a_n : a_n < 0 ? -1.0 / a_n : 0.0; }

    // the game's lines run through the world's origin, so a turning light slides them far out; these turn about a_centre
    inline void Turn(Grid& a_g, const double a_axes[3][3], const double a_centre[3], double a_texel, float a_at[3])
    {
        if (!(a_texel > 0)) return;
        const bool anew = a_g.texel != a_texel;
        double move[3]{};
        for (int i = 0; i < 3; ++i) {
            if (anew) a_g.phase[i] = 0;
            else {
                double by = 0;
                for (int k = 0; k < 3; ++k) by += a_centre[k] * (a_axes[i][k] - a_g.axes[i][k]);
                a_g.phase[i] = Wrap(a_g.phase[i] + by, a_texel);
            }
            for (int k = 0; k < 3; ++k) {
                move[k] += a_g.phase[i] * a_axes[i][k];
                a_g.axes[i][k] = a_axes[i][k];
            }
        }
        a_g.texel = a_texel;
        for (int k = 0; k < 3; ++k) a_at[k] = static_cast<float>(a_at[k] + move[k]);
    }

    // texels a side left free for the camera's moves onto the grid and the edges rounded out
    inline constexpr double kSpareTexels = 6;

    // finer steps than the game's whole units, so a small turn doesn't halve the detail; 0 = none fits
    inline double FineTexel(double a_extent, double a_side, int a_steps, double a_previous)
    {
        if (a_steps <= 0 || !(a_extent > 0) || !(a_side > kSpareTexels + 1)) return 0;
        const double need = a_extent / (a_side - kSpareTexels) * (1 + 1e-9);
        // a texel held while it's within two steps of the need, so small turns of the head don't change it
        if (a_previous >= need && a_previous <= need * std::exp2(2.0 / a_steps)) return a_previous;
        const double t = std::exp2(std::ceil(std::log2(need) * a_steps) / a_steps);
        // a step down keeps a step spare, or a frame's growth brings it straight back up
        return a_previous > t ? t * std::exp2(1.0 / a_steps) : t;
    }

    struct Span
    {
        double lo = 0, hi = 0;
    };

    // two texels more each side, as the camera's snap and steadying turn shift the view by under two
    inline Span Widen(double a_lo, double a_hi, double a_texel)
    {
        return { (std::floor(a_lo / a_texel) - 2) * a_texel, (std::ceil(a_hi / a_texel) + 2) * a_texel };
    }

    struct Fit
    {
        double texel = 0;   // 0 = the game's own fit stands
        Span   x, y;
        int    wide = 0, high = 0;
    };

    // ours whenever it fits, even coarser than the game's, so the hold survives the game's own steps
    inline Fit Refit(Span a_x, Span a_y, double a_side, int a_bottom, int a_steps, double a_previous)
    {
        const double t = FineTexel(std::max(a_x.hi - a_x.lo, a_y.hi - a_y.lo), a_side, a_steps, a_previous);
        if (!(t > 0)) return {};
        Fit r{ t, Widen(a_x.lo, a_x.hi, t), Widen(a_y.lo, a_y.hi, t) };
        r.wide = static_cast<int>(std::lround((r.x.hi - r.x.lo) / t));
        r.high = static_cast<int>(std::lround((r.y.hi - r.y.lo) / t));
        if (r.wide > a_side || a_bottom + r.high > a_side) return {};
        return r;
    }

    inline Span Hull(Span a_one, Span a_other) { return { std::min(a_one.lo, a_other.lo), std::max(a_one.hi, a_other.hi) }; }

    // the light camera's rows: forward, up and right, as the sunset run's levelled camera found (ssh4)
    struct Ball
    {
        Span x, y, depth;
    };
    // a cascade picked by distance must hold every point within its reach of the eye, whichever way the head turns
    inline Ball BallAbout(const double a_axes[3][3], const double a_camera[3], const double a_eye[3], double a_reach)
    {
        const double d[3]{ a_eye[0] - a_camera[0], a_eye[1] - a_camera[1], a_eye[2] - a_camera[2] };
        const auto along = [&](int a_row) { return a_axes[a_row][0] * d[0] + a_axes[a_row][1] * d[1] + a_axes[a_row][2] * d[2]; };
        const double x = along(2), y = along(1), depth = along(0);
        return { { x - a_reach, x + a_reach }, { y - a_reach, y + a_reach }, { depth - a_reach, depth + a_reach } };
    }

    // the camera's place floored to whole texels along the light's three directions, as the game does with its own texel
    inline void Snap(const double a_axes[3][3], double a_texel, float a_at[3])
    {
        if (!(a_texel > 0)) return;
        double move[3]{};
        for (int i = 0; i < 3; ++i) {
            const double c = a_at[0] * a_axes[i][0] + a_at[1] * a_axes[i][1] + a_at[2] * a_axes[i][2];
            const double by = std::floor(c / a_texel) * a_texel - c;
            for (int k = 0; k < 3; ++k) move[k] += by * a_axes[i][k];
        }
        for (int k = 0; k < 3; ++k) a_at[k] = static_cast<float>(a_at[k] + move[k]);
    }
}
