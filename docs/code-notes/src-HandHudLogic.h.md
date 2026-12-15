# Comments from src/HandHudLogic.h

Every comment taken out of `src/HandHudLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "UiLogic.h"`:

HandHudLogic.h - pieces of the HUD, cut from the UI layer and mounted on a controller or the head. No game or graphics
types. The mount's convention and the glance's hysteresis follow NVVR's HandHudLogic.h (GPL-3.0), itself after OBVR.

**Line 39**, before `enum class Claim { Taken, Named, GoInto };`:

sElements=*: what a display object at a_path (dotted, below the root) is to the piece that takes what no other names. Taken: named
by no piece, nor inside one named. Named: a piece names it, or something it's in. GoInto: a piece names something inside it, so
its other children are looked at one by one.

**Line 54**, before `inline std::vector<Rect> PartsLeftOut(const Rect& a_box, const std::vector<Rect>& a_own, const std::vector<Rect>& a_others)`:

[HandHud] bLeaveOutOthers. A piece is cut as one box round its elements, and the box takes in whatever else the layer has there: the
build row's right half in the workshop's item piece (the user's F10 of 2026-11-18 00:04:51, wrw1: (638 132 603 604) in the layer).
a_box less the other pieces' element boxes (those on show), as boxes that don't overlap. Where one of its own elements' boxes is
there too, the smaller box has it: an element's box is the box round all it has, and FallUI's requirements list (257 by 546) reaches
down over the row's (854 by 73) though nothing of it is drawn there (wrl1). A row of cells between every edge, each kept or not,
joined along each row, then down where a row's boxes match the one above. a_box alone when nothing's left out.

**Line 90**, before `const auto least = [&](const std::vector<Rect>& a_list) {`:

The area of the smallest box in a_list over the cell, -1 if none is.

**Line 102**, before `std::vector<Rect> next;`:

Down: a box of this row that matches one of the last row's, side for side, makes it taller.

**Line 117**, before `struct StageMap`:

The movie's stage against the layer: the part of the stage on show, and the viewport it fills.

**Line 132**, before `inline Rect FromPixels(const Rect& a_pixels, const StageMap& a_m)`:

ToPixels undone: the stage units a part of the layer shows.

**Line 141**, before `inline bool CoversStage(const Rect& a_r, const StageMap& a_m)`:

[HandHud] bSkipStageCovers: bounds that cover the whole visible stage, 90% of it or more each way. A UI mod can put such a shape
inside a widget (FallUI - HUD 1.7.1's FallUiHUD_coverAllFix, a transparent Shape in the compass's CompassBar_mc), and getBounds
counts it, so the piece would cut the whole HUD.

**Line 150**, before `inline Rect FromFractions(const float a_region[4], const StageMap& a_m)`:

A fraction of the screen, for a piece with no element to go by.

**Line 156**, before `struct Mount { float x = 0, y = 0, z = 0, pitch = 0, yaw = 0, roll = 0; };`:

In the frame it hangs from: x right, y up, z back towards you; metres and degrees; Ry(yaw) * Rx(pitch) * Rz(roll).

**Line 159**, before `inline void TurnToFace(ui::PanelPose& a_p, const math::Vec3& a_eye)`:

[HandHud] bFaceEyes: a_p turned about the room's up (y) through its centre so its front (right x up, back towards the viewer) faces
a_eye across the floor, as the curved panel's middle faces you. Its lean (pitch, roll) is kept. A piece hung 0.7 m left of the eyes
and 1.85 m ahead, facing the body's forward, was seen 21 degrees side-on: "it seems to not be on the 'curve'" (the user's play
test of 4 December). Unchanged if it or the eye's direction to it is straight up or down.

**Line 192**, before `inline math::Mat3 FacingFrom(const math::Vec3& a_at, const math::Vec3& a_eye, bool a_tilt = false)`:

A frame at a_at that faces a_eye: z back towards the eye, y as near the room's up as that allows, x right. With a_tilt, z points
straight at the eye, so the frame leans back or forward to face eyes above or below it; without, z stays level and the frame upright.
Straight above or below the eye, it faces along the room's +z instead.

**Line 202**, before `const math::Vec3 x = math::Normalized(math::Cross(math::Vec3{ 0, 1, 0 }, level));`:

Up, less its part along z: for a level z that's the room's up.

**Line 208**, before `inline bool WithinCone(const math::Vec3& a_dir, const math::Vec3& a_to, float a_enterDegrees, float a_leaveDegrees, bool a_shown)`:

Within this cone of the direction, once in; further out to leave, so it doesn't flicker at the edge.

**Line 217**, before `inline float StepFade(float a_alpha, bool a_shown, float a_dt, float a_seconds)`:

Opacity moving towards shown or hidden, the whole way in a_seconds (0: at once).
