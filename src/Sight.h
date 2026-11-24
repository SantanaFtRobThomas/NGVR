// Sight.h - a laser sight: a beam from the muzzle along the barrel to what it meets, and a dot there. [Sight]. And the grab marker's dot, drawn the same way ([Grab] bMarker).
#pragma once
#include "Headset.h"
#include "MathLogic.h"

struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11ShaderResourceView;

namespace ngvr::blit { struct GlowLook; }

namespace ngvr::sight
{
    // Render thread, from Hands once the gun's placed: the beam in tracking space, metres. a_any false for none this frame.
    void Set(bool a_any, const math::Vec3& a_from, const math::Vec3& a_to, bool a_hit);

    // Render thread, from Hands: where each hand's grab marker goes, in tracking space, metres. a_any[i] false for none.
    void SetMarks(const bool a_any[2], const math::Vec3 a_at[2]);

    // Render thread, from Hands: the holsters' slots to draw as rings ([Holsters] iShowSlots), in tracking space, metres. a_count 0 for none.
    struct SlotRing
    {
        math::Vec3 at;
        float      radius = 0;
        bool       acts = false;   // a press there would act: drawn in [Holsters] fShowAct's colour
        bool       square = false; // [Holsters] bZones: a square's outline, radius half its width
    };
    void SetSlotRings(const SlotRing* a_rings, int a_count);

    // The eye's own depth as the game left it after its world, and the world's projection's d = p22 + p32 / z: what hides the beam
    // behind the gun, the hands or a wall ([Sight] bDepthTest). No view: drawn over all.
    struct EyeDepth
    {
        ID3D11ShaderResourceView* srv = nullptr;
        float p22 = 1.0f, p32 = -3.0f;
        bool  firstInWorld = false;   // the first-person pass drew with the world's depth too ([Stereo] bFirstPersonInWorld), not under 0.01
        float drawnX = 1, drawnY = 1;   // the part of it the eye drew, from its top left, as shares of its sides ([Debug] iDynamicResTestMode 3)
    };

    // a_look hidden where a_depth has something nearer than it: the world's and the first-person pass's ranges as the game wrote them.
    // Nothing if a_depth has no view. Also the workshop's placing beam's ([Workshop] bPointerBeamDepth).
    void DepthInto(blit::GlowLook& a_look, const EyeDepth& a_depth);

    // Over an eye's picture, with the HUD, while that eye's depth is still the game's.
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, const EyeDepth& a_depth = {});
}
