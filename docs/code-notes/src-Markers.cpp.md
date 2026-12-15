# Comments from src/Markers.cpp

Every comment taken out of `src/Markers.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Markers.h"`:

Markers.cpp - the HUD's floating quest markers, projected so the overlay shows each over its target.

Once a frame, before the world's render, the main render function (0x140c33250) hands the world camera (Main::WorldRootCamera,
0x1432dd338 + 0x140) to 0x140a37b20, which copies its worldToCam (+0x120) and port (+0x184) for the HUD; its one caller is
re/text.asm `call 0x140a37b20` at 0x140c33365, the only reference Ghidra finds. HUDMenuUtils::WorldPtToScreenPt3 (CommonLibF4
2222464, 0x140a37c90) projects through that copy, for the floating markers alone (its one caller, 0x1409cc840, from the markers'
update 0x1409c82c0, maps x and y over the movie's visible frame). The camera holds the whole view of both eyes then, so the markers
came out squeezed towards the middle of the overlay, which shows the HUD at fHudScale of the eye's width. Here the copy gets the
camera with the overlay's frustum instead (MarkersLogic.h). The markers sit at the overlay's depth, fHudDepth, not at their targets'.

**Line 26**, before `bool OverlayFrustumNow(Frustum& a_to)`:

The overlay's frustum, both eyes' average, for the overlay as Stereo.cpp last drew it; false while that isn't known.

**Line 48**, before `float axes[6];`:

The remix needs the matrix to have been built from the frustum the camera holds: its right, up and forward rows square.

**Line 66**, before `alignas(16) static std::byte s_copy[sizeof(RE::NiCamera)]{};`:

0x140a37b20 reads only the matrix and the port.

**Line 82**, before `if (!callsite::CallsTo(2228913, 0x115, 2222463)) {`:

In 2228913 at +0x115 (0x140c33365), its call to 2222463 (0x140a37b20).

**Line 97**, before `const auto f = a_cam->viewFrustum;`:

A copy first: the camera may be placed for an eye on the render's thread while this runs on another. The check that its
matrix fits its frustum catches a copy taken half way through.
