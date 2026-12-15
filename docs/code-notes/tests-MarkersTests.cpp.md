# Comments from tests/MarkersTests.cpp

Every comment taken out of `tests/MarkersTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "MarkersLogic.h"`:

MarkersTests.cpp - a floating marker, projected through the overlay's frustum, lands on the overlay where its target is.

**Line 18**, before `void Camera(V a_eye, V a_right, V a_up, V a_dir, const Frustum& f, float m[4][4])`:

A camera's worldToCam as Gamebryo builds it: rows from its right, up and forward and its frustum.

**Line 33**, before `const float a = 0.5236f;`:

The game's axes: forward +y, right +x, up +z, turned 30 degrees about up; the camera 1000 units from the origin.

**Line 36**, after `const Frustum whole{ -1.5f, 1.4f, 1.3f, -1.45f };`: the whole view the camera holds between renders

**Line 40**, after `{`: The camera's rows are square when read with its own frustum, and not with another.

**Line 48**, before `const math::EyeTangents e{ -1.39f, 1.24f, 1.20f, -1.47f };`:

A Quest-like eye: tangents uneven, the image taller than wide; the overlay at 0.6 of its width, a little right and up.

**Line 56**, before `const auto centre = math::PointAheadInEye(e, 0, 0);`:

Directions across the overlay: projected through it, then drawn as Stereo.cpp's overlay draws the layer, each lands on the eye's
own pixel for it.

**Line 75**, after `{`: Behind the camera stays behind, so the game still hides it.

**Line 81**, after `{`: The same direction projects to the same place from the camera's own frustum as the eye: through the whole view it's elsewhere.

**Line 90**, after `{`: Two eyes averaged sit between them.
