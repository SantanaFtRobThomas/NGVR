# Comments from src/Dlss.h

Every comment taken out of `src/Dlss.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cstdint>`:

DLSS and DLAA through NVIDIA Streamline. Optional: with [DLSS] bEnable=0 or NVIDIA's DLLs not installed, nothing here runs.

**Line 15**, after `[[nodiscard]] bool Ready();`: turned on, started, and the card can do it

**Line 16**, before `[[nodiscard]] float TargetShare();`:

The share of each side of the eye the render targets are made at, for the session ([DLSS] fRenderFractionMax, or what the start's sMode
and fRenderFraction draw): 1 unless a mode that upscales is going to run.

**Line 19**, before `void LatchFrame();`:

Once a frame before the eyes: [DLSS] sMode, sPreset and fRenderFraction as they are now, taken for this frame. A mode that can't run on
the targets is refused (said in the log) and the last one kept.

**Line 23**, after `[[nodiscard]] std::string_view ModeNow();`: the mode this frame runs: sMode, or the ladder's UltraPerformance

**Line 24**, after `[[nodiscard]] std::string_view ModelNow();`: and its model

**Line 26**, before `void SetRung(int a_rung);`:

[DLSS] bDynamic's ladder, once a frame: 0 sMode and sPreset, 1 sDynamicLowModel, 2 UltraPerformance with sDynamicUltraModel.

**Line 28**, after `[[nodiscard]] int WholeRung();`: the rung a whole-size guard's frame runs: dlss::WholeRung(the live sMode, the targets' share)

**Line 29**, before `[[nodiscard]] float MinDrawnShare();`:

The least share of each side of the eye DLSS takes as its input at its output, as NVIDIA's optimal settings give the mode's range:
[DLSS] bDynamic's floor. 0 until an eye has been upscaled.

**Line 32**, before `void FollowRatio(float a_ratio);`:

[DLSS] bMipBias with bDynamic: the bias put in the game's sampler table for this share of each side drawn (1 = the whole), in twentieths.

**Line 34**, before `[[nodiscard]] std::string BoundBias(ID3D11DeviceContext* a_context);`:

The bias of the samplers the pixel stage has bound now, as a line for the log: the proof the game draws with FollowRatio's.

**Line 47**, after `const float*     previous = nullptr;`: and the same a frame ago

**Line 53**, before `[[nodiscard]] ID3D11Texture2D* Evaluate(ID3D11DeviceContext* a_context, int a_eye, const EyeFrame& a_frame);`:

The upscaled picture for that eye, kept until the next call, or nullptr if it failed: the caller keeps colour.
