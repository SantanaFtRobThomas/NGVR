#pragma once
// TerminalLogic.h - a terminal's monitor as the laser meets it: the glass's triangles in its own axes, where a line first meets them, and
// the point on the picture there. Tested in tests/TerminalTests.cpp.
//
// The game draws a terminal's menu into the monitor's texture whole: TerminalMenu's movie fills its 1752x1400 buffer (run trm4: viewport
// at (0 0), size 1752x1400), and the glass's texture coordinates are close to a flat projection of it, u along the glass's x and v down
// its z (trm4's 'Screen:0': u = 0.035 x + 0.508 to 0.001, v = -0.044 z + 0.487 to 0.010). They run a little past 0 to 1 at the edges,
// under the bezel.
#include "MathLogic.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

namespace ngvr::terminal
{
    struct Glass
    {
        std::vector<math::Vec3>                  points;      // in the shape's own axes
        std::vector<std::array<float, 2>>        uv;          // one per point
        std::vector<std::array<std::uint16_t, 3>> triangles;  // indices into points
    };

    struct GlassHit
    {
        bool  hit = false;
        float u = 0, v = 0;   // the texture's coordinates there
        float along = 0;      // how far along the line, in a_along's lengths
    };

    // The nearest triangle of a_glass ahead of a_from along a_along, either face, and its texture coordinates there by the triangle's
    // weights (Moller and Trumbore's test). Triangles with an index out of range are skipped.
    inline GlassHit HitGlass(const Glass& a_glass, const math::Vec3& a_from, const math::Vec3& a_along)
    {
        GlassHit best;
        best.along = std::numeric_limits<float>::max();
        const auto n = a_glass.points.size();
        const bool haveUv = a_glass.uv.size() == n;
        for (const auto& t : a_glass.triangles) {
            if (t[0] >= n || t[1] >= n || t[2] >= n) continue;
            const math::Vec3& p0 = a_glass.points[t[0]];
            const math::Vec3 e1 = math::Sub(a_glass.points[t[1]], p0), e2 = math::Sub(a_glass.points[t[2]], p0);
            const math::Vec3 p = math::Cross(a_along, e2);
            const float det = math::Dot(e1, p);
            if (std::fabs(det) < 1e-12f) continue;
            const float inv = 1.0f / det;
            const math::Vec3 s = math::Sub(a_from, p0);
            const float b1 = math::Dot(s, p) * inv;
            if (b1 < 0 || b1 > 1) continue;
            const math::Vec3 q = math::Cross(s, e1);
            const float b2 = math::Dot(a_along, q) * inv;
            if (b2 < 0 || b1 + b2 > 1) continue;
            const float along = math::Dot(e2, q) * inv;
            if (!(along > 0) || along >= best.along) continue;
            best.hit = true;
            best.along = along;
            if (haveUv) {
                const float b0 = 1 - b1 - b2;
                const auto& a = a_glass.uv[t[0]];
                const auto& b = a_glass.uv[t[1]];
                const auto& c = a_glass.uv[t[2]];
                best.u = b0 * a[0] + b1 * b[0] + b2 * c[0];
                best.v = b0 * a[1] + b1 * b[1] + b2 * c[1];
            }
        }
        if (!best.hit) best.along = 0;
        return best;
    }

    // The point of a_glass, in its own axes, whose texture coordinates are a_u, a_v: the first triangle that holds them in its coordinates,
    // by its weights there. For the harness's aim at a point of the picture (sFakeInput's RG). False if none holds them.
    inline bool PointAtUv(const Glass& a_glass, float a_u, float a_v, math::Vec3& a_out)
    {
        const auto n = a_glass.points.size();
        if (a_glass.uv.size() != n) return false;
        for (const auto& t : a_glass.triangles) {
            if (t[0] >= n || t[1] >= n || t[2] >= n) continue;
            const auto& a = a_glass.uv[t[0]];
            const auto& b = a_glass.uv[t[1]];
            const auto& c = a_glass.uv[t[2]];
            const float det = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
            if (std::fabs(det) < 1e-12f) continue;
            const float b1 = ((a_u - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (a_v - a[1])) / det;
            const float b2 = ((b[0] - a[0]) * (a_v - a[1]) - (a_u - a[0]) * (b[1] - a[1])) / det;
            constexpr float slack = -1e-5f;
            if (b1 < slack || b2 < slack || b1 + b2 > 1 - slack) continue;
            const float b0 = 1 - b1 - b2;
            const auto& p0 = a_glass.points[t[0]];
            const auto& p1 = a_glass.points[t[1]];
            const auto& p2 = a_glass.points[t[2]];
            a_out = math::Add(math::Add(math::Scale(p0, b0), math::Scale(p1, b1)), math::Scale(p2, b2));
            return true;
        }
        return false;
    }

    // How much of the texture a shape's coordinates span, u's range times v's: the monitor's glass spans it all, a button sharing its
    // texture a little of it (TerminalOnCordedPrewar.nif's 'button001:0', 0.05 against the glass's 1.06).
    inline float UvSpan(const std::vector<std::array<float, 2>>& a_uv)
    {
        if (a_uv.empty()) return 0;
        float lo[2]{ a_uv[0][0], a_uv[0][1] }, hi[2]{ lo[0], lo[1] };
        for (const auto& c : a_uv) {
            for (int i = 0; i < 2; ++i) { lo[i] = std::fmin(lo[i], c[i]); hi[i] = std::fmax(hi[i], c[i]); }
        }
        return (hi[0] - lo[0]) * (hi[1] - lo[1]);
    }

    // Does a texture's path name the Pip-Boy's screen, whatever the case and slashes? Every terminal's glass in Fallout4 - Meshes.ba2 has
    // textures\AnimObjects\PipBoy\PipBoyScreen_d.dds, which the game draws the menu's screen over (35 terminal meshes, 2026-11-12).
    inline bool IsScreenTexture(std::string_view a_path)
    {
        constexpr std::string_view want = "pipboyscreen";
        if (a_path.size() < want.size()) return false;
        for (std::size_t i = 0; i + want.size() <= a_path.size(); ++i) {
            bool same = true;
            for (std::size_t j = 0; j < want.size() && same; ++j) {
                char c = a_path[i + j];
                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                same = c == want[j];
            }
            if (same) return true;
        }
        return false;
    }
}
