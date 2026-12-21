#pragma once
// [RayTracing] iProbe and bAmbientOcclusion: a D3D12 device beside the game's, tracing test boxes, the drawn scene or AO
#include <cstdint>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11UnorderedAccessView;
struct ID3D11ShaderResourceView;

namespace ngvr::rayprobe
{
    struct EyeInput
    {
        ID3D11Texture2D* depth = nullptr;    // the eye's depth, complete
        float            drawnW = 0, drawnH = 0;   // the corner the game drew, as its viewport; 0 = the whole texture
        const float*     viewProj = nullptr; // the jittered view-projection the depth was drawn with, without the eye's position
        const float*     eyePos = nullptr;
        bool             depthInverted = false;
        ID3D11Texture2D*           aoTarget = nullptr;   // the game's half-size AO picture, which the composite reads
        ID3D11UnorderedAccessView* aoUav = nullptr;
        ID3D11ShaderResourceView*  firstPerson = nullptr;   // the depth right after the first person's group, to leave it out
    };

    // [RayTracing] bAmbientOcclusion and nothing yet found that stops it
    [[nodiscard]] bool AoOn();
    // the eye's AO was handed to D3D12 at this AO pass, so the game's own isn't needed
    [[nodiscard]] bool AoTraced(int a_eye);

    // at the game's AO render for eyes 0 and 1, where the depth is final and ray-traced AO would go
    void AtAo(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, int a_eye, const EyeInput& a_in);
    // just before the game's composite reads the AO target: iProbeWait 3's wait, or the traced AO's wait and smoothing
    void BeforeComposite(ID3D11DeviceContext* a_ctx, int a_eye);
    // at the DLSS point, or after the eye's render without DLSS: iProbeWait 1's wait, then iProbe 5's picture
    void EyeDone(ID3D11DeviceContext* a_ctx, int a_eye, ID3D11Texture2D* a_colour, std::uint32_t a_drawnW, std::uint32_t a_drawnH);
    // the eye's last result, R32_FLOAT, for a dump; null until traced and while D3D12 may still write it
    [[nodiscard]] ID3D11Texture2D* Result(int a_eye);
    // once a frame: reads finished timings back and logs a window of them
    void OnPresent(std::uint64_t a_worldFrames);
}
