# Comments from src/ScopeLogic.h

The comments taken out of `src/ScopeLogic.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 12**, before `namespace ngvr::scope`:

[Scope]: the pure parts of NGVR's own scope (Scope.cpp), tested in ScopeTests.cpp.

**Line 17**, before `struct ShapeBox`:

A shape under the scope as a box on the gun's frame (+y along the barrel, +z up), and whether its name says it's a lens.

**Line 25**, before `struct Lens`:

The eyepiece's lens on the gun: its middle and radius, in the gun's units. The scope looks along the gun's +y.

**Line 45**, before `inline void WindowIfOblong(Lens& a_lens, float a_halfWidth, float a_halfHeight, float a_aspect)`:

[Scope] fLensWindowAspect: a lens whose glass is wider than tall, or taller than wide, by more than a_aspect is a window, the
picture filling its rectangle as an sEyepieces entry of five numbers has it: the LAER 29F2 Tempest's Energy Scope, Glass:0 3.49 by
1.44 units, showed a round picture as tall as the glass in the middle of it (the user's weapon test of 7 December, F10 22:47). Its
radius the half width, as that entry's. 1 or less: always a disc.

**Line 59**, before `inline Lens LensByName(const std::vector<ShapeBox>& a_shapes, float a_thinUnits)`:

The rearmost lens shape thinner along the barrel than a_thinUnits: See-Through Scopes' HuntingScopeGlass:1, 0.2 units thick at
the back of the tube (its HuntingScopeGlass:0 runs the tube's length, so isn't one). Its middle, and the smaller of its half width
and half height.

**Line 80**, before `inline Lens LensRearByName(const std::vector<ShapeBox>& a_shapes)`:

A lens shape as long as the tube, the rearmost by its back: its back face, the glass nearest the eye. Wana's SA58 (A Zealot's
Regret) ATN 10x Recon Optic: fnfal_scp_atn_x_lens and _lens_back run the tube's 12.7 units, so LensByName takes neither, and the
receiver's sight base under the scope's node, 7 units further back, was the back of the scope: a ring of 0.13 units there, no
picture to see (the user's weapon test of 7 December, F10 22:51; kze1). Its middle across, at its back, and the smaller half size.

**Line 102**, before `inline Lens DiscByShape(const std::vector<ShapeBox>& a_shapes, float a_leastHalf = 0.5f, float a_thinShare = 0.1f, float a_roundness = 1.15f)`:

With no lens shape by name: the rearmost thin round shape across the barrel, at least a_leastHalf units in half size (a glowing dot
isn't a glass), no thicker along the barrel than a_thinShare of its size, and no wider than a_roundness times its height or the other
way. Combined Arms' Trijicon AccuPower on the Steyr AUG: its glass is AimpointCS:12fa, 2.85 by 2.84 and 0.09 thick, and the AUG's
receiver under the scope's node reaches 2.7 units behind it, so the back of the scope was the receiver's end, 0.14 units round
(the user's weapon test of 7 December, 22:23; kau1).

**Line 124**, before `inline Lens RearRing(const std::vector<Vec3>& a_points, float a_sliceUnits, float a_rimShare)`:

With no lens shape (the game's own scopes name none): the back of the scope, from its points on the gun. The points within
a_sliceUnits of the rearmost are the eyepiece's ring, so a turret or a mount further forward doesn't pull the middle off the tube's
axis, as a box round every shape would. The ring's middle, at the rearmost point, and a_rimShare of its smaller half size, since
its edge is the tube's outside.

**Line 146**, before `struct TubeFit`:

[Scope] bFitTube: when RearRing's circle isn't the tube's, the tube's own ring at the back. The plasma rifle's Medium Scope has
its mount's two bolts as its rearmost points, so RearRing's box took them and the tube above together: a circle 1.6 units under
the tube's middle and nearly twice its size (the play test of 2026-11-16).

**Line 155**, after `int   keepWays = 13;`: RearRing's circle with points this many ways round of 16 is the tube's, and stays (the Alien Blaster's

**Line 156**, before `int   ringWays = 15;       // a ring needs points this many ways round of 16`:

Scope01_1 has 12: its box's circle sat 0.91 under the glass and too small, aba1)

**Line 163**, before `inline int Way(float a_dx, float a_dz)`:

Which of 16 ways round a middle a point lies, from the gun's right going up.

**Line 176**, before `struct Band { unsigned ways = 0; int count = 0; };`:

For each band of a_band units out from (a_x, a_z), which ways round hold a point of a_points, and how many.

**Line 198**, before `inline int RingWays(const std::vector<Vec3>& a_points, float a_x, float a_z, float a_radius, float a_tolerance)`:

How many ways round (a_x, a_z) of 16 have a point of a_points within a_tolerance of a_radius from it.

**Line 209**, before `inline Lens TubeRing(const std::vector<Vec3>& a_points, float a_middleX, const TubeFit& a_fit, float a_rimShare)`:

The tube's ring in the points within a_fit.sliceUnits of the rearmost, its middle across kept at a_middleX (RearRing's, which
is right on every game scope): the height whose ring has points the most ways round, then the most points; the outermost ring
there with points a_fit.ringWays ways round is the tube's outside. Its middle at its own rearmost point, a_rimShare of its
radius. Not found with no such ring.

**Line 247**, before `std::vector<Vec3> ring;`:

That ring's points, and the height within two bands where they lie most nearly on one circle: the count above ties over a
band or so.

**Line 274**, before `inline Lens ScreenByName(const std::vector<ShapeBox>& a_shapes, float a_thinUnits)`:

[Scope] sScreenShapes: the smallest screen shape thinner along the barrel than a_thinUnits, a recon scope's green screen. The
models have two: Screen023:0, the green, 2.54 by 1.37 on the Long Recon Scope's MGScopeThermal.nif, and Screen023:1 round it, 2.82
by 1.51, which ran 4 pixels past the green each side (rsn1); Screen020's two are a hundredth apart. See-Through Scopes' ScreenWarp,
smaller still, is ruled out by name (!Warp).

**Line 296**, before `inline Lens ChooseLens(const std::vector<ShapeBox>& a_shapes, const std::vector<Vec3>& a_points, const TubeFit& a_fit = {}, float a_thinUnits = 1.0f,`:

a_windowAspect: [Scope] fLensWindowAspect (WindowIfOblong) for a lens shape.

**Line 309**, before `std::vector<Vec3> slice;`:

Is RearRing's circle on points all round, at its edge or just inside it, among the points of the tube's slice?

**Line 322**, before `if (Lens glass = LensRearByName(a_shapes); glass.found) {`:

Not the tube's back: a lens shape as long as the tube, at its back, before the tube's ring among the points, as something else
under the scope's node can be the rearmost (the receiver's sight base: kze1). With no tube's ring either, a thin round glass with
no lens name (kau1); after the ring, so a game scope's front glass, should one be such a disc, doesn't take its picture.

**Line 340**, before `inline bool HiddenNodesOf(std::string_view a_list, std::string_view a_key, std::vector<std::string>& a_names)`:

[Scope] sHideNodes: the node names listed for a scope mod, "plugin|id:name/name", comma-separated, added to a_names. False for a
mod not listed.

**Line 365**, before `inline bool EyepieceOf(std::string_view a_list, std::string_view a_key, Vec3& a_middle, float& a_radius, float* a_halfHeight = nullptr)`:

[Scope] sEyepieces: a scope's eyepiece by its mod, "plugin|id:x/y/z/r", comma-separated: the glass's middle in units on the scope's
node, in its model's own axes, and the picture's radius. Or "plugin|id:x/y/z/w/h", a window: w and h its half width and half height,
a_halfHeight h (0 for a disc) and a_radius w. False, the outputs left, for a mod that isn't there or an entry without four or five
numbers, or with a size not above 0.

**Line 403**, before `inline float PictureTanHalf(float a_fieldDegrees, float a_magnification)`:

The tangent of half the angle the scope's picture covers: a_fieldDegrees, the whole angle the eyepiece is taken to fill at the eye,
over the magnification, as a ray through the lens at some angle sees the world at that angle over the magnification. The game's
field-of-view multiplier divides its view's tangent the same way.

**Line 412**, before `inline float ScreenTanHalf(float a_halfWidth, float a_halfHeight, float a_eyeUnits, float a_magnification)`:

A screen's picture: the tangent of its frustum's shorter half, so an eye a_eyeUnits behind a screen a_halfWidth by a_halfHeight sees
it at a_magnification across its longer side.

**Line 420**, before `struct Crop { float x = 1, y = 1; };`:

How much of the picture a screen shows, as shares of its half width and height, so the picture fills it unstretched: the picture's
tangents at the eye a_tanX by a_tanY, its frustum made from ScreenTanHalf (so its shorter half is the screen's longer side) and
carried as a_tanField over that. Both within 0 to 1.

**Line 431**, before `inline void SampleScreen(const Crop& a_crop, float a_u, float a_v, float& a_pu, float& a_pv)`:

A point on the screen, a_u right and a_v down from its top left (0 to 1), as a place in the picture: Blit.cpp's PSScope's screen.

**Line 438**, before `struct Tangents { float x = 0, y = 0; };`:

The frustum's tangents for a picture a_width by a_height, so the circle of a_tanHalf fits inside it: the longer side reaches further.

**Line 446**, before `struct Axes { Vec3 forward, up, right; };`:

A camera's axes looking along a_forward with a_up as near as can be: up made square to forward, right as forward x up, the game's
frame being right-handed (north x up = east).

**Line 456**, before `struct EyeCamera`:

An eye's camera as it drew: where it is, its axes, and its frustum's tangents (left and bottom negative), all in one space.

**Line 463**, before `inline bool RectClip(const Vec3& a_middle, const Vec3& a_forward, const Vec3& a_up, float a_halfWidth, float a_halfHeight, const EyeCamera& a_eye,`:

The eyepiece's disc, a square of a_radius round a_middle facing back along a_forward, as a quad in the eye's clip space (x, y, z, w;
top left, top right, bottom left, bottom right as the scope's camera sees them, so the picture lands the right way up). False with
the eye in front of the disc's plane, which would see it through the scope, or a corner not in front of the eye by a_nearest.

**Line 486**, before `inline bool PointsClip(const Vec3 a_points[4], const EyeCamera& a_eye, float a_out[4][4], float a_nearest = 0.1f)`:

Four points as they are, in the same order, into the eye's clip space as RectClip puts its corners; false with one not in front of
the eye by a_nearest. [Book] bNoteText's page, whose corners come from its shape.

**Line 508**, before `struct EyeOnScope { float x = 0, y = 0, z = 0; };`:

An eye on the scope's frame: x right of the eyepiece's middle, y up, z how far behind its plane.

**Line 517**, before `inline bool FacesScreen(const EyeOnScope& a_eye, float a_degrees)`:

[Scope] fScreenViewDegrees: an eye behind a screen within a_degrees of its axis.

**Line 524**, before `struct Eyepiece`:

The eyepiece as an eye sees through it, in the gun's units.

**Line 537**, before `inline float Relief(float a_setting, float a_radius, float a_tanField)`:

fEyeRelief 0: where the eyepiece's rim and the field stop meet for an eye on the axis, its radius over the field's tangent.

**Line 543**, before `struct DiscSample`:

One point on the disc, a_px right of its middle and a_py up, as a_eye sees it through a real scope. The ray from the eye through the
point, as tangents off the scope's axis, sees what the scope's camera sees at those tangents over the magnification. So where the
picture is read depends on the ray's direction alone, as through a real scope, whose picture is at infinity: it's as magnified however
far the eye is, and the crosshair, at tangent 0, stays where the scope points. The field stop is the circle of tanField. The ray,
followed to the exit pupil's plane, has to land inside the pupil for light to come through: off the axis that darkens one side, and
too far back or too near it narrows the picture to a tunnel. A window (a_e.window) is a rectangle with no field stop: the picture's
own edge (tanX by tanY) is the field's, which only an eye nearer than the window's width over the field reaches, and PSScope leaves
the window clear past it, as off the pupil, rather than black. Blit.cpp's PSScope is the same, line for line.

**Line 576**, before `inline bool AnyLight(const EyeOnScope& a_eye, const Eyepiece& a_e, int a_steps = 9)`:

Whether any light through the eyepiece reaches a_eye: SampleDisc on a grid a_steps a side over the disc, its middle and rim among
them. False draws nothing, so the gun's own eyepiece shows: to the other eye, or with the gun held low.

**Line 591**, before `struct ReticleShape`:

[Scope] sReticleShapes: a shape of the scope's own that is its reticle, a flat square facing back along the barrel with the reticle's
texture on it, as Weaponsmith Extended 2's sights have (TritiumDot016:0, 0.6 units across and 0.52 in front of the Holo Sight's
window) and See-Through Scopes' scopes (Reticle:0 and Dot:0 under ReticleNode). The game draws it where it is, so it lines up with
the scope only for an eye on the scope's axis, as the flat game's sighted camera is; the effect shader's falloff hides it from any
other. NGVR draws its texture in the scope's picture instead, where the scope points. a_box is the shape's box and a_lens the
eyepiece, both on the gun's frame. False for a shape that isn't thin along the barrel (a fifth of its smaller side) or is behind the
eyepiece by more than a unit.

**Line 613**, before `inline bool ProjectsReticle(const std::vector<float>& a_aheads, float a_reflexUnits)`:

[Scope] fReflexReticleUnits: a sight whose own reticle is further than a_reflexUnits in front of its glass puts its dot out where you
aim, as a reflex sight does, rather than inside a tube: the laser gun's Reflex Sight (LaserReflexSight, TritiumDot023:0 and
TritiumDot002:0 61 units in front, kla1), which the flat game zooms 2x, showed a magnified round picture in its square glass (the
user's weapon test of 7 December, F10 22:32 and 22:39). Such a sight gets no picture; the Holo Sight's ring is 0.52 in front of its
window and keeps its own. Scopes' reticles sit up to 25 units out (the Tempest's Reticle_Tech 24.94, the AUG's SIG Bravo4 20.52,
10x scopes 20.17, all passed by the user), so the default is 40: at 20 those lost their pictures. a_aheads: each reticle's distance
in front. 0 or less: by magnification alone.

**Line 628**, before `inline void SampleReticle(const ReticleShape& a_r, float a_eyeZ, float a_tx, float a_ty, float& a_u, float& a_v)`:

Where a ray from the eye at tangents a_tx, a_ty off the scope's axis reads a reticle's texture (u right, v down, 0 to 1 across it):
where it would cross the shape's plane, a_eyeZ + a_ahead units on, were the shape's middle on the eye's line along the axis. So it's
the size the model's own shape looks from the eye, but at infinity: it stays where the scope points, as the crosshair does. Blit.cpp's
PSScope is the same.

**Line 639**, before `inline bool DirectionInEye(const Vec3& a_direction, const EyeCamera& a_eye, float& a_x, float& a_y)`:

Where a direction lands in an eye's picture, as the eye's normalized device coordinates (x right, y up, -1 to 1 across its frustum):
the scope's axis, for where the crosshair should be. False when it points behind the eye.
