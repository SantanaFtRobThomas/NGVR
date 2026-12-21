#pragma once
// shading rates come from NGVR's own DXVK (tools/dxvk) or, on Windows, NVIDIA's NVAPI; with neither nothing changes
#include <cstddef>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11PixelShader;
struct ID3D11ShaderResourceView;
struct ID3D11Texture2D;

namespace ngvr::foveate
{
    enum Stage : int { kGBuffer = 1, kLights = 2, kComposite = 4, kForward = 8 };

    bool Init(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx);

    // the G-buffer's a_albedo is read before the lights, to find where it's finer than the coarse rate
    void Enter(int a_eye, Stage a_stage, ID3D11Texture2D* a_mainDepth, ID3D11ShaderResourceView* a_albedo = nullptr);
    void EnterSideBySide(Stage a_stage, ID3D11Texture2D* a_mainDepth);
    void SetDrawn(float a_x, float a_y);
    void Leave();

    // for NGVR's passes inside those stages that must stay full rate, like the borrow mask
    void Pause();
    void Resume();

    // only for NVAPI, since NGVR's DXVK finds the cut-out shaders itself
    void NotePixelShader(ID3D11PixelShader* a_shader, const void* a_code, std::size_t a_size);
}
