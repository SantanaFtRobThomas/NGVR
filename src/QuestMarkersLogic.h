#pragma once
// QuestMarkersLogic.h - quest markers in the world, as NVVR has them (the user's own QuestMarkersLogic.h, Billboard and GazeDegrees): a
// marker hangs in each eye along the line from the head to its target, never further than a set distance however far the target is, the
// same angle across at any distance, upright and facing the head. Tested in tests/QuestMarkersTests.cpp.
//
// The game works out where each marker goes, a door on the way included, in its HUD markers' update. NGVR reads those points and draws
// these instead of the HUD's flat floating markers.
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
    // How far a point in the room is from where the head looks (its -z), in degrees. a_headRot's columns are the head's axes.
    inline float GazeDegrees(const math::Vec3& a_headPos, const math::Mat3& a_headRot, const math::Vec3& a_point)
    {
        const math::Vec3 to = math::Sub(a_point, a_headPos);
        const float d = math::Length(to);
        if (!(d > 1e-4f) || !std::isfinite(d)) return 180;
        const math::Vec3 forward = math::Scale(math::Column(a_headRot, 2), -1.0f);
        const float c = std::clamp((to.x * forward.x + to.y * forward.y + to.z * forward.z) / d, -1.0f, 1.0f);
        return std::acos(c) * 57.29578f;
    }

    // Where the picture's point is, as a share of its height below its middle (Chevron's point is at v 0.86).
    constexpr float kPointBelowMiddle = 0.36f;

    // The marker's panel: a_degrees across as the eye sees it, along the line from the head to a_target and at most a_maxMetres from the
    // head, upright and facing the head, raised so a_pointBelow of its height under its middle (Chevron's point) is on that line. False
    // for a target on the head.
    inline bool Billboard(const math::Vec3& a_headPos, const math::Vec3& a_target, float a_maxMetres, float a_degrees, ui::PanelPose& a_out,
        float a_pointBelow = kPointBelowMiddle)
    {
        const math::Vec3 to = math::Sub(a_target, a_headPos);
        const float distance = math::Length(to);
        if (!(distance > 0.05f) || !std::isfinite(distance)) return false;
        const float shown = std::min(distance, a_maxMetres);
        a_out.centre = math::Add(a_headPos, math::Scale(to, shown / distance));
        // Facing the head, upright: x level and to the head's right as it looks at it.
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

    // The marker's picture, alpha only, at a_u and a_v from 0 to 1 across and down: a hollow triangle pointing down at the target, as the
    // HUD's own, its stroke a_stroke of the size, its edges soft over a_soft. 0 outside and in the middle, 1 on the stroke.
    inline float Chevron(float a_u, float a_v, float a_stroke = 0.14f, float a_soft = 0.02f)
    {
        // The triangle: the top edge across at v 0.18, the sides meeting at the point at (0.5, 0.86).
        constexpr float top = 0.18f, tip = 0.86f, half = 0.40f;
        // Signed distances inside each edge (positive inside), each side's normal pointing in.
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

    // [QuestMarkers] bEnemyDiamond's picture, as Chevron: a hollow diamond, its bottom point where Chevron's is (0.5, 0.86) and its top at
    // Chevron's top edge (v 0.18), as wide as it is tall. FO4VR hangs its own model (world_enemyMarker.nif) for these types.
    inline float Diamond(float a_u, float a_v, float a_stroke = 0.14f, float a_soft = 0.02f)
    {
        constexpr float top = 0.18f, tip = 0.86f, half = (tip - top) * 0.5f, middle = (tip + top) * 0.5f;
        const float inside = (half - std::abs(a_u - 0.5f) - std::abs(a_v - middle)) * 0.70710678f;   // > 0 inside, distance to the edge
        if (a_soft <= 0) return inside >= 0 && inside <= a_stroke ? 1.0f : 0.0f;
        const float outer = std::clamp(inside / a_soft + 0.5f, 0.0f, 1.0f);
        const float inner = std::clamp((a_stroke - inside) / a_soft + 0.5f, 0.0f, 1.0f);
        return std::min(outer, inner);
    }

    // [QuestMarkers] bUserShapes: a picture from the user's own drawing (MarkerShapes.h, from markers/*.svg), as Chevron: alpha at a_u
    // and a_v, its edges soft over a_soft. a_points holds each contour's points in turn, a_counts how many each has; filled even-odd, so
    // a contour inside another is a hole. The distance to the nearest edge, signed by inside or out, makes the soft edge. a_stroke > 0:
    // only a band that wide inside the edges, a hollow shape's outline (pass the outer contour alone).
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

    // The game's enemy marker types: 4 enemy, 6 targeted enemy, 10 recon-marked. FO4VR shows its enemy model for these three, its quest
    // marker for the rest but the door (its marker pool's update, 0x140efd2c0 in 1.2.72: (type - 4) & ~6 is 0 and type isn't 8).
    inline bool EnemyType(int a_type) { return a_type == 4 || a_type == 6 || a_type == 10; }

    // The marker types drawn, from a list such as "1,2,3" (the game's MarkerIconTypes: 1 quest, 2 quest door, 3 the player's own).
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

    // [QuestMarkers] bPlayerMarkerLabel: how far, on the ground (the map gives the marker you set no height: mkr2 had it 7784 units
    // under the player), in metres. a_unitsPerMetre: the game's units to a metre.
    inline float FlatMetres(float a_x0, float a_y0, float a_x1, float a_y1, float a_unitsPerMetre)
    {
        const float dx = a_x1 - a_x0, dy = a_y1 - a_y0;
        return std::sqrt(dx * dx + dy * dy) / a_unitsPerMetre;
    }

    // The distance as the label shows it, in steps so it changes seldom: whole metres to 100, tens of metres to 1 km, then tenths of
    // a kilometre.
    inline std::string DistanceText(float a_metres)
    {
        char out[32];
        const float m = std::max(0.0f, a_metres);
        if (m < 99.5f) std::snprintf(out, sizeof out, "%d m", static_cast<int>(std::lround(m)));
        else if (m < 995.0f) std::snprintf(out, sizeof out, "%d m", static_cast<int>(std::lround(m / 10.0f)) * 10);
        else std::snprintf(out, sizeof out, "%.1f km", std::round(m / 100.0f) / 10.0f);
        return out;
    }

    // The label's panel under a marker's: the same facing, its top a_gap of the marker's height under the marker's point (a_pointBelow
    // of the marker's height under its middle), a_height high and a_aspect times that wide.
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
