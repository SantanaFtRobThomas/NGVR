#pragma once
// Markers.h - the HUD's floating quest markers, projected so the overlay shows each over its target.

namespace ngvr::markers
{
    // [UI] bMarkersOnOverlay: hooks the one call that copies the world camera for the HUD's markers (1.11.240 only).
    void Install();
    // The overlay as Stereo.cpp last drew it: the eye's image and the part of the HUD's layer it takes, in pixels.
    void SetOverlaySizes(float a_eyeW, float a_eyeH, float a_stageW, float a_stageH);
    // For another projection the game makes for the HUD's layer: a_out's worldToCam and port set so that projecting through it
    // lands where the overlay shows the target (the overlay's frustum, both eyes' average). Only those two fields are written.
    // False, a_out untouched, while the overlay's size isn't known or the camera's matrix doesn't fit its frustum. Any thread.
    bool OverlayCamera(const RE::NiCamera* a_cam, RE::NiCamera* a_out);
}
