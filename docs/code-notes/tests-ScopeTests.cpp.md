# Comments from tests/ScopeTests.cpp

Every comment taken out of `tests/ScopeTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ScopeLogic.h"`:

ScopeTests.cpp - the scope's eyepiece on the gun, and its picture's angles.

**Line 14**, before `void Tube(std::vector<Vec3>& a_points, float a_from, float a_to, float a_axisZ, float a_r)`:

A tube along y from a_from to a_to, round the axis at x 0, z a_axisZ, of radius a_r: rings of points.

**Line 28**, after `{`: See-Through Scopes' 4x on the Hunting Rifle, as scp1 logged it: the lens shapes and the thin back glass among them

**Line 30**, after `{ { -2.00f, 7.16f, 5.25f }, { 1.28f, 19.28f, 8.49f }, false },`: HuntingScope:0

**Line 31**, after `{ { -1.14f, 7.23f, 5.35f }, { 1.14f, 18.71f, 7.63f }, true },`: HuntingScopeGlass:0, the tube's length

**Line 32**, after `{ { -0.91f, 7.24f, 5.59f }, { 0.92f, 7.46f, 7.41f }, true },`: HuntingScopeGlass:1, the eyepiece

**Line 33**, after `{ { -0.99f, 7.43f, 5.49f }, { 1.00f, 7.43f, 7.48f }, false },`: ScopeFade:0

**Line 34**, after `{ { -2.26f, 7.50f, 4.30f }, { 2.10f, 7.86f, 8.72f }, true },`: Glass:0, thin but further forward

**Line 40**, after `CHECK(Near(l.rearY, 7.24f));`: [Scope] bLensRearFace: its back

**Line 42**, after `{`: [Scope] sScreenShapes: a recon scope's screens, the Long Recon Scope's on the Assault Rifle as rsn1 logged them (MGScopeThermal.nif:

**Line 43**, before `std::vector<ShapeBox> shapes{`:

Screen023:0, the green, and Screen023:1 round it), and See-Through Scopes' ScreenWarp, ruled out by name (!Warp), so not a screen
here: the smallest thin screen wins, over a lens shape too.

**Line 46**, after `{ { -3.07f, 0.33f, 6.68f }, { 6.21f, 6.70f, 12.38f }, false, false },`: MGThermalScope:0

**Line 47**, after `{ { -1.27f, 0.85f, 9.68f }, { 1.27f, 0.85f, 11.05f }, false, true },`: Screen023:0

**Line 48**, after `{ { -1.41f, 0.84f, 9.61f }, { 1.41f, 0.84f, 11.12f }, false, true },`: Screen023:1

**Line 49**, after `{ { -0.71f, 0.50f, 9.90f }, { 0.71f, 0.50f, 10.80f }, false, false },`: ScreenWarp:0

**Line 50**, after `{ { -0.90f, 1.00f, 9.50f }, { 0.90f, 1.10f, 11.00f }, true, false },`: a glass

**Line 56**, before `std::vector<ShapeBox> thick{ { { -1.6f, -10.5f, 1.5f }, { 1.6f, 6.8f, 4.5f }, false, true } };`:

a screen as thick as the body isn't one

**Line 59**, before `const float tanHalf = ScreenTanHalf(l.halfWidth, l.halfHeight, 14.0f, 10.0f);`:

the picture: ScreenTanHalf puts the longer side at the magnification for the eye 20 cm (14 units) behind; ScreenCrop shows
all of its width and the screen's share of its height, a square picture of it.

**Line 64**, after `const float field = 0.176f, m = field / tanHalf;`: Stereo.cpp's tangents at the eye

**Line 72**, after `CHECK(ScreenCrop(0, 0, field, 1, 1).x == 1 && ScreenCrop(1, 1, field, 0, 1).y == 1);`: no screen, no picture size: all of it

**Line 77**, after `{`: the game's Medium Scope: no lens shape, a tube from y 2 to 24 round z 6.5, a turret knob out to x -2 halfway along

**Line 86**, before `shapes.push_back({ { -1.0f, 2.5f, 5.5f }, { 1.0f, 23.0f, 7.5f }, true });`:

a lens shape too thick to be the eyepiece is passed over for the ring

**Line 95**, after `{`: the plasma rifle's Medium Scope: a tube from y 0 round z 4.43 of radius 1.86, and the mount's two bolts behind it, out at

**Line 96**, before `std::vector<Vec3> points;`:

x 3.3 and z 0, from y -0.4. RearRing's slice takes the bolts and the tube's top together.

**Line 112**, before `CHECK(!ChooseLens({}, points, TubeFit{ .on = false }).byTube);`:

off, it's RearRing's

**Line 123**, after `{`: nothing at all

**Line 126**, after `{`: [Scope] fLensWindowAspect: the LAER Tempest's Energy Scope, Glass:0 3.49 by 1.44 and thin, as kte1 logged it: a window

**Line 137**, after `{`: Wana's SA58 ATN 10x, as kze1 logged it: the receiver's sight base under the scope's node 7 units behind the scope (two plates, no

**Line 138**, before `std::vector<Vec3> points;`:

ring), and two lens shapes the tube's length. The long lens's back is the eyepiece, not a ring at the sight base.

**Line 145**, after `{ { -2.06f, -2.22f, 7.12f }, { 2.01f, 0.47f, 11.26f }, false },`: fnfal_scp_atn_x_rubber

**Line 146**, after `{ { -1.09f, 0.62f, 8.34f }, { 1.09f, 12.69f, 10.56f }, true },`: fnfal_scp_atn_x_lens_back

**Line 147**, after `{ { -1.09f, 0.33f, 8.37f }, { 1.09f, 13.05f, 10.56f }, true },`: fnfal_scp_atn_x_lens

**Line 148**, after `{ { -0.49f, -6.84f, 5.20f }, { 0.49f, -3.87f, 6.44f }, false },`: fnfal_body_receiver_sightsbase

**Line 154**, before `CHECK(!ChooseLens(shapes, points, TubeFit{ .on = false }).byLongLens);`:

bFitTube off: as before, the back of the scope

**Line 157**, after `{`: Combined Arms' Trijicon AccuPower on the Steyr AUG, as kau1 logged it: no lens name, the AUG's receiver under the scope's node

**Line 158**, before `std::vector<Vec3> points;`:

reaching furthest back (its sides, no ring), the glass AimpointCS:12fa a thin disc, the front one AimpointCS:27, and a glowing dot.

**Line 164**, after `{ { -2.23f, 8.63f, 0.39f }, { 2.52f, 30.07f, 5.26f }, false },`: receiver_A3

**Line 165**, after `{ { -2.67f, 10.69f, 6.35f }, { 3.12f, 30.18f, 11.10f }, false },`: AccuPower_Cylinder

**Line 166**, after `{ { -1.42f, 11.26f, 6.61f }, { 1.43f, 11.35f, 9.45f }, false },`: AimpointCS:12fa

**Line 167**, after `{ { -1.18f, 30.02f, 6.86f }, { 1.19f, 30.08f, 9.23f }, false },`: AimpointCS:27

**Line 173**, before `std::vector<Vec3> withRing;`:

a ring there wins over the disc: a game scope's front glass mustn't take the picture (the sides here even about the axis, as
TubeRing keeps RearRing's middle across)

**Line 181**, before `CHECK(!DiscByShape({ { { -1.0f, 0.0f, 0.0f }, { 1.0f, 0.05f, 1.0f }, false } }).found);   // 2 by 1`:

DiscByShape alone: oblong or thick shapes aren't discs

**Line 188**, before `CHECK(!ProjectsReticle({ 20.52f }, 40.0f) && !ProjectsReticle({ 24.94f }, 40.0f) && !ProjectsReticle({ 20.17f }, 40.0f));`:

Scopes the user passed with their reticles 20 to 25 units out: the AUG's SIG Bravo4 (4x) 20.52, the LAER Tempest's
Reticle_Tech (2x, 4x) 24.94, 10x scopes on the AS VAL 20.17 (the user's log of 7 December, 22:20 to 23:00).

**Line 193**, after `{`: the picture's angle: 20 degrees at the eye, 4 times: a ray 10 degrees off the axis sees 10/4 off it, as tangents

**Line 199**, after `{`: the camera's axes: along the barrel, up made square to it, right-handed like the game's frame

**Line 206**, after `{`: the disc in an eye's clip space: an eye at the origin looking north (+y), up +z, its frustum 1 each way, the disc 10 ahead

**Line 210**, before `CHECK(Near(c[0][0] / c[0][3], -0.1f) && Near(c[0][1] / c[0][3], 0.1f) && Near(c[0][3], 10));`:

top left: 1 left and 1 up at 10 ahead, a tenth of the way to the frustum's edges; w the distance

**Line 214**, before `EyeCamera wide = eye;`:

a frustum off to one side, as an eye's is: the middle of the view isn't the middle of the picture

**Line 219**, before `CHECK(!DiscClip({ 0, 10, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, 1.0f, eye, c));`:

from in front of the eyepiece, looking back at it: nothing

**Line 221**, before `CHECK(!DiscClip({ 0, -10, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 1.0f, eye, c));`:

behind the eye: nothing

**Line 224**, after `{`: the eye on the scope's frame: the scope at (0, 10, 0) looking north, up +z; the eye 6 behind, 1 right and 0.5 up

**Line 228**, after `{`: what an eye sees through the eyepiece: the game's 6x, radius 1.05, the field 20 degrees; relief from the radius

**Line 236**, before `const EyeOnScope at{ 0, 0, ep.relief };`:

on the axis at the relief: the middle reads the picture's middle, lit, and the rim is the field's edge

**Line 243**, before `const float t = 0.05f;`:

the same direction from twice as far: the same place in the picture, so as magnified (the picture is at infinity)

**Line 250**, before `CHECK(SampleDisc({ 0.8f, 0, ep.relief }, ep, 0, 0).lit > 0 && SampleDisc({ 0.8f, 0, ep.relief }, ep, 0, 0).lit < 1);`:

at the relief, 0.8 to the side: inside the pupil's fade, lit a little; 2 to the side: nothing anywhere

**Line 255**, before `Eyepiece small = ep;`:

far back on the axis with a small pupil: a tunnel. 3 times the relief back, a ray crosses the pupil's plane at 2/3 of where it
crosses the disc: lit to 0.375 out (0.25 at the pupil), dark from 0.525 (0.35), still in the field

**Line 264**, before `CHECK(Near(SampleDisc(back, ep, 0.99f * ep.radius, 0).lit, 1));`:

the generous pupil there: the disc's rim is the edge, all of it lit

**Line 266**, before `CHECK(!AnyLight({ 0, 0, 0 }, ep) && !AnyLight({ 0, 0, -1 }, ep));`:

in front of the plane, or level with it: nothing

**Line 268**, before `Eyepiece open = ep;`:

a pupil as big as anything: lit everywhere in the field, as step 3 drew

**Line 278**, after `{`: the scope's axis in an eye: straight ahead is the middle of a centred frustum, and off a lopsided one

**Line 287**, after `{`: [Scope] sHideNodes: by the mod's plugin|id, any case and leading zeros, names with slashes, spaces round each dropped

**Line 296**, after `{`: [Scope] sEyepieces: by the mod's plugin|id, any case and leading zeros, four numbers with slashes

**Line 306**, after `CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3", "dlccoast.esm|037cf3", m, r) && Near(r, 7));`: three numbers

**Line 308**, before `float h = 9;`:

five numbers: a window, its half width as the radius and its half height apart; four leave the half height 0

**Line 314**, after `CHECK(!EyepieceOf("dlccoast.esm|037cf3:1/2/3/4/5/6", "dlccoast.esm|037cf3", m, r, &h) && Near(r, 7));`: six

**Line 317**, after `{`: a window (Weaponsmith Extended 2's Holo Sight, 2.5x): 2.2 by 1.64, no field stop, the eye 19 units back on the axis

**Line 327**, before `const DiscSample corner = SampleDisc(eye, ep, 1.05f, 0.8f), above = SampleDisc(eye, ep, 0, 0.9f);`:

its corner is on it, though a disc of its half width wouldn't have it; above its top isn't, though inside that disc

**Line 331**, before `const DiscSample mid = SampleDisc(eye, ep, 0, 0);`:

the middle reads the picture's middle, as the disc's

**Line 338**, after `{`: [Scope] sReticleShapes: the Holo Sight's TritiumDot016:0, 0.60 by 0.62 on the gun at y 8.00, the window's eyepiece at y 7.48

**Line 344**, before `float u = 0, v = 0;`:

on the scope's line from anywhere: its middle; at the edge of its look from 19 units back: its edge, up being up
