# Comments from tests/ScopeTests.cpp

The comments taken out of `tests/ScopeTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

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

**Line 43**, before `std::vector<ShapeBox> shapes{`:

Screen023:0, the green, and Screen023:1 round it), and See-Through Scopes' ScreenWarp, ruled out by name (!Warp), so not a screen
here: the smallest thin screen wins, over a lens shape too.

**Line 46**, after `{ { -3.07f, 0.33f, 6.68f }, { 6.21f, 6.70f, 12.38f }, false, false },`: MGThermalScope:0

**Line 47**, after `{ { -1.27f, 0.85f, 9.68f }, { 1.27f, 0.85f, 11.05f }, false, true },`: Screen023:0

**Line 48**, after `{ { -1.41f, 0.84f, 9.61f }, { 1.41f, 0.84f, 11.12f }, false, true },`: Screen023:1

**Line 49**, after `{ { -0.71f, 0.50f, 9.90f }, { 0.71f, 0.50f, 10.80f }, false, false },`: ScreenWarp:0

**Line 59**, before `const float tanHalf = ScreenTanHalf(l.halfWidth, l.halfHeight, 14.0f, 10.0f);`:

the picture: ScreenTanHalf puts the longer side at the magnification for the eye 20 cm (14 units) behind; ScreenCrop shows
all of its width and the screen's share of its height, a square picture of it.

**Line 64**, after `const float field = 0.176f, m = field / tanHalf;`: Stereo.cpp's tangents at the eye

**Line 77**, after `{`: the game's Medium Scope: no lens shape, a tube from y 2 to 24 round z 6.5, a turret knob out to x -2 halfway along

**Line 95**, after `{`: the plasma rifle's Medium Scope: a tube from y 0 round z 4.43 of radius 1.86, and the mount's two bolts behind it, out at

**Line 96**, before `std::vector<Vec3> points;`:

x 3.3 and z 0, from y -0.4. RearRing's slice takes the bolts and the tube's top together.

**Line 137**, after `{`: Wana's SA58 ATN 10x, as kze1 logged it: the receiver's sight base under the scope's node 7 units behind the scope (two plates, no

**Line 138**, before `std::vector<Vec3> points;`:

ring), and two lens shapes the tube's length. The long lens's back is the eyepiece, not a ring at the sight base.

**Line 157**, after `{`: Combined Arms' Trijicon AccuPower on the Steyr AUG, as kau1 logged it: no lens name, the AUG's receiver under the scope's node

**Line 158**, before `std::vector<Vec3> points;`:

reaching furthest back (its sides, no ring), the glass AimpointCS:12fa a thin disc, the front one AimpointCS:27, and a glowing dot.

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

**Line 206**, after `{`: the disc in an eye's clip space: an eye at the origin looking north (+y), up +z, its frustum 1 each way, the disc 10 ahead

**Line 210**, before `CHECK(Near(c[0][0] / c[0][3], -0.1f) && Near(c[0][1] / c[0][3], 0.1f) && Near(c[0][3], 10));`:

top left: 1 left and 1 up at 10 ahead, a tenth of the way to the frustum's edges; w the distance

**Line 214**, before `EyeCamera wide = eye;`:

a frustum off to one side, as an eye's is: the middle of the view isn't the middle of the picture

**Line 224**, after `{`: the eye on the scope's frame: the scope at (0, 10, 0) looking north, up +z; the eye 6 behind, 1 right and 0.5 up

**Line 243**, before `const float t = 0.05f;`:

the same direction from twice as far: the same place in the picture, so as magnified (the picture is at infinity)

**Line 255**, before `Eyepiece small = ep;`:

far back on the axis with a small pupil: a tunnel. 3 times the relief back, a ray crosses the pupil's plane at 2/3 of where it
crosses the disc: lit to 0.375 out (0.25 at the pupil), dark from 0.525 (0.35), still in the field

**Line 308**, before `float h = 9;`:

five numbers: a window, its half width as the radius and its half height apart; four leave the half height 0

**Line 317**, after `{`: a window (Weaponsmith Extended 2's Holo Sight, 2.5x): 2.2 by 1.64, no field stop, the eye 19 units back on the axis

**Line 327**, before `const DiscSample corner = SampleDisc(eye, ep, 1.05f, 0.8f), above = SampleDisc(eye, ep, 0, 0.9f);`:

its corner is on it, though a disc of its half width wouldn't have it; above its top isn't, though inside that disc

**Line 338**, after `{`: [Scope] sReticleShapes: the Holo Sight's TritiumDot016:0, 0.60 by 0.62 on the gun at y 8.00, the window's eyepiece at y 7.48

**Line 344**, before `float u = 0, v = 0;`:

on the scope's line from anywhere: its middle; at the edge of its look from 19 units back: its edge, up being up
