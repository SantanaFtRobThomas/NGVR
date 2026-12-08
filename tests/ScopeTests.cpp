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
        CHECK(Near(l.rearY, 7.24f));   // [Scope] bLensRearFace: its back
    }
    {   // [Scope] sScreenShapes: a recon scope's screens, the Long Recon Scope's on the Assault Rifle as rsn1 logged them (MGScopeThermal.nif:
        // Screen023:0, the green, and Screen023:1 round it), and See-Through Scopes' ScreenWarp, ruled out by name (!Warp), so not a screen
        // here: the smallest thin screen wins, over a lens shape too.
        std::vector<ShapeBox> shapes{
            { { -3.07f, 0.33f, 6.68f }, { 6.21f, 6.70f, 12.38f }, false, false },      // MGThermalScope:0
            { { -1.27f, 0.85f, 9.68f }, { 1.27f, 0.85f, 11.05f }, false, true },       // Screen023:0
            { { -1.41f, 0.84f, 9.61f }, { 1.41f, 0.84f, 11.12f }, false, true },       // Screen023:1
            { { -0.71f, 0.50f, 9.90f }, { 0.71f, 0.50f, 10.80f }, false, false },      // ScreenWarp:0
            { { -0.90f, 1.00f, 9.50f }, { 0.90f, 1.10f, 11.00f }, true, false },       // a glass
        };
        const Lens l = ChooseLens(shapes, {});
        CHECK(l.found && l.byScreen && !l.byName);
        CHECK(Near(l.middle.x, 0.0f) && Near(l.middle.y, 0.85f) && Near(l.middle.z, 10.365f));
        CHECK(Near(l.halfWidth, 1.27f) && Near(l.halfHeight, 0.685f) && Near(l.radius, 0.685f));
        // a screen as thick as the body isn't one
        std::vector<ShapeBox> thick{ { { -1.6f, -10.5f, 1.5f }, { 1.6f, 6.8f, 4.5f }, false, true } };
        CHECK(!ChooseLens(thick, {}).byScreen);
        // the picture: ScreenTanHalf puts the longer side at the magnification for the eye 20 cm (14 units) behind; ScreenCrop shows
        // all of its width and the screen's share of its height, a square picture of it.
        const float tanHalf = ScreenTanHalf(l.halfWidth, l.halfHeight, 14.0f, 10.0f);
        CHECK(Near(tanHalf, 1.27f / 14.0f / 10.0f, 1e-5f) && Near(ScreenTanHalf(1, 1, 0.1f, 0.5f), 1.0f));
        const Tangents t = PictureTangents(tanHalf, 392, 397);
        const float field = 0.176f, m = field / tanHalf;   // Stereo.cpp's tangents at the eye
        const Crop c = ScreenCrop(l.halfWidth, l.halfHeight, field, t.x * m, t.y * m);
        CHECK(Near(c.x, 1.0f, 1e-4f) && Near(c.y, (0.685f / 1.27f) * (392.0f / 397.0f), 1e-3f));
        float pu = 0, pv = 0;
        SampleScreen(c, 0.0f, 1.0f, pu, pv);
        CHECK(Near(pu, 0.0f, 1e-4f) && Near(pv, 0.5f + 0.5f * c.y, 1e-4f));
        SampleScreen(c, 0.5f, 0.5f, pu, pv);
        CHECK(Near(pu, 0.5f) && Near(pv, 0.5f));
        CHECK(ScreenCrop(0, 0, field, 1, 1).x == 1 && ScreenCrop(1, 1, field, 0, 1).y == 1);   // no screen, no picture size: all of it
        // fScreenViewDegrees: straight behind, 60 off and 80 off at 75; in front never
        CHECK(FacesScreen({ 0, 0, 10 }, 75) && FacesScreen({ 10 * std::tan(1.047f), 0, 10 }, 75) && !FacesScreen({ 10 * std::tan(1.396f), 0, 10 }, 75));
        CHECK(!FacesScreen({ 0, 0, -1 }, 75));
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
        // [Scope] bFitTube: the box's circle is the tube's, on points all round it, so it stays as it was
        shapes.pop_back();
        const Lens f = ChooseLens(shapes, points, TubeFit{ .on = true });
        CHECK(f.found && !f.byTube && f.ringWays >= TubeFit{}.keepWays);
        CHECK(Near(f.middle.z, l.middle.z) && Near(f.radius, l.radius));
    }
    {   // the plasma rifle's Medium Scope: a tube from y 0 round z 4.43 of radius 1.86, and the mount's two bolts behind it, out at
        // x 3.3 and z 0, from y -0.4. RearRing's slice takes the bolts and the tube's top together.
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
        // off, it's RearRing's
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
    {   // nothing at all
        CHECK(!ChooseLens({}, {}).found);
    }
    {   // [Scope] fLensWindowAspect: the LAER Tempest's Energy Scope, Glass:0 3.49 by 1.44 and thin, as kte1 logged it: a window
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
    {   // Wana's SA58 ATN 10x, as kze1 logged it: the receiver's sight base under the scope's node 7 units behind the scope (two plates, no
        // ring), and two lens shapes the tube's length. The long lens's back is the eyepiece, not a ring at the sight base.
        std::vector<Vec3> points;
        for (const float x : { -0.49f, 0.49f })
            for (float y = -6.84f; y <= -3.87f; y += 0.33f)
                for (float z = 5.2f; z <= 6.44f; z += 0.31f) points.push_back({ x, y, z });
        Tube(points, 0.18f, 13.54f, 8.92f, 2.6f);
        const std::vector<ShapeBox> shapes{
            { { -2.06f, -2.22f, 7.12f }, { 2.01f, 0.47f, 11.26f }, false },   // fnfal_scp_atn_x_rubber
            { { -1.09f, 0.62f, 8.34f }, { 1.09f, 12.69f, 10.56f }, true },    // fnfal_scp_atn_x_lens_back
            { { -1.09f, 0.33f, 8.37f }, { 1.09f, 13.05f, 10.56f }, true },    // fnfal_scp_atn_x_lens
            { { -0.49f, -6.84f, 5.20f }, { 0.49f, -3.87f, 6.44f }, false },   // fnfal_body_receiver_sightsbase
        };
        const Lens l = ChooseLens(shapes, points, TubeFit{ .on = true });
        CHECK(l.found && l.byName && l.byLongLens && !l.byTube && l.ringWays < TubeFit{}.keepWays);
        CHECK(Near(l.middle.x, 0.0f) && Near(l.middle.y, 0.33f) && Near(l.middle.z, 9.465f) && Near(l.radius, 1.09f));
        CHECK(Near(l.rearRing.y, -6.84f));
        // bFitTube off: as before, the back of the scope
        CHECK(!ChooseLens(shapes, points, TubeFit{ .on = false }).byLongLens);
    }
    {   // Combined Arms' Trijicon AccuPower on the Steyr AUG, as kau1 logged it: no lens name, the AUG's receiver under the scope's node
        // reaching furthest back (its sides, no ring), the glass AimpointCS:12fa a thin disc, the front one AimpointCS:27, and a glowing dot.
        std::vector<Vec3> points;
        for (const float x : { -2.23f, 2.52f })
            for (float y = 8.63f; y <= 10.6f; y += 0.4f)
                for (float z = 0.39f; z <= 5.26f; z += 0.5f) points.push_back({ x, y, z });
        const std::vector<ShapeBox> shapes{
            { { -2.23f, 8.63f, 0.39f }, { 2.52f, 30.07f, 5.26f }, false },    // receiver_A3
            { { -2.67f, 10.69f, 6.35f }, { 3.12f, 30.18f, 11.10f }, false },  // AccuPower_Cylinder
            { { -1.42f, 11.26f, 6.61f }, { 1.43f, 11.35f, 9.45f }, false },   // AimpointCS:12fa
            { { -1.18f, 30.02f, 6.86f }, { 1.19f, 30.08f, 9.23f }, false },   // AimpointCS:27
            { { -0.02f, 10.00f, 7.97f }, { 0.02f, 10.00f, 8.02f }, false },   // a dot, too small to be a glass
        };
        const Lens l = ChooseLens(shapes, points, TubeFit{ .on = true });
        CHECK(l.found && l.byDisc && !l.byName && !l.byTube);
        CHECK(Near(l.middle.y, 11.305f) && Near(l.middle.z, 8.03f) && Near(l.radius, 1.42f));
        // a ring there wins over the disc: a game scope's front glass mustn't take the picture (the sides here even about the axis, as
        // TubeRing keeps RearRing's middle across)
        std::vector<Vec3> withRing;
        for (const float x : { -2.3f, 2.3f })
            for (float y = 8.63f; y <= 10.6f; y += 0.4f)
                for (float z = 0.39f; z <= 5.26f; z += 0.5f) withRing.push_back({ x, y, z });
        Tube(withRing, 8.7f, 12.0f, 8.03f, 1.6f);
        CHECK(!ChooseLens(shapes, withRing, TubeFit{ .on = true }).byDisc);
        // DiscByShape alone: oblong or thick shapes aren't discs
        CHECK(!DiscByShape({ { { -1.0f, 0.0f, 0.0f }, { 1.0f, 0.05f, 1.0f }, false } }).found);   // 2 by 1
        CHECK(!DiscByShape({ { { -1.0f, 0.0f, 0.0f }, { 1.0f, 0.5f, 2.0f }, false } }).found);    // a quarter as thick as it's wide
    }
    {   // [Scope] fReflexReticleUnits: the laser gun's Reflex Sight's reticles 61 units out; the Holo Sight's ring 0.52 in front
        CHECK(ProjectsReticle({ 60.96f, 60.76f }, 40.0f));
        CHECK(!ProjectsReticle({ 0.52f }, 40.0f) && !ProjectsReticle({}, 40.0f));
        // Scopes the user passed with their reticles 20 to 25 units out: the AUG's SIG Bravo4 (4x) 20.52, the LAER Tempest's
        // Reticle_Tech (2x, 4x) 24.94, 10x scopes on the AS VAL 20.17 (the user's log of 7 December, 22:20 to 23:00).
        CHECK(!ProjectsReticle({ 20.52f }, 40.0f) && !ProjectsReticle({ 24.94f }, 40.0f) && !ProjectsReticle({ 20.17f }, 40.0f));
        CHECK(!ProjectsReticle({ 60.96f }, 0.0f));   // 0: by magnification alone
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
    {   // the eye on the scope's frame: the scope at (0, 10, 0) looking north, up +z; the eye 6 behind, 1 right and 0.5 up
        const EyeOnScope e = EyeOn({ 0, 10, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 4, 0.5f });
        CHECK(Near(e.x, 1) && Near(e.y, 0.5f) && Near(e.z, 6));
    }
    {   // what an eye sees through the eyepiece: the game's 6x, radius 1.05, the field 20 degrees; relief from the radius
        Eyepiece ep;
        ep.radius = 1.05f;
        ep.tanField = ep.tanX = ep.tanY = std::tan(10.0f * 3.14159265f / 180.0f);
        ep.relief = Relief(0, ep.radius, ep.tanField);
        CHECK(Near(ep.relief, 1.05f / 0.17633f, 1e-2f));
        CHECK(Near(Relief(4.0f, ep.radius, ep.tanField), 4.0f));
        ep.pupil = 1.0f; ep.edge = 0.5f;
        // on the axis at the relief: the middle reads the picture's middle, lit, and the rim is the field's edge
        const EyeOnScope at{ 0, 0, ep.relief };
        const DiscSample mid = SampleDisc(at, ep, 0, 0);
        CHECK(mid.onDisc && mid.inField && Near(mid.u, 0.5f) && Near(mid.v, 0.5f) && Near(mid.lit, 1));
        const DiscSample rim = SampleDisc(at, ep, 0.99f * ep.radius, 0);
        CHECK(rim.inField && Near(rim.u, 0.5f + 0.5f * 0.99f, 1e-3f) && Near(rim.lit, 1));
        CHECK(Near(SampleDisc(at, ep, 0, 0.5f).v, 0.5f - 0.5f * (0.5f / ep.relief) / ep.tanY));   // up on the disc is up in the picture
        // the same direction from twice as far: the same place in the picture, so as magnified (the picture is at infinity)
        const float t = 0.05f;
        const DiscSample nearer = SampleDisc({ 0, 0, 6 }, ep, t * 6, 0), further = SampleDisc({ 0, 0, 12 }, ep, t * 12 - 0.0f, 0);
        CHECK(Near(nearer.u, further.u) && Near(nearer.tx, t));
        // from off the axis, a ray parallel to it reads the picture's middle: the crosshair stays where the scope points
        const DiscSample parallel = SampleDisc({ 0.3f, -0.2f, 6 }, ep, 0.3f, -0.2f);
        CHECK(Near(parallel.u, 0.5f) && Near(parallel.v, 0.5f));
        // at the relief, 0.8 to the side: inside the pupil's fade, lit a little; 2 to the side: nothing anywhere
        CHECK(SampleDisc({ 0.8f, 0, ep.relief }, ep, 0, 0).lit > 0 && SampleDisc({ 0.8f, 0, ep.relief }, ep, 0, 0).lit < 1);
        CHECK(AnyLight(at, ep) && AnyLight({ 0.8f, 0, ep.relief }, ep) && !AnyLight({ 2.0f, 0, ep.relief }, ep));
        // the other eye, 6.4 cm (4.5 units) over: nothing, so it sees the gun's own eyepiece
        CHECK(!AnyLight({ -4.5f, 0, ep.relief }, ep));
        // far back on the axis with a small pupil: a tunnel. 3 times the relief back, a ray crosses the pupil's plane at 2/3 of where it
        // crosses the disc: lit to 0.375 out (0.25 at the pupil), dark from 0.525 (0.35), still in the field
        Eyepiece small = ep;
        small.pupil = 0.3f; small.edge = 0.1f;
        const EyeOnScope back{ 0, 0, 3 * ep.relief };
        CHECK(Near(SampleDisc(back, small, 0, 0).lit, 1) && Near(SampleDisc(back, small, 0.37f, 0).lit, 1));
        const DiscSample dark = SampleDisc(back, small, 0.8f, 0);
        CHECK(dark.onDisc && dark.inField && Near(dark.lit, 0));
        CHECK(AnyLight(back, small));
        // the generous pupil there: the disc's rim is the edge, all of it lit
        CHECK(Near(SampleDisc(back, ep, 0.99f * ep.radius, 0).lit, 1));
        // in front of the plane, or level with it: nothing
        CHECK(!AnyLight({ 0, 0, 0 }, ep) && !AnyLight({ 0, 0, -1 }, ep));
        // a pupil as big as anything: lit everywhere in the field, as step 3 drew
        Eyepiece open = ep;
        open.pupil = 1000;
        CHECK(Near(SampleDisc({ 3, 2, 20 }, open, 0, 0).lit, 1) && AnyLight({ 3, 2, 20 }, open));
        // a picture wider than tall: the same tangent reads nearer the middle across than down
        Eyepiece wide = ep;
        wide.tanX = 2 * ep.tanY;
        const DiscSample diag = SampleDisc(at, wide, 0.5f, 0.5f);
        CHECK(Near(diag.u - 0.5f, 0.5f * (0.5f - diag.v)));
    }
    {   // the scope's axis in an eye: straight ahead is the middle of a centred frustum, and off a lopsided one
        EyeCamera eye{ { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 } };
        float x = 0, y = 0;
        CHECK(DirectionInEye({ 0, 1, 0 }, eye, x, y) && Near(x, 0) && Near(y, 0));
        CHECK(DirectionInEye({ 0.5f, 1, 0.25f }, eye, x, y) && Near(x, 0.5f) && Near(y, 0.25f));
        eye.left = -1.15f;
        CHECK(DirectionInEye({ 0, 1, 0 }, eye, x, y) && Near(x, 0.15f / 2.15f));
        CHECK(!DirectionInEye({ 0, -1, 0 }, eye, x, y));
    }
    {   // [Scope] sHideNodes: by the mod's plugin|id, any case and leading zeros, names with slashes, spaces round each dropped
        std::vector<std::string> names;
        const char* list = "Weaponsmith Extended 2.esp|87E5A: deployed / Magnifier, fallout4.esm|00463f:Lens";
        CHECK(HiddenNodesOf(list, "weaponsmith extended 2.esp|087e5a", names) && names.size() == 2 && names[0] == "deployed" && names[1] == "Magnifier");
        CHECK(HiddenNodesOf(list, "fallout4.esm|463f", names) && names.size() == 3 && names[2] == "Lens");   // added to what's there
        names.clear();
        CHECK(!HiddenNodesOf(list, "fallout4.esm|463e", names) && names.empty());
        CHECK(!HiddenNodesOf("", "fallout4.esm|463f", names) && !HiddenNodesOf("fallout4.esm|463f:", "fallout4.esm|463f", names) && names.empty());
    }
    {   // [Scope] sEyepieces: by the mod's plugin|id, any case and leading zeros, four numbers with slashes
        Vec3 m{ 9, 9, 9 };
        float r = 7;
        const char* list = "fallout4.esm|00463f:1/2/3/4, DLCCoast.esm|37CF3: -1.73/-13.78/5.78/1.1";
        CHECK(EyepieceOf(list, "dlccoast.esm|037cf3", m, r) && Near(m.x, -1.73f) && Near(m.y, -13.78f) && Near(m.z, 5.78f) && Near(r, 1.1f));
        CHECK(EyepieceOf(list, "fallout4.esm|463f", m, r) && Near(m.x, 1) && Near(r, 4));
        m = { 9, 9, 9 };
        r = 7;
        CHECK(!EyepieceOf(list, "dlccoast.esm|037cf4", m, r) && Near(m.x, 9) && Near(r, 7));
        CHECK(!EyepieceOf("", "dlccoast.esm|037cf3", m, r));
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3", "dlccoast.esm|037cf3", m, r) && Near(r, 7));      // three numbers
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3/0", "dlccoast.esm|037cf3", m, r) && Near(r, 7));    // no radius
        // five numbers: a window, its half width as the radius and its half height apart; four leave the half height 0
        float h = 9;
        CHECK(EyepieceOf("dlccoast.esm|037cf3:1/2/3/4/5", "dlccoast.esm|037cf3", m, r, &h) && Near(r, 4) && Near(h, 5));
        CHECK(EyepieceOf(list, "dlccoast.esm|037cf3", m, r, &h) && Near(r, 1.1f) && Near(h, 0));
        r = 7; h = 9;
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3/4/0", "dlccoast.esm|037cf3", m, r, &h) && Near(r, 7) && Near(h, 9));   // no height
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3/4/5/6", "dlccoast.esm|037cf3", m, r, &h) && Near(r, 7));               // six
        CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3/4/", "dlccoast.esm|037cf3", m, r, &h) || Near(h, 0));                  // a trailing slash: four
    }
    {   // a window (Weaponsmith Extended 2's Holo Sight, 2.5x): 2.2 by 1.64, no field stop, the eye 19 units back on the axis
        Eyepiece ep;
        ep.window = true;
        ep.halfWidth = 1.1f; ep.halfHeight = 0.82f;
        ep.radius = 1.1f;
        ep.tanField = std::tan(10.0f * 3.14159265f / 180.0f);
        ep.tanX = ep.tanY = ep.tanField;
        ep.relief = Relief(0, ep.radius, ep.tanField);
        ep.pupil = 1.0f; ep.edge = 0.75f;
        const EyeOnScope eye{ 0, 0, 19 };
        // its corner is on it, though a disc of its half width wouldn't have it; above its top isn't, though inside that disc
        const DiscSample corner = SampleDisc(eye, ep, 1.05f, 0.8f), above = SampleDisc(eye, ep, 0, 0.9f);
        CHECK(corner.onDisc && corner.inField && !above.onDisc);
        CHECK(1.05f * 1.05f + 0.8f * 0.8f > ep.radius * ep.radius && 0.9f < ep.radius);
        // the middle reads the picture's middle, as the disc's
        const DiscSample mid = SampleDisc(eye, ep, 0, 0);
        CHECK(Near(mid.u, 0.5f) && Near(mid.v, 0.5f) && mid.inField);
        // from 4 units back its edge is past the picture's own, which is the field's edge; from 19 it isn't
        CHECK(!SampleDisc({ 0, 0, 4 }, ep, 1.05f, 0).inField && SampleDisc(eye, ep, 1.05f, 0).inField);
        CHECK(AnyLight(eye, ep) && !AnyLight({ -4.5f, 0, ep.relief }, ep));
    }
    {   // [Scope] sReticleShapes: the Holo Sight's TritiumDot016:0, 0.60 by 0.62 on the gun at y 8.00, the window's eyepiece at y 7.48
        ShapeBox box{ { -0.21f, 8.0f, 8.67f }, { 0.39f, 8.0f, 9.29f } };
        ReticleShape r;
        CHECK(ReticleFrom(box, { 0.10f, 7.48f, 8.95f }, r) && Near(r.halfX, 0.30f) && Near(r.halfY, 0.31f) && Near(r.ahead, 0.52f));
        CHECK(!ReticleFrom({ { -0.3f, 7.0f, 8.6f }, { 0.3f, 8.0f, 9.3f } }, { 0, 7.48f, 9 }, r));   // a block, not a flat square
        CHECK(!ReticleFrom(box, { 0.10f, 9.6f, 8.95f }, r));                                      // more than a unit behind the eyepiece
        // on the scope's line from anywhere: its middle; at the edge of its look from 19 units back: its edge, up being up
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
