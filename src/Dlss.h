#pragma once
// DLSS and DLAA through NVIDIA Streamline. Optional: with [DLSS] bEnable=0 or NVIDIA's DLLs not installed, nothing here runs.
#include <cstdint>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::dlss
{
    void Init();                                                  // at plugin load, as early as Streamline asks
    void OnDevice(ID3D11Device* a_device, void** a_swapChain);    // when the game has its device. a_swapChain gets Streamline's proxy
    [[nodiscard]] bool Ready();                                   // turned on, started, and the card can do it
    [[nodiscard]] float RenderFraction();                         // how much of the output each eye renders: 1 unless a mode that upscales is going to run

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
