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

// [Scope]: the pure parts of NGVR's own scope (Scope.cpp), tested in ScopeTests.cpp.
namespace ngvr::scope
{
    using math::Vec3;

    // A shape under the scope as a box on the gun's frame (+y along the barrel, +z up), and whether its name says it's a lens.
    struct ShapeBox
    {
        Vec3 lo, hi;
        bool lens = false;
        bool screen = false;   // its name has a part of [Scope] sScreenShapes in it: a recon scope's screen
    };

    // The eyepiece's lens on the gun: its middle and radius, in the gun's units. The scope looks along the gun's +y.
    struct Lens
    {
        bool  found = false;
        bool  byName = false;   // a lens shape, not the back of the scope's points
        bool  byTube = false;   // the tube's ring (TubeRing), RearRing's circle not being on the tube
        bool  bySetting = false;   // [Scope] sEyepieces' entry for one of the gun's mods
        bool  byScreen = false;    // a recon scope's screen (sScreenShapes): the picture fills it, as a display
        bool  window = false;      // with bySetting, an entry of five numbers: a sight's window, the picture filling its rectangle
        Vec3  middle;
        float radius = 0;
        float halfWidth = 0, halfHeight = 0;   // with byScreen, the screen's; with window, the window's; with byName, the glass's
        int   ringWays = -1;    // with TubeFit on: how many ways round of 16 RearRing's circle had points
        Vec3  rearRing;         // and with byTube, byLongLens or byDisc, RearRing's middle and radius it replaced
        float rearRadius = 0;
        float rearY = 0;        // with byName, the lens shape's back along the barrel (its box's least y), for [Scope] bLensRearFace
        bool  byLongLens = false;   // with byName: a lens shape as long as the tube, taken at its back (LensRearByName)
        bool  byDisc = false;       // a thin round shape across the barrel with no lens name (DiscByShape)
    };

    // [Scope] fLensWindowAspect: a lens whose glass is wider than tall, or taller than wide, by more than a_aspect is a window, the
    // picture filling its rectangle as an sEyepieces entry of five numbers has it: the LAER 29F2 Tempest's Energy Scope, Glass:0 3.49 by
    // 1.44 units, showed a round picture as tall as the glass in the middle of it (the user's weapon test of 7 December, F10 22:47). Its
    // radius the half width, as that entry's. 1 or less: always a disc.
    inline void WindowIfOblong(Lens& a_lens, float a_halfWidth, float a_halfHeight, float a_aspect)
    {
        if (a_aspect <= 1.0f || a_halfWidth <= 0 || a_halfHeight <= 0) return;
        if (std::fmax(a_halfWidth, a_halfHeight) <= a_aspect * std::fmin(a_halfWidth, a_halfHeight)) return;
        a_lens.window = true;
        a_lens.halfWidth = a_halfWidth;
        a_lens.halfHeight = a_halfHeight;
        a_lens.radius = a_halfWidth;
    }

    // The rearmost lens shape thinner along the barrel than a_thinUnits: See-Through Scopes' HuntingScopeGlass:1, 0.2 units thick at
    // the back of the tube (its HuntingScopeGlass:0 runs the tube's length, so isn't one). Its middle, and the smaller of its half width
    // and half height.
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

    // A lens shape as long as the tube, the rearmost by its back: its back face, the glass nearest the eye. Wana's SA58 (A Zealot's
    // Regret) ATN 10x Recon Optic: fnfal_scp_atn_x_lens and _lens_back run the tube's 12.7 units, so LensByName takes neither, and the
    // receiver's sight base under the scope's node, 7 units further back, was the back of the scope: a ring of 0.13 units there, no
    // picture to see (the user's weapon test of 7 December, F10 22:51; kze1). Its middle across, at its back, and the smaller half size.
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

    // With no lens shape by name: the rearmost thin round shape across the barrel, at least a_leastHalf units in half size (a glowing dot
    // isn't a glass), no thicker along the barrel than a_thinShare of its size, and no wider than a_roundness times its height or the other
    // way. Combined Arms' Trijicon AccuPower on the Steyr AUG: its glass is AimpointCS:12fa, 2.85 by 2.84 and 0.09 thick, and the AUG's
    // receiver under the scope's node reaches 2.7 units behind it, so the back of the scope was the receiver's end, 0.14 units round
    // (the user's weapon test of 7 December, 22:23; kau1).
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

    // With no lens shape (the game's own scopes name none): the back of the scope, from its points on the gun. The points within
    // a_sliceUnits of the rearmost are the eyepiece's ring, so a turret or a mount further forward doesn't pull the middle off the tube's
    // axis, as a box round every shape would. The ring's middle, at the rearmost point, and a_rimShare of its smaller half size, since
    // its edge is the tube's outside.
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

    // [Scope] bFitTube: when RearRing's circle isn't the tube's, the tube's own ring at the back. The plasma rifle's Medium Scope has
    // its mount's two bolts as its rearmost points, so RearRing's box took them and the tube above together: a circle 1.6 units under
    // the tube's middle and nearly twice its size (the play test of 2026-11-16).
    struct TubeFit
    {
        bool  on = false;
        float sliceUnits = 2.0f;   // the points this far from the rearmost, so the tube's back is among them past a mount's
        float bandUnits = 0.06f;   // rings are counted in bands this wide out from a middle
        float stepUnits = 0.025f;  // the middle tried up the slice in these steps
        int   keepWays = 13;       // RearRing's circle with points this many ways round of 16 is the tube's, and stays (the Alien Blaster's
                                   // Scope01_1 has 12: its box's circle sat 0.91 under the glass and too small, aba1)
        int   ringWays = 15;       // a ring needs points this many ways round of 16
        float leastShare = 0.2f;   // and a radius at least this share of the slice's smaller half size, so a bolt's own ring isn't one
    };

    namespace detail
    {
        // Which of 16 ways round a middle a point lies, from the gun's right going up.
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

        // For each band of a_band units out from (a_x, a_z), which ways round hold a point of a_points, and how many.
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

    // How many ways round (a_x, a_z) of 16 have a point of a_points within a_tolerance of a_radius from it.
    inline int RingWays(const std::vector<Vec3>& a_points, float a_x, float a_z, float a_radius, float a_tolerance)
    {
        unsigned ways = 0;
        for (const auto& p : a_points) {
            const float dx = p.x - a_x, dz = p.z - a_z;
            if (std::fabs(std::hypot(dx, dz) - a_radius) <= a_tolerance) ways |= 1u << detail::Way(dx, dz);
        }
        return detail::Ways(ways);
    }

    // The tube's ring in the points within a_fit.sliceUnits of the rearmost, its middle across kept at a_middleX (RearRing's, which
    // is right on every game scope): the height whose ring has points the most ways round, then the most points; the outermost ring
    // there with points a_fit.ringWays ways round is the tube's outside. Its middle at its own rearmost point, a_rimShare of its
    // radius. Not found with no such ring.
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
        // That ring's points, and the height within two bands where they lie most nearly on one circle: the count above ties over a
        // band or so.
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

    // [Scope] sScreenShapes: the smallest screen shape thinner along the barrel than a_thinUnits, a recon scope's green screen. The
    // models have two: Screen023:0, the green, 2.54 by 1.37 on the Long Recon Scope's MGScopeThermal.nif, and Screen023:1 round it, 2.82
    // by 1.51, which ran 4 pixels past the green each side (rsn1); Screen020's two are a hundredth apart. See-Through Scopes' ScreenWarp,
    // smaller still, is ruled out by name (!Warp).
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

    // a_windowAspect: [Scope] fLensWindowAspect (WindowIfOblong) for a lens shape.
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
        // Is RearRing's circle on points all round, at its edge or just inside it, among the points of the tube's slice?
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
        // Not the tube's back: a lens shape as long as the tube, at its back, before the tube's ring among the points, as something else
        // under the scope's node can be the rearmost (the receiver's sight base: kze1). With no tube's ring either, a thin round glass with
        // no lens name (kau1); after the ring, so a game scope's front glass, should one be such a disc, doesn't take its picture.
        if (Lens glass = LensRearByName(a_shapes); glass.found) {
            WindowIfOblong(glass, glass.halfWidth, glass.halfHeight, a_windowAspect);
            return replacing(glass);
        }
        Lens tube = TubeRing(a_points, ring.middle.x, a_fit, a_rimShare);
        if (!tube.found) {
            const Lens disc = DiscByShape(a_shapes);
            return disc.found ? replacing(disc) : ring;
        }
        tube.ringWays = ring.ringWays;
        tube.rearRing = ring.middle;
        tube.rearRadius = ring.radius;
        return tube;
    }

    // [Scope] sHideNodes: the node names listed for a scope mod, "plugin|id:name/name", comma-separated, added to a_names. False for a
    // mod not listed.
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

    // [Scope] sEyepieces: a scope's eyepiece by its mod, "plugin|id:x/y/z/r", comma-separated: the glass's middle in units on the scope's
    // node, in its model's own axes, and the picture's radius. Or "plugin|id:x/y/z/w/h", a window: w and h its half width and half height,
    // a_halfHeight h (0 for a disc) and a_radius w. False, the outputs left, for a mod that isn't there or an entry without four or five
    // numbers, or with a size not above 0.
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

    // The tangent of half the angle the scope's picture covers: a_fieldDegrees, the whole angle the eyepiece is taken to fill at the eye,
    // over the magnification, as a ray through the lens at some angle sees the world at that angle over the magnification. The game's
    // field-of-view multiplier divides its view's tangent the same way.
    inline float PictureTanHalf(float a_fieldDegrees, float a_magnification)
    {
        const float m = a_magnification > 1.0f ? a_magnification : 1.0f;
        return std::tan(0.5f * a_fieldDegrees * 3.14159265f / 180.0f) / m;
    }

    // A screen's picture: the tangent of its frustum's shorter half, so an eye a_eyeUnits behind a screen a_halfWidth by a_halfHeight sees
    // it at a_magnification across its longer side.
    inline float ScreenTanHalf(float a_halfWidth, float a_halfHeight, float a_eyeUnits, float a_magnification)
    {
        const float m = a_magnification > 1.0f ? a_magnification : 1.0f;
        return std::fmax(a_halfWidth, a_halfHeight) / std::fmax(a_eyeUnits, 1.0f) / m;
    }

    // How much of the picture a screen shows, as shares of its half width and height, so the picture fills it unstretched: the picture's
    // tangents at the eye a_tanX by a_tanY, its frustum made from ScreenTanHalf (so its shorter half is the screen's longer side) and
    // carried as a_tanField over that. Both within 0 to 1.
    struct Crop { float x = 1, y = 1; };
    inline Crop ScreenCrop(float a_halfWidth, float a_halfHeight, float a_tanField, float a_tanX, float a_tanY)
    {
        const float longer = std::fmax(a_halfWidth, a_halfHeight);
        if (longer <= 0 || a_tanX <= 0 || a_tanY <= 0) return {};
        return { std::clamp(a_tanField * a_halfWidth / longer / a_tanX, 0.0f, 1.0f), std::clamp(a_tanField * a_halfHeight / longer / a_tanY, 0.0f, 1.0f) };
    }

    // A point on the screen, a_u right and a_v down from its top left (0 to 1), as a place in the picture: Blit.cpp's PSScope's screen.
    inline void SampleScreen(const Crop& a_crop, float a_u, float a_v, float& a_pu, float& a_pv)
    {
        a_pu = 0.5f + (a_u - 0.5f) * a_crop.x;
        a_pv = 0.5f + (a_v - 0.5f) * a_crop.y;
    }

    // The frustum's tangents for a picture a_width by a_height, so the circle of a_tanHalf fits inside it: the longer side reaches further.
    struct Tangents { float x = 0, y = 0; };
    inline Tangents PictureTangents(float a_tanHalf, float a_width, float a_height)
    {
        if (a_width <= 0 || a_height <= 0) return { a_tanHalf, a_tanHalf };
        return a_width >= a_height ? Tangents{ a_tanHalf * a_width / a_height, a_tanHalf } : Tangents{ a_tanHalf, a_tanHalf * a_height / a_width };
    }

    // A camera's axes looking along a_forward with a_up as near as can be: up made square to forward, right as forward x up, the game's
    // frame being right-handed (north x up = east).
    struct Axes { Vec3 forward, up, right; };
    inline Axes LookAxes(const Vec3& a_forward, const Vec3& a_up)
    {
        const Vec3 f = math::Normalized(a_forward);
        const Vec3 u = math::Normalized(math::Sub(a_up, math::Scale(f, math::Dot(f, a_up))));
        return { f, u, math::Cross(f, u) };
    }

    // An eye's camera as it drew: where it is, its axes, and its frustum's tangents (left and bottom negative), all in one space.
    struct EyeCamera
    {
        Vec3  at, forward, up, right;
        float left = -1, right_ = 1, top = 1, bottom = -1;
    };

    // The eyepiece's disc, a square of a_radius round a_middle facing back along a_forward, as a quad in the eye's clip space (x, y, z, w;
    // top left, top right, bottom left, bottom right as the scope's camera sees them, so the picture lands the right way up). False with
    // the eye in front of the disc's plane, which would see it through the scope, or a corner not in front of the eye by a_nearest.
    inline bool RectClip(const Vec3& a_middle, const Vec3& a_forward, const Vec3& a_up, float a_halfWidth, float a_halfHeight, const EyeCamera& a_eye,
        float a_out[4][4], float a_nearest = 0.1f)
    {
        const Axes s = LookAxes(a_forward, a_up);
        if (math::Dot(math::Sub(a_eye.at, a_middle), s.forward) >= 0) return false;
        const Vec3 r = math::Scale(s.right, a_halfWidth), u = math::Scale(s.up, a_halfHeight);
        const Vec3 corner[4]{ math::Add(math::Sub(a_middle, r), u), math::Add(math::Add(a_middle, r), u), math::Sub(math::Sub(a_middle, r), u),
                              math::Sub(math::Add(a_middle, r), u) };
        for (int i = 0; i < 4; ++i) {
            const Vec3 d = math::Sub(corner[i], a_eye.at);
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
    // Four points as they are, in the same order, into the eye's clip space as RectClip puts its corners; false with one not in front of
    // the eye by a_nearest. [Book] bNoteText's page, whose corners come from its shape.
    inline bool PointsClip(const Vec3 a_points[4], const EyeCamera& a_eye, float a_out[4][4], float a_nearest = 0.1f)
    {
        for (int i = 0; i < 4; ++i) {
            const Vec3 d = math::Sub(a_points[i], a_eye.at);
            const float z = math::Dot(d, a_eye.forward);
            if (z < a_nearest) return false;
            const float x = math::Dot(d, a_eye.right) / z, y = math::Dot(d, a_eye.up) / z;
            a_out[i][0] = (2 * x - (a_eye.right_ + a_eye.left)) / (a_eye.right_ - a_eye.left) * z;
            a_out[i][1] = (2 * y - (a_eye.top + a_eye.bottom)) / (a_eye.top - a_eye.bottom) * z;
            a_out[i][2] = 0.5f * z;
            a_out[i][3] = z;
        }
        return true;
    }
    inline bool DiscClip(const Vec3& a_middle, const Vec3& a_forward, const Vec3& a_up, float a_radius, const EyeCamera& a_eye, float a_out[4][4],
        float a_nearest = 0.1f)
    {
        return RectClip(a_middle, a_forward, a_up, a_radius, a_radius, a_eye, a_out, a_nearest);
    }

    // An eye on the scope's frame: x right of the eyepiece's middle, y up, z how far behind its plane.
    struct EyeOnScope { float x = 0, y = 0, z = 0; };
    inline EyeOnScope EyeOn(const Vec3& a_middle, const Vec3& a_forward, const Vec3& a_up, const Vec3& a_eye)
    {
        const Axes s = LookAxes(a_forward, a_up);
        const Vec3 d = math::Sub(a_eye, a_middle);
        return { math::Dot(d, s.right), math::Dot(d, s.up), -math::Dot(d, s.forward) };
    }

    // [Scope] fScreenViewDegrees: an eye behind a screen within a_degrees of its axis.
    inline bool FacesScreen(const EyeOnScope& a_eye, float a_degrees)
    {
        if (a_eye.z <= 0) return false;
        return std::atan2(std::sqrt(a_eye.x * a_eye.x + a_eye.y * a_eye.y), a_eye.z) <= a_degrees * 3.14159265f / 180.0f;
    }

    // The eyepiece as an eye sees through it, in the gun's units.
    struct Eyepiece
    {
        float radius = 1;                   // the disc's
        float tanField = 0.176f;            // the tangent of half the field the eye sees: the field stop
        float tanX = 0.176f, tanY = 0.176f; // the picture's half extents as the eye sees them: its frustum's tangents times the magnification
        float relief = 6;                   // how far behind the eyepiece the exit pupil is
        float pupil = 1;                    // its radius
        float edge = 0.75f;                 // how far across its edge fades
        bool  window = false;               // [Scope] sEyepieces' five numbers: a sight's window, halfWidth by halfHeight, in place of the disc
        float halfWidth = 0, halfHeight = 0;
    };

    // fEyeRelief 0: where the eyepiece's rim and the field stop meet for an eye on the axis, its radius over the field's tangent.
    inline float Relief(float a_setting, float a_radius, float a_tanField)
    {
        return a_setting > 0 ? a_setting : a_radius / std::fmax(a_tanField, 1e-4f);
    }

    // One point on the disc, a_px right of its middle and a_py up, as a_eye sees it through a real scope. The ray from the eye through the
    // point, as tangents off the scope's axis, sees what the scope's camera sees at those tangents over the magnification. So where the
    // picture is read depends on the ray's direction alone, as through a real scope, whose picture is at infinity: it's as magnified however
    // far the eye is, and the crosshair, at tangent 0, stays where the scope points. The field stop is the circle of tanField. The ray,
    // followed to the exit pupil's plane, has to land inside the pupil for light to come through: off the axis that darkens one side, and
    // too far back or too near it narrows the picture to a tunnel. A window (a_e.window) is a rectangle with no field stop: the picture's
    // own edge (tanX by tanY) is the field's, which only an eye nearer than the window's width over the field reaches, and PSScope leaves
    // the window clear past it, as off the pupil, rather than black. Blit.cpp's PSScope is the same, line for line.
    struct DiscSample
    {
        float u = 0.5f, v = 0.5f;   // where in the picture: u right, v down
        float tx = 0, ty = 0;       // the ray's tangents, right and up
        float lit = 0;              // 0 to 1: how much of it comes through the pupil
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

    // Whether any light through the eyepiece reaches a_eye: SampleDisc on a grid a_steps a side over the disc, its middle and rim among
    // them. False draws nothing, so the gun's own eyepiece shows: to the other eye, or with the gun held low.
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

    // [Scope] sReticleShapes: a shape of the scope's own that is its reticle, a flat square facing back along the barrel with the reticle's
    // texture on it, as Weaponsmith Extended 2's sights have (TritiumDot016:0, 0.6 units across and 0.52 in front of the Holo Sight's
    // window) and See-Through Scopes' scopes (Reticle:0 and Dot:0 under ReticleNode). The game draws it where it is, so it lines up with
    // the scope only for an eye on the scope's axis, as the flat game's sighted camera is; the effect shader's falloff hides it from any
    // other. NGVR draws its texture in the scope's picture instead, where the scope points. a_box is the shape's box and a_lens the
    // eyepiece, both on the gun's frame. False for a shape that isn't thin along the barrel (a fifth of its smaller side) or is behind the
    // eyepiece by more than a unit.
    struct ReticleShape
    {
        float halfX = 0, halfY = 0;   // its half width and half height
        float ahead = 0;              // how far in front of the eyepiece's plane, along the barrel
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

    // [Scope] fReflexReticleUnits: a sight whose own reticle is further than a_reflexUnits in front of its glass puts its dot out where you
    // aim, as a reflex sight does, rather than inside a tube: the laser gun's Reflex Sight (LaserReflexSight, TritiumDot023:0 and
    // TritiumDot002:0 61 units in front, kla1), which the flat game zooms 2x, showed a magnified round picture in its square glass (the
    // user's weapon test of 7 December, F10 22:32 and 22:39). Such a sight gets no picture; the Holo Sight's ring is 0.52 in front of its
    // window and keeps its own. Scopes' reticles sit up to 25 units out (the Tempest's Reticle_Tech 24.94, the AUG's SIG Bravo4 20.52,
    // 10x scopes 20.17, all passed by the user), so the default is 40: at 20 those lost their pictures. a_aheads: each reticle's distance
    // in front. 0 or less: by magnification alone.
    inline bool ProjectsReticle(const std::vector<float>& a_aheads, float a_reflexUnits)
    {
        if (a_reflexUnits <= 0) return false;
        for (const float a : a_aheads)
            if (a > a_reflexUnits) return true;
        return false;
    }

    // Where a ray from the eye at tangents a_tx, a_ty off the scope's axis reads a reticle's texture (u right, v down, 0 to 1 across it):
    // where it would cross the shape's plane, a_eyeZ + a_ahead units on, were the shape's middle on the eye's line along the axis. So it's
    // the size the model's own shape looks from the eye, but at infinity: it stays where the scope points, as the crosshair does. Blit.cpp's
    // PSScope is the same.
    inline void SampleReticle(const ReticleShape& a_r, float a_eyeZ, float a_tx, float a_ty, float& a_u, float& a_v)
    {
        const float d = a_eyeZ + a_r.ahead;
        a_u = 0.5f + 0.5f * a_tx * d / std::fmax(a_r.halfX, 1e-4f);
        a_v = 0.5f - 0.5f * a_ty * d / std::fmax(a_r.halfY, 1e-4f);
    }

    // Where a direction lands in an eye's picture, as the eye's normalized device coordinates (x right, y up, -1 to 1 across its frustum):
    // the scope's axis, for where the crosshair should be. False when it points behind the eye.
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
