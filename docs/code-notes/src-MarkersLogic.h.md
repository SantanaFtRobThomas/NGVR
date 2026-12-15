# Comments from src/MarkersLogic.h

Every comment taken out of `src/MarkersLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

MarkersLogic.h - the frustum the HUD's floating markers are projected through, so each lands on the overlay over its target.
Tested in tests/MarkersTests.cpp.

The game places a floating quest marker by projecting its target through a copy of the world camera (HUDMenuUtils::
WorldPtToScreenPt3, 0x140a37c90, reading what 0x140a37b20 copied from the camera's worldToCam and port), as x and y from 0 to 1
across the movie's visible frame, y up. The overlay then draws the HUD's layer into each eye, fHudScale of the eye's width,
centred where a point fHudDepth ahead lands and shifted by fHudOffsetX and Y. Both maps are linear in the tangent of the
direction, so one frustum takes a direction straight to where the overlay shows it in the eye.

**Line 16**, before `struct Frustum { float left = 0, right = 0, top = 0, bottom = 0; };`:

NiFrustum's sides: tangents at distance 1, left and bottom negative.

**Line 19**, before `inline Frustum OverlayFrustum(const math::EyeTangents& a_eye, float a_eyeW, float a_eyeH, float a_hudScale, float a_offX, float a_offY,`:

The frustum whose picture, drawn as the overlay draws the HUD, puts a direction where this eye sees it. The overlay's own
convergence (fHudDepth) is left out: that's the same for every point on it, and both eyes are averaged by the caller.
a_eyeW, a_eyeH: the eye's image in pixels; a_stageW, a_stageH: the part of the HUD's layer the overlay takes (the window).

**Line 26**, after `const float halfW = 0.5f * a_hudScale;`: of the eye's width

**Line 27**, after `const float halfH = 0.5f * a_hudScale * a_eyeW * (a_stageH / a_stageW) / a_eyeH;`: of the eye's height

**Line 37**, before `inline void Refrustum(const float a_m[4][4], const Frustum& a_from, const Frustum& a_to, float a_out[4][4])`:

A camera's world-to-screen matrix (NiCamera::worldToCam), built for a_from, as it would be for a_to. Row 0 is
(2 right - (r + l) dir) / (r - l) and row 1 the same with up, top and bottom, row 3 the direction, so the remix needs
neither the camera's axes nor its place. Rows 2 and 3, the depth, stay.

**Line 54**, before `inline void Axes(const float a_m[4][4], const Frustum& a_f, float (&a_out)[6])`:

The camera's own right, up and forward rows, recovered from its matrix and frustum: unit length and square to each other
when the matrix was built from that frustum, which is what the remix relies on. a_out: |right|, |up|, |forward|, right.up,
right.forward, up.forward.

**Line 81**, before `inline bool Project(const float a_m[4][4], const float a_p[3], float& a_x, float& a_y, float& a_z)`:

NiCamera::WorldPtToScreenPt3 (0x1416d2440) with the port 0 to 1: x across, y up, z negative behind.
