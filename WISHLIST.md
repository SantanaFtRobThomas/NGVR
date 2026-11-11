# NGVR wishlist

Parked and planned work, numbered so logs and commits can refer to it. The must-haves are in `PLAN.md`; this is
what comes after or alongside them.

1. **DLSS / DLAA per eye: built, off by default (`[DLSS] bEnable`).** One Streamline viewport per eye, on D3D11, with motion vectors and jitter proved against the frame's camera matrices. How to run it, what it costs and what's untested are in "DLSS" in `HANDOFF.md`. Still open here:
   - **The real headset.** Everything so far ran on the fake headset. Streamline's swap chain proxy has never run with SteamVR and ALVR.
   - **FSR or XeSS for other GPUs,** and the game's own TAA at eye size as a fallback that needs no vendor SDK. Native TAA goes blue and black at eye-sized targets today: its second colour target is window-sized and outside the pool, so the bind is probably refused (inferred, not traced).
   - **How NVIDIA's DLLs reach users.** They aren't redistributable with a GPL mod as things stand, see "NVIDIA's DLLs" in `PLAN.md`. NGVR only loads them at run time, from a folder the user fills.

2. **Menus on a cylindrical curve, as in FO4VR.** The panel is a flat quad today (`Panel.cpp`). Curved, its edges sit the same distance from the eye, which helps wide menus and small text. The laser's hit test and the mouse position have to follow the curve (`UiLogic.h`). Best done after the separate UI target, which gives it the extra resolution to spend.

3. **Dynamic resolution per frame, as in Half-Life: Alyx.** Watch GPU time and lower the render size before a frame runs late, so busy scenes hold 72 Hz and quiet ones stay sharp. The flat engine already has machinery for this: `bUseAutoDynamicResolution:Display`, `BSImagespaceShaderUpsampleDynamicResolution`, and in CommonLibF4 `RenderTargetManager::SetEnableDynamicResolution` and `SetUseDynamicResolutionViewportAsDefaultViewport`. None of it has been tried under VR, and every eye-sized target has to work with it. It should pair well with item 1: DLSS takes a changing input size and upscales to a fixed output, so resolution changes wouldn't show as a jump. Needs a GPU time that can be trusted: SteamVR's "game's GPU work" follows real load (`HANDOFF.md`, "Render size, the stream and sharpness"), while its dropped frame summary doesn't.

4. **God rays at the eyes' view.** Off in stereo (`[Stereo] bGodRays=0`) because they draw hard-edged haze across the sky, which the game's own narrower view doesn't show. See "The haze" in `HANDOFF.md`. The console's `gr maxcascade` and `gr grid` don't move the edge and `gr quality 3` only softens it (grw runs, HANDOFF "The haze"); next is the projection the library is given per eye. CSAH-VR lists god rays among its single-camera fixes on FO4VR.

5. **The Pip-Boy's frame round the flat menus.** The user, 2026-11-12: a rounded outline in the HUD colour round the flat menus, the transfer menu and the workbenches, as the projected Pip-Boy has. Built 2026-11-12: `[UI] bMenuFrame` ("The frame round other menus" in `HANDOFF.md`). Not seen in the headset. The weapons bench's menu checked (mfr8), after fixing `[UI] bPanelOnlyForInput`, which had left the benches' menu off the panel.
