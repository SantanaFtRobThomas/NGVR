#pragma once
// The sums behind [Stereo] bBorrowRightEye, kept free of the game and of D3D so they can be tested.
//
// The right eye takes from the left eye the pixels the left eye saw. The left eye's depth says where each of its pixels is; one matrix
// takes that pixel, in the left eye's clip space, to the right eye's, and the same in reverse finds what to sample. The renderer's
// matrices are row major for row vectors (v * M), depth 0 at the near plane and 1 at infinity, and its view-projection leaves out the
// camera's position: it takes a point relative to the eye.
#include <algorithm>
#include <array>
#include <cmath>

namespace ngvr::borrow
{
    using Mat4 = std::array<double, 16>;   // row major, for row vectors: element (row r, column c) at r * 4 + c

    inline Mat4 Identity() { return { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }; }

    inline Mat4 FromFloats(const float* a_m)
    {
        Mat4 m{};
        for (int i = 0; i < 16; ++i) m[i] = a_m[i];
        return m;
    }

    inline Mat4 Mul(const Mat4& a_a, const Mat4& a_b)
    {
        Mat4 m{};
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c) {
                double s = 0;
                for (int k = 0; k < 4; ++k) s += a_a[r * 4 + k] * a_b[k * 4 + c];
                m[r * 4 + c] = s;
            }
        return m;
    }

    // Gauss-Jordan with partial pivoting. False if the matrix is singular.
    inline bool Invert(const Mat4& a_m, Mat4& a_out)
    {
        double a[4][8];
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 8; ++c) a[r][c] = c < 4 ? a_m[r * 4 + c] : (c - 4 == r ? 1.0 : 0.0);
        for (int c = 0; c < 4; ++c) {
            int pivot = c;
            for (int r = c + 1; r < 4; ++r)
                if (std::fabs(a[r][c]) > std::fabs(a[pivot][c])) pivot = r;
            if (std::fabs(a[pivot][c]) < 1e-12) return false;
            if (pivot != c)
                for (int k = 0; k < 8; ++k) std::swap(a[c][k], a[pivot][k]);
            const double inv = 1.0 / a[c][c];
            for (int k = 0; k < 8; ++k) a[c][k] *= inv;
            for (int r = 0; r < 4; ++r) {
                if (r == c) continue;
                const double f = a[r][c];
                if (f != 0)
                    for (int k = 0; k < 8; ++k) a[r][k] -= f * a[c][k];
            }
        }
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c) a_out[r * 4 + c] = a[r][c + 4];
        return true;
    }

    // Moves a point by (x, y, z), for row vectors.
    inline Mat4 Translation(double a_x, double a_y, double a_z)
    {
        Mat4 m = Identity();
        m[12] = a_x; m[13] = a_y; m[14] = a_z;
        return m;
    }

    // A point in one eye's clip space, as (x, y, depth, 1) in normalised device coordinates, to the other eye's clip space: undo the
    // first eye's view-projection, which gives the point relative to that eye; move it to be relative to the other eye; apply that
    // eye's view-projection. False if the first view-projection can't be undone.
    inline bool EyeToEye(const float* a_viewProjFrom, const float* a_posFrom, const float* a_viewProjTo, const float* a_posTo, Mat4& a_out)
    {
        Mat4 inv{};
        if (!Invert(FromFloats(a_viewProjFrom), inv)) return false;
        const Mat4 move = Translation(static_cast<double>(a_posFrom[0]) - a_posTo[0], static_cast<double>(a_posFrom[1]) - a_posTo[1], static_cast<double>(a_posFrom[2]) - a_posTo[2]);
        a_out = Mul(Mul(inv, move), FromFloats(a_viewProjTo));
        return true;
    }

    struct Ndc
    {
        double x = 0, y = 0, depth = 0;
        bool   ok = false;   // in front of the eye
    };

    inline Ndc Apply(const Mat4& a_m, double a_x, double a_y, double a_depth)
    {
        const double v[4]{ a_x, a_y, a_depth, 1.0 };
        double o[4]{};
        for (int c = 0; c < 4; ++c)
            for (int k = 0; k < 4; ++k) o[c] += v[k] * a_m[k * 4 + c];
        Ndc n;
        n.ok = o[3] > 1e-12;
        if (n.ok) { n.x = o[0] / o[3]; n.y = o[1] / o[3]; n.depth = o[2] / o[3]; }
        return n;
    }

    // The depth a projection gives a point a_z units along the view, and the reverse: the clip z is P22 z + P32 and w is P23 z.
    inline double DepthAt(const float* a_proj, double a_z) { return (a_proj[10] * a_z + a_proj[14]) / (a_proj[11] * a_z); }
    inline double ViewZ(const float* a_proj, double a_depth) { return a_proj[14] / (a_depth * a_proj[11] - a_proj[10]); }

    // Where, in pixels of an a_width x a_height eye, something at the centre of the first eye's view and a_depth deep lands in the other eye,
    // less where it was: x to the right, y down.
    struct Shift
    {
        double x = 0, y = 0;
        bool   ok = false;
    };
    inline Shift ShiftAt(const Mat4& a_eyeToEye, double a_depth, int a_width, int a_height)
    {
        const Ndc n = Apply(a_eyeToEye, 0.0, 0.0, a_depth);
        Shift s;
        s.ok = n.ok;
        if (n.ok) { s.x = n.x * 0.5 * a_width; s.y = -n.y * 0.5 * a_height; }
        return s;
    }

    // The first person draws at its own depth, too near to say where it is, so the right eye can't borrow there and the left eye's
    // first person can't say where the right eye's will be. What can be said: something the left eye saw from a_zNear units out to
    // infinity lands in the right eye between these shifts. The right eye draws for itself every pixel in its rows, from the left eye's
    // first person's leftmost column plus `left` to its rightmost plus `right`, and `rows` rows either side.
    struct Zone
    {
        int  left = 0, right = 0, rows = 0;
        bool ok = false;
    };
    inline Zone FirstPersonZone(const Mat4& a_eyeToEye, const float* a_projFrom, double a_zNear, int a_width, int a_height, int a_margin)
    {
        const Shift nearShift = ShiftAt(a_eyeToEye, DepthAt(a_projFrom, a_zNear), a_width, a_height);
        const Shift farShift = ShiftAt(a_eyeToEye, 1.0, a_width, a_height);
        Zone z;
        z.ok = nearShift.ok && farShift.ok;
        if (!z.ok) return z;
        z.left = static_cast<int>(std::floor(std::min(nearShift.x, farShift.x))) - a_margin;
        z.right = static_cast<int>(std::ceil(std::max(nearShift.x, farShift.x))) + a_margin;
        z.rows = static_cast<int>(std::ceil(std::max(std::fabs(nearShift.y), std::fabs(farShift.y)) - 0.01)) + a_margin;   // the float matrices' rounding isn't a row
        return z;
    }

    // [Stereo] bBorrowEdgeParts. The left eye can't say where the right eye's first person is past the left eye's right edge: a blade held
    // up and out to the right is seen there by the right eye alone, in rows the left eye's first person never reaches. So the parts are
    // found where they're drawn, as balls, and put through the right eye.
    struct EyeView
    {
        double at[3]{}, forward[3]{ 0, 1, 0 }, up[3]{ 0, 0, 1 }, right[3]{ 1, 0, 0 };
        double left = -1, rightTan = 1, top = 1, bottom = -1;   // the frustum's tangents
    };
    struct Ball
    {
        double c[3]{};
        double r = 0;
    };
    struct RowSpan
    {
        int first = 1, last = 0;   // none: the first after the last
        bool Any() const { return first <= last; }
    };

    // The rows of an a_width by a_height eye that any ball's picture spans, a_rowsEither more either side, counting only the balls whose
    // picture reaches column a_fromColumn or further right. A ball's picture is bounded, not traced: its tangents can't go past the
    // nearest and furthest of it. What's nearer the eye than a_nearest, the near plane, isn't drawn, so a ball reaching past it counts
    // from there: an elbow beside the head, behind the eye, is no part of the picture.
    inline RowSpan EdgeRows(const Ball* a_balls, int a_count, const EyeView& a_eye, int a_width, int a_height, int a_fromColumn, int a_rowsEither,
        double a_nearest = 1.0)
    {
        RowSpan span;
        if (a_width <= 0 || a_height <= 0 || a_eye.rightTan <= a_eye.left || a_eye.top <= a_eye.bottom) return span;
        auto dot = [](const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
        for (int i = 0; i < a_count; ++i) {
            const Ball& b = a_balls[i];
            if (!(b.r >= 0)) continue;
            const double d[3]{ b.c[0] - a_eye.at[0], b.c[1] - a_eye.at[1], b.c[2] - a_eye.at[2] };
            const double x = dot(d, a_eye.right), y = dot(d, a_eye.up), z = dot(d, a_eye.forward), r = b.r;
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) continue;
            if (z + r < a_nearest) continue;   // all of it nearer than the near plane, or behind the eye
            const double zNear = std::max(z - r, a_nearest), zFar = z + r;
            const double xMost = (x + r) / (x + r > 0 ? zNear : zFar);
            const double yMost = (y + r) / (y + r > 0 ? zNear : zFar);
            const double yLeast = (y - r) / (y - r < 0 ? zNear : zFar);
            const double column = (xMost - a_eye.left) / (a_eye.rightTan - a_eye.left) * a_width;
            if (column < a_fromColumn) continue;
            const double span_ = a_eye.top - a_eye.bottom;
            const double top = (a_eye.top - yMost) / span_ * a_height, bottom = (a_eye.top - yLeast) / span_ * a_height;
            if (bottom < 0 || top > a_height) continue;
            const int first = std::max(0, static_cast<int>(std::floor(top)) - a_rowsEither);
            const int last = std::min(a_height - 1, static_cast<int>(std::ceil(bottom)) + a_rowsEither);
            if (!span.Any()) span = { first, last };
            else { span.first = std::min(span.first, first); span.last = std::max(span.last, last); }
        }
        return span;
    }

    // A box, from a_lo to a_hi on its own frame, as balls that hold all of it: cut along its longest side into pieces no longer than
    // its second longest, at most a_most, each piece's ball round its corners. A blade's ball is then about its width, where one ball
    // round it all would be half its length. The count made.
    inline int BoxBalls(const double a_lo[3], const double a_hi[3], Ball* a_out, int a_most)
    {
        if (a_most <= 0) return 0;
        double size[3]{};
        for (int i = 0; i < 3; ++i) { size[i] = a_hi[i] - a_lo[i]; if (!(size[i] >= 0)) return 0; }
        int longest = 0;
        for (int i = 1; i < 3; ++i) if (size[i] > size[longest]) longest = i;
        double second = 0;
        for (int i = 0; i < 3; ++i) if (i != longest) second = std::max(second, size[i]);
        int n = second > 0 ? static_cast<int>(std::ceil(size[longest] / second - 1e-9)) : a_most;
        n = std::clamp(n, 1, a_most);
        const double piece = size[longest] / n;
        double half[3]{ size[0] / 2, size[1] / 2, size[2] / 2 };
        half[longest] = piece / 2;
        const double r = std::sqrt(half[0] * half[0] + half[1] * half[1] + half[2] * half[2]);
        for (int k = 0; k < n; ++k) {
            Ball& b = a_out[k];
            for (int i = 0; i < 3; ++i) b.c[i] = (a_lo[i] + a_hi[i]) / 2;
            b.c[longest] = a_lo[longest] + piece * (k + 0.5);
            b.r = r;
        }
        return n;
    }
}
