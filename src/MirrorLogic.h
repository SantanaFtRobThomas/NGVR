#pragma once
// MirrorLogic.h - [Hands] bMirrorByShape: something held in the right hand, held in the left as it looks in a mirror. The hands are mirror
// images, but a model can't be one of itself: so its hold is reflected across the hands and then back in a plane the model is the same
// either side of, which leaves a turn, and it looks in the left hand as it does in the right. Which plane that is comes from the model's own
// triangles: of 103 melee models most are the same either side of their z, not the x NGVR had taken for all of them.
// No game types; tested in tests/MirrorTests.cpp. tools/magpose/web/ngvrmath.js has a port, checked by tools/magpose/test/run.sh.
#include "SideLogic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ngvr::mirror
{
    using math::Vec3;

    // The points p with n.p = d, on the frame a hold places. Its x, through its origin: what a gun is the same either side of.
    struct Plane
    {
        Vec3  n{ 1, 0, 0 };
        float d = 0;
        float off = 0;     // units the model is from its own reflection there (root mean square, what the sampling alone gives taken off)
        bool  found = false;
    };

    // A hold (a model's frame on one hand's bone) for the other hand's bone: across the bones, whose z run against each other
    // (SideLogic.h, MirrorHandOnGun), and back in the model's plane. A turn, not a reflection, and its own inverse.
    inline hands::Xform OtherHand(const hands::Xform& a_hold, const Plane& a_plane = {})
    {
        hands::Xform out = a_hold;
        const Vec3& n = a_plane.n;
        const auto across = [](const Vec3& v) { return Vec3{ v.x, v.y, -v.z }; };
        const auto reflected = [&](const Vec3& v) { return math::Sub(v, math::Scale(n, 2 * math::Dot(n, v))); };
        // The columns of a_hold.r times the reflection, which is the same read by row or by column.
        const Vec3 e[3]{ reflected({ 1, 0, 0 }), reflected({ 0, 1, 0 }), reflected({ 0, 0, 1 }) };
        out.r = math::FromColumns(across(math::Mul(a_hold.r, e[0])), across(math::Mul(a_hold.r, e[1])), across(math::Mul(a_hold.r, e[2])));
        out.t = across(hands::Apply(a_hold, math::Scale(n, 2 * a_plane.d)));
        return out;
    }

    // A finger joint's turn on one hand, for the same joint on the other: the hands are mirror images across their bones' z.
    inline math::Mat3 OtherFinger(const math::Mat3& a_turn)
    {
        math::Mat3 out = a_turn;
        for (int i = 0; i < 2; ++i) {
            out.m[i][2] = -out.m[i][2];
            out.m[2][i] = -out.m[2][i];
        }
        return out;
    }

    namespace detail
    {
        using P = std::array<double, 3>;
        inline double Dot(const P& a, const P& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
        inline P      Unit(const P& a) { const double l = std::sqrt(Dot(a, a)); return l > 0 ? P{ a[0] / l, a[1] / l, a[2] / l } : P{ 1, 0, 0 }; }

        // A symmetric 3x3's eigenvalues, least first, and their vectors (Jacobi's way).
        struct Eigen { double value[3]; P vector[3]; };
        inline Eigen EigenOf(std::array<P, 3> a)
        {
            std::array<P, 3> v{ P{ 1, 0, 0 }, P{ 0, 1, 0 }, P{ 0, 0, 1 } };   // rows: the vectors
            for (int sweep = 0; sweep < 12; ++sweep)
                for (int p = 0; p < 2; ++p)
                    for (int q = p + 1; q < 3; ++q) {
                        if (std::fabs(a[p][q]) < 1e-12) continue;
                        const double th = (a[q][q] - a[p][p]) / (2 * a[p][q]);
                        const double t = (th >= 0 ? 1.0 : -1.0) / (std::fabs(th) + std::sqrt(th * th + 1)), c = 1 / std::sqrt(t * t + 1), s = t * c;
                        for (int k = 0; k < 3; ++k) { const double x = a[k][p], y = a[k][q]; a[k][p] = c * x - s * y; a[k][q] = s * x + c * y; }
                        for (int k = 0; k < 3; ++k) { const double x = a[p][k], y = a[q][k]; a[p][k] = c * x - s * y; a[q][k] = s * x + c * y; }
                        for (int k = 0; k < 3; ++k) { const double x = v[p][k], y = v[q][k]; v[p][k] = c * x - s * y; v[q][k] = s * x + c * y; }
                    }
            int order[3]{ 0, 1, 2 };
            std::sort(order, order + 3, [&](int x, int y) { return a[x][x] < a[y][y]; });
            Eigen e;
            for (int i = 0; i < 3; ++i) { e.value[i] = a[order[i]][order[i]]; e.vector[i] = v[order[i]]; }
            return e;
        }

        // Points over the triangles, evenly by their area, the same ones every time, along the model's longest side so the nearest is found fast.
        struct Cloud
        {
            std::vector<P> points;
            int            along = 0;

            // The point nearest a_p, and its distance squared.
            std::size_t Nearest(const P& a_p, double& a_far) const
            {
                const auto from = static_cast<std::ptrdiff_t>(std::lower_bound(points.begin(), points.end(), a_p[along], [&](const P& x, double y) { return x[along] < y; }) - points.begin());
                const auto n = static_cast<std::ptrdiff_t>(points.size());
                std::ptrdiff_t best = 0;
                a_far = 1e30;
                const auto look = [&](std::ptrdiff_t i) {   // false: none further that way can be nearer
                    const P& q = points[static_cast<std::size_t>(i)];
                    const double s = q[along] - a_p[along];
                    if (s * s >= a_far) return false;
                    const double x = q[0] - a_p[0], y = q[1] - a_p[1], z = q[2] - a_p[2], far = x * x + y * y + z * z;
                    if (far < a_far) { a_far = far; best = i; }
                    return true;
                };
                bool up = true, down = true;
                for (std::ptrdiff_t k = 0; up || down; ++k) {
                    up = up && from + k < n && look(from + k);
                    down = down && from - 1 - k >= 0 && look(from - 1 - k);
                }
                return static_cast<std::size_t>(best);
            }
        };
        template <class Index>
        Cloud Sample(const std::vector<Vec3>& a_points, const std::vector<Index>& a_indices, int a_count, std::uint32_t a_seed, int a_along)
        {
            Cloud out;
            out.along = a_along;
            std::vector<double> sum;
            const std::size_t tris = a_indices.size() / 3;
            sum.reserve(tris);
            double all = 0;
            const auto corner = [&](std::size_t i) { const Vec3& v = a_points[a_indices[i]]; return P{ v.x, v.y, v.z }; };
            for (std::size_t t = 0; t < tris; ++t) {
                const P a = corner(t * 3), b = corner(t * 3 + 1), c = corner(t * 3 + 2);
                const P u{ b[0] - a[0], b[1] - a[1], b[2] - a[2] }, v{ c[0] - a[0], c[1] - a[1], c[2] - a[2] };
                const P x{ u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
                sum.push_back(all += std::sqrt(Dot(x, x)));
            }
            if (!(all > 0)) return out;
            std::uint32_t seed = a_seed;
            const auto next = [&] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };
            std::size_t t = 0;
            for (int k = 0; k < a_count; ++k) {
                const double at = (k + next()) / a_count * all;
                while (t + 1 < tris && sum[t] < at) ++t;
                const double s = std::sqrt(next()), r = next();
                const P a = corner(t * 3), b = corner(t * 3 + 1), c = corner(t * 3 + 2);
                P p;
                for (int i = 0; i < 3; ++i) p[i] = a[i] * (1 - s) + b[i] * s * (1 - r) + c[i] * s * r;
                out.points.push_back(p);
            }
            std::sort(out.points.begin(), out.points.end(), [&](const P& x, const P& y) { return x[a_along] < y[a_along]; });
            return out;
        }
        inline P Reflected(const P& a_p, const P& a_n, double a_d) { const double k = 2 * (Dot(a_p, a_n) - a_d); return { a_p[0] - k * a_n[0], a_p[1] - k * a_n[1], a_p[2] - k * a_n[2] }; }
        // How far a_few, reflected, are from a_many, root mean square: the few per cent a lever or a pin is of a grenade count, as a share of
        // them within some distance wouldn't have them.
        inline double OffOf(const Cloud& a_few, const Cloud& a_many, const P& a_n, double a_d)
        {
            double sum = 0, far = 0;
            for (const P& p : a_few.points) { a_many.Nearest(Reflected(p, a_n, a_d), far); sum += far; }
            return std::sqrt(sum / static_cast<double>(std::max<std::size_t>(a_few.points.size(), 1)));
        }
        // The plane near a_n, a_d that fits best: each point paired with the one nearest its reflection, the worst pairs left out, and the
        // plane that suits the pairs, again.
        inline void Refine(const Cloud& a_few, const Cloud& a_many, P& a_n, double& a_d, int a_rounds)
        {
            struct Pair { double far; P p, q; };
            std::vector<Pair> pairs;
            for (int round = 0; round < a_rounds; ++round) {
                pairs.clear();
                for (const P& p : a_few.points) { Pair x{ 0, p, {} }; x.q = a_many.points[a_many.Nearest(Reflected(p, a_n, a_d), x.far)]; pairs.push_back(x); }
                std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& x, const Pair& y) { return x.far < y.far; });
                pairs.resize(std::max<std::size_t>(pairs.size() * 85 / 100, 1));
                P mp{}, mq{};
                for (const Pair& x : pairs) for (int i = 0; i < 3; ++i) { mp[i] += x.p[i] / static_cast<double>(pairs.size()); mq[i] += x.q[i] / static_cast<double>(pairs.size()); }
                std::array<P, 3> c{};
                for (const Pair& x : pairs)
                    for (int i = 0; i < 3; ++i)
                        for (int j = 0; j < 3; ++j) c[i][j] += (x.p[i] - mp[i]) * (x.q[j] - mq[j]) + (x.p[j] - mp[j]) * (x.q[i] - mq[i]);
                P n = EigenOf(c).vector[0];
                if (Dot(n, a_n) < 0) n = { -n[0], -n[1], -n[2] };
                a_n = n;
                a_d = (Dot(n, mp) + Dot(n, mq)) / 2;
            }
        }
    }

    constexpr double kEndsSwapped = 4;    // units of being off that a plane across the model's long way is charged: it would swap its two ends
    constexpr double kAsGood = 0.05;      // units better than its own x a plane has to be to be taken

    // The plane a model is most nearly the same either side of, from its triangles on the frame its hold places. Not found with no triangles.
    template <class Index>
    Plane PlaneOf(const std::vector<Vec3>& a_points, const std::vector<Index>& a_indices)
    {
        using namespace detail;
        Plane out;
        std::vector<Index> kept;   // the triangles with corners to read
        kept.reserve(a_indices.size());
        Vec3 lo{ 1e9f, 1e9f, 1e9f }, hi{ -1e9f, -1e9f, -1e9f };
        for (std::size_t t = 0; t + 2 < a_indices.size(); t += 3) {
            bool good = true;
            for (int k = 0; k < 3 && good; ++k) {
                const auto i = static_cast<std::size_t>(a_indices[t + k]);
                good = i < a_points.size() && std::isfinite(a_points[i].x) && std::isfinite(a_points[i].y) && std::isfinite(a_points[i].z);
            }
            for (int k = 0; k < 3 && good; ++k) {
                const Vec3& p = a_points[a_indices[t + k]];
                lo = { std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z) };
                hi = { std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z) };
                kept.push_back(a_indices[t + k]);
            }
        }
        if (kept.empty()) return out;
        const Vec3 size = math::Sub(hi, lo);
        const int along = size.x >= size.y && size.x >= size.z ? 0 : size.y >= size.z ? 1 : 2;
        const Cloud many = Sample(a_points, kept, 1600, 1, along), few = Sample(a_points, kept, 240, 2, along);
        const Cloud roughMany = Sample(a_points, kept, 500, 3, along), roughFew = Sample(a_points, kept, 90, 4, along);
        if (many.points.empty()) return out;

        // Its middle, which any plane it's the same either side of goes through, and its long way, if it has one.
        P mid{};
        for (const P& p : many.points) for (int i = 0; i < 3; ++i) mid[i] += p[i] / static_cast<double>(many.points.size());
        std::array<P, 3> spread{};
        for (const P& p : many.points)
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) spread[i][j] += (p[i] - mid[i]) * (p[j] - mid[j]);
        const Eigen shape = EigenOf(spread);
        const bool isLong = shape.value[2] > 1.6 * shape.value[1];
        const auto charge = [&](const P& n) { return isLong && std::fabs(Dot(n, shape.vector[2])) > 0.5 ? kEndsSwapped : 0.0; };

        struct Try { double cost; P n; double d; };
        std::vector<Try> tries;
        const auto rough = [&](const P& n) { const double d = Dot(n, mid); tries.push_back({ OffOf(roughFew, roughMany, n, d) + charge(n), n, d }); };
        for (int i = 0; i < 3; ++i) { P n{}; n[i] = 1; rough(n); }   // its own axes first: the most of them
        for (int i = 0; i < 3; ++i) rough(shape.vector[i]);
        for (int axis = 0; axis < 3; ++axis)
            for (int k = 1; k < 12; ++k) {
                if (k == 6) continue;   // an axis again
                P n{};
                n[(axis + 1) % 3] = std::cos(k * 3.14159265358979 / 12);
                n[(axis + 2) % 3] = std::sin(k * 3.14159265358979 / 12);
                rough(n);
            }
        std::stable_sort(tries.begin(), tries.end(), [](const Try& x, const Try& y) { return x.cost < y.cost; });
        tries.resize(5);
        double floor = 0, far = 0;   // how far apart the two samplings of the one surface are
        for (const P& p : few.points) { many.Nearest(p, far); floor += far; }
        floor = std::sqrt(floor / static_cast<double>(few.points.size()));
        const auto cost = [&](const P& n, double d) { return OffOf(few, many, n, d) + charge(n); };
        Try best{ cost({ 1, 0, 0 }, 0), { 1, 0, 0 }, 0 };   // its x through its origin, as a gun's
        best.cost -= kAsGood;
        for (Try& t : tries) {
            Refine(few, many, t.n, t.d, 5);
            t.cost = cost(t.n, t.d);
            if (t.cost < best.cost) best = t;
        }
        out.n = { static_cast<float>(best.n[0]), static_cast<float>(best.n[1]), static_cast<float>(best.n[2]) };
        out.d = static_cast<float>(best.d);
        out.off = static_cast<float>(std::max(0.0, OffOf(few, many, best.n, best.d) - floor));
        out.found = true;
        return out;
    }
}
