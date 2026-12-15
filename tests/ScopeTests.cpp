#include "ScopeLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }
    using ngvr::math::Vec3;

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
    {   // boxes logged from See-Through Scopes' 4x on the Hunting Rifle
        std::vector<ShapeBox> shapes{
            { { -2.00f, 7.16f, 5.25f }, { 1.28f, 19.28f, 8.49f }, false },
            { { -1.14f, 7.23f, 5.35f }, { 1.14f, 18.71f, 7.63f }, true },    // runs the tube's length (HuntingScopeGlass:0)
            { { -0.91f, 7.24f, 5.59f }, { 0.92f, 7.46f, 7.41f }, true },     // the eyepiece (HuntingScopeGlass:1)
            { { -0.99f, 7.43f, 5.49f }, { 1.00f, 7.43f, 7.48f }, false },
            { { -2.26f, 7.50f, 4.30f }, { 2.10f, 7.86f, 8.72f }, true },     // thin but further forward (Glass:0)
        };
        const Lens l = ChooseLens(shapes, {});
        CHECK(l.found && l.byName);
        CHECK(Near(l.middle.x, 0.005f) && Near(l.middle.y, 7.35f) && Near(l.middle.z, 6.50f));
        CHECK(Near(l.radius, 0.91f));
        CHECK(Near(l.rearY, 7.24f));
    }
    {   // recon screens as logged from the Long Recon Scope's MGScopeThermal.nif on the Assault Rifle
        // the smallest thin screen wins, over a lens shape too; ScreenWarp's ruled out by name (!Warp)
        std::vector<ShapeBox> shapes{
            { { -3.07f, 0.33f, 6.68f }, { 6.21f, 6.70f, 12.38f }, false, false },
            { { -1.27f, 0.85f, 9.68f }, { 1.27f, 0.85f, 11.05f }, false, true },       // the green screen (Screen023:0)
            { { -1.41f, 0.84f, 9.61f }, { 1.41f, 0.84f, 11.12f }, false, true },       // the shape round the green (Screen023:1)
            { { -0.71f, 0.50f, 9.90f }, { 0.71f, 0.50f, 10.80f }, false, false },
            { { -0.90f, 1.00f, 9.50f }, { 0.90f, 1.10f, 11.00f }, true, false },
        };
        const Lens l = ChooseLens(shapes, {});
        CHECK(l.found && l.byScreen && !l.byName);
        CHECK(Near(l.middle.x, 0.0f) && Near(l.middle.y, 0.85f) && Near(l.middle.z, 10.365f));
        CHECK(Near(l.halfWidth, 1.27f) && Near(l.halfHeight, 0.685f) && Near(l.radius, 0.685f));
        std::vector<ShapeBox> thick{ { { -1.6f, -10.5f, 1.5f }, { 1.6f, 6.8f, 4.5f }, false, true } };
        CHECK(!ChooseLens(thick, {}).byScreen);
        // the eye 20 cm (14 units) behind the screen
        const float tanHalf = ScreenTanHalf(l.halfWidth, l.halfHeight, 14.0f, 10.0f);
        CHECK(Near(tanHalf, 1.27f / 14.0f / 10.0f, 1e-5f) && Near(ScreenTanHalf(1, 1, 0.1f, 0.5f), 1.0f));
        const Tangents t = PictureTangents(tanHalf, 392, 397);
        const float field = 0.176f, m = field / tanHalf;   // the eye's tangents as Stereo.cpp has them
        const Crop c = ScreenCrop(l.halfWidth, l.halfHeight, field, t.x * m, t.y * m);
        CHECK(Near(c.x, 1.0f, 1e-4f) && Near(c.y, (0.685f / 1.27f) * (392.0f / 397.0f), 1e-3f));
        float pu = 0, pv = 0;
        SampleScreen(c, 0.0f, 1.0f, pu, pv);
        CHECK(Near(pu, 0.0f, 1e-4f) && Near(pv, 0.5f + 0.5f * c.y, 1e-4f));
        SampleScreen(c, 0.5f, 0.5f, pu, pv);
        CHECK(Near(pu, 0.5f) && Near(pv, 0.5f));
        CHECK(ScreenCrop(0, 0, field, 1, 1).x == 1 && ScreenCrop(1, 1, field, 0, 1).y == 1);
        // fScreenViewDegrees: straight behind, 60 off and 80 off at 75; in front never
        CHECK(FacesScreen({ 0, 0, 10 }, 75) && FacesScreen({ 10 * std::tan(1.047f), 0, 10 }, 75) && !FacesScreen({ 10 * std::tan(1.396f), 0, 10 }, 75));
        CHECK(!FacesScreen({ 0, 0, -1 }, 75));
    }
    {   // the game's Medium Scope, with a turret knob
        std::vector<Vec3> points;
        Tube(points, 2.0f, 24.0f, 6.5f, 1.4f);
        for (float y = 12.0f; y <= 14.0f; y += 0.5f) points.push_back({ -2.0f, y, 6.5f });
        std::vector<ShapeBox> shapes{ { { -2.0f, 2.0f, 5.1f }, { 1.4f, 24.0f, 7.9f }, false } };
        const Lens l = ChooseLens(shapes, points);
        CHECK(l.found && !l.byName);
        CHECK(Near(l.middle.x, 0.0f, 1e-2f) && Near(l.middle.y, 2.0f) && Near(l.middle.z, 6.5f, 1e-2f));   // on the axis, the knob left out
        CHECK(Near(l.radius, 0.75f * 1.4f, 2e-2f));
        shapes.push_back({ { -1.0f, 2.5f, 5.5f }, { 1.0f, 23.0f, 7.5f }, true });
        CHECK(!ChooseLens(shapes, points).byName);
        // [Scope] bFitTube: the box's circle is the tube's, on points all round it, so it stays as it was
        shapes.pop_back();
        const Lens f = ChooseLens(shapes, points, TubeFit{ .on = true });
        CHECK(f.found && !f.byTube && f.ringWays >= TubeFit{}.keepWays);
        CHECK(Near(f.middle.z, l.middle.z) && Near(f.radius, l.radius));
    }
    {   // the plasma rifle's Medium Scope: a tube and the mount's two bolts behind it
        // the rearmost slice takes the bolts and the tube's top together
        std::vector<Vec3> points;
        Tube(points, 0.0f, 10.0f, 4.43f, 1.86f);
        for (const float side : { -3.3f, 3.3f })
            for (float y = -0.4f; y <= 0.0f; y += 0.2f)
                for (int i = 0; i < 12; ++i) {
                    const float a = static_cast<float>(i) * 3.14159265f / 6.0f;
                    points.push_back({ side + 0.4f * std::cos(a), y, 0.4f * std::sin(a) });
                }
        const Lens old = ChooseLens({}, points);
        CHECK(old.found && !old.byTube && old.middle.z < 3.0f && old.radius > 2.4f);   // as the game found it: low, and too big
        const Lens f = ChooseLens({}, points, TubeFit{ .on = true });
        CHECK(f.found && f.byTube && f.ringWays < TubeFit{}.keepWays);
        CHECK(Near(f.middle.x, 0.0f, 1e-2f) && Near(f.middle.y, 0.0f) && Near(f.middle.z, 4.43f, 0.03f));
        CHECK(Near(f.radius, 0.75f * 1.86f, 0.03f));
        CHECK(Near(f.rearRing.z, old.middle.z) && Near(f.rearRadius, old.radius));
        CHECK(!ChooseLens({}, points, TubeFit{ .on = false }).byTube);
    }
    {   // a pipe gun's iron sight: a flat post and notch, no ring anywhere, so RearRing's box stays
        std::vector<Vec3> points;
        for (float x = -0.5f; x <= 0.5f; x += 0.1f)
            for (float z = 0.0f; z <= 1.0f; z += 0.1f) points.push_back({ x, 0.0f, z });
        const Lens f = ChooseLens({}, points, TubeFit{ .on = true });
        CHECK(f.found && !f.byTube);
        CHECK(Near(f.middle.z, ChooseLens({}, points).middle.z));
    }
    {
        CHECK(!ChooseLens({}, {}).found);
    }
    {   // the LAER Tempest's Energy Scope glass, 3.49 by 1.44 and thin: a window
        const std::vector<ShapeBox> shapes{ { { -1.73f, 1.06f, 11.04f }, { 1.76f, 1.40f, 12.48f }, true } };
        const Lens w = ChooseLens(shapes, {}, {}, 1.0f, 0.5f, 0.75f, 1.3f);
        CHECK(w.found && w.byName && w.window);
        CHECK(Near(w.halfWidth, 1.745f) && Near(w.halfHeight, 0.72f) && Near(w.radius, 1.745f));
        const Lens d = ChooseLens(shapes, {}, {}, 1.0f, 0.5f, 0.75f, 1.0f);   // 1: always a disc
        CHECK(d.found && !d.window && Near(d.radius, 0.72f));
        // the laser gun's Reflex Sight's glass, 2.01 by 2.04, is round
        const std::vector<ShapeBox> round{ { { -1.02f, 7.51f, 7.26f }, { 0.99f, 7.64f, 9.30f }, true } };
        CHECK(!ChooseLens(round, {}, {}, 1.0f, 0.5f, 0.75f, 1.3f).window);
    }
    {   // the SA58 ATN 10x (Wana's): a sight base 7 units behind the scope and two tube-long lens shapes
        // the long lens's back is the eyepiece, not a ring at the sight base
        std::vector<Vec3> points;
        for (const float x : { -0.49f, 0.49f })
            for (float y = -6.84f; y <= -3.87f; y += 0.33f)
                for (float z = 5.2f; z <= 6.44f; z += 0.31f) points.push_back({ x, y, z });
        Tube(points, 0.18f, 13.54f, 8.92f, 2.6f);
        const std::vector<ShapeBox> shapes{
            { { -2.06f, -2.22f, 7.12f }, { 2.01f, 0.47f, 11.26f }, false },
            { { -1.09f, 0.62f, 8.34f }, { 1.09f, 12.69f, 10.56f }, true },
            { { -1.09f, 0.33f, 8.37f }, { 1.09f, 13.05f, 10.56f }, true },
            { { -0.49f, -6.84f, 5.20f }, { 0.49f, -3.87f, 6.44f }, false },
        };
        const Lens l = ChooseLens(shapes, points, TubeFit{ .on = true });
        CHECK(l.found && l.byName && l.byLongLens && !l.byTube && l.ringWays < TubeFit{}.keepWays);
        CHECK(Near(l.middle.x, 0.0f) && Near(l.middle.y, 0.33f) && Near(l.middle.z, 9.465f) && Near(l.radius, 1.09f));
        CHECK(Near(l.rearRing.y, -6.84f));
        CHECK(!ChooseLens(shapes, points, TubeFit{ .on = false }).byLongLens);
    }
    {   // the Trijicon AccuPower on the Steyr AUG (Combined Arms): no lens name, the receiver reaching furthest back
        std::vector<Vec3> points;
        for (const float x : { -2.23f, 2.52f })
            for (float y = 8.63f; y <= 10.6f; y += 0.4f)
                for (float z = 0.39f; z <= 5.26f; z += 0.5f) points.push_back({ x, y, z });
        const std::vector<ShapeBox> shapes{
            { { -2.23f, 8.63f, 0.39f }, { 2.52f, 30.07f, 5.26f }, false },
            { { -2.67f, 10.69f, 6.35f }, { 3.12f, 30.18f, 11.10f }, false },
            { { -1.42f, 11.26f, 6.61f }, { 1.43f, 11.35f, 9.45f }, false },   // the glass, a thin disc (AimpointCS:12fa)
            { { -1.18f, 30.02f, 6.86f }, { 1.19f, 30.08f, 9.23f }, false },   // the front glass (AimpointCS:27)
            { { -0.02f, 10.00f, 7.97f }, { 0.02f, 10.00f, 8.02f }, false },   // a dot, too small to be a glass
        };
        const Lens l = ChooseLens(shapes, points, TubeFit{ .on = true });
        CHECK(l.found && l.byDisc && !l.byName && !l.byTube);
        CHECK(Near(l.middle.y, 11.305f) && Near(l.middle.z, 8.03f) && Near(l.radius, 1.42f));
        // sides even about the axis, as TubeRing keeps RearRing's middle across; a ring there wins over the disc
        std::vector<Vec3> withRing;
        for (const float x : { -2.3f, 2.3f })
            for (float y = 8.63f; y <= 10.6f; y += 0.4f)
                for (float z = 0.39f; z <= 5.26f; z += 0.5f) withRing.push_back({ x, y, z });
        Tube(withRing, 8.7f, 12.0f, 8.03f, 1.6f);
        CHECK(!ChooseLens(shapes, withRing, TubeFit{ .on = true }).byDisc);
        CHECK(!DiscByShape({ { { -1.0f, 0.0f, 0.0f }, { 1.0f, 0.05f, 1.0f }, false } }).found);   // 2 by 1
        CHECK(!DiscByShape({ { { -1.0f, 0.0f, 0.0f }, { 1.0f, 0.5f, 2.0f }, false } }).found);    // a quarter as thick as it's wide
    }
    {   // [Scope] fReflexReticleUnits: the laser gun's Reflex Sight's reticles 61 units out; the Holo Sight's ring 0.52 in front
        CHECK(ProjectsReticle({ 60.96f, 60.76f }, 40.0f));
        CHECK(!ProjectsReticle({ 0.52f }, 40.0f) && !ProjectsReticle({}, 40.0f));
        // scopes the user passed: the AUG's SIG Bravo4 20.52, the Tempest's Reticle_Tech 24.94, AS VAL 10x scopes 20.17
        CHECK(!ProjectsReticle({ 20.52f }, 40.0f) && !ProjectsReticle({ 24.94f }, 40.0f) && !ProjectsReticle({ 20.17f }, 40.0f));
        CHECK(!ProjectsReticle({ 60.96f }, 0.0f));   // 0: by magnification alone
    }
    {
        CHECK(Near(PictureTanHalf(20.0f, 4.0f), std::tan(10.0f * 3.14159265f / 180.0f) / 4.0f, 1e-5f));
        CHECK(Near(PictureTanHalf(20.0f, 0.5f), std::tan(10.0f * 3.14159265f / 180.0f), 1e-5f));   // never wider than the eye's own
        const Tangents wide = PictureTangents(0.1f, 400, 200), tall = PictureTangents(0.1f, 200, 400), square = PictureTangents(0.1f, 300, 300);
        CHECK(Near(wide.x, 0.2f) && Near(wide.y, 0.1f) && Near(tall.x, 0.1f) && Near(tall.y, 0.2f) && Near(square.x, 0.1f) && Near(square.y, 0.1f));
    }
    {
        const Axes a = LookAxes({ 0, 2, 0 }, { 0, 0.3f, 1 });
        CHECK(Near(a.forward.y, 1) && Near(a.up.z, 1) && Near(a.up.y, 0) && Near(a.right.x, 1));
        const Axes b = LookAxes({ 1, 1, 0.2f }, { 0, 0, 1 });
        CHECK(Near(ngvr::math::Dot(b.forward, b.up), 0) && Near(ngvr::math::Dot(b.forward, b.right), 0) && Near(ngvr::math::Dot(b.up, b.right), 0));
        CHECK(Near(ngvr::math::Length(b.right), 1) && b.up.z > 0);
    }
    {   // an eye at the origin looking north (+y), up +z, its frustum 1 each way, the disc 10 ahead
        EyeCamera eye{ { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 } };
        float c[4][4];
        CHECK(DiscClip({ 0, 10, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 1.0f, eye, c));
        // top left: 1 left and 1 up at 10 ahead, a tenth of the way to the frustum's edges
        CHECK(Near(c[0][0] / c[0][3], -0.1f) && Near(c[0][1] / c[0][3], 0.1f) && Near(c[0][3], 10));
        CHECK(Near(c[1][0] / c[1][3], 0.1f) && Near(c[2][1] / c[2][3], -0.1f) && Near(c[3][0] / c[3][3], 0.1f) && Near(c[3][1] / c[3][3], -0.1f));
        CHECK(c[0][2] > 0 && c[0][2] < c[0][3]);
        // a lopsided frustum, as an eye's is: the view's middle isn't the picture's
        EyeCamera wide = eye;
        wide.left = -1.15f; wide.right_ = 1.0f;
        CHECK(DiscClip({ 0, 10, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 1.0f, wide, c));
        CHECK(Near((c[0][0] + c[1][0]) / 2 / c[0][3], (0 - (1.0f - 1.15f)) / 2.15f));
        CHECK(!DiscClip({ 0, 10, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, 1.0f, eye, c));
        CHECK(!DiscClip({ 0, -10, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 1.0f, eye, c));
    }
    {
        const EyeOnScope e = EyeOn({ 0, 10, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 4, 0.5f });
        CHECK(Near(e.x, 1) && Near(e.y, 0.5f) && Near(e.z, 6));
    }
    {   // the game's 6x: radius 1.05, the field 20 degrees
        Eyepiece ep;
        ep.radius = 1.05f;
        ep.tanField = ep.tanX = ep.tanY = std::tan(10.0f * 3.14159265f / 180.0f);
        ep.relief = Relief(0, ep.radius, ep.tanField);
        CHECK(Near(ep.relief, 1.05f / 0.17633f, 1e-2f));
        CHECK(Near(Relief(4.0f, ep.radius, ep.tanField), 4.0f));
        ep.pupil = 1.0f; ep.edge = 0.5f;
        const EyeOnScope at{ 0, 0, ep.relief };
        const DiscSample mid = SampleDisc(at, ep, 0, 0);
        CHECK(mid.onDisc && mid.inField && Near(mid.u, 0.5f) && Near(mid.v, 0.5f) && Near(mid.lit, 1));
        const DiscSample rim = SampleDisc(at, ep, 0.99f * ep.radius, 0);
        CHECK(rim.inField && Near(rim.u, 0.5f + 0.5f * 0.99f, 1e-3f) && Near(rim.lit, 1));
        CHECK(Near(SampleDisc(at, ep, 0, 0.5f).v, 0.5f - 0.5f * (0.5f / ep.relief) / ep.tanY));   // up on the disc is up in the picture
        // the same direction from twice as far reads the same place: the picture is at infinity
        const float t = 0.05f;
        const DiscSample nearer = SampleDisc({ 0, 0, 6 }, ep, t * 6, 0), further = SampleDisc({ 0, 0, 12 }, ep, t * 12 - 0.0f, 0);
        CHECK(Near(nearer.u, further.u) && Near(nearer.tx, t));
        // from off the axis, a ray parallel to it reads the picture's middle: the crosshair stays where the scope points
        const DiscSample parallel = SampleDisc({ 0.3f, -0.2f, 6 }, ep, 0.3f, -0.2f);
        CHECK(Near(parallel.u, 0.5f) && Near(parallel.v, 0.5f));
        CHECK(SampleDisc({ 0.8f, 0, ep.relief }, ep, 0, 0).lit > 0 && SampleDisc({ 0.8f, 0, ep.relief }, ep, 0, 0).lit < 1);
        CHECK(AnyLight(at, ep) && AnyLight({ 0.8f, 0, ep.relief }, ep) && !AnyLight({ 2.0f, 0, ep.relief }, ep));
        // the other eye, 6.4 cm (4.5 units) over: nothing, so it sees the gun's own eyepiece
        CHECK(!AnyLight({ -4.5f, 0, ep.relief }, ep));
        // at 3 reliefs back, pupil-plane crossings are 2/3 of the disc's: lit to 0.375, dark from 0.525
        Eyepiece small = ep;
        small.pupil = 0.3f; small.edge = 0.1f;
        const EyeOnScope back{ 0, 0, 3 * ep.relief };
        CHECK(Near(SampleDisc(back, small, 0, 0).lit, 1) && Near(SampleDisc(back, small, 0.37f, 0).lit, 1));
        const DiscSample dark = SampleDisc(back, small, 0.8f, 0);
        CHECK(dark.onDisc && dark.inField && Near(dark.lit, 0));
        CHECK(AnyLight(back, small));
        CHECK(Near(SampleDisc(back, ep, 0.99f * ep.radius, 0).lit, 1));
        CHECK(!AnyLight({ 0, 0, 0 }, ep) && !AnyLight({ 0, 0, -1 }, ep));
        Eyepiece open = ep;
        open.pupil = 1000;
        CHECK(Near(SampleDisc({ 3, 2, 20 }, open, 0, 0).lit, 1) && AnyLight({ 3, 2, 20 }, open));
        // a picture wider than tall: the same tangent reads nearer the middle across than down
        Eyepiece wide = ep;
        wide.tanX = 2 * ep.tanY;
        const DiscSample diag = SampleDisc(at, wide, 0.5f, 0.5f);
        CHECK(Near(diag.u - 0.5f, 0.5f * (0.5f - diag.v)));
    }
    {
        EyeCamera eye{ { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 } };
        float x = 0, y = 0;
        CHECK(DirectionInEye({ 0, 1, 0 }, eye, x, y) && Near(x, 0) && Near(y, 0));
        CHECK(DirectionInEye({ 0.5f, 1, 0.25f }, eye, x, y) && Near(x, 0.5f) && Near(y, 0.25f));
        eye.left = -1.15f;
        CHECK(DirectionInEye({ 0, 1, 0 }, eye, x, y) && Near(x, 0.15f / 2.15f));
        CHECK(!DirectionInEye({ 0, -1, 0 }, eye, x, y));
    }
    {
        std::vector<std::string> names;
        const char* list = "Weaponsmith Extended 2.esp|87E5A: deployed / Magnifier, fallout4.esm|00463f:Lens";
        CHECK(HiddenNodesOf(list, "weaponsmith extended 2.esp|087e5a", names) && names.size() == 2 && names[0] == "deployed" && names[1] == "Magnifier");
        CHECK(HiddenNodesOf(list, "fallout4.esm|463f", names) && names.size() == 3 && names[2] == "Lens");   // added to what's there
        names.clear();
        CHECK(!HiddenNodesOf(list, "fallout4.esm|463e", names) && names.empty());
        CHECK(!HiddenNodesOf("", "fallout4.esm|463f", names) && !HiddenNodesOf("fallout4.esm|463f:", "fallout4.esm|463f", names) && names.empty());
    }
    {
        Vec3 m{ 9, 9, 9 };
        float r = 7;
        const char* list = "fallout4.esm|00463f:1/2/3/4, DLCCoast.esm|37CF3: -1.73/-13.78/5.78/1.1";
        CHECK(EyepieceOf(list, "dlccoast.esm|037cf3", m, r) && Near(m.x, -1.73f) && Near(m.y, -13.78f) && Near(m.z, 5.78f) && Near(r, 1.1f));
        CHECK(EyepieceOf(list, "fallout4.esm|463f", m, r) && Near(m.x, 1) && Near(r, 4));
        m = { 9, 9, 9 };
        r = 7;
        CHECK(!EyepieceOf(list, "dlccoast.esm|037cf4", m, r) && Near(m.x, 9) && Near(r, 7));
        CHECK(!EyepieceOf("", "dlccoast.esm|037cf3", m, r));
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3", "dlccoast.esm|037cf3", m, r) && Near(r, 7));
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3/0", "dlccoast.esm|037cf3", m, r) && Near(r, 7));    // no radius
        float h = 9;
        CHECK(EyepieceOf("dlccoast.esm|037cf3:1/2/3/4/5", "dlccoast.esm|037cf3", m, r, &h) && Near(r, 4) && Near(h, 5));
        CHECK(EyepieceOf(list, "dlccoast.esm|037cf3", m, r, &h) && Near(r, 1.1f) && Near(h, 0));
        r = 7; h = 9;
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3/4/0", "dlccoast.esm|037cf3", m, r, &h) && Near(r, 7) && Near(h, 9));   // no height
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3/4/5/6", "dlccoast.esm|037cf3", m, r, &h) && Near(r, 7));
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3/4/", "dlccoast.esm|037cf3", m, r, &h) || Near(h, 0));                  // a trailing slash: four
    }
    {   // a window, as Weaponsmith Extended 2's Holo Sight (2.5x) has: no field stop
        Eyepiece ep;
        ep.window = true;
        ep.halfWidth = 1.1f; ep.halfHeight = 0.82f;
        ep.radius = 1.1f;
        ep.tanField = std::tan(10.0f * 3.14159265f / 180.0f);
        ep.tanX = ep.tanY = ep.tanField;
        ep.relief = Relief(0, ep.radius, ep.tanField);
        ep.pupil = 1.0f; ep.edge = 0.75f;
        const EyeOnScope eye{ 0, 0, 19 };
        // its corner is on it though a disc of its half width wouldn't be; above its top isn't
        const DiscSample corner = SampleDisc(eye, ep, 1.05f, 0.8f), above = SampleDisc(eye, ep, 0, 0.9f);
        CHECK(corner.onDisc && corner.inField && !above.onDisc);
        CHECK(1.05f * 1.05f + 0.8f * 0.8f > ep.radius * ep.radius && 0.9f < ep.radius);
        const DiscSample mid = SampleDisc(eye, ep, 0, 0);
        CHECK(Near(mid.u, 0.5f) && Near(mid.v, 0.5f) && mid.inField);
        // from 4 units back its edge is past the picture's own, which is the field's edge; from 19 it isn't
        CHECK(!SampleDisc({ 0, 0, 4 }, ep, 1.05f, 0).inField && SampleDisc(eye, ep, 1.05f, 0).inField);
        CHECK(AnyLight(eye, ep) && !AnyLight({ -4.5f, 0, ep.relief }, ep));
    }
    {   // the Holo Sight's TritiumDot016:0 before its window's eyepiece
        ShapeBox box{ { -0.21f, 8.0f, 8.67f }, { 0.39f, 8.0f, 9.29f } };
        ReticleShape r;
        CHECK(ReticleFrom(box, { 0.10f, 7.48f, 8.95f }, r) && Near(r.halfX, 0.30f) && Near(r.halfY, 0.31f) && Near(r.ahead, 0.52f));
        CHECK(!ReticleFrom({ { -0.3f, 7.0f, 8.6f }, { 0.3f, 8.0f, 9.3f } }, { 0, 7.48f, 9 }, r));   // a block, not a flat square
        CHECK(!ReticleFrom(box, { 0.10f, 9.6f, 8.95f }, r));                                      // more than a unit behind the eyepiece
        float u = 0, v = 0;
        SampleReticle(r, 19, 0, 0, u, v);
        CHECK(Near(u, 0.5f) && Near(v, 0.5f));
        SampleReticle(r, 19, r.halfX / (19 + r.ahead), 0, u, v);
        CHECK(Near(u, 1) && Near(v, 0.5f));
        SampleReticle(r, 19, 0, 0.5f * r.halfY / (19 + r.ahead), u, v);
        CHECK(Near(v, 0.25f));
        // twice as far back, the same tangent reads further out: it looks smaller, as the model's shape does
        float u2 = 0, v2 = 0;
        SampleReticle(r, 38, r.halfX / (19 + r.ahead), 0, u2, v2);
        CHECK(u2 > 1.4f);
    }
    std::printf("ScopeTests passed\n");
    return 0;
}
