#pragma once
// Markers.h - the HUD's floating quest markers, projected so the overlay shows each over its target.

namespace ngvr::markers
{
    // [UI] bMarkersOnOverlay: hooks the one call that copies the world camera for the HUD's markers (1.11.240 only).
    void Install();
    // The overlay as Stereo.cpp last drew it: the eye's image and the part of the HUD's layer it takes, in pixels.
    void SetOverlaySizes(float a_eyeW, float a_eyeH, float a_stageW, float a_stageH);
}
