# FSR and XeSS in NGVR

Written 2026-11-26 for the user's question: "Give me a report how this all might work with FSR and XeSS." Nothing here is built.
"Measured" means an NGVR run; "sourced" means a link below; "inferred" means neither.

## The short answer

- On the user's NVIDIA card DLSS stays the right upscaler. FSR and XeSS matter for players on AMD and Intel cards, who today get
  no upscaler. With `[Stereo] bDisableTAA=1` and DLSS off the eyes had no antialiasing at all (measured: hcN8's still at Diamond
  City, 26 November, shows stair-stepped cables and lattice; the game's FXAA runs after each eye's picture is taken, haF1), until
  `[Stereo] bEdgeAntialias`, an FXAA-like pass of NGVR's own (0.24 ms of GPU for both eyes at Diamond City, haE1).
- Everything NGVR already gives DLSS carries over: per-eye contexts, the jitter, depth, motion in fractions of the picture, the
  projection, the reset on cuts, and mode 3's drawn corner as a per-frame input size (`[DLSS] bDynamic`). Both FSR 3.1 and XeSS
  take a per-frame render size inside a maximum (as their APIs are known; not fetched tonight).
- The hard part is the API, not the inputs. Neither ships a D3D11 path that runs on every card:
  - FSR 3.1's SDK has D3D12 and Vulkan backends only, and 3.1 dropped the custom backends that let 2.x be ported (sourced).
  - XeSS on D3D11 runs on Intel Arc only; its Vulkan path runs on other vendors' cards with three device features (sourced).
- The CPU work of the past nights (the wait governor, `sDxvkCachedResources`, the culls) doesn't depend on the upscaler.

## Three ways in

| Route | Where it runs | What it takes | Kind |
|---|---|---|---|
| A. Vulkan backend on DXVK's own device | Linux/Proton (and Windows with DXVK) | `IDXGIVkInteropDevice` (GetVulkanHandles, LockSubmissionQueue, TransitionSurfaceLayout) and `IDXGIVkInteropSurface::GetVulkanImageInfo` give the VkDevice, the queue and each texture's VkImage; the upscaler records into a command buffer NGVR submits on DXVK's queue. dxvk-nvapi runs DLSS this way. XeSS also needs `shaderIntegerDotProduct`, `shaderStorageReadWithoutFormat` and `mutableDescriptorType` enabled on DXVK's device: NGVR's patched DXVK can turn them on. | interfaces read in /home/callum/dxvk-ngvr/src/src/dxgi/dxgi_interfaces.h; the rest inferred |
| B. A D3D12 device beside the game's D3D11 | Windows | Shared textures and a shared fence each eye (D3D11On12 or NT handles), the upscaler's D3D12 backend in between. OptiScaler does this ("a background DirectX12 device"). Its code is GPL-3.0, so it can be ported with its notices kept, as NGVR is GPL-3.0-or-later. A copy across and a fence wait each eye, cost unmeasured. | sourced (OptiScaler README); cost inferred |
| C. FSR 2.2 ported to D3D11 | Everywhere | FSR 2.x is MIT and had custom backends; its compute shaders as D3D11 dispatches. OptiScaler ships an "FSR 2.2.1 native DX11", so it's possible. The oldest quality of the three. | sourced (OptiScaler README); effort inferred |

A fourth, with no NGVR code: OptiScaler itself, installed by the player, swapping NGVR's DLSS calls for FSR or XeSS. NGVR calls DLSS
through Streamline on D3D11; whether OptiScaler catches that path, and on a non-NVIDIA card where Streamline won't start DLSS at
all, is untested (inferred: probably not without changes).

Route A first if built: the user plays under Proton, NGVR already patches DXVK, and one Vulkan path serves both FSR 3.1 and XeSS.

## What changes inside NGVR

- **A second upscaler beside `Dlss.cpp`**: the same `EyeFrame` in, an upscaled texture out. `[DLSS] sMode` would grow a vendor
  key, such as `[Upscale] sMethod=DLSS|FSR|XeSS`, read at the start (inferred).
- **Jitter**: FSR wants its own phase count (`ffxFsr3GetJitterPhaseCount`) and offsets; NGVR's jitter is already per-upscaler in
  `DlssLogic.h` (inferred from the code).
- **Motion**: NGVR gives current to previous in fractions of the picture; FSR takes a `motionVectorScale` to convert them (from
  the FSR API as known, not fetched tonight).
- **A reactive mask**: FSR and XeSS ghost on transparent effects without one. FO4's smoke, fire and muzzle flashes would need the
  forward pass's alpha written to a mask. DLSS has no such input. This is the biggest new piece (inferred).
- **Exposure**: FSR's auto-exposure flag, as DLSS's is used now (inferred).
- **Cost**: DLSS's evaluate here is about 1.8 ms an eye, output-bound (measured, HANDOFF). FSR's and XeSS's on the user's card are
  unmeasured. Without any upscaler, at the user's 0.8 scale, the GPU's work at Diamond City was 11.39 ms against 13.03 with DLSS
  Quality (measured, hcN8 and hcW1): DLSS costs more than it saves there.

## Quality, in VR

- Published comparisons put DLSS ahead of XeSS, and XeSS's DP4a path on non-Intel cards ahead of or level with FSR 3.1, with FSR
  showing more shimmer and disocclusion fizz (as widely reported; no source fetched tonight, and no stereo tests known).
- In a headset each eye's history differs, so shimmer that differs between eyes reads as sparkle. That favours the stabler
  upscaler, and a native-AA mode (FSR's and XeSS's equivalents of DLAA) where the GPU has room (inferred).
- FSR 4 is machine-learned and was launched for RDNA 4 cards (as known, not fetched tonight); whether its source is published is
  unconfirmed.
- Frame generation from either doesn't fit: the headset runtime reprojects, and generated frames add latency (inferred).

## Licences

- FSR (FidelityFX SDK): MIT. Fine to ship with NGVR.
- XeSS: Intel's own licence, binaries only, no modification (sourced, press). Read its licence file before shipping the DLL.
- OptiScaler: GPL-3.0. NGVR is GPL-3.0-or-later, so its code can be ported: keep its copyright notices, mark the files changed, and credit it as FRIK and ROCK are credited.
- DXVK's interop headers: zlib, as DXVK.

## Sources

- AMD, FSR 3.1 release: https://gpuopen.com/learn/amd_fsr_3_1_release/
- AMD, FSR 3.1 overview and integration (DX12 and Vulkan): https://gpuopen.com/presentations/2024/FidelityFX_Super_Resolution_3-1_Release-Overview_and_Integration.pdf
- AMD, migrating from FSR 3.0 to 3.1 (custom backends no longer supported): https://gpuopen.com/?p=57914
- Intel, XeSS-SR developer guide: https://www.intel.com/content/www/us/en/developer/articles/technical/xess-sr-developer-guide.html
- Intel XeSS 2.0.1 release notes (D3D11 on Arc only; Vulkan on other vendors with the three features): https://newreleases.io/project/github/intel/xess/release/v2.0.1
- Tom's Hardware, XeSS 2.0 SDK licence: https://tomshardware.com/pc-components/gpus/intel-finally-releases-the-xess-2-0-sdk-for-developers-technology-still-gated-by-closed-source-barriers
- OptiScaler README (D3D11 paths, the background D3D12 device): https://cdn.jsdelivr.net/gh/optiscaler/optiscaler@master/README.md
