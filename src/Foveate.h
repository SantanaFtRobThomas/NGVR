#pragma once
// needs NGVR's own DXVK build (tools/dxvk); with Proton's DXVK or plain D3D11 the interface is missing and nothing changes
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::foveate
{
    enum Stage : int { kGBuffer = 1, kLights = 2, kComposite = 4, kForward = 8 };

    bool Init(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx);

    void Enter(int a_eye, Stage a_stage, ID3D11Texture2D* a_mainDepth);
    void EnterSideBySide(Stage a_stage, ID3D11Texture2D* a_mainDepth);
    void SetDrawn(float a_x, float a_y);
    void Leave();

    // for NGVR's passes inside those stages that must stay full rate, like the borrow mask
    void Pause();
    void Resume();
}
