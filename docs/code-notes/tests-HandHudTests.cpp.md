# Comments from tests/HandHudTests.cpp

Every comment taken out of `tests/HandHudTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "HandHudLogic.h"`:

HandHudTests.cpp - cutting pieces of the HUD and hanging them on a frame.

**Line 15**, before `const Rect u = Union({ 10, 10, 20, 20 }, { 25, 5, 10, 10 });`:

Rectangles.

**Line 27**, before `{`:

bLeaveOutOthers: the workshop's item piece over the build row's right half.

**Line 36**, after `CHECK(!Holds(r, 700, 580));`: the row's part is out

**Line 40**, after `CHECK(Near(area, 603.0f * 604.0f - 603.0f * 125.0f));`: the whole box less the row's band across it

**Line 42**, after `CHECK(std::ranges::any_of(parts, [](const Rect& r) { return Holds(r, 700, 700); }));`: below the row: still the piece's

**Line 43**, before `const auto keep = PartsLeftOut(item, { { 638, 500, 100, 100 } }, row);`:

An own element's box over the other's: kept.

**Line 47**, before `CHECK(PartsLeftOut(item, own, { { 0, 0, 100, 100 } }).size() == 1);`:

Nothing of another's in the box, or only the piece's own: the box alone.

**Line 49**, after `CHECK(PartsLeftOut(item, { { 638, 520, 603, 125 } }, row).size() == 1);`: an own box smaller than the other's over it: kept

**Line 51**, before `const auto tall = PartsLeftOut(item, { { 633, 134, 580, 33 }, { 788, 164, 257, 546 } }, { { 213, 551, 854, 73 }, { 46, 515, 1187, 30 } });`:

FallUI's requirements list reaching down over the row (wrl1): the smaller box, the row's, has the cells both cover.

**Line 55**, after `CHECK(std::ranges::any_of(tall, [](const Rect& r) { return Holds(r, 900, 548); }));`: between the path and the brackets

**Line 56**, before `const auto compass = PartsLeftOut({ 461, 579, 380, 133 }, { { 461, 579, 380, 133 } }, { { 508, 596, 274, 46 } });`:

The crit meter inside the compass's box, on show (VATS): out of the compass.

**Line 61**, before `const StageMap same{ 0, 0, 1280, 720, 0, 0, 1280, 720 };`:

The stage as measured on a 1280x720 window, then the same stage in a window twice the size and off to one side.

**Line 68**, before `const StageMap wide{ -160, 0, 1440, 720, 0, 0, 1600, 720 };`:

A wider window shows more of the stage than the frame: the visible frame starts left of 0.

**Line 72**, before `const Rect back = FromPixels(b, twice);`:

Back from pixels, and a box cut at the layer's top keeps the shape of what's left (the workshop's stats bar, whg0).

**Line 81**, before `CHECK(CoversStage({ 0, 0, 1280, 720 }, same));`:

A part covering the whole stage, as FallUI - HUD's FallUiHUD_coverAllFix (0 0 1280 720), and the compass without it.

**Line 85**, after `CHECK(!CoversStage({ 0, 0, 1280, 300 }, same));`: a full-width strip isn't the stage

**Line 89**, before `const auto flat = PieceOn({ 1, 2, 3 }, math::Mat3{}, Mount{ 0.1f, 0.2f, 0.3f }, 0.2f, 0.1f);`:

Hung on a frame with no turn: the offset is taken as given, the piece upright and facing you.

**Line 94**, before `const auto lying = PieceOn({ 0, 0, 0 }, math::Mat3{}, Mount{ 0, 0, 0, -90 }, 0.2f, 0.1f);`:

Pitched back 90: the top of the piece goes forward (-z), so it lies flat, facing up.

**Line 98**, before `const auto turned = PieceOn({ 0, 0, 0 }, math::Mat3{}, Mount{ 0, 0, 0, 0, 90 }, 0.2f, 0.1f);`:

Yaw 90: the piece's right goes forward, so it faces +x.

**Line 101**, before `const auto rolled = PieceOn({ 0, 0, 0 }, math::Mat3{}, Mount{ 0, 0, 0, 0, 0, 90 }, 0.2f, 0.1f);`:

Roll 90: its right goes to up.

**Line 104**, before `const auto left = math::FromColumns({ 0, 0, -1 }, { 0, 1, 0 }, { 1, 0, 0 });`:

On a frame turned 90 to the left about y: the offset and the axes turn with it.

**Line 110**, before `const math::Vec3 ahead{ 0, 0, -1 };`:

The cone has hysteresis.

**Line 119**, before `CHECK(Near(StepFade(0, true, 0.075f, 0.15f), 0.5f));`:

Fading.

**Line 126**, after `{`: Facing the eye from beside a container: upright, z towards the eye in the level, a mount's +x to the eye's right.

**Line 135**, before `const math::Vec3 forward = math::Sub(at, eye);`:

The eye looks along -z at it; its right is the panel's +x: (eye's forward) x (up) is right.

**Line 139**, before `const auto pose = PieceOn(at, facing, Mount{ 0.3f, 0.15f, 0.3f, 0, 0, 0 }, 0.4f, 0.2f);`:

A mount 0.3 right, 0.15 up and 0.3 towards the eye.

**Line 143**, before `const auto above = FacingFrom({ 0, 0, 0 }, { 0, 2, 0 });`:

Straight above it: still a frame.

**Line 146**, before `const auto tilted = FacingFrom(at, eye, true);`:

Tilted: z straight at the eye, x as before (level, to the eye's right), y up and square to both, so it leans back to face eyes above.

**Line 154**, before `CHECK(ty.x * (eye.x - at.x) + ty.z * (eye.z - at.z) < 0);`:

The eye above: the top leans away from the eye, as a lectern's would.

**Line 158**, before `{`:

sElements=*: a group a piece names part of is gone into, one named whole (or inside one) is left, the rest taken. "Right" isn't
inside "RightMeters_mc".

**Line 170**, after `{`: bFaceEyes: the user's notices of 4 December, 0.7 m left, 0.14 down and 1.85 ahead of the eyes, facing the body's forward, were

**Line 171**, before `using namespace ngvr;`:

seen 20.7 degrees side-on. Turned, the front points across the floor at the eyes; its lean is kept.

**Line 180**, after `CHECK(std::fabs(fp.centre.x + 0.7f) < 1e-5f && std::fabs(fp.centre.z + 1.85f) < 1e-5f);`: it turns where it is

**Line 181**, after `CHECK(std::fabs(fp.up.y - 1.0f) < 1e-5f);`: still upright

**Line 182**, before `auto q = handhud::PieceOn({ 0, 0, 0 }, level, handhud::Mount{ -0.7f, -0.14f, -1.85f, 10, 0, 0 }, 0.4f, 0.2f);`:

Leant back 10 degrees: the same turn, the lean kept.

**Line 189**, before `auto r = handhud::PieceOn({ 0, 0, 0 }, level, handhud::Mount{ 0, -0.35f, -1.85f, 0, 0, 0 }, 0.4f, 0.2f);`:

Straight ahead: no turn.
