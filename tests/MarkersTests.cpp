// MarkersTests.cpp - a floating marker, projected through the overlay's frustum, lands on the overlay where its target is.
#include "MarkersLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::markers;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
#define NEAR(a, b, tol) (std::fabs((a) - (b)) <= (tol))

namespace
{
    struct V { float x, y, z; };
    float Dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    V Add(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    V Mul(V a, float k) { return { a.x * k, a.y * k, a.z * k }; }

    // A camera's worldToCam as Gamebryo builds it: rows from its right, up and forward and its frustum.
    void Camera(V a_eye, V a_right, V a_up, V a_dir, const Frustum& f, float m[4][4])
    {
        const float n = 10, far = 100000;
        const V r0 = Mul(Add(Mul(a_right, 2), Mul(a_dir, -(f.right + f.left))), 1 / (f.right - f.left));
        const V r1 = Mul(Add(Mul(a_up, 2), Mul(a_dir, -(f.top + f.bottom))), 1 / (f.top - f.bottom));
        const V r2 = Mul(a_dir, (far + n) / (far - n));
        const V rows[4]{ r0, r1, r2, a_dir };
        const float shift[4]{ -Dot(r0, a_eye), -Dot(r1, a_eye), -Dot(r2, a_eye) - 2 * far * n / (far - n), -Dot(a_dir, a_eye) };
        for (int i = 0; i < 4; ++i) { m[i][0] = rows[i].x; m[i][1] = rows[i].y; m[i][2] = rows[i].z; m[i][3] = shift[i]; }
    }
}

int main()
{
    // The game's axes: forward +y, right +x, up +z, turned 30 degrees about up; the camera 1000 units from the origin.
    const float a = 0.5236f;
    const V right{ std::cos(a), -std::sin(a), 0 }, dir{ std::sin(a), std::cos(a), 0 }, up{ 0, 0, 1 }, eye{ 1000, -500, 300 };
    const Frustum whole{ -1.5f, 1.4f, 1.3f, -1.45f };   // the whole view the camera holds between renders
    float m[4][4];
    Camera(eye, right, up, dir, whole, m);

    {   // The camera's rows are square when read with its own frustum, and not with another.
        float axes[6];
        Axes(m, whole, axes);
        CHECK(AxesSquare(axes, 1e-4f));
        Axes(m, Frustum{ -1.2f, 1.2f, 1.0f, -1.0f }, axes);
        CHECK(!AxesSquare(axes, 0.01f));
    }

    // A Quest-like eye: tangents uneven, the image taller than wide; the overlay at 0.6 of its width, a little right and up.
    const math::EyeTangents e{ -1.39f, 1.24f, 1.20f, -1.47f };
    const float ew = 2000, eh = 2100, scale = 0.6f, offX = 0.02f, offY = -0.05f, sw = 1280, sh = 720;
    const Frustum overlay = OverlayFrustum(e, ew, eh, scale, offX, offY, sw, sh);
    CHECK(overlay.left < 0 && overlay.right > 0 && overlay.top > 0 && overlay.bottom < 0);
    float o[4][4];
    Refrustum(m, whole, overlay, o);

    // Directions across the overlay: projected through it, then drawn as Stereo.cpp's overlay draws the layer, each lands on the eye's
    // own pixel for it.
    const auto centre = math::PointAheadInEye(e, 0, 0);
    const float w = ew * scale, h = w * sh / sw;
    for (const float tx : { -0.3f, 0.0f, 0.25f, 0.4f })
        for (const float ty : { -0.15f, 0.0f, 0.2f }) {
            const float dist = 5000;
            const V p = Add(eye, Add(Mul(dir, dist), Add(Mul(right, tx * dist), Mul(up, ty * dist))));
            const float pt[3]{ p.x, p.y, p.z };
            float x, y, z;
            CHECK(Project(o, pt, x, y, z));
            CHECK(z > 0);
            const float overlayX = centre.u * ew - w * 0.5f + offX * ew + x * w;
            const float overlayY = centre.v * eh - h * 0.5f + offY * eh + (1 - y) * h;
            const float eyeX = ew * (tx - e.left) / (e.right - e.left), eyeY = eh * (e.up - ty) / (e.up - e.down);
            CHECK(NEAR(overlayX, eyeX, 0.5f));
            CHECK(NEAR(overlayY, eyeY, 0.5f));
        }

    {   // Behind the camera stays behind, so the game still hides it.
        const V p = Add(eye, Mul(dir, -3000));
        const float pt[3]{ p.x, p.y, p.z };
        float x, y, z;
        CHECK(Project(o, pt, x, y, z) && z < 0);
    }
    {   // The same direction projects to the same place from the camera's own frustum as the eye: through the whole view it's elsewhere.
        const V p = Add(eye, Add(Mul(dir, 4000), Mul(right, 1600)));
        const float pt[3]{ p.x, p.y, p.z };
        float x0, y0, z0, x1, y1, z1;
        Project(m, pt, x0, y0, z0);
        Project(o, pt, x1, y1, z1);
        CHECK(!NEAR(x0, x1, 0.05f));
        CHECK(NEAR(x0, (0.4f - whole.left) / (whole.right - whole.left), 1e-4f));
    }
    {   // Two eyes averaged sit between them.
        const Frustum one = OverlayFrustum(e, ew, eh, scale, 0, 0, sw, sh);
        const Frustum other = OverlayFrustum(math::EyeTangents{ -1.24f, 1.39f, 1.20f, -1.47f }, ew, eh, scale, 0, 0, sw, sh);
        const Frustum both = Average(one, other);
        CHECK(NEAR(both.left, -both.right, 1e-5f));
    }
    std::printf("MarkersTests passed\n");
    return 0;
}
