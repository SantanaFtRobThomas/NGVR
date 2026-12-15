# Comments from src/Markers.h

Every comment taken out of `src/Markers.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::markers`:

Markers.h - the HUD's floating quest markers, projected so the overlay shows each over its target.

**Line 6**, before `void Install();`:

[UI] bMarkersOnOverlay: hooks the one call that copies the world camera for the HUD's markers (1.11.240 only).

**Line 8**, before `void SetOverlaySizes(float a_eyeW, float a_eyeH, float a_stageW, float a_stageH);`:

The overlay as Stereo.cpp last drew it: the eye's image and the part of the HUD's layer it takes, in pixels.

**Line 10**, before `bool OverlayCamera(const RE::NiCamera* a_cam, RE::NiCamera* a_out);`:

For another projection the game makes for the HUD's layer: a_out's worldToCam and port set so that projecting through it
lands where the overlay shows the target (the overlay's frustum, both eyes' average). Only those two fields are written.
False, a_out untouched, while the overlay's size isn't known or the camera's matrix doesn't fit its frustum. Any thread.
