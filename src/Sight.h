#pragma once
#include "Headset.h"
#include "MathLogic.h"

struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11ShaderResourceView;

namespace ngvr::blit { struct GlowLook; }

namespace ngvr::sight
{
    // render thread, after Hands places the gun; tracking space, metres
    void Set(bool a_any, const math::Vec3& a_from, const math::Vec3& a_to, bool a_hit);

    // render thread, from Hands; tracking space, metres
    void SetMarks(const bool a_any[2], const math::Vec3 a_at[2]);

    // set on the render thread from Hands; tracking space, metres
    struct SlotRing
    {
        math::Vec3 at;
        float      radius = 0;
        bool       acts = false;
        bool       square = false; // [Holsters] bZones: a square's outline, radius half its width
    };
    void SetSlotRings(const SlotRing* a_rings, int a_count);

    // the eye's depth as the game left it after its world; projection d = p22 + p32 / z
    struct EyeDepth
    {
        ID3D11ShaderResourceView* srv = nullptr;
        float p22 = 1.0f, p32 = -3.0f;
        bool  firstInWorld = false;   // the first-person pass drew with the world's depth too ([Stereo] bFirstPersonInWorld), not under 0.01
        float drawnX = 1, drawnY = 1;   // the part of it the eye drew, from its top left, as shares of its sides ([Debug] iDynamicResTestMode 3)
    };

    // also used for the workshop's placing beam ([Workshop] bPointerBeamDepth)
    void DepthInto(blit::GlowLook& a_look, const EyeDepth& a_depth);

    // call with the HUD, while that eye's depth is still the game's
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, const EyeDepth& a_depth = {});
}
