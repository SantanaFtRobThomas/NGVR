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
  ('WorldRoot CameraNode', parent WorldRoot) has rows (left, forward, up): forward is local +y, up +z, right -x. Its child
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

Open: see the end of this file.
