# HANDOFF: how to pick up NGVR

What's here: `PLAN.md` (the verdict, architecture, phases, decisions), this file (what was done, found and left open,
by session), `tools/` (launcher, Address Library reader), `src/` (the plugin), `tests/` (logic tests run under Wine),
`extern/` (CommonLibF4 and OpenVR as submodules), `re/` (disassembly and Address Library copies, never published).

## House rules
- Two independent sources for every game address or layout, in a comment beside it (CommonLibF4 name + Address Library
  ID, Community Shaders / DRS / FRIK source, or the disassembly in `re/text.asm`).
- Pure decisions go in `*Logic.h` headers with a test in `tests/`; game and Windows glue stays in the `.cpp`.
- Every tunable is a setting: a code default in `src/Config.h`, read in `Config.cpp`, documented in `NGVR.ini`.
- Never copy from unlicensed references (F4SEVR, fnvvr, Neanka/f4sevr): addresses only. GPL-3.0 sources may be ported
  with attribution in the file header.
- Commit each finished change with what and why. Don't push without being asked.
- Restore any user file changed for a test (the installed `NGVR.ini` is the user's once they've edited it).

## Building and running
- `./build.sh [--install] [--debug] [--clean]`: CMake + Ninja + msvc-wine (`cmake/msvc-wine-x64.cmake`), spdlog fetched at
  configure time, CommonLibF4 and commonlib-shared built from `extern/` as static libraries. `--install` copies NGVR.dll,
  its PDB, `NGVR.ini` (only if absent) and Valve's `openvr_api.dll` into the game.
- `tools/launch_fo4.sh [--debug] [--no-f4se]` runs the game through F4SE under Proton Experimental on the RTX. Logs:
  `My Games/Fallout4/F4SE/NGVR.log` (in the prefix), `logs/` for Proton and DXVK.
- Unattended test: launch in the background, poll `NGVR.log` for a marker line, `pkill -f '^Z:\\.*Fallout4\.exe'`.
- Window shot of the game alone: `xprop -root _NET_CLIENT_LIST`, the window with WM_CLASS `steam_app_377160`, `import -window`.

## Test cells
`coc` names that exist (CELL EDIDs, read from Fallout4.esm with the records decompressed; most exterior cells are
`<Place>Ext`): `SanctuaryExt` (light), `ConcordExt`, `LexingtonExt`, `CorvegaAssemblyPlantExt`, `CambridgePDExt`,
`DiamondCityExt`, `GoodneighborExt`, `BostonCommonExt` (downtown, heavy), `FaneuilHallExt`, `TrinityPlazaExt`,
`Financial18Ext`. `CorvegaAssemblyPlantExt` drops the player into the raiders and they die within seconds, so it's
no use for measurements. A wrong name does nothing and the run sits at the main menu (world renders stay 0 in the log).

## Session 1 (2026-11-04)
Feasibility investigation (see `PLAN.md`), environment, and the start of phase 1.

Done:
- F4SE 0.7.9 built from source and installed; Address Library 1.11.240 and 1.10.163 installed.
- Plugin skeleton: version data, `F4SE::Init`, message listener, INI reader (`ConfigLogic.h`, tested), settings.
- Verified in-game: plugin loads, runtime index 2 (AE), Address Library resolves `Main`, `PlayerCamera`, the renderer's
  device and swap chain (`logs/` and the first NGVR.log).
- Headset interface (`Headset.h`) with an OpenVR backend and a fake backend for unattended runs.
- Present hook on the game's swap chain (`Stereo.cpp`): copies the back buffer and submits it to both eyes, then
  `WaitGetPoses`. Camera hook on `PlayerCamera::Update` (`Camera.cpp`): turns the camera root to the headset's gaze,
  laid onto the game's own heading. Maths in `MathLogic.h` (tested).

Findings:
- The flat exe isn't SteamStub-encrypted; `objdump` is enough for most lookups.
- The Address Library file for FO4 is `u64 count` then `(u64 id, u64 offset)` pairs (`tools/addrlib.py`).
- `REX::ERROR` collides with wingdi's `ERROR` macro once `<d3d11.h>` is included: `#undef ERROR` after the include.
  Windows headers also define `small` (as `char`) and `MAX_PATH`; don't name anything `small`, and `REX::W32::MAX_PATH`
  breaks in a file that includes `<d3d11.h>`.
- commonlib-shared's own CMakeLists wants an installable spdlog export; building it as a plain static library avoids that.
- `vrcmd --info` (SteamVR's `bin/linux64`) lists the tracked devices SteamVR has without starting anything.
- `pgrep -f Fallout4.exe` matches your own watcher shells whose command text names the exe: match the Wine command line
  with `^Z:.*Fallout4\.exe` instead. Two test runs were spent on a build that was never installed because of this,
  and `build.sh | grep` hid the refusal: use `set -o pipefail` in test chains.

- The game calls `PlayerCamera::Update` (vtable slot 3, `0x140827c80`) directly from two places in its own code
  (`re/text.asm` at `0x141026035` and `0x1410273a6`), so a vtable hook alone never fires in play: both call sites are
  hooked too (`Camera.cpp`), for 1.11.240 only until they get Address Library IDs.
- Call-site hooks need trampoline space: `F4SE::Init(..., { .trampoline = true, .trampolineSize = N })`. Without it
  CommonLib shows a modal "Failed to handle allocation request" box, and the game looks hung. A hung game with no log
  line after a hook install means a dialog: list X windows (`tools/shot.sh` logic) and look for one titled `NGVR.dll`.
- `coc SanctuaryExt` from the main menu through `RE::Console::ExecuteCommand` on the game thread starts a new game there
  in about 20 s: `[Debug] sStartupCommands`, with `fQuitAfterSeconds` to end the run by itself.

- `NiMatrix3` rows are the node's local axes in world space (row-vector convention). The camera root
  ('WorldRoot CameraNode', parent WorldRoot) has rows (right, forward, up): forward is local +y, up +z, right +x. Its child
  'WorldRoot Camera' (the NiCamera the renderer uses) has rows (forward, up, right): local +x forward, +y up, +z right,
  which matches NVVR's note for New Vegas. The game rewrites the root's rotation every frame, so a post-Update override
  doesn't accumulate.

- OpenVR under Proton works from the plugin with Valve's own `openvr_api.dll` in the game folder: `VR_Init` took 2 s,
  Quest 2 through the `oculus` driver, 2624x2860 per eye at 72 Hz, valid poses with the headset on the desk (y 1.10 m).
  `Submit` fails once on the first frame (error 101) and then works. An earlier "hang" was a stale DLL, not VR_Init.
- The world render for a frame is `DrawWorld::Render_PreUI` (CommonLibF4 ID 2318321, `0x1421f9c90`): LightUpdate,
  MainAccum (culling), DeferredPrePass, DeferredLightsImpl, DeferredComposite, Forward, god rays, ImageSpaceManager
  effect ranges, then AccumulateScene/RenderScene for a last scene. This is the function phase 2 runs once per eye.

Phase 1 exit criterion met apart from the human check: the headset shows the flat frame in both eyes and the camera
follows the pose. Nobody has worn it yet.

- Render targets at 1280x720 after `DrawWorld::Imagespace` (dump at frame 1500, Sanctuary): 1 kMain, 2 kMainCopy, 3, 4 are
  R11G11B10_FLOAT (26); 5, 6 RGBA16F (10); 17, 18 hold the Scaleform HUD layers (RGBA8, the HUD drawn on black); 22 the
  albedo G-buffer (sRGB), 24/26/27 normals and motion; 16, 25, 30, 34, 45-47 RGBA8 but black at that point. The back
  buffer still shows the previous frame then: the finished picture is composited onto it later in the caller.
  `[Debug] iDumpFrame=N` writes these as BMPs into `Data/F4SE/Plugins/NGVR-dumps/` (`tools/` has no viewer: `magick`).

- With the back buffer cleared to magenta after each Present (`[Debug] bMarkBackBuffer`), it is still magenta after
  `Render_PreUI` and already carries the world *and the HUD* after `DrawWorld::Imagespace`: that one function tonemaps to
  the back buffer and composites the Scaleform HUD layers (targets 17/18, `kHUDGlass` 24/25 are its glass effect). The
  tonemapped world without HUD is in render target 3 (unnamed in CommonLibF4, between kMainCopy and kSSRPrepass,
  R11G11B10_FLOAT, linear) after Imagespace; 2 and 4 hold near copies. `[Stereo] iWorldTarget` names it.
- Of the five calls after Imagespace in the frame function, the first three (IDs 2284888, 2284747, 2224097) weren't
  taken at Sanctuary; 2318323 and 2318369 don't change the picture. Inside 2318323, ID 2318516 wasn't taken either.

- **True stereo works** (session 1, late): `HookedRenderPreUI` renders the world twice, moving the camera root by the
  eye-to-head offset in its own axes and setting the NiCamera frustum from the eye's tangents before each call, runs
  `DrawWorld::Imagespace` itself after the left eye (under the renderer lock) and copies render target 3 for each eye.
  The camera root edits on the render thread do reach the renderer. Measured on the dumps with the fake headset
  (6.4 cm IPD, 1280x720): the right eye's content shifts left by 2 px at the horizon and 16 px at the near ground,
  the correct parallax. The eyes have no HUD; the window shows the right eye with the HUD.

- SteamVR refuses R11G11B10_FLOAT submissions (error 105), so `Blit.cpp` converts the world target into RGBA8 with sRGB
  encoding through a fullscreen triangle (HLSL compiled at run time by `d3dcompiler_47`, which Proton's own copy handles
  for this shader); the context state it touches is saved and restored. Submit then succeeds on every frame but the
  first (error 101 once, harmless so far).
- Timing at 1280x720, vsync on, Sanctuary, Quest 2 connected (`timing:` lines every 600 frames): world L 3.8 ms,
  image L 0.1, world R 2.5, image R 0.1-0.5, Present 8-13 (the vsync wait), pose wait 1.2: 60 fps, vsync-bound. The
  first world render includes culling and light updates the second reuses.

- At the Quest's width (Fallout4Prefs `iSize W=2624, iSize H=2860`, which the game clamps to 2624x1900 for the window,
  `iPresentInterval=0`): 72 fps, paced by `WaitGetPoses` (7.6-12 ms of pose wait), both eye renders 5-6 ms of CPU.
  So two full eye renders fit 72 Hz at Sanctuary on the RTX 5060 Ti. The window path can't reach 2860 tall: the
  render-target size has to be decoupled from the window (phase 2 work).
- Seen by the user on the real-frustum dumps (`shots/dumps/t19-sheet.png`): the ground washed out and the foreground
  bush smeared ("pixel repeat"). Suspects: depth-based image-space effects taking their projection from the game's FOV
  rather than the frustum, and TAA history shared between the eyes. `[Stereo] bUseEyeFrustum=0` and
  `sAntiAliasing=FXAA` runs (`shots/dumps/t21a-*`, `t21b-*`) separate the two.

- Real-headset A/B at 2624x1900 (`shots/dumps/t21-sheet.png`): with `sAntiAliasing=FXAA` the foreground bush is crisp,
  with TAA it smears, so the smear is TAA history shared between the eyes (one Imagespace pass per eye, one history).
  Fix to do: per-eye TAA history (swap the history targets per eye) or TAA off in VR. Weather is random per new game:
  `fw 2B52A` (CommonwealthClear) in the startup commands keeps runs comparable; `tools/testrun.sh` does that.

- **The missing road** (the user spotted it; `shots/dumps/t23-` to `t27-sheet.png`): not stereo, not previs
  (`bUsePreCulledObjects=0` and `bUseCombinedObjects=0` changed nothing), not the double render. It appeared with head
  tracking alone (`t26-sheet.png`), even with an identity pose (`t27`). Cause: the camera root's local x is its *right*,
  and with `iRightAxis=-1` the (forward, up, right) triad was left-handed, so `CameraRotation` produced a reflection
  (det -1). A mirrored camera flips triangle winding: single-sided meshes such as road slabs are back-face culled and
  closed meshes show their insides, which is why the planter curbs looked like pits with water. The fix is
  `iRightAxis=1`; `MathTests` now checks the default triad is right-handed. `[Stereo] iPrecull`, `bBeginSecondEye`,
  `fEyeOffsetScale` and `[Debug] bSkipCameraUpdatePass` were added during the hunt and stay as test settings.

- After the triad fix the parallax reads the right way: `tools/parallax.py` on `t28b` gives +4 px at the horizon and
  +16 px at the near ground (positive = the right eye's content sits to the left, as it should). The earlier negative
  numbers were the mirrored camera.
- Added for the eye frustum: `[Stereo] bCullPerEye` (the two culling processes `DrawWorld::Begin` fills get each eye's
  `NiCamera::viewFrustum` through `NiCullingProcess::SetFrustum`) and `bWindowVsync=0` (Present's sync interval forced
  to 0 while a headset is active, so `WaitGetPoses` paces the frame).

- **Eye-sized render targets without a big window** (`RenderTargets.cpp`): every `call` to
  `RenderTargetManager::CreateRenderTarget` (61 sites) and `CreateDepthStencilTarget` (10) in `.text` is redirected at
  plugin load; targets whose size is the swap chain's client size, or 1/2, 1/4, 1/8 of it, are created at the eye size
  (`[Stereo] iEyeWidth/iEyeHeight`, 0 = the headset's recommendation, times `fRenderScale`). The window fields of
  `RendererWindow` hold the *outer* size (1286x752 for 1280x720), so the swap chain description is the reference. The
  headset is opened at plugin load so the size is known by then. Verified with the fake headset: 1600x1600 eyes,
  parallax +2/+4/+20 px, the window shows the right eye squashed into 1280x720 with the HUD (acceptable as a mirror
  for now). `[Debug] sLoadedCommands` runs console commands after a game loads (`fw` for weather needs that).

- Quest 2 at its full 2624x2860 per eye through SteamVR (`t33`): 63-70 fps, world L 3.0-3.5 ms + world R 2.4-2.6 ms
  of CPU, 7-12 ms waiting for the compositor each frame, every Submit after the first accepted.

## State at the end of session 1 and what's open

Installed in the game: F4SE 0.7.9, the Address Library, `NGVR.dll` + `NGVR.ini` (repo defaults: real OpenVR, stereo,
eye-sized targets, TAA off in stereo, head tracking on), `openvr_api.dll`. `Fallout4Prefs.ini` and `Fallout4Custom.ini`
are back to their originals (`tools/prefs.py restore` was run). `Data/F4SE/Plugins/NGVR-dumps/` holds the last BMPs.

To look in the headset: SteamVR running, `tools/launch_fo4.sh`, load or start a game. The window shows the right eye
squashed with the HUD; the headset shows the world in stereo without any UI. Expect: no HUD, no hands, mouse/keyboard
controls, the camera's rotation from the headset but its position from the game (seated height), snap/smooth turn not
yet separated from the mouse yaw, and no menus in the headset.

Open, in the order to take them:
1. The headset check: comfort, scale (`fWorldScale`), whether the eye images line up (IPD offset sign) and whether
   the TAA-off aliasing is tolerable at `fRenderScale=1`.
2. Phase 2 leftovers: only per-eye TAA history or DLAA remains (`WISHLIST.md` item 1). Done: the frame-delta clamp
   and Havok's one step per frame (`[Game]`), the window mirror (`[Window] sMirror`), post-load console commands.
3. Phase 3: done so far: controllers into the game's input as a gamepad, stick locomotion, snap turn (`[Input]
   iSnapTurnDegrees`, verified 45 -> 90 on one flick), camera height from the headset (`[Camera] bHeightFromHeadset`,
   verified 7784 + 1.6 m x 70 = 7896), the HUD composited onto each eye as a fixed overlay (`[UI]`, `t47`), the pad
   button map matched to the game's layout, timed fake input for tests. Next: where menus are drawn (see above), then
   the menu panel with a laser, the HUD and menus into the headset (the Scaleform layers in render targets
   17/18 composited onto the eyes, then a panel with a laser), loading screens, the Pip-Boy.
