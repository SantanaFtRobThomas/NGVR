#pragma once
// DLSS and DLAA through NVIDIA Streamline. Optional: with [DLSS] bEnable=0 or NVIDIA's DLLs not installed, nothing here runs.
#include <cstdint>
#include <string>
#include <string_view>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::dlss
{
    void Init();                                                  // at plugin load, as early as Streamline asks
    void OnDevice(ID3D11Device* a_device, void** a_swapChain);    // when the game has its device. a_swapChain gets Streamline's proxy
    [[nodiscard]] bool Ready();                                   // turned on, started, and the card can do it
    // The share of each side of the eye the render targets are made at, for the session ([DLSS] fRenderFractionMax, or what the start's sMode
    // and fRenderFraction draw): 1 unless a mode that upscales is going to run.
    [[nodiscard]] float TargetShare();
    // Once a frame before the eyes: [DLSS] sMode, sPreset and fRenderFraction as they are now, taken for this frame. A mode that can't run on
    // the targets is refused (said in the log) and the last one kept.
    void LatchFrame();
    [[nodiscard]] float FrameShare();                             // the share of each side of the eye this frame draws, before bDynamic's ratio
    [[nodiscard]] std::string_view ModeNow();                     // the mode this frame runs: sMode, or the ladder's UltraPerformance
    [[nodiscard]] std::string_view ModelNow();                    // and its model
    [[nodiscard]] std::string_view LiveMode();                    // sMode as the frames take it (ModeNow is the rung's)
    // [DLSS] bDynamic's ladder, once a frame: 0 sMode and sPreset, 1 sDynamicLowModel, 2 UltraPerformance with sDynamicUltraModel.
    void SetRung(int a_rung);
    [[nodiscard]] int WholeRung();   // the rung a whole-size guard's frame runs: dlss::WholeRung(the live sMode, the targets' share)
    // The least share of each side of the eye DLSS takes as its input at its output, as NVIDIA's optimal settings give the mode's range:
    // [DLSS] bDynamic's floor. 0 until an eye has been upscaled.
    [[nodiscard]] float MinDrawnShare();
    // [DLSS] bMipBias with bDynamic: the bias put in the game's sampler table for this share of each side drawn (1 = the whole), in twentieths.
    void FollowRatio(float a_ratio);
    // The bias of the samplers the pixel stage has bound now, as a line for the log: the proof the game draws with FollowRatio's.
    [[nodiscard]] std::string BoundBias(ID3D11DeviceContext* a_context);

    struct EyeFrame
    {
        std::uint32_t    outputWidth = 0, outputHeight = 0;
        std::uint32_t    inputWidth = 0, inputHeight = 0;   // the picture's top-left corner the game drew (its dynamic resolution); 0 = the whole of colour
        ID3D11Texture2D* colour = nullptr;       // the finished picture, jittered
        ID3D11Texture2D* depth = nullptr;
        ID3D11Texture2D* motion = nullptr;       // current position to previous, in fractions of the picture
        float            jitterX = 0, jitterY = 0;   // in pixels: DlssLogic.h
        const float*     proj = nullptr;         // 16 floats, row major with no jitter
        const float*     current = nullptr;      // this eye's view and projection, unjittered
        const float*     previous = nullptr;     // and the same a frame ago
        float            camRight[3]{}, camUp[3]{}, camForward[3]{}, camPos[3]{};
        float            nearZ = 0, farZ = 0;
        std::uint64_t    frame = 0;
        bool             reset = false;          // no use looking at the history: a cut, a teleport, or the first frame
    };
    // The upscaled picture for that eye, kept until the next call, or nullptr if it failed: the caller keeps colour.
    [[nodiscard]] ID3D11Texture2D* Evaluate(ID3D11DeviceContext* a_context, int a_eye, const EyeFrame& a_frame);
}
