#pragma once
#include "MathLogic.h"
#include "ReloadLogic.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <string_view>
#include <string>
#include <vector>

namespace ngvr::scope
{
    using math::Vec3;

    // on the gun's frame: +y along the barrel, +z up
    struct ShapeBox
    {
        Vec3 lo, hi;
        bool lens = false;
        bool screen = false;
    };

    struct Lens
    {
        bool  found = false;
        bool  byName = false;
        bool  byTube = false;
        bool  bySetting = false;
        bool  byScreen = false;
        bool  window = false;
        Vec3  middle;
        float radius = 0;
        float halfWidth = 0, halfHeight = 0;
        int   ringWays = -1;
        Vec3  rearRing;
        float rearRadius = 0;
        float rearY = 0;
        bool  byLongLens = false;
        bool  byDisc = false;
    };

    // radius as the half width, as an sEyepieces entry of five numbers has it
    inline void WindowIfOblong(Lens& a_lens, float a_halfWidth, float a_halfHeight, float a_aspect)
    {
        if (a_aspect <= 1.0f || a_halfWidth <= 0 || a_halfHeight <= 0) return;
        if (std::fmax(a_halfWidth, a_halfHeight) <= a_aspect * std::fmin(a_halfWidth, a_halfHeight)) return;
        a_lens.window = true;
        a_lens.halfWidth = a_halfWidth;
        a_lens.halfHeight = a_halfHeight;
        a_lens.radius = a_halfWidth;
    }

    // thin only: See-Through Scopes' HuntingScopeGlass:0 runs the tube's length, its :1 at the back is the eyepiece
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
        out.halfWidth = 0.5f * (best->hi.x - best->lo.x);
        out.halfHeight = 0.5f * (best->hi.z - best->lo.z);
        out.radius = std::fmin(out.halfWidth, out.halfHeight);
        out.rearY = best->lo.y;
        return out;
    }

    // its back face is the glass nearest the eye; Wana's SA58 ATN lens shapes run the whole tube
    inline Lens LensRearByName(const std::vector<ShapeBox>& a_shapes)
    {
        Lens out;
        const ShapeBox* best = nullptr;
        for (const auto& s : a_shapes) {
            if (!s.lens || s.screen || s.hi.x <= s.lo.x || s.hi.z <= s.lo.z) continue;
            if (!best || s.lo.y < best->lo.y) best = &s;
        }
        if (!best) return out;
        out.found = out.byName = out.byLongLens = true;
        out.middle = { 0.5f * (best->lo.x + best->hi.x), best->lo.y, 0.5f * (best->lo.z + best->hi.z) };
        out.halfWidth = 0.5f * (best->hi.x - best->lo.x);
        out.halfHeight = 0.5f * (best->hi.z - best->lo.z);
        out.radius = std::fmin(out.halfWidth, out.halfHeight);
        out.rearY = best->lo.y;
        return out;
    }

    // a glowing dot isn't a glass, hence a_leastHalf; on the AUG the receiver, not the glass, was the scope's back
    inline Lens DiscByShape(const std::vector<ShapeBox>& a_shapes, float a_leastHalf = 0.5f, float a_thinShare = 0.1f, float a_roundness = 1.15f)
    {
        Lens out;
        const ShapeBox* best = nullptr;
        for (const auto& s : a_shapes) {
            const float w = s.hi.x - s.lo.x, h = s.hi.z - s.lo.z, d = s.hi.y - s.lo.y;
            if (s.screen || w <= 0 || h <= 0 || 0.5f * std::fmin(w, h) < a_leastHalf || d > a_thinShare * std::fmin(w, h)) continue;
            if (std::fmax(w, h) > a_roundness * std::fmin(w, h)) continue;
            if (!best || s.lo.y + s.hi.y < best->lo.y + best->hi.y) best = &s;
        }
        if (!best) return out;
        out.found = out.byDisc = true;
        out.middle = math::Scale(math::Add(best->lo, best->hi), 0.5f);
        out.radius = 0.5f * std::fmin(best->hi.x - best->lo.x, best->hi.z - best->lo.z);
        return out;
    }

    // the game's scopes name no lens; only the rearmost slice, so a forward turret can't pull the middle off-axis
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

    // the plasma rifle's Medium Scope has mount bolts as its rearmost points, so RearRing's circle sat 1.6 units low
    struct TubeFit
    {
        bool  on = false;
        float sliceUnits = 2.0f;   // the points this far from the rearmost, so the tube's back is among them past a mount's
        float bandUnits = 0.06f;
        float stepUnits = 0.025f;
        int   keepWays = 13;       // the Alien Blaster's Scope01_1 circle, 12 ways round, sat 0.91 under its glass and too small
        int   ringWays = 15;
        float leastShare = 0.2f;   // a radius at least this share of the slice's smaller half size, so a bolt's own ring isn't one
    };

    namespace detail
    {
        inline int Way(float a_dx, float a_dz)
        {
            return static_cast<int>((std::atan2(a_dz, a_dx) + 3.14159265f) / (2 * 3.14159265f) * 16.0f) & 15;
        }

        inline int Ways(unsigned a_mask)
        {
            int n = 0;
            for (; a_mask; a_mask &= a_mask - 1) ++n;
            return n;
        }

        struct Band { unsigned ways = 0; int count = 0; };
        inline std::vector<Band> Bands(const std::vector<Vec3>& a_points, float a_x, float a_z, float a_band)
        {
            std::vector<Band> out;
            for (const auto& p : a_points) {
                const float dx = p.x - a_x, dz = p.z - a_z;
                const auto b = static_cast<std::size_t>(std::hypot(dx, dz) / a_band);
                if (b > 4096) continue;
                if (b >= out.size()) out.resize(b + 1);
                out[b].ways |= 1u << Way(dx, dz);
                ++out[b].count;
            }
            return out;
        }

        inline unsigned TwoBands(const std::vector<Band>& a_bands, std::size_t a_b)
        {
            return a_bands[a_b].ways | (a_b + 1 < a_bands.size() ? a_bands[a_b + 1].ways : 0u);
        }
    }

    inline int RingWays(const std::vector<Vec3>& a_points, float a_x, float a_z, float a_radius, float a_tolerance)
    {
        unsigned ways = 0;
        for (const auto& p : a_points) {
            const float dx = p.x - a_x, dz = p.z - a_z;
            if (std::fabs(std::hypot(dx, dz) - a_radius) <= a_tolerance) ways |= 1u << detail::Way(dx, dz);
        }
        return detail::Ways(ways);
    }

    // the middle across stays RearRing's, which is right on every game scope
    inline Lens TubeRing(const std::vector<Vec3>& a_points, float a_middleX, const TubeFit& a_fit, float a_rimShare)
    {
        Lens out;
        if (a_points.empty() || a_fit.bandUnits <= 0 || a_fit.stepUnits <= 0) return out;
        float back = a_points[0].y;
        for (const auto& p : a_points) back = std::fmin(back, p.y);
        std::vector<Vec3> slice;
        Vec3 lo{ 1e30f, 0, 1e30f }, hi{ -1e30f, 0, -1e30f };
        for (const auto& p : a_points) {
            if (p.y > back + a_fit.sliceUnits) continue;
            slice.push_back(p);
            lo.x = std::fmin(lo.x, p.x); lo.z = std::fmin(lo.z, p.z);
            hi.x = std::fmax(hi.x, p.x); hi.z = std::fmax(hi.z, p.z);
        }
        const float w = a_fit.bandUnits;
        const auto least = static_cast<std::size_t>(std::ceil(a_fit.leastShare * 0.5f * std::fmin(hi.x - lo.x, hi.z - lo.z) / w));
        const int steps = std::min(4096, static_cast<int>((hi.z - lo.z) / a_fit.stepUnits) + 1);
        int bestWays = -1, bestCount = -1;
        float z = 0;
        for (int k = 0; k < steps; ++k) {
            const float at = lo.z + static_cast<float>(k) * a_fit.stepUnits;
            const auto bands = detail::Bands(slice, a_middleX, at, w);
            for (std::size_t b = least; b < bands.size(); ++b) {
                if (!bands[b].count) continue;
                const int ways = detail::Ways(detail::TwoBands(bands, b));
                const int count = bands[b].count + (b + 1 < bands.size() ? bands[b + 1].count : 0);
                if (ways > bestWays || (ways == bestWays && count > bestCount)) { bestWays = ways; bestCount = count; z = at; }
            }
        }
        if (bestWays < a_fit.ringWays) return out;
        const auto bands = detail::Bands(slice, a_middleX, z, w);
        std::size_t outer = 0;
        for (std::size_t b = least; b < bands.size(); ++b)
            if (bands[b].count && detail::Ways(detail::TwoBands(bands, b)) >= a_fit.ringWays) outer = b;
        // refined where the points lie most nearly on one circle, as the count above ties over a band
        std::vector<Vec3> ring;
        for (const auto& p : slice)
            if (const float d = std::hypot(p.x - a_middleX, p.z - z); d >= static_cast<float>(outer) * w && d < static_cast<float>(outer + 2) * w) ring.push_back(p);
        if (ring.empty()) return out;
        float radius = 0, spread = 1e30f;
        const float from = z;
        for (int k = -32; k <= 32; ++k) {
            const float at = from + static_cast<float>(k) * w / 16.0f;
            double sum = 0, squares = 0;
            for (const auto& p : ring) {
                const double d = std::hypot(p.x - a_middleX, p.z - at);
                sum += d; squares += d * d;
            }
            const double mean = sum / static_cast<double>(ring.size());
            if (const auto v = static_cast<float>(squares / static_cast<double>(ring.size()) - mean * mean); v < spread) { spread = v; z = at; radius = static_cast<float>(mean); }
        }
        float y = 1e30f;
        for (const auto& p : slice)
            if (std::fabs(std::hypot(p.x - a_middleX, p.z - z) - radius) <= 1.5f * w) y = std::fmin(y, p.y);
        out.found = out.byTube = true;
        out.middle = { a_middleX, y, z };
        out.radius = a_rimShare * radius;
        return out;
    }

    // the smallest, as Screen023's outer shape :1 surrounds the green :0 and ran 4 pixels past it each side
    inline Lens ScreenByName(const std::vector<ShapeBox>& a_shapes, float a_thinUnits)
    {
        Lens out;
        const ShapeBox* best = nullptr;
        const auto area = [](const ShapeBox& s) { return (s.hi.x - s.lo.x) * (s.hi.z - s.lo.z); };
        for (const auto& s : a_shapes) {
            if (!s.screen || s.hi.y - s.lo.y > a_thinUnits || s.hi.x - s.lo.x <= 0 || s.hi.z - s.lo.z <= 0) continue;
            if (!best || area(s) < area(*best)) best = &s;
        }
        if (!best) return out;
        out.found = out.byScreen = true;
        out.middle = math::Scale(math::Add(best->lo, best->hi), 0.5f);
        out.halfWidth = 0.5f * (best->hi.x - best->lo.x);
        out.halfHeight = 0.5f * (best->hi.z - best->lo.z);
        out.radius = std::fmin(out.halfWidth, out.halfHeight);
        return out;
    }

    inline Lens ChooseLens(const std::vector<ShapeBox>& a_shapes, const std::vector<Vec3>& a_points, const TubeFit& a_fit = {}, float a_thinUnits = 1.0f,
        float a_sliceUnits = 0.5f, float a_rimShare = 0.75f, float a_windowAspect = 0.0f)
    {
        const Lens screen = ScreenByName(a_shapes, a_thinUnits);
        if (screen.found) return screen;
        Lens named = LensByName(a_shapes, a_thinUnits);
        if (named.found) {
            WindowIfOblong(named, named.halfWidth, named.halfHeight, a_windowAspect);
            return named;
        }
        Lens ring = RearRing(a_points, a_sliceUnits, a_rimShare);
        if (!ring.found || !a_fit.on || a_rimShare <= 0) return ring;
        std::vector<Vec3> slice;
        for (const auto& p : a_points)
            if (p.y <= ring.middle.y + a_fit.sliceUnits) slice.push_back(p);
        const float edge = ring.radius / a_rimShare;
        ring.ringWays = std::max(RingWays(slice, ring.middle.x, ring.middle.z, edge, 0.1f * edge), RingWays(slice, ring.middle.x, ring.middle.z, 0.9f * edge, 0.1f * edge));
        if (ring.ringWays >= a_fit.keepWays) return ring;
        const auto replacing = [&](Lens a_lens) {
            a_lens.ringWays = ring.ringWays;
            a_lens.rearRing = ring.middle;
            a_lens.rearRadius = ring.radius;
            return a_lens;
        };
        // long lens first, as a receiver can be the rearmost; disc last, so a game scope's front glass can't win
        if (Lens glass = LensRearByName(a_shapes); glass.found) {
            WindowIfOblong(glass, glass.halfWidth, glass.halfHeight, a_windowAspect);
            return replacing(glass);
        }
        const Lens tube = TubeRing(a_points, ring.middle.x, a_fit, a_rimShare);
        if (!tube.found) {
            const Lens disc = DiscByShape(a_shapes);
            return disc.found ? replacing(disc) : ring;
        }
        return replacing(tube);
    }

    inline bool HiddenNodesOf(std::string_view a_list, std::string_view a_key, std::vector<std::string>& a_names)
    {
        bool any = false;
        while (!a_list.empty()) {
            const auto comma = a_list.find(',');
            const std::string_view entry = a_list.substr(0, comma);
            a_list.remove_prefix(comma == std::string_view::npos ? a_list.size() : comma + 1);
            const auto bar = entry.find('|');
            const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
            if (colon == std::string_view::npos || !reload::OnKeys(entry.substr(0, colon), a_key)) continue;
            std::string_view names = entry.substr(colon + 1);
            while (!names.empty()) {
                const auto slash = names.find('/');
                std::string_view name = names.substr(0, slash);
                names.remove_prefix(slash == std::string_view::npos ? names.size() : slash + 1);
                while (!name.empty() && name.front() == ' ') name.remove_prefix(1);
                while (!name.empty() && name.back() == ' ') name.remove_suffix(1);
                if (!name.empty()) { a_names.emplace_back(name); any = true; }
            }
        }
        return any;
    }

    inline bool EyepieceOf(std::string_view a_list, std::string_view a_key, Vec3& a_middle, float& a_radius, float* a_halfHeight = nullptr)
    {
        while (!a_list.empty()) {
            const auto comma = a_list.find(',');
            const std::string_view entry = a_list.substr(0, comma);
            a_list.remove_prefix(comma == std::string_view::npos ? a_list.size() : comma + 1);
            const auto bar = entry.find('|');
            const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
            if (colon == std::string_view::npos || !reload::OnKeys(entry.substr(0, colon), a_key)) continue;
            const std::string_view numbers = entry.substr(colon + 1);
            if (numbers.size() > 95) return false;
            char buf[96]{};
            for (std::size_t i = 0; i < numbers.size(); ++i) buf[i] = numbers[i] == '/' ? ' ' : numbers[i];
            float v[5]{};
            int n = 0;
            const char* p = buf;
            for (; n < 5; ++n) {
                while (*p == ' ' || *p == '\t') ++p;
                if (*p == 0) break;
                char* end = nullptr;
                v[n] = std::strtof(p, &end);
                if (end == p || !std::isfinite(v[n])) return false;
                p = end;
            }
            while (*p == ' ' || *p == '\t') ++p;
            if (*p != 0 || n < 4 || v[3] <= 0 || (n == 5 && v[4] <= 0)) return false;
            a_middle = { v[0], v[1], v[2] };
            a_radius = v[3];
            if (a_halfHeight) *a_halfHeight = n == 5 ? v[4] : 0.0f;
            return true;
        }
        return false;
    }

    // the tangent over the magnification, as the game's field-of-view multiplier divides its view's tangent
    inline float PictureTanHalf(float a_fieldDegrees, float a_magnification)
    {
        const float m = a_magnification > 1.0f ? a_magnification : 1.0f;
        return std::tan(0.5f * a_fieldDegrees * 3.14159265f / 180.0f) / m;
    }

    inline float ScreenTanHalf(float a_halfWidth, float a_halfHeight, float a_eyeUnits, float a_magnification)
    {
        const float m = a_magnification > 1.0f ? a_magnification : 1.0f;
        return std::fmax(a_halfWidth, a_halfHeight) / std::fmax(a_eyeUnits, 1.0f) / m;
    }

    struct Crop { float x = 1, y = 1; };
    inline Crop ScreenCrop(float a_halfWidth, float a_halfHeight, float a_tanField, float a_tanX, float a_tanY)
    {
        const float longer = std::fmax(a_halfWidth, a_halfHeight);
        if (longer <= 0 || a_tanX <= 0 || a_tanY <= 0) return {};
        return { std::clamp(a_tanField * a_halfWidth / longer / a_tanX, 0.0f, 1.0f), std::clamp(a_tanField * a_halfHeight / longer / a_tanY, 0.0f, 1.0f) };
    }

    // the same as Blit.cpp's PSScope's screen
    inline void SampleScreen(const Crop& a_crop, float a_u, float a_v, float& a_pu, float& a_pv)
    {
        a_pu = 0.5f + (a_u - 0.5f) * a_crop.x;
        a_pv = 0.5f + (a_v - 0.5f) * a_crop.y;
    }

    struct Tangents { float x = 0, y = 0; };
    inline Tangents PictureTangents(float a_tanHalf, float a_width, float a_height)
    {
        if (a_width <= 0 || a_height <= 0) return { a_tanHalf, a_tanHalf };
        return a_width >= a_height ? Tangents{ a_tanHalf * a_width / a_height, a_tanHalf } : Tangents{ a_tanHalf, a_tanHalf * a_height / a_width };
    }

    // the right axis is forward x up, as the game's frame is right-handed (north x up = east)
    struct Axes { Vec3 forward, up, right; };
    inline Axes LookAxes(const Vec3& a_forward, const Vec3& a_up)
    {
        const Vec3 f = math::Normalized(a_forward);
        const Vec3 u = math::Normalized(math::Sub(a_up, math::Scale(f, math::Dot(f, a_up))));
        return { f, u, math::Cross(f, u) };
    }

    struct EyeCamera
    {
        Vec3  at, forward, up, right;
        float left = -1, right_ = 1, top = 1, bottom = -1;
    };

    // shared by RectClip and [Book] bNoteText's page, whose corners come from its shape
    inline bool PointsClip(const Vec3 a_points[4], const EyeCamera& a_eye, float a_out[4][4], float a_nearest = 0.1f)
    {
        for (int i = 0; i < 4; ++i) {
            const Vec3 d = math::Sub(a_points[i], a_eye.at);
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
    // corners top left, top right, bottom left, bottom right as the scope's camera sees them, so the picture's upright
    inline bool RectClip(const Vec3& a_middle, const Vec3& a_forward, const Vec3& a_up, float a_halfWidth, float a_halfHeight, const EyeCamera& a_eye,
        float a_out[4][4], float a_nearest = 0.1f)
    {
        const Axes s = LookAxes(a_forward, a_up);
        if (math::Dot(math::Sub(a_eye.at, a_middle), s.forward) >= 0) return false;
        const Vec3 r = math::Scale(s.right, a_halfWidth), u = math::Scale(s.up, a_halfHeight);
        const Vec3 corner[4]{ math::Add(math::Sub(a_middle, r), u), math::Add(math::Add(a_middle, r), u), math::Sub(math::Sub(a_middle, r), u),
                              math::Sub(math::Add(a_middle, r), u) };
        return PointsClip(corner, a_eye, a_out, a_nearest);
    }
    inline bool DiscClip(const Vec3& a_middle, const Vec3& a_forward, const Vec3& a_up, float a_radius, const EyeCamera& a_eye, float a_out[4][4],
        float a_nearest = 0.1f)
    {
        return RectClip(a_middle, a_forward, a_up, a_radius, a_radius, a_eye, a_out, a_nearest);
    }

    // on the scope's frame: x right of the eyepiece's middle, y up, z behind its plane
    struct EyeOnScope { float x = 0, y = 0, z = 0; };
    inline EyeOnScope EyeOn(const Vec3& a_middle, const Vec3& a_forward, const Vec3& a_up, const Vec3& a_eye)
    {
        const Axes s = LookAxes(a_forward, a_up);
        const Vec3 d = math::Sub(a_eye, a_middle);
        return { math::Dot(d, s.right), math::Dot(d, s.up), -math::Dot(d, s.forward) };
    }

    inline bool FacesScreen(const EyeOnScope& a_eye, float a_degrees)
    {
        if (a_eye.z <= 0) return false;
        return std::atan2(std::sqrt(a_eye.x * a_eye.x + a_eye.y * a_eye.y), a_eye.z) <= a_degrees * 3.14159265f / 180.0f;
    }

    struct Eyepiece
    {
        float radius = 1;
        float tanField = 0.176f;
        float tanX = 0.176f, tanY = 0.176f;
        float relief = 6;
        float pupil = 1;
        float edge = 0.75f;
        bool  window = false;
        float halfWidth = 0, halfHeight = 0;
    };

    // 0 puts the pupil where the eyepiece's rim and the field stop meet for an eye on the axis
    inline float Relief(float a_setting, float a_radius, float a_tanField)
    {
        return a_setting > 0 ? a_setting : a_radius / std::fmax(a_tanField, 1e-4f);
    }

    // kept line for line with Blit.cpp's PSScope; the picture's read by the ray's direction alone, as at infinity
    struct DiscSample
    {
        float u = 0.5f, v = 0.5f;   // where in the picture: u right, v down
        float tx = 0, ty = 0;       // the ray's tangents, right and up
        float lit = 0;
        bool  inField = false;
        bool  onDisc = false;
    };
    inline DiscSample SampleDisc(const EyeOnScope& a_eye, const Eyepiece& a_e, float a_px, float a_py)
    {
        DiscSample o;
        o.onDisc = a_e.window ? std::fabs(a_px) <= a_e.halfWidth && std::fabs(a_py) <= a_e.halfHeight : a_px * a_px + a_py * a_py <= a_e.radius * a_e.radius;
        if (a_eye.z <= 0) return o;
        o.tx = (a_px - a_eye.x) / a_eye.z;
        o.ty = (a_py - a_eye.y) / a_eye.z;
        o.u = 0.5f + 0.5f * o.tx / a_e.tanX;
        o.v = 0.5f - 0.5f * o.ty / a_e.tanY;
        o.inField = a_e.window ? std::fabs(o.tx) <= a_e.tanX && std::fabs(o.ty) <= a_e.tanY : o.tx * o.tx + o.ty * o.ty <= a_e.tanField * a_e.tanField;
        const float s = a_eye.z - a_e.relief;   // from the eye forward to the pupil's plane; less than 0 when it's behind the eye
        const float cx = a_eye.x + o.tx * s, cy = a_eye.y + o.ty * s;
        const float lit = (a_e.pupil - std::sqrt(cx * cx + cy * cy)) / std::fmax(a_e.edge, 1e-4f) + 0.5f;
        o.lit = lit < 0 ? 0 : lit > 1 ? 1 : lit;
        return o;
    }

    // false draws nothing, so the gun's own eyepiece shows to the other eye or with the gun held low
    inline bool AnyLight(const EyeOnScope& a_eye, const Eyepiece& a_e, int a_steps = 9)
    {
        if (a_eye.z <= 0 || a_steps < 2) return false;
        for (int i = 0; i < a_steps; ++i)
            for (int j = 0; j < a_steps; ++j) {
                const float px = (a_e.window ? a_e.halfWidth : a_e.radius) * (2.0f * static_cast<float>(i) / static_cast<float>(a_steps - 1) - 1.0f);
                const float py = (a_e.window ? a_e.halfHeight : a_e.radius) * (2.0f * static_cast<float>(j) / static_cast<float>(a_steps - 1) - 1.0f);
                const DiscSample d = SampleDisc(a_eye, a_e, px, py);
                if (d.onDisc && d.inField && d.lit > 0) return true;
            }
        return false;
    }

    // a reticle shape lines up only for an eye on the scope's axis, so its texture goes in the picture
    struct ReticleShape
    {
        float halfX = 0, halfY = 0;
        float ahead = 0;
    };
    inline bool ReticleFrom(const ShapeBox& a_box, const Vec3& a_eyepiece, ReticleShape& a_out)
    {
        const float w = a_box.hi.x - a_box.lo.x, h = a_box.hi.z - a_box.lo.z, d = a_box.hi.y - a_box.lo.y;
        if (w <= 0 || h <= 0 || d > 0.2f * std::fmin(w, h)) return false;
        const float ahead = 0.5f * (a_box.lo.y + a_box.hi.y) - a_eyepiece.y;
        if (ahead < -1.0f) return false;
        a_out = { 0.5f * w, 0.5f * h, ahead };
        return true;
    }

    // scope reticles sit up to 25 units out, the laser Reflex Sight's dot 61, hence the default 40
    inline bool ProjectsReticle(const std::vector<float>& a_aheads, float a_reflexUnits)
    {
        if (a_reflexUnits <= 0) return false;
        for (const float a : a_aheads)
            if (a > a_reflexUnits) return true;
        return false;
    }

    // at infinity, so it stays where the scope points; Blit.cpp's PSScope does the same
    inline void SampleReticle(const ReticleShape& a_r, float a_eyeZ, float a_tx, float a_ty, float& a_u, float& a_v)
    {
        const float d = a_eyeZ + a_r.ahead;
        a_u = 0.5f + 0.5f * a_tx * d / std::fmax(a_r.halfX, 1e-4f);
        a_v = 0.5f - 0.5f * a_ty * d / std::fmax(a_r.halfY, 1e-4f);
    }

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
