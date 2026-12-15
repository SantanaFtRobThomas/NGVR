#pragma once
#include "MarkerShapes.h"
#include "MathLogic.h"
#include "UiLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::questmarkers
{
    inline float GazeDegrees(const math::Vec3& a_headPos, const math::Mat3& a_headRot, const math::Vec3& a_point)
    {
        const math::Vec3 to = math::Sub(a_point, a_headPos);
        const float d = math::Length(to);
        if (!(d > 1e-4f) || !std::isfinite(d)) return 180;
        const math::Vec3 forward = math::Scale(math::Column(a_headRot, 2), -1.0f);
        const float c = std::clamp((to.x * forward.x + to.y * forward.y + to.z * forward.z) / d, -1.0f, 1.0f);
        return std::acos(c) * 57.29578f;
    }

    // share of height below the middle: Chevron's point is at v 0.86
    constexpr float kPointBelowMiddle = 0.36f;

    inline bool Billboard(const math::Vec3& a_headPos, const math::Vec3& a_target, float a_maxMetres, float a_degrees, ui::PanelPose& a_out,
        float a_pointBelow = kPointBelowMiddle)
    {
        const math::Vec3 to = math::Sub(a_target, a_headPos);
        const float distance = math::Length(to);
        if (!(distance > 0.05f) || !std::isfinite(distance)) return false;
        const float shown = std::min(distance, a_maxMetres);
        a_out.centre = math::Add(a_headPos, math::Scale(to, shown / distance));
        const math::Vec3 z = math::Scale(to, -1.0f / distance);
        math::Vec3 x{ z.z, 0, -z.x };   // (0, 1, 0) x z
        const float level = std::sqrt(x.x * x.x + x.z * x.z);
        x = level > 1e-4f ? math::Scale(x, 1.0f / level) : math::Vec3{ 1, 0, 0 };   // straight above or below: any level x
        a_out.right = x;
        a_out.up = math::Cross(z, x);
        a_out.width = 2.0f * shown * std::tan(a_degrees * 0.5f * 3.14159265f / 180.0f);
        a_out.height = a_out.width;
        a_out.centre = math::Add(a_out.centre, math::Scale(a_out.up, a_out.height * a_pointBelow));
        return std::isfinite(a_out.width) && a_out.width > 0;
    }

    inline float Chevron(float a_u, float a_v, float a_stroke = 0.14f, float a_soft = 0.02f)
    {
        constexpr float top = 0.18f, tip = 0.86f, half = 0.40f;
        const float dTop = a_v - top;
        const float sideLength = std::sqrt(half * half + (tip - top) * (tip - top));
        const float nx = (tip - top) / sideLength, ny = half / sideLength;   // the left side's inward normal, then mirrored
        const float dLeft = (a_u - (0.5f - half)) * nx - (a_v - top) * ny;
        const float dRight = ((0.5f + half) - a_u) * nx - (a_v - top) * ny;
        const float inside = std::min({ dTop, dLeft, dRight });   // > 0 inside the triangle
        if (a_soft <= 0) return inside >= 0 && inside <= a_stroke ? 1.0f : 0.0f;
        const float outer = std::clamp(inside / a_soft + 0.5f, 0.0f, 1.0f);
        const float inner = std::clamp((a_stroke - inside) / a_soft + 0.5f, 0.0f, 1.0f);
        return std::min(outer, inner);
    }

    inline float Diamond(float a_u, float a_v, float a_stroke = 0.14f, float a_soft = 0.02f)
    {
        constexpr float top = 0.18f, tip = 0.86f, half = (tip - top) * 0.5f, middle = (tip + top) * 0.5f;
        const float inside = (half - std::abs(a_u - 0.5f) - std::abs(a_v - middle)) * 0.70710678f;   // > 0 inside, distance to the edge
        if (a_soft <= 0) return inside >= 0 && inside <= a_stroke ? 1.0f : 0.0f;
        const float outer = std::clamp(inside / a_soft + 0.5f, 0.0f, 1.0f);
        const float inner = std::clamp((a_stroke - inside) / a_soft + 0.5f, 0.0f, 1.0f);
        return std::min(outer, inner);
    }

    // filled even-odd, so a contour inside another is a hole; with a_stroke pass the outer contour alone
    inline float Shape(const markers::Point* a_points, const int* a_counts, int a_contours, float a_u, float a_v, float a_soft = 0.02f, float a_stroke = 0)
    {
        bool inside = false;
        float nearest = 1e9f;
        int first = 0;
        for (int c = 0; c < a_contours; ++c) {
            const int n = a_counts[c];
            for (int i = 0, j = n - 1; i < n; j = i++) {
                const auto& a = a_points[first + i];
                const auto& b = a_points[first + j];
                if ((a.v > a_v) != (b.v > a_v) && a_u < (b.u - a.u) * (a_v - a.v) / (b.v - a.v) + a.u) inside = !inside;
                const float eu = b.u - a.u, ev = b.v - a.v, len2 = eu * eu + ev * ev;
                const float t = len2 > 0 ? std::clamp(((a_u - a.u) * eu + (a_v - a.v) * ev) / len2, 0.0f, 1.0f) : 0.0f;
                const float du = a_u - (a.u + eu * t), dv = a_v - (a.v + ev * t);
                nearest = std::min(nearest, du * du + dv * dv);
            }
            first += n;
        }
        const float signedDistance = (inside ? 1.0f : -1.0f) * std::sqrt(nearest);
        if (a_soft <= 0) return inside && (a_stroke <= 0 || signedDistance <= a_stroke) ? 1.0f : 0.0f;
        const float outer = std::clamp(signedDistance / a_soft + 0.5f, 0.0f, 1.0f);
        if (a_stroke <= 0) return outer;
        return std::min(outer, std::clamp((a_stroke - signedDistance) / a_soft + 0.5f, 0.0f, 1.0f));
    }

    // 4 enemy, 6 targeted, 10 recon-marked, as FO4VR's marker pool update picks them (0x140efd2c0 in 1.2.72)
    inline bool EnemyType(int a_type) { return a_type == 4 || a_type == 6 || a_type == 10; }

    // the game's MarkerIconTypes: 1 quest, 2 quest door, 3 the player's own
    inline std::vector<int> TypesOf(std::string_view a_list)
    {
        std::vector<int> out;
        int value = 0;
        bool any = false;
        for (const char c : a_list) {
            if (c >= '0' && c <= '9') { value = value * 10 + (c - '0'); any = true; }
            else if (c == ',' || c == ' ') { if (any) out.push_back(value); value = 0; any = false; }
        }
        if (any) out.push_back(value);
        return out;
    }

    inline bool Drawn(int a_type, const std::vector<int>& a_types) { return std::find(a_types.begin(), a_types.end(), a_type) != a_types.end(); }

    // flat: the map gives the marker you set no height
    inline float FlatMetres(float a_x0, float a_y0, float a_x1, float a_y1, float a_unitsPerMetre)
    {
        const float dx = a_x1 - a_x0, dy = a_y1 - a_y0;
        return std::sqrt(dx * dx + dy * dy) / a_unitsPerMetre;
    }

    // stepped so the label changes seldom
    inline std::string DistanceText(float a_metres)
    {
        char out[32];
        const float m = std::max(0.0f, a_metres);
        if (m < 99.5f) std::snprintf(out, sizeof out, "%d m", static_cast<int>(std::lround(m)));
        else if (m < 995.0f) std::snprintf(out, sizeof out, "%d m", static_cast<int>(std::lround(m / 10.0f)) * 10);
        else std::snprintf(out, sizeof out, "%.1f km", std::round(m / 100.0f) / 10.0f);
        return out;
    }

    inline ui::PanelPose LabelUnder(const ui::PanelPose& a_marker, float a_height, float a_aspect, float a_gap = 0.12f, float a_pointBelow = kPointBelowMiddle)
    {
        ui::PanelPose out = a_marker;
        out.height = a_height;
        out.width = a_height * a_aspect;
        const float down = a_marker.height * (a_pointBelow + a_gap) + a_height * 0.5f;
        out.centre = math::Sub(a_marker.centre, math::Scale(a_marker.up, down));
        return out;
    }
}
