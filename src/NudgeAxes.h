// NudgeAxes.h - nudge mode's X, Y and Z ([Workshop] fNudgeAxisMetres): three beams from what's held along the frame's axes, red, green
// and blue as the nudge wheel's buttons, so you can see which way a nudge goes.
#pragma once
#include "Headset.h"

struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::nudgeaxes
{
    // Over an eye's picture, with the HUD and the sight, while something's held to nudge (Workshop.h NudgeAxes).
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
}
