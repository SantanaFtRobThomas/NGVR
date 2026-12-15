#pragma once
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
    [[nodiscard]] bool Ready();
    [[nodiscard]] float TargetShare();
    // once a frame before the eyes; a mode that can't run on the targets is refused and the last kept
    void LatchFrame();
    [[nodiscard]] float FrameShare();                             // the share of each side of the eye this frame draws, before bDynamic's ratio
    [[nodiscard]] std::string_view ModeNow();
    [[nodiscard]] std::string_view ModelNow();
    [[nodiscard]] std::string_view LiveMode();                    // sMode as the frames take it (ModeNow is the rung's)
    // once a frame; rung 0 sMode and sPreset, 1 sDynamicLowModel, 2 UltraPerformance with sDynamicUltraModel
    void SetRung(int a_rung);
    [[nodiscard]] int WholeRung();
    // from NVIDIA's optimal settings for the mode; 0 until an eye has been upscaled
    [[nodiscard]] float MinDrawnShare();
    void FollowRatio(float a_ratio);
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
        const float*     previous = nullptr;
        float            camRight[3]{}, camUp[3]{}, camForward[3]{}, camPos[3]{};
        float            nearZ = 0, farZ = 0;
        std::uint64_t    frame = 0;
        bool             reset = false;          // no use looking at the history: a cut, a teleport, or the first frame
    };
    // valid until the next call; on nullptr the caller keeps colour
    [[nodiscard]] ID3D11Texture2D* Evaluate(ID3D11DeviceContext* a_context, int a_eye, const EyeFrame& a_frame);
}
