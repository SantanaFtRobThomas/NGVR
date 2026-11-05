# NGVR wishlist

Parked and planned work, numbered so logs and commits can refer to it. The must-haves are in `PLAN.md`; this is
what comes after or alongside them.

1. **DLSS / DLAA (and FSR for AMD) per eye.** Where the GPU is the limit, upscale each eye from a lower render
   resolution; where it isn't, DLAA replaces the game's TAA, which has one history and smears between the eyes.
   Route: NVIDIA Streamline as FO4 Community Shaders (GPL-3.0, same game version) and CSAH-VR (GPL-3.0, per-eye on
   FO4VR) do it; the Streamline SDK is MIT and its runtime DLLs are redistributable with the mod. Needs motion
   vectors (render target 32, `kGBufferMotionVectors`) and depth per eye, and the jitter fed to the camera. Measure
   first: `tools/testrun.sh` with the fake headset at `iEyeWidth=2624 iEyeHeight=2860` in a downtown cell gives the
   pure render cost per frame (no compositor wait).
   References read on 2026-11-04: CSAH-VR `src/Features/dlaa/StreamlineBackend.{h,cpp}` (1,150 lines: loads
   `sl.interposer.dll` by hand, one `sl::ViewportHandle(eye)` per eye, `setEyeConstants` builds view-to-clip,
   clip-to-previous-clip, jitter, motion-vector scale, camera basis, near/far/FOV per eye, then `slEvaluateFeature`
   per eye with colour, depth, motion vectors and output); FO4 Community Shaders `features/Upscaling/src/Streamline.cpp`
   (2,100 lines, flat; also the DX12 swap-chain proxy that frame generation needs, which we don't). Our inputs exist:
   colour in render target 3, depth target 1, motion vectors in target 32, jitter from `BSGraphics::State::
   UpdateTemporalData`. Estimate: a week once the TAA jitter is understood.
   On the 5060 Ti expect about 3 ms of margin at Boston Common with the cheap presets, plus anti-aliasing; see
   `docs/DLSS-AND-Z3D.md`, which also answers whether Z3D plus a Vulkan renderer is a better route (it is not, for
   the must-haves). First check whether NGX starts for a D3D11 plugin under Proton.

2. **Menus on a cylindrical curve, as in FO4VR.** The panel is a flat quad today (`Panel.cpp`). Curved, its edges sit the same distance from the eye, which helps wide menus and small text. The laser's hit test and the mouse position have to follow the curve (`UiLogic.h`). Best done after the separate UI target, which gives it the extra resolution to spend.

3. **Dynamic resolution per frame, as in Half-Life: Alyx.** Watch GPU time and lower the render size before a frame runs late, so busy scenes hold 72 Hz and quiet ones stay sharp. The flat engine already has machinery for this: `bUseAutoDynamicResolution:Display`, `BSImagespaceShaderUpsampleDynamicResolution`, and in CommonLibF4 `RenderTargetManager::SetEnableDynamicResolution` and `SetUseDynamicResolutionViewportAsDefaultViewport`. None of it has been tried under VR, and every eye-sized target has to work with it. It should pair well with item 1: DLSS takes a changing input size and upscales to a fixed output, so resolution changes wouldn't show as a jump. Needs a GPU time that can be trusted: SteamVR's "game's GPU work" follows real load (`HANDOFF.md`, "Render size, the stream and sharpness"), while its dropped frame summary doesn't.

4. **God rays at the eyes' view.** Off in stereo (`[Stereo] bGodRays=0`) because they draw hard-edged haze across the sky, which the game's own narrower view doesn't show. See "The haze" in `HANDOFF.md`. The console has `gr` commands (`gr grid`, `gr quality`, `maxcascade`) to try first. CSAH-VR lists god rays among its single-camera fixes on FO4VR.
