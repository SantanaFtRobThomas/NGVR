#pragma once
// Foveate.h - [Stereo] bFoveatedShading: the game's world shades its outer view coarser, through a shading-rate image that NGVR's own
// build of DXVK takes (tools/dxvk, its patch). Each eye's image is full rate within fFoveatedInner of the eye's own axis, 2 by 2 out to
// fFoveatedOuter, 4 by 4 beyond (by default never). Only the stages iFoveatedStages names: the G-buffer, the lights, the composite and forward,
// the last only with [Stereo] bFoveatedForward. With Proton's own DXVK, or plain D3D11, the interface isn't there and nothing changes.
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::foveate
{
    // Kinds of stage, as bits of iFoveatedStages.
    enum Stage : int { kGBuffer = 1, kLights = 2, kComposite = 4, kForward = 8 };

    // Once, with the game's device and context: looks for the interface. False and a line in the log if it's not there.
    bool Init(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx);
    bool Ready();

    // Around one of the game's world stages for an eye (0 or 1), the main depth giving the size it renders at.
    void Enter(int a_eye, Stage a_stage, ID3D11Texture2D* a_mainDepth);
    // [Stereo] bSinglePass's G-buffer, drawn into targets two eyes wide: each eye's rates in its half.
    void EnterSideBySide(Stage a_stage, ID3D11Texture2D* a_mainDepth);
    // The part of each eye's target this frame draws, from its top left, as fractions of its sides: the renderer's dynamic resolution
    // ([Debug] iDynamicResTestMode 3). 1, 1 (the whole target) unless set; the rates follow the drawn part's axis.
    void SetDrawn(float a_x, float a_y);
    void Leave();

    // Around NGVR's own passes inside those stages that must stay full rate (the borrow mask).
    void Pause();
    void Resume();
}
