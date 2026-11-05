// Sight.h - a laser sight: a beam from the muzzle along the barrel to what it meets, and a dot there. [Sight]. And the grab marker's dot, drawn the same way ([Grab] bMarker).
#pragma once
#include "Headset.h"
#include "MathLogic.h"

struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::sight
{
    // Render thread, from Hands once the gun's placed: the beam in tracking space, metres. a_any false for none this frame.
    void Set(bool a_any, const math::Vec3& a_from, const math::Vec3& a_to, bool a_hit);

    // Render thread, from Hands: where each hand's grab marker goes, in tracking space, metres. a_any[i] false for none.
    void SetMarks(const bool a_any[2], const math::Vec3 a_at[2]);

    // Over an eye's picture, with the HUD.
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
}
