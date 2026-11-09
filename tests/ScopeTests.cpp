// ScopeTests.cpp - the scope's eyepiece on the gun, and its picture's angles.
#include "ScopeLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }
    using ngvr::math::Vec3;

    // A tube along y from a_from to a_to, round the axis at x 0, z a_axisZ, of radius a_r: rings of points.
    void Tube(std::vector<Vec3>& a_points, float a_from, float a_to, float a_axisZ, float a_r)
    {
        for (float y = a_from; y <= a_to + 1e-4f; y += 0.25f)
            for (int i = 0; i < 16; ++i) {
                const float a = static_cast<float>(i) * 3.14159265f / 8.0f;
                a_points.push_back({ a_r * std::cos(a), y, a_axisZ + a_r * std::sin(a) });
            }
    }
}

int main()
{
    using namespace ngvr::scope;
    {   // See-Through Scopes' 4x on the Hunting Rifle, as scp1 logged it: the lens shapes and the thin back glass among them
        std::vector<ShapeBox> shapes{
            { { -2.00f, 7.16f, 5.25f }, { 1.28f, 19.28f, 8.49f }, false },   // HuntingScope:0
            { { -1.14f, 7.23f, 5.35f }, { 1.14f, 18.71f, 7.63f }, true },    // HuntingScopeGlass:0, the tube's length
            { { -0.91f, 7.24f, 5.59f }, { 0.92f, 7.46f, 7.41f }, true },     // HuntingScopeGlass:1, the eyepiece
            { { -0.99f, 7.43f, 5.49f }, { 1.00f, 7.43f, 7.48f }, false },    // ScopeFade:0
            { { -2.26f, 7.50f, 4.30f }, { 2.10f, 7.86f, 8.72f }, true },     // Glass:0, thin but further forward
        };
        const Lens l = ChooseLens(shapes, {});
        CHECK(l.found && l.byName);
        CHECK(Near(l.middle.x, 0.005f) && Near(l.middle.y, 7.35f) && Near(l.middle.z, 6.50f));
        CHECK(Near(l.radius, 0.91f));
    }
    {   // the game's Medium Scope: no lens shape, a tube from y 2 to 24 round z 6.5, a turret knob out to x -2 halfway along
        std::vector<Vec3> points;
        Tube(points, 2.0f, 24.0f, 6.5f, 1.4f);
        for (float y = 12.0f; y <= 14.0f; y += 0.5f) points.push_back({ -2.0f, y, 6.5f });
        std::vector<ShapeBox> shapes{ { { -2.0f, 2.0f, 5.1f }, { 1.4f, 24.0f, 7.9f }, false } };
        const Lens l = ChooseLens(shapes, points);
        CHECK(l.found && !l.byName);
        CHECK(Near(l.middle.x, 0.0f, 1e-2f) && Near(l.middle.y, 2.0f) && Near(l.middle.z, 6.5f, 1e-2f));   // on the axis, the knob left out
        CHECK(Near(l.radius, 0.75f * 1.4f, 2e-2f));
        // a lens shape too thick to be the eyepiece is passed over for the ring
        shapes.push_back({ { -1.0f, 2.5f, 5.5f }, { 1.0f, 23.0f, 7.5f }, true });
        CHECK(!ChooseLens(shapes, points).byName);
    }
    {   // nothing at all
        CHECK(!ChooseLens({}, {}).found);
    }
    {   // the picture's angle: 20 degrees at the eye, 4 times: a ray 10 degrees off the axis sees 10/4 off it, as tangents
        CHECK(Near(PictureTanHalf(20.0f, 4.0f), std::tan(10.0f * 3.14159265f / 180.0f) / 4.0f, 1e-5f));
        CHECK(Near(PictureTanHalf(20.0f, 0.5f), std::tan(10.0f * 3.14159265f / 180.0f), 1e-5f));   // never wider than the eye's own
        const Tangents wide = PictureTangents(0.1f, 400, 200), tall = PictureTangents(0.1f, 200, 400), square = PictureTangents(0.1f, 300, 300);
        CHECK(Near(wide.x, 0.2f) && Near(wide.y, 0.1f) && Near(tall.x, 0.1f) && Near(tall.y, 0.2f) && Near(square.x, 0.1f) && Near(square.y, 0.1f));
    }
    {   // the camera's axes: along the barrel, up made square to it, right-handed like the game's frame
        const Axes a = LookAxes({ 0, 2, 0 }, { 0, 0.3f, 1 });
        CHECK(Near(a.forward.y, 1) && Near(a.up.z, 1) && Near(a.up.y, 0) && Near(a.right.x, 1));
        const Axes b = LookAxes({ 1, 1, 0.2f }, { 0, 0, 1 });
        CHECK(Near(ngvr::math::Dot(b.forward, b.up), 0) && Near(ngvr::math::Dot(b.forward, b.right), 0) && Near(ngvr::math::Dot(b.up, b.right), 0));
        CHECK(Near(ngvr::math::Length(b.right), 1) && b.up.z > 0);
    }
    {   // the disc in an eye's clip space: an eye at the origin looking north (+y), up +z, its frustum 1 each way, the disc 10 ahead
        EyeCamera eye{ { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 } };
        float c[4][4];
        CHECK(DiscClip({ 0, 10, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 1.0f, eye, c));
        // top left: 1 left and 1 up at 10 ahead, a tenth of the way to the frustum's edges; w the distance
        CHECK(Near(c[0][0] / c[0][3], -0.1f) && Near(c[0][1] / c[0][3], 0.1f) && Near(c[0][3], 10));
        CHECK(Near(c[1][0] / c[1][3], 0.1f) && Near(c[2][1] / c[2][3], -0.1f) && Near(c[3][0] / c[3][3], 0.1f) && Near(c[3][1] / c[3][3], -0.1f));
        CHECK(c[0][2] > 0 && c[0][2] < c[0][3]);
        // a frustum off to one side, as an eye's is: the middle of the view isn't the middle of the picture
        EyeCamera wide = eye;
        wide.left = -1.15f; wide.right_ = 1.0f;
        CHECK(DiscClip({ 0, 10, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 1.0f, wide, c));
        CHECK(Near((c[0][0] + c[1][0]) / 2 / c[0][3], (0 - (1.0f - 1.15f)) / 2.15f));
        // from in front of the eyepiece, looking back at it: nothing
        CHECK(!DiscClip({ 0, 10, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, 1.0f, eye, c));
        // behind the eye: nothing
        CHECK(!DiscClip({ 0, -10, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 1.0f, eye, c));
    }
    std::printf("ScopeTests passed\n");
    return 0;
}
