# HANDOFF: how to pick up NGVR

What's here: `PLAN.md` (the verdict, architecture, phases, decisions), this file (what was done, found and left open,
by session), `tools/` (launcher, Address Library reader), `src/` (the plugin), `tests/` (logic tests run under Wine),
`extern/` (CommonLibF4 and OpenVR as submodules), `re/` (disassembly and Address Library copies, never published).

## House rules
- Two independent sources for every game address or layout, in a comment beside it (CommonLibF4 name + Address Library
  ID, Community Shaders / DRS / FRIK source, or the disassembly in `re/text.asm`).
- Pure decisions go in `*Logic.h` headers with a test in `tests/`; game and Windows glue stays in the `.cpp`.
- Every tunable is a setting: a code default in `src/Config.h`, read in `Config.cpp`, documented in `NGVR.ini`. One no player has
  a reason to change (harness, logs and traces, the engine's own numbers, a switch whose other value only brings back a fixed bug,
  a solver's constant) is documented in `NGVR-dev.ini` instead and named in `src/ConfigDev.h`. The code still reads it,
  `tools/devini.py` merges it into each test run's INI (`testrun.sh`, `quickload.sh`), and the menu lists it only with
  `[Menu] bShowDevSettings=1`. `ConfigTests` checks the three agree. They go from the code at release.
- Never copy from unlicensed references (F4SEVR, fnvvr, Neanka/f4sevr): addresses only. GPL-3.0 sources may be ported
  with attribution in the file header. Anything taken from FRIK, ROCK or PAPER gets a row in `docs/UPSTREAM.tsv` with the
  upstream commit (see "Keeping up with FRIK, ROCK and PAPER").
- Commit each finished change with what and why. Don't push without being asked.
- Restore any user file changed for a test (the installed `NGVR.ini` is the user's once they've edited it). NGVR can save settings into
  it while the game runs, so copy it just before each test run and put that copy back after, not an older backup. `testrun.sh` keeps
  the INI it wrote and the INI the game left with the run (`NGVR.ini.before`, `NGVR.ini.after`).
- A setting read only at start (an `Install*` or `Init`, `OnGameData`, the render targets' creation) goes in `kAtLoad` in `Config.cpp`.

## Building and running
- `./build.sh [--install] [--debug] [--clean]`: CMake + Ninja + msvc-wine (`cmake/msvc-wine-x64.cmake`), spdlog and Dear ImGui fetched at
  configure time, CommonLibF4 and commonlib-shared built from `extern/` as static libraries. `--install` copies NGVR.dll,
  its PDB, `NGVR.ini` (only if absent) and Valve's `openvr_api.dll` into the game.
- `tools/launch_fo4.sh [--debug] [--no-f4se]` runs the game through F4SE under Proton Experimental on the RTX. Logs:
  `My Games/Fallout4/F4SE/NGVR.log` (in the prefix), `logs/` for Proton and DXVK.
- Unattended test: launch in the background, poll `NGVR.log` for a marker line, `pkill -f '^Z:\\.*Fallout4\.exe'`.
- Window shot of the game alone: `xprop -root _NET_CLIENT_LIST`, the window with WM_CLASS `steam_app_377160`, `import -window`.

## Ghidra
`tools/ghidra_analyze.sh` makes `re/ghidra/FO4.gpr` from the flat exe. It took 15 minutes with a 52 GB heap and 8 threads on 2026-11-05 (the heap is `NGVR_GHIDRA_HEAP`; the FO4VR analysis ran out at 28 GB, so a machine with 32 GB can't redo it). `tools/ghidra_decompile.sh 0x140cd7670` prints a function's C and `tools/ghidra_xrefs.sh` its references, in seconds on a 12 GB heap. Both are read-only. Everything from them is derived from Bethesda's executable: keep it under `re/ghidra/`, which git ignores, and never publish it.

## After a reboot
Start Steam first, `steam -silent`. Without a client, Proton's `steam.exe` starts one inside the nested session and the game never comes up, so `tools/testrun.sh` now refuses to run. `/tmp` is gone too: `tools/t/` holds the test scripts and `refs/` the FRIK, ROCK and Community Shaders clones, both ignored by git through `.git/info/exclude`.

## When the game dies in a test
`tools/testrun.sh` notices (`THE GAME DIED`) and stops waiting. For where, run with `PROTON_LOG=1 PROTON_LOG_DIR=$PWD/logs` in the environment: `logs/steam-377160.log` then has the fault and a backtrace, as `grep -E "c0000005 \(|virtual_unwind backtrace" logs/steam-377160.log`. `objdump -d -M intel --start-address=0x1800XXXXX build/Release/NGVR.dll` reads the plugin's side. A null global at 0x1404cb273 on `qqq`, after the quit line, is the game shutting down and isn't a crash that matters.

## SteamVR and the harness
A run's game has the Steam overlay in it. The overlay connects to SteamVR as a background app whenever SteamVR is up, even with the fake headset, when NGVR never calls `VR_Init`. With no compositor running, it asks SteamVR to start one.

| When | What | Measured or inferred |
|---|---|---|
| 2026-11-13 11:59:20 | a display change on DP-3; SteamVR's compositor crashed on a RANDR error (BadRROutput) and dumped core | measured (journal, `vrcompositor-linux.txt`) |
| 12:02:59, 12:04:00 | runs `fic1` and `fic0` asked SteamVR for a compositor; both starts failed with `VRInitError_Compositor_CreateDriverDirectModeResolveTextures` | measured (`vrserver.txt`, `vrcompositor.txt`) |
| 12:03:01, 12:04:03 | ALVR: "VRCIPCResourceManager: Failed to create shared texture"; the user had to force-kill Steam and SteamVR | measured, the user's report |
| 2026-11-10 18:15 to 18:24 | the same after the compositor exited at 18:12: runs `gh5` to `gh8` asked for one, four failed starts | measured (`vrserver.previous.txt`) |
| why the starts couldn't make ALVR's textures | not known | |

`tools/testrun.sh` refuses to run while `vrserver` is up without `vrcompositor` (61240ea). With SteamVR down, runs leave it down: 19 runs on 2026-11-12 between 15:40 and 16:51 didn't start it. To stop a batch, stop its `wr.sh`, `withini.sh` and `testrun.sh` too, then check `ps`: killing `batch-163.sh` alone let `fic0` start after the user's report. SteamVR's logs are in Steam's `logs` folder: `vrserver.txt`, `vrcompositor.txt` and `vrcompositor-linux.txt` (its stderr).

## Test cells
`coc` names that exist (CELL EDIDs, read from Fallout4.esm with the records decompressed; most exterior cells are
`<Place>Ext`): `SanctuaryExt` (light), `ConcordExt`, `LexingtonExt`, `CorvegaAssemblyPlantExt`, `CambridgePDExt`,
`DiamondCityExt`, `GoodneighborExt`, `BostonCommonExt` (downtown, heavy), `FaneuilHallExt`, `TrinityPlazaExt`,
`Financial18Ext`. `CorvegaAssemblyPlantExt` drops the player into the raiders and they die within seconds, so it's
no use for measurements. A wrong name does nothing and the run sits at the main menu (world renders stay 0 in the log).

### NGVR's own: `coc NGVRTestCell` (`tools/testcell/build.py`, `shots/work/tc.sh`)
The user asked for one cell with one of everything, 2026-11-12. `python3 tools/testcell/build.py --install PLUGINS_TXT` reads the
game's masters at build time and writes `NGVRTestCell.esp`, a light plugin, into the game's `Data`. It appends `*NGVRTestCell.esp`
to Plugins.txt and keeps the old file beside it as `Plugins.txt.ngvr-before`. Nothing from the game is in the repo, and the plugin
isn't either. The script's docstring has the layout. In short: DebugRange's range with its 27 dummies on the diagonal, then three
rows of the yard south of the firing point. Workbenches and a T-60 at y -700. Containers at y -1050. At y -1400, the wall and desk
terminals, loose things, the talker, three melee dummies and a dead raider.

- Getting at things. The console can't name a ref by its editor id ("Invalid reference"). Use `ngvr.prid BASE` (the nearest ref of
  a base within 20 m) then `activate player`. The talker's base is templated, so `prid` its ref id instead: the build prints the
  ids, low 12 bits. In a run the plugin's slot was FE009, so the talker was FE0099E6 and the workshop bench FE0099B9. An A press
  works too, from within the game's reach of about 150 units: 130 units from the talker with the right hand pointed at them opened
  the dialogue.
- `shots/work/tc.sh NAME` runs it: `fw 2B52A`, AT and FACE for where to stand, HY for the head at each still, TIMED and INPUT for
  more commands and fake input (kept in time order), EXTRA for more loaded commands. A contact sheet lands in `shots/t/NAME.png`.
- Proven in runs tc1 to tc18. The cell loads and the yard shows. Both terminals stand right and the wall one's menu works. Workshop
  mode starts at the bench. The talker's four lines show, the long one wraps, and picking one ends the talk. Not checked yet: the
  containers, the T-60, the benches' own menus, the desk terminal's menu, the loose things in the hand, the locked safe.
- The talker's lines are unvoiced, so they flash by. A silent voice file per line would hold them up; not done. A scene started
  again from the replies left the dialogue menu stuck and hidden (tc16), so picking a line ends the talk.
- No navmesh, so nothing walks here on its own, but a fight moves an actor without one: the old talker went 380 units in 21 s (tkb0).
- The talker, 2026-11-12. The user: "Remove the gun from the "test talker" NPC. He's out for blood now and is essential. Can you also
  restrain him so he can't chase me?" The record took the settler's inventory with its looks, and that has `LL_PipeGun`; its AI data
  was the range dummy's, unaggressive but foolhardy, so a hit made it fight to the end. Now it takes the settler's looks alone, wears
  `WastelanderOutfit` (levelled, so the clothes change between loads), carries nothing, is cowardly, and has SpeedMult 0 (read back as
  0.00 in the game). The form ids didn't move (the build's id line is the same). `shots/work/tc.sh` from 60 units south (`AT="1900 -1460"
  FACE=0`), `tgm`, the talker selected by `prid FE0099E6` and `startcombat player` at 9.2 s; its y by `getpos y` (`Debug.bLogConsole=1`):

  | Run | Plugin | In the fight | After it | Talk | Source |
  |---|---|---|---|---|---|
  | tkb0 | old | the pipe gun out and fired; y -1400 to -1362, -1320, -1311 at 10, 15, 20 s; 380 units off at 30 s | | no dialogue at 25 s, still fighting | measured |
  | tkb1 | new | no gun; cowers at the player's feet; y -1400.00 at 10, 15, 20 and 30 s | | no dialogue at 25 s, still cowering | measured |
  | tkb2, tkb3 | new | as tkb1 | `stopcombat` at 18 s: y -1400 to -1339 in 1 s and -1307.4 by 21 s, then still | the dialogue at 21 s after `stopcombat` | measured |

  So it doesn't chase. Not proven which of cowardly and SpeedMult 0 keeps it on its spot in a fight; SpeedMult 0 doesn't stop the step
  back from the player once the fight ends. The console takes `setrestrained 1`, `resetinventory`, `scaonactor` and `stopcombat`; it
  answers `Script command "stopcombatalarm" not found.` (a made-up command gets the same), so the alarm's console name is `scaonactor`
  (`StopCombatAlarmOnActor`). `setrestrained 1` was taken but its hold not measured. A talker already in a save keeps its pipe gun
  until `resetinventory` with the new plugin loaded (not run on a save).
- Rebuilding keeps the form ids as long as the script makes things in the same order.
- `[Debug] bLogAim`: the shot log for the range, below under "The aim log".

### The aim log (`[Debug] bLogAim`, `AimLog.cpp`, `AimLogic.h`, off)
The user asked for it with the test cell, for the scope's aim. Each shot of the player's is logged as it leaves, from hands' launch
hook. The log gives the muzzle and the barrel's way, or the game's own origin and angles when NGVR doesn't aim it. With a scope it
also gives the line its picture looks down: the eyepiece (`scope::EyepieceOnGun`, found with bRender or bLogAim on) along the gun's
forward. And it gives the gun's aim model cone. Where each projectile lands comes from the game's AddImpact on beam and missile
projectiles. The game's bullets are beams (Projectile10mm is PROJ type 4). Each landing is measured against the latest shot in the
last 3 s: along each line, and right and up of it, in units, cm and degrees. The addresses are in `AimLog.cpp`'s head.

The game's hit event was the first try. It came for the floor as well as the raider, but the floor's had no hit data and its
location was (0, 0, 0) (alog1, alog2). The pistol on the fake controller points 40 degrees down at `RA0,0`: aim with `RA0,40`.

| Run | Gun | Target | Landed against the barrel's line | Against the scope's line | Measured or inferred |
|---|---|---|---|---|---|
| alog2 | 10mm | the raider at 2.9 m, via the hit event | 0.4 cm left, 0.0 up | | measured |
| alog3 | Hunting Rifle, Medium Scope | the raider at 2.75 m | 2.1 cm right, 1.5 down (0.43, -0.31 degrees) | 2.1 right, 5.6 down | measured |
| alog3 | the same | the wall behind a dummy, 11 m | 13.8 cm left, 4.2 down (-0.72, -0.22 degrees) | 13.8 left, 8.3 down | measured |
| alog3 | the same | the floor, 2.5 m | 1.8 cm right, 0.1 down | 1.8 right, 4.3 down | measured |
| alog4 | the same, aimed at one point three times | a raider, 6.9 m | 39.4 cm right, 12.6 up (3.26, 1.04 degrees) | | measured |
| alog4 | the same | the wall, 10.8 m | 32.2 cm right, 20.0 up (1.71, 1.06 degrees) | | measured |
| alog4 | the same | a raider, 9.0 m | 43.3 cm left, 34.4 down (-2.75, -2.19 degrees) | | measured |

The scope's line runs 2.89 units (4.1 cm) above the barrel's and parallel to it: no zeroing. So a shot lands about 4 cm under the
picture's middle at any range, and that doesn't grow with distance.

**The spread is the game's hip-fire cone (alog4).** The Hunting Rifle's aim model has a cone of 8 to 12 degrees, 0.8 more a shot,
and 0 times that at the sights. `[Input] bBlockAim` keeps the game out of its sights, so every shot gets the hip's cone. Three shots
at one point landed 2.0 to 3.5 degrees off the barrel's line, in all directions. At 100 m that's 3.5 to 6 m. That is very likely the
user's scope aiming trouble. The spread is added after hands' launch hook, which sets the muzzle's angles.

**`[Hands] fSpreadScale` (default 1, the game's).** The player's equipped weapon data keeps its own copy of the aim model
(`EquippedWeaponData` +0x20, CommonLibF4's `AimModel`), made as the gun's equipped, with the cone as it is now (`fireConeSize`,
+0x90). That copy is what the shot's spread comes from. Each shot, as the launch is prepared, the copy's least and most cone and its
growth a shot are set to the game's times the scale, and the cone now is kept between them. NPCs' guns keep theirs.

| Run | What | Shots against the barrel's line | Measured or inferred |
|---|---|---|---|
| alog5 | the gun's aim model form scaled to 0, not the copy | 1.3, 1.1 and 1.6 degrees off: no change | measured |
| alog6 | the same, then the gun unequipped and equipped again | the first 3.0 degrees off; the three after the re-equip 0.0 cm off at 10.65 m | measured |
| alog7 | the copy scaled to 0, no re-equip | all three 0.0 cm off at 11.05 m, the first too | measured |

So scaling the form works only through a re-equip, and could reach NPCs who share it; scaling the copy works from the first shot.

`[Hands] bSpreadAtSights` (default 0) takes each gun's own share at its sights (the aim model's iron sights multiplier) instead of
`fSpreadScale`, as if every shot were aimed. alog8, the 10mm: a hip cone of 2.10 to 5.95 degrees and 0.30 at the sights, so the copy
held 0.63 to 1.78. Six shots landed 0.05 to 0.67 degrees off the barrel's line at 11 m (measured). The Hunting Rifles in alog4 to
alog7 had 0 and 0.12 at their sights: their receivers differ run to run.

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

- **True stereo works** (session 1, late; the frustum half of this did nothing until session 2, see "The eye's projection"):
  `HookedRenderPreUI` renders the world twice, moving the camera root by the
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

## Session 2 (2026-11-05): first sight in the headset

**"Nothing shows in the headset" was the installed INI.** `tools/testrun.sh` left it in test mode (fake headset, a
`coc`, a timed quit), so the user's launch never opened a SteamVR session: `vrclient_Fallout4.txt` has no connection
for it. `testrun.sh` now restores the repo INI on exit with a trap.

**Seeing the headset.** The Quest's own display over adb is the only proof that a picture arrives.
- `tools/questshot.sh OUT.png` takes one frame, after the lens warp, both eyes, system dialogs included.
- `tools/vrrun.sh NAME [KEY=VALUE...]` is a testrun with the real headset that samples the display every 15 s.
- `tools/questview.sh [left|right|both] [HEIGHT]` is a live window. Smoke-tested with SDL's dummy driver only.
- `tools/vrview` (in the NVVR repo) cannot work under ALVR's Direct Mode: `GetMirrorTextureGL` returns 102
  (`InvalidTexture`) whatever `ShowMirrorWindow`, `mirrorView` or `showLegacyMirrorView` say. It now says so.
- The room must be lit. In the dark the Quest raises "Finding position in room" and pauses ALVR; the pose then
  freezes to six decimals and the controllers go to standby. See the memory note for tapping dialogs: exact
  `uiautomator --windows` bounds only. An estimated tap once turned Travel mode on (since reverted).

**Unattended runs** go in a private nested session (`tools/nested-run.sh`: `kwin_wayland --virtual --xwayland`, a null
audio sink), the default in `testrun.sh` unless `NGVR_NESTED=0`. `sFakeInput` also works with the real headset.
`fDumpAfterSeconds` dumps at a time rather than a frame number, because frame numbers don't compare between runs.

**Fixed from what the headset showed:**
- The frustum was vertically inverted. OpenVR's raw projection names are swapped: `pfTop` is the lower plane and
  `pfBottom` the upper (three sources: `extern/openvr/docs/Driver_API_Documentation.md`, SteamVR's own
  `GetProjectionMatrix` with upper +1.1106 and lower -1.1918 on the Quest 2, NVVR's finding).
  `math::EyeTangentsFromRaw` is now the one place this is known.
- The HUD was doubled, because the eye images are asymmetric: the image centre is 8.6 degrees of divergence off
  the optical axis. `math::PointAheadInEye` places it at `[UI] fHudDepth`. Compass offset between the eyes went from
  +154 (divergent) to -49 (convergent) panel pixels.
- Frames with no world (intro video, title, main menu and its pop-ups, seen in `shots/vr/mainmenu2/`) were stretched over each eye. They now go on a panel
  (`[UI] bFlatOnPanel`, `fPanelWidth`, `fPanelDepth`), as do menus not listed in `sWorldMenus`, over the eyes.
- The pause menu had a box and no text, in the game's own flat picture too. A bisection of all resized targets found
  render target 63. It has no name in CommonLibF4 and its purpose is unknown; it now stays at window size
  (`[Stereo] sWindowSizeTargets`). Mismatched colour and depth sizes also bring the text back, while breaking the
  world, so a stencil or mask pairing is likely, but that isn't proven.

**Performance, Boston Common, real headset, 72 Hz (13.89 ms), 2624x2860 per eye, a still head:**

| Config | GPU ms (SteamVR) | Main thread busy ms |
|---|---|---|
| Stereo 100% | 13.87 (flat, the limit) | 8.4 to 10.2 |
| Stereo 85% per axis | 12.75 | 9.4 |
| Stereo 67% per axis | 10.05 | 8.3 |
| Stereo 50% per axis | 9.30 | 8.4 |
| One eye 100%, TAA off | 9.39 | 4.9 |
| One eye 67%, TAA off | 6.65 | 4.9 |

The GPU figure is a span and can't fall below the main thread's time, so don't fit a line through it. `fQuitAfterSeconds`
counts from the startup commands, not the load, so Boston Common needs about 85 s. `[Debug] bNoTAAAlways` makes the one-eye
runs fair. `docs/DLSS-AND-Z3D.md` draws the conclusions: the GPU is at its limit there, DLSS gives about 3 ms of margin
with cheap presets plus anti-aliasing, the second eye costs about 4.5 ms of GPU and 3.5 to 5 ms of main thread.

**The panel in the room, the menu alone, the laser (`src/Panel.cpp`, `src/UiLogic.h`).** The panel is a textured quad in tracking space, placed
ahead of the head's heading when it opens (`[UI] sPanelAnchor`; the left grip re-places it), drawn into each eye through clip-space
corners. Over the world it shows render target 18 (`[UI] iMenuLayer`): the finished UI with its alpha, HUD and menus alike, which
is why the HUD composite stands aside while a panel is up. Render target numbers in `sWindowSizeTargets` are the ids passed at creation
and aren't the array indices in `sHudLayers` and `iMenuLayer`: creation id 19 is 1600x1600 and array 19 is 1024x1024.

How the game reads the mouse, from `re/text.asm`:
- Position: WM_MOUSEMOVE's lParam (0x140c3aa16 -> 0x141675590, mouse device +0x7c/+0x80), which becomes a CursorMoveEvent.
- Buttons and wheel: WM_INPUT, GetRawInputData (0x140c3a945), `usButtonFlags` at +0x1c and `usButtonData` at +0x1e (0x1416754d0). Keys:
  VKey at +0x1e, Flags at +0x1a (0x141675140).
- So a posted WM_MOUSEMOVE and a posted WM_INPUT carrying a handle of ours, answered by the hooked GetRawInputData import, reach the game
  as a real mouse and keyboard, with no game addresses.
- `MenuCursor::OnCursorMoveEvent` (0x141b1da90) ignores the event while a gamepad is connected, unless `allowGamepadCursorOverride`. Setting
  that moves the cursor, but the menus still ignore it: no hover, no click. **So `[Laser] bMouseMode` reports the pad as disconnected while the
  laser works a panel.** The game then switches to its mouse mode at once (CursorMenu joins the stack, keyboard prompts), and back when the
  panel goes down. No crash or dialog from doing this, in the pause menu.

Verified with a fake controller (`sFakeInput` `RA<yaw>,<pitch>`, `tools/testrun.sh laserD`): pad Start opens pause, the laser highlights
SETTINGS and a trigger pull opens it, right B goes back, left menu closes pause without reopening from the held button, pad Start opens it again.

**Not yet exercised in the headset:** real controllers (asleep), head tracking in motion (the pose was frozen or 3DoF in
every run), comfort, IPD, scale. Those need someone wearing it.

### The Pip-Boy on a panel or a wrist

The game draws the Pip-Boy's screen into array target 52 (876x700, the finished green picture; 53 is the same as a grey mask) and
expects to show it on the 3D Pip-Boy. `[Pipboy] sMode` puts that texture on the panel (`projected`, centred, sized by
`fProjectedTop` and `fProjectedHeight`) or on the wrist (`wrist`, strapped to the controller for now, no arm model).

The window's cursor doesn't reach its movie: the game picks through the 3D screen, and a head-locked camera isn't where it expects.
A click moved the game's cursor (it clamps to the constraint rect, 75..800 by 95..605 at 1280x720) and did nothing. So the laser
tells the movie directly: `Scaleform::GFx::Movie::NotifyMouseState(x, y, buttons, 0)`, every frame. Scaleform raises the movie's own
mouse events from that: tabs, sub-tabs, hover selection and clicks all work, from the panel and the wrist.

The coordinates are in the viewport's own space. The viewport is (32 0) size 810x700 inside the 876x700 buffer we show whole, so
`x = u * bufferWidth - left`. Measured by sweeping the hover along a row of the SPECIAL list: the row's edges at u 0.079 and 0.49 in the
texture switch the highlight at exactly those places.

Right B is now Tab, not Esc. Tab closes the Pip-Boy, and goes back and closes in the pause menu too. Esc over the Pip-Boy opens the pause
menu on top of it, so the screen stands aside (`ui::OnTopOfStack`, `sPassiveMenus`) and the laser works that menu until it closes.

**Sharpness (`fScreenScale`, `bScreenEffects`).** Read from FO4VR's exe and the user's FO4VR INIs, not run. FO4VR's compiled defaults match the flat game's: `uPipboyTargetHeight` 700, `bPipboyDisableFX` 0, so its screen effect is on. It adds `bPipboyUsesTrilerp:VRUI`, default 1, and draws the projected Pip-Boy on `world_projectedPipBoyScreen.nif`. The user's FO4VR was crisp because their own `Fallout4Custom.ini` sets `uPipboyTargetWidth=1752` and `uPipboyTargetHeight=1400`, plus `iVRUIRenderTargetWidth` and `Height` at 4096 against a default of 1024.

- **Size.** `BSShaderRenderTargets::Create` (Address Library 2318909, CommonLibF4 the same) makes logical targets 60 and 61 and a depth target from the two `uPipboyTarget` settings, at 0x142234998. The renderer's start runs it through a pointer stored at 0x140c30b9b, just before the start's call at 0x140c30c5d, which `UiSize.cpp` hooks. So `ScalePipboyScreen` sets both settings there, after the prefs are read. Slots 52 and 53 are the only 876x700 targets in past dumps, so they're taken to be 60 and 61. Not yet run: the log's `panel: the Pip-Boy's screen is` line proves the size at the consumer.
- **Mipmaps.** At twice the size the screen is drawn at about half, so `Panel.cpp` draws it from a mipmapped copy made once a frame (`ScreenShown`). The source is format 28, R8G8B8A8_UNORM, which `WithMips` can copy.
- **Effects (`bScreenEffects`, now 0, `bTintScreen`, `bFullBackdrop`).** `bPipboyDisableFX:Pipboy` is read as the screen is drawn, at 0x140a3dab8: off, the game renders image-space effect 66, `EFFECT_PIPBOY_SCREEN`; on, effect 72, through `ImageSpaceManager::RenderEffect` (2316595, CommonLibF4 the same). The note here once said FO4VR has the effect on, read from its exe and INIs and never run; the user, who has played FO4VR, says it has none (2026-11-06: "F4VR _doesn't_ have the CRT effects over the pip-boy. Remove them"). The dump pair (`pbx1`, `pbx0`, the flipbook's `flip00-pip.bmp` of target 52 at 1752x1400): with the effect, horizontal scanlines and a glow on a green picture; without it, the same picture grey and white, with no lines. The effect is what colours the screen. So with it off the panel tints the grey itself (`ScreenTint`, a `DrawQuad` tint: the pixel's brightness times the colour), in the game's Pip-Boy colour, `fPipboyEffectColorR`, `G` and `B` from the Display settings (the user's: 0.08, 1.0, 0.09). In the eye (`left.bmp`, 1307 wide), the bright pixels of the screen average (92 202 95) tinted against (109 177 111) with the game's effect, which has the lines between. The panel's backdrop (`[UI] fMenuBackdrop`) no longer covers the whole panel with the Pip-Boy up, only the screen's own black shows (the user: "clip the background to cover just the pip-boy"); the HUD's bars and the button hints below the screen float over the world, as they do in play. `bFullBackdrop=1` puts it back. Not seen in the headset.
- **The frame round other menus (`[UI] bMenuFrame`, off in the repo, `fMenuFrameCorner`, `fMenuFrameBorder`, `fMenuFrameGap`; WISHLIST 5, 2026-11-12).** The user: "a rounded edge HUD colour line around the flat menus like transfer and workbenches, like you already did for the pip boy". The panel's square backdrop (`[UI] fMenuBackdrop`) becomes one draw, `blit::DrawFrameLine` (`PSFrameLine`): inside a rounded rectangle, black at the backdrop's darkness; its outline in the HUD's colour (`iHUDColorR`, `G`, `B` from the game's Display settings, `panel::HudColour`, moved from QuestMarkers.cpp); outside, nothing. The menu's picture is drawn over it as before. It shares `PSFramed`'s distance (`FrameDistance`) with no bow, so the picture isn't stretched and the laser's panel is the same. The outline sits `fMenuFrameGap` outside the panel's edge (sizes in the panel's half-height), so it covers nothing of the menu. It's drawn wherever the backdrop is, and not with the Pip-Boy's screen up, which has its own: no frame round a conversation (`sNoBackdropMenus`). Runs `mfr3` (on) and `mfr4` (off), `shots/work/tc.sh` on the user's INI by the containers (`AT="100 -1170"`), the footlocker's transfer menu opened at 8.5 s by `ngvr.prid 175500` and `activate player`; still 1, both eyes, 1307 square:

  | What | On (mfr3) | Off (mfr4) | Source |
  |---|---|---|---|
  | HUD-green pixels in a row, the frame's top edge (rows 369 and 370) | 939 and 947, both eyes | no row over 385 | measured |
  | HUD-green pixels in a column, the frame's sides | 474 to 492 in three columns each side, both eyes | no column over 150 | measured |
  | Mean of 255 just inside the square's top-left corner, outside the rounded one | 130.6 left, 130.8 right | 106.3, 106.5 | measured |
  | Mean inside the panel, and above it | 97.5 and 121.3 | 97.6 and 121.3 | measured |

  So the outline's there, the corner shows the world undimmed where the square backdrop darkened it, and the backdrop inside is as dark as before. The world seen through the panel is the eyes' own, dimmed by the backdrop, not a second picture: the locker beside the footlocker runs on unbroken across the panel's edge and reads 71 of 255 inside it against 101 below it (mfr4), and mfr3's outline crosses it whole (250 of 250 pixels in rows 369 to 371). In the test cell the weapons bench (`mfr5`, `ngvr.prid 17B3A4`) took the activation without entering, probably for want of a navmesh to walk to its entry (inferred); in Sanctuary it opens (`shots/work/wbench2.sh`).

  The weapons bench showed that, on the user's INI, the benches' menu had no panel at all (`mfr6`, `mfr7`): `[UI] bPanelOnlyForInput` took ExamineMenu (flags 0x80ca540) for a menu without input and left it on the overlay with the HUD, so no backdrop, no frame, no laser, and no turning weapon, which reaches the headset only through the panel (`sInspectLayerMenus`). Its only input flag is kUpdateUsesCursor (0x400): the game drops kUsesCursor from such a menu while a pad is connected (0x141b19500, under "The pad and the laser together" below), and `bPadAndLaser` keeps it connected. 0x400 is now one of the flags that take input (`ui::kInputMenuFlags`), and a menu that brings an input context of its own takes input too, as refs/cf's menu check has it (`IMenu::inputContext`, logged now: the main menu's 0x18 agrees with the game's own switch to 24; ExamineMenu brings none, 0x22). Left eye at 19 s, 600 square, the bench's menu up since 10 s:

  | What | mfr7 (before) | mfr8 (after) | Source |
  |---|---|---|---|
  | The panel | not placed; "'ExamineMenu' ... takes no input" | placed, and "the inspected item from render target 25 over the menus' layer" | measured (log) |
  | HUD-green pixels in the frame's top row (row 109) | none in rows 80 to 140 | 350 of 350 | measured |
  | Mean of 255 in the sky inside the panel, and above it | 134.2 and 108.5 | 87.3 and 108.5 | measured |
  | The level-up notice (PromptMenu, 0x8cc840), `lvq.sh` | | `lvq5`: still "takes no input", no panel | measured |

  Not checked: the headset, power armor's HUD colour, the chemistry, cooking and power armor stations' menus.


- **FO4VR's frame (`bFrame`, on, `fFrameBulge`, `fFrameCorner`, `fFrameBorder`, `fScreenBackdrop`).** The user's FO4VR screenshot (2026-11-06, "Try and recreate this") shows the projected Pip-Boy as a rounded screen whose sides bow out a little, outlined in the Pip-Boy colour, with the world dim through its black. `Blit.cpp`'s `PSFramed` draws that on one quad, the screen's rectangle with a margin round it (`ui::FrameRect`): a rounded-rectangle distance whose half-sizes grow by the bow towards each side's middle, an outline inside the outer edge, and the picture stretched to the outline's inside. It writes premultiplied, so the picture adds to a world darkened by `fScreenBackdrop` (0.8). `ui::ScreenUvOnFrame` is the same sums in C++ (tested), and the laser goes through it to find the cursor on the bowed picture. Runs `pfr1` (frame) against `pfr0` (`bFrame=0`), fake headset, the Pip-Boy opened by right B at 8 s, left eye at 12 s: the frame round the STAT page, its corners smooth, the street and trees seen through the screen. The laser's end on the LEVEL bar in both, at screen v 0.911 framed against 0.923 plain, the picture being stretched to the bow. The X and Y glyphs FO4VR has by the tabs aren't drawn; they're the button prompts' job. Not seen in the headset.
- **Curved like FO4VR.** Not built. FO4VR curves its menus with meshes, `world_projectedMenu.nif` and a `_Flat` version. NGVR's panel is a flat quad. It would take a strip of quads or a sub-UV range on `DrawQuad`, and a ray-cylinder hit in `UiLogic.h` for the laser and `SubPanel`.

`tools/testrun.sh` overrides now take `Section.key=value`, and refuse a bare key that's in several sections: `sRightB=Tab` had changed the
pad map too, and the Pip-Boy never opened in that test.

### The pad and the laser together (`[Laser] bPadAndLaser`, `fHoverSlopPixels`, `bFocusToList`, `sMouseMenus`, on; 2026-11-11)

The user (2026-11-11): "The Pip-Boy is awkward, as it seems the laser pointer fights with the joysticks. It should work like the PC with a
controller plugged in, where the controller is the joysticks and the laser pointer is the mouse." The flat game has no such mode: it has
one input at a time. `BSInputDeviceManager::QUsingGamepad` (CommonLibF4 2268386, 0x141672660) is only whether the pad is connected (the
gamepad device's vfunc 3, the same as `IsGamepadConnected`, 2268387). A menu with kUpdateUsesCursor drops kUsesCursor and hides the
cursor while it is (0x141b19500, which also tells the movie `SetPlatform`), and `MenuCursor` ignores the mouse then (0x141b1da90). So with
a pad the game's menus never hear a mouse, and `bMouseMode` reports the pad unplugged instead, turning the sticks into arrow keys.

`bPadAndLaser` (now on, overriding `bMouseMode`) keeps the pad connected and gives the laser to each menu's movie through
`NotifyMouseState`, as the Pip-Boy's always had: the menu in use and the decorations above it (`PointedMenus`, `ButtonBarMenu`'s
clickable hints), in the window's u and v less the viewport's corner (`TellMovie`), the press and release to the same menus (`g_padDown`),
and a mouse "leaving" (-1, -1) when the laser goes off them. The laser's trigger is its click wherever it points, never the pad's.
Three things it needed:

- **The hover gate (`fHoverSlopPixels` 8, `fHoverSettleSeconds` 0.25; `ui::PassHover`, tested).** A menu's highlight follows the mouse, so
  a hand that isn't quite still undid every stick step. The menus hear the laser only once it moves more than 8 window pixels from where
  it settled; a stick pushed past half, or a new menu on top, settles it where it is. `fight.py` (scratch: SPECIAL list, the laser on
  Endurance with a 0.3 degree tremor): with the gate the stick's choice held (`lz7`); without it the tremor took it back (`lz2`).
- **A press after a stick step lands on the laser's row.** The movie's mouse is still where it was last heard, over the row the stick
  has since left, and Scaleform raises a rollover only when the mouse moves onto something, so the list pressed the stick's row
  (`lz7`: a click on Endurance with Charisma lit left Charisma). With the gate holding, a press is held back two frames while the movies
  hear the mouse leave (-10000) and come back (`g_rehover`). `lz10`: the stick to Intelligence, the laser still on Charisma, a click took
  Charisma.
- **The focus a click strands (`bFocusToList`, `FocusToList`).** A laser click on a Pip-Boy sub-tab gave the keyboard's focus to the tab's
  label (`Header_mc.TabHeader_mc.AlphaHolder.RightOne.textField_tf`, `lz9`'s `bLog` line), the page it brought up didn't take it back
  as the stick's change of page does, and the stick's up and down went nowhere. A click on a row, or on the sub-tab of the page already
  shown, kept the list's focus (`lz8`). Now 0.25 s and 0.6 s after a release, if the menu's `stage.focus` is nothing, off the stage,
  hidden, or a TextField that isn't for typing, it goes to the shown `BSScrollingList` (`entryList` and `selectedIndex`) under the movie's
  mouse, else the first shown. `lz10`: STATUS to SPECIAL by a click, then the stick down twice stepped Strength to Endurance; a click
  on PERKS moved the focus to `PerksTab_mc.List_mc` by itself (the game's, when the list had it), and back on SPECIAL the stick worked.

The container (`player.openactorcontainer 1`, `lz11`, `lz12` full size): the hints are the pad's glyphs, A STORE, X TAKE ALL, R3 INSPECT,
B EXIT, L3 SORT, which `[Prompts]` leaves (the Quest's letters are the game's), where the mouse mode showed keys nothing sends. The hint
under the laser fills in as the flat game's does under a mouse, the list's row follows it, and the stick switched the category and
stepped the list. The re-walk 5 s after opening found no hints once ("none"), with the bar still drawn: not chased, `[Prompts]` maps
nothing in pad mode anyway.

**The perk chart (`[UI] sWholePictureMenus`, `[Laser] sMouseMenus`, both `LevelUpMenu`).** It never reached the headset: opened from the
Pip-Boy (Y) or by `ngvr.showmenu LevelUpMenu`, the panel showed only the HUD. A dump of every render target with it open (`lz15`,
`bDumpTargets`) had none of it; the presented frame had all of it (`lz16 present.png`). Its flags are a plain flat menu's (0x40d04c3,
renderer FlatScreenModel), but for kLargeScaleformRenderCacheMode, which no other menu logged had (`[Laser] bLog` now logs each menu's
flags, renderer and movie visibility as the stack changes). So while a menu in `sWholePictureMenus` is up, the panel shows the whole flat
picture instead of `iMenuLayer`; the chart covers it (`lz17`). Its input: in pad mode the stick steps it, A asks "Confirm selection?",
B cancels (`lz17`, `lz18`), but the laser's hover and click do nothing (`lz19`): its script picks input by `uiPlatform` (`onVBMouseOver`,
`onLeftStickInput` among its names; `Menu_mc.uiPlatform` read 1, the PC with a pad, and can't be set; `GridView_mc.SetPlatform(0)` left
no selection at all, `lz24`). In the mouse mode the laser chose a perk (`lz20`) but the arrow keys don't move it: its control context
(23) has only Ctrl and Alt, for the ranks. So a menu in `sMouseMenus` gets the mouse mode while it's the one in use (`lz21`: on as
the chart opened, the laser's hover and click chose Endurance Training, right B closed it, off again with the Pip-Boy's pad glyphs
back and its stick working). Empty `sMouseMenus` gives the chart the stick and A instead.

**The legendary item's screen (`[UI] bSkipFeaturedItems`, off in the repo, on in the user's INI; `main.cpp` `ApplyFeaturedItems`).** The user: "the screen when the player
finds a legendary item which pauses the game and shows the model". It's the inspect menu in its featured mode, and it comes from the
default object `FeaturedItem_DO`, keyword 001B3FAC (Fallout4.esm's DFOB 001B3FAD). The legendary mods add that keyword to an item's
instance (73 OMODs carry it in their DATA, 67 of them `mod_Legendary_*`, the rest named items' own, such as Shem Drowne's sword), and a
few base forms carry it (a locket, the birthday sweet roll, notes). Seven functions read the default object's form (0x1431ee278:
0x140d62e60 the pick-up, 0x140502c70 the add to the player, 0x140348090, 0x140465620, 0x140a44a70, 0x140a40370, 0x140c516a0), each
through a has-keyword call. Some act on the answer beyond the screen: 0x140a44a70 is a sort's comparison, 0x140348090 returns an index
in an item list by it, and 0x140c516a0 sets a flag (`0x140373bd0(0x1430f6ab8, 1)`) when it's there. Those change with the skip too;
not measured. So at game data ready it points at a fresh keyword nothing carries (logged `was 001B3FAC, now a keyword nothing carries`, `lz30`). Not seen working: the harness never brought the
screen up with it off (`lz26` a placed sweet roll picked up with `ngvr.pickup`, a new test command; `lz27` a 10mm given
`player.amod` with a legendary mod, dropped and picked up; `amod` acts on the player reference, so that 10mm likely never had the mod,
and the sweet roll's ref answered "hasn't" through the same keyword call the pick-up makes at 0x140d63298). It needs a legendary drop in
play. The harness test still to run: `player.AttachModToInventoryItem 4822 1f4426` (the 10mm and `mod_Legendary_Weapon_ArmorPenetrating`), drop
it, `ngvr.pickup`, with a has-keyword log on the dropped ref first, skip off then on. After its keyword check the pick-up (0x140d62e60)
also compares the item's owner with something and may set it through extra data; read, not run. With this on that's skipped too.

Untested: all of it in the headset, the barter, workshop and other menus in pad mode, and `bMouseMode=1` users with `bPadAndLaser=0`
(the gate and `bFocusToList` apply there too). The flipbook (`shots/work/lz.sh`, `FULL=1` for the panel at full size) and the
scratchpad's input generators (`aim.py`: `ra(u, v)` and `pip(su, sv)` to `RA` angles) made these runs.

### The UI layers are never cleared

A closed pause menu stayed in the eyes for good, over the world. Layers 17 and 18 hold the picture the panel needs, but the game never
clears them: each widget clears its own rectangle, draws, and that rectangle goes to the back buffer. So the window is right, and
the layer keeps anything that has closed or moved. The same stale pixels show with `bStereo=0`, so it's the game's way of working, not
ours. The eyes read the layer before the game draws that frame's UI, so `CarryUiLayers` copies it and clears it at every Present
(`[UI] bFreshLayers`). This also made the HUD right: the HP bar, compass and quest message now all show in the eyes. Only layer 18 is
used now (`sHudLayers`). Dumps of `rt18` taken with `bDumpTargets` come from the image-space pass, after the clear, so they show it empty.

### The workshop row's models (`[UI] sModelLayerMenus`, `iModelLayer`, `sModelLayerRegion`, 2026-11-08)

The workshop's item row showed empty brackets in the eyes. The game draws the row's 3D models into render target 25 (the eye's size,
1307 by 1307 after NGVR's resize, format 28, alpha solid on the models) and puts that only on the flat back buffer, with a green band
behind them. Layer 18 never has them. The models sit at the same x and y fractions of target 25 as the row has in the layer, so the
target stretched over the whole layer lines them up (run `wu2`'s `rt25`). While a menu in `sModelLayerMenus` is open, `CarryUiLayers` blends
it over the layer's copy before the HUD's pieces are cut, so a piece cut from the row carries them. The flat screen shows them only inside
`RowBrackets_mc` (214 551 851 73 of the 1280 by 722 stage); the row draws a fifth model past the right bracket, so `sModelLayerRegion`
clips to that box. Run `wu3`: the models in the eyes, fifth included. Run `wu4`: four, the fifth gone. The green band isn't drawn.
Off in the repo, on in the user's INI.

### The blur behind menus

Two sources, both off under `[UI] bNoMenuBlur`. Menus with `kUsesBlurredBackground` send an event to `UIBlurManager`: the sender (Address
Library 2284783) is patched to return at once, with its first bytes checked first. The Pip-Boy has its own, the image-space modifier named
`PipboyMenuImod` in the code (triggered in `re/text.asm` at 0x140b519b0 and 0x140b5209d): `ImageSpaceModifierInstanceForm::Stop` by
name, every frame it's open. Sharp in the dumps in both cases.

### Head position, recentre and heading

The camera root is the player's location plus the head's offset from an anchor in the room (`math::PlayAnchor`, `OffsetInWorld`), and its
height is the player's feet plus the headset's height. The game's own root trails the player (23 units at a run, measured) and sways, which is
fine on a flat screen and wrong here, so in first person the anchor is laid onto the player, not onto the game's root. A scene or VATS keeps the
game's place. The recentre chord (both stick clicks, `[Input] fRecentreHoldSeconds`) and every load (`[Camera] bRecentreOnLoad`) reset the anchor.

`[Camera] bHeadingFollowsHead`: turning your head turns the player, and the anchor with it, so the view doesn't move for it. The game's forward
is where you look. `[Input] sMoveRelativeTo=head` moves the stick the same way: walked 123 degrees against a heading of 125.

Not done: walking across the room moves the view, not the capsule.

### Conversations

`[Game] sGameSettings` is a comma list of `name:Section=value` written at GameDataReady, type by first letter. Defaults turn off the third-person
conversation camera (`bDialogueCameraEnable:Interface=0`, `bPlayDialogueRotations:Dialogue=0`). `DialogueMenu` is on `[UI] sNoBackdropMenus`,
so the choices sit on a clear panel with the world behind. Tested the natural way: look at him and press A. A console `1CA7D.activate player` with the
camera off gives the menu with no prompts, which is a fault of the test, not of the path.

Three separate faults stopped the stick picking a line. Press and release in one poll is nothing to a game that polls, so `g_taps` holds it for
`[Laser] iStickTapMs`. The test sent it before the choices were up. And arrow keys without `RI_KEY_E0` are the number pad's: the keyboard handler at
0x141675140 switches on that flag for virtual keys 0x0C to 0x2E.

XDI (Extended Dialogue Interface, the 1.11.240 build, v1.4.4) is in the user's own install, not NGVR's: the user downloaded it, and it may not
be redistributed or copied from. `shots/work/xdi-install.sh` put it in, refusing to overwrite anything, and wrote `shots/work/xdi-manifest.txt`
(each file and its sha256) and a copy of Plugins.txt from before `*XDI.esm` was added; `shots/work/xdi-install.sh - uninstall` takes it out again.
It replaces `Interface/DialogueMenu.swf` with a list of the full lines. Measured on the fake headset (`shots/work/xdi.sh`, Codsworth 1.2 m ahead):

| Run | What | Result |
|---|---|---|
| xdi1 | XDI loaded, the conversation left alone | F4SE: `plugin XDI.dll (00000001 XDI 00000001) loaded correctly`; XDI.log finds each of its signatures, no warnings. Codsworth greets the player himself; the panel shows four full lines, the one under the laser outlined |
| xdi2 | the laser's trigger at 13 s | `panel: click down at (810 585)`; the list goes from the next picture on and the cursor with it, `DialogueMenu` stays open and Codsworth moves; his reply itself isn't in a picture or the log |

The list is small on the panel at the default size; the user hasn't seen it in the headset yet. A flick of the turning stick can't press a
button here: while the laser works a panel menu the pad is disconnected (`HookedGetState`), and the panel's mouse mode stayed on through xdi2.

### The eye's projection

Until 2026-11-05 no eye was ever drawn with its own projection. The user saw it the first time they looked properly: zoomed in, and a tilt of the head sheared
the picture, more the further from the centre. Every earlier test and log read the frustum I had written to the camera, not what the renderer used.

`DrawWorld::Move1stPersonToOrigin` (2318293), inside `Render_PreUI`, calls `FUN_1421c8ee0` (2317602) on the world camera while the flag at 0x142f97b41 (4784627) is
set. That function makes a symmetric frustum from the game's FOV and aspect and overwrites whatever is there. `DrawWorld::Begin` does the same. So `ApplyEye`'s
frustum was gone before `FUN_14182bf20` (2277088) built the matrices. The picture was 80 by 48 degrees, 16:9, stretched over a square eye texture. Non-square pixels are
why a roll sheared: a rotation seen through a stretch is S R S^-1. Sources for the flag: the decompile (the setter, 2318349, and each reader) and the matrices logged at the cache fill.

`HookedRenderPreUI` now clears the flag around the two eye renders, and the first-person camera picks up the eye's frustum by itself, because it copies the
world camera's. The flag goes back after the second eye's world render, so the first eye of the next frame still starts from `Begin`'s frustum, and `ApplyEye(-1)` gives the game that frustum back. The flag's only writer (2318349, from `FUN_140c38e30`) is among a batch of settings writers, so only the restore keeps it armed.

Measured with the fake headset, 1600x1600, 63 mm tangents (`tools/t/pc.py` for the shifts, `tools/t/rollfit.py` for the roll):

| Measure | Before | After | Expected |
|---|---|---|---|
| Pixels per tangent, yaw | 951 | 742 (78 px per 6 degrees) | 744 |
| Pixels per tangent, pitch | 1684 | 695 (73 px per 6 degrees) | 695 |
| Roll of 40 degrees, best fit | +46.6, shear -0.030, stretch 0.970, match 0.380 | +39.95, shear 0.000, stretch 1.000, match 0.874 | +40, 0, 1 |
| Same, another heading | +35.6, shear +0.060, stretch 0.949, match 0.368 | +40.20, shear 0.000, stretch 1.000, match 0.914 | +40, 0, 1 |
| Matrix, left eye | 1.192, 2.119 | 0.930, 0.869, centre +0.070, +0.034 | from the tangents |

On the real headset, the matrix is 1.035, 0.869 with the centre at -0.035 and +0.035, as the 68 mm tangents want. `shots/vr/fix1/` is its own display.

**The jitter.** The camera jitters for TAA on `BSGraphics::State`'s TAA state, not on whether the resolve runs. `bDisableTAA` only answered `IsActive`, so the whole picture shook by half a pixel
every frame with nothing to resolve it. `bDisableTAA` now also clears that state around the eye renders, as the game itself does for menus (`FUN_140c38240`). Head held still, change between frames on
still edges, median grey levels out of 255: 15 to 35 before, 1 after (`tools/t/shimmer.py`, runs jit0 and jit1).
The state goes back after the second world render, so the left eye's image-space pass runs with it clear and the right's with it set. The jitter is made in the world render, and both eyes measure a median of 1 (run jit2), so that is left alone.

**The eyes' projections can change while playing.** ALVR's FOV follows the Quest's IPD wheel: l -1.1504 at 63 mm, -0.9325 at 68 mm. The game read it once, at launch, so moving the wheel
left the compositor warping with a projection the picture wasn't drawn with. `HeadsetOpenVR::ReadEyes` now reads it each frame and logs a change.

Numbers and judgements from before this date were made under the wrong view: anything that looked right by eye, the frame times as a VR measure, world scale, and the size of the hands.
Still wrong, and small: `FUN_142183870` (2316567) leaves a value at 0x142f99420 for `BSParticleShader`'s size scale, from the game's FOV and not the eye's, so particles
should be 1.15 to 1.4 times too big. That is from the sums; it has not been seen or measured. Image-space effects have now met an asymmetric projection for the first time; none has looked wrong at Sanctuary, but nothing else has been checked.
With the flag clear, `FUN_1421c8ee0` doesn't run during the eye renders, so `lodAdjust` (camera+0x194) stays at what `Begin` set from the game's FOV: objects at the edges of the wider view may sit a LOD lower than they should. Shadow cascades are also unchecked at the new top and bottom edges. Neither has been seen or measured.

GPU at Sanctuary on the headset: SteamVR's "game's GPU work" 13.65 to 13.70 ms before, 13.77 to 13.91 after, against 13.89 at 72 Hz; its average application GPU 11.6 ms; 0 dropped, 0 reprojected in about 60 s. Doubling the vertical view barely moved it, so this is fill rate at 2624x2860 and not geometry. It's the case for DLSS on the wishlist. Busier cells have not been run at the true view.

### Culling and the sky (`bCullWholeView`, `fCullMargin`, `bSkyOnEye`)

**Culling.** The user reported things vanishing at the top and bottom of the view. On the fake headset, at one heading and stepping the pitch up (`Hy225,<pitch>`), the road goes at 20 degrees, the ground at 24, shrubs by 28, leaving LOD water and bare foundation posts. Looking down 30 degrees loses roofs, pylons and trees. The game's frustum has tangent 0.472 up and down, 25.3 degrees, which is where the ground leaves it. `shots/dumps/` has nothing from this; the sheets were in the session's scratchpad.

`ApplyEye(-1)` put the game's frustum back on the camera after the eyes, and the game culls the cells from the camera between renders. `FUN_1421bc240`, in the main loop's cull (`FUN_1402d74f0`), calls `FUN_1417fe9e0`, which builds planes from `camera + 0x160`, and the worker jobs `FUN_1417e1eb0` and `FUN_1417e2150` do too. A trace of every call to the plane builder `FUN_1416cfac0` (16 sites) showed those sites reading 0.47. I didn't separate which of them does the dropping: the fix covers them all. What they drop is gone from both eyes, whatever frustum the eyes then have, so `bCullPerEye` couldn't help.

Between renders the camera now holds `math::WholeView`, the outermost of both eyes' tangents times `fCullMargin` (1.15, for a head still turning when the eyes are drawn; the cull runs before the newest pose). `DrawWorld::Begin` still rebuilds the frustum from the game's settings while its flag is set, so near and far stay live, a flat frame gets the game's own, and `ApplyEye(0)` replaces it for the eyes as before.

Anything on the game thread that projects through the camera between renders now does so through the wide frustum. The floating HUD markers did, and now get the overlay's own frustum instead ("Floating quest markers" below); VATS's target boxes aren't exercised. Cost on the fake headset, Sanctuary at a level view, frame 6.2 to 8.2 ms. On the real headset the user confirmed the culling is gone; frame rate there not yet read.

**While a menu pauses the game.** The user saw the ground go again with the Pip-Boy open, looking up. `[Debug] bTraceCull` hooks the seven calls of the cull's plane builder `FUN_1417fe9e0` (2276370) and samples the camera between renders and as a render starts. On the fake headset, pitch 30, Pip-Boy closed: one cull a frame, at 0x1421bc2f7, reading 1.277 up and -1.371 down, the whole view. Pip-Boy open: the camera still held the whole view between renders, but the cull read the game's 0.472, every frame. While paused, `Main::OnIdle` (2228917) takes a path that sets the camera's FOV each frame outside VATS, through `FUN_1421c8cc0` (2317601) on the world root at 0x140c3408c and 0x140c34531, then culls at 0x140c345f7. That FOV set rebuilds the whole frustum and doesn't look at the flag `Begin` does. `HookedIdleFov` now puts the whole view back after both. Both fire during the load screen too. Proof, `shots/dumps/cullA`, `cullB`, `cullD`: closed, open before, open after. Before, the road, the grass and Codsworth were gone from the bottom of the left eye. After, they're there, and the cull reads 1.277 and -1.371 with the Pip-Boy open. `cullC`, open with `bCullWholeView=0`, looks like `cullB`. Not checked: the other 14 callers of `FUN_1421c8cc0`, such as the console's `fov` and dialogue, which would narrow the cull the same way if one runs between a render and the cull.

Two things went wrong on the way, both mine. `tools/testrun.sh` silently ignored a setting missing from `NGVR.ini`, so a test of exactly this fix ran with it off and I wrote it off as disproved; the script now stops on an unknown key. And the first thing I tried, passing the wide frustum only to the main loop's `SetFrustum` calls, changed nothing, because `FUN_1417fe9e0` takes the camera's frustum itself.

Once, the first load after an install stalled 121 s at the first main cull (coc to first frame, against 6 s). It has not come back in about 15 runs since. Cause unknown.

**The sky.** The sky is a small dome under `Sky::root` (2698068, a child of the shadow scene node): cloud shapes with bounds of 330 to 590 units. It looks infinitely far away only because `DrawWorld::Begin` puts the root on the camera, once a frame, at the head. So each eye saw it from one side. Looking up 50 degrees, 63 mm, 1600 wide:

| | Clouds, disparity px | Far hills | Infinity, from the tangents |
|---|---|---|---|
| Off | 121 to 124 | 113 | 111.9 |
| `bSkyOnEye=1` | 112 | 113 | 111.9 |

`ApplyEye` moves the root to the camera's world position for each eye and updates down it, with the camera in `NiUpdateData` as `Begin` has it. Rain (`Weather`, 2698069) stays on the head: it's near, so parallax is right. Measured with `$S/disparity.py`, a patch match along the row, kept nowhere yet.

**Settings NGVR changes stay out of `Fallout4Prefs.ini`.** `bDepthOfField=0`, `bMotionBlur=0` and `bGodRays=0` turn off settings in memory, and the game writes its prefs back when it quits, so they used to stick for good, flat play included. Found by diffing the file: `bVolumetricLightingEnable` had gone from 1 to 0. A hook on `INIPrefSettingCollection::WriteSettings` (slot 8) puts each back for the write. Since 2026-11-06 that covers every game setting NGVR changes in memory, not just those three: `[Game] sGameSettings`, the near plane, the z-prepass and the laser's cursor setting all go through `hands::KeepOutOfPrefs`, which keeps the raw value from before NGVR's first change. The hook is always in, from plugin load (`hands::InstallPrefsGuard`). It used to go in at GameDataReady, and on 2026-11-06 the game wrote its prefs 10 s into a session, about 4 s before that: `[Pipboy] fScreenScale`'s 1752x1400 went into the user's file, and the next launch doubled it to 3504x2800. The two lines were put back to 876x700 by hand, and `ScalePipboyScreen` now warns when the prefs don't give the game's 876x700. What makes the game write at startup isn't known: the session before was 16 s long.

The proof is the file. With the prefs set to `bDialogueCameraEnable=1` and `bShowCompass=1`, a run at the Vault 81 entry with the dialogue camera off through `sGameSettings` and the compass off through the console's `setini` (`pg3`): after the game's write, `bDialogueCameraEnable=1` and `bShowCompass=0`. The console's change, which NGVR doesn't know of, reached the file, and NGVR's didn't. With only NGVR's changes (`pg2`) the write left the file untouched, its time included. That fits Wine's `dlls/kernel32/profile.c` (wine-mirror master, read 2026-11-06): `PROFILE_SetString` returns early when the value's the same, and `PROFILE_FlushFile` returns before opening the file unless something changed. Not every quit writes the prefs: of 694 test runs, 20 logged a write, nearly all at the Vault 81 entry.

**Was the dialogue camera off before NGVR?** The user's prefs have `bDialogueCameraEnable=0`, where the game's default file has 1. `sGameSettings` has turned it off in memory since 2026-11-05, and nothing guarded it until now, so NGVR may have written it. Every backup here was taken after that. If the user didn't choose it, the game's own Settings menu can turn the dialogue camera back on for flat play; with NGVR running it stays off whatever the file says. The same question is still open for `bDoDepthOfField=0` and `bMBEnable=0`.

So while NGVR changes them, these belong to `NGVR.ini`. Changing one in the game's own settings menu doesn't last, as the write puts back what the file had. `tools/testrun.sh` doesn't guard this file: a test run that reaches the main menu can write it, and `uPersistentUuidData*` changes. Back it up and restore it by hand around such a run until `testrun.sh` does it itself.

**The haze (`bGodRays`).** What the user called a chequerboard: translucent sheets across the sky, with hard straight edges and corners, fixed to the world and at the same place in both eyes. It's the game's god rays (`bVolumetricLightingEnable:Display`, `GFSDK_GodraysLib`). Same pose (`Hy45,30`), the biggest brightness step between rows of the sky, out of about 168: 8.84 with them on, 0.84 off. At the same pose with the game's own frustum (`bUseEyeFrustum=0`) the edge isn't there, so the wider view is what shows it. I don't know why: I'd look first at where the volume is cut off, its shadow cascades or the far edge of its light volume, against the eyes' projection. They're off by default in stereo. A per-eye fix is `WISHLIST.md` item 4. They look fine in the flat game, and their GPU cost on the real headset hasn't been read. The console's own knobs, 2026-11-11 (`shots/work/gr.sh`: the same pose, the biggest step between rows of the left eye's sky above the house, 0 to 255; one run each):

| Run | God rays | Command at 6 s | Step | Source |
|---|---|---|---|---|
| grw1 | on | none | 7.06, at row 408 of 800 | measured |
| grw0 | off | none | 1.55 | measured |
| grw4 | on | `gr off` | 1.55: the commands work | measured |
| grw2, grw3 | on | `gr maxcascade 3`, `1` | 7.06, 7.05 | measured |
| grw6, grw7 | on | `gr grid 512`, `64` | 7.04, 7.10 | measured |
| grw5 | on | `gr quality 3` | 6.01 | measured |

So neither the shadow cascades nor the grid places the edge, and quality only softens it. What's left is what NGVR hands the library: the eyes' asymmetric, wider projection where it expects the game's. The next step would be to read the view and projection the game passes into `GFSDK_GodraysLib` per eye.

**`bDisableTAA=0` is broken at eye-sized targets.** The left eye comes out solid blue, (0, 0, 245). Noted here because DLSS will depend on the same motion vector and jitter path. Not investigated.

### How old the head's pose is (`bLateHeadPose`)

The user felt it: moving the head, the camera lagged slightly. On a real headset every frame was drawn from the pose before the newest, and the compositor warped as if it had the newest, so nothing took the difference back out. The fake headset reads 0.03 frames behind, because its `WaitFrame` returns at once, which is why no test showed this.

The world render starts about 0.3 ms after `WaitGetPoses` returns, so the game's update must have run before the pose arrived, during that wait, and it read the one before. `camera::PlaceCameraFromNewestPose`, on the render thread ahead of `hands::Update`, places the camera again from the newest pose. It writes no game state: a turn of the head goes on the player and the anchor only from the update, which takes up the same turn itself a frame later. Hands, body and HUD read `PlayYaw` and `PlayHeading` and the same frame, so they stay with the camera. They used to draw from the newest pose inside a camera a frame older; that should be better too, though it wasn't measured apart.

Measured on the real headset with a fake head sweep, in the renderer's own matrices, 1500 frames each:

| Measure | Off | On | Size of a frame |
|---|---|---|---|
| Turn, frames behind | 0.98 | 0.00 | 0.83 degrees at 60 degrees a second |
| Slide, frames behind | 0.99 | 0.00 | 0.29 units at 0.3 m/s |
| `bHeadingFollowsHead=0`, turn, frames behind | not run | 0.00 | 0.83 degrees |

With a rifle out, on, on the real headset: two snap turns moved camera minus head by exactly 45 degrees and back, stick walking moved the player, and hands and gun stayed put in every flip (`shots/vr/fix/pg0.png`).

Trap, found by that measure: the pose age read 0 while the renderer was still 0.98 frames behind, because the first version kept the heading from before the update's own turn. A serial only says which pose was picked up. Use `[Debug] bLogHeadLag=1`, `tools/t/headsweep.py yaw|slide START SECONDS` for `sFakeInput` and `tools/t/headlag.py LOG`, and run them on the real headset for the OpenXR backend.

This takes one frame, 14 ms at 72 Hz, off what the game adds. ALVR's own delay is untouched: its reprojection in the headset covers turns, not a slide of the head. Not checked: whether anything is left that's ours, because the measure stops at the renderer's matrices. To separate that from ALVR, compare with another SteamVR game on the same stream.

### Render size, the stream and sharpness

The user, in the headset: stretching at the very edges of the view when moving fast, and blurry even at the menu.

**Over budget in real play.** The user's own session (`shots/dumps/user-play-1.log`, out in the world, head moving): frame 14.62 ms median, 68 fps; SteamVR's GPU work 14.40 ms median and 15.92 at most, against 13.89 at 72 Hz. SteamVR's summary for that same session says 0 dropped, 0 reprojected, so that summary can't be taken as evidence on this ALVR setup, and earlier statements here that lean on it are weaker than they read. A still headset at Sanctuary sits right at the limit and hides this.

**Render size.** SteamVR asks for 2624x2860, but ALVR's stream carries 2144x2337 (`transcoding_view_resolution` Absolute 2144 in `~/.config/alvr/session.json`), so a third of the pixels were being thrown away on the way. `[Stereo] fRenderScale=0.817` renders at the stream's size. Same view, real headset: GPU work 13.85 to 10.9 ms, application GPU 11.45 to 9.22 ms. That number belongs to this machine's ALVR settings: before release the default should come from the runtime, or go back to 1. Fake headset tests now run at 1307x1307, so pass `fRenderScale=1` to compare with figures from before this (744 and 695 pixels per tangent, for instance). `build.sh --install` doesn't replace an existing installed INI.

**Not measured:** whether this removes the stretching or changes the sharpness, or how it trades against jagged edges with TAA off. The display captures for it were black, with the headset off the head, so that's the user's call. `tools/t/sharp.py QUEST.png` is written for it and has never had a live picture to read.

**The stream, untouched, as it's the user's and serves their other games:** H.264, 75 Mbps constant, NVENC preset P1, and foveated encoding with an edge ratio of 4 by 5 outside a centre of 0.45 by 0.4. Those are the first suspects for both the softness and the smear at the edges, along with ALVR showing an older frame turned to the current head, which runs out of picture at the edge. That's reasoning, not measurement.

**Menus.** See "The UI's own size", next.

**Playing it:** `tools/quickload.sh [KEY=VALUE ...] ["console command" ...]` is a new game at Sanctuary with the 10mm in hand, a combat rifle, and 200 rounds for each. Tested by firing both, in the nested session with a fake headset.

### The UI's own size (`[UI] iUiWidth`)

The game works at `iUiWidth`, 2560 by default, with the height from the window's shape, limited to the eye's targets. This machine's eye makes that 2144x1208. The window stays what `iSize` asks for and shows the same picture scaled. `src/UiSize.cpp`, sums in `ui::GameSizeFor`.

**How.** The swap chain, the window-sized targets and each Scaleform viewport all come from the numbers handed to the renderer's start (0x140c30c5d -> 0x141816080), so the hook changes those and nothing else in how the UI is drawn. The settings themselves aren't touched, so `iSize` in `Fallout4Prefs.ini` stays as it was: a matched pair of runs, on and off, left the file identical. The game rewrote its own `uPersistentUuidData` lines once during these tests, for a reason not found. The rest keeps the window apart from that size: `CreateWindowExA` makes the smaller window, `GetClientRect` and `GetWindowRect` give the game's size for it (the first is read every frame at 0x1418184ba, into what the projection and targets read), `WM_WINDOWPOSCHANGED` is rewritten so the game doesn't resize the swap chain to the window, and the mouse is scaled in and out. The laser's `WM_MOUSEMOVE` carries `kCursorInUiPixels`, so it isn't scaled.

**The limit.** The UI's layers use depth target 1, the world's main depth, for widgets at least. A UI wider than it gets black rectangles over those widgets. This was the black bar first seen at 1920x1080, wrongly put down to the window clamping to 1060 rows.

| Fake eye 1600x1600 | Main menu's bar region, fraction black |
|---|---|
| UI 2560x1440 | 1.000 |
| All 49 resized colour targets kept at the UI's size | 1.000 |
| Depth target 2, 4 or 11 kept | 1.000 |
| Depth target 1 kept | 0.000 |
| Eye made 2560 wide, or UI 1600x900 | no bar, by eye |

Depth 1 has to stay at the eye's size for the world, so the UI stops there. DLSS at modes below eye size now does take a depth target for the UI alone, see "DLSS", and `iUiWidth` could use the same one to go past the eye's width. From memory, DXVK refuses a colour target larger than its depth target, which would explain this and maybe target 63's oddity too; neither is checked.

**Mipmaps.** `bUiMips` and `fUiMipBias`. The panel, the HUD layer and the hand pieces each draw from a copy with four levels, rebuilt once a frame while used.

"Press any button to start" on the panel, the real headset's proportions faked (`fPanelWidth=3.5` on a 1600 panel eye, so about 1300 pixels across; `fRenderScale=1.34`). Strongest edges as a fraction of the text's contrast, one still each, with the menu's slideshow behind:

| UI and mips | Edge, 99th percentile |
|---|---|
| 1280x720 | 0.673 |
| 2144x1208, bias -0.5 (default) | 0.779 |
| 2144x1208, no mips | 0.844, crunchy by eye |
| 2144x1208, bias 0 | 0.616, softer than 720p |

Shimmer in motion isn't measured: these are stills.

**Same at both sizes, fake headset:** the laser's sent position against the game's cursor (933 775 and 933 774 at 1600x904; 747 618 and 746 618 at 720p), the highlighted row on the pause menu and its words, the Pip-Boy's mouse (529 646 and 529 647, in its own 876x700 target), and the HUD pieces' rectangles, which scale by exactly 1.25.

**Cost.** Frame 7.34 and 7.31 ms with `iUiWidth=0`, 7.55 and 7.57 ms at 2144x1208 (fake headset, Sanctuary, eye 2144x2144): about 0.25 ms. It wasn't split between size and mipmaps.

**Not exercised:** the real headset, a real mouse on the smaller window, the cursor clip and placement scaling, dragging the window, `bFull Screen=1` (ignored, by reading the code path only). The menu's washed look in `mn1080` is probably just its slideshow crossfading, as the same look shows in a clean frame.

**Dump timing.** The intro's length in frames varies by run: `iDumpPresented=70000` usually lands on the main menu at this frame rate, and 130000 is safe.

### The first-person pass

The arms and weapon are not drawn in world coordinates. `firstPerson3D` sits near the world origin (root at about (3 3 0), `RArm_Hand` about
(30 4 105)) and `DrawWorld::Move1stPersonToOrigin` (2318293, 0x1421f2bd0, called from 0x1421f317e) draws it from its own camera (2712915):
- rotation and frustum copied from the world camera (2712877, the same object as `Main::WorldRootCamera()`), with near set to a constant 1.0. While
  the FOV flag below is set, the frustum it copies is rebuilt from the first-person FOV just before, and the world camera's from the world FOV just after;
- position from three floats of its own (2712911, 0x143e622b8), a constant (0.05 0.05 120.49) in play.

So the per-eye move of the camera root never reached them: 0 px between the eyes, against the 151 px that 64 mm should give at 27 units. They looked
infinitely far away. `[Stereo] bFirstPersonPerEye` adds the eye offset to those floats; measured 151 px after.

**Its motion vectors (`[Stereo] bFirstPersonHistory`, off in the repo, on in the user's INI since 2026-11-08).** `NiAVObject::UpdateWorldData`
(vtable slot 52, 0x1416c8ac0) copies `world` (+0x70) into `previousWorld` (+0xc0) on every call. ROCK's `HeldScenePresentationPolicy.h`
says the same. NGVR updates `firstPerson3D` two or three more times a frame after the game: the skeleton under the head, then the hands and
gun, then the arms on the body. By the render, the gun's and gun hand's `previousWorld` is where they already are. Not every node is caught:
14 of 139 had `previousWorld` equal to `world` at the left eye's render in fpm5, and those include the gun and the hand that holds it. The
still Pip-Boy's `previousWorld` was somewhere else entirely, 40 px away on screen. With the setting on,
before each eye renders, every node under `firstPerson3D` gets back the `world` it had when that eye last drew it. A node seen for the first
time keeps `previousWorld = world`. Found from the user's F10 of 2026-11-08 12:04, which shows smear lines along the bottom of the right
eye's laser pistol grip.

Tests: Sanctuary, DLSS on, the head still, the right controller swaying in yaw (`shots/work/fpm.sh`, `SWAY` degrees, 0.8 s cycle), dump at
24 s, with the yaw passing 0 at its fastest. Measured on the motion target DLSS reads (`shots/work/fpmv2.py` colours it):

| Run | Sway | bFirstPersonHistory | Gun and gun hand | Pip-Boy, still on the left wrist | First person over 20 px |
|---|---|---|---|---|---|
| fp1 | none | 0 | 0 | 40 px false, both eyes | 14 to 16% |
| fpm1, fpm3 | 6 deg | 0 | 0 while moving | 40 px false | 13 to 15% |
| fpm2 | 6 deg | 1 | moving, both eyes alike | 0 | 0% |
| fpm4 | 25 deg | 0 | 0 while moving; the forearm moves | 40 px false | 15%, 25% |
| fpm5 | 25 deg | 1 | barrel one way, elbow the other, grip near 0 | 0 | 1%, 12.5% (the forearm) |

- Both eyes draw the same first person: in fpm6, 0 of 137 nodes moved between the left eye's render and the right's. Matched pieces of
  gun and forearm (`shots/work/fpmatch.py`, 24 px blocks of the right eye found in the left by colour) move alike: in fpm5, -6.3 against
  -6.9 px on the gun, 8.4 to 10.6 against 7.3 to 10.0 on the forearm. The right eye's larger share over 20 px is its view taking in more
  of the fast-moving forearm.
- Borrowing on in the fpm runs. It isn't what streaked the grip: the grip is inside the first person's zone, which the right eye draws itself. The Pip-Boy is in depth and motion but not in the colour DLSS gets, so its false vectors dragged whatever
  was under it.
- Not shown: any change in the finished picture. `shots/work/ghost.py` compares each eye's output with its own input around the first
  person. It read the same with the fix on and off, at both sways: 1.55 and 1.48 against 1.55 and 1.49 at 25 degrees. One frame isn't enough,
  the HUD and the tone mapping swamp it, and `additem` draws a different Hunting Rifle variant each run. Whether this was the streak is for
  the user to see in the headset.
- Cost: 81 to 139 nodes a frame, two hash maps.
- The third-person body is updated several times a frame in `Body.cpp` too, so it likely has the same fault. Not measured.

**The hands out of place for a moment as the Pip-Boy closes (the user, 2026-11-08), found: `[Hands] fGunHoldMostUnits`.** The next two paragraphs
were read from the code before the cause was found: the GPU was with the
user's VM. Ruled out: hand damping runs on the real clock every Present; the weapon state held at 3 through a Pip-Boy in `act27`; the world
isn't kept as a picture while the game is paused. What draws the first person:
- `hands::Update` places them each world render, in `HookedRenderPreUI`, unless it returns early. One early return is the camera's state not
  being first person. That would also leave the root at the game's place and show the third-person head and weapon (`Body.cpp`).
- The first-person camera's floats (2712911) are set by the game in `Main::OnIdle` (ID 2228974, the call at 0x140c3910e) from
  `cameraStates[kFirstPerson]`'s position (0x141026820, the default 2703451 with none), before the render call. `ApplyEye` replaces them with
  the head the hands were placed from, or keeps the game's on a frame the hands weren't placed. The other writer, 0x1401dbdb0, is in the static
  initializer table.
- In `bh4`, unarmed, the game's floats read z 120.49 0.64 s after a Pip-Boy close against 112.00 elsewhere, 8.49 units apart. The right hand
  bone was in the same place, so the hands were placed and the eyes drew from NGVR's head. The game's value differs for a while after a
  close; it only reaches the picture on a frame the hands skip.

`[Debug] iTraceAfterPause` (off in the repo, 90 in the user's INI) logs each world render for that many after the game unpauses: the camera's
state, the weapon's, `hands::UpdateExit()` (placed, or why not), the floats as the game left them and as the left eye drew from them, and
how far the gun hand moved from where NGVR left it by the end of each eye's render. A frame not placed, or a hand moved during the render,
names the cause. The user's run found it, below.

Found, 2026-11-08 evening, from the user's F10 ("captured in the fraction of a second after leaving the pip-boy: the hand quickly moves to
meet the gun") and their `iTraceAfterPause` log of four closes. The gun was on the controller; the right hand stood off to the side with
its sleeve stretched. The trace: hands placed every frame and nothing moved the hand during either eye's render, yet the placed gun hand
started about 195 units from the player and swept in, dipping 90 units and overshooting, settling about 45 frames (0.6 s) later. All
four closes drew the same curve. The hand is placed from the gun through the animation's hold of the weapon node,
`handAt = gunAt * Inverse(g_animWeapon)`, and as the Pip-Boy closes the game brings the gun back from out of sight: the node starts
about 220 units from the hand and takes over a second to return, against 7 to 9 units for every weapon in the logs. So the hand went
where the animation's gun was, relative to the real one.

The fix, `[Hands] fGunHoldMostUnits` (0, off, in the repo; 15 in the user's INI): a hold farther from the hand than that isn't the hand
holding it, and `NearHold` (HandLogic.h) gives the last near one instead. The kept hold starts afresh when the weapon node's child changes,
so a weapon held farther out keeps its own. When the animation's hold is near again, `[Hands] fGunHoldEaseSeconds` (0.2) takes the hand over
to it with a smoothstep: without it the hold came back at 13.4 units against the kept 7.4, and the hand jumped 15 units in a frame. The trace
line now ends with the animation's hold and the one used. Runs with `shots/work/pbexit.sh` (Sanctuary, the 10mm drawn at 6 s, the Pip-Boy
open from 9 s to 13 s), the gun hand in first-person space:

| Run | Setting | Frames traced | Largest step in a frame | Hand at the first frame | Measured or inferred |
|---|---|---|---|---|---|
| pbe3 | off | 60 | 15.1 units, frame 7 | (-182.1 40.8 176.8) | measured |
| pbe5 | 15, no ease | 260 | 15.1 units, frame 78, as the hold came back | (17.3 -2.1 89.6) | measured |
| pbe6 | 15, ease 0.2 s | 120 | 0.1 units | (17.3 -2.1 89.6) | measured |

In pbe6 the hold went from 223.5 units to 7.9 by frame 98 while the hand stayed within 0.54 units of (17.3 -2.1 89.6): the last of that is
the game settling at 7.9 against the kept 7.4. Heavy weapons' holds are untested: one held farther than 15 units from the hand would never
be near, and keeps the animation's, sweep and all.

First-person space plus the player's location is world space. 0x140c33365 writes the player's location into the globals at 0x1434484e0 (2703465)
and the launch code at 0x140e43059 adds them to the fire node's position.

### How a shot is aimed

`TESObjectWEAP::Fire` (2198960) builds a `ProjectileLaunchData` and calls 0x140e42ea0 (2236960, at Fire + 0x285). For the player that function:
1. takes `origin` from the fire node's world position (0x140c82b60 finds it; `[rsi+0xa0]`) and adds the offset above;
2. goes elsewhere in VATS (`[0x1430f9fd0+0x40] == 1`, 0x140e42fc4);
3. for a type 0xa weapon uses `GetCurrentFireLocation` and the player's own angles;
4. uses the node's own forward (`[node+0x80]`, row 1 of the world rotation) only for `kEmbeddedWeapon` (bit 19 of `[weap+0x2a8]`, turrets and the like) or
   certain camera states (0x141026f20);
5. otherwise aims from the camera's forward at the crosshair.

The angles come from 0x140efad10: `zAngle = atan2(x, y)`, `xAngle = -asin(z / length)`.

Fire events run during the game's update, not at render, so a node posed only at render is not what launch reads.

### A shot's flash and smoke (`[Hands] bPlaceMuzzleFlash`)

The user saw the smoke from a shot appear at a fixed point in front of them. The flash hangs on a node of its own, a `BSFadeNode` under the first-person root (`skeleton.nif`). `MuzzleFlash`'s placement (2236918, 0x140e3f750), from its update (2236917, 0x140e3f560), sets that node's local from the projectile node's world through the inverse of the root's, as the animation posed it, then updates its transforms (vtable +0x1b0). That's before `Hands.cpp` puts the gun on the controller. So the flash stayed where the animation holds the gun, 22 to 27 units from the drawn muzzle with the double-barrel and 6 to 8 with the suppressed 10mm (logged). The layout has two sources. In FRIK's `MuzzleFlash` for FO4VR, the flash node is at +0x10 and the projectile node at +0x18. In the flat game, the placement reads +0x18's world (0x70 on) and writes +0x10's local (0x30 on). Measured at the consumer too: the struct's projectile node is the gun's own `ProjectileNode`. The struct is reached from `EquippedWeaponData::muzzleFlash` (+0x28), with the item's data checked against `EquippedWeaponData`'s vtable.

After the gun is posed, `PlaceMuzzleFlash` does the game's sum from where the projectile node is now and updates the flash's subtree. FRIK's `fixMuzzleFlashPosition` (GPL-3.0) does the same for FO4VR, and NVVR's `PlaceMuzzleFlash` for New Vegas. The smoke and sparks aren't children of the flash. They're add-on nodes (`BSValueNode` `AddOnNode16`, `17` and `01` on the shotgun's `MuzPistolSmall01`). In `Fallout4.esm` these are the ADDN records `MPSMuzSmokePuffSmall02`, `MPSSmokeGunSmokeSmall` and `MuzSparks01MPS`: particle systems that read the node's place as they emit. Moving the flash at render moves them too. So whatever emits them does it after this hook, or relative to the node.

Measured on the fake headset with the double-barrel (92217, shells 1F673), at night, two shots, a still every 0.04 s from the second (`tools/t/smoke.sh`, `MORE`, `EXTRA`): off (`mf7`), the fireball sits above and to the right of the barrel's end, and the sparks and brown smoke bunch at that point. On (`mf8`), the fireball is on the barrel's end in both eyes, and the sparks and smoke come out of it along the shot's line. Log: "muzzle flash placed 21.4 to 26.7 units from where the game had it, now 0.00 from the node". The first shot after the gun is drawn shows no flash on the fake headset in one run (`mf6`), where the flash node was attached about 0.1 s late; the next run's first shot (`mf7`) had it at once. Untested: other guns, automatic fire, the headset, and smoke against a moving hand. The placement runs once a frame before the eyes, so smoke emitted while the hand moves fast may lag a frame.

### The Fat Man's round in the hand

The user: the Fat Man "still can't draw from over the shoulder". The take worked (`fm2`: "took a round"), but nothing was drawn in the hand (`fm3`, the left hand brought in front of the eyes). The ammo model's copy hung on the gate node, `WeaponMagazineChild2`, which the game hides once the Fat Man has fired, and a child of a hidden node isn't drawn whatever its own flag. The copy now hangs on the gun's root, placed where the gate is, so the measures and the rest place are the same. Its collision objects are also taken off (the nuke's model has one; the copy is only drawn). With the reload log on, the held round's place against the hand is logged every 90 frames. `fm4` to `fm9` were spent on a bug of my own in that log (it split an if from its else, so a held round was placed as a falling one, at the player's place negated); `fm10` has the nuke in the hand, held at the hand every frame. Run with `shots/work/cellprobe.sh` (`FIRE=1`, `PATHS` with a shot at 20 and the hand brought in at 22.5, `DUMP=23.3`, `BASEINI=shots/work/userbase-cell.ini`). Not run: the Missile Launcher and the other ammo-model guns since this change.

**The nuke in the gun after a load by hand** (`[Reload] bShowGunRound`, off in the repo, on in the user's INI; play-test item 35c, 2026-11-10). The user: the nuke shows in the left hand now, but once loaded it isn't seen in the gun. The gun's own nuke is `WeaponMagazineChild2` > `CNuke` > `FatManProjectile:1` (`bLogTree`, `fm13`). `sLogNodes` on those three (`fm14`): shown from 17.4 s, and at the shot (22.17 s) the game culls `WeaponMagazineChild2` itself; the round in by hand at 28 s left it culled. Only the game's own reload shows it again. Now a round in by hand on a `sAmmoModelWeapons` gun counts (`Wanted::inserts`), and `PoseParts` shows the gate again if it's culled. Runs: `shots/work/cellprobe.sh` with the user's INI, the gun turned side-on at 19 s and 30 s, fired at 22 s, a round from the shoulder to the gate at 26 to 29 s (path in the scratchpad's `fm13.paths`). Yellow pixels of the nuke's nose at the gun's front, per eye of the 800-wide still (measured):

| Run | When | Left | Right |
|---|---|---|---|
| `fm13` | 20 s, loaded by the game | 295 | 672 |
| `fm13` | 32 s, loaded by hand, `bShowGunRound=0` | 23 | 23 |
| `fm15` | 32 s, loaded by hand, `bShowGunRound=1` | 271 | 680 |

`fm15`'s log: "'WeaponMagazineChild2', hidden since the gun fired, shown again", and the node unculled at 28.2 s. Not run: the Missile Launcher and the other `sAmmoModelWeapons` guns, whose gates the game may or may not hide; the setting only shows a gate that's culled after a round goes in.

### Open from the 2026-11-10 night pass

- Play-test item 2, the right eye brighter in workshop mode: found and fixed, `[Stereo] bBokehDepthOfField` (default 1, as the game; 0 in the user's INI 2026-11-10). Workshop mode turns on the game's bokeh depth of field (ImageSpaceEffectEnum 20), but its IsActive (0x142215b90) reads strengths on the ImageSpaceManager (+0x10c, +0x11c) that the game's caller sets before its own image-space call, so only the right eye's pass, the game's, runs it; NGVR's left pass doesn't. `[Debug] bLogImagespace` now also lists the top-level effects whose own IsActive says yes: wst2 has 20 in the right's list only, from the moment workshop mode starts. `sPixelTrace=2,436,160,dump,1` (wst1) showed what it does: the colour grading (effect 15, ps ...6259f0) writes straight to the final picture in the left's pass, but with the depth of field after it in the right's pass the graded, gamma-encoded output goes to render target 3, which is where NGVR takes the eye from (`iWorldTarget`), and NGVR's blit encodes it to sRGB again. Graded (0.4414 0.6797 0.8906) encodes to (177 215 242); the right still had (178 215 243) there. The depth of field's own output went to the final LDR target, which neither eye shows. `HookedBokehIsActive` (VTABLE::ImageSpaceEffectBokehDepthOfField, ID 795043, 0x142915fc0, RTTI .?AVImageSpaceEffectBokehDepthOfField@@, slot 8) answers false while stereo renders when the setting is 0. Any top-level effect the game runs after the colour grading would do the same to render target 3: TAA (18) is already off in stereo, and the dynamic-resolution upsample (21) is the one left, flagged on but its IsActive never yes in these runs. Eye means, workshop mode with the help box dismissed: repo INI, wst3 (0) 137.7 and 136.4, wst4 (1) 137.6 and 198.2; the user's INI, wst5 (0) 135.8 and 134.7, wst6 (1) 135.8 and 196.1. The earlier findings stand as background: reproduced (wsb1, StartWorkshop: left 137, right 198; wsb3 without, 137 and 136). Not eye adaptation (a trial left pass at adapt speed 0, wsb2, changed nothing); one game image-space pass per world render (wsb4); both eyes' image-space state the same, `[Debug] bLogImagespace` (wsb5); the world pictures within 3% (wsb6, `[Debug] bDumpDepth` now dumps `rightworld-rtN` too). The right eye is the wrong one: it's hazed (blacks lifted), and the left matches plain play (wsb13, the help box dismissed: 138 and 198). Not the workshop's outline (wsb12, `[Workshop] bOutlines=0`: the same 113 and 160 with the box up), not the help box. A frame's image-space draws, left 25 and right 47 in workshop mode, 19 against 34 to 46 without (wsb10, wsb11; `bLogImagespace` with `bTraceStages`; the interface calls weren't wrapped then, so they weren't counted). Between the world render and its image-space call the game's caller runs 2318317 (target releases), an import pair (2269152, 2269154), 2316602 and UI 2284756 (walks the menus); NGVR's left pass skips those. The HUD glass effect (67) is never on in either pass (wsb5's lists). wsb14 counted the two interface calls inside the pass (wrapped whenever `bLogImagespace` is on): the second draws in both eyes, the right about 20 more a frame in and out of workshop mode (8 against 27 before it, 84 against 107 with the box dismissed), so that count doesn't single out the haze either.
- Item 1, the workshop menu: worked by stick and bigger, see below.
- Item 5, the headset set down: done, see below.
- Item 33, night vision in the scope: done, see below. The left eye showing the Pip-Boy and hand in the scope is still open (read from the code: the wrist quad and the hands are drawn over the eyepiece's picture).
- Item 14b, the Cryolator's stream by the head: fixed, `[Hands] bPlaceFlames` (default 0, on in the user's INI 2026-11-10). Its stream is a flame projectile (Fallout4.esm's CryolatorStream, PROJ type 8), not a beam. `HookedFlameUpdate` hooks FlameProjectile::UpdateImpl (CommonLibF4's VTABLE::FlameProjectile, ID 407784, 0x14257d158, whose RTTI is .?AVFlameProjectile@@; slot 0xCF, 0x140e2fd30). The root, 'CryolatorProjectileSprayMedium01' under 'DynamicNode', follows the muzzle as the game's animation holds it (0.1 units off it), its y 13 degrees off that muzzle's. The first tries moved it onto the drawn muzzle without turning it (fl2, fl4, fl5) and the mist stayed ahead of the head. Now each update moves it by the gun's whole move, game muzzle to drawn muzzle, turn included, then turns its y onto the drawn muzzle's, the line the shots leave by (`bAimFromMuzzle`). The game doesn't set the root's local again, so moved twice it drifted 28, 52, 74 and more units (fl9): the game's own local is kept per root (`s_locals`) and used while the root holds what NGVR wrote, and a flame nearer the drawn muzzle than the game's (a new one, launched there) is left alone. Stills, the user's INI as base with fHeightOffset 0: fl14 (off) the mist above the gun by the view's centre, fl13 (on) the mist on the laser line ahead of the muzzle, both eyes; the log has it moved 24 to 26 units, 0.1 to 0.2 off the drawn muzzle, its y 0.0 degrees off. fl11, aimed 60 degrees left, moved 44 units with no drift. Culling the root by name (`[Debug] sCullNodes`, fl8) didn't hide the mist, but moving the root moves it. It acts on every flame projectile of the player's, so the Flamer and the Heavy Flamer too, which weren't run. Not seen in the headset yet.
- Item 24, the explosion's stereo: found and fixed, `[Stereo] bBorrowEdgeZone` (off in the repo, on in the user's INI since 2026-11-10). With the Fat Man fired ahead (`shots/work/exp.sh`, the user's INI) and borrowing on, the right eye's arm was cut away along the zone's steps and the explosion's glow showed in its place: against ex13, borrowing off, ex12 had 127 sample points bright where ex13 has the dark arm, and ex10 against ex11 had 113, all in one box (`shots/work/armcut.py A B`: every 4th pixel of the 800-wide still, bright over 200 against dark under 40). Two runs without borrowing give 0 of that kind against each other. The cause, read from both eyes' stills (inferred): the left eye's arm leaves its view by its right edge part-way down, so below that row the left eye has no first person, the zone has no columns there, and the left eye's world behind the arm is borrowed over the right eye's own arm, which the right eye sees further right. The rule: from the first row where the left eye's first person touches its right edge, less the rows either side, every row down keeps the strip the right eye sees past that edge (`CSZone`, the zone's fourth constant). ex14 and ex16: 0 points. Its cost in this pose, the gun up by the face: the right eye borrowed 23.8% against 31.7% (ex16, ex15, `bDumpDepth`'s count). Not image-space and not NaNs: `[Debug] sPixelTrace` followed a black pixel by the arm through image-space (ex12, ex13, either way the same): the scene there is the dark sleeve, 0.004, the average luminance 2.2 from the explosion, so the tonemap writes 0. `[Debug] bLogNonFinite` found no infinite or not-a-number texels in either eye with borrowing (ex10) and 5 or 6 without (ex11). Not reproduced: the user's F10, the Pipe Grenade rifle's smoke missing from the borrowed pixels; at 19.3 s the Fat Man's smoke shows in both eyes, borrowed pixels included (ex14). The first reading of ex3 to ex6, the right eye's own pixels losing the glow, was wrong: those were the arm's pixels, and the arm wasn't drawn.
- Item 10, the console: done, see below.
- Item 26, the Fat Man's blast silent (the user, 2026-11-10: the plain Fat Man too; item 29, the Western revolver sounding distant, may share it): cause found, not NGVR's; parked on the user's Proton test. Tools: `[Debug] bLogListener` (BSXAudio2AudioListener::SetPosition, VTABLE 366547 slot 1) and `bLogExplosions` (Explosion::Update, VTABLE 1408942 slot 0xC7), both off; `shots/work/rec.sh` records the game's own sink input ("Fallout 4"; an early "Fallout4.exe" stream goes quiet) with `parecord --monitor-stream`; `snd.sh` fires a gun on the user's INI and records; `blast.py RUN` gives the recording's loudness by band with the shot and explosions marked. The listener sits at the camera, 120 units over the player's feet, facing the player's way; X3DAudio's copy is the same with y and z swapped. The explosions' sounds are FXExplosionCarNukeCOMPOUND (030E1F: bands A 0 to 3000, B 1800 to 5500, C 4000 to 11300 units by their SOPMs) and FXExplosionCarNuke2D (03243A, linear to 9000). Every handle reports playing (that means a voice exists, not that it's heard). Recorded:

  | Run | Blast distance | After the shot | In the recording |
  |---|---|---|---|
  | sfm3 | 181 | 0.08 s | heard, about 9 s of rumble |
  | sfm7 | 468 | 0.35 s | heard, -33 dB rumble for 6 s |
  | sfm8 | 653 | 0.27 s | heard, -43 dB |
  | sfm6, sfm9 | 1176 to 1413 | 0.5 to 1.2 s | nothing over the background |
  | sfm5 | 2192 | 1.2 s | void, the wrong stream recorded |
  | sfm4 | 3334 | 1.8 s | nothing |

  Distance and time since the shot go together in all of these, so a duck after the player's own shot (the game's sidechain and "nearby" settings) isn't ruled out. sfm9: `Game.bUntieSpeedFromFPS=0` and `bPhysicsStepPerFrame=0` the same. `player.placeatme <expl> 1 <distance> 0` put the blast by the world's origin (plc1), so it's no test. Placed blasts, no shot (`shots/work/plc.sh`: `250FE.placeatme 1A7FF2`, the Sanctuary workbench, 1306 units off; then `player.placeatme 1A7FF2`, 120): plc2 to plc4 all give the far one a 2 to 8 dB rise under 150 Hz and nothing above, the near one 20 to 25 dB in every band, so it isn't a duck after the shot. `bLogListener` also hooks the game's `X3DAudioCalculate` import (X3DAudio1_7.dll, Wine's under Proton) and logs what goes in and comes out; with `bLogExplosions` it logs every emitter as far off as a blast for 2 s after it. plc4: the far blast's emitters are band A (scaler 3000, the SOPM's curve, matrix sum 0.908, LPF direct 0.891, reverb 0.565) and a 2000-unit layer (0.125); the near one's band A gets 1.000 and LPF 0.990, plus four or more 700-unit emitters (debris, 0.85 to 0.92) that the far one lacks. So X3DAudio gives band A under 1 dB less at 1306 than at 120, and its LPF is the default curve's, no occlusion fed in; the 20 dB is lost somewhere it doesn't see (the game's per-voice volume, its occlusion, or FAudio's mixing), or the near blast's loudness is the debris layers'. plc5, `Stereo.bStereo=0 Hands.bEnabled=0`: the same.

  **Cause, 2026-11-10: every sound the game hands XAudio2 as xWMA is silent under this Proton (Experimental 11.0-20261027b); only those handed PCM are heard. Not NGVR's: `[General] bHarnessOnly=1` (only the test harness, the game flat and as it ships) gives the same (plc12).** The Fat Man's layers (FXExplosionCarNukeCOMPOUND's DistA/B/C and FXExplosionCarNuke2D) are all .xwm in `Fallout4 - Sounds.ba2` (6922 of its 8869 files are .xwm) and reach the voice as xWMA (`SubmitSourceBuffer` with an XAUDIO2_BUFFER_WMA). The near blast is heard only through other layers within 700 units that reach their voices as PCM (1.1 to 1.4 MB, nonzero). Past 700 units the game mutes those (+0xB8, 10000 millibels past a sound's reach), which leaves only the xWMA layers, so a far blast is exact digital silence. The game's own calls are right throughout: X3DAudio gives band A 0.91 at 1306 units, the voice gets volume 0.42 near and far, a sane matrix and low-pass, and starts. All in DebugRange (the user's idea: open floor, no ambience, so silence is exact zeros), `shots/work/plc.sh` with `sTimedCommands` putting the player 1300 units from the T-pose marker 9BDC8, a blast there at 12 s and one at the player at 24 s:

  | Run | What was changed | Far blast (1306) | Near blast (120) |
  |---|---|---|---|
  | plc6, plc7, plc10, plc13 | nothing (voice logging on) | exact zero | loud, -35 dB |
  | plc8 | the player moved next to the far blast 2 s after it | zero until the move, then loud at once and ending 2 s early | loud |
  | plc9 | `iSoundTest=1`, the game's output low-pass dropped | exact zero | loud |
  | plc12 | `bHarnessOnly=1`, NGVR otherwise out, the game flat | exact zero | loud |
  | plc14 | `iSoundTest=2`, every voice fed PCM muted | exact zero | exact zero: its xWMA voices, at volume 0.42 and matrix 1.0, give nothing |

  plc8's sudden sound is the 700-unit PCM layers coming back within reach, not the xWMA ones. No game setting makes the game decode .xwm itself (the [Audio] cache and streaming settings are about file data), and decoding xWMA in NGVR is out. Proton Experimental ships `libgstlibav.so`, `wmadmod.dll` and `winegstreamer.dll`, so it should decode; the next checks are the user's: one session on another Proton (10.0, 11.0 and Hotfix are installed) to see whether far blasts and the revolver's body come back, and a `DEBUG=1` launch (PROTON_LOG) for winegstreamer's WMA errors. Not tried here: changing the prefix's Proton is the user's call. Items 29 (the Western revolver distant) and 15 (the Scattered Institute laser) likely share it (inferred: close layers as xWMA, unrun). Tools: `bLogListener` with `bLogExplosions` logs each blast sound's attenuation update (BSXAudio2GameSound slot 0x0C, 0x14164e490) and what the game puts on its voice; Wine's XAudio2SourceVoice_Vtbl for version 7 gives the slots (10 output filter, 12 volume, 16 matrix, 19 Start, 21 SubmitSourceBuffer, 26 frequency ratio), and the game's own calls match 10, 12 and 16. GetState (25) read 0 samples played for voices heard playing, so it isn't used.
- Items 8 and 11, the loot list flashing: done, see below.
- Item 16, the minigun: the animation's left hand is on the top carry handle, 37.6 units up, refused by `fTwoHandAnimationGripMostUnits` (mgh2); faked poses can't show the user's hold (mgh3).

### The workshop menu by stick, and bigger (`[Workshop] bStickBrowses`, off)

Play-test item 1: the workshop's menus couldn't be worked, and its parts were too small to read. The game works its menu on a pad's d-pad (its help box: left and right along the row, up to go into what's picked), and the user's `[Input]` maps no d-pad. With `bStickBrowses=1`, in workshop mode the turning stick is the d-pad, held while it is so the game repeats, and it doesn't turn, jump or sneak. The grip of the stick's hand gives its x back to `bStickRotates`, which otherwise takes it whenever a row item's preview is held (`workshop::SetBrowseGripHeld`). `wsq.sh` runs: the help box dismissed by A at 9 and 10 s, then the stick right at 12 and 13, up at 14.5, right at 16.

| Run | Setting | The menu at 17 s | Heading | Source |
|---|---|---|---|---|
| wsr1 | 1 | STRUCTURES > BARN > WALLS; the game's row 1 to 2 at the up | 45 throughout | measured |
| wsr2 | 0 | STRUCTURES > WOOD | 45, 135, 180: snap turns; the flick up jumped | measured |
| wsr3 | 1, with `bStickRotates=1` as in the user's INI | STRUCTURES > BARN > WALLS | 45 throughout | measured |

wsr1 to wsr3 never held a preview ("placing nothing" at every level). wsr4 (both on) went one level further, up at 17.5 s, to "placing Wall" at row 3, then held the right grip with the stick right from 19 to 20 s, then the stick right alone at 21. Measured from the stills: at 18.5 s the red barn wall faces the eye; at 20.5 s it's turned round, its grey back and crossbars showing, and no d-pad press was logged; at 22.5 s, after "presses the d-pad right", a different wall piece, one with an opening. The heading stayed 45 throughout. The game's own log printed no new "placing" line for that step.

The size is the user's INI alone: its four `[HandHud.Workshop*]` sections, added at its end, put the item card and hints at 0.0005 m a unit and the row and stats bar at 0.0004 (49 and 50 cm across), against the code's 0.00025. wsz1 (those) against wsz3 (without), the user's INI with the left hand up: the path, the stats bar and the hints draw about 1.6 to 2 times as big; the stats bar runs past the view's left edge. wsz2 was meant as the control but `withini.sh` had just overwritten its base with the new INI. Not judged in a headset.

### FO4VR's workshop hands (`[Workshop] fRotateSpeed`, `bRotateFine`, `bStickPushPull`, `bTriggerAccepts`, `fSmoothSeconds`, all off)

From the review of FO4VR's workshop (`shots/work/workshop-fo4vr-review.md`, ranks 1 to 4), the user asking for coarse and fine turning chosen from the quick menu. All are NGVR's own code calling the flat game's functions; nothing of FO4VR's is used.

- **Turning speed.** With `fRotateSpeed` above 0, `Update` calls the game's rotate itself (Address Library 2195211, 0x1403a1f80) each frame at that many degrees a second, instead of the stick working the pad's triggers. The rotate takes `fItemRotationSpeed:Workshop` (5) degrees times an amount it caps at 1; cl 0 is the RTrigger branch (the `RTrigger` and `LTrigger` user-event strings at 0x143273ad0 and 0x143273aa0 are built from "RTrigger" and "LTrigger" at 0x1409a3a29 and 0x1409a3999). `bRotateFine` picks `fRotateFineSpeed`, and the quick menu's Workshop section has it as "Fine turning". The game's own adjust-mode factor is 0.5 (0x142929448).
- **Push and pull.** `bStickPushPull`: the stick's y, while it works what's held, calls the game's push and pull (2195139, 0x140396da0; the menu's ZoomIn and ZoomOut call it at 0x140b2c230) with a ContextData from the game's constructor and the hand's line. It moves the hold distance (4797254) by `fItemHoldDistantSpeed:Workshop` (10) times the amount, clamps it, and puts it back if 0x1403a3b60 refuses the spot. The longer axis wins, as FO4VR's stick does (0x140c0184f in 1.2.72).
- Each function's game setting is checked by name once at first use (the Setting's name 8 bytes past the value it reads): the log says "the game's rotate found (5 degrees a call), its push and pull found (10 units a call)".
- **The trigger as Accept.** `bTriggerAccepts`: the pointing hand's trigger (`sPointer`'s, or `sRightTrigger`'s with head) presses the pad's A in workshop mode. The trigger goes the pad's way there: `[Input] bSendActions` sends actions only in the gameplay context, and workshop mode's is 16.
- **Steadied pointing.** `fSmoothSeconds`: the hand's line averaged over that time, one sample per tracking frame (the frame's serial, so several ContextData callers in one frame agree), started again when the held point moves more than `fSmoothResetUnits` (6) in a frame (FO4VR's `bWorkshopPlacementPositionalAverage`, 10 frames, 6 units).
- **A change to `bStickBrowses`.** While the stick works what's held it presses no d-pad or flick, nor till it's back in the middle (`StepStickKept`). Before, the grip let go with the stick still over pressed the d-pad, and the grip with the stick up or down pressed the d-pad up or down.
- `[Workshop] fLogItemSeconds` (0.5): how often `bLog`'s line on the held item is written; 0 is every frame.

`wsq.sh` in Sanctuary, `CMDS="StartWorkshop; "`, `bStickBrowses` and `bStickRotates` on, a Wall held at 17.8 s (`shots/work/wsk.path`): the grip with the stick right 19.2 to 21.2 s, the stick up 21.5 to 22.5, the grip let go, the trigger tapped at 23.5. wsk1 never entered workshop mode (no `CMDS`).

| Run | Settings | 2 s of stick right | 1 s of stick up | Trigger tap | Source |
|---|---|---|---|---|---|
| wsk3 | all off | the game's 5 degrees a frame: facing jumps 175 degrees between 0.25 s samples | hold distance 369 stays 369; no d-pad press | turned the wall 65 degrees; nothing placed | measured |
| wsk2 | `fRotateSpeed=90`, `bStickPushPull=1`, `bTriggerAccepts=1` | -179.8 degrees in 2.00 s, facing 45 to 224.5 | 369 to 570 in 1.00 s; no d-pad press | "placed Wall" at the pushed spot | measured |
| wsk4 | `fRotateSpeed=90`, "Fine turning" chosen in the quick menu at 19.5 s (`bRotateFine` 0 to 1) | facing 45 to 15.1 in 2 s, 15 a second | | | measured |

wsk2's stills: the wall's wooden face at 18.5 s, its back and crossbars at 21.5, smaller and further at 22.5.

Smoothing, `sPointer=right`, `fLogItemSeconds=0` (every frame, about 7 ms), the right hand aimed 0.5 degrees left at 21 s and 5 degrees more at 23 (`shots/work/wsm.path`). The item's place, at the consumer:

| Run | `fSmoothSeconds` | Half a degree, 2.8 units | Five degrees, 27 units | Source |
|---|---|---|---|---|
| wsk6 | 0 | there in one frame | one frame | measured |
| wsk5 | 0.11 | eased over 0.116 s, about 16 frames | one frame: started again | measured |

Not tried in a headset. Not run: a push refused by the game (its revalidation), the trigger held into the game's move mode.

### More of FO4VR's workshop (`[Workshop] fSnapRadiusScale`, `fPickReach`, `bHaptics`, `bOffGripRaises`, `fMoveSpeed`, all off)

The review's ranks 5 to 8, and a speed for the game's own move mode.

- **Snap radius.** `fSnapRadiusScale`: the held item's `snapPointQueryRadius` (CommonLibF4's CurrentPlacementItemData +0x8C; the solver's only read, 0x14037f789, checked at first use) times the scale. The game sets it with each item, so a value NGVR didn't write is the game's. FO4VR's is 2.5. The Wall's is 48.
- **Pick reach.** `fPickReach`: workshop mode's per-frame pick (2194909) calls two casts, 2195314 and 2195312, each with its own function-local 600 (4797560 and 4797565; each read at +0xCF, checked at load). Each is written once its thread-safe static's guard (4797561, 4797566) is set: 0 before, -1 while being set, then a negative epoch, as MSVC counts from INT_MIN. A first try that waited for a positive guard never wrote (wsp1), and covering only 2195312 missed the one that runs (wsp3): only 4797560's guard was ever set.
- **Ticks.** `bHaptics`, `fHapticSeconds` 0.01, `fHapticStrength` 0.3, FO4VR's: a tick in the pointing hand when the pick's ref (the handle at 4797235, which 2194909 clears at 0x1403821c3) changes, which includes a new item from the menu; when the solver's snapped flag (0x1430f6ed0, set at 0x140380e75) rises; and on ItemPlacedEvent. At most one each 0.05 s. The placed sink is now always registered; it logs only with `bLog`.
- **The game's move mode.** Accept held past 0.25 s (the trigger with `bTriggerAccepts`) is the game's own: its left-stick handler (0x140b2deb0) pushes, pulls and moves sideways, or with LB held raises and lowers. Its flag is 4797137 (0x1430f6ede: set by 2195143, read by the solver and the spot's check). `bOffGripRaises`: the other hand's grip is LB then. NGVR's left stick isn't turned to the head in that mode. `fMoveSpeed`: the left stick goes to NGVR, which calls the game's push and pull and its two offset steps (2195140, 2195141, each checked to read `fItemHoldDistantSpeed` as push and pull does) at that many units a second. The game's own step is 10 units a frame, about 1000 a second here.

Runs, `wsq.sh` in Sanctuary as above:

| Run | Settings | What was done | Result | Source |
|---|---|---|---|---|
| wsn2 | `bOffGripRaises=0` | trigger held from 19 s, left stick up 1 s | 366 to 747 away, the game's own move mode, at the build area's edge | measured |
| wsn2 | | the left grip and the left stick up 1 s | height stays 49 | measured |
| wsn1 | `bOffGripRaises=1` | the same | height 49 to 935 in 0.9 s | measured |
| wsn3 | `bOffGripRaises=1`, `fMoveSpeed=200` | left stick up 1 s | 366 to 566 | measured |
| wsn3 | | the left grip and the left stick up 1 s | height 7829 to 8018 | measured |
| wss2 | `fSnapRadiusScale=1` (48) | a second wall swept in beside a placed one, the head 60 degrees right to 20 in 1-degree steps each 0.25 s | first snap at 46 degrees, held 275 units from where it snapped | measured |
| wss1 | `fSnapRadiusScale=2.5` (120) | the same | first snap at 57 degrees, 345 units off | measured |
| wsp2, wsp3 | `fPickReach` 0, and 1200 on 2195312 only | a wall placed 748 off, out of the menu, nothing held | pointing at nothing | measured |
| wsp4 | `fPickReach=1200` | the same | "pointing at Wall, 748 from the player"; the still has it outlined with Select, Store, Scrap | measured |
| wsn1, wss1, wsp4 | `bHaptics=1` | | ticks logged on the new wall, on placing, on the snap | measured (the fake headset's pulse does nothing) |

Not tried in a headset: how the ticks feel, and whether 200 a second suits the move mode.

### The game's clock while building (`[Workshop] fBuildTimescale`, off)

The review's rank 9, Place Everywhere VR's buildTimescale (0.01). The Calendar's TimeScale global (game time per real time, 20) is set while workshop mode is on, so the sun and the shadows hold still, and put back as the mode ends. Globals go into saves, so it's put back at F4SE's PreSaveGame and set again at PostSaveGame, and put back at PreLoadGame. A load also clears NGVR's workshop-mode flag: the game's mode-ended event comes only after PostLoadGame (wsc6). The mode's event comes on the main thread and Update on a job thread, so the setter is under a lock and checks the save flag inside it.

Runs, `wsq.sh` in Sanctuary; `sTimedCommands` for the saves, the load and StartWorkshop:

| Run | Setting | What was done | Result | Source |
|---|---|---|---|---|
| wsc3 | 0.01 | 20 s in workshop mode | 0.459100 days throughout; the timing line's game clock 0.0 s/s | measured |
| wsc4 | 0 | the same | 0.459166 to 0.463826 days in 20 s, 20.1 game seconds a second | measured |
| wsc5 | 0.01 | `save` before workshop mode | PreSaveGame and PostSaveGame; the clock not touched | measured |
| wsc5, wsc6 | 0.01 | `save` in workshop mode | the game made no save and sent no PreSaveGame | measured |
| wsc6 | 0.01 | `load` in workshop mode, the Creations box answered with A | "the game's clock back to 20 (a load)" at PreLoadGame; 20.1 game seconds a second after | measured |
| wsc10 | 0.01 | Leave workshop from the quick menu | "the game's clock back to 20 (workshop mode ended)" with the mode's end; 20.1 game seconds a second from 6 s after | measured |
| wsc8, wsc9 | 0.01 | the right B once, then twice | each stepped the workshop menu back; the mode didn't end | measured |
| wsc7 | 0.01, the user's INI | `wsk.path` | the clock held; turned -179.5 degrees in 1.99 s, 369 to 570 away, placed, as wsk8 | measured |

The first pair (wsc1, wsc2) left the game's workshop tutorial box open, which pauses the game; later runs answer it with A at 9 or 10 s. Not proven: a save in workshop mode, as the console's was refused. If the pause menu or an autosave makes one there, the PreSaveGame path puts the clock back for it.

### Nudge mode, its wheel and its axes (`[Workshop] bNudge`, off; 2026-11-11)

The user's ask: select a placed thing, and move or turn it by set steps from a PALM wheel, along X, Y and Z shown as an L of beams. How
it works, and every run, is in `docs/BASE-BUILDING.md` ("Nudge mode's core", "The nudge wheel"). Points that weren't obvious:
- **Held isn't the status byte.** After a put-down it stays Valid while the item handle follows whatever's pointed at; nudge1 froze
  Codsworth. Held is the status not NoEditItem and `CurrentPlacementItemData` set for that same item.
- **A selected thing and a new one differ by its workshop link.** The game links what it places to the workshop by
  WorkshopItemKeyword (00054BA6); the build menu's preview isn't linked. Without that check (nudge3) the wheel opened over the build
  menu and took the trigger meant for building.
- **The game's rotate keeps its last step** (0x1430f6f00), and the held facing carries it. So yaw is written to the turn (4797155)
  directly: three 5-degree calls turned the wall 20 degrees.
- **The game's Accept places on A's release.** The wheel's Place closes the wheel, then presses A for 0.12 s once every button is let go.
- **The axes need an angular width.** 4 mm at 5 m is under a pixel; `fNudgeAxisWidthDegrees` (0.3) sizes them by distance.
- **Open, with `bNudgeNew=1` only:** the new copy after a build kept status 13 (the pause between placings) with the wheel open, though
  its timer (0x1430f6f04) had run out (nudge5). So its Place failed (UIWorkshopModeItemPutDownFail). Without the wheel, nudge2's copy
  went to Valid in 0.1 s. Not read further; the default, `bNudgeNew=0`, never nudges a new copy.

**Nudge buttons on the middle ring (`[Workshop] sNudgeRingButtons`, "frame", 2026-11-18).** The user's play test of 2026-11-17: "nudge
mode framing should be on the middle wheel, not at page 3". Each name listed (from `sNudgeButtons`) becomes a button among the
sections, after Nudge: a section with `Quick::Section::button`, whose one item is the nudge button, drawn with what it does now under
its name, and a click does it there; the section shown stays. Nudge's own pages leave it out. Empty = all on Nudge's pages, as before.
`nrt1` (frame, with `bTwoModes=0`, as `nrs` met two modes and never opened the build menu): the middle ring Workshop, Nudge, Frame;
two clicks on Frame stepped it World to Player to Object, the move buttons' labels with it ("10 World" to "10 Player" to "10
Object"; "quick: chose 'Frame' ... in Nudge.frame"). `nrt0` (empty): Workshop and Nudge only.

Not tried in a headset: where the wheel opens (ahead of `[Quick] sOpen`'s hand), and whether 0.5 m axes read well.

### The off-hand palette (`[Workshop] bPalette`, off; 2026-11-11)

The same ask's other half: a column of the workshop's switches on the off hand (Place in red, Fine turning, Object snap, Nudge mode by
default, `sPaletteButtons`), poked with the other hand's drawn forefinger. `docs/BASE-BUILDING.md` ("The off-hand palette") has the runs.
Points that weren't obvious:
- **One ImGui context.** The menu's picture grew a 320-pixel strip to the right, and the palette draws there, in the wheel's frame or a
  frame of its own. A second context would have had to share the font atlas and swap ImGui's global current context. The palette isn't
  `menu::IsOpen()`, so the pad isn't blocked; it hides while the settings menu (the whole picture) or a game menu is up.
- **The workshop's first message box hides it** in harness runs: `StartWorkshop`'s MessageBoxMenu is a game menu (pal1). `pal.sh` presses
  A at 5 s.
- **The drawn forefinger's tip** comes from `PoseFingers` (`hands::FingerTipInHand`) and is turned into an offset in the poking
  controller's axes each frame. It was 4.7 cm below a guessed controller offset (pal3). `[Debug] sFakeInput`'s `RP<label>@depth` puts the
  fake controller's fingertip in front of a button.
- **A poke from behind presses nothing.** The hand jumping into place in the harness came through the palette from behind (pal3).

Not tried: the headset (the default mount on a real hand, how the poke feels), left-handed (the mount mirrored onto the right hand).

### The pointing grip works the moving stick (`[Workshop] bGripMoveStick`, off; 2026-11-11)

FO4VR's placing control: with something held to place, the pointing hand's grip held stops walking and gives the moving stick to it
(left and right turn it, up and down push it off and bring it near, through the same `SetStick` as `bStickRotates` and
`bStickPushPull`), and a trigger pull begun with it held is a 0.12 s tap of A, which places without starting the game's move mode.
`docs/BASE-BUILDING.md` has gms1 and its control gms0. Points that weren't obvious:
- **The trigger's latch** (`s_triggerTaps`, `Input.cpp`) is set at the pull's start and kept to its end, so letting the grip go mid-pull
  doesn't turn the tap into a hold. It's cleared outside workshop mode, or a pull let go out there would leave the next one dead (by
  reading: no run has left workshop mode and come back after a tap).
- **The stick stays kept** from walking till it's back near the middle, as the turning stick is kept from the d-pad.

### The 2026-11-11 evening play test's fixes (all off in the repo, on in the user's INI)

Each is a setting with the old behaviour as its default; the runs are in `shots/work`'s scripts named below.

| Setting | What it does | Runs |
|---|---|---|
| `[Melee] bBashSwings=0` | the game's bash (its Melee action, the grip by default) kept from it while a melee weapon or bare fists are out: with fists it's the game's punch | `fistb.sh`: fb1 one hit frame from the grip, fb0 none, fbr1 a rifle's bash untouched |
| `[Quick] fOpenHoldSeconds` | the quick menu's stick click has to be held that long, so a hard push on the turning stick doesn't open it | `qkh.sh`: qkh4 (0.4) a 0.2 s click nothing, 0.7 s holds open and close; qkh0 each toggles |
| `[UI] bPanelOnlyForInput` | a menu not in `sWorldMenus` brings up the dark panel only if its flags take input (pause, cursor, menu context, modal, and since mfr8 the update's cursor) or it brings an input context of its own | `lvq.sh`: lvq1 PromptMenu (0x8cc840) left on the overlay; lvq0 the panel |
| `[Prompts] sHiddenHints` | hints hidden by menu and path: the Pip-Boy's header LT and RT | `pbhs.sh`: pbh2 RT gone, pbh3 RT shown |
| `[Grab] sPullFrom`, `fPullRadiusUnits`, `fPullLeewaySeconds` | the pull's line out of the palm; anything within the radius of it as well as the cone, the nearest the line winning; what was pointed at kept a moment (HIGGS's far grab, an idea) | `gpl.sh`, `gplee.sh`: gpo1/gpo2, gpo3/gpo4, gpo5/gpo6 |
| `[Laser] bHandStickSteps` | in a menu that takes input, the laser hand's stick is the pad's left stick (or the arrows), the other the right stick (or the wheel); no snap or smooth turn meanwhile | `lsh.sh` lsh1/lsh0, `snp.sh` snp1/snp0 |
| `[Laser] sMouseMenus` with `Menu.path` | the mouse mode only while that element shows; `*` is any child | `pdrag2.sh`: pdg3 the map dragged, pdg4 a marker dropped instead |

Points that weren't obvious:
- **Every panel in the user's 18:50 session was for a menu that takes input** (ContainerMenu, ExamineMenu, MessageBoxMenu,
  PipboyMenu, PauseMenu, Console), so `bPanelOnlyForInput` doesn't stop those; it stops the kind that needed a hand-made
  `sWorldMenus` entry, as PromptMenu did. `fMenuBackdrop=0` is what takes the dark away from the rest. ExamineMenu was wrongly in that
  list until 2026-11-12: its flags (0x80ca540) had none of the four, and the benches' menu stayed on the overlay (mfr6; fixed in
  4492290, "The frame round other menus" above).
- **The map is dragged only on a PC's platform.** With `bPadAndLaser` the pad stays connected, the map's drag does nothing and the
  release places a custom marker (pdg0, pdg4). The map page has no name of its own: it's `Menu_mc.instance105`, a `Pipboy_MapPage`
  (pdg2's `sDumpMenus=PipboyMenu`), hence the `*` step. On the map page the pad reads as unplugged, so the triggers don't change
  tabs there; the laser clicks them.
- **The snap turn has no menu guard of its own** (snp0: 45 degrees a push with the Pip-Boy open). Only `bHandStickSteps` stops it.
- **The palm's line turns with the hand's roll:** at the fake controller's pitch 0, roll +90 points it up and -90 down (gpo5).
- **The punches on the user's own controls** (`fistu2.sh`, their INI with only `bBashSwings` set): fv0 (0) the grip drew the
  fists, then "the bash is kept from the game"; the right trigger never reached the game and no press made a hit frame. fv1 (1) never
  drew the fists from three grip presses that did reach the game: the setting can't be why, as it acts only once fists are out
  (`Input.cpp`'s noBash), so it's a draw that sometimes doesn't take.
- **Item 43 (the stick doesn't push or pull what's held) didn't happen here:** on the user's settings with the right grip held, the
  right stick (gmr1) and the left (gmr2) each pushed a new Wall from 369 to 669 units in 1.5 s and pulled it to 470 in 1 s
  (`batch-ws.sh`). Their 18:50 log has no workshop lines (`[Workshop] bLog=0`), and the 17:59 one is gone.

### The Experimental MIRV's pack of nukes in the hand (`[Reload] sAmmoModelWeapons`' `gun` flag)

Play-test item M: the Fat Man with the Experimental MIRV loads a mini nuke by hand, not the MIRV's pack. The round in the hand on a
`sAmmoModelWeapons` gun was its ammo's model, and the MIRV's ammo is the mini nuke. The gun's own `WeaponMagazineChild2` has the pack:
`bDumpFirstPersonTree` with the barrel attached (`mirv.sh`, mv1) has `CNuke` with `CNuke:0`, `:1` and `:2` there; without it (mv0),
`CNuke` with `FatManProjectile:1`. An entry's `gun` flag (`plugin|id:gate:gun`, with `all` too in any order) makes the round in the
hand a copy of the gate node as the gun has it, renamed and hung on the gun's root as the ammo's model was (`ReloadLogic.h`'s
`AmmoModelOf`, tested).

| Run | Entry | What was logged (measured) |
|---|---|---|
| mvn2 | `0bd56f:WeaponMagazineChild2` | "its round is the ammo's model 'meshes\Ammo\FatMan\AmmoFatMan.nif'", taken and held at the hand |
| mvg3 | `0bd56f:WeaponMagazineChild2:gun` | "its round is a copy of 'WeaponMagazineChild2' as the gun has it, 3 shapes", taken and held at the hand |
| mvn5 | `0bd56f:WeaponMagazineChild2`, `mirvhand4.sh` | still at 27.5 s: the mini nuke in the left hand |
| mvg5 | the same with `:gun` | the hand empty: the copy's shapes 9 to 39 units off its origin along the gun, held by the origin |
| mvg6 | mvg5's, the shapes moved to their middle (b8d3b21) | "the copy's shapes span (-6.6 9.2 -7.1) to (6.6 38.9 5.9) of its origin: moved to their middle"; the pack in the hand where mvn5 has the nuke |
| mvp1 | the plain Fat Man, no MIRV, with `:gun` (`mirvplain.sh`) | "a copy of 'WeaponMagazineChild2' as the gun has it, 1 shapes": its own mini nuke in the hand, turned as it sits on the gun, so side-on and nearer the eye than mvn5's |

The user's INI has `:gun` on the Fat Man's entry (2026-11-11), which covers the plain Fat Man too (mvp1).

`mirvhand.sh`'s first path (fm11's) fired at 18 s, before the gun was drawn (mh0: the count stayed 1); `mirvhand2.sh` (fm13's)
and later fire at 22. mvg2 never drew the gun at all, as fv1 didn't draw the fists: a draw that sometimes doesn't take.

### No camera shake (`[Camera] bNoCameraShake`, off in the repo, on in the user's INI; `Shake.cpp`, b0ecd52)

The user, 2026-11-19: "removing ALL camera shake effects as a comfort option. i.e. when Swan rises out of the pond". In 1.11.240 a shake is two globals, its strength (ID 4800904, 0x14326d360) and seconds left (4800905, 0x14326d364). ShakeCamera (2214730, 0x140827370) sets them from a strength, a place and a time; Papyrus's `Game.ShakeCamera` (2252468) and three of the game's own callers (2205042, 2235325, 2236681) use it, and a save's load and a camera reset set them directly (2214734). Each camera state's update calls 2248391 (0x141028c30), which at +0x4D calls the shake (2214731, 0x1408274e0): it plays `Actors\Character\CameraShake.nif`'s controller for the frame and returns how much of the turn to use. With the strength at zero the shake clears both globals and returns 0, so the camera isn't turned. The hook zeroes the strength before that call. `[Camera] bLogShake` (dev) logs each shake started; it's on in the user's INI for the play test. A shake that doesn't go through these globals (an explosion's own, if it has one) isn't covered: not yet tested with a real explosion.

The "very slight camera movement that comes with unholstering a gun" isn't reproduced: drawing the 10mm in the harness starts no shake and moves no still (gdr0, gdr2). Play-test item 68 asks for an F10.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `shk1` | no shake | the head still, left stills every 0.2 s from 12 s | largest step 0.04 px | measured |
| `shk3` | off | `cgf "Game.ShakeCamera" 14 1.0 4.0` at 13 s | steps up to 12.2 px for 4 s; logged | measured |
| `shk2` | on | the same | no step above 0.05 px; logged "taken out" | measured |
| `gdr2` | off, `bLogShake=1` | the 10mm drawn at 13 s | no shake started, no step | measured |
| `exs2`, `exs3` | off, on | the Fat Man fired at the ground beside the player at Sanctuary (`tgm`) | the blast starts a shake through the same globals: "a shake of strength 0.850 for 1.25 s", with "taken out" when on; the stills are all fire, no measure | measured (the log), the picture not |
| `exs4`, `exs5` | off, on | the same, fired 90 degrees right of the view | the same log lines; in both the blast knocked the view down and the Fat Man filled it, so the stills can't show the shake | measured (the log), the picture not |

### The death and the weapons bench in first person (`[Camera] sFirstPersonStates`, empty in the repo)

Play-test item W: "Entering the weapons modification bench forces the camera into 3D and does an animation. Suppress this. Likewise
for death camera." Camera states listed there keep the view where the player stood as the state began, at the headset's height and
the heading of the last update, turned only by the head, and the player's third-person body is culled while they last. The place and
heading are taken once: followed, a death flung the view 286 units and turned it from 134 to 357 degrees in 2 s (dth3). The state
changes are logged ("camera: the game's camera state is now N (name)").

| Run | Settings | What happened (measured) |
|---|---|---|
| dth1 | repo | player.kill: state 2, VATS's kill camera on the body, close in third person |
| dth2 | `[Game] sGameSettings` with `bVATSPlayerDeath:VATS=0` | state 11 (bleedout): the body from 230 units, standing height |
| dth3 | dth2 and `sFirstPersonStates=bleedout`, followed | camera minus player (-1.5 -1.6) then (0 0); no body; the view slid with the body |
| dth4 | the same, fixed | held at (-80352 89600), heading 45, till the main menu; the body flung 830 units away, not seen |
| wbx1 | repo, `wbench.sh` | first person, 8 third person, 5 transition, 7 animated with ExamineMenu up; the camera 147 units off; the body walks and works at the bench |
| wbx2 | `sFirstPersonStates=thirdperson,transition,animated` | camera minus player (0 0 112) throughout; no body; ExamineMenu's panel as before |
| wbx3 | the same, fixed | held at (-80352 89600), heading 45: 18 units off while the bench moved the player, then 0.05 |

Not seen in either bench run: the weapon ExamineMenu inspects (wbx1 had none in view either). The bench was placed on the player
(placeatme), so they stand inside it.

The user, after this: W meant the camera and the animation, which `sFirstPersonStates` already keeps out (the user's INI has
`thirdperson,transition,animated`). The animation still plays, unseen; the menu is up 0.2 s after the activation. Leaving
(`wbench2.sh`, B at 20 s for ExamineConfirmMenu, then A at 21.5 s for its "Exit Workbench?"): in wbx4 B alone only opened the
confirm box; in wbx5 the camera went back to state 0 about 1.3 s after the menu shut, and the game had moved the player about 42
units, so the view steps those 42 units at that moment. No body is seen. `animated` holds every camera state 7, not only the
bench's.

### The weapons bench's weapon on the menu's panel (`[UI] sInspectLayerMenus`, empty in the repo)

Not asked for in W, found on the way: ExamineMenu's weapon was never on the panel. The game draws the inspected item into render
target 25 (`iInspectLayer`) with alpha 0, so it shows only on the flat present. The panel takes the menus' layer (render target 18)
at Present (`DrawPanel`), not the HUD layer's copy from `CarryUiLayers`. With a listed menu up, target 25 is blended over the menus'
layer just before the panel draws it, keyed on its colour (`blit::DrawKeyed`: alpha is the brightest channel, the shader's opts.y 3).
The user's INI has `sInspectLayerMenus=ExamineMenu` (2026-11-11, c3564de).

| Run | What was tried | Weapon on the panel (stills, measured) |
|---|---|---|
| wbw1 | target 25 as it is | no: its alpha is 0 |
| wbw2 | keyed onto the HUD layer's copy | no: the panel doesn't take that copy |
| wbw3 | keyed onto the menus' layer at Present | yes; "the inspected item from render target 25 over the menus' layer 18 for the panel" |

**A menu's own target** (`Menu:target`, 9318341). The user, 2026-11-13: in the base game's container menu the item's model is cut off. The container and barter draw their item into render target 45 (the eye's size under NGVR) and copy it into the menus' layer shaped for the window, so the panel showed it squashed and cut on the left. `sInspectLayerMenus` takes `Menu:target` now: a menu with its own target has that target over the menus' layer; a bare name uses `iInspectLayer`. In the user's INI since 2026-11-13: `ExamineMenu,ContainerMenu:45,BarterMenu:45`.

| Run | What | Result | Measured or inferred |
|---|---|---|---|
| `cmd6` | the user's INI, FallUI out, Sturges's container | the .38 box cut on the left and flat | measured |
| `cmd4` | `ContainerMenu:45` | the whole box, turning; after a head turn it stays on the panel, no copy fixed to the view | measured |
| `cmd0`, `cmd3` | `[Camera] fWorldScale` 0.86 and 1 | cut the same in both: world scale isn't the cause | measured |

### The marker you set on the map (`[QuestMarkers] bPlayerMarker`, off)

Play-test item 35. The HUD never floats the custom marker, so the hooked update never sees a type 3. Each frame `Update` (from
`Camera.cpp`'s AfterUpdate) reads `PlayerCharacter::playerMapMarker` (+0xBC4, a handle). The second source for 1.11.240 is the
Pip-Boy map's code at 0x140ad8674: it compares [player+0xBC4] with the invalid handle and hands the answer to "HasSetPlayerMarker"
(0x14253c630). 2225553 (0x140b57a30) resolves the same handle for the compass. The marker goes into the drawn list as type 3, only
when it's in the player's own worldspace, both cells outside. The map's z is 0, so it's drawn level, at the camera's height.
The user's INI has it on (0a2d503).

| Run | Setting | What happened (measured) |
|---|---|---|
| mkr2 | on, drawn at the map's z | "your map marker FF001011 at (-78760 66155 0) ... 353.6 m off"; 7896 units below the camera at that distance, 18 degrees down |
| mkr4 | on, drawn level | "drawn level, at the camera's height 7896" |
| mkr3 | off | no marker line, none drawn |

Not followed: a marker set while inside, or in another worldspace (not drawn, by the worldspace check).

### The workshop's placing laser (`[Workshop] bPointerBeam`, off)

Play-test item 41. In workshop mode a beam goes along the pointing hand's line (`sPointer`): out to what's held at the hold
distance, else to the first hit on the projectiles' layer (`rays::Cast`) within `fPointerBeamUnits`, with a dot at the end.
`fPointerBeamWidth`, `fPointerBeamDotDegrees` and `sPointerBeamColour` set its look; `NudgeAxes.cpp` draws it after the axes. With
`[Workshop] bLog`, its line each second. The user's INI has it on (7981e3e).

wbm1 (measured): "2000 units to its reach" with nothing in the way, "369 units to the hold distance" while placing, "125 units to
a hit on layer 1" with the line down at the ground; the stills show the orange beam each time.

### The hand kept on a hammer gun through its fire animation (`[Reload] bHammerHoldStill`, off)

Play-test item 27: with `bHammerThumbStill` on the thumb stayed still, "but the hand still moves up the handle then back down
again". The fire animation moves the Weapon node in the hand bone as it thumbs the hammer back. With the Pipe Revolver, from
(9.2 -1.6 -4.8) to (7.1 -2.3 -2.4) and back, 0.2 to 0.9 s after the shot (rvt1, `sLogNodes`). NGVR puts the hand from that hold
(`gunAt` × the hold's inverse), so the hand slid along the gun while the gun stayed at the controller. With the setting on, the
hold from before the shot is kept for `fHammerHoldStillSeconds` (1.2) after a hammer falls, and the Weapon node is written to it.
The gun stays at the controller and the hand on it; then the hold goes back over in `fGunHoldEaseSeconds` (`NearHold`'s keep,
tested). With `Reload.bLog`, for 2 s after each fall, the drawn gun hand against the drawn gun, after the update. `rv2.sh`, the user's
INI, a shot at 16 s:

| Run | Setting | Gun hand from its place on the gun at the shot | Source |
|---|---|---|---|
| rvt3 | 0 | 0.00 to 0.21 s; 2.67 at 0.43; 4.71 at 0.65; 0.02 at 0.86, then 0.00 | measured |
| rvt2 | 1 | 0.00 throughout; the kept state never ended (fixed in rvt4) | measured |
| rvt4 | 1 | 0.00 throughout; "going back over to the animation's" at 1.20 s, 0.00 apart | measured |

The stills agree, cropped at full size around the grip (flip00 at the shot, flip05 0.66 s after): in rvt3 the forearm has come up
over the back of the gun; rvt2's two crops match but for the hammer, down after the shot. Each run's revolver had different mods,
as `additem` rolls them. The user's INI has it on (63a704c).


### Push and pull with the line pointed down (`[Workshop] bPushAlongGround`, off)

Play-test item 43: with the grip held the stick turned what's held, but up and down didn't push or pull it. The game's push and
pull move the hold distance and put it back when the spot doesn't hold. With the line pointed down, the point the hold distance
along it is under the ground what's held stands on, wherever the stick takes it, so every step was put back. Fix: when a step's
refused with that point under what's held, the line handed to the game is lifted till it's 10 units over it (`WorkshopLogic.h`'s
`LiftToHold`, `LiftedLine`), and the game's next steps hold. The lift lasts while that one thing's held.

| Run | Hand | Push / pull (measured) |
|---|---|---|
| gmr1 | pitched up 10 degrees, right stick | 369 to 669 in 1.5 s, back to 469 in 1 s |
| gmr2 | the same, left stick | 369 to 669, back to 470 |
| gmr3 | 20 degrees down, the point 369 along it 38 under the Wall's base | 369 to 369 both ways; the turn did -90 degrees in 1 s |
| gmr5 | gmr3's, `bPushAlongGround=1` | the first refused step lifted the line 11.8 degrees; 369 to 661 in 1.5 s, back to 461 in 1 s; 16.4 degrees lifted in all; the turn -90.4 |

`batch-ws.sh`, `batch-ws2.sh`, `batch-ws5.sh` (gmr4 was refused: `base-user.ini` lacked the new key till `mkbase-user.py` ran again).

### Picking for the console with the laser (`[Laser] bConsolePick`, off)

Play-test item 4. With the console up, a trigger pull with the laser off the console's panel picks what the laser points at: the
laser's line into the world (`hands::WorldFromTrack`), a ray on the projectiles' layer 6 for `fConsolePickUnits`, the hit's reference
(`FindReferenceFor3D`), and `prid` on it from the game's task queue. The user's INI has it on (2026-11-11, 50122d3).

| Run | Aim | What happened (measured) |
|---|---|---|
| cpk1 | `conpick.sh`: 35 left, 40 right, 60 down | the first two pulls met the console's panel (it spans about 33 degrees left to 29 right); the third the ground, "no reference" |
| cpk2 | `conpick2.sh`: 50 left, 50 right, 60 down | 'skeleton.nif' on layer 8, reference 0001CA7D (Codsworth); terrain twice, no reference |
| cpk3, cpk4 | `conpick3.sh`, head 50 left, on and off | the pick as cpk2; the still shows Codsworth the same size in both, so a still can't prove it (the panel draws no console text either) |
| cpk5 | `conpick4.sh` 1, `bLogConsole=1` | "console: prid 0001CA7D"; bare getscale 1.00, setscale 3, getscale 3.00, getpos z 7818.92 |
| cpk6 | `conpick4.sh` 0 | no pick, no prid; the same bare commands got no answer |

In Sanctuary after `coc SanctuaryExt` the player faces heading 45, so "50 left" is along (-0.09 0.99): the logged lines match the aim.

### A held thing moves with the player's own step (`[Grab] bLeadWithPlayer`, off)

Play-test item 15, keep-up at a run: "It sort of jerkily keeps catching up." `Drive` gives the held body the velocity that takes it
to where the hand is before the physics step, and the player moves in that step, so the body ends each step one step of the run
behind. With `bKeepUpWithPlayer` the catching up is capped at the top speed beside the player, which `fLightKg` cuts for a heavy
thing. A long frame is a long step, so the body falls further behind and closes over the next frame or two. The user plays at
72 Hz and misses frames (14.6 ms median in `user-play-1.log`); the fake headset runs uncapped at about 160 fps, so a still's long
frame stands in for a missed one. With the setting on, the player's own velocity, averaged over `fLeadSpeedSeconds` (0.1 s, so a
long frame's jump doesn't spike it), is added to the drive's, and only the speed toward the hand is capped (`LeadWith`, tested).
`[Grab] iLogEveryFrames` (30) sets how often `bLog`'s held-thing line comes, now with the player's speed, the speed given and the
frame's length; `grablag.py` in the scratchpad summarises it.

`ct.sh` on the user's INI, with `Grab.sPullFrom=pointer Grab.fPullRadiusUnits=0 Grab.iPullMode=1` so the fake hand's press pulls
(the user's flick pull and palm line don't reach the tray), the run from 17 s:

| Run | Setting | Held | Behind the hand at a run, median / 90th / most | Long frame | Most in the 7 frames from it | Source |
|---|---|---|---|---|---|---|
| ct27 | off | the 5 kg can (pulled by chance) | 2.23 / 2.53 / 4.45 | none | | measured |
| ct28 | off | a 30 kg tray | 1.87 / 2.12 / 3.75 | none | | measured |
| ct29 | off | a 30 kg tray, stills from 17.5 s | 1.89 / 2.15 / 12.85 | 42.9 ms | 12.85, then 1.59 | measured |
| ct30 | on | the same | 0.05 / 0.59 / 5.81 | 41.6 ms | 4.51, then 2.18, 0.08 | measured |

In ct29 the hand moved 9.8 units in the long frame and 12.7 in the next, the body 2.0 and 9.9. In ct30, at the frame after, the
body moved 11.0 of the hand's 12.5. The rest is the long frame's step reaching the hand's place over two frames, 22.9 units, more
than the run's 15 in that time. For about 0.1 s after, while the jump is in the average, the body is up to 1.1 units off, the
first frames moving further than the hand (ahead, inferred).

The can on the tray (`bCarryContents`, the user's): the can lifted 400 units at 6.9 s so the press takes the tray, then set on it at
13 s (`ngvr.ontop`); the run 17 to 19 s, a snap turn at 24 s.

| Run | Setting | Tray behind at a run, median / most | The can at the end | Source |
|---|---|---|---|---|
| ct32 | on | 0.04 / 1.50 | on the tray: 116 units above the player's feet, 32 from them | measured |
| ct33 | off | 2.00 / 2.96 | on the ground, 88 units from the player; it came off in the run | measured |

One run each, and physics varies run to run: ct20 and ct24 kept the can with the setting off on the repo's INI. The user's INI has
it on (0d672d0). Untested: the headset's real 72 Hz frames.

### A swung weapon comes back from a wall (`[Physics] bMeleeStopsAtWalls`, off; play-test item 10b)

Play-test item 10b, collisions: weapons pass through walls and push props. Guns already come back from walls (`bGunStopsAtWalls`).
With this setting a melee weapon in the hand does the same: the line from the hand to the weapon's far end is cast as a gun's is,
the hand and weapon put back by the push out, two hands as `bTwoHandMelee` holds them, and the weapon's body in the physics world
moved with it. With `bLog`, "hands: the swung weapon's back N units from what's in the way".

`tools/t/wl.sh` with `GUN=E7AB9 HAND=RA0,-40,.25,-.3,-.35`, walking into a wall in Diamond City:

| Run | Setting | Lines in the log | Most back | Source |
|---|---|---|---|---|
| wlm1 | on | 16, from 3.1 units, over 0.11 s | 40.6 units | measured |
| wlm2 | off | none | | measured |

On in the user's INI (e7e8fe0).

Guns pushing props wasn't reproduced. `shots/work/wgun.sh` sweeps the drawn hunting rifle across a can on the street, 7 units a
step every 0.25 s, on the user's INI with `Camera.fHeightOffset=0` (the user's 0.85 put the gun 51 units above the can):

| Run | Weapon shape | The can moved | Source |
|---|---|---|---|
| wgn5 | the parts' hulls (`bWeaponShape`, the user's) | 52.7 units | measured |
| wgn6 | the capsule | 66.3 units | measured |

To check the body is where the gun is drawn, `bLog`'s weapon frame line now has where the weapon's node is drawn (fc6e494):

| Run | Height offset | The body's frame against the drawn node | Source |
|---|---|---|---|
| wgn8 | 0 | 0.0 units apart | measured |
| wgn9 | 0.85, the user's | 0.0 units apart | measured |

So a gun pushes a light loose thing here. What the user pushed when it didn't move, and with which gun, would show what's
different: a heavy thing, a thing the game keeps still until hit, or a gun the parts' shape misses.

### The arms and weapon drawn with the world's depth (`[Stereo] bFirstPersonInWorld`, `fBorrowNearMetres`; off; play-test items 9 and 10)

The user: the hands "always render 'in front'"; melee weapons and guns "render 'in front' of physics objects". Flat Fallout 4 draws the
first person over everything so a gun never goes into a wall. `DrawWorld::Begin` (2318286, 0x1421f0ac0) shares out the depth range by a
flag (2712889). Clear, the first-person pass gets 0 to 0.01 and the world 0.01 to 1. Set, both get 0 to 1, and the render (0x1421f3271)
gives the first-person camera the world camera's frustum, near plane included. The constants were read from the exe: 0.01 at 4585284 and 1.0
at 4585305; the first person's lower end (2712858) is zeroed memory, the world's upper end (4784623) 1.0. `Main::OnIdle` (2228974) sets the
flag every frame by calling 2318348 at +0x448 with a value it reads from the player's behaviour graph (variable 0x11; the game's static
list of graph variable names has `bRenderFirstPersonInWorld`, so that's its name, inferred). The hook checks the call and the setter's bytes
and passes 1 when the setting is on. The log line "stereo: the game's first person in world" gives what Begin made of it:

| Run | Setting | First person | World | The game's own value | Source |
|---|---|---|---|---|---|
| fpw0, fpw3, fpw5 | off | 0.0000 to 0.0100 | 0.0100 to 1.0000 | 0 | measured |
| fpw1, fpw2, fpw4 | on | 0.0000 to 1.0000 | 0.0000 to 1.0000 | 0 | measured |

`tools/t/wl.sh` walks the hunting rifle into a wall in Diamond City, on the repo's INI with `Physics.bEnabled=0 Physics.bGunStopsAtWalls=0`
so nothing pushes it back:

| Run | Setting | At the wall, both eyes | Source |
|---|---|---|---|
| fiw1 | on | the barrel and receiver hidden in the wall, cut at its face | measured |
| fiw0 | off | the whole rifle and its scope drawn over the wall | measured |
| fim1 | on, the melee weapon E7AB9, `HAND=RA0,-40,.25,-.3,-.35` | its head hidden in the wall, the handle by the hand shown | measured |
| fim0 | off, the same | its head drawn over the wall | measured |

fim0's last still, 20 s, after the walk, looks at the player's own head and collar from inside the body, in both eyes; fim1's
shows the wall. Seen once, with the setting off, not looked into.

fiw1 had no scope: fiw4 and fiw5, on, log `CombatRifleSightsIron` on `P-Scope`, `additem`'s random mods. `shots/work/fpw.sh` lowers the
hand into the street with the head looking down; the hand never came into view (the RA place is in the head's axes), but its stills show the
left forearm and Pip-Boy against the body the same either way.

Borrowing (`bBorrowRightEye`) found the left eye's first person by its depth under 0.01. With the setting on that's empty, so the hands
and weapon were borrowed from the left eye like the world. On the user's INI (borrowing, `bBorrowEdgeZone`, DLSS), `Debug.bBorrowShowMask`:

| Run | Setting | What | Result | Source |
|---|---|---|---|---|
| fib2 | on, as first built | the rifle in the open | rifle and hand borrowed; 87.7% of the right eye tinted | measured |
| exf1 | on, as first built | `shots/work/exp.sh`, the Fat Man's explosion | in the right eye its light over the launcher's lower edge and a bright rim on its left edge, dark with borrowing off (exf2) | measured |
| fib3 | on, `fBorrowNearMetres` 1.5 | the rifle in the open | rifle, hand and the ground near them drawn by the right eye; 67.8% tinted | measured |
| fib3 | the same | at the wall | nothing borrowed: the wall is within 1.5 m | measured |
| exf3 | on, `fBorrowNearMetres` 1.5 | the explosion | the right eye's launcher, hand and arm as the left eye's, by eye from a crop | inferred |

So now, with the setting on, whatever the left eye sees nearer than `fBorrowNearMetres` counts as the first person, the hands, the weapon
and a wall close by alike. `armcut.py` counts for exf3 against exf2 (4, 131 and 80 at frames 2 to 4, against exf1's 292, 220 and 134) mostly
measure the explosion: exf3's was brighter in both eyes. The right eye's world took 1.9 to 2.4 ms in fib0, fib2 and fib3; the fake headset is
held up elsewhere, so what drawing more per eye costs isn't measured. At the wall nothing was borrowed, so indoors, with walls within
1.5 m across most rows, the right eye draws nearly everything and borrowing saves little (inferred from fib3's 0%). A smaller
`fBorrowNearMetres`, about 1.1, still takes in a hand at 0.45 m with a 70-unit barrel. To borrow near walls again, the first person would
have to be told apart some other way: a stencil bit in its pass, or the depth kept between the world's pass and the first person's and
compared after.

Where the two models meet, the first-person forearm and Pip-Boy against the body looking down (fpw2 on, fpw3 off, full-size crops), the
two look the same, no mesh showing through the other. NGVR's scope picture (`[Scope] bRender`) is the same with it on and off (fib2,
fib0). On in the user's INI since 2026-11-12, `fBorrowNearMetres` at its default.

Not tested: the headset; DLSS's look of the hands, which now get real
depth; the laser sight's depth test, which with the setting on reads every depth with the world's terms (`EyeDepth::firstInWorld`), a code
change only. What's nearer the eye than `[Camera] fNearUnits` (3 units, 4 cm) is cut, where the first person's own near plane was 1
unit: an eye pressed closer to a scope's eyepiece than that would now cut its rim (the eye relief is about 6 units), to look for in the
headset.

### Not fixed yet from the evening play test

- **1c, the blade cut off at the right eye's right edge: found and fixed, `[Stereo] bBorrowEdgeParts` (off in the repo, 2026-11-12).**
  Not a cull. My first reading of the 18:27 stills, a near blade's parallax, was wrong. The user: "At the very right hand side of the
  right eye, the blade was cut off." In `shots/f10/shot-20261111-182711-quest.png` the right eye's machete stops at a straight row about
  halfway up the eye; above that row, where the blade should be, the left eye's world shows (the house's wall and a tree), and a sliver of
  the blade shows again in the eye's outermost strip. That's borrowing. The right eye keeps for itself only a zone round the left eye's
  first person and, with `bBorrowEdgeZone`, the strip past the left eye's right edge in the rows below where the left eye's first person
  meets that edge. A blade held up and out to the right goes past the left eye's edge in rows above that, which the left eye's first
  person never reaches, so the left eye's world was borrowed over it. Only the outermost strip, which no left pixel reaches at any
  depth, kept the right eye's own. A hand held far enough right that the left eye doesn't see it at all loses the same way, which may
  be the "weapon culls when held at edge of view" of the play test (inferred).

  Reproduced on the fake headset, `edb1`: `shots/work/tc.sh` on the user's INI (`BASEINI=shots/work/base-user.ini`,
  `Camera.fHeightOffset=0`), the Machete (33FE0) equipped by `sLaterCommands`, and six poses of the right hand at the right of the view,
  one per still (`shots/work/edge-poses.txt`, the `INPUT`). Stills 1 and 3 lose the blade between the hilt and the tip, and part of the hand.

  The fix finds the right eye's own forearms, hands and what the hand holds where they're drawn, as balls, and puts them through the
  right eye's first-person camera (`KeepEyeCamera`, as the scope's picture does). The strip is kept in every row a ball reaches it
  (`BorrowLogic.h` `EdgeRows`, tested in `BorrowTests.cpp`). The balls: three per forearm (7 units), the wrist (8), and the thumb's end, the
  knuckles and the middle finger's end (6 each). What's held is the box round its meshes' points on the weapon node's frame, measured with
  the weapon's line (`hands::HeldBox`), cut into at most 12 balls about its width across (`BoxBalls`, tested); without points, its
  bound's one ball. Nothing nearer than the near plane is drawn, so a ball counts only from 1 unit out: an elbow beside the head adds
  nothing. Two things went wrong on the way. The first-person root reads as culled while the world's pass runs, since it's drawn in a
  pass of its own, so nothing was found until the test became the camera's state (`edb3`). Then, with one ball round the whole machete
  (28 units round a point 23 units ahead) and a ball over the eye's plane taken as anywhere, every row was kept every frame (`edb4`).

  Pixels of each still that differ by more than 40 of 255, left eye and right, at stills 0 to 5; and the right eye's borrowed share at
  12 s, the blade up through the right of the view (`Debug.bDumpDepth`):

  | Runs | Settings | Left eye, stills 0 to 5 | Right eye, stills 0 to 5 | Borrowed | Source |
  |---|---|---|---|---|---|
  | edb6 against edb1 | off, off (edb6 on the final build) | 2,320 to 2,541 | 2,178 to 2,426 | 58.4% | measured |
  | edb6 against edb5 | off, on | 2,694 to 2,784 | 2,553, 18,123, 2,954, 5,486, 107,728, 2,612 | 58.4% against 55.7% | measured |

  The two off runs differ by the dummies moving, about 2,500 a still. On, the right eye's stills 1, 3 and 4 change: the blade whole
  from hilt to tip in 1, the hand whole in 3, and in 4 the blade's broad face where edb1 had a sliver at the edge. Stills 0, 2 and 5,
  with the blade inside the left eye's view, don't. The rows kept (edb5's log): 987 to 1306 of 1307 for the hand alone at rest, 197 to
  1306 and the whole height with the blade raised. Its cost: 2.7 points of the right eye borrowed in that pose.

  A gun, the same six poses with the Hunting Rifle (4F46A, its default short barrel and stock), `edr1` on and `edr0` off: the box is
  5 by 36 by 12 units, from 3,697 points of 14 meshes, and the strip is kept from row 740 at 12 s, where the bare hand at rest had 987.
  Pixels differing by more than 40, stills 0 to 6: left eye 2,980 to 3,053, right eye 2,726 to 3,946 (2,471 to 3,704 of them from
  column 815), the dummies moving, so no still changed; the rifle stays low and in the left eye's view in these poses. Borrowed at 12 s:
  72.6% on against 76.9% off, so with a gun out the fix costs 4.3 points of the right eye for nothing in these poses (measured).

  Not checked: the headset, a two-handed hold (no fake left hand on the foregrip), a long rifle raised past the edge, the left hand's
  weapon. The box is measured on the bone `Weapon` and placed by the node `WEAPON`, taken to be one node since the game's strings ignore
  case; the stills agree.
- **S, shadows changing with the right hand's line.** Parked by the user, who'll mark the stills.
- **1a, stabbing.** Built 2026-11-12, `[Melee] bStab`: see "Stabbing" above.
- **10b, guns pushing props:** not reproduced (above); the melee half is `bMeleeStopsAtWalls`.
- **1b** wanted an answer only: the existing `[Hands] fMeleeGrip*` settings (not in the user's INI) and the adjust mode.
- **8:** no action.

### The 2026-11-12 play test (the user's 12:50 session; `shots/playtest-20261112-1250/NGVR.log`)

The user went through the 30-item list and pasted answers. The session's log was saved before the next start overwrote it; the stab
tests were in an earlier session whose log is gone (neither the 12:22 nor the 12:50 log has a "melee: a stab" or "blow" line, which is
written unconditionally).

- **Leaving power armor (item 21): the game keeps `PowerArmorHUDMenu` open after you get out.** In the 12:50 log it's on the stack
  from 12:50:55, when the player got in, to the end of the session, through the exit at 12:52:34 (camera 9, then 0 at 12:52:37) and a
  load. `HandHud.cpp` took that menu as "in power armor", so after leaving the armor the fusion core meter stayed on the wrist ("FC 0",
  F10 125757), `sPowerArmorShow`'s elements (HP, AP, ammo, the compass) were forced visible at every reading, and `OtherHud` held. The
  HP and AP pieces the user saw in workshop mode (item 29, F10 125657, 12:56:43 to 12:57:42) were that: the menu was still open
  (inferred). Now `panel::InPowerArmorNow` is the menu open and `RE::PowerArmor::PlayerInPowerArmor()`; the hand HUD uses it. Runs pac1
  and pac2 (`shots/work/pa.sh` on the user's INI): "hand HUD: out of power armor" at the exit while the menu was still on the stack, and
  the still during the exit (pac2 34 s) has no "FC" by the AP bar where the in-armor still at 26 s has "FC 0". The old build's control
  is the user's F10 125757.
- **The harness can't stand outside the armor.** Holding A (`R1`, the user's Activate) 1 or 2.5 s starts the exit 0.45 s in, and the
  game puts the player back in about 3 s later, whenever A was let go (pac1, pac2: one press and one release in the log). Probably the
  power armor exit conflict the user parked; not traced. The exit's furniture camera shows the player from behind in third person
  (pac2 still at 34 s), the "third-person camera to play the animation" the user reported.
- **Colours in power armor (item 21, `[UI] bPowerArmorColour`, off in the repo).** In the armor the game's HUD is amber (HP, AP, the
  compass; pac1 still at 24 s) but its pause menu stays green (pac1 26 s, pac3 34 s). So the frame round menus (`bMenuFrame`) keeps the
  HUD's colour, `panel::HudColour`. With the setting on, the quest markers' tint (`panel::HudShows`) and the projected Pip-Boy's outline
  and tint (`PipboyColour`) take `fPAEffectColor` while the player is in the armor, read on the UI thread once a frame. With the user's
  `bScreenEffects=0` the game's Pip-Boy screen is grey and NGVR tints it, so the amber Pip-Boy of pac2 is NGVR's: pac3, setting off,
  has it green. With the game's effect on (pac5, `Pipboy.bScreenEffects=1`, the setting off) the game's own Pip-Boy is amber in the
  armor, in NGVR's green outline: so the setting makes NGVR's tint and outline match the game. Pixels of the left eye's stills, amber (red over 200, green 150 to 235, blue under 150) and green (green over 190,
  red and blue under 140); the laser crosses the Pip-Boy, which is most of its green:

  | Run | `bPowerArmorColour` | Pip-Boy at 26 s, amber and green | Pause menu at 34 s, amber and green | Source |
  |---|---|---|---|---|
  | pac3 | 0 | 559, 3,679 | 4, 2,843 | measured |
  | pac4 | 1 | 2,611, 1,360 | 8, 2,844 | measured |
  | pac1 | 1, the first build (`HudColour` switched too) | | the frame amber round the green menu | measured, by eye |
- **The favourites grid (item 27, `[UI] sCloseMenus`, empty in the repo).** The user: the "quick select thing" that came up was the
  game's favourites grid, `FavoritesMenu`, not NGVR's quick menu. A listed menu is hidden through the UI message queue (kHide, the
  queue `ngvr.showmenu` uses) the first frame it's on the stack. pac1: `ngvr.showmenu FavoritesMenu` at 31 s, "'FavoritesMenu'
  opened: closed" 7 ms later, off the stack 0.22 s after. The `fOpenHoldSeconds` of 2026-11-11 went back to 0 in the user's INI. No log
  has `FavoritesMenu` open, so what opened it isn't measured. The likeliest: `[Input] bFlickScrollsLoot` presses the d-pad when a flick
  comes while the loot list shows, and the input thread learns that from a UI task a frame or more late; the list came and went within
  14 to 28 ms several times in the 12:50 log, and a d-pad press with no list up opens the grid in play.
- **Blocking (item 5, `[Melee] bBlocks`, on in the repo).** With fists or a melee weapon out the left trigger is the game's block
  (SecondaryAttack), which plays a sound and moves the view. `bBlocks=0` keeps it from the game in `AimBlock.cpp`, as `bBlockAim`
  keeps a gun's aim. FO4VR's handling isn't known: its exe's settings name no block control, it isn't installed, and a web search
  found nothing either way. The harness can't show a block: with the trigger passed to the game (blk7, the Knife) the game's own
  `wantBlocking` (ActorState 0C:04, now in the aim line) stayed 0 half a second into a 3 s hold, and `player.isblocking` said "doesn't
  want to block" in every run, on or off (blk4, blk5, blk7; the Switchblade, blk9, the same). So `bBlocks=0` is built and logged but
  not proven against a block.
  **Why (2026-11-16, `[Melee] bLogBlock`, dev).** The game's block is a one-shot of about 0.72 s, not a held state. The press
  performs ActionLeftAttack (00013004) through AttackBlockHandler's SecondaryAttack step (2234892, its press step 2234843 +0xAB), and
  the player's `Actor::GetBlocking` (its graph's IsBlocking) reads 1 from 0.25 to 0.51 s. Then the graph sends `blockEnd`,
  `blockStop`, `weaponDraw`, `attackStop` and `initiateStart` together at 0.72 s, `GetBlocking` reads 0 for the rest of the hold,
  and ActionLeftRelease at the button's release is refused. The same with the knife, the Machete, the baseball bat and bare fists
  (bks9 to bks12), with every subsystem but VR and Input off (bkb6, bkb7), and in the flat game, `bHarnessOnly=1`, with no input at
  all: `ngvr.act ActionLeftAttack` (bkf1, bkf2). `wantBlocking` is set only when ActionLeftAttack's event is `blockStart` and
  cleared by ActionLeftRelease's `blockStop` (`re/text.asm` 0x140cecc82 to 0x140cecd98), and the player's graph never sends
  `blockStart`. Held past `fInitialPowerAttackDelay:Controls` (0.3 s) the hold asks for ActionLeftPowerAttack, which is refused.
  `ngvr.act EditorID` (Debug.cpp) performs an action on the player and logs `GetBlocking` for 3 s.
- **Raise to block (`[Melee] bRaiseToBlock`, 84d9ebf; off in the repo, on in the user's INI).** A melee weapon held across in front of
  the face blocks for as long as it's held. ROCK, PAPER and FRIK have none (ROCK only keeps the trigger's block from the game). FO4VR's
  own (1.2.72, `re/text.asm` 0x140ef8685 to 0x140ef87b8): weapon type 6 or below, the weapon's yaw less the player's heading within
  `fBlockingWandYawMin/Max:VRInput` (-100, -40; mirrored by a left-handed flag) and its pitch within -15..15, and a hit doing damage
  clears it and starts `fBlockCooldown` (2 s). Its PlayerCharacter answers the virtual GetBlocking from that (slot 291); it tests no
  place. In flat FO4 GetBlocking isn't virtual, so `Block.cpp` replaces slot 0x11 (GetGraphVariableImpl bool) of the player's own
  vtable for its IAnimationGraphManagerHolder base (+0x48) and answers cache id 0xC (IsBlocking) true while raised; other actors keep
  theirs. The pose is the blade's line (WorldWeapon) against the head's heading, its middle in front of the eyes (BlockLogic.h, tests).
  The eyes are WorldHead plus ViewShift and DrawnShift: WorldHead is the game's camera root before the headset places it, which put the
  blade 28 cm above the eyes while the still had it below (bkg3, bkg6). With the answer true, the game's hit block step (2236862)
  makes a normal blow from inside `fCombatHitConeAngle` (35) blocked, HitData flag 1, and it did no damage at all; a blow from outside
  the cone and every power attack (HitData +AC 3) land (bkr9 to bkr13, `ngvr.blockfor`, the cone test logged). Measured with a raider
  and a bat, the knife across the face for 30 s: on 85.8 health lost, 4 blows blocked, the 2 that landed inside the cooldowns after
  power attacks (bkg7); off 151.8 (bkg8); on with the knife ahead, never raised, 184.8 (bkg9). Not done: no block animation or sound
  plays (the graph isn't told; the view doesn't move); fists don't block this way (no blade line); the stagger perks and
  `fBlockAmount*` apply as the game has them, untested beyond "no damage"; the player's own blow struck from the guard (the game
  counting the player as blocking while it lands) is untested. Checked beside it: left-handed with the mirrored pose
  raises and blocks (bkl1); a grenade equipped beside the knife doesn't stop it (bkn1); bullets don't reach the block step's cone test
  and every shot did damage with blocking forced (bkp1 against bkp2), so the guard isn't a shield against guns; walking 3 s covered
  1004 units with blocking forced and 1006 without (bkw3, bkw4). The guard breaks on an unblocked melee hit that does damage, from HitData's
  setup in Melee.cpp, not on any drop in health: `player.damageav health 5` twice left it raised (bkh2) and the raider's blows still
  broke it (bkh1). `ngvr.blockfor S`, `ngvr.hpwatch S` and `bLogBlock` (the pose twice
  a second) are the tools.
- **The weapons bench crash at 12:44.** `Fallout4.exe+217F315` in `DoBuildGeomArray::Recurse`, RDI the NiNode "WeaponMagazine" of
  the bench's own 3D ("Interface3D Root Offscreen", Inventory3DManager), after a laser click on "Automatic Institute Rifle". NGVR's
  reload code works on the held weapon's 3D only (`Hands.cpp`'s `held`, the first-person `Weapon` node's child), not the bench's
  clone. Evidence in `shots/crash-20261112-1244/`. Not reproduced: `shots/work/wbc.sh` (wbc1, the user's INI) carried only the
  Institute rifle (1633CC), stepped through 18 of a slot's mods with the bench's model rebuilt each time, on the panel with
  `sInspectLayerMenus`, and the only crash log was the quit's `GetMusicType`. The user's crash came after a laser drag on the bench's
  3D (12:44:12, (809 516) to (941 723)) and two clicks on the list 1 and 2.5 s before it, in `Inventory3DManager::ClearModel`, which
  runs when the item shown changes: with one gun carried that never happens. wbc3 (`shots/work/wbc2.sh`) carried two guns (1633CC and
  4822B) and stepped the list down and up between them from 14 to 30 s: no crash but the quit's. Not reproduced; the laser drag on the
  bench's 3D is the part not yet tried. Correction: 4822B is no gun on the bench's list. wbc4 (`shots/work/wbc4.sh`, the laser:
  a drag across the gun's 3D, then two clicks on the list, every 4 s from 14 to 38) shows one gun listed in every still, and
  wbc3's still the same, so neither switched the shown item. wbc4 ended with the quit's `GetMusicType` log only. Its clicks
  landed lower than aimed (v 0.87 and 0.835 for 0.707 and 0.67, with the head 10 degrees down). `shots/work/wbc5.sh` is aimed from
  those and carries 4822 (the 10mm, as the user's own loaded commands add). wbc5 (16:05) listed two guns, the 10mm Pistol and
  the Institute Pistol; the laser's drag across the 3D and its clicks on the list (v 0.693 and 0.650, where aimed) switched the
  shown gun to the Institute Pistol by 17 s, its 3D and mods with it, and back by 19 s (measured, stills). So `ClearModel` ran
  with the laser on the bench, and the only crash log was the quit's `GetMusicType`. The user's bench crash is still not
  reproduced.
- **The map (items 24 and 26).** Two faults, neither the mapping first suspected. From the user's 12:50 log: at 12:51:30, in the
  armor, NGVR sent the cursor to (1731 431) and the game's stayed at (715 540), the bottom right corner of the Pip-Boy's screen in the
  window (u 0.333, v 0.447 of 2144 by 1208), so the game keeps its cursor on the screen's rect; at 12:55:56, out of it, the cursor
  followed (533 519 against 534 518). The drags at 12:51:50 to 12:51:54, in the armor, all start near (400 340). The proof runs below
  are out of the armor unless marked.
  - *A marker never placed, "it only drags".* Read from `Pipboy_MapPage.swf` with `shots/work/s1112/abc.py` (a small AVM2 reader, gitignored):
    `MapHolder.onUpdate` marks a drag on any move of the movie's mouse between a press and its release, and `onMouseUpDetect`
    places a marker (`SetPlayerMarker`, no box when there's none yet) or fast travels only when there was no drag. The marker is
    Mouse1 or pad A (`PlaceMarkerButton`); XButton, the mouse mode's R and so the user's left A, toggles the world and local maps.
    NGVR handed the Pip-Boy's movie the laser's own point, while `fClickSlopPixels` held only the window's cursor still through a
    click, so a hand's tremor made every click a drag. `[Laser] bPipboyHeld` hands the movie the window cursor's point, smoothed
    and held. `shots/work/pmc.sh` clicks an empty part of the world map, `JIT=1` with a 0.2 degree wobble while pressed (about 2
    window pixels, inside the slop):

    | Run | Click | `bPipboyHeld` | Marker | Source |
    |---|---|---|---|---|
    | pmc0 | still | 0 | placed, under the laser | measured, stills |
    | pmcj0 | wobble | 0 | none | measured, stills |
    | pmcj1 | wobble | 1 | placed | measured, stills |
  - *The cursor "locked top left".* The green arrow is the game's `CursorMenu`, drawn with PipboyMenu's renderer into the Pip-Boy's
    texture at the game's window cursor taken as texture pixels, and that cursor is kept to the flat game's screen rect
    (`MenuCursor`'s constraints, 75..800 by 95..605 of 1304x736 here) in a 1752x1400 texture. pmk0: the cursor at (451 445) put the
    arrow's corner at (453 446); the tab click's (800 188) at (801 188). So it can only reach the top left 46% by 44%. Its movie puts the
    arrow at its own mouse (`CursorMenu.onMouseMovement`), but telling that movie the laser's point didn't move it (pmcc1: the arrow at
    the same pixel as pmc0's; the game's own call wins). `[Laser] bPipboyHideCursor` hides the arrow (the movie's root, on the UI
    thread) while the Pip-Boy is up in the mouse mode, and the laser shows where you point. With both settings on (5db8ccb), pmch1 has a marker
    and no green pixel in any still; pmch0, hiding off, the arrow at the same (162 151) of 700 as pmc0; pmkh1 dragged the local map as
    pmk0 did. Both are on in the user's INI. After review, the hiding is undone when the laser or the mouse mode goes, retried every
    quarter second till it takes: pmr2 closed the Pip-Boy at 15.2 s (the log: "not up, nothing to show", CursorMenu closes with it)
    and opened the perk chart at 17 s, and its arrow shows by the laser's end at 21 s (measured, still). That chart's CursorMenu
    is a new one, so the branch that shows a hidden arrow again hasn't run yet: it needs CursorMenu kept up while the mouse mode
    goes. A second marker click doesn't do it: pmr3's raised "Move your current marker or remove it?" at 16.6 s (measured, stills),
    but that box is the map movie's own, the mouse mode stayed, and no "shown again" line was logged. And `bPipboyHeld` takes the
    window cursor's point only on the screen: a press dragged off it goes on with the laser's own point, and off the panel the movie
    keeps the last one (it was handed the screen's corner with the button down). pmd1 and pmd0 (`shots/work/pmd.sh`) dragged the world
    map past the screen's right edge: the map moved alike in both, 150 of 700 pixels by 16.5 s and then still, with no jump at the
    release; it had reached its own limit before the laser left the screen, so the edge itself wasn't tested there. pml1 and pml0
    (`shots/work/pml.sh`) dragged the other way, off the screen's left edge, where the map had room: alike again, the map panning
    till the game's cursor stopped at the screen's edge (75), then still, and still after the release (measured, stills every 0.5 s).
  - *In the armor: fixed by `[Laser] bPipboyArmorLaserOnly` (7117b61, off in the repo, on in the user's INI).* The armor's flat
    Pip-Boy movie hears the game's own window cursor and click as well as NGVR's point, so a still click became a drag. With the
    setting on, while the laser is on the armor's Pip-Boy screen in the mouse mode, the window's cursor isn't posted and the press
    and its release are kept from the game. pma4 and pma5 (no wobble, the arrow shown, `bPipboyHeld` 1 and 0) panned 335 pixels
    alike, so neither the hold nor the hidden arrow mattered. pma6 and pma7 logged every point NGVR sent the movie through the
    press: (798 476) all through, in both. Aims fitted from pma1 to pma3 (the screen's u = 0.661 - 0.01659 yaw - 0.000429 pitch,
    v = 0.917 - 0.00334 yaw - 0.02264 pitch); the empty point aimed at u 0.622 v 0.654 landed at 0.605 0.611. Measured, stills:

    | Run | `bPipboyArmorLaserOnly` | Still click | Then | Source |
    |---|---|---|---|---|
    | pma6 | 0 | on Sanctuary: the map panned, no box | | measured |
    | pma7 | 1 | on Sanctuary: "Fast travel to the selected location?" with Place Marker, no pan | | measured |
    | pma8 | 0 | on an empty point: panned, no pin | each later click panned further, no box | measured |
    | pma9 | 1 | on an empty point: a pin, "Custom Destination" | Sanctuary's box, and its Place Marker clicked by the laser moved the pin onto Sanctuary | measured |
    | pmad1 | 1 | a drag of 7.4 degrees: the map moved about 187 of the laser's 215 pixels and stayed after the release | INV opened by a press kept from the game | measured |

    Tabs: the MAP tab clicked from STAT went the pad's way (STAT isn't a mouse page: "into the menus' movies"), and from the map
    the INV tab's press was kept from the game and INV still opened (pmad1), so the movie's own mouse is enough for the tabs. INV isn't in the user's
    `sMouseMenus`, so it stays on the pad and the setting never touches it; its WEAPONS list was empty in pmad1, with the harness
    character carrying 1 of 322 (not looked into). The PA workshop run whpa1 is a null run: `StartWorkshop` at 24 s in the armor
    opened no WorkshopMenu and logged nothing, and the user's item 29 was out of the armor anyway.
    The old notes: `shots/work/pam.sh` gets in a frame first; the armor's Pip-Boy is another screen
    (the window's u 0.123..0.548 v 0.217..0.734, the movie's viewport at (0 210) 1752x980). Aims, head level: RA25.3,27.2 at the
    screen's u 0.230 v 0.217 (pma1), RA8.4,28.1 at 0.510 0.253 (pma2, which opened PERKS). pma3 (RA3.6,31.1) opened MAP in the mouse
    mode with the cursor hidden; then a click with a 0.2 degree wobble at the game's cursor (412 346) panned the map 337 texture
    pixels left and placed nothing (measured, stills at 30 and 32 s, `bPipboyHeld=1`). Out of the armor the same click places a
    marker (pmcj1). Not a tremor: it's a jump, and only across: a search over 160 rows each way puts it at 335 pixels left and 0
    down (measured). A first guess, the game's own cursor reaching the armor's movie as texture pixels beside NGVR's
    `NotifyMouseState` ((412 136) against NGVR's (799 475)), would have moved the map 339 pixels down too, so the game's point
    reaches the movie some other way; how isn't traced, but keeping it out (pma7, pma9) is what made the click still. The user's
    in-armor F10 at 12:51:23 shows the Fat Man, not the Pip-Boy.
  - *The drag springing back* wasn't reproduced: pmk1 and pmk0 dragged the local map the same way and it stayed. The window's cursor
    and click going too don't spoil a still click (pmc0), and keeping them off the screen (`bPipboyMovieMouse`, pmcm1) showed the
    marker's label but no pin, so that switch had no case and was taken out before it was committed.
- **The Fat Man's nuke over the shoulder (item 15).** In the 12:22 log at 12:39:24 the Fat Man was drawn loaded, count 1 of 1; at
  12:39:25.5 the hand was at the shoulder with the grip held and nothing was taken, as nothing can be when the gun is full. Its round's
  copy was made (`:gun`, 1 shape, 12.6 by 24.7 by 12.6 units). Fire it first. Measured; nothing changed.
- **The stab holding (item 1, "sinks but doesn't hold", `[Melee] fStabPullUnits`, 0 in the repo).** No log of the user's stabs
  survives. Until now the blade slid out with the hand and came out the moment its tip was back where it went in, so any easing back
  after a thrust pulled it out. With `fStabPullUnits` above 0 it only slides further in: eased back, it holds as deep as it has got
  (`stab::Reach`) and the hand comes off it, and it comes out once the hand's tip is that many units back from the blade's. The out
  line now gives both depths and the hand's distance. Tested in `tests/StabTests.cpp` (Slack).
  - The harness's own fault first: in stu7 to stu9 (`shots/work/stu2.sh`, the user's INI, the talker disabled at 0.2 s, 1 cm of
    tremor) the Knife held about a second, then came out in the frame `tc2.sh` pitched the head 20 degrees down for its stills at
    13 s: the fake hand is placed from the head, and it was thrown 14.7 units off the blade (stu8's out line). `stu2.sh` now takes
    `ADDIN`. Pitching the head from the start moved the hand too, and the thrust missed (stu10, stu11); `PITCH=0` keeps it level.
  - With the head level, 1 cm of tremor and a 10 cm ease back at 13.5 s (`ADDIN="13.5:RA0,-50,0.12,-0.35,-0.45"`), 572d478:

    | Run | `fStabPullUnits` | Out at | The out line | Source |
    |---|---|---|---|---|
    | stu12 | 8 | 15.3 s, in the pull out | the hand's tip -0.8 units in, the blade's 7.3, the hand 9.5 units off it | measured, log |
    | stu13 | 0 | 13.45 s, the ease back | the hand's tip 0.0, the blade's 0.0 | measured, log |

    The stills at 14 and 15 s can't tell them apart: by then the hand is back where the blade is held. The held tip in the log is
    the drawn weapon's (`s_stabDelta` from `h.weapon`). 8 units (11 cm) is in the user's INI; a guess at how firm a pull should be.
  - In pictures (`shots/work/s1112/batch-14.sh`, `batch-20.sh`): the hand kept eased back from 13.5 s through the still at 14 s
    (`ADDIN` also at 14.01, after `stab-input.py`'s 14 s step forward). stu14, 8: only the handle shows at 14 s, the blade in the
    dummy's side, out at 15.4 s in the pull ("the hand 9.5 units off it"). stu17, 0: out at 13.56 s, and at 14 s the whole knife is in
    the hand in front of the dummy, the tip showing (measured, stills `stu14-14.png`, `stu17-14.png` in `shots/work/s1112/`).
    stu15 and stu16 were lost to the talker's dialogue: see the `tc2.sh` note below.
- **The switchblade's grip (item 1).** The user: "needs to move down (too close to the blade)". Their adjust-mode grip in
  `NGVR-Weapons.ini` (`fallout4.esm|0fdc81`, pitch -93.44, yaw 3.01, no offset) points the blade along the controller's forward
  (0, -0.06, -1.0); the knife now sits 2.5 cm further along it, `0.0000,-0.0015,-0.0250` (right, up, back), so the hand is that
  much further down the handle. A guess at the distance; the adjust mode moves it from there.
- **The workshop's placing beam trails the hand (item 29, `[Workshop] bPointerBeamAtHand`, off in the repo).** The beam was drawn
  from the line handed to the game's pick, which the user's `fSmoothSeconds=0.11` eases, so a moving hand left it behind (F10s
  125657, 125815). With the setting it starts at the hand's line as it is at the draw (`hands::WorldPointing`) and still ends where
  the pick does. That alone wasn't enough: a turning hand barely moves the line's start, and the beam's end on the eased line still
  swung behind (bpa1). Now it goes out along the hand's line as it is at the draw, as far as the pick reaches; what's held eases after
  it. `shots/work/wbt.sh` swings the hand 25 degrees either side once a second under a held Wall, with stills at each zero crossing,
  and `shots/work/beamangle.py` fits the beam's angle in each still:

  | Run | Setting | The beam's angle, six stills (degrees) | Spread | Source |
  |---|---|---|---|---|
  | bpa0 | 0, first build | 6.2 2.6 6.2 2.0 6.2 1.3 | 4.9 | measured |
  | bpa1 | 1, from the hand only | 6.4 3.4 6.7 4.1 6.6 4.0 | 3.3 | measured |
  | bpa2 | 0, final build | 5.4 1.3 5.5 2.6 5.2 2.9 | 4.2 | measured |
  | bpa3 | 1, along the hand | 6.3 4.8 6.2 4.7 6.4 4.9 | 1.7 | measured |

  What's left is which frame a still lands on: about 2 degrees of hand a frame at that speed (inferred). In the harness the beam
  runs from the hand down to the left in every run, on or off; in the user's F10 125815 it runs ahead from the hand as it should.
- **Workshop mode's highlight on what's pointed at (item 29): not reproduced, the harness never had a target.** The user's F10
  125815 (12:58:15, workshop mode in the armor) has the beam on a Floor they'd placed and no outline on it. In the harness the held
  Wall is lit (bpa runs), but pointing was never tested on a placed piece: whl2 to whl6 aimed at the road and a dead shrub (the
  beam's hit on layer 1 each time, so no collision there; the head's crosshair on the shrub lit nothing either, whl5), and whw1 and
  whw0 (`shots/work/hl3.sh`) put a Wall in front with `player.placeatme 03054591 1 200 0` before `StartWorkshop`, but no Wall shows in
  their stills. Also learnt: RA's pitch isn't the beam's; RA pitch 40 puts the beam about 25 degrees down. Next: place a Wall with
  `gms.sh`'s menu steps, drop the copy the game then holds (the pad's B or the keyboard's Tab; right B is the user's Pipboy action,
  which the workshop doesn't take), and point back at the placed one, with `sPointer=head` as the control.
  - whp1 (`shots/work/whp.sh`) did it the user's way at 12:57 to 12:58, by the quick menu: a Wall placed at 19 s, Leave workshop,
    Enter workshop, the menu closed. The outline works on what's held: green on the new Wall at 18 s, red while the copy overlaps
    the placed one (22 s) and from 26 to 31 s (measured, stills). After Enter workshop the game held a new Wall, FF00106D, "not
    linked to a workshop", on the build menu's row 3 again (the placed one is FF001046, the copy after it FF001047): workshop mode
    came back with a fresh copy of the last piece, overlapping the placed Wall, and that copy rose with the beam at 30 to 31 s
    while the placed one stayed (two walls in the 31 s still). Measured, log and stills. So nothing shows A reaching the game
    from the menu's trigger; NGVR blocks the pad while its menu is open (`Hands.cpp`'s `g_blockPad`). `Input.cpp`'s "workshop
    mode: the trigger presses A" line is written before that block applies, so it shows in the log without reaching the game.
    Pointing at a placed piece with nothing held: whp2 (`shots/work/whp2.sh`, 16:02) placed Wall FF00106A, went through Leave and
    Enter workshop (the fresh copy FF00108A held again on row 3), then pressed the d-pad down by the stick at 27 and 28.5 s. The
    first press dropped the copy: "pointing at Wall (FF00106A), 371 from the player", status 0, nothing held, menu row 2 then 1
    (measured, log). The stills show the copy red at 27 s and the placed Wall green from 28 s (measured). No control: the aims at 30, 32.5 and 35 s all stayed
    on that Wall (no new "pointing at" line till the exit at 42 s), so a still with the beam off it is still to get.
- **The console on a strip of its own (item 25, `[UI] bConsoleSmallPanel`, off in the repo, on in the user's INI).** The user agreed
  to a smaller console panel with the world live round it. With `bConsoleFromScreen` on and the console the only menu up that needs
  the panel (`ui::OnlyConsoleNeedsPanel`), the panel is `sConsoleRegion`'s part alone, where it is on the whole panel: its backdrop,
  frame, picture and the laser's hit all take `ui::SubPanel(g_pose, g_part)`, and a hit's u and v go back to the whole panel's
  (`ui::FromPart`), so the window's cursor is where it was. csp1 (on) shows the strip with the world above it clear; csp0 (off) the
  whole panel; the laser met both at u 0.583 v 0.795. The strip still shows the flat picture behind the console's lines, as before,
  since the game draws its text straight onto that picture with no box.
- **"Power armour Pip-Boy has some text conflicts" (the user's F10s).** Neither F10 of that minute shows the Pip-Boy: the log has
  `PipboyMenu` from 12:55:54 only. Two faults show instead, both fixed behind settings (09b9856, off in the repo, on in the
  user's INI: `iBlackAfterPresents=2`, `bConsoleNoWorld=1`):
  - *12:55:42, a loading screen (`[Stereo] iBlackAfterPresents`).* A console load at 12:55:40 put `LoadingMenu` up; presents went
    on (frame 10800 to 11400) while world renders stayed at 10340. `g_stereoFrame` and `g_eyeValid` are only set by a world render,
    so every present drew the panel again over the eyes' last world, and its green frame left a trail as the head moved (the F10:
    a black panel in a stack of frames). Now NGVR counts presents with no world render since the one before; after N in a row,
    while a menu needs the panel, it takes the path a frame with no world takes (black eyes, the panel drawn once, the flat
    picture from the back buffer, not the stale pre-UI copy). The window's mirror and the flipbook stills now show what the headset
    was given (`g_shown`). `shots/work/lsb.sh`: Sanctuary, `coc QASmoke` at 12 s, the head turning 45 degrees each way. lsb0 (0):
    the stills during the load have the panel and laser drawn three times over Sanctuary; lsb1 (2): black, the loading icon and
    one laser line. lsb1 went black only during the two loads (16:31:03 to :10, the start; 16:31:22.2 to :23.7, the `coc`). With
    menus up, the logs' counters (presents and world renders every 600 frames) show no present without a world render: pma9 and
    pmad1 (the armor's Pip-Boy), pmr2 (Pip-Boy, perk chart), wbc5 (the bench), cnw3 and cpa1 (console), all gap 0; in the user's
    12:50 log every window with a gap had LoadingMenu in it, and the 29 others (pause menu, console, Pip-Boy, workshop) had none.
    So the setting can only act on loads. Measured, stills and logs.
- **The armor's Pip-Boy hint row (likelier the user's "text conflicts"): built, not yet proven or on.** pmad1's left still at 35 s:
  under the armor's Pip-Boy the button hints share a row with the HUD's compass and bars, cut to "INSPE" and "RK CHART" where the
  compass's box starts (each widget clears its own rectangle in the layer). Out of the armor (pmr2) the game hides the compass
  with the Pip-Boy up and the row is whole. `[HandHud] bPowerArmorAsNormal` (on in the user's INI) forces `sPowerArmorShow`'s
  elements, the compass among them, visible at every reading. `[HandHud] bPowerArmorShowInPipboy` (1 in the repo, the old way):
  0 leaves them to the game while the Pip-Boy is up. Built and installed (HandHud.cpp, uncommitted); next, an on/off pair in the
  armor with the Pip-Boy open, stills of the hint row, and whether the game hides the compass by itself once it's not forced.
  - *12:54:57, the console in the armor (`[UI] bConsoleNoWorld`, `fConsoleShade`).* The strip is the console's part of the flat
    screen copied whole, so it carried the world the flat camera saw: in the armor, the armor's own arm, drawn flat at the panel's
    depth beside the eyes' real one; it shows the flat armor's helmet gauges too. The fix tells the flat screen apart from a copy of it taken after the last image-space pass,
    before the UI (`g_preUi`, only while the console is up): where they differ is UI, kept; where they don't, black at the shade the
    console's backdrop gives. Measured on cnw1's dumps (1304x736): above the console the copy is the presented frame exactly (all
    pixels identical, the HUD already in it); in the console's box the game halves the world (present = 0.51 x the copy + 2.4, per
    channel the same), so the first build, keying against the copy at full brightness, kept the whole box (cnw1 looked as cnw0).
    Keyed against the copy at that shade (cnw2), the box showed the eyes' own ground under clear lines, but a band along the strip's
    top, above the console's box, still had the flat world: there nothing shades it, so it equals the copy. Now what equals the copy
    is left clear too, and cnw3's strip is the eyes' world all through, lined up with the world round it. In the armor, cpa0 (off)
    has the helmet's gauges and the flat world behind the lines; cpa1 (on) has the lines over the eyes' own armor. Measured, stills.
- **The minigun's reload ("won't take, it seems like there's some collision issues").** The try was in the 12:22 session, whose
  log is gone; the 12:50 log has no minigun. In the harness it seats (cse3, 2026-11-09: "seated 0.0 cm from the well: count 350"),
  along the probe's straight line. The user's INI has `bCollide=1`, `bMeasureShapes=1`, `bSeatClearsParts=1`,
  `fWellAlignDegrees=45`, `bCellEitherEnd=1`, and no magpose hold for the drum (no `fallout4.esm|01f669` section in
  NGVR-Weapons.ini), so the drum sits in the hand by the default hold. Not reproduced; a log of a try with `[Reload] bLog=1` would
  show whether the drum stops against a part's box or never lines up with the well.
- **Power armor's way in and out in first person (`[Camera] sFirstPersonStates`).** Getting in and out is camera state 9 (furniture)
  for about 3.1 s each (pac2, pfp1). The user's list (`bleedout,thirdperson,transition,animated`) lacks it, hence the third person
  view from behind on the way out (pac2's still at 34 s). With `furniture` added (pfp1) the view's held where the player stood and
  the body's hidden, and the stills at 33 and 34 s are first person, but from inside the armor's shell, which fills the view for those
  3 s. Not put in the user's INI: their call.
- **`shots/work/tc.sh` puts its head turns before `INPUT`,** and fake input applies in string order, so blk1 to blk3 pressed the
  draw and the trigger in one frame at 12 s and never drew the knife. `shots/work/tc2.sh` sorts the whole string. Timed
  commands run in string order too (`Debug.cpp` walks `sTimedCommands`), and `tc2.sh` put its own 4 to 5 s commands ahead of
  `TIMED`, so `stu2.sh`'s 0.2 s talker disable ran at 5 s; in stu15 and stu16 the talker had already spoken at 4.3 s and no stab
  happened. `tc2.sh` sorts the timed commands by time now; stu17 logged the disable at 0.3 s.
- **Parked by the user:** 8 (1c, "good enough now"), 12, 16 (pull from the palm), the power armor exit controls. Unanswered: 22, 28,
  30.

### The 2026-11-12 evening play test (the user's 16:53 and 17:21 sessions; `shots/work/s1112/user-171931/`, `user-172608/`)

The user played 16:53 to 17:11 (closed the window) and 17:21 to 17:25, and pasted answers with F10s (`shots/f10/shot-20261112-16*`
and `-17*`). Both sessions' logs and the 17:11:50 crash log were copied before the next start. Each item here is a setting, off in
the repo; the user's INI has the ones marked on.

- **Loading screens (item 8): copies of the panel inside itself.** `[Stereo] iBlackAfterPresents` now also clears the window's
  picture after each black-eyes present, so the panel no longer carries the last one (9076086; lsx2 shows only the tip and laser
  where lsc0 had nested copies).
- **The last logs kept (`[Debug] iLogHistory`).** The user asked for a history as Addictol keeps. At each start NGVR.log becomes
  NGVR.1.log and so on (1cad350; doc moved to the top of `[Debug]` in 89f6172). `tools/testrun.sh` deletes NGVR.log before a run,
  so `shots/work/s1112/testrun-keeplog.sh` keeps it and waits for its inode to change: lsk1's NGVR.1.log has the md5 of the run
  before. `withini.sh` copies the user's own logs into `shots/work/userlogs/` before a run, as before.
- **Leaving power armor with the off hand (`[Input] bPowerArmorExitOffHand`).** The on hand's A left the armor and, with
  `[Reload] sEject` on it, dropped the magazine. With the setting on, in the armor and in play (`actions::InPlay`, the gameplay
  context on top at the last `Build`), the off hand's lower button is Activate, sent through the control mapped to it. A press keeps
  the part it went down with until it's let go (pex1 lost it as the armor's flag cleared mid-hold; pex2 held Activate 0.99 s). In a
  menu it's its own control: in the armor's Pip-Boy it switches the world map to the local map with the setting on (pmx3) as off
  (pmx2). Note for the user: their INI has ReadyWeapon on that button, not nothing. a14d030.
- **The harness can't stay out of the armor**, the game's own exit included: pex4 (the on hand's A held 1.5 s, the setting off) was
  back in 1.7 s after letting go, the skeleton 126 bones then 144 within 75 ms, the player not moved. The user's real exit moved
  them about 200 units. So an exit that sticks is the user's to see.
- **The armor's Pip-Boy too small in its window (`[Pipboy] sPowerArmorCrop`).** The texture is 1752x1400 and the movie's viewport
  (0 210) 1752x980, but the content fills only u 0.18 to 0.817 and v 0.175 to 0.823 of it (pmad1 flip04-pip). The crop shows only
  that part on the panel and on the screen's frame, and maps the laser back through it. pcr1: the tabs and the HP/AP row now fill
  the frame (about 1.54 times bigger). The MAP tab is then at the panel's top edge, and pcr1's aim (from a linear fit) went over it;
  pcr2 aimed from a tangent fit of pcr0's two hits (v = 0.722 - 0.925 tan pitch): at v 0.056 the press opened the map and the still
  click put the pin's foot under the laser's dot, as pcr0 (no crop) does; pcr3 at v 0.070 opened it and placed one too. 7d8fbcc.
- **First person into and out of the armor (`[Camera] sFollowStates`).** Both ways are camera state 9: 8.4 s in and 3.4 s out in
  the user's 16:54 log. `sFirstPersonStates` with furniture holds the view where the player stood (pfh1). `sFollowStates` holds it
  and moves it by the body's Head bone as it moves, the heading held, for the walk in. In the harness the player stands still for
  3 s and is then inside, so the head moved 5 units and the follow equals the hold (pfo1's log every 250 ms; pfo0, off, is the game's
  third person). Built, not proven on a real walk in.
- **The chest piece in the way (`[Body] sPowerArmorHideShapes`).** Pieces named there, on the third-person model (depth 1 then; any depth since 3b90356),
  hidden in the armor in first person. `_Body` takes PA_T60_Body and its decal: pad3's stills looking down show the frame and the
  ground where pad2's show the chest plate. The pieces come a moment after the armor's skeleton, so the first look found none; the
  log now says each change in what's found. pad4 logs "none named so" at the first look
  and both pieces a second later. 243492f; on in the user's INI.
- **The floating "helmet" (F10 165628): a headlamp.** The user's F10 shows a lamp's housing with its reflector, front on; the
  logs don't name their armor, so that it's the T-60's (its rim bands match pau16's) is inferred. pau3 reproduced a dark piece above the view looking up. Hiding
  the first-person arms by name (pau4 to pau6, a setting since dropped: `shots/work/s1112/hidefirst-dropped.diff`) or the
  third-person arms (pau7) left it; pau8 (`[Body] bPowerArmor=0`, no third-person body) lost it, so it was on that model. The frame,
  legs, fusion core, suit and hands two levels down (pau11 to pau13) weren't it. `bDumpBody` now lists every shape at any depth with
  its world bound (316461d): in pau14 the one shape above the camera not hidden is `PA_T60_HeadLamp:0`, nine levels down under the
  head bone's `p-Headlamp`, 11 units above it. `sPowerArmorHideShapes` now searches the whole model (3b90356): pau15
  (`_Body,_HeadLamp`) logs the lamp hidden and looks up at clear sky; pau16 (`_Body`) has the lamp's housing at the top of the view.
  `_Body` at any depth still takes only the two chest pieces. On in the user's INI.
- **The lamp on: its glow above the view.** B held 1.6 s in the armor turns the lamp on (pau17, at night by `set gamehour to 23`
  in `sLoadedCommands`). Looking up then shows a white disc at the lamp and a cone ahead, `ScreenGlowEffect01:1` and `:0`, which
  flat first person doesn't draw. Every armor's lamp FX has `ScreenGlowEffect*` shapes (the X-01's 002 to 007, the rest 01; read
  from `Fallout4 - Meshes.ba2` with `tools/magpose/ba2.py`), and the other lamps are `PA_T45_Headlamp`, `PA_T51_HeadLamp`,
  `PA_X1_HeadLamp`, all taken by `_HeadLamp` by their names (no run with them), and the raider's `Raider_HelmetLamp`, which isn't. `ScreenGlow` in the list (pau19)
  leaves nothing above the view, and the light still lights the road: its red 0.160 and 0.173 in pau19's stills, 0.159 and 0.179
  with the glow shown (pau17), 0.130 and 0.129 with the lamp off (pau18). The way out showed again all it found by name, the game's
  own hidden ones too, and pau19's first look, 0.1 s before the armor's skeleton came, hid a `ScreenGlowEffect01` on the body
  walked in with. Now it keeps what it hid by address and shows only those again, and the first look waits a second (pau21, pau22).
  88a4d6e; on in the user's INI.
- **That wait came on every way back to first person**, so back from tfc in the armor the chest plate filled the view for a second
  (pau23). It now starts with the armor's flag and ends when the skeleton there then has gone (pau24: hidden 1 ms after tfc's way
  back). Getting in, the pieces, and the armor's helmet by `sHideShapes`, showed for a second after the skeleton came (pau25: the
  helmet's inside round the view for four stills) since both looked once a second; both now look ten times a second (pau27: clear
  0.1 s after first person). 7e7c6c6. Then 7b85b8e: the wait ends on any skeleton but the last one seen out of the armor, so the
  order of flag and skeleton doesn't matter (the user's 16:54 log can't tell it: its panel line lags the flag), and the helmet's
  quick look is only in the armor. pau28 ran the user's INI untouched at night with the lamp on and tfc: clear in every still;
  pau29, pau16's run, 0.138 to 0.142 ms a frame for the body against 0.136 to 0.139.
- **XDI's list head-locked, cut off, no laser (`[UI] sInputMenus`).** The user's log: "panel: 'DialogueMenu' (flags 0x18840, input
  context 0x22) takes no input, so it stays on the overlay with the HUD". Their `bPanelOnlyForInput=1` counts menus by their flags,
  and the conversation has none (0x18840 is kOnStack, kAllowSaving, kCustomRendering, kAssignCursorToRenderer), so since 6c31d49 it
  went on the HUD overlay. The earlier xdi1 and xdi2 had it on the panel with the laser. `sInputMenus` names menus counted as taking
  input whatever their flags; `UiTests` has the logged flags. xdc0 (off) has the list on the overlay as the user
  saw it; xdc1 (`sInputMenus=DialogueMenu`) has it on the panel, and the laser picks a line. e062d41.
- **The console's pick: already working.** The user's log has the laser on Codsworth nine times (17:03:47 to 49, 'skeleton.nif',
  0001CA7D) and their F10 170359 has the console's label "'' (0001ca7d)[EP]": `[Laser] bConsolePick`'s prid had picked him. A
  setting tried the game's own pick instead, `Console::SetCurrentPickREFR` (CommonLibF4 ID 2248551, 0x141038820; its disassembly
  stores the handle at 0x143312820, `Console::GetPickRef`, 2701395, and sets the movie's "currentSelection" from "'%s' (%08x)%s%s%s%s",
  0x1425ac3e8 and 0x1425ac400). cpk7 (it) and cpk8 (prid) came out the same: the same label with no name, `setscale 3` then
  `getscale` 3.00 on him in both, nothing lit in either still. So the label is the game's own and prid already did what a click
  does. The setting was dropped; its code is in `shots/work/s1112/consolepick-asclick-panel.diff`.
- **The console's sliver of flat world** at the top of its box (F10s 170022, 170042, 170359): not reproduced. cnx1 (prid 1CA7D, as
  the user had) and cnx0 show the box with the eyes' world through it and no band.
- **The workshop's placing beam over everything: fixed as `[Workshop] bPointerBeamDepth` (fbb7cf9), on in the user's INI.** Drawn
  with the laser sight's depth test (`sight::DepthInto`, `blit::DrawGlow`), the beam first still crossed the off hand's fingers (wbd4,
  wbd5, wbd8, wbd9): in workshop mode the main depth is 1.0 everywhere where the beam is drawn (wbd10, wdo0, wdo1, with outlines on or
  off), while out of it the same target holds the world (dpt1: 16% at 1.0). wpt2 traced pixel 653,1000 of the left eye with
  `bDumpDepth` in the same run: the only depth target the world draws used is kMain, the one DLSS and the dump read; it held the
  ground's depth (d06bfaff) to the world's end; and draw 3148, after the world and before image space, found it at ffffff00, depth
  1.0 and stencil 0. Something clears kMain there; the draw after it is a 9636-index mesh into its own colour target, likely the
  workshop's highlight. Now, while the setting's on in workshop mode, each eye's depth is copied at the world's end
  (`KeepEyeDepth`, `Stereo.cpp`) and the beam reads the copy. wkd1 (on) against wkd0 (off), the same pose: the beam passes behind
  the off hand's fingers, 1611 beam pixels in the eye against 1804, 52 against 89 on the fingers. Two things not done: the beam with
  depth is drawn by `DrawGlow`, which comes out yellower than `DrawSolid` at the same colour; and DLSS also reads kMain at 1.0 in
  workshop mode, so its depth there is empty (not measured as a picture fault).
- **The minigun's drum (17:24 to 17:25).** Now logged: the drum is in the default hold (no `fallout4.esm|01f669` magpose entry),
  and every try met the well 5 to 50 units off its line and turned 28 to 84 degrees, so it never seated; one at 8 degrees went in and
  came back out. The hold that's wrong is the off hand's, the user says. Both want a magpose entry; nothing changed in code.
- **Terminals: the text in the left eye only (F10 170654).** tc18 (2026-11-12, the test cell's wall terminal) has it too: the
  monitor's text in the left eye's still, a blank screen in the right's. trm0 counts the draws in each eye's image-space pass
  over 300 frames (`[Debug] bLogImagespace` with `bTraceStages`, which hooks the draws): with the terminal up the first interface
  call makes 1 a frame in the left eye and about 8 in the right. trm1's bind trace (`bTraceUiBinds`, frame 3600) shows why: in
  each eye's call the game binds slot 53 (1752x1400), then 52, the Pip-Boy's screen target (`[Pipboy] iScreenTarget`), and copies
  53 into 52 with one draw. In the left eye's pass, NGVR's extra one and the first in the frame, nothing is drawn into 53; in the
  right eye's the terminal's six draws are. So the left pass puts an empty screen in 52, the right eye's world shows that, and the
  next frame's left eye shows the right pass's copy with the text. `[Stereo] sKeepScreenMenus` copies 52 aside before the left
  eye's call and back after it while a listed menu is up. trm2 (on, `TerminalMenu`) has the text in both eyes, and the right eye's
  screen changes between stills (2 to 42 pixels as the cursor blinks); trm3 (off) has it blank in the right eye, no change. The
  draw counts are the same in both. 42ac5b1; on in the user's INI. Still to do from that report: the screen white in the armor,
  the camera moving on the way in, and using the monitor with the laser (all three taken up in the entries below).
- **A terminal used on its own monitor (`[Terminal] bLaserOnMonitor`).** As the menu comes up, the terminal is the reference holding
  what TerminalMenu culled (`FindReferenceFor3D`; else the nearest terminal within 4 m), and its glass the shape with the Pip-Boy
  screen's texture that spans the texture most (unique in all 35 terminal meshes; matching ScreenType's counts fails on the
  improvised one, a point off). Its points, texture coordinates (attribute 1, `ShapeLogic.h`) and triangles are copied from the
  game's CPU buffers once. The movie fills its whole 1752x1400 buffer, and the glass's coordinates are near a flat projection of
  it, so the laser's hit (`TerminalLogic.h`) is the movie's mouse at u, v times the buffer: Scaleform's own list rollover and press
  take it, whatever the platform. The menu is then a world menu (no panel); the trigger is withheld from the pad. tml3 (wall) and
  tmd3 (the desk one turned 60, the head pitched down to see it): the highlight bar went to v 0.404 at [Submenu] and 0.347 at
  [Long entry], the trigger opened its page, and in both eyes the beam's end lies on the row the game drew highlighted. tml2 (off):
  the panel as before. The movie only hears a move: a laser held still from before the list typed in highlights nothing until it
  moves (tml1). `sFakeInput`'s RG aims at a point of the picture; `ngvr.terminal` logs nearby terminals' screen shapes. a328c5a;
  on in the user's INI. Power armor and hacking: below. Not run: a password.
- **The view kept while a terminal's used (`[Terminal] bKeepPlace`).** Activation moves the player 69 units onto the wall
  terminal's spot in one frame (138 and a 60 degree turn at the desk one), 0.65 s before the menu comes up, and leaves them there.
  `[Debug] bLogCamera` now logs the player's furniture: tmd5 has the sit state go 1 (the terminal as furniture, form type 55) on the
  very frame of the move, 2, then 3 as the menu comes up; B gives 4, then 0 70 ms later, the player still on the spot. The camera
  stays in first person throughout. So the view keeps the place and heading of the update before the sit state leaves 0, turned only
  by the head (the heading's follow is off while kept); when it's back to 0 the player is put back there by the console's `setpos`
  and `setangle` in an F4SE task (`Actor::SetPosition`, vfunc 0xCA, has only CommonLibF4 as a source; the console's setpos is in
  every harness run), unless in another cell or more than `fKeepPlaceMostUnits` off. tmk1 (on): each still's scenery 1.3 to 3.5
  off the one before activation, before, in the menu and after, the laser reaching the monitor from there, the player back 8 ms
  after the way out; tmk0 (off): 22.7, the view on the terminal's spot. tmk2: the body under the view throughout. The cost: the
  monitor is as far as you stood, and in the test cell the desk one is turned 60 degrees from where you stand, so its text lines
  are about 6 pixels apart in the still against 8 on its spot. In the game you'd mostly face a terminal. tmd4: with the head
  turned in the menu, the game holds the player's heading (60 in every update) while the view turns, so nothing fights. d1893b5;
  on in the user's INI. 7d8f4e4 releases the view only once the heading's back too, and logs the view's yaw about the put-back:
  tmk3, the head turned 15 from 12 s through B and after, has it 15.0 in every logged update, the player's heading 15 from the
  release on, and the turned stills in the terminal and after it 0.8 to 2.4 apart (34.2 for the straight ones). tmk1's scenery
  figure climbing after the way out is the sky moving once the game's unpaused (the sky band 1.9 to 5.4, the ground 0.6 to 1.3);
  the place and heading hold from the put-back to the quit.
- **A terminal in power armor (the user's "white", F10 170720).** tpa2: the cell's T-60 activated by the console (getting in is
  furniture too, form type 42, which the hold leaves alone), then the wall terminal. The glass found, the bar to 0.404 and 0.347
  under the laser, the press opened the page, B back and B out, and the player put back at 0 -1560 in the armor. The monitor is
  black with its text in both eyes, so the white isn't seen with 42ac5b1 and the laser on; the user's F10 came before both.
  tpa1 has the wall terminal with the view kept, the glass 1.81 m off: about 150 pixels across in the eye's still, the beam's end on
  the highlighted row in both eyes.
- **Hacking under the laser.** `lock 0` on the wall terminal and `activate player` give the hacking screen. tmh1 to tmh3: the
  character under the laser's point takes the hover's highlight (u 0.3 v 0.55 in tmh1, u 0.33 v 0.25 in tmh2 and tmh3, in the
  movie's buffer as the pip still has it), and a press once the screen has typed in is taken: tmh3's at 23 s on a junk character
  logs ">." and ">Error" in the right column. A press while it still types in is lost (tmh1 at 15.5 s, tmh2 at 19 s; the typing
  took 7 to 11 s from the activation). Not run: a word guessed (the words' places are random each time), a password typed.
- **Sticks at a terminal on its monitor.** The menu is a world menu there, so the laser hand's stick no longer steps it as on the
  panel; the sticks go to the game as the pad's. tst2, the laser aimed off the glass: the left stick down stepped the list a row
  (the bar 0.290 to 0.347), the right stick didn't. The test cell's [Long entry] fits on one screen (three paragraphs and the
  prompt), so scrolling isn't tested. tst1, `bKeepPlace` on: the right stick held right for a second didn't turn the view (the
  scenery 0.4 to 0.8 off throughout).
- **The off path in and out of the armor.** tpa3 (the armor) and tml2 (not) with `bLaserOnMonitor=0`: the panel comes up with the
  HUD's hints on a dimmed world and none of the terminal's text, which the game draws only on the monitor; not white in either. So
  the user's white isn't reproduced, and the monitor path sidesteps the empty panel; a terminal whose glass isn't found still gets it.
- **The kept place's cost, measured.** The wall monitor's screen is 387 pixels across in the eye's still from the game's spot
  (tml3) and 111 from where the player stood (tpa1), 3.5 times smaller. The harness activates from 160 units, near the farthest the
  game allows; nearer, less. `[Terminal] bKeepPlace=0` puts the game's move back. The cell check compares cell pointers, so outdoors
  a way in across a cell border isn't kept, and a put-back across one doesn't happen (the game's place then).
- **Six commits rebuilt so each compiles.** The staging of 739607b (`stage_file.py` edits on HEAD's text) put `PeekLogHistory` inside
  `LoadSettings` in Config.cpp, a local function definition (C2601), and the five commits after it carried it on; the builds and runs
  were from the working tree, where it was right, so the runs stand. `rewrite.py` made each again with only that function moved,
  the rest of each tree, message, author and date the same: 739607b is 1cad350, bbc6239 89f6172, 11c5958 a14d030, c0d4b18 e062d41,
  04795b9 d40acce, 012a805 7d8fbcc. The old head is `refs/backup/pre-peeklog-fix`. Each new commit's changed files were compiled
  as committed (`/Zs`, the build's own flags, `chk.sh` in the job's tmp); from here each hand-staged commit is compiled so first.
- **A value that won't read logged the default as the file's.** `config::Record` now keeps the file's text in `badText` for the
  warning: an empty `iDumpFrame` had logged "iDumpFrame = '0' is not a int; using 0" (batch-34's lsk1). `ConfigTests` checks it.
- **The 17:11:50 crash** is at shutdown, in `UI::PreShutdown_ForceCloseAllMenus`: PowerArmorHUDMenu's destructor releasing a
  Scaleform value into freed memory. The game keeps that menu open after the armor (see the 12:50 section), and the user had been
  in it at 16:54. NGVR's hand HUD holds that menu's movie only for a reading (`HandHud.cpp` `MenuMovie`), so it isn't traced to
  NGVR; not reproduced (the harness quits by `qqq`, which crashes elsewhere, `GetMusicType`).

**The terminal's text on its monitor (play-test item 23 of 2026-11-17; 52 of 2026-11-16: "still somewhat blurry").** At the user's
spot (0.7 m from the glass) and eye size, with the head still, the text reads with DLAA and without (`tes2`, `tes1`: `fScreenScale` 2
and 1 alike; `tesD` DLSS off), about 10 rendered pixels a capital. With the head swaying (`tem1`, `temD`), DLAA's text loses edge
contrast in the moving stills (the Laplacian's mean over the screen 24.6 still, 20.0 moving); without DLSS it holds (24.8, 24.9).
The glass's material names `PipBoyScreen_d.DDS` (1024x1024, 11 mip levels, BC1: `ted2`), a stand-in: the game draws the Pip-Boy
screen's target there (1752x1400 with `fScreenScale=2`, one mip level), inferred from the stand-in's name and from the text being
the screen's. About 680 eye pixels wide on the glass, that's 2.6 to 1 with no mips, which shimmers as the head moves, and DLAA's
history smooths shimmer into blur (inferred). Not changed: a mipmapped copy in its place needs the game's bind of the target found
first. The user's own test: `fScreenScale=1` (1.3 to 1) and DLSS off, each against a terminal.

### The 2026-11-13 play test (the user's 13:41 session; open)

The user answered checklist questions 19 to 32, 13:45 to 14:12. Their log is kept as `shots/work/userlogs/NGVR-user-20261113-1341.log`, and
their F10 shots are `shots/f10/shot-20261113-134909` to `141230`. Questions 1 to 18 and 33 to 43 are for a later session.

| # | What the user asked for | F10 | State |
|---|---|---|---|
| 1 | "Left trigger as VATS exclusively is a no": the off hand's trigger opens VATS only next to the head, and works bolts and the like the rest of the time | | `[Input] fVatsNearHeadMetres` (169202f), 0.3 in the user's INI. A press is judged by the hand's distance from the head as it goes down and kept until let go, so with it set a far press doesn't close VATS either. vnh0 (0, hand 0.47 m off) opened VATS; vnh1 (0.3, 0.47 m) logged "nothing, too far", no VATSMenu; vnh2 (0.3, 0.15 m) opened and closed it. A far press working a bolt is not run (by code order the reload owners take the trigger first) |
| 2 | In power armor, only the off hand exits; the on hand's A still did. The tutorial text should name the right button | | `[Input] fPowerArmorOnHandTapSeconds` (bb89e4d), 0.25 in the user's INI: the game's exit hold is `fPowerArmorExitDelay:Controls` 0.40 s (getini). pxt0 (0) exits on a 1.5 s on-hand hold; pxt1 (0.25) cuts it at 0.26 s, no exit; pxt8 the same with `sRightA=A`; pxt2 the off hand still exits; pxt3 a 0.14 s tap passes whole. A capped hold on a container is built, not proven: in the armor a toolbox 140 units ahead showed no rollover in the harness (pxt9 to pxt14, hand or head pick). The tutorial, HUDMenu `HUDNotificationsGroup_mc.TutorialText_mc.TutorialText_tf` (html `Hold <A> to exit Power Armor.` in `$Controller_Buttons_Inverted`), shows the off hand's button with `bPowerArmorExitOffHand` (c477ee6): ptu1 reads "Hold (X)", ptu0 "Hold (A)"; FallUI's shadow follows |
| 3 | Power armor's first person entry and exit: optional, and instant, as a comfort feature | | First person was optional already (`sFollowStates`). `[Camera] fPowerArmorTransitionSpeed` (05c1d95), 8 in the user's INI: the game's time multiplier, as sgtm sets it, while the camera is in state 9 in a power armor frame (keyword `FurnitureTypePowerArmor` 0x3430B on the frame being entered or occupied), only from 1, back to 1 at the state's end or after 2.5 s, the view held meanwhile. Scaling only the player's `UpdateAnimation` delta changed nothing (pat4, pat8: 3.1 s and 3.0 s). pcl1/pcl4/pcl8: in 3.10/0.86/0.49 s, out 3.09/0.84/0.42 s, frames 7.4 to 8.1 ms; pclc (sgtm 0.5 first) left alone. The world and sound run fast for that moment: the user's to judge |
| 4 | Power armor Pip-Boy: content 5% smaller in its frame | | User INI only: `[Pipboy] sPowerArmorCrop=0.163,0.158,0.834,0.840` (was 0.18,0.175,0.817,0.823; same centre, each side over 0.95). pcr5 against pcr1: the tabs clear of the frame's top, HP/AP inside its corners |
| 5 | FallUI's item and notification feed is locked to the headset: put it where the game's own feed goes | | Needs the user: FallUI keeps the game's `HUDNotificationsGroup_mc.Messages_mc` (fu1c dumps), and the user's `[HandHud.Notifications]` (in `sPieces` since before FallUI) has `sOn=head`, so both feeds go 2 m ahead of the eyes; no FallUI menu of its own in the 13:41 log. Where the game's own feed went for them is the checklist's question |
| 6 | The fusion core meter draws over the Pip-Boy | 140201, 140213 | `[HandHud] bFusionCoreInPipboy` (2f74757), 0 in the user's INI: NGVR's meter hidden while the Pip-Boy is up. pcf1 (1) "FC 0" on the frame's corner, pcf0 (0) gone. Also 927e408: the tap cap needs `bPowerArmorExitOffHand`, as without it nothing could leave (pxs0) |
| 7 | XDI: the HP and AP bars go onto the body panel too; the hand UI's text is cut off | 140053 | `[HandHud] sHideWithMenus` (b8cd60a), DialogueMenu in the user's INI: a menu on the panel takes the HUD's whole layer with it, so the bars stood beside the list; while a listed menu is open the HUD's pieces' elements get alpha 0, and 1 back after. xdi9c no bars, xdi9d bars; xdi9g's dumps read the meters at 0.00 in the dialogue and 1.00 the frame after it ended. The cut-off hand text isn't reproduced in the harness: a question for the next play test |
| 8 | Controls are locked while a workbench's enter and exit animations would play: don't lock them | | The way in: the bench's menu comes up with camera state 5, 1.0 s, timed by `iAnimatedTransitionMillis:Camera` (1000), not the game clock. The user's INI has it at 100 in `[Game] sGameSettings`: 0.10 s in wbs6 and wbs7, which quit normally. The way out, menu close to first person, stays 0.68 s. The game clock way (`fWorkbenchTransitionSpeed`, like the armor's) was dropped: every bench run where it held hung the game (wbs3, wbs4, wbs5), likely as it changed the clock while the bench's pausing menu opened or closed. The user's 2.5 s robot bench way in was a message box |
| 9 | Terminal text white with bloom, hard to read | 134956, 135012 | Cause: `[Pipboy] bScreenEffects=0` sets the game's bPipboyDisableFX, and that effect is what colours the screen target; the panel tints the Pip-Boy (`bTintScreen`) but a terminal's monitor in the world shows the grey target (tmd5, its pip buffer white on black). Built, uncommitted, not run: `[Terminal] bTintScreen` and `fScreenBrightness`, the target tinted after the right eye's interface call (Stereo.cpp TintScreen); batch-188 is its test |
| 10 | The container menu's item model covers the menu; the Automatron bench's robot sticks out through it in 3D | 135908, 135740, 135746 | open |
| 11 | Flying the jetpack over the Automatron bench showed the body HUD | 140925 | open |
| 12 | MCM tab: FallUI - HUD's own tab and its Layout tab are empty | | open |
| 13 | The chemistry station's glass looks wrong | 140648, 140650 | Seen in the shots: the glassware's refraction shows offset ghosts that differ between the eyes, as if it samples a scene copy from the wrong view. Not reproduced yet |
| - | The Automatron bench's controls (LT/RT to rotate) don't work | | parked by the user |
| - | The power armor headlamp in the dark (question 29): the test cell isn't dark enough; `set gamehour 23` first | | the user, later |

Answered yes: 21 (Pip-Boy and pause menu whole), 24 (back where you stood after a terminal), 25 (no loading trail), 32 (targeting
HUD). The rest above came with their answers.

### The 2026-11-13 late play test (the user's 16:20 session; 12, 15 and 10's selection open)

The user's answers to the 15:00 checklist, 16:20 to 16:40. Their log is kept as `shots/work/userlogs/NGVR-user-20261113-1620.log`, and
their F10 shots are `shots/f10/shot-20261113-162532` to `163852`. The older VATS questions are for later ("Haven't tested VATS yet").
Runs are in `shots/dumps`, their scripts `shots/work/s1112/batch-195.sh` to `batch-220.sh`.

| # | What the user asked for | F10 | State |
|---|---|---|---|
| 1 | Throw: the grenade "not held properly" | 162532 | Reproduced (thh0): it sat off the palm's edge, the fingers closed in front of it. `[Throw] sHold=0,2,0,0,0,0` in the user's INI seats it in the palm with the fingers round it (thh2); at 3.5 its top shows through the back of the hand (thh3). A seat by the model's bounds' middle was tried and dropped: it moved it further out (thh1) |
| 2 | Throw: the pin pull has no visual. "Can you use the game's own animations?" | | No: the game's grenades are one mesh, pin and all (`GrenadeFrag.nif`, `GrenadeFragProjectile.nif`), its throw pulls no pin, and it has no pin sound but the grenade bouquet trap's. `[Throw] sPinModel`, `sPinHold`, `sPinSound` (off in the repo): a ring (`Clothes\Ring\WornRing.nif`) in the off hand from the pull to the throw, and `TRPGrenadeBouquetTrigger` (Fallout4.esm 1102EC) as it comes out. tpn1 to tpn3 logged both, but no ring shows in their stills: the off hand is a fist, palm down, round it. `Clothes\Ring\WornRing.nif` is skinned (BSSkin) to the body and draws nothing loose, which now logs a warning. `Props\WeddingRing.nif`, a static gold ring about 1.8 cm across, shows at the fist's thumb side at sPinHold 3 (tpn7) and clear of the fist at 14 (tpn8). In the user's INI: the wedding ring, `sPinHold=6,0,0,0,0,0`, `fPinScale=1.5`, the sound; tpn9 (their INI alone) logged the ring and the sound, and the ring shows in the right eye just past the knuckles. At `sPinHold=4,0,0,0,0,0` (tpn10) the fist hides it in both eyes, so 6 is kept |
| 3 | Throw: "With my left hand down, it briefly appeared in my left hand and threw?" | | The user's log has only right-hand summons, none near a throw they didn't make. The user's right grip is `sRightGrip=Melee`, and the game throws the equipped grenade when Melee is held (`fThrowDelay:Controls`, by its name), with its own left-handed throw. Reproduced: gtd5, as the user has it, the grenade in the left hand 0.5 s after the grip, held 2.5 s at the side, is let go. gtd4 with `fThrowDelay:Controls=99` in `[Game] sGameSettings`: a bash and no grenade. In the user's INI |
| 4 | Power armor: the tutorial line was locked to the head | | `[HandHud.Notifications] sOn=body` (4f07fb4) in the user's INI |
| 5 | Power armor in and out: "a strange camera move. See how F4VR handles this" | | FO4VR's strings name no power armor fade (only the game's `fFadeToBlackFadeSeconds:Interface`), so what it does is unverified. `[Camera] fPowerArmorFadeSeconds` (off in the repo) fades the eyes to black as the way in or out starts, holds them black through it and fades back after. pfd1 (0.3): the eyes' mean brightness 110, 29, 0, 0, 0, then 130 at 0.5 s stills from the press; pfd0 (off) never under 129 |
| 6 | XDI: the strafe hand swapped in a conversation | | `[Laser] sStickPlayMenus=DialogueMenu` (02384ca) in the user's INI |
| 7 | Hand HUD in power armor: something left of the ammo count and right of the FC meter | 163852 | "FC 200" ran into the ammo count's box: the label's text field (x 1098, 46 wide for "FC 3", phc0) grows right about 13 units a digit, to about 1170, and the ammo count starts at 1166. The default `sFusionCoreOffset` is now -150,-46 (inferred from the movie's bounds, not seen in a still); the user's INI has no key, so it takes the new default |
| 8 | FallUI's feed still locked to the headset | | The same piece as 4 |
| 9 | The headlamp follows the head left and right but not up and down | | The game sets the light ` PtLight` (PlayerCharacter's niPipboyLight) every frame in the player's `UpdateActor3DPosition` (vtable slot 0x12A, 0x140d7c430, the store at 0x140d7d16b), from a body node level with the ground: found by a hardware write watch (phw0). `[Pipboy] bLightFollowsHead` (off in the repo) hooks that slot and, after the game's copy, turns the light to the head's gaze. An NiMatrix3's rows are its axes and the light shines along row 0: a first try in columns lit nothing (phc8). phc10 (on, in power armor, night, fog off) against phc9 (off): the middle of the view 66 against 40 with the head 20 degrees down, and 79 against 39 at 45 down, where the old lamp lit only above the middle. `[Debug] bDumpLights` logs the light nodes at flipbook frames |
| 10 | The console: a sliver of the world shows, and not everything can be selected | 162735 | The sliver reproduced in the test cell (cst0). The console's box has a soft top edge, 14 rows taking the world from 0.96 to 0.5 of its brightness (cst1, the flat screen against the copy before the UI). `bConsoleNoWorld` knew only the world untouched and the world at `fConsoleShade`, so that band went over as the flat camera's world. `[UI] bConsoleAnyShade` (off in the repo) takes any even darkening from fConsoleShade to none as the backdrop's, black at its own share. cst2: the strip gone, the box fading in over the eye's own world. In the user's INI. What can't be selected is not yet known |
| 11 | Workshop: the beam doesn't interact with the world and is drawn over everything; reuse the laser sight's code | 163135, 163355 | `[Workshop] bPointerBeamAtHand` now casts its own ray along the hand's line (layer 6, as the laser sight's), and the beam ends at its hit. whg6: "663 units to a hit on layer 1", the beam's end on the Ruined House in the still. Not shown against the old code: off (`bPointerBeamAtHand=0`) is not the old way of on, as both ways cast a ray and stop at its hit (Workshop.cpp has done so on the game's eased line since 7981e3e), while the old on put the eased line's length on the hand's line. whb0 (on) and whb1 (off), the hand snapped from the house to the road with stills every 0.05 s, both end on the road within a frame; both runs were by then in the game's hold state ("300 units to the hold distance" from the A press at 12.2 s), so plain pointing is untested. `bPointerBeamDepth` does hide the beam behind near things: whd0 (on) has it cut off at the Pip-Boy arm held in front of it, whd1 (off) draws it over the arm. What the user saw it drawn over is not known |
| 12 | Workshop: nothing is highlighted green or blue under the beam | 163355 | Found and fixed: `[Stereo] iWorldTargetOther` (5a3eb0d, -1 in the repo, 4 in the user's INI). The outline came and went with what was in view, not with a build: whp4 to whp7 (outlined) all stood where the game loaded, with the shiny puddle at Sanctuary in sight (the puddle as what's refractive is inferred: the refraction pass, effect 5, active there is measured), and every unlit run had walked or been moved (wtw10, two modes, no walk: lit; whp8, no two modes, a walk: unlit). The game asked for it in both (the workshop log's highlight bytes, 277d647, the same in whp6 and wtw6), and drew the Wall into its mask in both (whp9, whp10, target 16). The pixel traces (wpt3 to wpt5) show why: the image-space pass tonemaps into target 3, and a last pass then draws 3 into 4, which the game shows: the refraction pass when something refractive is in view, the highlight's outline when not, and in ordinary play with the puddle in view, 4 as 3 (ordt, where the game loads: `[Debug] bDumpTargets` at one frame, 3 and 4 the same to the pixel; a frame with neither pass wasn't dumped), the highlight's outline without it. NGVR took 3, a pass behind, so it lost the outline exactly when nothing refractive was in view to run after it. With the setting each eye's image-space pass, and the scope's, is watched at OMSetRenderTargets and the eye takes whichever of the two it drew into last. whp17 (on) against whp16 (off), moved by setpos from the puddle: the held Wall green and outlined, the placed one outlined, both eyes with borrowing; none off. The user's INI alone, moved the same way: whp18 (bTwoModes off) and wtw11 (on, theirs) both lit, held and placed. The user's own case on their INI, whg22 (whg6's steps): the Ruined House outlined yellow (scrap) in both eyes. The fill along the house's base and roof is blotchy, not checked against the flat game. The puddle in view with it on, whp19: the held Wall outlined red (can't be placed there). A Stealth Boy, sbx1 (on) against sbx0 (off): no difference seen, the gun solid and the arm see-through in both, the stills apart by about what they are before it's used. The recon scope, scy1 against scy0 (rc8's `[Scope] fExitPupil=1000`): the picture in the right eye's lens the same (its mean 75.9 against 75.8), and the scope's own dump apart by what two runs at one setting are (14 against 12 to 15, scw and scx). Every one of these runs ended in 4 in both eyes (the log's change lines), so the fall back to 3 hasn't been seen. Not run: `[Grab] bHighlight` away from the puddle (the same effect, inferred lost the same way and fixed), VATS (the same effect), the loose things (never picked, whg19, whg20) |
| 13 | Workshop: the stats bar is stretched up and down; something cut off, locked to the headset | 163135 | The stats bar sits at the top of its stage and its padded box was cut at the layer's row 0 (whg0: (20 0 1255 64)), but the piece took its height from the uncut box. A piece cut at the layer's edge now takes the shape of what's left (`HandHudLogic.h` `FromPixels`, tested). whg6's still has the bar as a thin strip on the left wrist. No still from before the fix shows the piece |
| 14 | Workshop: the whole body HUD opens for the scrap prompt | 163321 | The prompt is ExamineConfirmMenu over workshop mode, so the panel took the whole layer (whg6). `[UI] sSmallPanelMenus` (empty in the repo): `ExamineConfirmMenu:0.30,0.32,0.40,0.36`, its box (398 239 484 241) on the 1304x736 stage shown from (2 0) to (1278 720), with a margin. whg8: "ExamineConfirmMenu's part alone", u 0.30 to 0.70, v 0.32 to 0.68, and the still shows the prompt alone with the house round it |
| 15 | Shadows: horizontal lines that move with the hands | 162930, 162931 | Not reproduced: sdl0 (bare hands) and sdl1 (a gun) where the user stood. Their floor lines stay at the same rows (679, 748, 758 of 1307) through every hand move. The switches that touch the hands, the depth and the sun's shadows in the user's INI: `[Stereo] bFirstPersonInWorld=1`, `bSunShadowsOnce=1`, `bAmbientOcclusion=1`. sdl2, sdl1 with `bSunShadowsOnce=0` (which changes only the right eye): no lines in either run's last right-eye still or its left-eye stills, the floor stretched to full contrast |

### The 2026-11-14 play test (the user's 13:30 session)

The user's answers to the 16:20 checklist; their F10 shots are `shots/f10/shot-20261114-133043` to `135659`. The fixes below are all off in the repo and on in the user's INI.

Each is a setting with the old behaviour as its default. The batches are `shots/work/s1112/batch-267.sh` to `batch-300.sh`. Commits d8a3991, 423e318, 9366891, e394268, 193ff73, 4e45d18, aabcab7.

| Setting | What it does | Runs |
|---|---|---|
| `[Melee] bGunGripBash=0` | with a gun out (not a swung weapon), the grip's Melee isn't sent, so a gun bashes only by its swing (`[Melee] bGunBash`) | gbg3 (1): PlayerControls gets 'Melee' from the grip; gbg2 (0): "the bash is kept from the game", no 'Melee' reaches the game. gbg0 and gbg1 pressed the grip with the gun put away (the press drew it) and prove nothing |
| `[HandHud.*] sHideWith` | a piece fades out while any menu named there is open: Health and Compass with WorkshopMenu, where the scrap prompt ran into them (F10 1347) | wsh7, wsh9, wsh11 (Health and Compass with WorkshopMenu): both "faded out: a menu of its sHideWith is open"; wsh8, wsh10, wsh12: no such line. The stills don't show the left wrist in either, so the pieces aren't seen gone |
| `[Camera] bPowerArmorHeightHeld` | a held view (sFirstPersonStates, sFollowStates, fPowerArmorTransitionSpeed) keeps the power armor height it began with. On the way out the player is out of the armor on state 9's first frame, so the view fell by fPowerArmorHeightOffset before the fade had darkened it (Q7) | hph2 (0): the still 29 ms after the exit shows the inside of the armor, brightness 132 to 28 in one frame; hph3 (1): the view stays and fades, 132, 114, 88, 70. Both runs went back in afterwards, as the button was held 1.5 s. hph0 and hph1 quit before the exit (QUIT counts from startup) |
| `[Sight] bWorldEndDepth` | the beam's depth test reads a copy of each eye's depth taken as its world ends. When the world is drawn at the eye's size there's no UI depth target, and the game's 3D interface renders clear and draw into the main depth after the world: in power armor its frame, unseen, at 62 to 80 units, broke the beam (F10 1338) | pbk3 (bDepthTest 1): the beam broken; pbk2 (bDepthTest 0): whole. pbk4's dumped depth in the armor holds only that frame, no ground and no gun; pbk6's out of it holds the scene. pbk5 (Body off): still broken. pbk8 (0): broken; pbk7 (1): whole, the depth kept for both eyes |
| `[Sight] bWorldEndDepthOnlyInArmor=1` | with `bWorldEndDepth`, the copy of each eye's depth is taken only in power armor, whose frame the 3D interface draws into the depth after the world (pbk4); out of it the depth holds the world (pbk6). The copy was the whole of the 0.3 ms the user INI's non-AO render keys cost at the user's Sanctuary spot (see "Sanctuary at 15 ms a frame") | sxg1, sxg1b (on, out of the armor): 11.45, 11.45 ms GPU, as sxd1 (`bWorldEndDepth=0`) and against sxf1's 11.75; "read as it is, out of power armor". pbl1 (in the T-60, on): "copied as each eye's world ends", the 10mm hides the beam's start, 118 red pixels (pbk7 117); pbl0 (`bWorldEndDepth=0`): the beam over the gun, 136 (pbk8 138); pbl2 (out of the armor): no copy, the beam from the muzzle into the empty armor ahead, 87 red pixels over pbk6's span (84); pbl3 (out of the armor, `bWorldEndDepthOnlyInArmor=0`, the copy kept): the same 87 over the same span |
| `[HandHud] sOn=enemy`, `[HandHud.EnemyBar]` | the game's enemy health bar (TopCenterGroup_mc.EnemyHealthMeter_mc) over the enemy's head, as FO4VR's world_enemyBar: in VATS over VATS's target, else (`bEnemyGameChoice`, 73f927e, on in the user's INI) over the actor the game itself ranked for the bar, as FO4VR, else over the actor nearest where you look with the bar's name. The game's choice: HUDDataModel (ID 4801904) holds the bar's controller at +0x5C0, whose update (0x140a331f0) ranks three BSTValueEventSinks of a ref handle (handle +8, has +0xC): VATSCommandTargetEvent at +0x00 (rank 0), PlayerAutoAimActorEvent at +0x20 (rank 1, unless the same as the pick), PlayerActivatePickRefEvent at +0x40 (rank 2), the rank at +0xA0. FO4VR (1.2.72, 0x140af3970) ranks the same and adds the actor to its event. The auto-aim actor comes from 0x140da2dd0 (ID 2233942): each actor within fAutoAimMaxDistance (2500) is projected through the world scene graph's camera (ID 2698065, +0x140) and must overlap the middle fAutoAimScreenPercentage of the view (7 in the exe, 6 in the game: `getgs` in egh6, so a game setting the ESM sets; fAutoAimMaxDegrees reads 1); FO4VR's 0x140f7a870 is the same through its scene camera (+0x180) with fAutoAimScreenPercentageVR:VRUI 25, so in both it follows the head (FO4VR's camera following the headset is inferred), and only the after-loop aim line uses the weapon node in FO4VR. egh5/egh4: the test cell's line of 'Raider's, off hung the bar over FE009964 (1.9 degrees from the gaze) while the game chose FE009963, on over FE009963. Not done: the barrel choosing the auto-aim actor (an NGVR extra, FO4VR doesn't), and FO4VR's wider window. The name is the game's HUDEnemyHealthDisplayEvent's, heard by NGVR's own sink on the event's source (the singleton at ID 4802021, its BSTEventSource at +0x10; the sender is ID 2221048, its notify ID 2220923). The event's value is a BSFixedString name, two floats and three flags, with the optional's flag at 0x18, and no actor. FallUI's HUDMenu.swf leaves the bar's text a space, so the text (sEnemyNameElement) is only the fallback. fEnemyUpUnits 45, fEnemyScale 0.6, fEnemyScaleFromUnits 40, fEnemyScalePerUnit 0.003, FO4VR's numbers | ebr1 (VATS): 5.01 m away, 1.19 m across, over the raider. ebr5 (FallUI, by the text): "no actor near is named ' '". ebr6 (by the event): 'raider', the actor 1.8 degrees from the view, the bar over his head in the still |
| `[Prompts] sHiddenHints` `Menu.path@Open` | an element of a menu's movie hidden only while another menu is open, shown again as it closes: `ButtonBarMenu.ButtonBarHolder_mc@VATSMenu` takes VATS's SELECT and CYCLE TARGET out of the view (Q24, F10 1356). They're ButtonBarMenu's, the bar every menu shares, found by `[Debug] bDumpButtonHints` (vhn1) | vhn2 (the entry): gone from the VATS still; vhn3 (none): there. vhn4: hidden as VATS opened, shown again as it closed (4e45d18) |
| `[Throw] sPinParts` | per model, a box in its units: at the pull the model's parts wholly inside it (the frag grenade's ring and pin) go onto the off hand's bone where they were, the rest stays in the throwing hand; no asset. Default empty; the frag grenade's is `Weapons\Grenade\GrenadeFrag.nif|-3,1.9,-1,-0.6,4.7,0.9` (Q2: the wedding ring floated) | tpp6 (on): the grenade's wire ring and pin by the left hand, turning with it; tpp7 (off): the wedding ring; tpp8 the same build trimmed (aabcab7) |

Also from the play test:
- `[Throw] fStrength` was already the multiplier; 1.5 in the user's INI. FO4VR's fMinThrowVelocity:VR (0.2) is read only through its setting object (no direct read in its code was found), so its throw scale wasn't taken.
- The container's item in the sky (F10 1330): the game's striped copy, at the same place in both eyes (no depth) and under the panel. Not the game's draws of target 45 into the UI's layer: imc2's trace (`[Debug] bTraceUiBinds` now logs what each draw reads) found two, and leaving both out (imc3) changed nothing against imc4. Found and fixed: the game draws the item into render target 4 at its flat-screen place, and with `iWorldTargetOther=4` the eyes took 4 when the image-space pass ended there (imc6 has it, imc5 without iWorldTargetOther doesn't). `[Stereo] sWorldTargetOnlyMenus` (6deb835, empty in the repo, `ContainerMenu,BarterMenu,PipboyMenu` in the user's INI) keeps iWorldTarget while a listed menu is open: imc7 (listed) has no ghost, imc8 (empty) does. The same cause made the power armor Pip-Boy's page show flat and head-locked in the right eye, with a ghost of the Vault Boy (taken to be F10 1337's doubled list, inferred from the look): pai2 (empty) has both, pai1 (listed) neither (`shots/work/s1112/batch-311.sh`, `pam2.sh`). Only STAT was on show: the right grip at 28 s didn't change the tab, so INV's item in power armor is untested.
- Log history: the dummies planted in batch-267 survived, and lsk3 (the old log kept) rotated as it should: NGVR.log to NGVR.1.log, NGVR.1.log to NGVR.2.log. The user's two logs of 13:42 and 13:52 weren't there at 14:09; the cause isn't known. `withini.sh` keeps the user's logs before each run.
- The window's title bar: `Fallout4Prefs.ini` was made again since 2026-11-04 (new Bethesda.net IDs, another quality preset), with `bBorderless=1`. Set back to 0 on 2026-11-14 (one byte; the file before is `shots/work/Fallout4Prefs.before-1114-borderless.ini`). `tools/prefs.py` turned the file's CRLF into LF on every set; fixed (247adba).
- The shadow lines (Q17, F10 1345; first reported 2026-11-11 as "a horizontal line coming out of the right hand which changes the shadows"): borrowing's near plane in the game's AO. `[Stereo] bBorrowAoDepth` (0 in the repo, 1 in the user's INI since 2026-11-14), 3a7d284. Batches 293 to 300.
  - The AO. `ImageSpaceEffectScalableAmbientObscuranceCS`, Render at vtable slot 1 (0x14220d540 in 1.11.240), its UpdateParams at slot 9 (0x14220cff0). In the right eye's `s4130` stage it is five compute dispatches (`[Debug] bTracePasses` now logs each dispatch's group counts and first UAV and SRV, a1e219f): camera Z at full size from the main depth, mips, the raw AO at half size, a horizontal blur in groups 960 wide and a vertical one in groups 540 tall. Its sizes come from the render target manager (+0x20, +0x24: 1307x1307 here, the eye's, not the window's) and its frustum and clip numbers from the camera state. It keeps a 0/1 counter at +0x110 that picks between two sets of passes each call, not looked into further.
  - Ruled out: the blur's tile seams (aos0 at the user's 2336 eye, the left eye: the AO's share flat across row 1080 and column 1920); the window's 1208 rows (the line in the 11-13 mirrors moved between rows 369 and 384: it is the floor slab's seam). Not tested: the near plane (aol2, `fNearUnits=0`, was a daylight still with no AO-off control). Not looked at: the `setup` stage's dispatch, which also reads the main depth in the right eye.
  - The cause. Borrowing sets the right eye's depth to the near plane at every borrowed pixel so its world draws skip them, and the depth bounds test makes its full-screen passes skip them too. A compute pass can't be masked, so the AO read a wall right in front of the eye beside every pixel the right eye drew itself: those round the hands and gun came out darker, with a thin line along the zone's straight top and bottom. abr1 against abr0 (night, the lamp on, `sao off` and `sao on` in one run, both eyes' stills): with borrowing, the right eye's AO share has one-row steps of 0.075 (row 458) and 0.12 (row 639) and its gun 0.84 against 0.95 without; without borrowing no step past 0.013. The left eye is flat at those rows, so here it is the right eye only; the user said both.
  - The fix. While the AO's Render runs in the right eye, the depth bounds test is off and a full-screen draw writes the borrowed depth (`g_borrowed`, the mask's own record) into the borrowed pixels, depth only, the stencil untouched; after it, the near plane goes back, as the mask left it. The compute stage's resource views go back after each draw, since binding the depth to write unbinds them and the game caches its binds. abf2 and abf3 (on) against abf0 (off): steps of 0.014 and 0.009, and 0.020 and 0.012, against 0.086 and 0.143. The light drifted darker through these runs, so the area is taken against the left eye's share: the right eye's gun 0.99 of it with the fix, as without borrowing (abr0), against 0.87 without the fix (abf0, abr1). abf1 (on) didn't draw the gun (weapon state 0) but already had steps of 0.013 and 0.007. The right eye's `s4130` shows the two draws inside it. The near plane is back for the lights: agp1 (the user's INI, the fix on, "reads the borrowed depth" logged) against agp0 (off), `[Debug] bTraceGpu`, the right eye's `lights` 0.61 ms on the GPU in both against the left eye's 1.14. The fix costs the right eye's `s4130` 0.05 ms (0.20 against 0.15). The user's 13:45 quest shots fit it without proving it: the right lens 10 to 18% darker than the left round the gun, the whole lens under 2%.
- Smoke turning with the head's roll: fixed as `[Stereo] bUprightParticles` (0 in the repo, 1 in the user's INI since 2026-11-14). The game draws a particle system (NiParticles, geometry type 1: the type byte is written 1 at 0x1416db073 and 0x1416db2d6, taken to be its constructors, not decompiled) from the draw by geometry type (2318696, 0x14221f080), whose case 1 maps 64 bytes a sprite and calls the corner builder (2277107, 0x14182f490; its only caller, at +0xD5). The builder reads the view's up and right from the renderer's state (the thread's context at TLS +0xB20, `_tls_index` 2787938, else the global 2704428; CommonLibF4's `ViewData` at shadow state +0x6D0, so +0x2260 up and +0x2270 right), turns them into the system's own space and writes each sprite's four corners as halves. A vertex shader taken to be the effect shader's particle one (its header's technique word 0x85 has the 0x80 bit the effect shader's particle path tests, and its inputs fit; the link isn't read), disassembled with vkd3d-compiler from `Fallout4 - Shaders.ba2`, only multiplies those corners by the object's matrix (cb2), so the facing is all the CPU's. The hook swaps that pair for the level one (`ParticlesLogic.h`: world up less its part along the view, the right from the view and it, the game's own back within 0.90 to 0.98 of straight up or down) around that one call and restores it. `[Debug] bLogParticleAxes` logs the pair read and given, and the first three sprites' first edges from the builder's output turned to the world, as angles from the level up. Proof at the consumer, smoke (FXFireMedSmokey01, 1DA026) frozen by `sgtm 0.001` and the head rolled 30 degrees right (batch-318): ck1 (off) 90.0 for all three before the roll and 120.0 after; ck2 (on) 90.0 throughout. In batch-313 (head 10 down) the pair at that roll was up 0.460 -0.247 0.853, right 0.551 -0.674 -0.492, and the level one handed in its place 0.123 0.123 0.985 and 0.707 -0.707 0, the same as with the head level. Stills don't show it: the smoke puffs are round, and turning the rolled still back to line up with the level one matched the smoke no better on than off (sk2, sk3 against sk4, sk5, batch-316 and 317). FXFireMed01's flame itself turned with the world in both fz1 (off) and fz3, fz4 (on), 30 to 32 degrees against the picture's 34: it isn't drawn by this builder (a mesh, taken to be upright already; not read). QASmoke has no particle systems (no builder calls after its load, batch-312). Not covered and not looked at: the draw's two early exits (+0x20 and +0x28), rain and snow (`BSParticleShader`), billboard nodes, strip particles (type 2, which that draw skips). Not checked on the headset.
- Q11, the console's pick on Codsworth (checklist point 22, the user, 2026-11-14 evening: "yes, I pointed at codsworth, as the F10 shows"). F10 133913 shows it worked: the console's history has `prid 0001CA7D` nine times, then `zap` ("Script command "zap" not found": no such command in Fallout 4), `kill`, and three more prids, and the label at the top right is the game's own "'' (0001ca7d)[EP]", as cpk7 and cpk8 had. So the beam selected him each time (measured, from the still). Why `kill` did nothing visible is inferred, not read: Codsworth is essential, so the game doesn't let him die. Nothing to fix in NGVR found.
- The power armor hang (13:40 in the play test, the 10mm drawn 1.4 s before the way in at fPowerArmorTransitionSpeed 8): not reproduced. pdh1 to pdh3 drew the 10mm (weapon state 3) 1.3 s before the T-60's activation at speed 8, and pdh0 at speed 1; each went in and out of state 9 (1.07 s at speed 8). The play test's log line about the weapon's physics bodies wasn't seen in those runs, so its condition may not have been met.
- The grenade on the back of the hand (Q1, F10 1333): reproduced in tpq1 (batch-274), with the right hand palm down (roll -90) and palm up (roll 90). The grenade does turn with the hand. Its long axis, the model's y with the fuse at +y, lies along the hand bone's y, which points out of the back of the hand (the palm is -y, `grab::PalmNormal`). The user INI's sHold y 2 of 2026-11-13 moved it the wrong way: its middle sat 0.8 units off the bone with a 5 unit radius, so the fuse and lever came through the back of the hand. tsh1 (y 0) still showed the tip; tsh2 (y -2) cleared it, standing the grenade on its fuse in the palm. tsh3 and tsh4 turned it 90 degrees about the hand's length to lie across the palm; tsh5 (`0,-2,0,90,180,0`) also turned it 180 about its own axis so the lever lies under the palm, but with the fuse by the little finger (the thumb pad is on the right of the palm-up right hand). tsh6 (`0,-2,0,-90,180,0`) has the fuse by the thumb, nothing through the back. tps1 (tsh5's) and tps2 (tsh6's): the pin pull still works (the pin found at 2.6 and 2.0 cm, the parts on the left hand, the geometry put back), tps2 thrown at 8.5 m/s. tsh6's seat is in the user's INI since 2026-11-14; the repo's default stays 0. sHold isn't mirrored for the left hand.
- The new seat beyond the frag grenade in the right hand (batch-288 to 291, all from the user INI). tsg1, batch-207's palm-in view (thh2's): the grenade in the palm, the fingers behind it, where thh2 had it through the hand. tsl1, left-handed, with tsh5's seat: across the left palm, the fuse toward the thumb side; palm down the Pip-Boy hides the hand. With tsh6's seat the left hand is unseen. tsb1, the baseball grenade: in the palm, nothing through the back. The molotov stood out of the palm with it (tsm1) and lay out of the back of the hand with the old y 2 (tsm0). So `[Throw] sHoldModels` (new, empty in the repo): model|hold entries that take sHold's place for that model. The molotov's bottle runs along its own z from its base, so unturned it lies across the hand: `Weapons\Grenade\MolotovCocktail.nif|0,-2,-13,0,0,0` holds it round its middle (tsm3; tsm2 turned 90 put it 26 units beside the hand). The held copy's root is set to the hold, dropping the model root's own turn (the molotov's NiNode turns it 90 degrees about x), but the middle used for the fingers, the pin's reach and the throw's start came from the loaded model's bound with that turn in it: 14 units off the bottle in tsm3. It's taken out now (tmv1: the middle on the hand, the off hand at 0.4 cm, thrown at 8.9 m/s from the user INI). In the user's INI since 2026-11-14.
- `[Throw] sPinParts` over whole runs (batch-283, 284): tpr1 threw two frag grenades in one run, each split at the pull and put back at the throw ("the original's geometry put back on 2 shapes", a log line added for it); tpq2 cooked one off in the hand, put back the same. Equipping a pistol by console 0.9 s after the pull didn't take the grenade out of the hand, so that path isn't tried. Each run's crash log is the quit's GetMusicType. Only the frag grenade has a box: the baseball grenade's model has a ring part like it (168 vertices at x -3.2 to -1.1, y 2.2 to 4.0), untried; the pulse, plasma, cryo and Nuka grenades show none, so they keep sPinModel.
- `[Throw] sPinParts`: the frag grenade is one BSTriShape, but its ring (123 vertices) and pin (64) are parts touching nothing else (read from GrenadeFrag.nif with a scratch script). At the pull the parts inside the box become a copy of the shape with an index buffer of its own (the vertex buffer stays the original's), on the off hand's bone where they were, and the rest another copy in the original's place. The renderer's own CreateTriShape (BSShaderResourceManager's vtable slot 1, checked against the exe) never returned, from the camera's update or from an F4SE task (tpp2, tpp3: the game stopped, no crash log). The held copy's world place isn't kept, so the pin's place comes from hands::WorldHand and the local chain (tpp4 put it 40 units off).

### The 2026-11-14 night play test (the user's 22:51 session; F10 225321 to 225712)

| Item | What it was | Fix, and the proof |
|---|---|---|
| Lines on the weapons bench's lockers, right eye only (F10 225328) | Borrowing. The AO's compute pass (`s4130`) reads the linear depth, the G-buffer normals (slot 20), its last result and the motion vectors (slot 29); lk31's trace lists every SRV now. `bBorrowAoDepth` gave it the borrowed depth, but nothing drew normals at borrowed pixels, so the raw half-size AO (slot 48 or 49, the eyes taking one each) was dark at every borrowed pixel: 165 against the left eye's 220 (lk30). Its two blurs spread that 3 half-size rows into the right eye's own pixels | `[Stereo] bBorrowAoNormals` (05d530f; repo 0, user INI 1). Measured at the lockers (`AT "-752 -195"`, pitch -35, `fBorrowNearMetres=1.8`, the boundary at row 522): the right eye's worst 6-row band against no borrowing -0.78 with it (lk32), -5.04 without (lk33); the seam's rows +0.8 and 0.0 against -8.5 and -6.3 (lk34 the reference) |
| Workbench and loot prompts far away (F10 225602) | The view caster's pick takes the player's collision group, not a layer (`g_pickLayer` in `Hands.cpp`); the loot piece's ray used it as a layer and hit under the test cell's floor | `[HandHud] iTargetLayer` (086643d; user INI 8). tly1 reproduced it, tly3 fixed |
| VATS float too big (F10 2254) | Settings | User INI `fFloatScale=0.4`, `fFloatScalePerUnit=0.002` |
| The console's label shows `''` | The game's own: the flat game shows `''` for a picked NPC too (cnl2, `bHarnessOnly=1`, Sturges) | Nothing to fix |
| The container's item over the list (F10 2256) | Reproduced with a Fat Man (ci9). Inferred: the item is framed for the eye's near-square size, so it's about 1.6 times as big against the menu's 16:9 stage | Open. `bShowInventory3D:Interface=0` in `[Game] sGameSettings` hides it; `PosScale`, `ScreenPosX/Y` and `BoundRadiusMult` changed nothing |
| Shots making a growing "freaking out" effect | Not reproduced with 10mm arm shots in VATS (gor1) | Open |

How the seam was narrowed down (batches 321 to 339): it showed only with AO on (lk20 against lk21: no difference with AO off), only in the right eye's own rows just under the borrowed ones, about 6 rows deep. The borrowed depth matched the eye's own (the median difference 0.06 units across the seam, no step in its second difference: `eye1-aodepth.raw`, new with `bDumpDepth`). Leaving the filled depth in after the AO (`[Debug] bBorrowAoKeepFill`, lk26) kept the dip, so it came from inside the AO. `bDumpDepth` now also writes each eye's half-size targets as the AO leaves them (`ao-eyeN-rtK.bmp`), which showed it dark before its blurs.

The AO's history, 2026-11-15 (`[Stereo] bAoOwnHistory`, a9fdb3d; repo 0, user INI 1, set by the user). The AO's Render steps a count at +0x110 of the effect, wrapping at 2 (0x14220d58b); the count picks passes 5 and 7 or 6 and 8, which swap slots 48 and 49, so one is written and the other read back as its history. Two Renders a frame gave each eye the same way round every frame, and so each eye's history was the other eye's result, reprojected by its own motion vectors (`bPerEyeTemporal`). The user saw it as a hand-shaped shadow in the left eye where the right eye saw the hand (F10 103949; AO off took it away). With it, each eye keeps its own copy of both slots and its own count, put back before its Render and taken after.

| Run | Left eye's AO (rt28) against the reference, mean per texel | Sharpness over the lockers | Measured or inferred |
|---|---|---|---|
| gref1, `[Debug] bAoLeftEyeOnly` (the right eye's AO not run, so the left eye's runs once a frame as in the flat game) | 0 | 0.97 | measured |
| gref2, the same again | 0.63 | 0.97 | measured |
| gch1 and gch6, bAoOwnHistory | 0.56, 0.79 | 0.95, 0.97 | measured |
| gch3, the shared history | 6.42 | 3.43 | measured |

The eyes against each other (rt28, the mean of the AO less its 9-texel box blur, so fine detail; the views differ, so per texel they can't be compared): gch1 and gch6, own history, the left eye 0.81 and the right 0.77 and 0.79; the reference (gref1, gref2, left only) 0.81; gch3, shared, 1.96 and 1.63. The right eye's AO is 1.5 levels of 255 lighter on average in every run, shared or not (241.5 against 240.0). Measured.

So the game's own AO is soft and steadied over frames; the shared history made it sharp and noisy, with the other eye's shapes in it (gch3's right eye: a hand's outline in the still against gch2). The user's report with it on, 2026-11-15 11:21 (F10 112134 to 112144): the softening differs between the eyes and changes over time, and a "hole" under the chain on the leftmost locker, where the left eye sees the chain, which moves with the hand. Not reproduced at that F10's where line: with it, borrowing changes the right eye's picture by 0.85 a pixel and the left's by 0.50 (gch1 against gch2, borrowing off). Not tried: a moving head, and a moving hand at the chain. `bStereo=0` draws no world in the window or the stills, so it can't be a reference.

The arms and weapon left out of the AO, 2026-11-15 (`[Stereo] iAoFirstPerson`, 0955aec; repo 0, user INI 1). The user asked whether they could be. The G-buffer (FUN_1421f38b0) draws the first person's group (accumulator 0x143e62330, from its own camera) before the world's (0x143e62328), so with no z-prepass the depth after its last call (0x1421f3bdc, FUN_1421d6010) holds the first person alone. `AoHands.cpp` copies it there. In the AO's Render hook, a draw tests that depth against the depth then (less or equal, not written) into an R8 mask: it passes where the first person is still what's seen, not where the world was drawn nearer since (`bFirstPersonInWorld`). The masked pixels get the far plane while the AO runs and their depth back after. With the z-prepass on the world's depth is there first, so the setting logs that it's off. The world behind the hands is never drawn, so nothing can give the AO what's there: round a hand the world stays lighter than with no hand, as in the flat game's own depth range.

The lockers (F10 112134's place, `shots/work/s1112/batch-399.sh` to `batch-403.sh`). The AO is slot 48's red at half size; the hand mask is where the depth differs from the run with both hands behind the head (aoc3, agg0); "lighter" is against that run, in levels of 255. Rings are in half-size pixels from the first person's edge.

| Run | What | First person's own AO | Ring 2 to 4: mean, darker by 10+, lighter by 10+ | Measured or inferred |
|---|---|---|---|---|
| aoh2 | bare hands, off | 244 (left), 244 (right) | +2.6, 6%, 15% (left); +4.0, 8%, 21% (right) | measured |
| aoi1 | the same, on (the mask) | 254.5, 254.7 | +4.3, 4%, 20%; +6.0, 5%, 27% | measured |
| aoc2 | off, `bFirstPersonInWorld=0` | 249, 240 | +4.4; +6.2 (the mean only) | measured |
| agg2, agg1 | the hunting rifle levelled at the lockers, off and on; right eye (agg0's left eye was noisy) | 237.3, 254.6 | +0.1, 9%, 9%; +4.2, 5%, 21% | measured |
| ags2, ags1 | the same, the gun hand swaying 6 degrees | 236.7, 252.5 | +0.5; +4.3 | measured |
| agf2, agf1 | the rifle, `bFirstPersonInWorld=0`, off and on | 245.0, 251.9 | +3.1, +3.1 | measured |

- The depth after the AO is the game's: at the first-person pixels aoi1 differs from aoh2 by a median of 6e-5, run-to-run noise, and as few of them are at the far plane (61 and 74 against 60 and 93).
- Moving: with the hand swaying, the AO's speckle where its history fails (a texel off its 3x3 mean by more than 20) moves from the gun to the world it has just uncovered: 0.46% of the gun and 1.43% of the ring 2 to 12 on, against 2.54% and 0.31% off; 0.66% against 0.68% of the whole eye.
- Cost at the user's eye size (2144 x 2337, `bTraceGpu` with `bTraceStages`): the copy after the group 0.08 ms an eye; `s4130` 0.27 and 0.39 against 0.18 and 0.31 off (agt5, agt4); the world 1.13 and 1.45 against 0.95 and 1.28. The first build copied the whole depth before the AO and back after it: `s4130` 0.39 and 0.52 (agt3).
- The dark patch on the drill press beside the left forearm (aoc1 against aoc3) is the same on and off, so it isn't the first person's; its cause isn't known.
- The finished picture (`eyeN-colour.bmp`): on less off, the first person +2.3 and +2.4 (aoi1 against aoh2) and +3.4 and +3.2 (agg1 against agg2) levels, the ring 2 to 12 under +0.4, the rest of the eye within 0.05 with no pixel past 8. Two runs off (aoh2, aoc1) differ by 0.02 on the first person.
- Nothing after the AO reads its linear depth (slot 39), so no later pass sees the hands as sky: `bTracePasses` now lists the targets each stage's pixel shaders read (96b20ba), and in aop1 lights read 20 22 24 70, composite 20 22 23 24 28 57 58 59, forward 23 28 59, image-space 3 4 14 15 17 18 24 28 36 37 59 64 to 70. 28 is the AO's result.
- The world nearer than the gun: the player 25 units nearer the lockers, the rifle levelled through them (agx1 on, agx3 off, the same rifle; agx2 drew another variant). The depth after differs at 0.04% of pixels and the picture at 0.06%, so the mark test leaves the locker over the gun alone.
- The scope's own world render (agc1 on, agc2 off, the rifle's scope at the eye, 1800 scope renders): the scope picture the same within frame-to-frame noise, under 0.4% of pixels past 16; the on/off line logged twice, at load and when the world came up. It's capped at 6 lines (49e4384).
- Not built: the world's depth carried in under the hands from round them, so the AO round a hand would be closer to the no-hands run.
- Open: agg0's left-eye AO (the hands behind the head, the setting off) was speckled all over, unlike every other run.

`[Debug] bWhereOnF10` (b9c6c13; user INI 1): an F10 press with the game's window holding the keyboard logs where the player is (cell, place, heading, game hour, weather, weapon, power armor, menus, head and controllers), and a "where: again" line with the startup and loaded commands and the `sFakeInput` entries (`Hy`, `Hp`, `LA`, `RA`) that put the moment back. `WhereLogic.h` turns the poses back into those entries (`tests/WhereTests.cpp`); the console's `ngvr.where` logs the same. wa1 replayed one and matched it.

The weapons bench's gun fixed to the head (the user's play test, 2026-11-15 11:51, F10 115136 and 115137). The user's log has both eyes on render target 4 for the whole visit: the same cause as the container's item (above), the game drawing the bench's weapon into 4 at its flat-screen place. `shots/work/wbench.sh` (a bench placed at Sanctuary, activated, A for Modify at 14 s, the head turned 25 degrees left at 19 s, batch-380): wbz3 (the user's INI) has a second rifle that stays where the head looks while the panel and its copy move; wbz4, ExamineMenu added to `sWorldTargetOnlyMenus`, has only the panel's copy. With the head still (wbz1, wbz2, batch-379) the two overlap and can't be told apart. Doc 5892b17; the user's INI set with the `examine` edit.

The hands and gun gone after the bench and a recon scope (the same play test, F10 115213 to 115250; open). The user fitted the recon scope to the 10mm at the bench, left, drew, and the gun and hands were gone, the scope's picture floating where the eyepiece was, through weapon changes. The user's pause traces have the first person's root culled in camera state 0 with the hands placed (11:52:36, after a Pip-Boy). Nothing in NGVR culls that root except the scope's render, which hides it and puts back what it found. Not reproduced. (2026-11-17: the floating picture with no gun is what a scope's render left the scoped eye when the first person was culled with the scope's frustum, fixed by `[Stereo] bFirstPersonOwnFrustum`, beb1166; that this was the user's case is inferred.)

| Run | What | First person afterwards | Measured or inferred |
|---|---|---|---|
| rlh3 | no bench, the hunting rifle with the recon scope (148415) drawn | shown | measured |
| rlh4, rlh5 | a bench at Sanctuary opened and left, the scope attached before or inside it | shown | measured |
| rls3, rls4 | the user's recipe (`shots/work/scb2.sh`): test cell, the 10mm, its recon scope 184C59 attached inside a bench, drawn 0.5 s after first person, looked through | shown | measured |

The new log line (8e7f232) has the game showing the first person on the same frame the camera's state becomes 0, in all 19 returns from a bench in the harness (rbc1, batch-386: twelve visits in one run at the user's eye size, 2144 x 2337; its exits came late, so the gun wasn't drawn between visits and the scope didn't render). That the user's was shown at 11:52:00.774, a second before the scope's first render, is inferred from that: their log has no line for it. If so, the scope's put-back can't have caught a hidden root there. rls4 did log another thread showing the body during the scope's render, so these writes do run alongside it. The first person's every change of cull is now logged with the camera's and weapon's states, for the user's next session.

No enemy marked through the recon scope at the test cell: the recon spell needs a target hostile to the player (rc4, rc5), and rhq1 (batch-385) has the nearest range figure (FE009962) and the raider FE009963 both alive and `IsHostileToActor 0`. A hostile raider (1B498C) is what rc15 marked.

### The overnight queue of 2026-11-14 (curve, wrist, favourites, the HUD's look)

The user's order: the AO seam (above, `bBorrowAoNormals`), the curved UI, an F4VR-style wrist Pip-Boy, PALM's outer ring as the favourites with the Pip-Boy's favouriting on a wheel, then PALM in the game's look. All off in the repo.

| Setting | What it does | Proof |
|---|---|---|
| `[UI] fPanelCurve` (cc84df9) | The panel bent round an upright line on your side, its edges towards you: 1 round the head, 0.5 round a line twice as far. Drawn in 3-degree strips; the laser meets the cylinder's inside (`UiLogic.h` `HitPanel`), and `SubPanel` keeps the console's part on the curve | cuv1 to cuv4: the laser 25 degrees right met u 0.826 flat, 0.804 at 1, 0.811 at 0.5; the console's panel curved in its frame |
| `[Pipboy] fWristGrow` and its four (ac03520) | On the wrist, the screen grows as you bring it into view: looked at and facing you within `fWristGrowNearDegrees`, none past `fWristGrowFarDegrees`; `fWristGrowToEye` brings it nearer too | wgr1 to wgr3: about twice the size looked at, back to 0.200 m turned 60 degrees away |
| `[Quick]` Favourites section (593f0fc) | The game's twelve quick keys as the wheel's ring, each where its arm of the cross puts it; choosing one is `FavoritesManager::UseQuickkeyItem` | qfw7: the rifle at Right 1, used, drawn (answered true) |
| `[Quick] bFavouriteWheel` (593f0fc) | The Pip-Boy's favourites cross is replaced by the wheel on Favourites alone; the pick goes to the inventory page as `QuickkeyN` | qfw7 with it, qfw8 without (the game's cross in the still) |
| `[Quick] bHudStyle`, `fHudStyleBackground` (9e339d6) | The wheel and the workshop palette in the HUD's colour on dark glass; the pointed-at slot a bar of that colour with black words | qhs2 against qhs0 (qhs1 had the lit slots at 20% of the colour, which let the world through and washed out their words; now a dark tint at the glass's opacity) |

How the cross is seen: `Pipboy_InvPage.ShowHotkeys` gives the stage's focus to `_FavoritesMenu.Cross_mc`, so `Quick.cpp` `LookAtCross` reads `stage.focus` ten times a second on the UI thread, and walks up to the page (the parent with `List_mc`). The page's own functions are private to the SWF: `Invoke` of `onFavButtonPress` or `ShowHotkeys` fails (qfw5). Its public `ProcessUserEvent` passes everything to the cross while it shows (`QuickkeyN` picks and presses key N - 1, `Cancel` hides it) and, while it doesn't, `RShoulder` released calls `onFavButtonPress`, which is what `ngvr.favcross` sends. The cross's index is the quick key's: FS_LEFT_3 0 to FS_DOWN_3 11, as `FAVORITE_SLOT`.

`UseQuickkeyItem` (0x141047ba0) finds the key's item through a list of the inventory interface's handles, not the stacks' `ExtraFavorite`: a console-made favourite (`ngvr.fav`) shows on the wheel but the game's use of it answered false (qfv3). Favourite through the Pip-Boy for a usable key.

The fake input's `RQ<u>,<v>` aims at a point of the panel. The panel's u and v aren't the Pip-Boy movie's: on the user's projected Pip-Boy, the movie's screen u is about 1.67 u - 0.34 and v about 1.16 v - 0.01 (pqc1's two hits); INV is at RQ 0.41,0.089.

The way in: RB from a controller never opened the cross in the harness (qfw1 the right grip, as Melee; qfw2 the left grip as RB; qfr1 and qfr3 left B as RB), while pad X did reach the same page (qfr2 dropped the rifle) and the game's pad map has RShoulder on 0x200 beside XButton's 0x4000 (qfr4, `bLogInputEvents` now logs every context's pad map). Not found why. So with `bFavouriteWheel` the quick menu's own click (`sOpen`), which does nothing in a game menu and never reaches the game, sends the inventory page RShoulder itself (`quick::OpenFavouritesCross`, also what `ngvr.favcross` calls): qfo1 opened the cross and the wheel with it, Right 1 went to the rifle and the key then drew it; qfo0, off, the click did nothing. It looks for the inventory page by its own clips (`List_mc`, `ItemCard_mc`, `ComponentList_mc`), on show, with an item picked.

The way out: the wheel's Cancel (qfc1) and right B (qfc2) send the page Cancel: the cross goes, the Pip-Boy stays on INV, and a second favouriting in the same visit works.

The night play test's leftovers, 2026-11-15: barter opens with `showbartermenu` on a selected NPC (bar2, Sturges) and draws curved with the laser on it, but both lists looked empty with a non-vendor. The flat game shows the same (barf1, `bHarnessOnly=1`: FallUI's barter, both lists empty, 500 caps and 0 of 210 weight), so that's the setup, not NGVR; a real vendor is still to try. The gore stretch: gor2 and gor3 never hit a body (gor2 fired into the road, the gun unlevelled; in gor3 `ngvr.prid actor` picked Codsworth, a robot, and the raider was already dead). gor4, gor1's dummy out of VATS with the gun levelled: five shots landed round the dummy 9 m off (puffs on the wall beside it, the shot log 2 to 17 cm off the barrel's line) and nothing stretched or grew; whether any hit the dummy itself isn't shown. It needs the user's F10 with `bWhereOnF10`'s lines. The container's item: still only `bShowInventory3D=0` to hide it.

`fPanelCurve` beyond the Pip-Boy: the container menu works curved (ccv1 against ccv0: the laser's u 0.734 against 0.744 at the same aim; at 1 it spans about 92 degrees against 77 flat, so it reads bigger). The workshop row isn't on the panel (wcv3 against wcv2: the same), so the curve doesn't touch it.

### FallUI (not NGVR's; in the user's game since 2026-11-12)

The user, 2026-11-12: "find the three FallUI mods ..., install them, and see if that causes any issues. Ideally, as with XDI, it should work generically rather than needing specific modifications for the mod, but if that's not possible, that's OK, as long as it works with and without." FallUI - HUD 1.7.1 (Nexus 51813), FallUI - Inventory 2.2.1 (48758) and FIS 2.1 (60580), all SWFs, Papyrus and MCM files, no DLL and no plugin (FIS's Light sorting needs none). `shots/work/fallui/install.sh` puts them in as their FOMODs' defaults would (HUD: main, the Workshop and PromptMenu addons; Inventory: main, Pip-Boy FX on) and lists the 63 files in `manifest.txt`. It also adds `[Archive] bInvalidateOlderFiles=1` and `sResourceDataDirsFinal=` to `Fallout4Custom.ini`, as FallUI's readme asks, after copying the INI to `Fallout4Custom.ini.before-fallui`. `uninstall.sh` takes out exactly the manifest's files and those two lines. Nothing of FallUI is in the repo.

**One thing broke, generically fixed: the compass took the whole HUD to the wrist.** FallUI's `HUDMenu.swf` keeps the game's names, so every hand piece is found. But it adds `FallUiHUD_coverAllFix` inside `BottomCenterGroup_mc.CompassWidget_mc.CompassBar_mc`: a transparent Shape over the whole stage. `getBounds` on the compass then gives 0 0 1280 720, and the `Compass` piece cut the whole layer to the left wrist (`fu1l`: "Compass is at (0 0 1304 736) in the layer"). Now `[HandHud] bSkipStageCovers` (on): when an element's bounds cover 90 % or more of the stage each way, it's measured as the union of its children's, to a depth of 8, and a Shape with no children counts as nothing (`ElementBounds`, `CoversStage` in `HandHudLogic.h`, tested). It logs once per element: "Compass.BottomCenterGroup_mc.CompassWidget_mc covers the whole stage (-0 0 1280 720); measured without its covering parts: (459 572 361 119)".

| Run | FallUI | Setting | Compass piece in the layer | Measured or inferred |
|---|---|---|---|---|
| `fu1l` | in | before the setting | 0 0 1304 736, the whole HUD on the wrist | measured |
| `fu1h` | in | on | 461 579 380 133, the compass alone | measured |
| `fu0h` | out | on | 463 579 379 133; no "covers" line | measured |

**The rest works with it in and out**, on the fake headset with the user's INI:

| What | With FallUI | Without | Runs | Measured or inferred |
|---|---|---|---|---|
| Pip-Boy STAT page and map marker | the same tabs, plus FallUI's date box | the game's | `fu1p`, `fu0p` | measured |
| A container's menu (Sturges's inventory by `openactorcontainer 1`) | FallUI's two lists and stats on the panel, the laser on it; B closed it | the game's | `fu1c4`, `fu0c4` | measured |
| Workshop mode | starts; the row on the left hand in FallUI's larger style; `WorkshopStats` 20 0 1255 64 against 20 26 1255 38, `WorkshopItem` 604 high against 401 | the game's | `fu1w2`, `fu0w2` | measured |
| The INV page | the laser's click on INV (aimed at panel u 0.414) opens it and gives the keyboard's focus to its list; FallUI's columns (DMG, DPS, WT, VAL, V/W), its stats box and button row, an icon before the item's name; the laser moves over it | the game's, as in every play test before FallUI | `fu1i4` | measured with FallUI; without, from earlier play tests |

FIS's sorting is not checked: the test inventory has one gun, so there is nothing to sort, and whether the icon is FIS's tag is inferred. The first INV tries (`fu1i2`, `fu1i3`) hit STAT: the Pip-Boy's movie sits left of the panel's middle, so INV at the screen's u 0.36 is the panel's u 0.41.

Not run: BarterMenu, PromptMenu ("Hold to open Workshop"), FallUI's MCM pages through MCM itself (MCM isn't installed; NGVR's MCM tab sets them, see its section), the headset.

Harness notes: `ngvr.pickup` on a container takes its things rather than opening it, so a container's menu comes from `openactorcontainer 1` on a selected actor. `player.placeatme 19FDA 1 300 0` (with a distance) placed nobody in `fu1c3`; the plain `player.placeatme 19FDA 1` works.

**FallUI - Icon Library, installed 2026-11-13** from the user's download (`shots/work/fallui/install-icons.sh`, 9 files; `uninstall-icons.sh` takes them out). Without it FallUI draws an [X] box for each category tab and item icon.

| Run | Icon Library | Sturges's container menu | Measured or inferred |
|---|---|---|---|
| `fu1c4` | out | an [X] box for every tab and the item's icon | measured |
| `fic1` | in | the category icons and an icon before each item | measured |
| `fic0` | in: put back before its game started, so not an off run | the same as `fic1` | measured |

### Recon scopes (`Scope.cpp`, `[Scope] bSightedForScripts`)

The user, 2026-11-12: "ensure that recon scopes work."

**How the game marks a target** (1.11.240). The recon scope mod (148415 on the Hunting Rifle) gives the player `ReconScopeEquippedEffect` (185923). Its script asks Papyrus `Actor.IsInIronSights` on the player and, while that's true, casts the recon spell at "the target" with none named. By the decompile, that cast takes its target from the game's pick: `RemoteCast` (0x140b87430) asks 0x1409942b0 (ID 2219544) of the pick singleton (ID 4797738) for its handle. In `rc15` the pick held nothing at every yes (`[Scope] bLog`'s line) and the raider, 300 units off, was still marked, so how the cast finds its target isn't traced. The marked actor gets `ReconScopeEffect` (A07F5) only while hostile to the player.

**What NGVR changes.** In NGVR the eye looks through the scope with the gun held up to it, and the game's gun state never becomes "sighted", so `IsInIronSights` was always false and the script never cast. `[Scope] bSightedForScripts` (off in the repo, on in the user's INI) binds `Actor.IsInIronSights` to NGVR's own: the game's answer (gun state 6 or 8, as the native at 0x141107a80 reads it), or for the player, true while an eye has looked through the scope in the last 250 ms. The pick follows the barrel (`[Activate] sHand`, `Hands.cpp`).

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `rc2`, `rc4`, `rc6`, `rc8`, `rc10`, `rc11` | on | the long recon scope, the eyepiece before the right eye from 14 s | "a script asked if the player is in iron sights ...: yes" each time; the player has 185923 | measured |
| `rc3`, `rc5`, `rc7`, `rc9`, `rc12` | off | the same | no script's yes | measured |
| `rc8` to `rc12` | either | a hostile raider (1B498C, IsHostileToActor 1) placed near | A07F5 never on him: he was never where the barrel pointed (rc13: MoveTo left him 86 units to the right) | measured |
| `rc15` | on | the raider put ahead of the barrel by setpos, hostile | A07F5 on him at 19, 22 and 26 s | measured |
| `rc16` | off | the same | the player has 185923; A07F5 never on him | measured |
| `rcn1` | on, `fExitPupil` the user's 1, no scope pose | the gun drawn and the raider ahead, no eye through the scope | no script's yes, A07F5 never on him, no type 10 marker: the tag needs the look | measured |

**The marker over a marked enemy** (2026-11-14; the user: "I'd guess the tagging will also need the same model floating as with the health bars? Double check that with f4VR."). FO4VR builds 48 marker nodes (0x140ef21a0 in 1.2.72), each holding a quest marker, a door marker and an enemy marker (`world_enemyMarker.nif`, not the health bar's `world_enemyBar.nif`), and shows the enemy one for types 4, 6 and 10 (0x140efd2c0: `(type - 4) & ~6` is 0 and the type isn't 8), all from the same list of HUD markers the flat game's HUD floats. NGVR's `[QuestMarkers]` hook is on that list, so no new hook was needed: with 10 in `sTypes` the marked raider floated a marker within 20 ms of the script's yes (rc15, the green chevron over his head; none in rc16). With the user's `sTypes=1,2,3` (rcu2: marked, A07F5 1) nothing floated over him, the HUD's own included (the only HUD green in the eye was Codsworth's chevron and the gun's bar); rcu1 never drew the gun (weapon state 0). The user's INI now lists 10. `[QuestMarkers] bEnemyDiamond` and `sEnemyColour` (9a53e6e) draw types 4, 6 and 10 as a hollow diamond in their own colour: rce1 (on, 1,0.2,0.1) a red diamond over the raider in both eyes, Codsworth's chevron green; rce0 (off) the chevron. On in the user's INI with the HUD's colour. rcv1, the user's INI with nothing overridden (fExitPupil 1, the colour empty) and the gun lowered from the eye at 22 s: the script's yes, a type 10 marker, a green diamond over the raider in both eyes; A07F5 still 1 at 26, 30, 34 and 38 s and the diamond still drawn (flip05) after the look ended. rcn1 changed the exit pupil and the pose together. Not checked: which line picks the target (head and barrel both on the raider in every run), how long the mark lasts past 16 s without a look, how far off a marked enemy still floats one, and types 4 and 6 (never seen floated, hnm1).

### The power armor's targeting HUD (nothing changed in NGVR)

The user, 2026-11-12: "ensure the targeting HUD for the power armour works."

The helmet mod `PA_T60_Helmet_Misc_DetectLife` (OMOD 1CFEB5) puts the enchantment `EnchPA_TargetingHUD` (84286) on the helmet. That gives the player a cloak, `PA_TargetingHUD_Cloak` (MGEF 84285, magnitude 1000), which casts `DetectLifeCloakSpell` (22517A, the target alive) on those around, whose `DetectLifeCloakEffect` (22517B, not the player) plays the red outline shader 247A3F on them.

| Run | What | Result | Measured or inferred |
|---|---|---|---|
| `tgh2` | the mod attached to the frame's helmet (`AttachModToInventoryItem 140C4A 1CFEB5` on the frame), Sturges 300 units off, AI off | the cloak on the player (84285 = 1); Sturges never gets 22517B | measured |
| `tgh4` | the same with AI on | the same: Sturges never gets it | measured |
| `tgh5` | the hostile raider (1B498C) instead, AI on | 22517B on him from 4 s after he's moved in (0 at 30 s, 1 at 34 and 38 s) | measured |
| `tgh3` | no mod; `pms 247A3F` played on Sturges | his red outline drawn in both eyes | measured |
| `tgh5` stills | the same, the stills at 30 to 42 s | no raider in view: placeatme put him 84 units right of the head's line and MoveTo didn't move him (rc13) | measured |
| `tgh6` | the raider with AI off | 22517B never on him (0 at 30, 34, 38 s): the cloak needs the target's AI on | measured |
| `tgh7` | AI on; `ngvr.prid actor` found Codsworth (base 179FF, not hostile), not the raider; he was put ahead by setpos | 22517B on Codsworth at 19, 24, 28 and 32 s; his red outline drawn in the eye, where `jp23` (no helmet mod) shows him plain (`shots/work/s1112/tgh-codsworth-off-on.png`) | measured |

So the targeting HUD works in NGVR: the effect reaches the hostile raider and the friendly Codsworth, and its outline is drawn in the eye. Sturges never got it, with AI on or off; why is not traced. Which actors the spell's conditions take is not read.

### The weapon solid under a Stealth Boy (`Stealth.cpp`, `[Stealth]`, off in the repo)

The user, 2026-11-12: "look at Stealth Boy and the Stealth HUD for power armour: Ensure that the gun or active weapon is not made invisible: it makes it impossible to aim without a crosshair." On the fake headset a Stealth Boy leaves nothing of the rifle, the arms or the Pip-Boy in either eye; only the laser sight and the HUD stay (`sbw0`, `sbs1`).

The game's stealth look is `PlayerCharacter::SetRefraction`, vtable slot 0xE8: 0x140d5c8f0 in 1.11.240, the address library's ID 2232942, and independently the slot read from PlayerCharacter's vtable 0x14256c938 (ID 1400465, whose complete object locator names `.?AVPlayerCharacter@@`). It walks the first-person 3D, then the third-person 3D, with 0x142179c90 (ID 2316429). On each shape's shader property that sets flag 2, `kTempRefraction`, through `BSShaderProperty::SetFlag` (0x142169460, ID 2316281, CommonLibF4's `ID::BSShaderProperty::SetFlag`), and on a lighting shader also flag 13, `kRefractionClamp`, and the material's refraction power. Turning it off clears the same two flags. The Stealth Boy's `ChameleonEffectStealthBoy` and the power armor's `ChameleonEffectArmorMod` (in `SpellPA_Stealth`, which `PA_StealthScript` adds) are both the chameleon archetype, which ends in that call.

`bSolidWeapon` hooks that slot. After the game's call turns refraction on, the two flags come off every shape under the first-person `WEAPON` node. While it stays on, the camera's update does the same each frame, for a weapon drawn or swapped under it; a shape without the flag costs a read. `bSolidArms` does it for the whole first-person tree: arms, hands, the Pip-Boy and the weapon. The third-person body keeps the game's look, as others see you. `bLog` logs the game turning it on and off, and each clear (12 at most).

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `sbw0` | off | the Hunting Rifle drawn, a Stealth Boy used at 14 s | at 18 s no rifle, arms or Pip-Boy in the eye; the laser sight and the HUD stay | measured |
| `sbw1` | `bSolidWeapon` | the same | "the game turned on its refraction on you (power 0.41)", 14 of the rifle's shapes cleared; at 18 s the rifle drawn solid, the arms gone | measured |
| `sbr1` | `bSolidArms` | the same | 58 shapes cleared; at 18 s the rifle, both arms and the Pip-Boy drawn solid | measured |
| `pst0`, `pst1` | off, `bSolidWeapon` | in the T-60 frame, `player.addspell 976E5`, standing | no refraction: the armor's stealth (`SpellPA_Stealth` 976E5) needs sneaking and standing still | measured |
| `pst2` | off | the same, made to sneak at 28 s (`player.cf "Actor.StartSneaking"`) | `ChameleonEffectArmorMod` on (976E0 = 1); the rifle gone from the eyes | measured |
| `pst3` | `bSolidWeapon` | the same | "the game turned on its refraction on you (power 0.67)", 14 shapes cleared; the rifle drawn solid in the armor | measured |

In the user's INI since 2026-11-13: `bSolidWeapon=1`, `bSolidArms=0`.

Not seen: the headset; a Stealth Boy running out with the weapon swapped meanwhile; how the game's shimmer would look on a real eye (the flat game shows a faint outline).

### The power armor's jetpack (`Actions.cpp`, `[Input] bJetpackOnHold` and `bSendActions`)

The user, 2026-11-12: "look at the stealth boy jetpack. It should work as in F4VR: holding jump (i.e. onhand stick flick up) should use the jetpack."

**How the game starts it** (1.11.240, decompiled). The jetpack is a magic effect, `JetpackEffect` (archetype 48, `abPowerArmorJetpack` 125C83 on the action points). Holding Jump in `PlayerControls` does nothing for it: `JumpHandler` (0x140ddf9f0) jumps on a fresh press and, once held 0.4 s, sends action 0x8C, `ActionInteractionExitAlternate`. The effect reads Jump itself. It is a `BSInputEventReceiver` at +0xA8 (vtable 0x1425499f0, ID 220155), and its update (0x140b80a10) has the input queue hand it the frame's new events (0x141673ae0). Its handler at +0xB8 (vtable ID 878136; `CanProcess` 0x140b80440 takes 'Jump' for the player) starts the thrust in `OnButtonEvent` (0x140b80500, ID 2226248) only on a press with 0 held, while the player is jumping or in the air (0x140c5bdb0, ID 2229640: the character controller's state 1 or 2), not underwater, with action points over 3 % of their most. A let-go stops it (0x140b80890). The game's own tutorial line says the same: "To jetpack press and hold while in the air."

**Two things kept it from NGVR's controls.**

1. With `bSendActions`, NGVR's events went only to `PlayerControls` and `MenuControls`, so the jetpack's receiver never saw a Jump. Its slot 0 (0x1409a37c0, ID 2219708, checked before the hook) now gets NGVR's events too, as copies of their own: the effect updates apart from `PlayerControls`, and relinking shared events there could cut its walk short.
2. A press held from the ground only jumps. `bJetpackOnHold` lets a held Jump go for one frame once the player is off the ground (the game's own check, 2229640, whose call from the handler at +0x32 is checked first), then presses it again, once a hold (`StepRepress`, `ActionsLogic.h`, tested). It works on whatever control is Jump, by its action with `bSendActions` or by the pad's button the game maps Jump to.

| Run | Settings | What | Result | Measured or inferred |
|---|---|---|---|---|
| `jp7` | pad's Y (`bSendActions=0`) | in the jetpack frame (12B408, the jetpack's ability on, 70 action points), Jump held 3 s | a plain jump, action points 70 | measured |
| `jp8` | `bSendActions` | the same | a plain jump | measured |
| `jp9` | `bSendActions` | let go at 0.15 s and pressed again at 0.3 s, in the air | a plain jump: the press went only to `PlayerControls` | measured |
| `jp20` | `bSendActions`, `bJetpackOnHold` | Jump held 3 s, twice | the first press lost (see the next section); the second: "held into the air", up 463 units (7819 to 8282), action points 70 to 0.16 | measured |
| `jp23` | `bSendActions`, off | the same, same build | a plain jump, up 86 units, action points 70 throughout | measured |
| `jp21` | pad's Y, `bJetpackOnHold` | the same | both holds: "held into the air", up 480 units the first time, action points 33 and then 0 after | measured |
| `jp22` | `bSendActions`, `bJetpackOnHold`, out of armor | Jump held 3 s | the let-go and press in the air happen; a plain jump, up 87 units | measured |
| `jp24` | `bSendActions`, `bJetpackOnHold`, `bStepEachReceiver` | the second hold let go after 0.66 s | the thrust stops: up 265 units, action points 10.07 at the lowest and climbing (a full hold: 464 units, 0.00) | measured |

In the user's INI since 2026-11-13: `bJetpackOnHold=1`.

[Debug] `bLogInputEvents` also logs the jetpack's handler: each 'Jump' it's offered and whether it takes it, and each button it gets with the in-the-air check's answer (the first 80).

### A press on a hitch reached PlayerControls already held (`Actions.cpp`, `ActionsLogic.h` `StepSeen`, `[Input] bStepEachReceiver`)

Seen in the jetpack runs: the first Jump after getting in the armor sometimes didn't happen at all (`jp4`, `jp6`, `jp9`, `jp20`, `jp23`: a press held 1.9 s, no rise), with either jetpack setting.

**Why.** With `bSendActions`, NGVR stepped each action's control once a headset frame (the frame's serial) and gave the same event to every receiver that ran before the next one. The game runs `MenuControls` and `PlayerControls` at separate turns of its frame. A hitch, here the still being written on the dump second, can turn the headset's frame over between the two. `PlayerControls` then first saw Jump already held 0.007 s. The game's `JumpHandler` jumps only on a fresh press, so the player didn't jump. A let-go could be lost the same way.

**The fix.** With `bStepEachReceiver` each receiver (play controls, menu controls, the jetpack's) keeps its own state of each control, stepped at its own turn: each sees every press at held 0 and every let-go. Handled is copied from the other receiver's event of the same step, so `PlayerControls` still leaves Jump handled for `MenuControls` as before. A tap begun and ended between two of a receiver's turns is still missed either way. `ActionsTests` covers a missed press frame, a missed let-go, a receiver idle for many frames and the jetpack's let-go and press per receiver.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `rx0`, `rx2` | off | Jump pressed on the dump second in the jetpack frame | `PlayerControls`' first Jump at held 0.007; z stays 7784.30 through the 2 s hold | measured |
| `rx1`, `rx3`, `jp24` | on | the same | "PlayerControls first sees 'Jump' a frame after MenuControls: given it pressed, 0 held"; z 7784 to 8252 | measured |
| `sr0`, `sr1` | off, on | Sanctuary, the rifle drawn by left A, the trigger on the dump second, left A held 2 s | the same in both: drawn (`IsWeaponOut` 2 at 8 and 11 s), shot 1 fired from the muzzle, holstered (0 at 21 s); in `sr1` the trigger was the press `PlayerControls` saw a frame late, and it still fired | measured |
| `sr0`, `sr1`, `snkx0` | off, on, on | right stick click for 0.2 s at 11.5 and 14.5 s; in `snkx0` for 0.6 s at 9.5 s | not sneaking after any of them. In the user's INI that click opens the quick menu (`[QuickMenu] sOpen=RightStickClick`), so it never reaches the game as `sRightStickClick`'s Sneak: `snkx0` logged "opening the quick menu ahead of the right hand" at the press. Their Sneak is the turning stick's flick down, which goes as the pad's button (`13 is 'Sneak', sent as the pad's 0x80`), not as a stepped action. These rows ask nothing of the setting | measured |
| `sr2`, `sr3` | off, on | in the T-45 frame, left A held 30 to 32 s (`bPowerArmorExitOffHand`) | Activate pressed and let go after 1.97 and 1.96 s in both; in `sr3` it was the press seen a frame late. The armor's HUD stayed in both, as the harness can't stay out of the armor (above) | measured |

In the user's INI since 2026-11-13: `bStepEachReceiver=1`.

### The DLC places the user named (2026-11-13; nothing changed in NGVR)

The user, 2026-11-12: "Ensure that the DLCs work OK: from my memory there were two major problem areas: the Pack's base in Nuka-World. In F4VR, the map didn't render properly and it was mostly transparent. The other problem area was the vault full of robots in Far Harbour, the framerate absolutely tanks in there in F4VR. Also, the Automaton workshops required separate F4VR mods, but I don't expect that to be issue, but double check that." And: "Vault 118 is the Far Harbour vault".

All on the fake headset (1307 x 1307 an eye) with the user's INI. The timing lines are NGVR's own (`timing: frame`, 600 frames each), with nothing else running on the machine; the first try at Vault 118's rooms (`dlv2`, `dlv3`) overlapped a Ghidra decompile and was thrown away.

| Place | Run | What | Result | Measured or inferred |
|---|---|---|---|---|
| Vault 81 (the control) | `dlv81b` | `coc Vault81`, the head turned 0, 90, 180, 270 | 4.9 to 5.3 ms a frame | measured |
| Vault 118, the reception | `dlv1b` | `coc DLC03Vault118`, the same turns | 4.0 to 5.2 ms | measured |
| Vault 118, among the robobrains | `dlv2b` | moved to Keith McKinney (03020644; the cell has 7878 references and 18 actors) | 6.2 to 8.5 ms, the world 2.9 to 4.2 ms an eye against Vault 81's 1.1 to 1.4 | measured |
| Vault 118, further in | `dlv3b` | moved to Julianna Riggs (03020641) | 4.5 to 7.4 ms | measured |
| The Pack's lair (`DLC04HubPackLair`, in `DLC04BradbertonAmphitheaterLocation`) | `dlp1` | `coc`, the head turned round | drawn solid every way | measured |
| Its local map | `dlpm1` | the Pip-Boy, MAP, X for the local map | the map drawn, "Nuka-Town Backstage" | measured |
| The amphitheater outside | `dlp2` | moved through the lair's door (060531D4), turned round | solid facing out, 4.6 to 5.8 ms; facing back at the door from 25 units both eyes black | measured |
| | `dlp3` | walked 2.5 s from the door, then turned back | the walk fell inside the move's loading screen, so the player stayed at the door; the black still brightened shows shaded, lit surfaces close up: the door's wall, dark, not missing | measured |
| Automatron's robot workbench | `dlr1`, `dlr2` | `player.placeatme 01001F16`, taken by `ngvr.pickup`, A on it | `RobotModMenu` opens on the panel with the robot; A on "New Automatron" asks for its parts ("You lack the requirements") | measured |

Vault 118's deepest rooms cost about 1.6 times Vault 81 on this machine, all of it the world's draw; no frame went past 8.5 ms (117 fps). A real headset draws more pixels, so the margin there is smaller; not measured on the headset. No Automatron-specific NGVR code was needed: the workbench is a menu like the others. In the lair and outside, nothing was seen see-through; the user's F4VR memory of a mostly transparent map isn't reproduced here. Not checked: the lair's other rooms, Nuka-World's other parks, the headset.

### Menus drawn in turns (`[UI] bMenuTurns`, off in the repo, f604f3a)

The user, 2026-11-13, of the Automatron workbench (`dlr2` to `dlr7`): "the instruction text is cut off". The tutorial box at the top left showed its first words and then the sky.

**Why.** The game draws each menu in a turn of its own through the menus' layer (render target 18, 1304 x 736), read from `[Debug] bTraceUiBinds` and the layer dumped at each bind (`dlt2`). A turn binds 18 with its depth, clears the menu's rectangles with an overwrite pass (blend off, 6 vertices a rectangle), lets Scaleform draw, copies 18 into 17, blurs it (326 x 326), binds 18 again without depth for the glow, and draws the result to the back buffer. The next menu's turn clears its own rectangles the same way, and where they overlap an earlier menu's box that box is gone from 18. The flat game never notices, as each turn has gone to the back buffer already. The panel reads 18 once, at Present, so it gets only what the last turn left. The workbench's menu and its tutorial box are two turns, and the robot's rectangle covers part of the box. Whether it cuts is decided once a run: the stills within a run all agree. The left eye's turns draw nothing (alpha 0 in each), so only the right eye's carry the menus.

**The fix.** With `bMenuTurns=1` (needs `bFreshLayers=1`), the `OMSetRenderTargets` hook watches binds of 18. A bind without depth marks a turn's end; the next bind with depth starts a new turn, so 18 is first laid over a kept copy (`blit::DrawPremultipliedOver`: the layer's colour already carries its alpha, and the HUD's glow is colour with alpha 0, which a straight-alpha merge lost in `mtv1`) and cleared. At Present, before the panel or `CarryUiLayers` reads 18, the last turn goes over the copy and the copy goes back into 18. "stereo: [UI] bMenuTurns: 2 menu turns kept this frame" in the log.

| Run | Setting | What | Box | Measured or inferred |
|---|---|---|---|---|
| `dlr4`, `dlr5`, `dlt0`, `dlt2`, `dlc0`, `dlc1`, `mtr6`, `mtr7` | off | the workbench by `ngvr.pickup`, A on it | cut after "In order" | measured |
| `dlr6`, `mtr0`, `mtr8` | off | the same | whole | measured |
| `mtr1`, `mtr3`, `mtr4`, `mtr5` | on | the same | whole | measured |
| `mtr2`, `mtr9` | on, the hand HUD on | the same | whole | measured |
| `mtv0`, `mtv2` | off, on | the HUD alone, no menu | the same within 1 of 255 in colour and alpha | measured |
| `mtc2` | on | a container (Sturges's inventory) | both lists, the pistol and the bar shown | measured |
| `mtp1` | on | the Pip-Boy (R2 held) | STAT page whole, its tabs, Vault Boy and bars; 2 turns kept a frame | measured |
| `mtp2` | on | the pause menu (L3 and R2) | the list whole in its frame | measured |

Cost: one full-layer draw and one clear a turn after the first, and one copy at Present. Not measured on the headset. Not checked: barter or dialogue with it on.

In the user's INI since 2026-11-13: `bMenuTurns=1`.

### An item target left from an earlier menu (`[UI] bInspectLayerWhenDrawn`, off in the repo, e691ace)

With `sInspectLayerMenus=...,ContainerMenu:45,BarterMenu:45` (9318341) the container's and barter's item comes whole from render target 45. The game draws into it only while a menu shows an item, and what it drew last stays there: an empty barter opened after a container showed the container's pistol (`cmda`). The menu's renderer state didn't tell the two apart: the empty barter logged its renderer enabled with no item (`cmdd`). With `bInspectLayerWhenDrawn=1` the `OMSetRenderTargets` hook notes the Present at which each item target was last bound as a target, and a target goes over only if that was this frame or the one before.

| Run | What | Result | Measured or inferred |
|---|---|---|---|
| `mtd2` | Sturges's container, the pistol selected | "ContainerMenu's render target 45: drawn, goes over" from the first frame drawn, and stays; the pistol on the panel | measured |
| `mtd1` | the container shut, then `cf "Actor.ShowBarterMenu"` on Sturges with nothing to sell | "BarterMenu's render target 45: not drawn, left out"; no pistol | measured |

Not checked: a vendor's barter with items, the weapons bench (ExamineMenu, target 25) with it on. In the user's INI since 2026-11-13: `bInspectLayerWhenDrawn=1`.

### The trigger fires in VATS (`Vats.cpp`, `[VATS] bFire`, off in the repo, e9147b1)

The user, 2026-11-13: "VATS should work like F4VR". In FO4VR the trigger fires the gun while VATS's slow time runs; in the flat game it queues an attack for VATS's playback. FO4VR's VATSMenu input layer lets fighting through (0x84a against the flat game's 0x80a). With `bFire=1` NGVR does the same to the flat menu's layer, read through `VATSMenuPrivate::VatsMenuObj` (the menu's +0xe8, then +0x1508) and checked against the input manager's own record ('VATS Menu Input Layer') before it's touched, and sends the trigger's PrimaryAttack to the play controls rather than to the pad, where VATS has it as Pick. 1.11.240 only. Needs `[Input] bSendActions=1` and VATSMenu in `[UI] sWorldMenus`.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `vat0` | off | flat VATS under NGVR, the flipbook's new line | the world at x0.040, the player's update x25, the camera state 0 | measured |
| `vaf0` | off | VATS opened by the left grip, a raider ahead, the trigger | an attack queued (commands 0 to 1), no shot | measured |
| `vaf1`, `vaf2` | on | the same, the menu object's offset read off the menu itself | no layer found: the fix is the +0xe8 step | measured |
| `vaf3` | on | the same | the layer 0x80a to 0x84a, "aim: shot 1" as the trigger was pulled, ammo 203 to 202, no command queued, slow time unchanged | measured |
| `vsh0`, `vsh1` | `bShowHands` off, on | the same, the hands at the controllers' rest | the first person's root culled at Present in both; on, never culled when it was checked after the camera's update | measured |
| `vsh2` | `bShowHands` on, drawn again before the eyes too | the hands in view | the root drawn in every still from the opening; the hands and the rifle in VATS; the shot fired, ammo 204 to 203; AP 70 throughout | measured |
| `vsh3` | `bShowHands` off | the same | culled, no hands or gun | measured |
| `vap1` | `fShotAPMult` 0.75 | the same, the hunting rifle | the sink saw NGVR's shot from the player, the trigger firing; "35.7 AP (its cost 47.6 ...) x 0.75; AP 70.0 to 34.3"; the flipbook's AP 34.30 from the next frame on | measured |
| `vap0` | `fShotAPMult` 0, `bLog` on | the same | the sink's line, no charge, AP 70 in every frame | measured |
| `ven0` | `bEndAtNoAP` off, `fShotAPMult` 2 | the same | AP 70 to 0.0 (the game stops it at 0); VATSMenu up and the time x0.04 to the end | measured |
| `ven2` | `bEndAtNoAP` on, the check in `Update`, `fShotAPMult` 4 | the same | AP 70 to 0.0; VATS stayed up, no end line | measured |
| `ven3` | the same, the AP logged at each check | the same | one check, at 70 AP on VATS's first frame, then none; no camera line in the 7.8 s VATS was up: the camera's update, where `Update` runs, isn't called again after VATS's first frame | measured |
| `ven4` | `bEndAtNoAP` on, the check before the eyes | the same | "AP 70.0 to 0.0", then "AP 0.0: VATS ended ... (VATSMenu hidden)" 1 ms later, "VATSMenu gone" 20 ms after; the flipbook's time x1.000 from the next frame | measured |
| `ven5` | `bEndAtNoAP` off, the same build | the same | "AP 70.0 to 0.0", no end line; VATSMenu up and the time x0.040 in every frame to the end | measured |
| `ven6` | `bEndAtNoAP` on, its latch now cleared as VATSMenu goes; VATS opened twice | the same | the first ended; the second's shot held back by NGVR's own bolt rule ("trigger withheld true", `[Reload] bWorkBolt`); AP 0.00 for 13 s after the first | measured |
| `ven7` | the same, `[Reload] bWorkBolt=0` | the same | "VATS ended" twice (06:52:56, 06:53:30); AP 0.00 for 24 s, and the game's own `damageav 30` stayed at 40 for 4 s: no regen under `tai`; `fOutOfBreathActionPointsRegenDelay` 2.00 | measured |
| `ven8` | no `tai`, no VATS | `damageav 30`, then `restoreav` and `damageav 200` | 40, 44.22, 52.62, 69.41 at 0, 2, 4, 8 s; then 0.00, 4.22, 16.83, 29.41, 50.42 at 0, 2, 5, 8, 13 s: about 4.2 AP a second, and damage past 0 isn't owed | measured |

**The hands in VATS** (`[VATS] bShowHands`, off in the repo, f63e9ec). The flat game culls the first person's root while VATSMenu is up. NGVR's update after the camera runs only on VATS's first frame (`ven3`; `ven7`: the game disables the camera in VATS), so the root is drawn again there and on every frame just before the first eye is drawn. The hands follow the controllers in VATS, as they're posed from the render.

**AP per shot** (`[VATS] fShotAPMult`, 0 in the repo, FO4VR's 0.75, 7533b09): VATSMenu's weapon-fired sink hooked; the flat one runs, then FO4VR's charge for anything but a grenade or mine while the trigger fires in VATS, as described below.

**VATS ends at 0 AP** (`[VATS] bEndAtNoAP`, off in the repo). FO4VR's `VatsMenuObj` update (0x140bf1060) reads the player's AP each frame (0x140bf1170) and at 0 or below (0x140bf1176, `comiss` against 0, `ja` past) calls 0x140beee50, which queues VATSMenu's hide (`UI_MESSAGE_TYPE` 3) on the UI message queue, unless a perk holds it for a shot in flight (0x141064dc0: VATS's +0xa8 and a perk on the player; not mirrored). NGVR does the same each frame before the eyes, once a menu, while the trigger fires (`ven4`); the game keeps AP at 0, so a shot that costs more than is left ends VATS at once.

**The critical meter fills from bFire's shots (`[VATS] bFireFillsCrit`, on, 2026-11-18).** The user's play test of 2026-11-17 (item 5):
the CRIT meter on the right hand is "fine position wise, but it's not filling". With `bFire` the trigger fires the gun's own shots,
not VATS's queued attacks, and only VATS's hit handling charges the meter: 0x140e62650 (1.11.240, no arguments), the player's
charge for one VATS hit with their gun, Luck and perks, called from it at 0x140e5d548 and two more places. The projectiles' impact
hook (`AimLog.cpp`, Beam and Missile `AddImpact`, now installed with either `[Debug] bLogAim` or this) calls it on an F4SE task
for each of the player's projectiles that lands on someone living while VATSMenu is up. The player's `vatsCriticalCharge` (+0xD48)
and `vatsCriticalCount` (+0xD4C) are logged for the first 30.

| Run | Steps | What happened | |
|---|---|---|---|
| `vcg1` | The 10mm in VATS at the test cell's raider (health 9999), six shots, three landing | "the critical meter 0.0 to 7.5", "7.5 to 15.0", "15.0 to 22.5"; the stills' CRIT bar a fifth full | measured |
| `vcf1`, `vcf0` | The same, the barrel 2.5 degrees higher | Every shot over the raider's shoulder onto the wall behind: no hit, no charge | measured |

The stills show a second CRIT bar under HP on the left hand: the Compass piece's rectangle (461 to 841, 579 to 712 in the layer)
takes in the crit meter's (508 to 782, 596 to 642), and VATS hides the compass but shows the meter.

**The CRIT meter twice in VATS (2026-11-18).** With CritMeter in `sPieces`, `vcg1`'s stills showed the bar under HP on the left
hand as well as under AP on the right: in VATS the game hides the compass and shows the critical meter in its place, inside the
compass's box (Compass (461 579 380 133), CritMeter (508 596 274 46) in the layer), so the Compass piece drew the meter too.
`[HandHud] bLeaveOutOthers` fixes it: the meter's box is the smaller where they meet, so the Compass piece leaves it out
(`vci1`: "Compass ... drawn as 4 parts", the bar on the right hand only, none under HP; `sHideWith=WorkshopMenu` alone). An
earlier fix faded the Compass piece with VATSMenu (`vch1`); not kept, as the compass's own elements may show in VATS.

**Walking in VATS (`[VATS] bWalk`, off in the repo, 2026-11-18).** The user's play test of 2026-11-17, item 20: walk with the stick while
picking targets, as FO4VR does, and stop while the shots play. VATS's input layer blocks movement (0x80a), and while targets are
picked (`VATS_MODE_ENUM` not `kPlayback`) NGVR lets it through (0x84b); the game's own `bVATSMovementEvents:VATS` lets nothing more
through (`vmw1`). That alone didn't walk (`vwk1`), nor did the stick written into `PlayerControls`' `moveInputVec` after the camera's
update (`vwl1`). `[Debug] bLogInputEvents` (`vwm2`) showed why: in VATS the pad's left stick events are `'ChangePart'`, not `'Move'`.
So while walking, PlayerControls gets a left-stick `ThumbstickEvent` of NGVR's own each frame, `'Move'` at the stick's value, before
the game's events, and one at rest when the stick stops or VATS closes (`actions::Move`, `WithMove` in `Actions.cpp`). The game's
vtable for it is taken from the pad's own events as they pass and matched the address library's (0x14267e458). The player walks at
full pace: VATS keeps the player's own time whole (update x25 against the world's x0.04).

| Run | Steps | What happened | |
|---|---|---|---|
| `vwk1` | movement let through, the stick forward 12 to 17 s | stood at (-538 -360) | measured |
| `vwl1` | and `moveInputVec` written each frame | stood at (-538 -360) | measured |
| `vwm2` | NGVR's `'Move'` events instead | (-538 -360) to (-330 80) by 12.6 s and (-89 489) by 15.2, then still; the gun's part 1 kept while walking | measured |
| `vwm3` | the stick right in VATS, then VATS closed at 15 s with the stick held | (-536 -360) to (117 -801) in VATS (the heading 25.2 to 35.5 as VATS faced the target); the pad's own stick walked on out of VATS to (450 -1009) and stopped with the stick's release; "the moving stick stopped as 'Move' events" at the close | measured |

**NGVR's hands in VATS** (`[VATS] bKeepUpdating`, off in the repo). In VATS the game disables the player's camera (`TESCamera::enabled`, +0x30), so its per-frame update (ID 2248327, 0x141025e20, which holds call site A) returns at once, and NGVR's work after it with it: grabbing, throwing, the reload by hand (a bolt action's bolt too), the soft bodies, the stealth look. The player's camera step (ID 2232922, 0x140d5a670, called from the player's update) still calls it each frame at +0xc9, on the thread that work runs on in play. That call is hooked, checked as a call to ID 2248327 first: an update that doesn't reach NGVR's work runs it there, while the trigger fires in VATS (`bFire`). Not melee or stabbing: a hit by hand takes no AP, so it would be a free hit in slow time. The camera is placed from the headset at the render, as whenever its update is late. A grenade cooks in the hand at the player's own speed, which VATS keeps whole (the player's update x25 against the world's x0.04). Thrown, its fuse burns at x0.04, and its body is held still till VATS ends (`vke5`), so `[Throw] bKeepSpeed` adds gravity for the time the body flew, by how far it went, not by a clock (c91cb15).

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `ven6` | `bLog` on, two VATS | the hunting rifle | the second VATS's shot held back by NGVR's own bolt rule, "trigger withheld true": the bolt can't be worked in VATS without `bKeepUpdating` | measured |
| `ven7` | the camera step counted | two VATS | in play the step called the update 1837 times, every one reaching NGVR's work; in VATS 120 to 143 calls a second, each one returning early, "the camera's disabled"; the camera's own update count stood still (1850 to 1851) | measured |
| `vke2` | `bKeepUpdating` off | the thr11 throw inside VATS, VATS on the right menu button (R32), the head turned 90 degrees after it opened | 108 early returns a second, "the hands' work not run"; no summon, pin or throw | measured |
| `vke3` | `bKeepUpdating` on | the same | "taken from behind the back" 2.3 s into VATS; "the off-hand has the pin (5.4 cm)"; cooked 0.81 s, 1.69 s left; thrown at 4.6 m/s (thr11: 4.8) along (210 -213), turned with the head (thr11: (222 220)); its fuse 1.65 s left 1 s out, the world at x0.04. The flight's gravity was added by the real second (the body falling at 887 u/s 1.5 s out, unmoved); c14eb98 made it the game's clock | measured |
| `vke4` | `bKeepUpdating` on, c14eb98 | vke3 again, VATS closed by R32 18.5 s after the load | thrown at 4.7 m/s; in VATS its upward speed fell from 122 to 82 u/s over 1.5 s, at x0.04, while it moved 0.01 m; VATS gone 1.6 s out, then it hit something 2.59 s out, 2.95 m along the ground, and went off 3.48 s out | measured |
| `vke5` | the same, VATS held 10 s after the throw, samples to 11.2 s | the same | in VATS the body at 0.00 m from the hand for 10 s, its reference's location too, while the clock's gravity took its upward 127 u/s to -144; out of VATS it went down at once and lay 2.10 m out | measured |
| `vke6` | c91cb15, gravity by the travel | the same | in VATS the body's velocity held (120 to 118 u/s up) and it stayed put (+0.03 m); 0.5 s after VATS it was 0.62 m out and rising, then hit something 1.1 s after VATS and lay 3.56 m out | measured |
| `thr15` | c91cb15 | thr14 turned to vke6's heading, plain play | thrown at 4.2 m/s; falling 658 u/s a second (119 to -197 u/s in 0.48 s); hit something 0.85 s out, 3.47 m out | measured |
| `thr14` | plain play, c14eb98 (the game's clock at x1) | thr11 again | thrown at 5.0 m/s; hit something 0.81 s out, at rest 3.94 m along the ground (thr11: 0.82 s, 3.49 m); gone 1.70 s out | measured |

**No walking in VATS.** FO4VR has `bShouldDisableDMInVATS:VRInput`, 1 in its exe (the Setting's value beside its name's pointer in `.data`, 0x1437d6148); its one reader (0x140fce445) zeroes the stick's movement when it's set and VATS has attacks queued. 0x145945b58 is FO4VR's VATS: its +0x90 is compared as VATS's target in 0x140bf0570, as `RE::VATS::VATSTarget` is at +0x90; its +0x38 is the count of `VATS::commands` (+0x28). So FO4VR's own check stops walking only during a queued attack's playback; whether its stick walks while you aim in VATS, with the menu's layer's `kMovement` off, isn't known (not run). In the flat game VATSMenu's input layer has `kMovement` off (0x80a, and 0x84a with `bFire`), and NGVR's move stick goes to the game as the pad's, so the layer stops it with nothing more from NGVR.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `vmv0` | the user's VATS settings | VATS opened by R32, the left stick full forward 4 s inside it, then 2 s outside it | `player.getpos` (-80352, 89600) before VATS, the same at its end and after it; after the 2 s outside, (-79967, 90026): 574 units | measured |

The target picked by the gun is `[VATS] bGunPick` (below; off in the repo, on in the user's INI since 2026-11-13). **In VATS the left eye alone zoomed toward the selected target, until `[VATS] bLeaveView` (below)** with an unscoped gun, with VATSMenu in `[UI] sWorldMenus` too: for a second or more on entering, and again after each change of target. The right eye stays as it should (measured: `vgp9` and `vgp10`, the left and right stills side by side). An earlier line here said "no zoom" from `vke4` and `vat1`; `vke4` had a scoped hunting rifle, and only left-eye stills were looked at. The left stills 0.8 s into VATS were zoomed in `vke5`, `vke6`, `vmv0`, `vgp3`, `vgp7` and `vgp8`, all unscoped, and not in the scoped `vke4`, `vgp5` and `vsh2` (measured, by eye). `vez0` logged the world camera before and after each eye's render: after `ApplyEye(0)` it holds the left eye's frustum (l -1.150 r 1.000 t 1.111 b -1.192), and by the end of the left eye's render the game has rewritten it to a flat 16:9 one from its own field of view, narrowing from l -0.836 t 0.472 to l -0.537 over the zoom, and turned the camera a little; the renderer's projection follows (1.196, 2.119). The right eye is placed again after that and never changed in 308 samples (measured). Frame 2670 was zoomed alone inside a normal stretch, so the write's timing varies (measured). `vez1` logged the camera with a shared clock: the frustum turned zoomed on a job thread (536, 548) within 100 us before VatsMenuObj's update, while the left eye was being drawn (measured). `vez3` and `vez4` put a hardware write watch (debug register 0, armed on all 67 threads, a vectored handler unwinding each hit; under Wine `Dr6` comes back empty, so every single step while armed is a hit; the probe is kept in `shots/work/s1112/probes/FrustumWatch.cpp`, not in the repo) on the frustum's left for VATS's first 3 s. The game's writes were all NiCamera::SetViewFrustum (ID 2270334, the store at 0x1416d0bb3): 376 on the main thread from DrawWorld::Begin's frustum-from-FOV (ID 2317602 called at 0x1421f0cc0), before the eyes and harmless; and 368 on job threads 528 to 548 from the other frustum-from-FOV (ID 2317601, at 0x1421c8e75), called by VATS's camera at 0x140832e03, in ID 2214907 (measured). That call sits in a block the function runs when its camera node (+0x90) is set and +0xa0 isn't 0: it writes the node's rotation and place, updates it, writes PlayerCamera +0x168, makes the world camera's frustum from that field of view, and calls 0x142183870 with it (read from re/text.asm). The game's four frustum-from-FOV calls (ID 2317602, from 0x1421f0a9f, 0x1421f0cc0, 0x1421f2c0f, 0x1421f2dae) all sit behind the flag NGVR clears (ID 4784627), so it's another writer (read from re/text.asm). The flat game's VATS camera settings: `fVATSTargetSelectCamPanTime` 0.75, `fVATSCamZoomInTime` 0.75, `fVATSTargetSelectMinFOVDegrees` 5, `fVATSFOVSpring` 50 (read from the exe's Setting objects). FO4VR's own VATS has no zoom (inferred: its view is the headset's). VATS's own grey, soft picture stays, as its image space. What FO4VR has, read from Fallout4VR.exe 1.2.72 (`../fo4-vr-plus/re`): `VatsMenuObj`'s `BSTEventSink<WeaponFiredEvent>` (0x140beeef0) takes the shot's AP cost (the weapon's `attackActionPointCost` through the game's action cost, 0x1406874c0), divides it by the shots of a VATS attack for an automatic (`uVATSNumAutoShots` 3, `uVATSNumLongBurstShots` 10 with `VATSLongBurstKeyword`, `uVATSNumAutoMeleeHits` 7 for melee: 0x141068470), applies the perk entry point `kModVATSAttackAP` (0x4f), and damages the player's AP by that times `fVATSFireWeaponActionPointsMultiplier:VATS` (0.75). The flat game's own sink (ID 2224754, 0x140b1ac80) only takes `fVATSAPCostWeaponThrown` for a grenade or mine. Its action-cost function is ID 2209661 (0x1406f7900), the same code as FO4VR's. FO4VR's other VR VATS settings: `fVATSShapeLength:VATS` 5000, `fVATSShapeRadius:VATS` 0.1 (the pick along the gun, inferred from the names), `fVATSWaitWeaponSightedRelease:VATS` 0.5, `bEnableVatsWithScopes:VRInput` 0.

**The target the gun points at (`[VATS] bGunPick`, off in the repo, on in the user's INI).** FO4VR picks VATS's target along the gun, every `fVATSTargetUpdateSec:VATS` (0.1 s there, 1.0 s in the flat game) and changes it only once the gun has stayed on another for `fVATSTargetChangeDelay:VATS` (0.25 s, FO4VR's alone), read from `../fo4-vr-plus/re` (the Setting objects beside their names: 0x1437b2330, 0x1437b2348). The flat game picks by its own camera and the stick. NGVR hooks VatsMenuObj's update (ID 2224763) at its two calls in the parent state's function (ID 2224771, +0x60c and +0x8b8) and, after it, every `fGunPickEverySeconds` (0.1), takes the line from the muzzle along the barrel (`hands::WorldMuzzle`: the muzzle node's chain to the weapon node, composed onto the gun as drawn), and finds the target it passes nearest within `fGunPickDegrees` (5) of its bound (`VatsLogic.h` `Pick`, tested in `tests/VatsTests.cpp`). A target is its `COM` node, else its world bound's centre, with its radius capped at `fGunPickRadius` (64). The change waits `fGunPickChangeSeconds` (0.25) from first seeing the new one (`Settle`), and then calls the game's SelectTarget (ID 2224767), as its own CycleTarget (ID 2224750) does. Layout, from the code: +0x220 the targets (TESObjectREFR*), +0x230 their count, +0x1230 the selected index; the update, SelectTarget and CycleTarget are byte-checked at the offsets they use before anything is hooked.

Two threads share the work. VATS's menu updates on the UI's job threads (528 to 548 in these runs). The camera's update, which NGVR's per-frame work follows, ran on 592 in three of each run's four logged updates and on 536 once. The menu's thread reads the targets in its order, publishes their form IDs and picks from copies. It walks no scene graph. Before the eyes, on the thread that loaded the plugins and draws the frame (356 here, where the game's own culling walks the same trees), `PlaceTargets` finds each named target's `COM` and the gun's muzzle, and publishes them. `FromPlaced` (`VatsLogic.h`, tested) matches the two by ID; a target with no place yet sits behind the gun and is never picked. The tables are cleared when VATSMenu goes. The lookup runs whether or not `bKeepUpdating` does (`gpk1`). The left-eye zoom that each change set off is stopped by `bLeaveView`. That the job thread no longer races the scene graph is by construction, inferred: a clean run can't show a race is gone. The thread of each half is measured, in the log once per VATS.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `gpm1` | `bGunPick=1`, `bLeaveView=1`, the lookup before the eyes; vgp9's setup | the same as `vgp9` | "picking on thread 536", "the targets' places found on thread 356: 3 of 3 named, the muzzle known"; target 2 picked 2.1 s after VATS came up, at the first swing, and 1 6.0 s later, at the swing back; 0 frames of 128 to 132 a second with the frustum changed in either eye | measured |
| `gpm0` | `bGunPick=0`, the same | the same | the stills before, between and after the swings have the part boxes on the left raider throughout, with the gun on the right one in the middle still | measured |
| `gpk1` | `bGunPick=1`, `bKeepUpdating=0` | the same | picking on thread 548, places on 356; the same two changes, 2.2 and 8.1 s after VATS came up | measured |
| `gpu1` | the user's INI as it is, with `Input.sRightMenu=VATS`, `VATS.bLog=1` and `VATS.bGunPick=1` | the same | picking on 540, places on 356; the same two changes; the stills before, between and after the swings show the part boxes on the left raider, the right one, then the left again, alike in both eyes with no zoom | measured |
| `vgp9` | `bGunPick=1`, 10mm (no scope), the gun level (`RA0,40`) | two raiders 4.3 m out, 30 degrees apart; VATS by R32 at 12 s, the gun turned 30 degrees right at 14 s and back at 20 s, VATS closed at 26 s | "the gun picks target 2 of 3 (FF001030)" at 57.563, 2.2 s after VATS came up, and back to target 1 at 03.509, 8.1 s after; no other change in 14 s; the player's heading went 45.6 to 75.1 and back with the selection, the game turning the player to the target; the view didn't turn (the right eye's stills) | measured |
| `vgp10` | `bGunPick=0` | the same | no change of target; the player's heading 47.7 throughout | measured |
| `vgp7`, `vgp8` | on, off; a hunting rifle | the same raiders, swings at 14 and 17 s | on: raider 1 to 2 at the swing and back after, no flapping; off: raider 1 throughout | measured |
| `vgp5` | on, the bound's centre and radius | the same | flapped between the raiders: raider 2's world bound ran 168 to 231 units in radius and its centre wandered with the animation. Hence the `COM` node and the radius cap | measured |
| `vgp3` | on, the fake hand at `RA0,0` | the same | the muzzle along (0.54 0.54 -0.64), 40 degrees down by the grip's angle: nothing picked. The harness levels the gun at `RA0,40` | measured |
| `vgp1`, `vgp2` | on, the weapon node's y axis as the barrel | the same | nothing picked: that axis isn't the barrel. Hence `WorldMuzzle` | measured |

**VATS's camera leaves the view alone (`[VATS] bLeaveView`, off in the repo).** It skips the step in VATS's camera update (ID 2214907) that moves the view, found by `vez3` and `vez4` above. VATS's per-frame update (ID 2224723, in VATSMenu's vtable at 0x1425418e0) calls that function on the UI's job thread, unless the free camera is on, and then runs VATS's state function (ID 2224771). The function's step runs once its camera node (+0x90) is set and +0xa0 isn't 0. NGVR checks the 13 bytes of that test and its branch (+0x270: `cmp [rbx+0xa0],dil`, `je +0x320`) and the call at +0x303 to ID 2317601. It then writes `jmp +0x320` and a `nop` over the branch, so the function carries on as if the flag were 0. What the step did, all now skipped: the camera node's turn and place and its update, PlayerCamera +0x168, the world camera's frustum from that field of view (through NiCamera::SetViewFrustum), and the call to 0x142183870 with it. Whether the step also moved a kill cam isn't known; FO4VR has none. With `[VATS] bLog`, NGVR logs once a second in VATS how many frames had the world camera's frustum changed while each eye was drawn.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `vlv1` | `bLeaveView=1`, `bGunPick=1`, vgp9's setup | the world camera's frustum after `ApplyEye` and after each eye's render, every 3rd frame in VATS; left and right stills | the left eye's frustum unchanged by its render in 602 of 602 samples, the right's in all; between frames the game's own frustum stayed at its unzoomed l -0.836 t 0.472 (603 samples); left and right stills alike at entry, after both changes and after VATS; the part boxes by the selected raider, a little to its left (about 60 of 900 pixels); a white square over the head's box 0.6 s after a change, gone 1 s later; the gun pick changed target at both swings; after VATS, the gun and hands as before | measured |
| `vlv0` | `bLeaveView=0`, the same | the same | the left eye's frustum changed during its render in 270 of 606 samples, the right's in none; between frames the game's frustum narrowed to l -0.545 t 0.308; the left stills zoomed, the right ones not; the right eye's part boxes over the other raider, far from the selected one | measured |
| `vlu0` | the user's INI as it is (`bLeaveView=1` from it), with only `Input.sRightMenu=VATS` and `VATS.bLog=1` added | VATS on a raider for 13 s, the once-a-second frustum count; left and right stills | "the world camera's frustum changed during the left eye's render in 0 of" 128 to 132 frames every second, the right eye's in 0; left and right stills alike | measured |

**VATS's turn of the player undone as it closes (`[VATS] bKeepHeading`, on in the repo, 736735d).** The user's list: "Exiting VATS causes the camera to move". VATS turns the player to face its target, heading and pitch, while the game has the camera disabled, so no camera update follows. With `bLeaveView` the view stays where it was through VATS, and the first update after VATS had the game's first-person camera take up the new heading: the view jumped sideways by however far the target was from where the player faced. `SkippedStep` (the camera step's update that returns early) marks VATS as holding the view while VATSMenu is open and the camera is disabled. The first `ApplyHeadset` after puts `angle.z` back to `g_updateHeading` and `angle.x` to the last update's pitch, and uses that heading for the view. A head turn of 20 degrees in VATS and two shots fired in it (`vxh2`) left no step at the close.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `vx0` | before the key; the user's INI (`bLeaveView=1`) | the test cell facing the raider line, VATS opened by the left trigger at 11 s and closed at 15 s, the head still; left stills every 0.2 s, `viewshift.py` | one step of 31 px (5 degrees) as VATS closes; the player's heading 21.3 before VATS, 25.3 in and after it, pitch 0 to 0.087 rad | measured |
| `vx3` | `bKeepHeading=0` | the same, stills from 10.4 s | the same 31 px step at the close; heading 25.3 after | measured |
| `vx2` | `bKeepHeading=1` | the same | "VATS turned the player 4.0 degrees and pitched 4.8; both put back, heading 21.3"; no step above 0.4 px | measured |
| `vxh2` | `bKeepHeading=1` | the head turned 20 degrees left in VATS, the plasma rifle fired in it (AP 70 to 52), VATS closed | no step above 0.1 px at the close; the steps in VATS were the shot's flash and the green box | measured |
| `vx4` | `bKeepHeading=1`, `bLeaveView=0` | the same | put back the same; the game's VATS camera turns and zooms the view in VATS as before (steps to 194 px) | measured |

**VATS's part boxes over their parts (`[VATS] bPartsOnOverlay`, off in the repo and in the user's INI: open).** The menu's state function (ID 2224771) places the boxes by NiCamera's world-to-screen (ID 2270343, 0x1416d2270, reading only worldToCam and port) through the world camera (WorldRootCamera, ID 2228956). It does so at +0xab6 for the target and at +0x1215 in the loop over the parts that ends in `UpdatePartPositions`. The camera holds the game's whole view, and the overlay shows that at `fHudScale` (0.6) of the eye's width. So the boxes were squeezed towards the middle, as the quest markers were before `bMarkersOnOverlay`. Now the parts' call (+0x1215) gets a copy of the camera with the overlay's frustum (`markers::OverlayCamera`, the markers' `Refrustum`, both eyes' average; the copy is made first and its matrix checked against its frustum, as the menu's job thread may meet an eye's camera half placed). The target's own call (+0xab6) is left alone. Given the overlay's camera too (`pof1`), it changed what the menu showed, not what it selected. The selected index stayed on the right raider, the one the gun picked, for 6 s ("selected 2 (FF00104E)" every second), while the stills showed the left raider highlighted with his boxes. Why isn't known. The right raider is inside the overlay, near its edge: pof2 draws his boxes on him. A part outside the overlay has no box, inferred from the markers; no run has put a selected target outside it (`pxo1`'s head turned the wrong way, bringing the right raider towards the middle). The boxes are at the overlay's depth, `fHudDepth`, not the part's.

It's off in the user's INI again. With only the parts' call remade, the menu still lagged the selection once in three runs. In `pxo1` it showed the left raider with his boxes 0.55 and 1.55 s after the gun picked the right one, the selected ID on the right one in the once-a-second line throughout; `pof2` and `fin0` showed the right one by 0.66 s, as all four off runs did (`pof0`, `pof3`, `pxo0`, `gpu1`). Why isn't known. The next step is to log what the menu shows as selected beside the index, each frame for a second after a change, on and off.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `pof2` | parts only, on; `bGunPick=1` (the user's INI) | vgp9's setup | 10906 projections remade, 2 left; the selection followed the gun at both swings; in both eyes' stills the boxes and hit chances on each selected raider's head, chest and arms: the left one before and after, the right one between | measured |
| `pof3` | off, the same build | the same | the same two changes; the right raider's boxes beside him, towards the middle of the view, the left raider's above and right of his parts | measured |
| `pxo1` | parts only, on (HEAD, 33a785f); the head turned 15 degrees at 16 s (to the right, as it turned out) with the gun pointed down, and back at 20 | vgp9's setup | the selection on the right raider from the pick at 2.2 s to the end; the stills 0.55 and 1.55 s after the pick show the left raider with his boxes, the one 2.55 s after (the head turned) the right one highlighted | measured |
| `pxo0` | off, the same | the same | the selection the same; the right raider shown 0.65 s after the pick | measured |
| `fin0` | the user's INI as it was then (`bGunPick`, `bPartsOnOverlay`, `bLeaveView` all 1 from it), with only `Input.sRightMenu=VATS` and `VATS.bLog=1`; HEAD's DLL (33a785f) | the same | the three read from the INI; 10768 remade, 8 left; the selection followed the gun at both swings; the boxes on the selected raider in both eyes; 0 frames a second with the frustum changed in either eye | measured |
| `pof1` | both calls given the overlay's camera (an earlier build) | the same | 9031 remade, 1 left; the gun pick selected the right raider at the first swing and the index stayed there for 6 s, but the stills between the swings show the left raider highlighted with his boxes and nothing on the right one | measured |
| `pof0` | off, the pof1 build | the same | between the swings the right raider highlighted, his boxes a little to his left, towards the middle of the view | measured |

**The hit chance above the target (`[VATS] bFloatChance`, off in the repo, on in the user's INI since 2026-11-14).** The user's play test: VATS's hit chances were grouped on the overlay, by the body HUD, not floating in the world as FO4VR has them. What FO4VR does, read from Fallout4VR.exe 1.2.72 (`../fo4-vr-plus/re`): a `WSVATSModel` (vtable 0x142d69278, made at 0x140c915b0 from `Data\Meshes\world_enemyBar.nif`) holds the menu's movie, `world_VATSMenu`, on a panel in the world. Each frame 0x140c916f0 places it: the target is VATS's (+0x90), its anchor the target's `Head1` body-part node (0x140dc0740), else its position plus its height (0x140dd7130); then up by `fVATSX:VRUI` 0, `fVATSY:VRUI` 0, `fVATSZ:VRUI` 45; turned to face the headset's node with the world's up; sized `fVATSScale:VRUI` 0.6 plus (the distance less `fDynamicScaleMinDist:VRUI` 40) times `fDynamicScaleFactor:VRUI` 0.003 when `bVATSDynamicScale:VRUI` is 1. In a scope the size is divided by the zoom, at most `fVrMaxFOVMultiplierForScaling:VR` 4 (0x140efa840). FO4VR never calls the movie's `UpdatePartPositions`, `SetPartChanceToHit`, `SetSelectedPart` or `RefreshActionDisplay`, and empties its `PartInfos` (0x140bf01b0); it sends `SetTargetHitChance` for the selected part and `SetBodyPartHealthPercentage` (0x140bedbf0). So it shows one panel, the selected part's chance, above the head, with no box on each part (inferred from the calls; FO4VR isn't installed, so its movie and the mesh weren't seen, and the panel's look and size in metres aren't known).

NGVR does it with the hand HUD's pieces: `[HandHud.VatsChance]` cuts the selected part's box from VATSMenu (`sElements=MenuInstance.PartInfos[GraphicInstance.TintedContainer.AnimationInstance.Name]`: the element of the array whose `Name` is shown, as the movie's `UpdateElementVisibility` shows the name only on the selected one; `bSelected` is private and reads as undefined). With `bFloatHideOtherParts` (1) the others are faded out (alpha 0), so nothing is left on the overlay. The movie is updated on the UI job threads and a reading can find every box hidden, so the last element found is kept. `sOn=vats` hangs the piece where `Vats.cpp` puts it, on the main thread before the eyes: the selected target's `Head1` node, else the top of its bound, else its position; up `fFloatUpUnits` (45); facing the eyes; at `fFloatScale` + (units away − `fFloatScaleFromUnits`) × `fFloatScalePerUnit`, FO4VR's numbers. `bFloatChance` adds the piece when it isn't in `sPieces`, and the pieces are read every frame while VATS is up. It also replaces the parts' world-to-screen call (ID 2224771 +0x1215, `bPartsOnOverlay`'s hook): each part goes round the middle of the stage as it stands round the target's chest (50 units below the head node), seen square from the player, its right and the world's up, `fFloatPartsSpread` (0.003) of the stage a unit, and the call returns true. Which way is right and up on the stage comes from the game's own projection of the head and of points 64 units right of and above it, so only the camera's turn counts, not its place or zoom. Left to the game, with a scope the selected box jumped between two places in the layer from one update to the next, (661 329) and (612 390), and was hidden at the second, so the cut, taken at one update with the bounds read at another, held nothing from the second second on (`vfs3`: 0 of 7044 pixels lit where the quad sampled, though the quad was placed and faded in). The cause of the jump isn't known; the scope's render moving the world camera while the job thread projects is a guess. Every part at one point (`vfs4`, d6a788f) kept the box still, but then the stick no longer changed the part (`vfp1`): the game picks the next part by its direction on the stage. `bPartsOnOverlay` does nothing while this is on. The size in a scope isn't divided by the zoom, as the panel isn't seen through the scope's picture. Not done: the flat VATS's name and health bar at the top of the view (`RAIDER`) stays on the overlay; FO4VR's model loads `world_enemyBar.nif`, so it may hang that bar in the world too (inferred from the name only).

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `vfl9` | on, the hunting rifle (no scope) | one raider about 300 units out, VATS by R32 | the panel above his head: TORSO, the health bar, 95; disparity 68.2 px against 68.6 px for his body, so at his depth | measured |
| `vfl10` | on | the raider about 780 units out | the panel there, larger: x2.79 against x1.38 at 299 units | measured |
| `vfl5` | on, before the last-kept element | vfl9's | no panel: every other reading had all the boxes hidden | measured |
| `vfs3` | on, the boxes as the game places them; the recon scope forced | vfl9's | the cut lit at (661 329) the first second, then 0 of 7310 at (612 390); the readings alternated, the selected box hidden in every second one | measured |
| `vfn2` | the same, the 10mm | the same | the box steady at (670 330), 1731 to 2061 lit; the panel drawn | measured |
| `vfs4` | on, every part at one point (d6a788f); the scoped rifle | vfs3's | the box at (609 309) throughout, 1593 to 2174 lit; the panel above the raider in every still | measured |
| `vfn3` | the same (d6a788f), the 10mm | the same | the same | measured |
| `vft2` | the same (d6a788f), two raiders; the gun swung 30 degrees right at 14 s and back at 20 | vft1's | the gun picked the second raider and back; the panel above each in turn in the stills | measured |
| `vfl12` | the same (d6a788f), the scoped rifle; the head turned 30 degrees right at 16.5 s | vfl9's | the panel stayed above the raider; the whole box (brackets, name, bar, chance) in it; nothing left in the middle of the view | measured |
| `vfp1` | every part at one point (d6a788f); the 10mm; the left stick right at 15 s, the right stick right at 17, the left up at 19, the right up at 21 | vfl9's | TORSO throughout: the stick changed nothing | measured |
| `vfp0` | off, the same | the same | the right arm at 16 s, then other parts, the head at 20 | measured |
| `vfp2` | on, the parts laid out (this build); the same flicks | the same | element 0 (TORSO) to 3 at the left stick right, to 1 at the left stick up; the panel RIGHT ARM 92, then HEAD 44; the cut lit throughout, the box at (609 309), (686 252), (609 166); the right stick did nothing, on or off | measured |
| `vfp3` | the same, the scoped rifle | the same | the same changes; one still, after the head was selected, has green streaks from the head's highlight down and left, in the world not the panel; not seen again in `vfp5` or `vfp6` | measured |
| `vfh1` | the same, the 10mm, `bFloatHideOtherParts=0` | the same | the other boxes on the overlay round its middle; the nearest overlap the selected one's cut, so the panel shows their edges too | measured |
| `vfp5` | off; the scoped rifle; the left stick up at 15 only | the same | the head selected; no streaks in 5 stills | measured |
| `vfp6` | on, the same | the same | the head selected, the panel above it; no streaks in 5 stills | measured |
| `vfp4` | off; the scoped rifle; vfp1's flicks | the same | the right arm at the left stick right, then a leg at the left stick up | measured |
| `vfs7` | on (f52a9b9); the 10mm; the left stick up at 14 s, the trigger at 16, VATS closed at 20 | the same | the head selected, the panel HEAD above it; the trigger pressed but no shot launched, AP 70 at 15 and 19 s | measured |
| `vfs8` | off, the same | the same | four shots at the trigger, AP 70 to 42, the head shot off | measured |
| `vfs9`, `vfs10` | on, the same | the same | a shot each at the trigger: AP 70 to 52.15 and to 56.35 | measured |
| `vfs11` | off, the same | the same | no shot, AP 70 at 15 and 19 s: the missed shot comes with the setting on or off (2 of 5 runs), so it isn't this; why isn't known | measured |
| `vft3` | on (f52a9b9); vft1's two raiders, the left stick right at 16 s after the swing, up at 22 after the swing back | the same | the panel above the second raider, on its arm after the flick, then above the first, on its head after the flick | measured |
| `vfo1` | on; the head turned 60 degrees right at 16.5 s | vfl9's | the raider out of the eye's view as well, so nothing shown either way; it doesn't test a target outside the game's view alone | measured |
| `vfr1` | on; VATS closed at 16 s and opened again at 20 | the same | VATS up again at 20.2 s; the panel back above the raider, TORSO, in both eyes | measured |

### The VATS crash of 2026-11-15: menus freed while open (`MenuRef.h`, ba9a699)

The user's play test: a raider's head and hair stretched into a green "wing" in VATS, another raider they hadn't hit did the same,
then the game crashed. The crash log: VATSMenu's destructor, in its list of target parts (0x140b21fd0, each FXPartInfo's
destructor), reached from a UI lookup by name (0x141a80320) that the actors' processing calls on the job threads.

The cause: CommonLibF4's `Scaleform::RefCountImpl::AddRef` (`include/Scaleform/R/RefCountBase.h`) makes a `REX::TAtomicRef` of the
count and then increments the plain field, so every copy of a `Scaleform::Ptr<IMenu>` was an unlocked add. `UI::GetMenu` returns
one; `UI::GetMenuOpen` makes one and drops it; NGVR called them at 35 places, VATS's every frame. The game's own AddRef and Release
(0x141b19130, 0x141b191b0) are `lock xadd`. A lost add left VATSMenu one short, and the game's lookup freed it while it was open.
Upstream (77b0d34) still has it; nothing was filed. CommonLibF4's NiPointer and BSTSmartPointer counts are atomic.

The fix: `menus::Get`, `GetOpen` and `IsOpen` look a menu up under the menu map's lock (ID 2707105) and take a locked increment
(or no reference, for `IsOpen`); `menus::Stack` copies `UI::menuStack` under the game's stack lock (ID 2707104, 0x143dbd368:
`ProcessMessages` takes it to write, the game's own walks to read, recursive for its writer) into held refs, walked without the
lock. Every former `GetMenu`, `GetMenuOpen` and `menuStack` walk uses them. `[Debug] bAtomicMenuRef=0` takes the old unlocked add.

| Batch | Runs | What | Result | Measured or inferred |
|---|---|---|---|---|
| 406 to 412 | gvs1 to gvs16 | the user's F10 place, VATS, shots or none; the physics step, `bUprightParticles`, `bFloatChance`, all VATS changes, the hand HUD, the hidden hints each off | crashes with each off: none of them stopped it; every quit with VATS open crashed | measured |
| 413 | 6 and 6 | VATS held 31 s, no shots; `menus::Get` only, `bAtomicMenuRef` 0 against 1 | 5 of 6 and 4 of 6 crashed: two kinds, freed while open, and in the part list as VATS closed | measured |
| 414 | gvu12 | `Get` with the wait below, `GetMenuOpen` still unlocked | freed while open in the menus' advance, 15 s in | measured |
| 415 | 5, 5, 5 | `Get`, `IsOpen` and `Stack`; the wait off, on, and on with `bAtomicMenuRef=0` | 5 of 5 and 5 of 5 fine; 5 of 5 crashed within 17 s, freed from the game's lookup | measured |
| 415 | | which of `IsOpen` and `Stack` stopped the crash at the close | both went in together | inferred |
| 416 | gvx1 to gvx3 | gvs1 again on d32ce12: the user's place, VATS, six shots, the quit with VATS open | 3 of 3 reached the quit, no crash log; the shot arm still goes to blood mist | measured |

With `bAtomicMenuRef=0` NGVR now takes more unlocked adds than before (one per menu per stack walk), so 415's third arm shows the
mechanism; batch 413 is the before.

`[Stereo] bWaitForUiJob` (33c96b0, off in the repo and the user's INI). The game runs `DrawWorld::Imagespace` only after it waits for
the UI's frame job (ID 2227547: `ProcessMessages` at +0x5e, the menus' advance at +0x6a, the wait at 0x140c383a5); its interface
renders read the menus and VATS's parts. Ours, the left eye's and the scope's, run inside the world render before that wait, and
overlapped the job in about one frame in five (2275 to 3769 a run in 415's first arm; the game's own pass 0). With it on, a timed
mutex keeps them apart: 0 overlaps, 1643 to 3686 waits a run, no time-outs; the time the waits cost wasn't measured. No crash has
been traced to the overlap (415's first arm, 5 of 5 fine without it). The UI is also advanced from 0x140bd75c1 and 0x140c34751,
which the hooks don't cover, and in gvw31 and gvw42 the left pass ran twice per hooked job: frames whose UI went another way.

Open: the stretched head and hair, and the unhit raider's, aren't reproduced; the harness shows the shot arm going to blood mist,
with the crash fixed as before it (gvx1), so that's separate, and may be the game's slowed blood. Whether they went with the crash is the next play test's question. Prompts' every-frame walk of
small menus, and HandHud's reads, run as UI tasks before `ProcessMessages`, so not during the advance.

### Code review 2026-11-16: what's left

Four reviewers read `src` for races, hook checks and bugs: three by area (rendering, input and hands, menus and the rest), a fourth
the files and ranges the three left. The `*Logic.h` headers were searched for divisions, inverse trigonometry and indexing, and the hits
read; they weren't read through. Fixed: the menu references (above), `menu::Close` (24d90fa), Reload's load order (d3129b4), HandHud's
settings snapshot (18607e4), DLSS after it gives up (0f8b00a), the back buffer's copy size (d9e3d3d), the analogue triggers against the
reload (955cadd), eight restart labels (764e7ce), dead code (d32ce12), the scope's AO history (4c65b42, below), ArmorSpeed's time
limit, which started again the next frame (b7b332f, below), Particles' hook site checked by its target as well (c40606e; `agc9` "hook
on", its failure branches not run), and Quick's favourites count bounded like its other stack walks (9c46394, not run). Found, checked against the code, then fixed or tested on 2026-11-16 at the user's word ("What decision do you need from me here?"):

- Recoil by weapon: with `bViewRecoil=0` every modded gun kicked at `fRecoilReferenceDegrees`, as NGVR zeroed the aim model forms
  before the game made the guns' runtime copies from them. `[Hands] bViewRecoilEquipped` (559f195, repo off, on in the user's INI)
  leaves the forms alone and reads each equipped gun's own copy at its first shot, then zeroes that copy. `rke1` (old) 1.50 from the
  reference, `rke2` 1.25 from the copy with the pitch flat at -2.200, `rke3` (the game's own view kick) pitch -2.2 to -11.45. The
  user's INI also has `fRecoilRifleOneHand`, `fRecoilShotgunOneHand` and `fRecoilHeavyOneHand` at 3 (the user: a two-handed gun
  kicks a lot more with the second hand off it). `rcq1` (`batch-428.sh`, the user's INI, the Hunting Rifle): the equipped copy's
  kick 5.20 degrees, so the gun's own strength is 5.20 / 1.5 clamped to 3; one hand "3.00 times 3.00, up 36.00 degrees and back
  9.00 units", two hands "3.00 times 1.00, up 12.00, back 3.00", against `rcp1`'s 6 and 4 when every gun was the reference. Measured
  in the log; not felt.
- Throw: `OnLoadStarting` at PreLoadGame puts a throwable in hand back and resets the state under a lock Update also takes
  (a14599e). `mrg6` (`batch-426.sh`): a frag held, saved, loaded: "put back (a game's loading)", then taken again on the loaded game.
- Throw's and Reload's tree changes from the camera's update, which overlapped the world render in 23 of 7800 renders (`mrg6`), all
  in the first 12 s or so after a load (each 600-render window's line is logged at its end; the frag was taken in a window with 0):
  `[Camera] bTreeEditsBetweenRenders` (bf19668, repo off) skips Throw, Grab and Reload's step for a frame while a world render is
  under way, at most three frames in a row, and a render waits up to 5 ms for one already running (`TreeGuard.h`). `teb1` (on):
  overlaps 1, 7, 12 in its windows, edits held off 1, 7, 13, the render never waited; the throw as `teb0` (off). `teb2` (on):
  Reload's measure as `mrg3`. The overlaps are measured; that one ever tore the tree isn't: none was seen.
  On the user's INI as it is (`batch-433.sh`, c701a4c, the end now marked after every imagespace call and at most three frames
  held in a row), per 600-render window: `qmg2` (Pip-Boy, quick menu) at most 11 held of 12 overlaps, `tmh1x` (terminal) 1 of 4,
  `mrg8` (a load with a frag in hand) 10 of 10, `mrg9` (the scope) 1 of 3, `gvx4` (VATS, the work run from SkippedStep 600 times) 1,
  `wsg3` (workshop) 19 of 29; never let through after three, the render never waited. Each did its work: the favourite used, the
  terminal pressed, the frag taken before and after the load, seven VATS shots, the turn -44.7 and push 369 to 468.
  Outside the guard: Throw's put-back at a load (F4SE's message thread, during the load) and VATS' bShowHands, one cull flag cleared
  from the camera's update. Reload's measure runs on the render thread, which draws.
- Workshop: `[Workshop] bStepsAsTasks` (49fdef8, off) runs the stick's steps and the nudge as F4SE tasks. `wsg0`/`wsg1` and `mrg4`:
  the same turn (-45.1, -44.8) and push (369 to 470, 469) either way, on the task threads when on.
- RenderTargets: `DropUiDepth` releases the UI's own depth copy when the main depth target is made again (f2c7670). Not run: nothing
  has ever remade it.
- Weapon-change caches in Hands (seven) and the scope's lens cache are NiPointers (8634007).
- OpenXR's Haptic locks against DestroySession (e669d54). Built, not run.
- Melee's five call hooks, Markers' and Hands' launch check their call's target before going in (bb17122, `callsite::CallsTo`).
- Duplicates now shared: `CallSite.h` (bb17122), `ShaderCompile.h` (0982a80), `HavokUtil.h` (190a8bf), `PoseMath.h` (cac2259),
  `EquippedWeapon.h` (136c716), `GfxValue.h` (dbceb81), `hands::FormKey` (270bad4).
- A gun holstered mid-reload (the magazine shrunk to 0.001 while out): not reproduced. `rhm4` and `mrg3` (`batch-423.sh`: the 10mm's
  magazine dropped, the gun put away and drawn again) measured "bound 15.9 across" on both draws, and the still shows the gun with
  its magazine. No change made.

The merged build against earlier runs (`batch-425.sh`, `batch-427.sh`), measured: `mrg1` the throw as `tps2` (taken, pin, thrown,
count 5 to 4; 9.4 m/s against 8.5, the fake hand's sampling); `mrg2` the crate taken and held as `push1`; `mrg3` the magazine as `rhm4`;
`mrg5` the no-scope roll as `agc4` to `agc7`; `mrg7` (attach at the load, move and equip by timed commands at 4 and 4.5 s) the Long
Scope at 10x, its picture with its own AO history. In each of `mrg1` to `mrg7` and `rcq1`: shaders ready from all three, the launch,
melee, markers and particles hooks installed, no warnings but Streamline's and Markers' old frustum line at `mrg6`'s load (in 326
earlier runs). The paths those didn't take (`batch-431.sh`, `batch-432.sh`): `qmg1` against `qfw4`, the Pip-Boy panel by the laser,
its favourites cross, the quick menu's favourites wheel using Right 1's 10mm (further than `qfw4`, whose favcross failed then);
`tmh1y` against `tmh1z`, the terminal's laser lines and press the same to the third decimal; `mcm11` against `mcm10`, the MCM tab's
XDI page read the same (nothing clicked); `stb10` against `stb7`, a stab with the five call hooks' lines (the blow, HitData, the
nearest node, the limb finder's pick and limb), the blow at 76 against 89 above the feet: `tc2.sh` stands the player differently.
`stb8` and `stb9` never equipped the knife (stb7 had `sLaterCommands=player.equipitem 913CA`), so no stab: the harness, not the code.

In the user's INI since 2026-11-16: `bViewRecoilEquipped=1`, `fRecoil{Rifle,Shotgun,Heavy}OneHand=3`, `[Workshop] bStepsAsTasks=1`,
`[Camera] bTreeEditsBetweenRenders=1`. A step queued as a task that runs after workshop mode has ended does nothing: StepStick,
StepMove and UpdateNudge each check the mode and what's held as they run (read in the code, not run).

Still open:

- The left eye's AO is grainy while the scope's picture renders, before the history fix and after it. The scope's AO history was the
  left eye's (`g_eyeIndex & 1`), now its own slot (4c65b42). `agc1`, before: the left eye's rt48 the same bytes as the scope's. `agc8`,
  after: left and scope differ by 13.77 a texel. Speckle, texels off their 3x3 median by more than 20, in the left eye: raw rt28 1326
  before and after, rt49 11681 and 11492, rt50 4408 and 4328, so the fix neither cleared nor worsened it; `agc2` (old build,
  `iAoFirstPerson` 0) the same (1273, 11438, 4360). With no scope picture (`agc5`) 239, 1177, 480; the right eye about 200, 620, 400
  in all. Measured. Something the scope's render leaves (its inputs or constants) is the likely cause: inferred. The left eye's final
  stills show no grain to the eye. Next: a debug switch skipping the AO in the scope's render.
- ArmorSpeed's time limit (b7b332f), `batch-421.sh`: `pcap1` (fixed) one "1 -> 1.05" each way and one time limit, `pcap2` (before)
  the multiplier set again 6 to 7 ms after the limit. Measured; fixed.
- PlaceCamera's statics are written from the camera update and the render thread (`Camera.cpp` 374-491), the known race, wider.
- Panel and Terminal call movies' NotifyMouseState and GetViewport from the render thread, off the UI's thread.
- Smaller: Blit::Init retries each eye after a failure; `g_eyeHistory` keeps raw camera pointers; Hands' flame map and bone cache
  unlocked; GameSpeed patches part-way if a later site fails.
- The installed NGVR.ini was found to be the repo's on 2026-11-16 (from some run after `batch-412`); put back from the user's
  reference copy, and `wr.sh` now refuses a run when they differ. The cause, found 2026-11-17: `testrun.sh` restores
  the repo's NGVR.ini on exit, and a batch had called it without `wr.sh`.

### The 2026-11-16 night play test (the user's 23:17 session; `logs/play/NGVR-20261116-231753.log`)

The user's answers are in `shots/work/playtest-open-2026-11-16.md`; what's left and what's new to check is in
`shots/work/playtest-open-2026-11-17.md`. SteamVR failed (-203) as the game quit; the session's log was kept by `keeplog.sh` and
`withini.sh`. Addictol wrote no crash log for it. Each fix below is its own commit and its own setting.

- NPC hair in VATS (`[Game] bPhysicsStepGameInVats`, 39b66b9, on in the repo). With one short Havok step a frame in VATS, hair and
  other cloth bones stretched out tens of metres from the head (the user saw them grow, then go back on leaving VATS). `[Debug]
  bLogStretch` (2fb6ed3) measured it: `vf3` (off) 26 to 1519 units; `vf1` and `vf2` (on) held at 11 the whole time.
- The bolt learned backwards (`[Reload] fBoltLearnSeconds`, 21204c1, default 2). DrawBolt learned any game write to WeaponBolt's local against
  its rest. Closing the Pip-Boy or taking a Stealth Boy writes a pose read as -180 degrees and 17.7 cm, and that stuck for the
  session, so the recon rifle's bolt turned the wrong way. Now only writes within 2 s of a shot are learned. `bl0` (0, the old way):
  90 degrees and 8.8 cm after the shot, then -180 and 17.7 cm after the Stealth Boy; `bl2` (2): the same 90 and 8.8, and "not
  learned" for the -180.
- Out of power armor sooner (`[Camera] fPowerArmorFadeHoldSeconds`, 583425b, default 0.15). The game wants a 0.4 s hold
  (`fPowerArmorExitDelay:Controls`, the same in FO4VR) and its camera starts 0.43 to 0.46 s after the press in the harness, 0.87 s in
  the play test. The fade now starts 0.15 s into the off hand's hold; a release before the game's 0.4 s, or 1.5 s held, brings the
  view back. Input latches whether the press began in the armor, since the armor flag clears about 7 ms before the camera's state 9.
  `fhh0` (0): black at +0.66 to +0.98 s from the press; `fhh1` (0.15): fading from +0.17, black at +0.48 s (mean brightness of the
  left eye's stills, `shots/work/s1112/fadecurve.py`).
- Grenades in VATS (`[Throw] bInVats`, 9b5a24a, 1 in the repo, 0 in the user's INI). `twv1`: a frag taken from behind the back with VATS
  open. `twv0`: the one in hand "put back: VATS is up", and nothing taken while it stays open.
- The VATS part keep (`[VATS] fGunPartKeepDegrees`, 0cf1038, 0 in the repo, 3 in the user's INI; `fGunPartChangeSeconds` 0.25 in the user's
  INI, FO4VR's `fVATSTargetChangeDelay:VATS`). Another part must be that many degrees nearer the gun's line to take over. `pkw0` and
  `pkw3` (`batch-510.sh`): in VATS on FE009963, the gun's pitch wobbled 31.5 to 33 every 0.3 s for 6 s across where `pk0` changed part,
  `fGunPartChangeSeconds` 0: 22 changes at 0, none during the wobble at 3 (its two came as VATS opened and at the move to the start).
- One glass under the wheel (`[Quick] bHudStyleOneGlass`, 2c98e24, on in the repo). `og0`: light spokes between the parts over a bright sky;
  `og1`: one dark sheet. The workshop palette the same: `wpl0` each button on its own glass with light gaps, `wpl1` one sheet
  (`Workshop.bPalette=1`; the user's INI has the palette off).
- The bench's gun under the menu (`[UI] bInspectUnderMenus`, c5b6d30, on in the repo). `DrawKeyedUnder` (Blit) draws the inspected item keyed
  under a copy of the menus' layer. The bench's 10mm stays above the menu's text in every mod page tried (`wbmd`, `wbms`), so the
  test is B's "Exit Station?" box, just under the grip: `wbq0` (1) the box over the grip, `wbu0` (0) the grip over the box's CANCEL.
- The auto-aim window (`[Game] fAutoAimScreenPercent`, 49d89b2, 25 in the repo, FO4VR's `fAutoAimScreenPercentageVR:VRUI`). The enemy bar shows
  the game's auto-aim actor, picked inside `fAutoAimScreenPercentage` (6 here; its one read is 0x140da2efb in the pick 0x140da2dd0).
  `awg25`: the bar 0.14 s after turning to a raider 9 degrees off; `awg0` (the game's): none. Shots unchanged at 9 and 14 degrees off
  (`awt`, `aws`). `awh` had no drawn gun and no `startcombat`, and showed no bar either way.
- VATS's critical meter on the right hand (`[HandHud.CritMeter]`, 0d45730, not in `sPieces` by default; in the user's). The game shows
  `BottomCenterGroup_mc.CritMeter_mc` under the compass in VATS, and the compass is on the left hand. `crm1`: "CritMeter is at (508 596 274
  46)", an empty CRIT bar under AP on the right hand; `crm0` none.
- The Handmade's magazine (`[Reload] bWellMouthAtParts`, ab19243, 0 in the repo, 1 in the user's). A held magazine was taken in
  only once it came up from its whole length below the seat; the Handmade's 30-round magazine is 13.3 units long and the parts round
  its seat end 4.5 down (`hmp`), so one brought in from the side was pushed away by the receiver. `MouthAtParts` (`WellLogic.h`) finds
  that depth from the parts the seated box overlaps. `hm0`: lined up 8 units down, pushed, never in; `hm1`: "into the well", seated,
  count 31. The magazine log line "for the left controller: the magazine seated at" gives a test's left hand its target.

Not fixed when the list was written: the scope's picture showing the scope (23:19:28, left eye only), the laser rifle's split
beam, the plasma rifle's scope place (all three below), terminal text.
The workbench's way in and out: in the user's log the bench's view came 0.26 s after the press (0.13 s in the harness, `wbq0`). On
the way out B brings the game's "Exit Station?" box (ExamineConfirmMenu), and from its A to camera state 0 took 1.51 s (`wbq3`);
`ngvr.act ActionInteractionExitQuick` (AACT 0x2248C) as the menu went gave 1.36 s (`wbq4`), no real gain, so nothing was built.
A first `bTurnBeams` (the beam turned onto the drawn muzzle's y) was tried in a harness pose and dropped: `lbs1` logged the moved
beam's y 0.4 degrees off the drawn muzzle's already, and `lbt1` still split; the one built later is below. `additem 9983B` rolls a different laser each run; pin one with `cf
"ObjectReference.AttachModToInventoryItem"` (`batch-517.sh`).

Fixed after the list, with what the harness found (`shots/work/s1112/batch-517.sh` to `batch-586.sh`; the user's F10 lines replayed):
- The F10 replays. The "where: again" line had each hand's pose but not the buttons held, and at both F10s of the laser and the
  plasma rifle the user held the left grip: a two-handed hold, which aims the gun from the right hand to the left. The one-handed
  replays aimed elsewhere (`psr2`: 22 degrees left and 22 up of the user's scope). The line now ends with the presses as ` 1:L4`
  (ba657e9, `wh1`); a replay that draws the gun after them presses them again once it's out (`6.5:L4`). With that, `lbf2` shot
  along (0.0588 0.9855 -0.1594) against the user's (0.0621 0.9855 -0.1582), and `psr7`'s scope looked (0.935 -0.235 -0.265)
  against their (0.936 -0.238 -0.260). An earlier note here had `lbf1` 75 units and 130 degrees off: that compared against the
  wrong shot. Against shot 186 it was 15 units off, 14 of them height, and 20 degrees high: the grip. The height left over is
  `fHeightOffset`: at 0 a replay stands about 51 units below the user, at their 0.85 about 14 above.
- The laser's split (item 26). The Automatic Laser Rifle (receiver 12ECED, iron sights 1877FA, Spinning barrel 997C9, full stock
  91FB6, no muzzle 4F21D). Two causes:
  - The glow's line. `bPlaceBeams` moved each beam but left it along the game's aim from the animation's gun, so the wide glow left
    at an angle to the thin line to the hit: 12 degrees at the ground 2 m ahead (`lbn0`), 2 to 3 at a far wall (`lbw1`).
    `bTurnBeams` turns each beam onto its own line, from the drawn muzzle to its first impact, else the way it's moving
    (2c00a54). Onto the drawn muzzle's line alone (15df889) it collapsed a Beam Splitter's (20BD1) five beams into one (`lbx1`);
    per beam they fan out as without it (`lbx0`, `lbx2`). The reference's angles hold the game's aim, 12 degrees off (`lbn2`).
  - The right eye's step. `bBorrowRightEye` kept the left eye's colour after its whole world render, the forward stage's effects
    included, and composed it into borrowed pixels by the depth behind them; the glow has no depth, so its borrowed part landed
    off the right eye's own (`lbr0` off, `lbr1` the step; `sSkipStage` `forward:1`, `lbk0`, took the glow out of the right eye
    only). `[Stereo] bBorrowBeforeForward` (6bd51b5, on) keeps the left eye and composes the right as each reaches the forward
    stage (0x21fa036), so each draws its own effects over every pixel (`lbb1`). The highlight mask stays at the worlds' ends: kept
    before forward it was stale and tinted the right eye's sky in VATS (`vhb1`; `vhb2` clean). Fire and smoke (`fbs0`, `fbs1`),
    the scope (`sfb1`): as before. Cost about 0.3 ms GPU a frame at Boston Common (`gbf0` to `gbf3`, two pairs): the right eye's
    forward stage over every pixel, and in the left eye the keep's four copies between composite and forward. The left eye's
    lights stage reads 0.24 more with it in both pairs though nothing in that stage changed (inferred: a render pass split or a
    depth decompress for the copies mid-frame). Keeping only the colour there and the depth, motion and normals at the end is
    untried; the depth must match the colour, so it would need the forward stage not to write depth.
  Ruled out earlier: the beam's place at either eye (`lbe0`, `NoteBeamsAtEye`), a move in its own update (`lbe1`), DLAA (`lbd0`).
- Right-edge banding with `bBorrowBeforeForward=1`: flicker in the right eye on 2026-11-17 from 23:20 (the F10s of 23:20:42 to
  23:20:45 never caught it), and the user's own window shot at 23:24:29 (session 232210, the headset off, an overcast sky): grey
  veils in vertical steps across the right eye's sky, more of them toward the left, the far distance repeated at each step. `=0`
  cured it (the user). Cause: the game draws the sky in the forward stage. With that stage skipped in the right eye (`lbk0`) its sky
  stayed at the left eye's pixels (best shift 0, where drawn the eyes' skies differ by 58 of 826 pixels, `lbr0`, `lbb1`, `bbx1o`: the
  eyes' 7% offset at infinity, tangents -1.150 to 1 and -1 to 1.150). So the left eye kept before forward holds, where the sky
  goes, what the colour target last had, the right eye a frame ago, and the right eye borrowed it 7% further right each frame. With
  the right eye's forward stage skipped (`sSkipStage forward:1`) that shows as steps every 58 pixels (`bbk1`: columns 287, 345, 403,
  461, 519). `[Stereo] bBorrowBeforeForwardOwnSky` (5f1c974, on) leaves the sky's pixels unsplatted, so the right eye draws its own,
  as it does past the left eye's right edge (clean in the user's shot): `bbk2` no steps. In play the right eye's own sky pass draws
  over the borrowed sky, and in the test cell always did, the right eye's sky the left's shifted 58 within 0.8 a channel in every
  60-pixel strip: at the shot's spot in two weathers (`bbx1`, `bbx1o` with the headset off), a change from clear to
  CommonwealthOvercast (1C8556) by `sw` (`bbt1`), forced overcast (`bbo1`), and overcast with both hands out of view as in the
  user's shot (`bbn1`, `bbn1o` with the headset off, `bbn2` with the fix). In Sanctuary it doesn't, clear weather and all: the
  timing runs' stills at the user's spot (`sxh2`, `sxh2b`, the sky borrowed) have the user's picture, grey veils in steps at
  columns 594, 652, 709 and 767 and the trees and the pylon repeated, the right eye 22.0 from the left's shifted 58 in the top
  half; with the fix (`sxh1`, `sxh1b`) 3.6, as normal stereo. Why the test cell's sky pass covers it and Sanctuary's doesn't is not
  traced. The skyline is alike with and without the fix (`bbn1`, `bbn2`: 2.97 and 2.99 in rows 330 to 450). The sky's motion vectors were right either way (`bbs1`, `bbs2`, `bbs0`: 0.01 px from the
  camera's 15 at the sky in a turn). Item 26's glow stays whole (`lbq1` as `lbb1`, strips within 0.5; `lbb0` the step), and VATS's
  sky with the highlight mask as `vhb2` (`vhq1`, within 0.8; `vhb1` the old fault, 57). Sanctuary at the user's spot and eye size
  (`sxh`, two runs each): 11.42 ms GPU with `bBorrowBeforeForward=0`, 11.78 with 1 and the sky its own, 11.84 with the sky borrowed.
- The barrier's base in the right eye (the user's F10s of 2026-11-17 23:33:37 and 23:33:42, `bBorrowBeforeForward=0`): along
  the base's left half a light band with a step where the left eye has the ground's dark contact shade. The replay at the
  F10's pose (`baw0`, `baw1`) stood further back, the barrier a third the size, and showed the base alike in both eyes and
  both settings at the stills' 900 pixels. Not reproduced; it comes with 0, so with the banding fixed, 1 may avoid it.
- The plasma scope (item 28), the Medium Scope (1B6361) on 100AE9, at the user's F10 23:28:58 with the grip. Three faults:
  - Grey metal over the picture's left two thirds at the user's height (`psr8`). The game's own first-person pass shows the
    player's `firstPerson3D` again for its cull (MainAccum 0x1421f2793 and 0x1421f2b47: SetAppCulled(false) on `Get3D(true)`,
    FUN_1421f1fd0 culls its children into accumulator 0x143e62330; Render_PreUI puts the flag back), so the scope's render, which
    hid only that node, drew the gun from the head's first-person place with the scope's turn and frustum. `sSkipStage p.6cd0a`
    took it out (`psr13`); `bCullPerEye 0`, `[Body] bEnabled 0`, `bHideBody 0` didn't (`psr9`, `psr11`, `psr12`).
    `[Scope] bHideFirstPersonParts` (8bb4c3b, dev, on) hides the node's children too: `psr16` clean, `psr18` (0) the metal.
  - The scoped left eye lost the whole gun at `fHeightOffset` 0 and showed the picture floating (`psr7`, `psr15`; `psr14` with no
    scope render drew it). With `bFirstPersonInWorld` the render gives the first-person camera (0x143e622d0) the world camera's
    frustum at 0x1421f3271, after MainAccum has culled the first person from it, so each render culled it with the render
    before's frustum: after the scope's, its 0.0294 tangents (`psr24`'s log). `[Stereo] bFirstPersonOwnFrustum` (beb1166, dev,
    on) sets it in CameraPlaced before each render: `psr20`, `psr25` the gun drawn, `psr22` at the user's height as `psr16`. The
    same order makes every render cull the first person with the one before's frustum, so the right eye used the left's and the
    left the last frame's right's: small, and gone too.
  - The picture's disc sat about 1.6 units under the tube and nearly twice its size (`psr10` against `psr16`, the same pose). The
    Medium Scope has no lens shape, so `RearRing` took the box round the points within 0.5 of the rearmost; on `Scope_1.nif` those
    are the mount's two bolts at x 3.3 under the tube, and the box spanned them and the tube's top. `[Scope] bFitTube` (dev, on)
    keeps that box where its circle has points 12 or more ways round of 16, else fits the tube's ring in a 2-unit slice
    (`TubeRing`, ScopeLogic.h). Run offline over all 65 scope models in `Fallout4 - Meshes.ba2`, the C++ on each model's points:
    only Plasma `Scope.nif`/`Scope_1.nif` and `GaussRifleScope_1.nif` change. `psr26` (1) fills the eyepiece ring where `psr10`
    shows the lens; `psr27` (0) as `psr16`. In the game the Gauss rifle's Medium Scope (0D1EB0 with 1C34A2) gathers 1091 points,
    not that model's 1571, and keeps the box (`gsr0`, `gsr1`). Nine more scoped guns with their Short scope and `bFitTube=1`, in the
    game (`batch-546`): the Alien Blaster (`ab0`, its `Scope01_1` at the 12-way threshold offline), the hunting rifle, laser rifle,
    railway rifle, .44, assault rifle, Institute laser, laser musket and pipe gun (`fts1` to `fts8`) all keep the box; no
    "bFitTube)" line. At the plasma F10's pose the eye was off their eyepieces, so their pictures weren't drawn and the stills don't
    judge the box's place. Aligned (`aba1`, both hands 2.8 cm higher), the Alien Blaster's picture was a disc 0.9 units under its
    glass and smaller (`aba0`, `bRender 0`): its `Scope01_1` sits at 12 ways, the old keep threshold. e050a80 keeps the box only at 13:
    offline only that model changes, of the base game's 65 (the DLCs' 19 none: those under 13 ways find no tube ring); in the game (`batch-557`) the others have 16 ways, the Gauss 14, the plasma 9 as before, and the
    Alien Blaster takes its tube's ring, (0.00 -5.25 10.19) r 1.30, concentric with the eyepiece ring (`aba2`).
  The earlier "scope inside the scope, left eye only" (23:19:28) fits the first fault, and the 2026-11-15 "gun and hands gone, the
  scope's picture floating where the eyepiece was" (F10 115213, below) the second: both inferred, not reproduced with those guns.
  That report also had the first person's root culled in a pause trace, which neither fault explains.
- The locker's swing (item 27), fixed (926648f, `[Camera] bUnwrittenRootKeepsHeading`, dev, on). `lkr1` to `lkr8` opened the wrong
  locker; the swing needs locker FE00995F (`prid FE00995F` then `activate player` by console) and the head turning while the menu
  opens. With a menu open the heading stays and NGVR's root turn has the head's turn in it; on an update where the game hadn't written
  the root, NGVR read that back as the game's and added the head's turn again (`lkrf`, by `bLogHeadLag`: 12.8, 26.0, 39.2 degrees as the
  head stood at 25). `lkri` (on) no frame over a degree, `lkrj` (off) 78 frames up to 57.6 (`batch-575`). Head still, no menu, or the
  turn starting 1 s after the open: none (`lkr9`, `lkrc`, `lkrd`, `lkrg`, `lkrh`). `[Debug] fLogHeadLagAfterSeconds` (8439a1f) starts
  bLogHeadLag's 1500 frames late, for a test whose motion starts after the load.
- `testrun.sh` puts the repo's NGVR.ini over the installed one on exit: a bare call in a batch (`batch-510`'s `lkr1`) left the
  user's INI replaced and `wr.sh` refused the next runs. Every call goes through `wr.sh`.
- The chemistry station's glass (item 24, the user's F10 of 22:50:24, `batch-538`): with `bBorrowRightEye` and the forward stage
  borrowed (`glw1`, as the user played) the right eye drew the rack's see-through bottles out of place: horizontal edge peaks over
  rows 470 to 515 of the 900 px still at 394 and 467 in the right eye drawn whole (`glw0`) and at 418 and 474 in `glw1`, the opaque
  posts at 381, 526 and 556 in both; 195 pixels of the bottles' box differ from `glw0` (6% fuzz). With `bBorrowBeforeForward=1`
  (`glw2`) the peaks are `glw0`'s and 15 pixels differ. Why they moved (glass writes no depth, so the borrowing reprojects it with the
  floor behind) is inferred. No new code: that setting is item 26's, already in the user's INI.
- The molotov (item 16, the F10 of 23:21:49, `batch-541`): the user INI's `sHoldModels` 0,-2,-13,0,0,0 holds it neck down (`mol0`);
  0,-2,13,180,0,0, end for end about its middle, neck up (`mol1`). Its rag is 10.9 units from its middle, past `fPinReachCm`, so the
  other hand's grab there missed. `[Throw] sPinAt` (a place on the model, `MolotovCocktail.nif|0,0,24`, empty in the repo) measures
  the reach from there: `pinA` took the pin 5.4 cm from the rag and lit it; `pinB` (empty), the same grab, "12.3 cm from it, past
  [Throw] fPinReachCm 12" (`batch-542`). With `[Throw] bLog` a line a second gives the way from the off palm to the pin in the
  headset's axes, for placing a test's fake hand.
- The combat knife's "freak-out when turned" (item 18, F10s 23:24:55 to :58): not reproduced. `kfo0` stepped through the eight poses a
  second apart, `kfo1` with `bStab` 0 (under 0.4% of pixels differ), `kfo2` with `bRaiseToBlock` 0; no "block: raised" in the user's
  log or `kfo0`. Their heading went 125.9 to 130.7 with the head's room yaw near 0, so they were turning with the stick
  (`bSmoothTurn` 1): `kft0`, the stick at 0.4 for 2 s with stills 0.1 s apart, the knife steady in the hand (`batch-539`, `batch-543`).
  `kfr0` (`batch-547`): the 23:24:57.983 pose rolled -180 to 180 and yawed 0 to 90 in 10-degree steps 0.1 s apart, then the two
  most-turned F10s (23:25:04 roll -162.5, 23:25:07 roll -151), a still every 0.1 s: the knife turns a step a still and stays in the
  hand; -180 and +180 draw the same. Its flipbook tree lines alternate between the animation pose and NGVR's, as always
  (the log reads the tree before NGVR poses it some frames: not a jump). The user's log has knife blows on raider FE009964 at 23:24:45 and 23:25:00 to :05 around the F10s.
- The frag grenade (old 13, "No", F10 23:21:00): `frg1` (0EEBED; `frg0` took the frag mine 0E56C2 by mistake) at the user's pose,
  their `sHold` 0,-2,0,-90,180,0: the grenade by the thumb side of the open fingers. `frg2` (`[Grab] bLog`): the fingers 0.21 0.17 0.17
  0.08 on "a rod 4.0 round", 0.8 of the bounding sphere, where the body is 4.2 to 5.5 across. `[Throw] bFingersFitModel` (dev, on,
  2bcdb5b) closes them on the model's own box turned by the hold (`fit1` 0.29 0.25 0.21 0.08 against `fit0`; the molotov's box to z
  26.3, the wick's own place in it; on the old cube the molotov's fingers were all in it open and closed through the glass, `mlf0`
  1.00 each). The hold was the rest: the grenade's side reached the finger roots, and nearer the palm changed nothing (`fhs2`), nearer
  the fingers less (`fhs3` 0.12), toward the wrist more till a fist in front of it (`fhs7`, `fhs10`). -3,1,0,-90,180,0 closes them
  over its top, 0.50 0.50 0.46 0.33, nothing through the back (`fhs8`, `batch-552`); the old cube there gives 0.46 0.46 0.38 0.42 0.38
  (`fhs12`), so the hold does most of it. The molotov at -3,0,13,180,0,0, 0.50 0.46 0.46 0.33 (`mlh2`, `batch-553`). Both in the
  user's INI (`grenadewrap`, `molotovwrap`) and NGVR.ini's examples; `gwv1`, `gmv1` (`batch-555`, the installed INI, no overrides)
  give the same, the molotov's pin still at its rag.
  The hold is every throwable's without its own: the frag mine (`gmn1`, `batch-562`) curls 1.00 0.08 0.04 0.29 0.04 on its 15-unit
  disc, nearly open as at the old hold (`mnf1`). The fitted thumb reads 1.00 on all three, where the cube gave 0.46: all its bones
  start in the box, so CurlToTouch closes it fully. `gtv1`/`gtv0` (`batch-563`, six angles) never show it inside the grenade, but it's
  hidden in most views: not proven. The left hand is untested.
- The knife against a body (item 18): `kfc1` (`bStab` 1) and `kfc0` (`batch-554`), slashes at 4 m/s and pushes into raider FE009964
  (its health raised), a still every 0.1 s: four and three blows, the knife in the hand in every still. No stab, but no test of one
  either: at the user's pose the blade points (-0.11 -0.04 0.99), straight up, and the pushes ran 51 degrees off it, past
  `fStabConeDegrees` 35 (stb1 found the same, blade up as a pistol is held; stb2 stabbed at pitch -50). The user's log has `bStab` 1
  and no "the blade went into" all session.
- What it was (db9f8cb): every melee weapon the user took came from the Pip-Boy, and its line and bodies were measured in the
  Pip-Boy's hold, 224 units off, from (-12.8 -173.0 145.2) on the hand (the 2026-11-13 log too). Reproduced in `mpb2` (`batch-559`),
  the strike line 2.7 m from the player; `mpb7` (`batch-561`, the fix off) loses the arm and knife from 3 of 11 stills of kfr0's
  sweep and puts the fist in the camera in another; `mpb6` (on) waits, measures 0.45 s after the Pip-Boy closes at a 5.6-unit hold,
  and keeps the knife in the hand. The user's 24 to 38 m/s blows were likely the line 3.2 m off (226 units) turning with the wrist (inferred: a
  good line struck at 19.8 m/s in `mpb8`). 08a24b7: the sledgehammer settles at a 32-unit hold only after it's drawn, and was
  measured mid-draw at 15.8 even plainly before db9f8cb (`sgp7`), its line 16.9 units along the handle; still is now by time
  (`fWeaponLineStillSeconds`) and a settled move re-measures (`fWeaponLineMoveUnits`); plain, Pip-Boy and no re-measure all give 32.2
  (`sgp4` to `sgp6`, `batch-566`). The switchblade from the Pip-Boy waits too (`swb1`). Stabbing measured (`stp1`, `stp2`, `stp4`):
  the blade by fake-hand pitch (40 levels a gun) runs from straight up at the user's 64 to level at -40; thrusts along the head's
  forward stab from -30 down (all four in `stp4`, into the raider's upper arm), -20 is 38 degrees off and a blow. Those thrusts ran
  18.6 degrees down and 22 right of the blade's heading; level along the blade's heading (`stp5`, `batch-570`, the player turned to
  51): the blade 50.3 degrees up (pitch 20) a blow, 31.2 (0) and 11.5 (-20) stabs, 40.7 (10) missed the raider. So the cone alone
  sets it: from the user's 64 (82 degrees up) a level stab needs the hand tipped about 60 degrees forward. `batch-568`: the
  sledgehammer from the Pip-Boy with the left grip 0.3 m down its handle takes two hands ("the palm 5.0 from its line ... 20.1 from
  the main hand") and a two-handed swing strikes the raider at 5.7 m/s, blood where the drawn head meets it (`sgw1`); all three keys
  0, the same swing through the same place strikes nothing and two hands never take hold (`sgw0`): the bad line also explains old
  item 20's "same issue" for the two-handed hammer (inferred). Equipped while sprinting (`mvs1`) it's measured at the sprint's 7.3-unit
  hold, then measured again at 32.2 when the sprint ends: the re-measure's only firing on the final build. Walking and sneaking
  untested: the fake stick alone didn't move the player (`mvk1`, which also never drew), and `mvn1`'s stick click never sent Sneak, so
  it was a standing equip (measured 0.2 s after). Not run: the left-handed path (`g_animWeapon`).
- The switchblade's saved grip (old 23, "No" twice): for something swung, `sGrip` seats the hand on the controller and the weapon hangs
  off the hand by the animation's hold, so it moves both and never the hand along the handle (`mgb0`/`mgb5`, `fMeleeGripBack` 0 and
  0.05: hand and knife shift together against the HUD, the knife the same in the fist). A per-weapon offset on the hold is the
  lever: built as `[Hands] bSwungHolds` (d9d3fd6), below.
- Power armor camera jitter (item 19): not reproduced (`batch-572`, `batch-576` to `batch-578`, `batch-584`; `paj0` to `paj9`, the
  armor by `pam.sh`, a tin can 1F90A in its place for the run out of it). The renderer's camera every frame (`bLogHeadLag`) and the
  game's root (`bLogCamera`), in the armor and out: yaw +-60 at 60 a second, a sideways slide, pitch +-40, still, walking with the head
  still and turning, and height +-0.1 m (`Hp` y, `paj8`/`paj9`: 6.02 units per 0.1 m both ways at fWorldScale 0.86, the sine's
  residual 0.126 and 0.122 rms, the fake input's 8 ms steps). The camera followed the head the same in both. The user's log has the
  game's root off the player by 0 to 1 units mostly, out of the armor 3 to 12 at times, in it 6.8 and 7.9 at times: not the armor's
  own. The fake head is perfectly smooth, so tracking noise can't show; asked the user for an F10 while it happens.
- magpose's hold page (the user asked to pose melee weapons and throwables with it; `tools/magpose` stays uncommitted): `holds.py`
  reads the melee weapons (by weapon type keyword, families by model and default mods) and throwables into its cache, `/hold` poses
  them. A melee weapon starts at the animation's own hold, which NGVR now logs once still ("the animation holds it at", `swh2`,
  `batch-583`: 31 of 32 weapons, family members within a thousandth; the 2076 World Series bat E9A43 equips as fists first or
  second, `swh3`). Five holds:
  one-handed (5.28 -2.16 -0.37), fists, gauntlets and the meat hook (5.47 -2.21 -1.67), bats (4.94 -2.22 4.89), boards (4.78 -2.37
  14.82), two-handed (4.51 -2.63 31.75), all pitch 90.98 yaw -6.04 roll -179.07 but the fists'. `[Hands] bSwungHolds` (d9d3fd6) puts a weapon's
  `sSwungHold` in while the animation has it in the hand; `[Throw] bSavedHolds` (b4f41c2) takes a throwable's `sThrowHold` before sHoldModels.
  Both off in the repo, on in the user's INI. Measured in `batch-581`: the knife 90 degrees over, its strike line (-0.84 0.53 -0.11) on
  against (-0.30 -0.29 0.91) off, the stills blade across and blade up (`swp1`, `swp0`); left-handed the mirrors (`swp3`, `swp2`); from
  the Pip-Boy, in as it closes (`swp4`); the sledgehammer at 33.0 units (`swp5`). The grenade's root (8.00 -3.50 2.86) on and (3.00
  -2.50 -0.14) off, the page's numbers (`thw1`, `thw0`, `batch-582`). The page end to end, through a scratch server (`--plugins`,
  `--work` in a scratch folder; `?family=`, `&hold=`, `&selftest=1` logs what Export would send): its Export as WEAPONSINI gave the
  same line and root (`swp6`, `thw2`, `batch-585`; `swp7`, `thw3` with the lock, `batch-586`). Headless chromium draws it with
  `--use-angle=swiftshader --enable-unsafe-swiftshader`.
  `swr1` (`batch-587`): the posed knife, an unposed machete after it (its own 5.277 -2.161 -0.370, blade up (-0.29 -0.27 0.92),
  not the knife's), the knife again, then the Pip-Boy: "out" at 73.1 units, no line while open, "in" at 49.1 and the posed line for
  the 11 s after. Stabbing through a posed hold (stp5's level thrusts at the user's hand pitch 64, raider FE009964): off, the blade
  straight up, nothing lands (`stk0`); posed along the controller's pointing (`5.277,-2.161,-0.370,94.96,-4.15,-129.82`, the page's
  arrow) the blade is 45.8 degrees up there and all are blows (`stk1`); posed level (`...,96.98,0.71,-84.24`) three stabs of four,
  each out again and the line back to the posed way (`stk2`, `batch-588`). The stab moves hand and weapon by a delta and pins along
  the line, never the weapon node. The grenade's turn: the page's mesh box centre turned by each hold gives the logged middle minus
  root, (0.00 0.67 0.13) for 0,90,0 and (0.13 0.00 -0.67) for -90,180,0, against (0.0 0.7 0.14) and (0.1 0.0 -0.66) logged.
  `holds.py` names a family by its first member in load order (the frag grenade's carries the Synth Beacon 23CACB).
  The page's From the throw (the user asked for the game's own throwable holds): the flat first-person throw hangs the throwable on
  WeaponLeft, a child of the left hand bone, from weaponAttach to weaponFire. `holds.py` reads WeaponLeft's local at weaponAttach from
  `Common\WPNGrenadeThrow.hkx` or `WPNMineThrow.hkx`. It picks the file by the weapon's type, DNAM byte 54 (10 grenade, 11 mine), because the
  Cryo, Bottlecap, Nuke, Plasma and Pulse Mines lack WeaponTypeMine. Static evidence only: at weaponAttach the left finger joints sit
  1 to 2 units from each model's mesh, the mine throws animate WeaponLeft and the grenade throws don't. The model's root turn is kept,
  unlike a gun's: keeping it lays the molotov's bottle along the frag's long axis, within 7 degrees of the user's own molotov turn, and
  brings the flare's fit from 3.2 to 0.9 units. The right hand's hold mirrors the left's across the bone's z. The hand bones mirror to
  0.002 units. The model is mirrored back across its most symmetric plane, the frag grenade's z or a mine's x. Frag, right hand:
  `1.131,0.270,0.328,89.56,-6.29,-178.41`, 6.5 degrees from the user's sHold turn and 4 units nearer the fingers. No flat throw was
  dumped in the game. FRIK leaves the throw to FO4VR and overwrites the primed throwable's local under `primaryMeleeWeaponOffsetNode`
  from per-model JSON. Those numbers are in FO4VR's wand frame and don't carry over to NGVR.
  `[Throw] bSavedFingers` (943409d, off in the repo, on in the user's INI): a throwable's `sThrowFingers` is 15 curls, as the magazine
  fingers are. They pose the holding hand instead of closing it on the box. `batch-590`: on, the bones got the saved curls joint for
  joint, and the hand went back to its controller on the put-back (`tfg1`); off, one box curl per finger (`tfg0`). The hold page has the
  magazine page's finger panel for throwables, and its From the throw fits the throw's left fingers per joint. The frag grenade's
  thumb root is 44 degrees off FRIK's path. The live server needs a restart before it shows installed fingers and the switch.
  The user asked why From the throw's molotov had the thumb inside the bottle. Two causes, measured on magpose's hand against the
  bottle's radius by height: FRIK's open to closed thumb lies along the bottle at any curl (3.0 units in), where the game's own thumb
  root is turned 44 degrees off that path and sits 0.8 in, as its palm does. And the throw's hand fits the projectile's model, not
  the world model: on MolotovCocktailProjectile.nif's root the bottle is 3.2 lower, and only there do all five fingers close on its
  body (at the world model's place the ring and little fingers close below its base). That second one is inferred from the fit; no
  flat throw was dumped. `holds.py` now moves the world model to where the weapon's projectile (WEAP FNAM's form at byte 29) has the
  shape both share. Only the molotov moves (3.2) and the lucky rabbit's foot (0.2); the bear trap, the piggy bank bomb and the boulder
  have no matching shape or turn. It also saves the thumb root's turn past its fitted curl, `thumb`, for the page.
  `[Throw]` `sThrowThumb` (be9e0c5, read with `bSavedFingers`): pitch, yaw, roll degrees put on the thumb's root after its curl, the
  left hand's, mirrored for the right as -pitch, -yaw, roll. It eases in and out with the curls. From the throw sets it, (33.44,
  -29.94, 8.73) for the grenade throw and (41.58, -22.73, 19.0) for the mine's, axes 15 degrees apart, so the whole turn is stored,
  not one angle. With it the molotov's thumb drops from 3.0 to 0.8 units in on the page. `batch-592`: `mlz1` showed the thumb across
  the bottle's front, `mlz2` without the key showed it inside, and `mlz0` with the user's saved pose (the old From the throw) showed
  it inside too.
  `[Throw] sLitModels` (d36dc13, empty in the repo, the molotov in the user's INI): the molotov's pull used to show the wedding ring
  and play the grenade bouquet's pin sound. For a model named in this key, the pull now hangs a copy of the projectile's model on the
  held copy, with its lit shapes hidden. That copy's six effect-shader shapes are a glow, the wick's and four flames. It is moved by
  the matched shape's bound centres, logged as -0.09, 0.07, 3.20. No pin stand-in and no pin sound play, and the flames leave with
  the throwable (`mlz4`, a drop). The flames draw (`mlz1` against `mlz3`, about 4800 pixels at every second after the pull) and
  move: `mlz5` (`batch-594`), with stills 0.25 s apart, changed 1500 to 3800 pixels of the flame's area each step and came back to
  within 67 to 261 pixels every fourth step, a cycle of about a second. d36dc13's message says they hardly move: wrong, its 1 s
  stills fell on the same point of that cycle each time. The projectile's
  addon nodes, ADDN 166 MPSFireExSmallMolotov01 and two others, and its light FXMolotovGrenadeLight aren't made. The flame leans
  with the bottle, since it is in the model's frame.
- NearHold (`[Hands] fGunHoldMostUnits`, the user's 15) keeps the last near hold while the live one is farther, so a two-handed
  weapon equipped after a one-handed one keeps the one-handed hold in `g_animWeapon`, 32 units off ("NGVR's kept hold is 32.1 units
  from it" in `swh2`). The right hand's drawn weapon doesn't use it; the left-handed path and the swung hold's restore did (the
  restore now takes `g_animLive`). Left-handed two-handed melee without a saved hold is untested.
- `[VR] bShutdownOnQuit` (b408525, dev, on): a thread started with the headset closes its session once `Main::quitGame` is set, for the -203
  after the user's quit of 16 November. Shutdown waits on a shared mutex WaitFrame and Submit hold. Fires 16 ms after `qqq` in every
  run since; the fake headset's Shutdown does nothing, so the -203 is the user's to check (list item 73). Every OpenVR call is in
  WaitFrame (with the poses, controllers and pulses), Submit or LastAppGpuMs, under the mutex; OpenXR's Haptic takes the haptic
  mutex DestroySession holds while it clears the session. The GetMusicType quit crash came back once, on `paj9`'s quit, 0.3 s after
  the shutdown line: the main thread in a cell's teardown. An earlier version in Present never fired (`swh1`, `swh2`): once
  quitting, the game presents no more (inferred). Only the desktop quit sets it: a console save and load (`qld1`) and the game's
  own quit to the main menu (`qmm1`, `cgf "Game.QuitToMainMenu"`) left the session open till `qqq` (`batch-589`); the pause
  menu's QUIT isn't run (taken to be the same call).
- `[Game] bQuickExit` (2026-11-18, off in the repo, on in the user INI): once `bShutdownOnQuit` has closed the headset's session at
  the quit, the process ends there (`TerminateProcess`), before the game's teardown. The user's quit of 2026-11-18 00:10:35 closed
  the session, then crashed 2.3 s later in `TESObjectCELL::GetMusicType` (0x1404cb273, `mov rdi,[rax+0x50]`, the global at
  0x1430eb310 already null), and SteamVR's -203 followed (list item 73); R6025 boxes came at other quits (item 25). The watcher
  thread now runs with either setting. The log flushes each line (F4SE's logger, `flush_on` at its level), so nothing of NGVR's is
  lost; whatever the game writes as it closes isn't written (its prefs: NGVR's `camera: the game wrote its prefs` line no longer
  comes).

| Run | Exit | Crash logs after the quit | Run's length | |
|---|---|---|---|---|
| `qex1`, `qex1b` | `bQuickExit=1` | none | 28.3 s, 28.3 s | measured |
| `qex0`, `qex0b` | the game's own | one each, GetMusicType at 0x1404CB273 | 31.4 s, 32.4 s | measured |

- `[Game] bFixQuitMusicCrash` (2026-11-18, on in the repo): the GetMusicType quit crash itself fixed. `Main::Shutdown` deletes the
  player's region state (the global 0x1430eb310, ID 4796421) before `TES::~TES` unloads the cells; an exterior cell's destructor
  (through 0x140d4d330, ID 4484649) asks `TESObjectCELL::GetMusicType` (0x1404cb1c0, ID 2200270), which reads that global's +0x50
  unchecked. Interior cells don't take that path. It crashed with `bHarnessOnly=1` too (`qhc1`; not `qhc2`, in the test cell), so
  it's the game's. The patch jumps from +0xac to a few bytes in the trampoline that do the same, taking the not-found path (the
  cell's own music) when the global is null. Checked against the bytes and the global's address before writing; a mismatch
  warns and leaves the game's code. `bQuickExit` still ends the process before any of it, for the user's other quit faults.

| Run (`batch-643`, SanctuaryExt, `bQuickExit=0`, NGVR whole) | `bFixQuitMusicCrash` | Crash logs after the quit | After the quit | |
|---|---|---|---|---|
| `qmf1`, `qmf1b` | 1 | none | the prefs written, the swap chain released | measured |
| `qmf0`, `qmf0b` | 0 | one each, GetMusicType at 0x1404CB273 | log ends at the quit | measured |

- The rest of the game's own exit (2026-11-18 evening to 19 November, `bQuickExit=0`, the quit fixes on unless said; `batch-650` to `664`). Time
  is from `qqq` to the process gone, polled every 0.25 s; the harness kills a game still up 60 s after the quit. The runs to `655`
  were empty-handed: no gun drawn, nothing held.

| Where | Runs | Result | |
|---|---|---|---|
| Sanctuary outside, after a console save and load (`qx1d`, two "game loaded" lines), after quitting to the main menu, Vault 81, Vault 81 then coc outside, Dugout Inn, Third Rail | `qx1a`, `qx1c` to `qx1f`, `qv1d`, `qv1e`, `qd1c` | clean, 1.6 to 2.0 s | measured |
| Sanctuary, Boston Common, `bFixQuitMusicCrash=0` | `qx0a`, `qx0b` | GetMusicType crash | measured |
| Boston Common, music fix only | `qx1b`, `qv0a` | a second crash: `VATS::GetUpdateMult` (0x140E5BB41), below | measured |
| Boston Common, `bFixQuitVatsCrash=1` | `qv1a`, `qv1b`, `qd1d` | clean, 1.9 to 2.0 s | measured |
| Diamond City outside, build bd9a3188 | `qv1c`, `qv0c`, `qh1` to `qh3` | hung in a "Wine C++ Runtime Library" box, killed | measured |
| Diamond City outside, a70a4f4 | `qd1a`, `qd1b` | clean, 2.0 and 1.9 s | measured |
| A 10 kg thing taken and held to the quit, Sanctuary (8f12701's build) | `gq6` | clean, 1.8 s | measured |
| A gun drawn (weapon state 3), Sanctuary and Diamond City, before 58cd895 | `gq3`, `gq4`, `gq5` | hung: "Runtime error! ... R6025", a pure virtual call | measured |
| The same, `bFixQuitHang=1` (58cd895) | `hq1`, `hq2` | clean, 1.9 and 1.8 s | measured |
| `hq1` with `bFixQuitHang=0` | `hq3b` | hung in the R6025 box again | measured |
| A gun drawn and the left grip holding a 10 kg thing; a frag grenade in the hand; a gun drawn after a save and load | `hq4`, `hq5`, `hq6` | clean, 1.6 to 1.8 s | measured |
| A fresh `coc` game quit about 30 s after its load (`fQuitAfterSeconds` 50), gun drawn or not | `fs1`, `fs4`, `fs5`, `hq7`, `hq7b`, `hq7e`, `hq7g`, `hq7h`, `hq7j`; clean: `fs2`, `hq7d`, `hq7i` | 30 s more before the prefs are written, then clean | measured |
| The same quit 70 s after the load | `fs3` | clean, 2.2 s | measured |

- `[Game] bFixQuitVatsCrash` (6034807, on in the repo): `Main::Shutdown` deletes VATS (its singleton 0x1430f9fd0 goes null) before
  the cells unload. Unloading a chair (TrinityTowerExt, beside Boston Common) frees its markers, the NPC in it stops interacting,
  its animation updates at once, and `Actor::UpdateActor3DPosition` (0x140cabe47) passes the null singleton to
  `VATS::GetUpdateMult` (0x140e5bb10, ID 2237204). Its first six bytes move into a cave that returns 1.0, the function's own
  answer outside VATS at normal time, when `this` is null. Checked against 19 bytes before writing.
- The Diamond City hang was NGVR's (a70a4f4). Winedbg can't attach to a process already exiting, so: gdb on the Linux process,
  the main thread's Windows stack read from the syscall frame's saved rsp (0x10d4b8), and its words matched to modules, counting
  the anonymous ranges after each PE header as that module's (Wine maps `Fallout4.exe`'s and plugins' code anonymously). The live
  chain: the CRT's exit, `ExitProcess`, the loader's detach, NGVR.dll's static destructors, a loop releasing 16-byte entries
  (NGVR.dll+104405: `Grab.cpp`'s `LooseAbout` static list of `NiPointer<TESObjectREFR>`), the game's reference deletion, then the
  runtime's message box (`user32` from `ucrtbase`). The list held what was in reach at the last scan; that Diamond City's spot has
  loose things in reach and the other spots none is inferred (those runs didn't log the grab's scans). The box's own text wasn't captured (no run since showed it). With a gun drawn the
  exit hung the same way (`gq3` to `gq5`): other NGVR statics destroyed at the unload. The box read "Runtime error! ... R6025",
  a pure virtual call.
- `[Game] bFixQuitHang` (58cd895, on in the repo): every static or global that holds a game thing is made with `Forever<T>`
  (`Forever.h`) and never destroyed; 0 destroys them at the unload as before. The list came from the dynamic atexit destructors
  in NGVR's objects, rebuilt `/GL-` without the PCH (`shots/work/s1112/tools/atexit_audit.py`, `forever_rewrite.py`): 69 holders
  converted: 16 `NiPointer`s, 2 `hkRefPtr`s, 11 structs, arrays or vectors of them, 39 `BSFixedString`s and one array of 14
  (58cd895's message says 46 strings and 99 found; 99 was the audit's flagged count, which took in CommonLib's address-library
  singleton and plain strings). Not covered: CommonLib's own
  function statics (`NF_util` `GetSourceFilename`'s "<native>", in `Scope.obj` for the Papyrus binding; `IDEvent`'s "DISABLED",
  not used) and CommonLib's compiled library.
- The 30 s stall (table above) is the game's shutdown waiting for its Papyrus VM to freeze: `Main::Shutdown` (+0x37b) to
  0x1410e99b0 (ID 2251294) loops up to 1.0 times 30000 ms, then logs "Warning: Aborting shutdown freeze - timer expired" (the
  Papyrus log says "VM is freezing..." at the quit and that 30 s later). It comes before the cells unload and NGVR's unload, so
  `bFixQuitHang` has no part in it. `DumpPapyrusStacks` before the quit showed the game's settlement setup scripts
  (`WorkshopParent` `ReinitializeLocationsPUBLIC`, `InitializeLocation`) still running a new game's first minute, in stalled and
  clean runs alike; a 60 s `Utility.Wait` of its own at the quit didn't stall (`uw1`). That it's a window of a fresh game's first
  minute, which a loaded save doesn't have, is inferred from `fs3` and the table; the flat game passed the freeze in the same
  window three times (`hq7c`, `hq7f`, `uw0`, ended by the GetMusicType crash after it), so NGVR's slower frames may widen it
  (inferred).
- SteamVR's -203 is its own, reported to Valve (SteamVR-for-Linux issue 1006, open): the compositor's transfer ring overflows by
  2315040 bytes. Others there trace it to the dashboard floor's reflection mesh and stop it with `"enableLTCReflections": false` in
  `"dashboard"` of steamvr.vrsettings (reported, not shown here). The dashboard's own UI reads that key
  (`resources/webinterface/dashboard/systemui.js`, `/settings/dashboard/enableLTCReflections`); the compositor binary doesn't name it. Of the user's six since 16 November, five came with no game
  sending frames (after a quit, before a start) and one (16 November 22:53) with the game connected; that it was tabbed out and not sending is inferred from that
  night's finding (`bAlwaysActive`).
  It never came while a game was sending frames. Without the Quest the compositor doesn't render (one overlay line in 15 minutes
  of dashboard toggling), so it couldn't be reproduced here. The user's steamvr.vrsettings has the key since 2026-11-18 22:55.

- Every melee run logs "what's held is in a box" about a thousand times (`swh2` 1047, and `mpb6`, `sgw1` before this work): not
  looked into.
- In the next play log: every melee equip should be followed by "what's in the hand is a line" with a hold under 50 units; count
  "measured again" lines (once per sprint's end is expected, more means the 3-unit threshold is too small); a "waits" with no line
  after it means the still gate never passed, and needs a fallback.
- `[Stereo] bFirstPersonOwnFrustum` covered only `bFirstPersonInWorld` 1 (beb1166). With 0, the repo's default, the render gives the
  first-person camera the eye's sides with its own near plane (0x1421f2bd0 from 0x1421f317e), also after the cull: `psr29`, `psr31`
  log the left eye starting with the scope's ±0.0294 and lose the gun from it. 5ca5a03 gives it there too, the near plane kept:
  `psr30` the gun in both eyes, `psr32` (`bFirstPersonInWorld` 1) as before (`batch-550`). `psr28`, the same as `psr29`, never drew
  the gun (PrimaryAttack let go, weapon state 0); `psr29` did with the same input, so a one-off.

### Sanctuary at 15 ms a frame (the user's question of 2026-11-17)

The user's own logs, plain play in Sanctuary's main street (no menu but the HUD's), each session's median `timing: frame` line:

| Session | Frame | Pose wait | Main thread's world L + R | |
|---|---|---|---|---|
| 2026-11-13 16:20 | 14.01 ms | 6.20 | 3.90 + 1.70 | measured |
| 2026-11-14 22:50 | 14.31 | 6.66 | 4.33 + 1.62 | measured |
| 2026-11-17 23:26 | 15.46 | 9.40 | 3.30 + 1.36 | measured |
| 2026-11-17 23:41 | 15.26 | 7.60 | 4.36 + 2.09 | measured |

Same headset size (2624x2860 per eye, 72 Hz) and the same hour and weather. The main thread's share didn't grow; the wait for
the next pose did, so the frames miss the 13.9 ms slot on the GPU's side. Out of power armor from 00:01:25 (PowerArmorHUDMenu
stays on the stack after), so not the armor.

The user's INI gained these rendering keys between the two: `bAoDepthView`, `bAoOwnHistory`, `bBorrowAoDepth`,
`bBorrowAoNormals`, `iAoFirstPerson=1`, `bFirstPersonOwnFrustum`, `bUprightParticles`, `[Sight] bWorldEndDepth`,
`[UI] fPanelCurve=1`, `[Camera] bTreeEditsBetweenRenders`, `iWorldTargetOther=4`. At the user's spot (-79228 90322 7827,
heading -97, hour 14.05, clear, the plasma rifle drawn), their eye size, `bTraceGpu`:

| Run | Keys | GPU a frame | World L, image L, world R, image R | |
|---|---|---|---|---|
| `sxa1`, `sxa1b` | as the INI has them | 11.74, 11.76 ms | 3.62, 0.85, 2.69, 0.62 | measured |
| `sxa0`, `sxa0b` | all as before | 10.79, 10.77 | 3.30, 0.71, 2.31, 0.47 | measured |
| `sxb1`, `sxb1b` | the five AO keys as before, the rest as now | 11.05, 11.09 | 3.29, 0.84, 2.33, 0.61 | measured |
| `sxc1`, `sxc1b` | the rest as before, the AO keys as now | 11.45, 11.41 | 3.57, 0.72, 2.67, 0.47 | measured |
| `sxf1`, `sxf1b` | as the INI has them (batch-620's control) | 11.75, 11.72 | 3.60, 0.84, 2.68, 0.62 | measured |
| `sxd1`, `sxd1b` | `[Sight] bWorldEndDepth=0`, the rest as now | 11.44, 11.45 | 3.58, 0.71, 2.69, 0.47 | measured |
| `sxe1`, `sxe1b` | `iWorldTargetOther=-1`, the rest as now | 11.74, 11.73 | 3.61, 0.84, 2.68, 0.62 | measured |
| `sxg1`, `sxg1b` | as the INI has them, with `bWorldEndDepthOnlyInArmor` (new, default 1) | 11.45, 11.45 | 3.60, 0.72, 2.67, 0.47 | measured |
| `sxh0`, `sxh0b` | as `sxg1` (`bBorrowBeforeForward=0`), a control for the two below | 11.39, 11.46 | 3.56, 0.71, 2.65, 0.47 | measured |
| `sxh1`, `sxh1b` | and `bBorrowBeforeForward=1`, the user's INI from 2026-11-18 | 11.78, 11.78 | 3.88, 0.43, 3.00, 0.48 | measured |
| `sxh2`, `sxh2b` | `bBorrowBeforeForward=1`, `bBorrowBeforeForwardOwnSky=0` | 11.83, 11.86 | 3.89, 0.43, 3.04, 0.48 | measured |

The 13 November build against today's (`batch-639`, 2026-11-18, SteamVR and ALVR up in both, interleaved): `nbo` the nearest commit to the
user's 13 November 16:19 session (adf539b, built in a worktree) with that session's INI as its log shows it (`base-1113.ini`, keys at
their default left out); `nbm` today's build with that INI; `nbu` today's build with the user's INI. GPU ms, then the harness's frame.

| Runs | Build, INI | GPU | Frame | World L, image L, world R, image R | |
|---|---|---|---|---|---|
| `nbo1`, `nbo2` | 13 Nov, 13 Nov | 10.89, 10.89 | 11.24, 11.25 | 3.37, 0.72, 2.35, 0.47 | measured |
| `nbm1`, `nbm2` | today, 13 Nov (`bBorrowBeforeForward` 1 by default) | 11.18, 11.19 | 11.55, 11.55 | 3.60, 0.43, 2.67, 0.48 | measured |
| `nbu1`, `nbu2` | today, today (the AO keys added) | 11.88, 11.87 | 12.25, 12.24 | 3.91, 0.43, 3.03, 0.48 | measured |

So NGVR's GPU work there grew 1.0 ms: 0.3 `bBorrowBeforeForward` (its compose moved from the image stage into the worlds), 0.7 the AO
keys, nothing else of the 235 commits. SteamVR's own measure of the game's GPU work in the user's sessions agrees (13.88 ms on 13
November, 14.41 and 14.60 on 17 November, 15.04 on 18 November: +1.16). The user's frame is longer than that by 0.85 to 0.90 ms since
17 November, and by 0.03 to 0.08 on 12 and 13 November: time each frame the game's GPU work isn't running, not NGVR's (inferred).
SteamVR updated on 15 November 10:31; the NVIDIA driver (1 November), Proton Experimental (11 November) and the game didn't change.
The timing line now carries the compositor's GPU time and frames shown again (commit above), to tell in the next session.

So the AO keys cost about 0.67 ms, in the worlds: a new stage `p.6010a` (0.12 a eye) and `s4130` 0.26 to 0.35 (left) and 0.45
(right). The other six about 0.3 ms, in the image stages (0.71 to 0.85 left, 0.47 to 0.62 right), and all of it is `[Sight]
bWorldEndDepth`'s copy of each eye's depth (`sxd` against `sxf`); `iWorldTargetOther` costs nothing (`sxe`). That copy is for
the power armor's frame, which the game's 3D interface draws into the depth after the world; out of the armor the depth holds the
world (pbk6). `[Sight] bWorldEndDepthOnlyInArmor` (default 1) now copies it only in the armor.

The harness has no SteamVR compositor or ALVR encoder on the GPU; with them, 11.75 against 10.8 is the difference between
missing the 13.9 ms slot and fitting it (inferred: their share isn't measured).

**The user's settings of 2026-11-18 19:15** (AO off: all six AO keys 0; `iDirShadowSplits=2` in `Fallout4Prefs.ini`; DLSS preset back
to Default, K, after the user found F "absolutely terrible"; foveated shading on) at the same spot: GPU 9.67 ms, harness frame 10.0
(`nfa1b`, `nfa1c`), against 11.88 and 12.25 with the INI of `nbu`. The user's 19:11 headset session didn't reach Sanctuary, so whether
that fits the 13.9 ms slot in the lens is still to see. The compositor asserted (SteamVR's -203) at 19:08:57, 72 s after the user's
game had quit cleanly, and at 19:17:28 during harness run `nfa1`: both times after a headset session through NGVR's DXVK, though
quits through Proton's (18:36, six `batch-639` runs) had none. Too few to tell; watch for it.

### Single-pass stereo, the first step (`ShaderSwap.cpp`, `[Debug] bShaderCensus`, `sShaderReplace`, `docs/SINGLE-PASS.md`)

The user asked (2026-11-18) to start on single-pass shaders, as Skyrim VR does. `docs/SINGLE-PASS.md` has the plan, the
recipe, the prize and cost at the user's settings, and three decisions for the user. Built: a census of the G-buffer's
vertex shaders (`scn1`, `batch-644`: 1324 draws a frame through 29 vertex shaders at the user's Sanctuary spot; one,
checksum fa714f2e, behind 469) and a swap of one of the game's vertex shaders for other bytecode. The swap was proved in
`batch-645` with the fxc build of Community Shaders' DFPrepass.hlsl for technique 1a (`spk1`) against the game's own
(`spk0a`, `spk0b`), and a copy moved right a tenth of the view (`spk2`). Left and right eye colour, pixels differing by
more than 8 against `spk0a`: `spk0b` 8.15%, 6.29%; `spk1` 8.06%, 6.08%; `spk2` 33.2%, 33.7% (measured). Depth differs in
about 60% between any two runs, since each run's jitter differs, so it can't tell the two apart. The compiled files went
to `Data\F4SE\Plugins\NGVRShaders` in the game folder and the work in `shots/work/sp`; neither is in the repo.

`cfc1` (`[Debug] bLogFrameConstants`) read back both eyes' constants for one frame: 1275 of the right eye's 1280 per-object
blocks are byte for byte ones the left eye drew, and the per-frame buffers differ only in the projection's x offset, what's
made from it, and the camera's position (the doc has the rows).
Open: rows 30 (z, w), 35 (w) and 36 (w) of buffer 12 differ between the eyes in today's render (10 to 175 left, 0.125
right, `cfc1`). The port's DFPrepass and DFLight don't read them; the shader families with no port can't be checked. The
1275 of 1280 is a set match. By distinct blocks (`cfc5`, 2026-11-19): the right eye's 1283 draws use 1076, 1072 of them the left eye's too.

**Borrowing costs GPU at the user's settings (2026-11-18).** With foveation on, AO off and `bBorrowBeforeForward` on,
`bBorrowRightEye=0` took 0.27 ms off the GPU frame at Boston Common (interleaved, one build), 0.17 at Sanctuary (two batches)
and 0.43 in Vault 81 (one pair), and 0.2 to 0.5 off the harness frame (`batch-646`, `batch-647`, measured; the doc has the
table). The right eye's stills look the same. The mask costs 0.44 ms and saves 0.41 in the right eye's G-buffer; the left
eye's forward stage is 0.3 dearer with borrowing (that it's the compose is inferred). So the shared single-pass G-buffer loses nothing by having no mask. The user's INI still has
borrowing on: list item 63 asks for a headset check. The shared pass itself buys only main-thread time, which the user's
GPU-bound frame doesn't need yet (inferred), so it waits for the user.

**The other eye's camera block (2026-11-19, `[Debug] iRightCameraBlock`, `CameraBlockLogic.h`).** The user asked to keep going
for players with slower CPUs. `docs/SINGLE-PASS.md` has the full account. The game uploads buffer 12 four times in each eye's
G-buffer (a discarding map of one buffer), and the camera's place differs between uploads. So the test catches each at the game's
`Unmap`, makes the right eye's k-th from the left eye's k-th and NGVR's eye differences (worked out at the left eye's placing,
before either eye renders), and with 1 writes it in. The previous frame's rows come from last frame's made block. In `zql3`
every made row was within 1e-5 of the game's at every upload, the camera's place within one float step (0.0078 at 90,000
units); the previous rows held in the 30 blocks where the camera moved (`zqm3`: the fake head turns are steps, 6 frames); the control (offset change doubled, `zqk2`) moves the right eye's picture (21.98 mean, 36% of pixels
past 16), so the written blocks are the ones drawn (measured, batches 707 and 708, borrowing off). The first try bound one made
copy for the whole stage, froze the first upload, and lost rectangles of near ground (`rcb1`, `zqa1`, `zqd4`).
Not made: rows 24 to 27, the first-person camera's clip-to-view, and 30, the wetness. At the G-buffer the right eye's row 24 w is
the left eye's row 20 w (`zqj3`, measured); that it's because NGVR sets that camera after the cull is inferred.
Open: whether rows 24 to 27 are the eye's own by the deferred lights, in today's two-eye render. Community Shaders' DFTiledLighting
and DFComposite read them for first-person pixels; if they still lag there, the right eye's hands are lit with the left eye's
reconstruction (inferred, unchecked). The user's queue answered decision 2: keep going. It's a checked test piece, no frame
faster yet.

**One shader doubled by instance (2026-11-19, `[Debug] iSinglePassTest`, `sSinglePassShader`, `SinglePassLogic.h`).** The port's
DFPrepass 1a vertex stage with a `SINGLE_PASS` switch (made by `shots/work/sp/mksp.py`, local): the left eye's block at b12 as
the game binds it, the right eye's at b11 (NGVR's buffer, written as each left upload is unmapped), each camera name a select by
the instance's lowest bit. Each eye goes to its half of a target twice as wide either by a half shift of the position (`SINGLE_PASS`)
or by `SV_ViewportArrayIndex` with two viewports (`SP_VIEWPORT`, test mode 3; 4 swaps the halves). On test frames (every 600, and up
to 5 where the camera moved) each G-buffer draw of that shader is drawn again: doubled into NGVR's side targets in the left eye's
G-buffer, and as each eye draws it into NGVR's reference targets; read back and compared at the right eye's end. The pixel shaders
those draws use are dumped to `NGVR-dumps/shaders/ps-sp-*.dxbc`. Results (`docs/SINGLE-PASS.md` has the table): by viewport index
the eye at the origin is the same to the bit as its own draw (`spt6` left, `spt7` right), and the eye 1307 pixels in loses the
last bits (depth within 16 steps at 99.96 to 99.99%); the half shift loses bits in both. The control (`spt2`, blocks swapped) fails.
The game's seven pixel shaders there read only row 30's x and the motion rows; the made rows make the left eye's motion rows give
the right eye's motion bar rounding (the offset is a constant in x/w that cancels), as measured, so 1a needs no pixel shader port. The cull made no difference for this shader at this spot. Needs bTraceStages and iRightCameraBlock=1. Run line:
`Debug.sSinglePassShader=fa714f2e51503e58ce595c6cc04f51d0=Data/F4SE/Plugins/NGVRShaders/vs-0000001a-spv.cso Debug.iSinglePassTest=3`,
the .cso built by `shots/work/sp/fxcc` (capped at 6 GB: an uncapped fxc went to 58 GB on a struct-array version and the OOM killer
took the terminal). Next: whether a shared G-buffer can feed the game's per-eye stages (what the lights, composite, AO and TAA bind
and how they map a pixel to a UV; or copying a half into the game's own targets, timed), then one cull, the first-person rows, the
other shaders.

**The left eye's draws replayed for the right (2026-11-19, `[Debug] iSinglePassReplay`, batch 722).** Right after each game draw in
the left eye's G-buffer: vertex buffer 12 to the right eye's made block (`g_rightCb`), the viewport set, the draw again through the
context's own call, both put back (2: the sets alone). Into the same targets, timing only. 0.07 to 0.10 ms of main thread for 1324
draws (`spr1`, `spr2` against `spr0`), against 0.78 to 0.81 for the game's own right-eye submit; skipping that stage
(`sSkipStage=prepass:1`, `sprk`) took 0.82 ms off the right eye's main thread and 1.04 off its GPU, and leaves its depth cleared
(fog only). Tables in `docs/SINGLE-PASS.md`, `shots/work/sp/stagetab.py` reads the runs. So a live replay could save about 0.7 ms
of main thread a frame here with no shader rebuilt; it needs NGVR's targets twice as wide for the left eye's pass, the halves
copied into the game's targets (depth and stencil by full-screen draws), and the right eye's stage skipped. Main-thread bound
(batch 723, a 1024x1116 eye, no present wait): skipping the right eye's prepass takes the frame from 8.27 to 7.06 ms, the replay
adds 0.08. `iSinglePassTest=5` (batches 724, 725) replays every G-buffer draw on test frames against the right eye's own: all 1181
to 1329 draws go to the six targets and depth with one viewport, no scissor or other stages; the right half within rounding but for
the moved viewport's last bits, stencil too; the control (6) fails; the 19 pixel shaders read only buffer 12's row 30 x and the
motion rows. `[Debug] iSinglePassCopy` (batch 726, `SinglePassCopy.cpp`): the left eye's G-buffer copied into a double-width half,
cleared and copied back is the same to the bit, depth and stencil included (bits 0x81 only); the control (2, not back) isn't; about
0.4 ms of GPU each way at the user's eye, so side by side would cost about 0.8 ms a frame. `iSinglePassReplay=3` (batch 727): the
replays into a right-eye set of its own with the targets switched at each draw cost the left eye's world 26.8 ms of GPU against 2.5
(each switch ends a DXVK render pass, inferred) and doubled its prepass's main thread: out. Batch 728, the whole path timed with what's
built (replay, the right prepass skipped, two copies' GPU, picture wrong): main-thread bound, -0.7 ms a frame at Sanctuary and -1.2 to
-1.4 at Diamond City's upper stands (1024x1116); at the user's eye Diamond City is main-thread bound (12.5 ms) and gains 0.8 to 1.1,
Sanctuary is GPU bound and loses 0.3 (a floor). Next: the live side-by-side path behind a player setting, off by default.

**The live path: `[Stereo] bSinglePass` (2026-11-19, `OnePass.cpp`).** Off in the repo and in the user's INI; takes a restart. The
left eye's G-buffer binds are swapped for NGVR's targets twice an eye wide (the OMSetRenderTargets hook), each of its draws is made
again for the right eye with the made buffer 12 and the viewport and scissor moved one eye right, the left half is copied back at the
stage's end, and the right eye's G-buffer stage is skipped with the right half copied in and buffer 12 left as its last upload would.
A frame that doesn't fit (a bind mixing targets, a draw into others, another buffer 12, a failed copy) has the right eye draw its own;
the log says how many every 600 frames, and `one pass: main thread a frame` gives the stage's own clock. It turns borrowing and
`iAoFirstPerson` 1 off and leaves the G-buffer unfoveated. Two things it took: the draw and bind hooks were only installed for traces,
and `HookedGBuffer` (no stage trace) didn't call the block's stage start and end. Proof: `[Debug] iSinglePassCheck` 1 (the right eye's
own drawn after, compared) within the moved viewport's rounding (`op4b`, `oxk1`: depth bit-exact 95%, within 16 steps 99.9%); stills
with bSinglePass toggled inside one frozen run (`[Debug] sTimedSettings`, `opq1` to `opq3`, `shots/work/sp/togglediff.py`) within the
floor in both eyes; the control (`iSinglePassCheck=2`, buffer 12 not written) the same, so that write isn't needed but is kept.
Timing (batch 738, table in the doc): main thread -0.45 ms a frame at Sanctuary and about -1.1 at Diamond City's upper stands
(1024x1116, main-thread bound); GPU +1.1 at the user's eye, which makes both spots slower there. The first timing (batch 733) was
slower everywhere: `[Debug] iSampleRenderThread` (new, `ThreadTrace.cpp`; `/MAP` now writes `build/Release/NGVR.map` to name its
offsets) found NGVR's Unmap hook reading every buffer 12 upload back out of write-combined mapped memory, about 1 ms a frame. The
game's discarding maps of buffer 12 now get NGVR's own memory, copied in at the unmap. Again with SteamVR and ALVR shut (batch 740,
740b): -0.45 to -0.6 ms at Sanctuary, -0.9 to -1.4 at Diamond City, +1.1 to +1.35 at the user's eye, as before. A moving camera
(`oxm1`) checks as a still one. The fallbacks (a frame that doesn't fit) haven't been met in any run: untested. Open: foveating the two-eye targets (a rate
image per half) to take back some GPU; first-person rows 24 to 27 still lag an eye as before.

### Developers' settings: NGVR-dev.ini (`src/ConfigDev.h`, `tools/devini.py`, `[Menu] bShowDevSettings`)

The user asked for the INI to lose what no player would set, kept in code for tests and dropped at release. 181 of NGVR.ini's 1116
settings went to `NGVR-dev.ini`, which also has the new `[Menu] bShowDevSettings` (182 in all; 935 stay), in six commits: testrun's own
five keys with the mechanism (1bc3aef), then by kind. bShowDevSettings is itself a developer's setting: add it to NGVR.ini by hand.

| Kind | Settings | Commit |
|---|---|---|
| testrun's own (bFakeHeadset, sStartupCommands, fQuitAfterSeconds, sLoadedCommands, iDumpFrame) | 5 | 1bc3aef |
| Logs, traces, dumps (each module's bLog, [Debug] b*Log*, bTrace*, bDump*) | 63 | 304ae62 |
| Harness (fake input, timed commands, test modes) | 33 | 9abce5a |
| Engine numbers (render targets, collision layers, camera axes, render plumbing) | 28 | b8b6714 |
| Fix switches (the other value brings back a fixed bug) | 24 | a917ea4 |
| Solver constants (averaging windows, scan intervals, the wrist solver, DLSS's signs) | 28 | 5810f20 |

How they were picked: kept outright were the 260 the user's INI changes (but for three log keys it sets, [Debug] bLogAim and
iTraceAfterPause and [Reload] bLog, which moved: they still act at the user's values, and are off the user's menu unless
bShowDevSettings), the menu pages' and tests' keys, the 13 whose repo value
isn't the code's default, and every HandHud piece. Two the tests' made-up INI text or a memory had kept went too: sStartupCommands
(harness) and bAtomicMenuRef (a test-only switch). Four readers sorted the other 725 by the kinds above, keeping when in doubt. Brought
back after that: names a modded gun, scope or HUD may need (Reload's nodes, shapes and sounds, Scope's node, lens shapes and night
vision modifiers, HandHud sEnemyNameElement and sPowerArmorShow, UI's console and model regions, the menu lists), constants a kept
setting's comment explains itself through (Grab's pull curve, landing and flick numbers, Body's foot rays, the weapon hull builder,
Reload's learning thresholds and capsule fallbacks, bHeldInGrip which two kept settings need, and others), Melee bNoNativeHit, DLSS
sFolder, the OpenXR hand offset and pose, Stereo fCullMargin. [Debug] keeps bWhereOnF10 and iLogHistory, a player's bug report.

Some kept comments still name a developer's setting as a cross-reference: render targets (iWorldTarget, iScreenTarget, sHudLayers,
iInspectLayer, sWindowSizeTargets), the gun ray's layers, bFreshLayers, and [Debug]'s dump and fake-input keys. They go with the keys
at release.

Proof. `shots/work/s1112/tools/inisplit.py` moved each batch and refused to write unless the two files' settings were the old file's,
none in both, each value and the help the menu shows unchanged. batch-436: dvr1 (the repo INI through the merge) logged every config
line cfgr1 did, plus bShowDevSettings = 0; the menu listed 1258 settings with the switch off (dvm1) and 1264 with it on (dvm2), with 6
then in the file, though no section was unfolded: Debug, aimed at, is the last header, off screen. batch-438 on the final build, Camera unfolded:
1082 listed with the switch off (dvm3) and 1264 with it on (dvm4), 182 apart; Camera bHeadTracking drawn in dvm4 only, Camera's
players' keys in both. batch-437 after all six: dvr2 (the trimmed repo INI) against cfgr1 and dvu1 (the user's INI) against cfgu1 differ only by that new line, no warnings. The user's installed INI wasn't touched: it still has every key, which works as
before.

### MCM tab in NGVR's settings menu (`Mcm.cpp`, `McmLogic.h`, `Menu.cpp`, `[Menu] bMcm`)

The user, 2026-11-13: "Add an mcm-compatible reader to the config menu (hold both sticks menu) which reads mcm config and allows the user to config from that same menu in a new tab".

**What MCM's files are.** A mod with an MCM menu ships `Data\MCM\Config\<mod>\config.json` (its pages and controls) and `settings.ini` (each setting's default). What the player changes goes into `Data\MCM\Settings\<modName>.ini`. A control's id is `key:section`. The control types and the group rules are from MCM's wiki: [Control Types](https://github.com/Neanka/MCM_0.1_AS3/wiki/Control-Types), [Display Conditions](https://github.com/Neanka/MCM_0.1_AS3/wiki/Display-Conditions), [Setting Types](https://github.com/Neanka/MCM_0.1_AS3/wiki/Setting-Types,-Storage-and-Persistence), [Menu Layout](https://github.com/Neanka/MCM_0.1_AS3/wiki/Menu-Layout). No MCM code was read. The test fixtures are written by hand.

**What the tab does.** The mods down the left, the chosen one's pages under it. The page's controls on the right, hidden as their groups say. Switches, sliders, steppers, drop-downs, file lists and number fields are worked by the laser. A change is written at once into the mod's Settings file. Every other byte is kept, in the file's own encoding (FallUI - HUD's is UTF-16). Before a file's first change it is copied, once ever, into `NGVR-MCM-backup` beside NGVR.ini. Text fields, keys, buttons and settings kept in the game (MCM's own scripts) are shown, not changed. A menu whose `pluginRequirements` aren't loaded isn't listed, as in MCM. A `modName` that isn't a plain file name is refused, as it names the file written. FallUI's switches with no setting ("Unfold settings") only fold what's under them, in memory.

**Limits.** A mod reads its file when it does. FallUI's menus read theirs as they open (measured below). FallUI - HUD's changes are proven in its file (`mcm8`, `mcm9`), not on the HUD, whose movie stays loaded: whether it reads them again before a restart isn't measured. XDI and others may read only at the start (not measured). Mods that ask MCM's own DLL for their settings, or wait for its change event, see nothing from here until the game starts again; whether any of the installed four does isn't checked. When a drop-down or stepper governs a group is not in MCM's documentation: here any choice but the first is on (inferred from FallUI's and FIS's configs).

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `mcm1` | on | the four menus read | FIS 62 words, FallUI 255, FallUI - HUD 43, XDI 0; each Settings file "reads and writes back unchanged", FallUI - HUD's as UTF-16 with 54 settings | measured |
| `mcm1` | on | Date format's list | ImGui's ID-stack error drawn over the page: the tables were begun inside a control's ID. Fixed | measured |
| `mcm3`, `mcm4`, `mcm5` | on | the date control, the HUD switch and the fold | not clicked: below the page's fold once its note wrapped; the runs scrolled nowhere | measured |
| `mcm6` | on | the Pip-Boy opened and shut, then Date format set to YYYY.MM.DD from the tab, then the Pip-Boy again | "set FallUI iDateFormat:Settings from '1' to '2'"; the Pip-Boy's date 23.10.2287 before, 2287.10.23 after (`shots/work/s1112/mcm-date.png`) | measured |
| `mcm6` | on | FallUI.ini | one line added, `iDateFormat=2` with CRLF, under `[Settings]`; nothing else changed; `NGVR-MCM-backup\FallUI.ini` the same bytes as the file before | measured |
| `mcm7` | on | the same, the list opened and nothing chosen | no set; the date 23.10.2287 before and after | measured |
| `mcm8` | on | FallUI - HUD's Message animation switch | "from '1' to '0'"; FallUIHUD.ini still UTF-16 with its mark, one line added (42 bytes), nothing else changed | measured |
| `mcm8` | on | FallUI's first "Unfold settings" (no setting) | "unfolded"; the sliders it governs (`i_base_x:DEF_INV`) then on show | measured |
| `mcm9` | on | FallUI - HUD's Max visible messages slider clicked right of its middle, then its Default button | "from '10' to '17'" in the existing `iMessagesMaxCount = 10` line, then "from '17' to '10'"; FallUIHUD.ini then the same bytes as before | measured |
| `mcm10` | on | XDI's Wrap text switch, the first change to a mod with no Settings file | "from '1' to '0'"; `XDI.ini` made with `[DialogueMenu]` and `bWrapText=0`, CRLF; no backup, as there was nothing to keep; `mcm.sh` then took the file away | measured |

In the user's INI since 2026-11-13: `bMcm=1`. The harness wrapper `shots/work/s1112/mcm.sh` copies `Data\MCM\Settings` before a run and puts it back after, with any `NGVR-MCM-backup` the run made; the user's files as of 2026-11-13 are in `shots/work/s1112/mcm-settings-user-2026-11-13`.

### OpenXR beside OpenVR (`HeadsetOpenXR.cpp`, `[VR] sBackend=openxr`): built, not run

The user, 2026-11-12: OpenXR after the open items, both backends kept, chosen in the INI. `HeadsetOpenXR.cpp` implements the same `Headset` interface as `HeadsetOpenVR.cpp`. It links no loader. It finds the active runtime as the Khronos loader does on Windows: `XR_RUNTIME_JSON`, then `HKLM\SOFTWARE\Khronos\OpenXR\1` `ActiveRuntime`. It loads the manifest's library and negotiates with it directly. Under Proton the manifest is `C:\openxr\wineopenxr64.json` and the library Proton's `wineopenxr.dll`, which passes the calls to the host's runtime (both seen in this prefix). The session is made from the eye textures' device at the first submit. Each eye is copied into its swapchain image. Controller poses, buttons, sticks and haptics come through one action set, with bindings for the Touch, Index and simple profiles.

Settings, read at the start: `sOpenXRHandPose` (grip or aim), `sOpenXRHandOffset` (the pose moved and turned in the controller's axes to stand for OpenVR's, which every hand mount was tuned on), `sOpenXRSpace` (stage or local). The Khronos SDK's four public headers, 1.1.43, are in `extern/openxr` (Apache-2.0 OR MIT).

Not run: the harness uses the fake headset only, and an OpenXR session would reach the real runtime. Untested: the hand offset (0 until measured against OpenVR's pose), the menus' and the laser's feel, the play space's height, the swapchain formats a runtime offers. To try it: `[VR] sBackend=openxr`, SteamVR running as for OpenVR.

### Two workshop modes (`[Workshop] bTwoModes`, `sGeneralTapA`, `sGeneralHoldA`, `fGeneralHoldSeconds`, `[HandHud.*] bInGeneralMode`; off)

The user's design from the evening play test, built as one setting: 04165eb, 7b4e96f. `WorkshopLogic.h` has the mode, what each
control does in it (`TwoModeRouteOf`), the tap (`TapTwoModes`), `TapOrHold` and `StickHandOver`; `WorkshopTests` checks them.
`Input.cpp` routes the controls, `Workshop.cpp` keeps whether the menu is wanted, and `HandHud.cpp` skips the Spawn-only pieces.

How the game's workshop takes a pad, measured first in runs wbh1 and wtr2 to wtr4 in Sanctuary, with the user's INI:
- At the menu's item row the game holds a ghost at once. A places it and a copy is held. B, or d-pad down, steps back a row and the
  ghost goes.
- A tapped for 0.12 s on a placed piece takes it up to move (Select) without the game's move mode, and B puts it back.
- Store is the pad's B and Scrap its X. Both ask first: a MessageBoxMenu "Store X in the Workshop?" for Store, ExamineConfirmMenu
  for Scrap. A answers Yes; B and X do nothing in Store's question.
- `Holding()`, the placement handle, is also true while a placed piece is only pointed at, with status 0. Two modes use `Taken()`,
  the solver's data as bNudge reads it.
- Not fixed, not run: with bTwoModes off, that means bOffHandBack's tap sends B at a merely pointed piece, which is Store's question,
  and bStickRotates takes the turning stick there.

The modes:
- **General:** you walk and turn as in play. With something pointed at, the pointing hand's trigger takes it up, its A tapped
  scraps and its A held 0.5 s stores. With nothing pointed at, neither does anything, since A would build the menu's item.
- **Spawn:** the build menu on the hands. The off hand's stick is the d-pad and doesn't walk. The pointing hand's stick turns and
  pushes what's held. The off hand's trigger taps A, to place or to go into a category. A grip on either hand gives the sticks back.
- **Carry:** a piece taken up in General, with Spawn's controls and no menu, until it's put down.
- **Switching:** the off hand's upper button tapped switches mode, putting back what's held with B first. Held, it leaves.
- **Game questions:** under one (`panel::Up`) every control is as `[Input]` maps it. Buttons held as the modes take over or step
  aside stay up until they're let go, so the A held to store doesn't answer its own question.

Measured:

| Check | Result | Run |
|---|---|---|
| bTwoModes off | the same 28 workshop events as wbh1 | wto0 |
| General walk | 335 units | wtw1 |
| Spawn: the off stick steps the menu | the player doesn't move; the menu goes to the item row and holds a Wall | wtw1 |
| Spawn: the pointing stick | pushes 369 to 750; turns 45 degrees | wtw1 |
| Spawn: grip held | walks; no d-pad presses | wtw1 |
| Place, then tap to General | the copy let go | wtw1 |
| Pointing trigger | takes the wall up into Carry; turned there; the off trigger places it and General follows | wtw1 |
| A tapped, then A in the question | scrapped | wtw1 |
| The build row's green pixels | about 2100 in Spawn; 1190, the stats alone, in General and Carry; both eyes | wtw1 |
| A held | stores only after a fresh A; the guard fired | wtw2 |
| Nothing pointed at | trigger and A do nothing | wtw2 |
| Carry, turn, push, then tap | back at -79606.42 90323.88, angle -0.85, as before | wtw2 |
| Button held in Spawn | leaves workshop mode | wtw2 |

Not run, or inferred:
- The WorkshopItem piece hidden in General: the right hand was out of frame in every still. Same code as the row.
- Holding to leave from Carry.
- bNudge while in Carry.
- Pointing at a settler.
- Left-handed: the hands follow sPointer and `[Hands]`.

Still to know:
- The hand's hints still read the game's pad: A Select, B Store, X Scrap. In General NGVR's trigger selects and A scraps or stores.
- Off 1.11.240, `Taken` and `Pointing` stay false, so General's trigger and A do nothing; a warning says so once.

**The trigger on the scrap question, and Y held to leave (`[Workshop] bLaserTriggerClicks`, `bLeaveHoldKeepsButton`, dev keys, both 1,
2026-11-18).** The user's play test of 2026-11-17 (item 34): Cancel on the scrap question scrapped as well, and Y held to leave
workshop mode then opened and closed the pause menu until let go.

- With `bTriggerAccepts` the pointing hand's trigger was A in workshop mode even while its laser was on a menu's panel, so the pull
  that clicked Cancel on ExamineConfirmMenu also pressed A, its Yes. `bLaserTriggerClicks` leaves the trigger as the laser's click
  whenever `panel::ClickHand()` is the pointing hand.
- `bOffHandBack` kept the off hand's upper button from the game only while workshop mode was up; held past the leave, it went on as
  `sLeftB` (Pause) at once. `bLeaveHoldKeepsButton` keeps a press begun in workshop mode the workshop's until it's let go.

| Run | What happened | |
|---|---|---|
| `wcl1` / `wcl0` | `wsq.sh`, the Ruined House pointed at in Sanctuary, A tapped (scrap, the question up), the trigger pulled at 21 s with the laser on the question's panel off its buttons; 1 / 0 | The question stays up and the house stands / "the trigger presses A" and the house is scrapped | measured |
| `wyh1` / `wyh0` | The off hand's Y held 15 to 21 s, leaving at 0.5 s; 1 / 0 | No menu after the leave / PauseMenu up from 0.26 s after the leave to about the release, 5.3 s | measured |

Not run: a pull on the question's Cancel itself, which needs the laser on the button.

### HIGGS's pull time (`[Grab] bPullTimeByDistance`, off)

The first of `docs/HIGGS.md`'s rows. A pull takes HIGGS's time for its distance, `fPullTimeA + fPullTimeB * e^(-fPullTimeC * metres)` (Hand::SetPulledDuration, constants 0.715619, -0.415619, 0.656256), instead of flying at `fPullMostUnitsPerSecond`: the top speed is the distance over that time, and an arc (`iPullMode=2`) is flown in it. Havok's metres are the distance, and the formula is in `src/HiggsLogic.h` (GPL-3.0-only, tested). With `bLog`, "grab: hand N pulls body B from D units, to take T s at up to S a second".

`tools/t/gb.sh` with `REACH=10 Grab.fPullDegrees=45`, the grip at 12 s; the far pair stepped back 1.5 s first. The bears land at random, so the distances differ:

| Run | Setting | Distance | Planned | Arrived | Source |
|---|---|---|---|---|---|
| gbh4 | 0 | 88 units | 0.18 s | 0.17 s | measured |
| gbh7 | 1 | 91 units | 0.54 s | 0.50 s | measured |
| gbh6 | 0 | 371 units | 0.74 s | 0.74 s | measured |
| gbh5 | 1 | 260 units | 0.68 s | 0.67 s | measured |

It arrives a little early because `fPullArriveUnits` (8) counts as there. The arc wasn't run; it uses the same time. gbh3 pointed at nothing.

### Dead bodies held by a constraint, HIGGS's way (`[Grab] bBodies`, off)

Row 1 of `docs/HIGGS.md`; the user's decision was to follow HIGGS: actors and constrained things are held by a constraint from a body at the hand, and loose clutter keeps NGVR's velocity hold. With `bBodies` a grip press also looks at the dead actors in reach: each ragdoll part's line runs from its bone's joint through the part's centre, and the part whose line passes nearest the palm (less 3 units for its flesh) is taken, unless a loose thing is nearer. A keyframed capsule of NGVR's own that touches nothing (filter bit 14) is driven to the palm, and the game's `hkpBallAndSocketConstraintData` joins it to that point on the part, so the rest of the ragdoll hangs from it. The grip let go, the hand lost or busy, or the point further than `fBodyBreakUnits` (40) from the palm for `fBreakSeconds`, and the constraint and the capsule go. Parts of 1e8 kg or more (keyframed) are skipped.

The game's functions, each checked by its bytes before it's called (`src/Physics.cpp`): hknpWorld::createConstraint (2255691) and destroyConstraints (2255692), the ball-and-socket's constructor (2261961) and setInBodySpace (2261962). The data lives in NGVR's own storage with its memory size set to 0, so Havok never counts or frees it. `destroyBodies` leaves a body's constraints alone and a destroyed id is handed out again, so the world's constraint slot (0x38 bytes from world +0x128: body A, body B, the data) is checked each frame and before the destroy; a slot that isn't ours any more is left alone, with a warning.

`shots/work/drag.sh`: Sanctuary, a brahmin (1BBCA1) placed and killed 3 s after the load, the head 40 degrees down, the right grip at 12 s with the hand raised to 15 s, the player backing off 16 to 18 s, the grip let go at 20 s. `REACH=60` stands in for the hand going down to the body.

| Run | Setting | Held | What | Source |
|---|---|---|---|---|
| drg2 | 1, the pivot on the bounding sphere | body 3455, 6.5 kg | dragged about 700 units, the point 0.1 to 3.9 units from the palm, but held 55 units out from the part | measured |
| drg3 | 1 | Tail1, 3.8 kg, 45.7 units from the palm at the press | the point 0.1 to 0.3 units from the palm once there, up to 11.9 while walking; the brahmin from (-80332, 89575) to (-80831, 89089); let go by the grip | measured |
| drg4 | 0 | nothing | the brahmin stayed at (-80329, 89541) | measured |
| drg5 | 1, the slot check reading 16-byte slots | Tail1 | let go 7 ms later: "the constraint's gone" | measured |
| drg7 | 1, the slot check fixed | Tail1, 3.8 kg | held 8.0 s, the brahmin from (-80330, 89546) to (-80832, 89088), let go by the grip with no warning | measured |
| drg8 | 1, the user's INI (`BASEINI=shots/work/base-user.ini`, `fHeightOffset=0`, `coc SanctuaryExt`) | nothing | the brahmin fell about 110 units off, out of the 60-unit test reach: "nearest in reach none" | measured |
| drg9 | 1, the user's INI again | Tail1, 3.8 kg | held 8.0 s, the brahmin from (-80331, 89543) to (-80830, 89089), let go by the grip with no warning | measured |

The still at 18 s in drg3 shows the brahmin lifted by its tail in front of the player. Not run: a human body, the default `fReachUnits` (14) with a hand reaching down, a body shot or unloaded while held. HIGGS's motors cap the force at 2500; a ball and socket has no cap, so a body snagged on something pulls as hard as the solver allows until `fBodyBreakUnits` lets go.

### What's held slows the player, HIGGS's way (`[Grab] bHeavySlows`, off)

Row 5 of `docs/HIGGS.md`. Each frame the mass in both hands is summed: a loose thing's body, or every part of a dragged body (`bBodies`), a thing in both hands counted once, a pull in flight not at all. The cut is `fHeavySlowPercentPerKg` × kg^`fHeavySlowExponent` percent, up to `fHeavySlowMostPercent` (HIGGS's 0.675, 1 and 75), and once nothing's held it fades in a straight line over `fHeavySlowFadeSeconds` (5). It's put on the player as HIGGS and ROCK both do it: a temporary modifier on SpeedMult, then the carry weight nudged up 0.1 and back so the game takes the new speed. Every change is the difference from what's on the player, so it comes off exactly. The formulas are in `src/HiggsLogic.h` (tested). Neither HIGGS nor ROCK takes it off for a save; here PreSaveGame takes it off and the next frame after PostSaveGame puts it back, PreLoadGame takes it off and forgets it, and a new game forgets it. HIGGS also shortens jumps by up to 65 %; that needs a jump hook FO4 hasn't been searched for, so jumps are untouched.

A whole body counts, as HIGGS counts every body joined to the one held: a brahmin is 102 to 150 kg, so dragging one is at the 75 % cap.

`shots/work/drag.sh` with `REACH=150` (the brahmin falls at random, and a press that takes nothing goes to the game, which changes the player's walk: hs2, hs3 and hs4 caught nothing and walked at 210 to 234 a second, so they aren't the baseline). The walks are with `LY-1` at 16 to 18 s, holding, and 22 to 24 s, let go at 20. Steps a second from `shots/work/walkper.py` (the watch lines' player position):

| Run | Setting | Fade | Walk 1, holding | Walk 2, 2 to 4 s after letting go | Walk 2 expected | Source |
|---|---|---|---|---|---|---|
| hs7 | 0 | | 341 to 363 | 346 to 355 | | measured |
| hs5 | 1 | 0 s | 89 to 93 | 346 to 355 | as hs7 | measured |
| hs1 | 1 | 5 s | 87 to 93 | 235 to 272 | 190 to 300 | measured |
| hs6 | 1 | 30 s | 88 to 94 | 117 to 118 | about 120 | measured |

Walk 1 is 26 % of hs7's, for a 75 % cut. The log has SpeedMult as the game reads it: 100 to 25 on the grab, back to 100 five seconds after letting go (hs1).

Saves: hs17 saves with `sTimedCommands` at 17 s, mid-drag with the cut at 75 %, and loads that save at 27 s. The fake input replays from the start after a load, so the drag is done again on the loaded game.

| When | SpeedMult | Walk, units a second | Source |
|---|---|---|---|
| Dragging, before the save | 25 | 89 to 127 | measured |
| PreSaveGame to PostSaveGame | 100 | | read back in the log |
| 3 s after the load, nothing held | 100 (`player.getav speedmult`) | | measured |
| The drag again on the loaded game | 100 to 25 | 69 to 93 | measured |

A save that kept the cut would have loaded at 25, and the second drag would have stacked another 75 % and stopped the walk. In-game `load` from the console prints "ERR: Could not load savefile" and puts up a message box either way; the load goes ahead once the box is accepted (an A press 2 s after, `29:R1`). hs11 to hs15 didn't press it, hs16's player stood still the whole run (the brahmin fell against them), and a save made in one session can't be loaded by name in another, whose new game is a different character (hs9, hs10). The test saves were deleted.

### A pick-up pulse by mass, HIGGS's way (`[Grab] bHapticByMass`, off)

Part of row 3 of `docs/HIGGS.md`. The pulse when something's picked up (taken, pulled, a second hand on it, a dead body's part) is `fHapticBase` + `fHapticPerKg` × kg^`fHapticMassExponent`, up to 1 (HIGGS's 0.25, 0.06, 0.6, in `src/HiggsLogic.h`, tested), in place of `fHapticStrength`. HIGGS's queue of fading events, and its bumps from collisions, aren't here: NGVR's pulses stay single taps. With `bLog`, "grab: hand N pulse S for T s". `shots/work/drag.sh` with one teddy bear (59B14, 1 kg):

| Run | Setting | Pulse | Source |
|---|---|---|---|
| hp1 | 1 | 0.31 | logged |
| hp2 | 0 | 0.60 | logged |

Logged, not felt: the fake headset has no controller. In OpenVR's legacy call the strength is the pulse's length in microseconds out of 3999.

### A pile spilling when one thing is taken (row 6 of `docs/HIGGS.md`): measured, not built

HIGGS damps resting bodies within 0.1 of the grabbed one (7 units at FO4's Havok scale) for 0.1 s. `shots/work/drag.sh` with `PLACE` six teddy bears, one lifted at 12 s (`Physics.iLogForm=367380` logs each bear's place every 2 s). pile1's `placeatme 59B14 6` spread them in a ring 80 units apart, so nothing touched. pile2's six single `placeatme` calls put them in a line 10 to 40 units apart, all awake (preset 5). The one lifted had a neighbour 11.5 units away, their 17.5-unit bounding spheres overlapping; it moved under 1 unit while the other was lifted out, and the rest didn't move (measured). No stacked heap formed in the two runs, so a can on a can is untested; HIGGS's freeze isn't built until a spill is seen.

### A hint before the grip, HIGGS's way (`[Grab] bFingerHint`, off)

Row 11 of `docs/HIGGS.md`. While the dot is on something in reach (not something that would be pulled) and the hand moves slower than `fFingerHintMostSpeed` (0.9 m/s over `fFingerHintSpeedSeconds`, 0.06), every finger and the thumb curl at least `fFingerHintCurl` (0.1); and for `fFingerHintAfterLetSeconds` (0.3) after the hand lets go of what it held. HIGGS's numbers: its 0.9 is a lerp from closed to open, so 0.1 closed here, and its 0.9 m/s is the controller's own speed in m/s. The speed here is from the hand's places in tracking space, so the stick's movement isn't in it. HIGGS speeds its fingers up over a tenth of a second; here they move at `[Hands] fFingerSeconds`. With `bLog`, "grab: hand N finger hint on/off" with the speed, and "hands: the right hand's fingers hint" with the index finger's curl. `shots/work/fh.sh`: six teddy bears in reach (`fReachUnits=300`), the right hand jumped 0.3 m at 9 s and back at 9.5, a grip at 12, a throw at 22.24.

| Run | Setting | What | Value | Source |
|---|---|---|---|---|
| fh1 | on, 0.1 | index curl once the hint is on | 0.10 | logged |
| fh1 | on | the hand's speed on the 0.3 m jump | 5.11 m/s, hint off for one scan, then on | logged |
| fh0 | off | hint lines | none | logged |
| fh2 | on | hint at the let-go, nothing in reach | on, 0.00 s after | logged |
| fhv1 | on, 1 | both hands at 9 s, raised in front | fists | measured, still |
| fhv0 | off, 1 | the same | open | measured, still |

Not seen in a run: the hint ending 0.3 s after a let-go. In fh2 other bears were in reach with the hand still, so it stayed on for that reason; the end is in `FingerHintOn`'s tests. The fake headset's hands only move in jumps, so a slow reach is the user's to judge.

### Thrown things make a noise NPCs hear and break, HIGGS's way (`[Grab] bThrownNoise`, `bThrownBreaks`, off)

Row 4 of `docs/HIGGS.md`, its first half. HIGGS hangs a contact listener on a dropped body. FO4's hknp has no per-body contact callback to hang one on, so a thing let go is watched for `fLandWatchSeconds` (10): a frame where its velocity changes by `fLandChange` (1 m/s) or more is a landing (`Landed`, tested; gravity alone adds 0.33 m/s a frame at 30 fps). Its velocity to start with is the one `Let` has just set, so the jump from the hold to the throw isn't one. A ray from last frame's centre along its way, as its own layer, finds what it landed on; the speed is last frame's against that body's. Nothing found is the ground, still. On someone, or a hand or gun body, there's no noise, as HIGGS leaves actors out. At `fNoiseLeastSpeed` (3 m/s) or more, the player raises a detection event at the place it lands, as loud as the thing is heavy (`higgs::SoundLevelByMass`, HIGGS's bands, tested): under 5 kg silent (0), under 10 normal (50), under 50 loud (100), heavier very loud (200). One landing a thing every `fLandEverySeconds` (0.25) at most: a box tumbling hits several frames running.

The game's call is `AIProcess::SetActorsDetectionEvent` (2231738, 0x140cfd4e0), CommonLibF4's name and Papyrus's `CreateDetectionEvent` native (0x1411541d0), which calls it from a VM thread. Here it's called on the main thread, from the player's own process.

`shots/work/land.sh`, then `land2.sh`: Sanctuary's 45 kg crate pulled into the right hand, raised, let go with the hand still.

| Run | Setting | What | Value | Source |
|---|---|---|---|---|
| land1 | on | the crate trailing the hand (`fLightKg` 10), let go | landed at 1.33 m/s, under 3: no noise | logged |
| lnd1 | on, `fLightKg=0` (a test aid) | the crate raised above the head, let go | landed at 3.19 m/s on the ground (layer 17) | logged |
| lnd1 | on | the noise | level 100, the crate's 45 kg | logged |
| lnd1 | on | the player's `actorsGeneratedDetectionEvent` read back after the call | level 100 at the landing's place | logged, game state |
| lnd0 | off | landings, noises | none | logged |

Not measured: an NPC hearing it. The read-back proves the game's own setter stored the event, not that anyone acted on it. Both tries to show a raider coming to look failed in the same way, on and off alike. In `land1`/`land0`, `setav invisibility 1` didn't hide the player: the raider ran to them in 2 s and killed them. In `lnd1`/`lnd0`, with detection off (`tdetect`) while it was placed 12 m behind the sneaking player, it came straight to them 3 s after detection came back on, before the drop. A raider out of sight of the player is the setup still needed: in the headset, a can thrown past a raider that hasn't seen you.

**Breaking (`bThrownBreaks`).** The same landings, at `fBreakLeastSpeed` (5 m/s) or more and not on someone: the thing takes `fBreakSelfDamage` (1), and what it landed on takes `fBreakDamage` (1) if the thing is at least as heavy (`higgs::DamagesWhatItHits`, tested; a static reads as too heavy). The damage is the game's queued destruction damage, 2229197 (0x140c461e0) on CommonLibF4's `TaskQueueInterface` (2698331): (queue, ref, damage, attacker, bool). Its two callers in the exe, Papyrus's `DamageObject` functor (0x1411503b0) and 0x1406a66b3, pass no attacker; the functor passes true, as NGVR does. HIGGS passes the player as the attacker, which may matter for ownership and crime: not done. The thing is no longer watched once damaged.

`shots/work/brk.sh`: a kids' lunch box (`LunchBoxKids01`, MISC 1E55E5; destruction health 1, one stage, from the ESM) placed at the player, taken, raised above the head and thrown down.

| Run | Setting | What | Value | Source |
|---|---|---|---|---|
| brk1 | breaks on, before the fix below | landed at 7.16 m/s on a static (layer 1), damaged by 1 | then NGVR crashed 1.5 s later | logged, crash log |
| brk2 | breaks on | landed at 6.36 m/s, damaged by 1 | a second later its 3D replaced, the reference still enabled | logged |
| brk3 | breaks and noise on | landed at 7.09 m/s; the box reads 10.0 kg | a noise of level 50, stored; damaged; its 3D replaced | logged |
| brk0 | off | landings, damage | none | logged |

The crash in brk1 was the watcher's own: the destruction swapped the box's body out, and the slot it had kept its id and shape, so the watcher read a freed motion (`[rax+0x40]`, the velocity). Each frame it now checks that the body is still its reference's own (`BodyIdOf`), which `bThrownNoise` needed too. brk2 and brk3 ran to the planned quit; their crash logs are the known exit crash in `GetMusicType`.

Not run: something thrown onto a destructible that breaks it. The box was the only destructible there. The rule's in the tests and uses the same call.

### The throw's spin, HIGGS's way (`[Grab] fThrowSpinScale`, `fThrowSpinMostMetresPerSecond`; 1 and 0, as before)

Row 13 of `docs/HIGGS.md`. A thrown thing keeps `fThrowSpinScale` of the spin it had in the hand, and less if its centre of mass would then go round the palm faster than `fThrowSpinMostMetresPerSecond`: the distance is across the spin's axis, from the palm as `Drive` last had it (`higgs::ThrowSpinShare`, tested). HIGGS's are 0.6 and 5; it takes the controller's spin, NGVR the held thing's, which is the servo's last turn. HIGGS also adds that turn's speed at the centre of mass to the throw: NGVR's throw is the thing's own measured velocity, which has it already, uncut. `shots/work/spin.sh`: a teddy bear thrown with the wrist turning 90 degrees in 0.24 s.

| Run | Setting | Spin in the hand | Spin thrown | The motion's spin read back | Source |
|---|---|---|---|---|---|
| spin1 | 0.6, 5 m/s | 35.91 rad/s | 5.82 rad/s, cut to 5 m/s at 0.86 m off the axis | 5.82 rad/s | logged |
| spin0 | 1, 0 | 34.26 rad/s | 34.26 rad/s | 34.26 rad/s | logged |

The fake hand turns in jumps of 15 degrees, so the servo turns hard to catch it: 35 rad/s is the harness, not a wrist. Whether throws want HIGGS's numbers is for the headset.

### What you hold doesn't push you (row 8 of `docs/HIGGS.md`): measured, nothing to build

A held thing is given the player's collision group with its own layer (`filter 0x1d30004 now 0x80004` in the `took` line), and bodies of one group don't collide, so it can't shove the player. `shots/work/push.sh`: Sanctuary's 45 kg crate held, then the hand moved into the player's chest from 16 s to 26 s.

| Run | What | Value | Source |
|---|---|---|---|
| push1 | `fReachUnits=300`: the crate held where it was taken, about 180 units out | never reached the player: no test | logged |
| push2 | the player set beside the crate, `fReachUnits=45`; the crate's centre while the hand was in the chest | 28 units off the player's axis, 30 up, 0.02 units from where the hand wanted it | logged |
| push2 | the player's place from the setpos to the quit | (-80275.3 89385.0), unchanged | logged |
| push2 | the crate, 36 units across, inside the player's capsule | | inferred |

A grab with `fReachUnits` well past the default (14) holds the thing at the distance it was taken, which is also why `spin1`'s bear was 0.86 m off the palm.

### Hands setting off traps (`[Physics] bHandsSetOffTraps`, `sTrapTriggers`, `fTrapReachUnits`, off; row 9 of `docs/HIGGS.md`)

HIGGS makes a hand count as the player in a trigger volume. The user's decision (2026-11-11): traps only. FO4's path, read in text.asm:

| Address | What | Source |
|---|---|---|
| 2208739 (0x1406b11f0) | the trigger event's handler, subscribed to each trigger body's signal at 0x14050e97a; calls enter at +0xF8, leave at +0x132 | text.asm |
| 2208739 +0x18 | 2208693: the trigger's own reference, via `bhkNPCollisionObject::Getbhk` (2277919, the body's user data at +0x88) and `TESObjectREFR::FindReferenceFor3D` (2201082) | text.asm, CommonLibF4 names |
| 2208756 (enter) | reads three things of the other body: user data +0x88 (2277918 at +0x1C), whose +0x10 goes to FindReferenceFor3D (+0x36); the layer, +0x44 & 0x7F, against 30 (+0x8B); the id, +0x60 (+0x1D1), listed in ActiveTriggers (0x1431f19e0) under the trigger's and the reference's handles | text.asm, hknpBody.h's offsets |
| 2208756 +0xB8 | 2229904, the knock state at +0x130 not 0 or 7: an actor's body on a layer other than 30 counts only dead or knocked down | text.asm |
| 2208757 (leave) | the same three; takes the id off the list, and with none left sends the leave event | text.asm |
| 4826712 and 4826713 slot 1 (0x141195ca0, 0x141195e20) | `GameScript::BasicEventHandler`'s trigger sinks, which send OnTriggerEnter and OnTriggerLeave (strings at 0x1424c1d40 and 0x1424c1d50); the event is the trigger's reference, then the one entering or leaving | CommonLibF4's vtable IDs, text.asm and .rdata |

Havok raises no trigger event for a hand's keyframed body, hooks or not (plate3 and plate4, below). So NGVR looks for itself. Every 10 frames it lists the references within 600 units of the player whose base is in `sTrapTriggers`. Each frame it measures each hand's capsule against each one's model bounds. A hand within `fTrapReachUnits` is in: NGVR calls the enter path itself, with a body of its own making. That body is 0x90 bytes with the hand body's id, layer 30 (the character controller's, so the actor check passes for a live player), and user data whose scene object FindReferenceFor3D turns into the player. A hand a unit past the reach is out, and NGVR calls the leave path with the id it went in as. Two hands are two ids, and the player's feet a third: the game sends the leave event when the last one goes. There are no hooks. The code is checked at GameDataReady: the two calls in 2208739, the four calls and four reads above. If any differs, a warning, and the setting does nothing. A load, a new world or the setting turned off takes every hand out first.

`shots/work/tr.sh` (the repo's NGVR.ini, `Physics.bLog=1`): the plate placed at the player, the player moved 39 units back, the right hand's capsule over it from 9 to 13 s and 15 to 17 s, then a walk over it from 20 s.

| Run | Setting | The scripts are told, 9 to 17 s | At the walk, 20 s | Source |
|---|---|---|---|---|
| plate3 | the old hooks on the branch, the hands' layer touching 12 and 22 | nothing; no trigger event for a hand's body | the player entered | logged |
| trap1 | `bHandsSetOffTraps=1` | the player entered at 9.0 and 15.0 s, left at 13.0 and 17.0 s, each the frame the hand moved; the hand 3.5 units inside the bounds when down, 33.6 off when up | the player entered and left, Havok's own events | logged |
| trap0 | off | nothing | the player entered and left | logged |
| trapmix1 | on; the player left standing on the plate (no move back), the hand in and out 14 units ahead of the feet | nothing: the hand's body went on and off the list (NGVR's log) while the feet kept the player in | the player left, as the feet stepped off | logged |

The first call also logged that FindReferenceFor3D takes the player's first-person 3D as the player, and that the player the trigger code returns for it (2698073) is CommonLibF4's singleton (4798212): two sources agreeing. trap1 and trapmix1 ran to their quit with no crash.

Measured: the plate's events, by the scripts' own sinks. Not measured: a trap firing at the end of it (the plate here is linked to nothing), a tripwire, a bear trap, and a real hand's feel for `fTrapReachUnits`. The test is against each trap's model bounds from its OBND, not its trigger shape: the plate's are 54 by 40 by 16 units, the handmade tripwire's 178 by 24 by 20, so a hand counts up to about 12 units beside that wire. Not handled: `[Physics] bEnabled` turned off while a hand is in leaves it listed until a load.

### The weapon's own shape (`[Physics] bWeaponShape`, `iWeaponShapeMostParts`, `fWeaponShapeLeastUnits`, `fWeaponShapeRadiusUnits`, off; row 16 of `docs/HIGGS.md`)

HIGGS copies the weapon's own collision shape. In FO4 the held weapon has none: the first-person tree dump, which now marks collision objects, found one only on the Pip-Boy's `c_screen` with the hunting rifle drawn (wcol2). So NGVR makes the shape, as ROCK does on FO4VR (its generated weapon collision; the idea, none of its code). When the weapon's line is measured (`Hands.cpp`, ten frames after it appears), every mesh under it that isn't culled or skinned gives its points, from the vertices the game keeps on the CPU (`ShapeLogic.h`), on the frame the line uses: the weapon node's on a gun, the hand's on anything else. `Physics.cpp` keeps the parts whose box's longest side is at least `fWeaponShapeLeastUnits`, the longest first, at most `iWeaponShapeMostParts` (`BiggestParts`, tested). Each gets a convex hull from the game's own Havok builder and a keyframed body on the weapon's layer, all driven to the same frame. Their linear velocity is taken at the centre of mass, since a hull's centre is well off the frame's origin. With no part made, it's the capsule as before.

| Address | What | Source |
|---|---|---|
| 2257121 (0x141335e90) | fills a hull build config: a tolerance of 0.01 at +0x00, shrinking on at +0x04, at most 0xFC vertices at +0x2C | text.asm; the same bytes ROCK checks on FO4VR's (0x1416d4ab0) |
| 2257122 (0x141335f20) | builds an `hknpShape` from a strided array of points (data, count, stride), the rounding (xmm1) and that config (r8) | text.asm; ROCK's FO4VR builder (0x1416d4b30) takes the same |
| 657806 (0x142483420) | `hknpConvexPolytopeShape`'s vtable: its RTTI names it; the first hull's vtable is checked against it, and a mismatch turns the setting off | RTTI, CommonLibF4's vtable IDs |

The bytes of both functions are checked at GameDataReady. The first hull built logged "hknpConvexPolytopeShape's" and a reference count of 1.

| Run | Weapon | Parts | Source |
|---|---|---|---|
| wsh1 | hunting rifle (4F46A) | 8 bodies of its 15 meshes; the rounds and casings are under 3 units; the stock reaches 6.2 under the bore against the capsule's 2.5 | logged |
| wsh2 | sledgehammer (E7AB9) | 2: the handle, (-1.8 -3.9 -31.4) to (1.6 0.3 31.0), and the head, (-2.4 -9.1 30.9) to (3.6 7.2 35.8), so the head is 16 across; the capsule is 2.5 round the handle's line and runs 6 past the head | logged |

`shots/work/wshp.sh`: a tin can (TinCan01, 1F90A: 8 across and 11 tall by its OBND) placed at the player, who is moved 39 units back. The sledgehammer is drawn, turned down in 20 degree steps 20 units above the can, then lowered past it in 8 steps from 16 to 18.8 s. The can sits 9.5 units across the head's frame from the handle: inside the head by 2.2, clear of the capsule by 4.1. Its place every 2 s (`iLogForm`); where it is on the hammer's frame from the logged frame (`hammer.py` in the session's scratchpad).

| Run | Setting | The can | Source |
|---|---|---|---|
| wsh5 | on | still through the turn; pushed 3.0 units outward as the head came down past it | logged |
| wsh6 | off | never moved | logged |
| wsh4 | on, the can 8.1 across, the start 12 lower | pushed 32.8 units as the head came down | logged |
| wsh0 | off, as wsh4 | tipped onto its side in place (2.5 units) at the end of the turn, when the capsule's tip came within about 3 units of it; nothing as the hammer came down | logged |
| wsh3 | on, the turn in one frame | knocked 285 units at the turn, before the lowering | logged |

wsh3 is what a fast swing does: a keyframed body sent 120 degrees in one frame hits hard. That's true of the capsule too. Not run: a gun's stock against something, a held thing, a headset. Every equip builds the hulls again: the rifle's eight took 3 ms (wsh1).

### Two hands on something swung (`[Hands] bTwoHandMelee`, `fTwoHandMeleeLeastUnits`, off; row 7 of `docs/HIGGS.md`)

HIGGS moves a two-handed weapon from both hands. NGVR already does this for a gun (`[Hands] bTwoHand`): the left grip near the barrel takes hold of a place on the gun, and the gun turns about the right hand to keep that place in the left palm (`HeldByTwo`). With `bTwoHandMelee` on, the same goes for something swung. Its line is the one its physics body is made round (`WeaponLine`, measured from its meshes when it's drawn: a sledgehammer's runs from below the hand to past its head). The left grip within `fTwoHandReachMetres` of that line takes hold of the nearest place on it, but no nearer the right hand than `fTwoHandMeleeLeastUnits`. Then the weapon's frame turns as a gun's does: the drawn weapon, the hand that holds it, the physics body (`WorldWeapon`) and so the swing's hits go with it. `bTwoHandToggle`, `fTwoHandLetGoMetres` and `fTwoHandSeconds` work as for a gun. While the left palm is within reach of the line, its grip is the hold's, not the game's, as it is near a gun's barrel. The place taken is on the line, not where the palm is, so the weapon turns to put its handle in the palm as the hold comes in over `fTwoHandSeconds`. HIGGS's idea, none of its code. The pure part is `StepTwoHandOnLine` and `OnLine` in `HandLogic.h`, tested in `tests/HandTests.cpp`.

`shots/work/wshp.sh` with the sledgehammer (E7AB9) drawn, the right controller at (0.2, -0.3, -0.35) and pitched 40 degrees. wtm1 stepped the left controller through eight places to find one on the handle: at (0.2, -0.36, -0.28) the palm was 4.3 units from the line, 7.4 along it below the right hand. wtm2 and wtm3 put the left hand there at 12 s, pressed its grip at 13 s, moved it 10 cm right at 15 s and 10 cm left of the start at 17 s, and let go at 19 s. `Physics.bWeaponShape=1` and `Physics.bLog=1` log the weapon's frame every 90 frames; the table gives the frame's z axis, the handle's direction.

| Time | Left hand | wtm2, on: the handle's direction | wtm3, off | Source |
|---|---|---|---|---|
| 12 s | on the handle, grip up | (0.54 0.54 0.64) | (0.54 0.54 0.64) | logged |
| 13 s | grip pressed | "two hands on", 7.6 units from the right hand; (0.82 0.51 0.27), turned 27 degrees to put the handle in the palm | unchanged | logged |
| 13 s | the same | about 30 degrees, from the palm 4.3 off the line at 7.4 along it | | inferred |
| 15 s | 10 cm right | (0.24 0.94 0.26), turned 42 degrees | unchanged | logged |
| 17 s | 10 cm left of the start | (0.97 -0.04 0.25), 75 degrees from the last | unchanged | logged |
| 19 s | grip let go | "two hands off"; the weight 0.69, then 0 by the next log line; back to (0.54 0.54 0.64) | unchanged | logged |

The frame logged is the physics body's. The drawn weapon turns too: in the left eye's stills at 16 s, off, the handle stands upright in the right hand with the head across to the right; on, the handle leans across the view to the left, its head turned. 10 cm is 7 units, so a palm 7.4 along the handle turns it about 43 degrees: inferred, and it agrees with the 42. Not run: a swing with both hands against something, a headset, left-handed, a short weapon such as a knife. The hold is on the line from the meshes, so `bWeaponShape` needn't be on; with it on, the hulls turn too. The least distance was a constant of 5 in these runs and is the key's default now.

### Things on a held tray go with the player (`[Grab] bCarryContents`, `bKeepUpWithPlayer`, `[Physics] bHandsAtView`, off; row 10 of `docs/HIGGS.md`)

HIGGS keeps what's in a held container with the player. Each frame it finds the bodies resting on the held one (`GetContainedRigidBodies`: a box query, then each body's shape cast down onto the container) and moves them, and the held body, in the player's space: the room node's movement is added to their velocity before the physics step and taken off after. NGVR holds a thing by steering its velocity toward the hand (`Servo`), so it took three settings, each its own switch.

- `[Physics] bHandsAtView`: `WorldHand` and `WorldWeapon` add `hands::ViewShift`, the player's place plus the headset root's offset at the last update less the game's root now. Without it the grab places the hands from the game's own camera root, which trails the player by 8 to 11 units at a run (`ct12`), so the tray slid back under the can. Reload's own shift (`ej2`, `ej3`) is skipped with it on.
- `[Grab] bKeepUpWithPlayer`: the top speed (`fMostUnitsPerSecond`, cut for a heavy thing by `fLightKg`) counts beside the player (`CapBeside`), so a 30 kg tray keeps up at a run. The player's speed is the camera root's (`PlayerMotion` in `GrabLogic.h`), over `fPlayerSpeedSeconds`.
- `[Grab] bCarryContents`: each frame, loose things whose centre of mass is inside the held thing's model bounds, or up to `fCarryAboveUnits` straight above them (`RestsIn`, a slab test), get the held thing's own change of linear speed this frame, as `Drive` sets it for the same step. Only the linear velocity: `SetBodyLinearVelocity` (2277671, 0x141872860) calls 0x14125f060, which compares against the motion's +0x40 and leaves the spin alone. A thing stays carried 0.15 s after it was last seen resting, so a change and the one that takes it back both reach it. `fCarryMostChange` cuts a frame's change past 2000 units a second.

Unlike HIGGS, a quick move of the hand also carries what's on the tray, since the change passed on is the held thing's, not the player's.

`shots/work/ct.sh`: Sanctuary; a cafeteria tray (MISC 59A82, 29.9 kg as Havok has it) and a tin can (1F90A) placed at the player. The left hand pulls the tray at 7 s and holds it level. `ngvr.ontop 1F90A 59A82 10`, a new debug console command, sets the can on it at 13 s. The left stick runs from 17 to 19 s, over a kerb step-up 0.61 s in. A snap turn comes at 24 s. `Physics.iLogForm` logs the can every 2 s. `Grab.bLog` logs, each frame with a change, the kick, the player's and the tray's speeds, the can on the tray's axes, and its speed beside the tray before and with the kick. Stills at 16, 21 and 26 s, off the run: a still is a 31 ms frame.

| Run | bHandsAtView | bKeepUpWithPlayer | bCarryContents | Kick from | The can | Measured or inferred |
|---|---|---|---|---|---|---|
| ct20 | 1 | 1 | 1 | the tray's change | on the tray at the end; through the run, the kerb and the snap turn; tipped on its side | measured |
| ct24 | 1 | 1 | 1 | the tray's change | the same; after the turn at the tray's edge, on its side | measured |
| ct21 | 1 | 1 | 0 | | off the tray within 1.2 s of being set on it, before the run | measured |
| ct23 | 1 | 1 | 0 | | off in the run, 74 units behind the player | measured |
| ct22 | 0 | 0 | 0 | | off in the run | measured |
| ct19 | 1 | 1 | 1 | the player's change | off 0.83 s into the run, after the kerb | measured |
| ct18 | 1 | 1 | 1 | the player's change, 0.03 s | off 0.83 s in, after the kerb | measured |
| ct16 | 1 | 1 | 1 | the player's change, 0.03 s, cut at 100 | off 0.81 s in, after the kerb | measured |
| ct13 to ct15 | 1 | 1 | 1 | the player's change | off 1.04 to 1.05 s in, at a still's 31 ms frame | measured |
| ct12 | 0 | 1 | 1 | the player's change | off 0.19 s in: the root 8 to 11 units behind | measured |
| ct5 to ct8 | 0 | 1 | 1 | the player's change | off 0.14 to 0.37 s in | measured |

The can's speed beside the tray once each frame's kick is in, in units a second, over the same part of the run: its first 0.83 s, as long as `ct19` kept the can. The kerb is at 0.61 s.

| Run | Frames | Median | 90th percentile | Most | Measured or inferred |
|---|---|---|---|---|---|
| ct19, the player's change | 123 | 29 | 91 | 115 | measured |
| ct20, the tray's change | 122 | 4 | 7 | 23 | measured |
| ct24, the tray's change | 124 | 5 | 11 | 17 | measured |
| ct20, the whole run, 2.48 s | 343 | 4 | 6 | 39 | measured |
| ct24, the whole run, 2.49 s | 348 | 5 | 9 | 17 | measured |

What it took:
- `ct5`, `ct6`: the player's speed averaged over 0.05 s came late. The tray's dividers pushed the can on first, and the late kick then threw it forward.
- `ct7`: read over one frame from the player's place, the speed jumps 40 to 60 units a second frame to frame. The place moves by Havok's whole-millisecond steps, the frame by the clock.
- `ct8`: read from the camera root, the kick matched the tray's own change within a few units a second. The can still went: the game's root trailed the player and the tray with it, so the player's capsule shoved the can. That led to `bHandsAtView`; `ct13` on, the root is 0.0 off the player in every logged frame.
- `ct13` to `ct15`: a still's 31 ms frame gave a spike in the speed read from places. The +spike reached the can, the can left the tray, and the -spike never did. The 0.15 s linger and `fCarryMostChange` came from this; the stills were moved off the run.
- `ct16` to `ct19`: the kerb. The tray's own speed differs from the player's frame to frame (the servo's, 245 to 194 across where the player read 219 to 198 in `ct19`), and at the step-up the can, briefly off the tray, slid off its end at 50 to 130 units a second. Passing on the tray's own change, as `Drive` sets it, puts the can and the tray through the same step with the same change.

Not done: the snap turn swings the tray and what's on it round the player (seen in `ct20` and `ct24`, the can kept); the can's mass isn't counted towards `bHeavySlows`; the 400-line log ran out before the turn, so the turn is seen in the 2 s log and the stills only.

### Havok's step at the headset's rate (row 14 of `docs/HIGGS.md`): measured in the log, nothing changed

HIGGS steps physics once a frame by the frame's length, split in 2 or 3 when the frame is longer than 1/70 s. `[Game] bPhysicsStepPerFrame` (on, `GameSpeed.cpp`) already steps once a frame by the frame's length and never splits, so the two agree up to 14.3 ms frames. The `timing:` line, every 600 frames, now ends with what Havok did over those frames: "substeps 0/1/2/3+: a/b/c/d, step A to B ms, mean C" (`SampleHavokStep` each presented frame, the engine's globals 2704764 and 2704758; 0x143d87e8c is the step after NGVR's patch, times the game's time scale, as text.asm shows at 2277709 +0x161). plate3, the fake headset:

| What | Value | Source |
|---|---|---|
| frame rate | 168 to 173 fps | logged |
| substeps a frame | 1 on all 600 of each window | logged |
| step | 5.00 to 8.00 ms, mean 5.78 to 5.97, the frame's own | logged |
| at 90 Hz | 11 and 12 ms in turn, mean 11.1 | inferred |

The step comes in whole milliseconds: the frame timer works in integer ms (2267969, as `InstallGameSpeedPatches` reads it). At 90 Hz a step 9 % longer every few frames is a candidate for jitter in held things, which HIGGS's split wouldn't touch. Not changed; the headset log will show it.

**The step from the frame's real length (`[Game] bPhysicsStepFractional`, off).** The user, 2026-11-11: build it, off, to test later. The step function (2277709) takes the frame's time as its one float, then two bools. `Main::OnIdle` (2228917, CommonLibF4's name) calls it at +0xEB, and 2228926 at +0x92, each with `BSTimer`'s delta (2703181, CommonLibF4's `QGameDeltaTime`: the timer's +0x10, its whole-ms delta times the time multiplier). Beside it at +0x14 is the delta before the multiplier (CommonLibF4's `realTimeDelta`; BSTimer's update, 2267969, writes both, read in text.asm). The hook times its own calls on the steady clock and hands on that, times the same multiplier, while it's within `fPhysicsStepFractionalWithinMs` (2) of the game's; otherwise, as after a load, the game's (`gamespeed::FractionalStep`, tested, with a 900-frame run whose sum stays with the game's). The three other calls, on loads, keep the game's. `shots/work/frac.sh`: Sanctuary, six teddy bears, the `timing:` lines.

| Run | Setting | Step range | Step mean | Frame mean | Steps from the real length | Source |
|---|---|---|---|---|---|---|
| frac1 | on | 5.50 to 8.33 ms, fractional | 6.06 to 6.37 ms | 6.05 to 6.36 ms | 599 to 601 of each 600 | logged |
| frac0 | off | 5.00 to 8.00 ms, whole ms | 6.12 to 6.82 ms | 6.11 to 6.79 ms | | logged |

The fake headset runs uncapped, about 160 fps, so this shows the step following the frame, not the 90 Hz case. Untested: the headset, held things' jitter with it on and off, VATS and other slow time (the multiplier is the timer's own, so slow time should still slow physics).

### The view held while the headset is off (`[VR] bHoldHeadWhenOff`, off)

Play-test item 5: set down in the pause menu, the headset looked at the ceiling from 0.45 m under standing, and the body closed round the camera. OpenVR's activity level for the headset says whether it's worn ("user interaction" or its short timeout); every change is logged. With the setting on, the head keeps its last worn pose while it's off. `sFakeInput`'s `Ho1` and `Ho0` fake taking it off and putting it on (`shots/work/ho.sh`: off at 12 s, the head turned to the floor at 12.5, on again at 18).

| Run | Setting | The 15 s still, off | The 19 s still, worn | Source |
|---|---|---|---|---|
| ho2 | 1 | ahead, held | the floor | measured |
| ho3 | 0 | the floor | the floor | measured |

Not known: whether ALVR passes the Quest's proximity sensor on, so that the level changes as soon as it's off. Without a sensor SteamVR goes idle only after about 10 s still. The user's log will say.

### Night vision in the scope (`[Scope] bNightVision`, off)

Play-test item 33. The game marks a night-vision scope by the image-space modifier its zoom data names (BGSZoomData +0x38: zd_ScopeNightVision, 00094636, on every `_NV` scope zoom in Fallout4.esm) and applies it to the whole flat screen. NGVR's scope is a picture on the eyepiece, so the look goes into the scope's own image-space pass: the cinematic and tint settings in ImageSpaceManager's current data are set from `sNightVisionLook` (saturation, brightness, contrast, tint amount and colour; default 0, 2.5, 1.1, 0.8, 0.3/1/0.3) for that pass and put back after. `sNightVisionModifiers` lists modifiers by editor ID or form ID. The game's own modifier isn't read: its values are in interpolators CommonLibF4 doesn't lay out. `shots/work/nv.sh` (the Hunting Rifle with the Medium Night Vision Scope, AF2B6, at 23:00):

| Run | Setting | Scope picture mean RGB | Right eye mean RGB | Source |
|---|---|---|---|---|
| nv5 | 1 | 35/56/35 | 26/40/50 | measured |
| nv6 | 0 | 25/33/36 | 29/42/51 | measured |

nv1 to nv4 never drew the gun (nv1 and nv2 also quit too soon). Inferred, not measured: nv5 drew once a trigger pull at 14 s was added after A, as fl.sh and scope.sh have.

### The pick eased against a shaking hand (`[Activate] fSmoothSeconds`, 0)

Play-test items 8 and 11, with 7's restarts: the user's log had the quick container's input context (25) pushed and popped 28 to 108 times a minute while looking at a container. A still hand never flips it: the 10mm aimed along the no-gun hand's working line (lfl8, lfl9) held the list from 10 s on; turning the head away didn't either (lfl10). A shaking one does: `shots/work/lft.sh` swings the gun's pitch between 38 (off the toolbox) and 46 (on it) every 0.1 s. `fSmoothSeconds` eases the pick's line toward the hand's with that time constant, shared by the game's pick threads.

| Run | fSmoothSeconds | The list opened, 12 to 24 s (measured) |
|---|---|---|
| lft1 | 0 | 60 times |
| lft2 | 0.3 | 0: open from 10.2 s throughout |
| lft3 | 0.15 | 0: open from 10.1 s throughout |

Earlier tries (lfl1 to lfl7) never had the gun on the box: aiming by eye missed, and without the step back the box is too near. lfl8 logged the working no-gun line to aim by.

### The console on the panel (`[UI] bConsoleFromScreen`, off)

Play-test item 10: the console opened (the game stopped) but never showed. `ngvr.showmenu Console` opens it in a run (con1). Its movie is open, visible, at full alpha (con2), but its menu lacks `kCustomRendering` (flags 0x8c7, depth 19; the pause menu 0x84c8e5d, depth 11; con3, con4), so the game draws it straight onto the flat screen (con8's present.bmp has its text), never into the menus' layer the panel shows. Setting the flag once open, and reshowing it, didn't change that (con6, con7). With `bConsoleFromScreen=1`, while it's open, its part of the flat screen (`sConsoleRegion`, 0,0.58,1,0.42) goes over the menus' layer, opaque, just before the panel's drawn: con10 shows its lines and "Command: fw 2B52A" on the panel, readable, over the flat picture behind them. A first try into the carried copy (con9) showed nothing: the panel draws the live layer.

### Parts over a cell's slot left out (`[Reload] bSeatClearsParts`, off)

Play-test item 12: the automatic plasma rifle wouldn't take its cell. The user's tries had the cell "against the gun, pushed" over and over, held 13 to 16 up the well's line: a receiver part's box, (-0.03 8.44 4.43) half (5.35 13.73 6.57), reaches over the slot, and coming down from the top the cell meets it before it's in. With `bSeatClearsParts=1`, on an `sCellWeapons` gun, the parts the cell's box overlaps where it sits seated are left out of the collision (`well::DropSeatParts`): they're the slot's own pieces or reach over it, so they can't be what stops a seated magazine.

| Check | Result |
|---|---|
| WellTests (inferred from the logic) | a cell coming down onto a part over its slot is held above it (z over 12); with the part left out it goes to the seat |
| seatc2, the plasma rifle 100AE9, measured | 5 of its 12 parts left out, that receiver part among them; the 7 kept are the six small pins at z 10.4 to 11.3 and the grip |
| seatc3, the 10mm, measured | before it was cells only: 4 of its 7 parts left out, the grip and receiver among them (a box magazine's seat is inside them), so it's cells only now |
| seatc4, both, cells only | the 10mm keeps all 7; the plasma rifle leaves out 4, that receiver part among them |

Not yet run with hands bringing a cell in at an angle: the user's play is the test. The Cryolator (12b) and Baseball Launcher (12a) may gain too.

### The loot list steps by a flick (`[Input] bFlickScrollsLoot`, off)

The user: the loot menu doesn't respond, the stick's flicks jump and sneak while it's up. With `bFlickScrollsLoot=1`, while the HUD's quick container (`CenterGroup_mc.QuickContainerWidget_mc`) shows, a flick up or down of the turning stick is the pad's d-pad up or down, which steps its list, and never `sTurnStickUp` or `sTurnStickDown`. Input.cpp asks the UI thread once a frame (`handhud::ElementShowing`).

| Run | Setup | Result (measured) |
|---|---|---|
| lsc2, lsc4 | the toolbox as loot11 had it, flicks down at 11.5 and 14.5, on | "the loot list shows"; the highlight Duct Tape, then Silver Locket, then Adjustable Wrench (stills at 10, 13, 16 s) |
| lsc3 | the same, off | "a flick down presses rs" twice; the highlight stays on Duct Tape |
| lsc7 | the user's own INI (`bSendActions=1`, `sTurnStickDown=Sneak`), `fHeightOffset=0` so the fake headset's hand finds the box, on | the highlight Bobby Pin, then Duct Tape, then Fuse; no sneaking |

The left hand's pull (play-test item 9) didn't reproduce: `gg4`, the 10mm drawn, the left grip pulled a Stimpak 74 units off in 0.14 s.

### A beam's start (`[Hands] bPlaceBeams`, off in the repo, on in the user's INI since 2026-11-09)

The user's play test: the Gatling Laser's beams "come from a fixed point attached to the player's head", and the same for the Scattered Institute laser and the Cryolator. A shot already leaves the drawn muzzle (`bAimFromMuzzle`), but each frame a beam's update puts it back on its shooter's projectile node as the animation holds the gun, in front of the body. NVVR had the same and its `PlaceBeams` (Sight.cpp, the user's design) moved each live beam's subtree onto the muzzle; the user confirmed it fixed.

- *Finding the beams.* `BeamProjectile::UpdateImpl`, vtable slot 0xCF, is hooked (`REL::THookVFT`). The vtable is 0x14257b2f0 by CommonLibF4's `VTABLE::BeamProjectile` (ID 700255) and by its own RTTI (the pointer before it leads to `.?AVBeamProjectile@@`). The slot is CommonLibF4's `Projectile` layout, and the decompile of 0x140e1e600 is a per-frame update that looks up the actor by the handle at +0x1A8 (`Projectile::shooter`) and reads its place at +0xD0. After the game's update, a beam whose shooter is the player has its handle and time kept, 16 at most.
- *Moving them.* In `hands::Update`, after the gun is posed and next to `PlaceMuzzleFlash`, each kept beam not updated for 0.25 s is dropped; the rest have their 3D root's local set so its world origin is the drawn muzzle, and the subtree updated. The first-person tree's world is the game's less the player's place, so the muzzle is put back in the game's world first (`glb1` left the beams alone: "120575 units from the muzzle", the player's distance from the world's origin). Only the place moves: the beam keeps the direction the game gave it, from the animation's node to what it hit, as NVVR's does.
- *Not a beam.* The Cryolator fired five shots in `glc2` and no beam was kept: its stream is something else, still to find. In `glc3` and `glc4`, A on its examine screen left it unequipped and nothing was drawn.

`shots/work/gl.sh NAME PLACE` (env `GUN`, `AMMO`, `AMMON`): the gun held 30 degrees left of the body's heading, the trigger held 17 to 22 s, stills every second from 18.5.

| Run | Gun | bPlaceBeams | Result |
|---|---|---|---|
| `glb1` | Gatling Laser | 1 | the muzzle in first-person space: every beam left alone |
| `glb2` | Gatling Laser | 1 | "a beam 'LaserRifleBeamRed' moved 41.2 units onto the muzzle as drawn", 581 moves; a new beam about 1 unit off (it starts at the launch origin); the stills show the beams leaving the barrel's end |
| `glb3` | Gatling Laser | 0 | the beams start near the body's middle, well right of the barrel |
| `glc1` to `glc4` | Cryolator | 1 | no beams (above) |

### The skeleton, and what's on it

`BSUtilities::GetFlattenedBoneTree(firstPerson3D)` gives a `BSFlattenedBoneTree` of 111 bones in a flat table, stride 0xA0: `local`,
`world`, `parent`, `child`, `childCount`, `sibling`, `node`, `name`. A parent's index is below its child's, and -1 means the tree's root.
Its `UpdateDownwardPass` (0x1416c6eb0) does a deferred attach (0x1416c75b0), the NiNode pass (0x1416befe0), then the bone array
(0x1416c7230): a bone with a node copies from the node; one without computes `world = parent world * local`. **So nodes are the
authority, and a node-backed bone's flat `local` is stale.** Nodes only appear when something attaches: all of `RArm_*` once armed, the
left arm always (for the Pip-Boy). `GetObjectByName` on the tree can create nodes, so bones are found by scanning the table.

Bones: COM 0, SPINE1 17, SPINE2 18, Chest 19, LArm_Collarbone 20, LArm_UpperArm 21, LArm_ForeArm1-3 22-24, LArm_Hand 25, PipboyBone 45,
Neck 56, Head 57, RArm_Collarbone 62, RArm_UpperArm 63, RArm_ForeArm1-3 64-66, RArm_Hand 67, Weapon 83, Camera 106. Upper arm 18.0 units,
forearm 18.5 (6.15 x 3). The 3D Pip-Boy, with its `Screen`, already hangs under `LArm_ForeArm3/PipboyBone`.

Conventions, measured with the pistol held by the animation: `Weapon` world x right, y along the barrel, z up. `RArm_Hand` world x
forward, y right, z down. The weapon node's local in the hand is (6.39 -2.10 -3.13). Arm bones run along +x, bend towards +y, hinge about
+z. The hand rests a quarter roll from the forearm (right +90, left -90). A left bone is the right's with x and y mirrored and z mirrored
and negated. `NiMatrix3::entry[i]` is local axis i in the parent's axes. Weapon nodes: `Weapon` > `Weapon  (00004822)` > `P-Receiver` >
`Pistol10mmReceiver` > `P-Barrel` > `P-Muzzle` > `ProjectileNode`.

### The hands (`Hands.cpp`, `HandLogic.h`)

Runs on the render thread before the eyes, first-person camera state only:

1. The skeleton's root goes where the head is: `fp->local` such that the `Camera` bone lands on the head position in first-person
   space. First-person space plus the player's location is world space (see "The first-person pass").
2. A first pass of the tree, so the shoulders are current.
3. Each tracked hand: the controller in game axes (`TrackToGame`), the gun on it (`GunOnController`: `[Hands] fGrip*` over the mapping
   from the controller's axes to the weapon node's). The right hand with a gun out sits where the animation's own hold puts it from the
   weapon. Otherwise `HandOnGun`, the inverse of that hold.
4. `PoseArm`: the elbow solved from the shoulder, the two lengths and a hint (`fElbowOut`, `fElbowBack`, `fElbowDown`), the forearm's
   three bones sharing the twist (`fForearmTwist`), the chain stretched to reach the hand exactly. Locals go through `PutLocal`: to the
   node when there is one, otherwise to the flat table. The idea comes from FRIK's `Skeleton::setArms` (GPL-3.0); it's written fresh.
5. A second pass of the tree.

The cost of the two passes hasn't been measured.

### Actions sent to the game (`Actions.cpp`, `ActionsLogic.h`, `[Input] bSendActions`, off)

The user, 2026-11-07, asked why the controls are still Xbox pad presses, and chose "Send actions to the game directly". Fallout 4 VR has the
controllers as an input device of its own (`BSVIVEControllerDevice`, `BSPCVIVEControllerDevice` beside `BSGamepadDevice`, VR event types
`VrWandTouchpadPositionEvent` and the rest, a primary and a secondary wand, prompts in a controller font: its RTTI and strings in
`../fo4-vr-plus/re/strings.txt`). The flat game's control map has only the keyboard, mouse and pad, so NGVR keeps its own map and hands the
game its actions as the input events its devices make.

How the game takes input, from the decompile and measured with `[Debug] bLogInputEvents` (`shots/work/evlog.sh`, `evl1`):
- The queue (0x143273ae0, set by its constructor 0x141672a30, which pools 30 ButtonEvents) hands each receiver its new events through
  0x141673ae0: past the ones older than the receiver's count, then slot 0, `PerformInputProcessing(first new event)`. PlayerControls and
  MenuControls are both called from 0x141673b74. PlayerControls passes the events on to a third receiver at +0x38 of what looks like
  PlayerCamera.
- Each receiver offers every event to each handler unless its handled is 2; the handler's CanProcess decides by the user event.
- The pad's events: one per frame while a button is down, device 2, the XInput bit as the code (Y 0x8000 'Jump', A 0x1000 'Activate'),
  value 1 and the seconds held rising from 0; one as it's let go, value 0 and the whole time. PlayerControls gets each first and leaves it
  handled 1 for MenuControls.
- Scenes and menus turn groups of actions off through BSInputEnableManager, and the handlers ask it themselves (0x141668c20, ID 2268248,
  and 0x141668d20, ID 2268249, beside its AllocateNewLayer and EnableUserEvent). CommonLibF4's layout of the manager doesn't fit
  1.11.240: its cached flags read 0 in play and its layers 100 zeros. So NGVR's events leave `disabled` false, as the pad's do. That the
  handlers' own checks keep an action off in a scene is inferred from those calls, not tested.

NGVR's events are the game's ButtonEvent (its vtable, checked against its RTTI) filled as the pad's are, put before the receiver's first new
event once a frame for each of PlayerControls and MenuControls, the same objects for both. Each takes the receiver's count as its time,
which the queue has just set to its own: with the time left at -1, as the game's own stack-made events have it, one 0.3 s pull of the
trigger fired the 10mm five times (`act10`) where the pad fired once (`act12`). They go only while the game's input context is plain play
(`ControlMap`'s stack top 0); elsewhere the pad goes as before. `[Debug] bSkipActionEvents` makes and logs them but doesn't hand them over:
the control.

Every control and both flicks go this way (`Actions.h`'s fourteen slots). A setting that's a pad button's name sends the action the game's
gameplay map puts on that button, its code as the map has it (the triggers are 0x9 and 0xa there, not XInput bits: `InputLogic.h`'s
`GameCodeOf`). Any other name is one of the game's actions, sent as the pad's if the pad has it, else as the keyboard's (Quicksave, the
Quick* tabs, Run), else the mouse's. Outside plain play such a name presses the pad button the game has it on, if any. The gameplay map,
measured (`evl2`): pad QuickkeyUp/Down/Left/Right on the d-pad, SecondaryAttack 0x9, PrimaryAttack 0xa, Pause Start, TogglePOV Back,
Sprint LS, Sneak RS, VATS LB, Melee RB, Activate A, Pipboy B, ReadyWeapon X, Jump Y; the keyboard adds Quicksave, Quickload, Quickkeys,
Quickkey1 to 12, QuickInventory, QuickData, QuickStats, QuickMap, QuickRadio, Run, ToggleAlwaysRun, AutoMove, Screenshot, Console.

Measured on the fake headset (`shots/work/flick.sh`, the player watched once a second):

| Run | Setting | Result |
|---|---|---|
| act4 | `bSendActions=1`, six flicks up | 'Jump' sent six times; the player rose up to 7869.1, 84.8 above the ground; the pad's Y never pressed |
| act5 | the same, `bSkipActionEvents=1` | 'Jump' made six times, not sent; the player stayed at 7784.3 in all 40 samples |
| act6 | `sTurnStickUp=X`, a 0.3 s flick then a 1.5 s one | 'ReadyWeapon': drawn 0.14 s after the tap; away 0.8 s into the hold, before it was let go |
| act7 | the same, `bSkipActionEvents=1` | the weapon stayed away |
| act10 | `shots/work/gun.sh` (a 10mm, tracked controllers): the left A, the right trigger, `sTurnStickDown=QuickInventory` | 'ReadyWeapon' drew it; 'PrimaryAttack' fired five shots in 0.3 s (the time at -1); 'QuickInventory', the keyboard's, opened the Pip-Boy 0.18 s after it was let go, MenuControls taking it |
| act11 | the same, `bSkipActionEvents=1` | not drawn, no shot, no Pip-Boy |
| act12 | the same, `bSendActions=0` | the pad: one shot |
| act13 | `bSendActions=1`, each event at the receiver's count | one shot for the 0.3 s pull |
| act14 | three pulls 1.2 s apart | three shots, one each, though no game event came between them, so all three had the same time |

The flick down sent 'Sneak'; whether the player crouched isn't logged. In `act8`, `flick.sh` with no controller tracked, QuickInventory
went but the Pip-Boy didn't open; not looked into. Whether a keyboard event turns the game's prompts to the keyboard's isn't measured.

**Action names without sending, the Controls page and the hints.** The receivers are now hooked whenever `[Input] bEnabled` is on, and
each frame every control's setting is read against the gameplay map whether or not `bSendActions` is, so an action's name works with it
off: the control presses the pad button the game has that action on (`PadFallback`). The keyboard's ones do nothing then. As the map is
first read, the actions the page offers that it has no key for are logged as a warning, for a mod's control map. The Controls page's
lists for the twelve controls and both flicks are None, the 39 actions of `ActionsLogic.h`'s `kGameplayActions` (tested against the
page's list), then the pad's buttons, with a line between each part, a taller drop-down, and opened scrolled to the one chosen. The
button hints read a control set to an action as the pad button that action is on (`InputLogic.h`'s `PadNameOf`), so the game's glyph
for that button is redrawn as the control's.

| Run | Setting | Result |
|---|---|---|
| act15 | `flick.sh`, `bSendActions=0`, `sTurnStickUp=Jump` | "12 is 'Jump', sent as the pad's 0x8000"; the game's own pad events went, 'Jump' code 0x8000, six presses; the player rose to 7871.4, 87.1 up |
| act16 | the same, `sTurnStickUp=Jumpx` | "isn't an action in the game's gameplay map: it does nothing"; stayed at 7784.3 in all 20 samples |
| act22 | a brahmin's corpse (`tai`, `killall`, `[Activate] sHand=head`), `sRightTrigger=Activate`, `sRightA=None`, `[Prompts] bLog=1` | the loot list's three "A" icons redrawn as glyph N, the right trigger's; the main menu's Upsell button's too |
| act23 | the same, `sRightTrigger=Activatex` | the list shown in 4 of the HUD movie's readings; no icon redrawn |
| act24 | `shots/work/cpage2.sh`, `sRightTrigger=Jump`, Activate chosen from its list | the list opened at Jump, None then the actions, a scrollbar; "set [Input] sRightTrigger to Activate"; "0 is 'Activate', sent as the pad's 0x1000" the same frame |

act22's proof is the icon's text as the game reads it back after the write; the floating loot list wasn't in the eyes' pictures, so it
isn't seen in pixels. In act17 to act21 the toolbox wasn't in reach of the pick (placed out of view or inside the player).

**The user's INI, 2026-11-07.** Per their choice to send actions directly, the installed INI now has `bSendActions=1` and each control's
pad button replaced by the action the gameplay map puts on it: the triggers PrimaryAttack and SecondaryAttack, the right grip Melee, the
right A Activate, right B Pipboy, left A ReadyWeapon, left B Jump, the stick clicks Sneak (right) and Sprint (left), the left menu Pause,
the flicks Jump and Sneak. Nothing else in it changed; its copy before is `shots/work/NGVR.user-installed-before-actions.ini`. The repo's
defaults stay pad names with `bSendActions=0`. `tools/testrun.sh` always started from the repo's NGVR.ini, so a run never used the user's;
`BASEINI=<file>` now starts it from another.

`shots/work/migrated.sh` (a 10mm, tracked controllers): the left A at 9 s, a flick down at 11 and 13, the right B at 16 and 20, the left
menu at 24 and 28. The sneak meter is the HUD movie's `StealthMeter_mc`, read every 2 s.

| Run | Setting | Result |
|---|---|---|
| act25, act27 | the migrated values as overrides, `bSendActions=1` | drawn; the sneak meter shown at 12 s, hidden at 14 s; 'Pipboy' opened the Pip-Boy (context 3 then 4) and the right B closed it on the pad's side; 'Pause' opened the pause menu (context 2); the pad pressed no button in play |
| act26 | the same, `bSendActions=0` | the same on the pad, but no pause: see below |
| act29 | `BASEINI` the user's migrated INI, nothing of [Input] overridden | "bSendActions = 1"; every control resolved to its action as the pad's; drawn, sneak on and off, the Pip-Boy open and closed, the pause menu open and closed by the left menu; no pad button in play |

**The two receivers' threads.** With the hooks now on for every Input user, whether PlayerControls and MenuControls can run at once
mattered: Build, Resolve and the linking share state. Measured (act31, the migrated values, the Pip-Boy and the pause menu opened):
PlayerControls ran on the game's main thread (584) and MenuControls on four of its workers (520, 524, 532, 536), never overlapping, by a
counter over each whole hooked call. NGVR's part of each call holds `g_lock` anyway, and an overlap logs a warning. act32, the user's INI
again with the lock: the same results as act29, no overlap.

In act25 and act26 the left menu did nothing because `gun.sh` appends "9:L1 9.3:L0" after its `INPUT`, and the entries in effect apply
in the order written, so its L0 undid each later left-hand press. `migrated.sh` has its own input, in time order.

Not done yet: PlayerCamera's receiver.

### Left-handed, and where each control is (`SideLogic.h`, `InputLogic.h`, `[Hands] bLeftHanded`, off; the Controls page)

The user, 2026-11-07: left-handed mode is "not a straight swap". Controls are configurable on both hands, with a Controls page in the menu,
and by default the sticks are as FO4VR has them, "strafe on the left, turn/jump/crouch on the right". They chose a switch per control for
whether it changes hands left-handed, and a role per stick with flicks as buttons.

- A frame's hands stay as the headset gives them, 0 left and 1 right. Everything that meant "the gun's hand" by `hand[1]` or `i == 1` now
  reads `Settings::gunHand` (1, or 0 left-handed); bones, `GunOnController`, `HandOnGun`, `PalmOn` and `GunInHand` take the hand as it is.
- Each of the twelve `[Input]` controls has `b<Control>Swaps`. Config.cpp's `Placed()` works out `controlHand[12]` as the settings are
  read, and every reader of a control goes through it: the pad (`Input.cpp`), the laser's keys (`Panel.cpp`), the button hints
  (`PromptsLogic.h`'s `Wanted`, which names the hand it's on now). Defaults: the triggers and grips swap, so the gun's hand fires and the
  other aims; the face buttons, stick clicks and menu buttons don't.
- Settings that name a hand have their own: `[Activate] bHandSwaps`, `[Pipboy] bHandSwaps` (the screen on the other wrist, `fWristX`,
  yaw and roll mirrored, `MirrorMount`), `[Laser] bHandSwaps`, `[Reload] bEjectSwaps`, `[HandHud] bHandsSwap` (mounts mirrored). All 1.
- `[Input] sLeftStick=Move`, `sRightStick=Turn`, `bSticksSwap=0`. The turning stick's x turns; in play a flick up or down past
  `fFlickThreshold` (0.7), further up than across, holds `sTurnStickUp` (Y, jump) or `sTurnStickDown` (RS, sneak) while it's held, and
  lets go under half that; while a menu pauses the game its y goes to the pad's right stick, to scroll. A snap turn now needs the push to be
  further across than up (`StepSnap`), so a flick doesn't turn. Before, the right stick's y always went to the pad's look axis.
- The gun in the left hand. The weapon's node hangs off `RArm_Hand`, checked once a frame (`tree->bone[weapon].parent == arm[1].hand`). The
  left hand bone goes at the gun's frame times the animation's hold, mirrored (`MirrorHandOnGun`, the mirror `HandOnGun(0)` always used,
  its own inverse). After both arms, the node's local is written as the right hand's target inverse times the gun's frame, from the target
  `PoseArm` was given, not the bones, which the update pass hasn't made yet. Since that write may still be there next frame, the animation's
  local is kept from whenever the node's local differs from what was written (`g_animWeapon`), and the game's support hold is read
  against that. Something swung hangs off the left hand by the animation's local, mirrored. The off hand's animation hold
  (`bTwoHandAnimationGrip`) is mirrored onto the right hand, without its fingers; both hands' fingers come from the controllers.
- The magazine hold learned for the left hand is mirrored onto the right (`MirrorGrip`); saved grips mirror through `GunOnController(0)`.

Measured on the fake headset:

| Run | Setting | Result |
|---|---|---|
| flk1 | right stick flicked up 6 times, down once | `a flick up presses y`, pad 0x8000; the player rose up to 84.6 units each time (`sWatchActor=14`) |
| flk2 | the same, `sTurnStickUp=None`, `sTurnStickDown=None` | the player stayed at 7784.3 |
| lhg1 | `bLeftHanded=1`, the 10mm drawn | the weapon node drawn 7.4 units from the left hand bone, 30.9 from the right; the still shows it in the left hand |
| lhg0 | `bLeftHanded=0`, the same | 30.9 from the left hand bone, 7.4 from the right; the gun in the right hand |
| cpg1 | the Controls page, the right trigger's drop-down set to RB | `config: [Input] sRightTrigger = RB, was RT`; the page drawn. The left A's swap box is below the page's scroll, so that click missed |
| cpg2 | the same, then the left grip's swap box | `sRightTrigger = RB, was RT` and `bLeftGripSwaps = 0, was 1`; both rows show Default, the swap boxes are faint while right-handed |

Verified 2026-11-09 (`lmg0`, `lmg1` under "magpose's keys" in "What's open"): left A ejects left-handed, the right hand takes a magazine at the
shoulder, and it's held by the mirrored learned hold or by `sMagazineRight`. Not verified: seating it left-handed, the Pip-Boy and hand HUD on the
other wrist, the mirrored two-hand animation hold, and any of it on the real headset. The adjust mode's sticks still move a left-handed
grip mirrored (pushing right moves it outward, which is left). The game's 3D Pip-Boy stays on the left forearm.

### Shots

`TESObjectWEAP::Fire` calls prepare at +0x285 (see "How a shot is aimed"). `HookedPrepareLaunch` overwrites the origin and angles after
the original when the shooter is the player in first person with a tracked right hand. It works from the controller as it is now, not
the last drawn frame, with the chain of node locals from `ProjectileNode` up to `Weapon`. The game's own cone of fire is applied after
this, by the angles it reads back.

Proof, on a still brahmin (`sWatchActor=nearest`, `tai`) 79 degrees right of the head with the gun on it: 3 shots, health 230 to 196.5. The same
pose with `bAimFromMuzzle=0`: 3 shots, health stays at 230. Head near it and gun away, 3 shots, 230. The muzzle as drawn and the muzzle
the shot leaves from agree in position and in angle to the tenth (`bLogShots`). Bullet holes on the wall at 10 m don't show in a dump, so
it's that comparison rather than a mark on a wall that shows it leaves the barrel on show.

`player.additem` of a gun rolls its mods: some runs get an automatic receiver, with four shots to a 0.3 s pull. That's the template, not a bug.

### Button prompts (`Prompts.cpp`, `PromptsLogic.h`, `[Prompts]`)

The game's hints are AS3 `BSButtonHint`s. The icon is one text field, `IconHolderInstance.IconAnimInstance.Icon_tf`; `SecondaryIconHolderInstance` is usually hidden, and the label is `textField_tf`, placed right after the icon. With the pad connected the icon holds one character in `$Controller_Buttons_inverted`. In the laser's mouse mode, which is on whenever a panel menu is up, it holds the key in `$MAIN_Font`, as `R)`. So a menu showed keyboard keys the controllers don't have.

The font's characters were read off by putting one into each hint (`[Debug] sGlyphTest`, run `bh6`): A B C D are A B X Y, E view, G and L the shoulders, H and M the stick clicks, I and N the triggers, O menu, F and K the sticks moved, P to W the d-pad, X and Y the triggers as wide pills, the lower case the PlayStation set. The game's own pad hints agree (`bh4`, `bMouseMode=0`): in a container STORE is A, TAKE ALL C, INSPECT M, EXIT B, SORT H, as its control map gives Accept, XButton, R3, Cancel and L3.

Each frame a UI task looks at every hint. A key goes through `[Laser]` to the VR control that sends it, a pad glyph through `[Input]` to the control that presses it, and the icon gets that control's glyph, the Quest's letters being the game's. The label moves by what the icon narrowed or widened, which gives the game's own pad spacing. Left alone: a key nothing sends (Enter, X and Z in a container), a pad button only a grip presses (RB), and a glyph that already draws the right button (the Pip-Boy header's trigger pills). What was written is remembered per hint, so a glyph isn't mapped twice; when the game redraws a hint, the new text differs and is mapped again.

Hints are found by a walk over each menu's display list for objects with an `IconHolderInstance`, keeping the names from the root to the object holding them (resolved with `getChildByName`, so no `GFx::Value` is kept between tasks). A menu of up to 100 objects (`ButtonBarMenu`, 11 to 16; the Pip-Boy, 53) is walked every frame, since its bar fills in a moment after it opens; a bigger one (`ContainerMenu` 417 to 445, `MainMenu` 880, `PauseMenu` 834) as it opens and then every 5 s, one a frame.

Measured on the fake headset (`hints2.sh` in the scratchpad, Codsworth's inventory from the console, then the Pip-Boy): the container's bar shows X TAKE ALL and B EXIT, with Enter, X and Z keeping their keys (`bp2`; off, `bp3`, shows R and TAB). The Pip-Boy's bar shows A STIMPAK, X RADAWAY, Y PERK CHART (`bp9`; off `bp10`). Both swaps land in the frame the bar fills, before the panel logs the menu (`bp11`). Cost on the UI thread: a big menu's walk 1.1 to 1.6 ms once every 5 s, other frames under 0.1 ms. The game redrew the Pip-Boy bar once 50 ms after opening and it was mapped again, so a frame of the old keys may show then. What was written is kept as the field read back after writing, and a hint is skipped only while it reads exactly that (`bp12`: one mapping per game redraw). It runs only with a headset. Workshop mode (`tools/t/ws.sh`, `bw3`): with its first-time tutorial up, the mouse mode is on and ESC EXIT shows the menu glyph; with it closed, the pad is back and EXIT is the View button, which no VR control presses by default, so it stays. The tutorial's own text has pad glyphs inline (the d-pad, A), which aren't hints and are left. No RB glyph showed in any bar measured (container, Pip-Boy, pause, the HUD's quick loot, workshop), so a grip icon, which the font hasn't got, waits until one turns up. Untested: the HUD with a changed `[Input]` map, barter and dialogue, the headset.

**The map's place marker** (the user's F10, 2026-11-07: "The map screen for the pip-boy still says Mouse1) not (LT)"). The Pip-Boy's map names the left mouse button, `Mouse1)`, which no `[Laser]` key was. It's the laser's click, so it now gets the trigger on `[Laser] iHand`'s hand: RT with the default right hand, LT with `iHand=0` (`KeyOfLabel`, `ControlOfKey`, tested). The user asked for LT, but the click is the right trigger in their INI (`iHand=1`, `Panel.cpp`: "the trigger on that hand clicks it"), so RT is what's true for them. `pmap3` (`shots/work/pmap.sh`: the Pip-Boy opened with right B, the laser on the MAP tab at `RA2.8,34.4`, a click): "Mouse1) to glyph N"; the bar reads RT PLACE MARKER, X LOCAL MAP, Y PERK CHART.

**The Pip-Boy's Y and its Favorite hint (`[Input] bPipboyYIsPadY`, `[Prompts] bFavouriteStickClick`, both 1, 2026-11-18).** The user's
play test of 2026-11-17: the Pip-Boy's STAT page shows Y for the perk chart, but the Quest's Y (the left hand's upper button) is
`sLeftB=Pause`, which shut the Pip-Boy for the pause menu; and its inventory's Favorite hint said RB, where the quick menu's stick
click ([Quick] bFavouriteWheel) is what favourites.

- `bPipboyYIsPadY`: while PipboyMenu is open (`menus::IsOpen`), the left hand's upper button goes to the game as the pad's Y, not its
  mapping, and isn't taken as an action. Logged as it starts and stops.
- `bFavouriteStickClick`: in PipboyMenu, with `[Quick] bEnabled` and `bFavouriteWheel`, a hint whose glyph is the pad's RB (one
  character, `prompts::FavouriteGlyph`) shows the stick click of `[Quick] sOpen`'s hand: M for the right, H for the left. Tests in
  `PromptsTests`.

| Run | Steps | What happened | |
|---|---|---|---|
| `pyp1` / `pyp0` | The Pip-Boy open at 8 s on STAT, the left Y at 12 s | LevelUpMenu (the perk chart) over the Pip-Boy / PauseMenu | measured |
| `pyf1` | The Pip-Boy's inventory, bFavouriteStickClick 1, before the fix below | RB still shown | measured |
| `pyg1` / `pyg0` | The same after it | "'L' to glyph M": the stick click by FAV / RB | measured |

The hints are ButtonBarMenu's, not PipboyMenu's, so `FixMenu` asks whether PipboyMenu is open (`menus::IsOpen`), not whose movie it
is (`pyf1` showed RB until it did).

**Marks by the controllers in your hands (`[Prompts] sController`, `sMarks`, 2026-11-19).** The user: "vive controllers or steam
frame controllers will want different button glyphs, so probably best to do it in a generic way". What each VR control's hint shows
is now a table, a mark per control (`PromptsLogic.h` `Marks`): a glyph of the game's controller font, or a word in the hint's own
font, `$MAIN_Font` as the mouse mode's keys ("R)"), shown as "R GRIP)". The table is the controllers' kind's (`DefaultMarks`), with
`sMarks` ("RightGrip=GRAB, LeftA=Y, RightB=None") over it.

- Kinds: Touch (A and B right, X and Y left; Quest, Rift, Cosmos, Focus, Reverb G2, and any name not known, so the Steam Frame's
  controllers until their name is), Index (A and B on each hand), Vive (wands: R MENU), R PAD), no A), WindowsMR (R MENU), the
  stick glyphs, no A). Every kind: the triggers' glyphs, and the grips as R GRIP) and L GRIP), where before a grip's hint was left
  as the game drew it (the pad's RB for the bash).
- `sController=auto` takes the kind from the runtime: OpenVR's `Prop_ControllerType_String` of the right hand's controller (read
  when its device changes, logged "openvr: the controllers are ..."), OpenXR's bound interaction profile for the right hand, read on
  `XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED` (`xrGetCurrentInteractionProfile`, `xrPathToString`, both optional). OpenXR also
  suggests bindings for `htc/vive_controller` now, as OpenVR's legacy input has the wands: the menu button B, the pad the stick.
- The Power Armor exit tutorial's glyph swap and bFavouriteStickClick go through the same marks; a word can't go into the
  tutorial's running text, so a word mark leaves that glyph.
- Not done: FallUI's container bar (its ContainerMenu) has no hint the walk finds ("hints found in" never names it, `pmt1` to
  `pmt4`), so its glyphs stay the game's whatever the controllers. The Steam Frame's runtime name isn't known here.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `pmt1` to `pmt3` | `sController` Touch, Index, Vive | the HUD's quick container bar at the test cell's locker | "marks are Touch's / Index's / Vive's"; Index: its X hint (the left A) "C to glyph A"; Touch and Vive leave it (Vive's left A is no button) | measured (the log) |
| `pmt4`, `pmt7` | Touch, `sMarks=LeftA=GRAB` | the same | "C to 'GRAB)', its label moved 26.9" | measured (the log) |
| `pmt5`, `pmt8`, `pmt9` | Touch; `RightA=GRAB`; `RightA=Y` | the locked locker's visible (A) UNLOCK | (A) UNLOCK; GRAB) UNLOCK, the label moved right 27; (Y) UNLOCK | measured |

### Floating quest markers (`Markers.cpp`, `MarkersLogic.h`, `[UI] bMarkersOnOverlay`)

The user: "The quest marker is visible but isn't in the world as it is in F4VR/base F4." The game places each marker over its target by projecting it through a copy of the world camera that the HUD keeps. `HUDMenuUtils::WorldPtToScreenPt3` (CommonLibF4 2222464, 0x140a37c90) takes a lock and calls `NiCamera::WorldPtToScreenPt3` (2270344, 0x1416d2440) on a matrix and port at 0x143279f80 and 0x143279fd8. Only 0x140a37b20 writes those, copying `worldToCam` (+0x120) and `port` (+0x184) of the camera it's given. Its one caller is 0x140c33365 in the main render function 0x140c33250 (re/text.asm `call 0x140a37b20`, the only reference Ghidra finds), handing it `Main::WorldRootCamera` (0x1432dd338 + 0x140, the same as CommonLibF4's 2228956). The projection's one caller, 0x1409cc840, from the markers' update 0x1409c82c0, maps x and y from 0 to 1 over the movie's visible frame (from the movie's vtable +0x90). Below a 2:1 screen it doesn't touch x (constants 2.0 and 0.5625 read from the exe; the screen it reads was 1304x736). Between renders the camera holds both eyes' whole view (`bCullWholeView`), while the overlay shows the HUD at `fHudScale` of the eye's width, so markers came out squeezed towards the middle.

The hook gives 0x140a37b20 a copy of the camera with the overlay's frustum. `OverlayFrustum` takes the tangents an overlay point covers in each eye, from `fHudScale`, `fHudOffsetX` and `Y`, the eye's size and the window's shape, averaged over the eyes. `Refrustum` remixes the camera's rows 0 and 1 with row 3: Gamebryo builds row 0 as (2 right - (r + l) forward) / (r - l), so no axes are needed. That holds only if the matrix was built from the frustum the camera holds, so the hook checks first that the right, up and forward rows it recovers are unit length and square. Run `qm1` logged 1.0000 and 0.0000 for all six, and the port is (0 1 1 0). If the check fails it warns and leaves the game's copy. The test (`tests/MarkersTests.cpp`) projects directions through the remixed matrix, draws them as Stereo.cpp's overlay does, and lands on the eye's own pixel within half a pixel.

Measured on the fake headset (`qm.sh` in the scratchpad: Codsworth, the Out of Time target, set 21 m ahead and a little right with `tai`, the head turned 20 degrees at 12 s). The marker's centre against his thruster in the left eye, 800 px wide:

| Run | Head | Marker |
|---|---|---|
| `qm3`, on | straight | 4.5 px right of him, 20 above |
| `qm3`, on | 20 degrees right | 5.2 px right, 20 above |
| `qm4`, off | 20 degrees right | 82 px right, over a mailbox (right eye 71) |

In `qm4`'s straight-ahead still, Codsworth hadn't arrived yet, so that still isn't compared. The markers are on the overlay, so they're at its depth, `fHudDepth`, not the target's. Between the eyes the marker sits 10.7 px apart against Codsworth, where 2 m against 21 m gives about 9. A target outside the overlay, beyond about 33 degrees with the defaults, has no floating marker (`qm5`, the head 60 degrees round), though the eye sees to about 53. Both would need the markers drawn per eye: cut from the layer like the hand pieces and placed at their targets' depth. That's the follow-up if the user wants it. Untested: the headset, a marker while the head is turning (the marker is placed from the game's camera a frame or two before the eyes), `PowerArmorHUDMenu`.

**Markers in the world: the plan** (built 2026-11-07, see the next section). The user, 2026-11-07, asked how F4VR and NVVR do it. F4VR draws a 3D marker mesh where a trace from the view meets the world, turned to the camera (`bPlaceQuestMarkerAtWorldTrace:VR`, `bQuestMarkerFacesCamera:VR` in Fallout4VR.exe's strings); the mesh is Bethesda's and isn't used or shipped. NVVR, the user's own code, draws a billboard in each eye towards each target: at most 25 m away however far the target is, 2 degrees across, 90 units above it, drawn through walls, with the target's name while it's within 10 degrees of where you look (`QuestMarkersLogic.h`: `DoorToMark`, `TargetHere`, `HeadLocal`, `GazeDegrees`, `LabelFor`, `LabelText`, `Billboard`). For NGVR:

1. Read each marker's world point where the markers' update 0x1409c82c0 projects it: the call at 0x1409c87da to 0x1409cc840 has the marker's entry in rsi, with the point at +4, the distance squared at +0x1c and the type at +0x24. That's from the disassembly alone; it needs a second source before it ships.
2. Hide the game's floating markers on the overlay (`FloatingQuestMarkerBase`) while the world ones are on, behind a setting.
3. Draw the billboards per eye, in the HUD's colour, at the target's direction and depth, the way the laser sight is drawn into each eye.
4. Optionally the label within 10 degrees of the gaze.

`QuestMarkersLogic.h` ports with its tests into a tested logic header. Nothing of the game's mesh or textures is needed.

### Quest markers in the world (`QuestMarkers.cpp`, `QuestMarkersLogic.h`, `[QuestMarkers]`, on)

The user, 2026-11-07: "Proceed with the quest markers in the world plan." Each eye draws a marker along the line from the head to each marker's point, NVVR's way (`Billboard`, ported from the user's own `QuestMarkersLogic.h`): never further off than `fMaxMetres` (25) however far the target is, `fDegrees` (2) across at any distance, upright and facing the head, its point on the line, so it hangs over the target. It's drawn after the overlay, the hand pieces and the sight, so it shows through walls as the HUD's do. The picture is a hollow triangle pointing down, made in code at load with its mips (`Chevron`, tested), white, tinted with the HUD's colour from `iHUDColorR`, `G` and `B:Interface`.

The points are the game's. Its HUD markers' update (Address Library 2220476, 0x1409c82c0) hands each floating marker to 0x1409cc840 (2220506) at +0x51a, which projects it and says whether it's on show. The hook checks those call bytes first. The argument is a `HUDMarkerData`: the point at +0x04, the distance squared at +0x1c, the type at +0x24, both from CommonLibF4's `HUDMarkerData.h` and from what 0x1409cc840 reads (`[rcx+0x24]`, `sqrtss [rcx+0x1c]`, `rcx+0x4` to `WorldPtToScreenPt3`). The game has already chosen the door on the way for a target elsewhere. `sTypes` (1, 2, 3: quest, quest door, the player's own) picks which are drawn, and for those the hook returns false, so the HUD's flat one isn't placed (`bHideHudMarkers`). The update hands over a fresh `HUDMarkerData` each time, so markers are kept by their target's handle and type, and dropped half a second after the last one.

Measured on the fake headset (`shots/work/qmw.sh`: Sanctuary, Codsworth, the Out of Time target, 13.9 m off, the head turned 20 degrees at 12 s):

| Run | Settings | Result |
|---|---|---|
| `qmw0` | `bEnabled=0` | the HUD's small marker just above and right of his head, at the overlay's depth |
| `qmw2` | `bHideHudMarkers=0` | both: the triangle and the HUD's marker |
| `qmw1` | defaults, the triangle's middle on the point | the triangle only, on his chest; one drawn per frame's copy, five at once (keyed by the copy then) |
| `qmw3` | defaults | one triangle, its point on the top of his head, in both eyes, and still on him with the head turned |

Not done: the label (NVVR shows the name and distance within 10 degrees of the gaze; NGVR has no font of its own outside the menu yet), power armor's HUD, and a quest target beyond the game's own distance for floating ones: the hooked call is what drops those, so NGVR gets them and draws them, which isn't seen yet. Untested: the headset, the door case, `fMaxMetres` with a far target.

### No aim (`AimBlock.cpp`, `AimBlockLogic.h`, `[Input] bBlockAim`, on)

The user, 2026-11-07: "we don't want aim mode at all: there'll definitely be scoping, but obviously we don't want to raise the gun, so hard block that". The left trigger reaches the game as the pad's LT, which is `SecondaryAttack`: with a gun out the game raises it to its sights and narrows the view, and the narrower view also narrowed the cull for a moment, which the user saw. FO4VR has no aim button: its sights and scopes come from looking down the gun (`bDoVrIronSightsCheck:VRInput`, `fHmdToWeaponAngleEnterIronSightsConeDegrees`, `fHmdToWeaponAngleEnterScopeConeDegrees` in Fallout4VR.exe's strings).

AttackBlockHandler's `OnButtonEvent`, slot 8 of its vtable at 0x142571c50, drops `SecondaryAttack` while a gun (weapon type 9, the instance's type when it has one) is drawn. The vtable is from the address library (ID 1001789) and, separately, from the complete object locator before it, which names `.?AUAttackBlockHandler@@` at 0x14300c640 (RTTI ID 4849136). Whole presses only: once a press is dropped, so is everything to its release, and a fresh press starts again (`aimblock::Swallow`). Fists and melee weapons still block. A real pad's LT and the right mouse button are dropped too, since it's the event, not the button.

Fake headset, a 10mm drawn with left A, the left trigger held twice for 3 s, the player's gun state (`ActorState::gunState`) logged half a second into each hold:

| Run | bBlockAim | Gun state |
|---|---|---|
| `noaim1` | 0 | 6, 6 (sighted) |
| `noaim2` | 1 | 0, 0 (drawn) |

Not tried: fists or a melee weapon blocking with it, the headset, and whether the cull still narrows (inferred not: the view's width never changes). Scopes later want FO4VR's way, and the cull will need to follow a scope's view when it narrows.

### See-Through Scopes (not NGVR's; in the user's game since 2026-11-08)

The user: "See-Through Scopes is downloaded to ~/Downloads. Install it and see if it Just Works. If not, investigate what would need to be done to get it working." Version 2.7.1 (Nexus 9476), no DLL. Installed as its fomod's ADD with both DLCs merged: `3dscopes.esp` from `02 - GOTY ESP`, and `3dscopes - Main.BA2` and `3dscopes - Textures.BA2` from `05 - Prepacked`, into Data, and `*3dscopes.esp` at the end of Plugins.txt (full index 0A). The list before it is `shots/work/Plugins.before-sts.txt`. Taking it out is those three files and that line. Nothing of it is in the repo.

**It doesn't just work**, for two reasons:

1. *The see-through parts only show while the gun's own graph thinks the player is aiming.* Each STS scope's first-person model (`Scopes\...\*_1.nif`) has two branches under `P-Scope`. `ScopeNormal` holds the opaque glass. `ScopeAiming` holds `ScopeViewParts`: the see-through lens (`HuntingScopeGlass:1` on the Hunting Rifle), `ScopeFade:0` (`Scopes\ScopeRadiusCircle.dds`), `Glass:0`, and `ReticleNode` with `Reticle:0` and `Dot:0`. An `NiControllerManager` in the model switches them with the Gamebryo sequences `scopeInit`, `scopeStartAiming`, `scopeAiming`, `scopeRechamber` and `scopeFire`. The weapon's FX graph plays those, from `sightedStateEnter` and `sightedStateExit`. For the Hunting Rifle, STS's `HuntingRifleDummyParent.nif` points its `BSBehaviorGraphExtraData` at `UniqueBehaviors\RevolverFX\RevolverFX.hkx`, STS's copy with a `ScopeState` machine. `[Input] bBlockAim` keeps the game out of its sighted state, so the lens stays glass (`sts1`, `sts6`).
2. *Its magnification is the flat game's sighted view narrowing.* Its scope mods set the weapon's `kFOVMult` (property 49: 2.5, 4 or 8 for the short, mid and long scopes) and `kCameraOffsetX/Y/Z` (70 to 72). They don't set `kHasScope` (48) or `kZoomData` (67), as the game's own scopes do. Two sources: CommonLibF4's `BGSMod::Property` names the numbers, and the game's reflex sights carry 1.25 and 1.5 in 49. The eyes' projection comes from the headset, so no narrowing reaches them.

**The lens can be switched on without aiming, but it shows nothing useful.** `player.cf "Actor.PlaySubGraphAnimation" "sightedStateEnter"` sends the event to the gun's graph only. STS's own script uses the same Papyrus call. The result: `ScopeNormal` culled, `ScopeAiming` shown, gun state still 0, and the gun not raised (`sts2` to `sts5`, `sts7`). No blur shows in those stills; STS's blur and sway are behind its own settings, which weren't read. From a real eye, though, the lens is useless. With the eye 9 cm behind the eyepiece and about 1 cm above its axis, the tube is black apart from a crescent of unmagnified ground at the bottom (`sts5`, `shots/dumps/sts5/lens-off-on.png` against `sts6`). With the eye on the axis, it's all black (`sts7`, `lens-on-axis.png`). Which shape is black isn't identified: the `ScopeFade` disc, `Glass:0` or the lens's material. The crescent showing off the axis and not on it is odd for a vignette with a hole in its middle. Inferred: STS's view parts are made for the flat camera, which the camera offset puts at the eyepiece, with a view narrowed 4 times.

The Hunting Rifle's eyepiece in NGVR's hold, measured from the two eyes' disparity in `sts2`, is 16 cm ahead of the right controller and 1.7 cm above it. The drawn hand rises above that line. So the eye has to be between the eyepiece and the hand, with the hand under the chin: `sts5` has it 7 cm behind the eye.

STS also replaces the first-person `GunBehavior.hkx`, `RootBehavior.hkx` and `PowerArmorFirstRoot.hkx`, and the Syringer, Alien Blaster and Prototype Gauss meshes. NGVR's reload on the 10mm is unchanged with it. `grs1` against `grc1`: the game's reload stopped at site 2, a sound played, and the eject took 10 rounds and left 1 chambered. Not run with it: breech learning (`bLearnBreeches`, which reads the game's reload), and the Syringer's ammo-model reload, whose mesh STS replaces. The peer session found its range batch and magpose's cache unchanged.

**What would get it working**, cheapest first. Each goes behind INI settings, off by default.

1. *The lens.* Send `sightedStateEnter` and `sightedStateExit` to the gun's graph when the eye is behind the scope, as FO4VR does with `fHmdToWeaponAngleEnterScopeConeDegrees`. That's what `PlaySubGraphAnimation` does; the other way is the sequences directly, through `NiControllerManager::GetSequenceByName` and `NiControllerSequence::Activate` (both in CommonLibF4). Alone, it gives the black tube above.
2. *The picture.* Render the world a third time from the scope, narrowed by its `kFOVMult`, into a small texture drawn on the lens (`...Glass:1` or the `ScopeFade` disc), as FO4VR's scopes do. `HookedRenderPreUI` already renders the world twice with the camera moved. This is a third pass with its own camera, frustum, cull and target, at the GPU cost of a third, small render. A cheaper picture: crop the eye's own image round the scope's line and enlarge it onto the lens. It would be blurry: enlarged 4 times, about 5 pixels a degree on the Quest 2.
3. *STS's own effects.* Its script registers its hold-breath, sway idle and blur on the player's own graph's `sightedStateEnter`, so step 1 should leave them off. Inferred, not checked on the Papyrus side. In VR the hand is the sway.

Fake headset, the Hunting Rifle with `mod_HuntingRifle_Scope_CombatScopeMid` (`3dscopes.esp|000802`, 4x) fitted by `cf`, head level, the event at 22 s and the still at 26 s (`shots/work/sts.sh`):

| Run | Right controller (`RA`: right, up, back from the head, m) | Event | Seen |
|---|---|---|---|
| `sts1` | .035, -.06, -.22 | none | `ScopeNormal` shown, `ScopeAiming` culled; the tube's underside close above the eye |
| `sts2` | .010, -.125, -.12 | yes | `ScopeAiming` shown, gun state 0; the eyepiece 28 cm out and 11 cm below the eye |
| `sts3` | .030, -.075, -.12 | yes | the back of the right hand fills the view |
| `sts4` | .034, -.017, -.06 | yes | the eye inside the hand |
| `sts5` | .034, -.017, .07 | yes | a black tube, a crescent of ground at its bottom |
| `sts6` | .034, -.017, .07 | none | opaque, reflective glass |
| `sts7` | .031, -.007, .07 | yes | on the axis: all black |

### A scope of NGVR's own (`Scope.cpp`, `ScopeLogic.h`, `[Scope]`, off in the repo, on in the user's INI since 2026-11-09)

The user, 2026-11-09: "proceed with your STS plan. That said, if it would be easier to build something from the ground up, investigate and do that." From the ground up is the choice. See-Through Scopes' lens shows only while the gun's graph is in its sighted state, and from a real eye it's black (above). The magnified picture has to be NGVR's own render either way. So NGVR draws the picture onto the eyepiece itself, for the game's own scopes and for STS's alike, using nothing of STS's.

The plan, one step at a time, each proven before the next:

1. Which gun has a scope, its magnification, and where its eyepiece is on the gun. Done (`scp1`, `scp2`).
2. The picture: a third, narrow render from the eyepiece into a texture, dumped and timed. Done (`scp2` to `scp7`).
3. That texture drawn onto the eyepiece's disc in each eye, through a round mask, with a drawn reticle. No image asset can go in the repo, and nothing of STS's. Done (`scp8`, `scp9`).
4. Shown only when an eye is behind the eyepiece, in NGVR's own terms, not the gun's sighted state. Done (`sca1`, `sca2`), as a real scope's optics.

Every behaviour is behind `[Scope]` settings, off in the repo. `bRender` and `bDraw` are on in the user's INI since 2026-11-09 for their look in the headset, not yet tried there.

**Step 1: the scope, logged** (`bLog`). Once a model, Scope.cpp logs the shapes under `sScopeNode` (`P-Scope`) as boxes on the gun's frame, culled or not, those named with a part of `sLensShapes` marked, and the magnification from the instance and each mod. The Hunting Rifle (`fallout4.esm|04f46a`), `scp1` and `scp2`:

| Scope | Instance | Field-of-view multiplier | Lens shapes | The eyepiece on the gun | Radius |
|---|---|---|---|---|---|
| The game's Medium Scope (`000AF2AD`) | `kHasScope`, zoom data `000AF2AA`, overlay 3 | 6.0 | none | the back of its points (0.00 2.05 6.49) | 1.05 |
| STS's 4x (`3dscopes.esp|000802`) | no `kHasScope`; the game makes it a zoom data of its own, id 0 | 4.0, from the mod's property 49 | `HuntingScopeGlass:0` (the tube's length), `HuntingScopeGlass:1` (0.2 thick), `Glass:0` (0.36 thick, further forward) | `HuntingScopeGlass:1` (0.00 7.35 6.50) | 0.91 |

The rule (`ScopeLogic.h`, `ChooseLens`): the rearmost lens shape thinner than 1 unit along the barrel; with none, the points within 0.5 units of the rearmost point, their middle, and 0.75 of their smaller half size. A box round every shape would put the game's scope's middle 0.2 units off the axis: `HuntingScope:1` has a turret out to x -2.00. Measured: the eyepiece Scope.cpp works out lands on the drawn lens in the left eye, at tangents (0.39, -0.32) against (0.40, -0.33) worked out from the camera (`scp2`).

**Step 2: the picture** (`bRender`, `fRenderScale`, `fFieldDegrees`, `fMinMagnification`). `RenderScope` in Stereo.cpp, first in the frame, before the left eye:

- The camera root is turned to look down the barrel, as Camera.cpp turns it for the head. It's moved so the world camera, which hangs off the root, lands on the eyepiece: the eyepiece's first-person place, plus the world camera less NGVR's first-person head.
- The frustum's tangent is `tan(fFieldDegrees / 2)` over the magnification: 0.0294 at 6x and 20 degrees. Why 20: the game's scope's eyepiece is 1.05 units across its radius, about 1.5 cm, and with the eye about 9 cm behind it that fills about 19 degrees (inferred from `sts5`'s distance).
- First person is culled, TAA is off, and the sun shadows are the left eye's from the last frame. The eye index is 2: the per-eye camera history, the stage timers and the pixel trace leave it alone, and it takes the right eye's light and precull answers.
- The renderer's own dynamic resolution draws it at `fRenderScale` a side, kept through its image-space. The finished picture is then the world target's top-left corner, copied by blit. CopyWorldTargetTo would run DLSS on it. The z-prepass list is cleared after.
- The camera root and frustum are put back for `ApplyEye(0)` to take as the head.
- `[Debug] fDumpEverySeconds` writes the picture as `flipNN-scope.bmp`. `[Debug] bTraceGpu` gives it a `scope` stage.

Three things it took (measured):

1. *First in the frame.* Between the eyes, the ratio read 0.30 after the scope's world, but the viewport was 1307x1307 and the targets held a full-size picture, so the copy was its top-left 30% (`scp4`, `scope-world-rt2.png`). First in the frame, the picture was there, 392x397 (`scp5`). Why the ratio isn't used between the eyes isn't known. `+0xFE4` read 1 and `+0xFE5` 0 before the pass.
2. *UpdateDynamicResolution skipped for it.* Render_PreUI calls it (ID 2277195, 0x141839ed0) at 0x1421f9f2f, with the camera's place and turn against the last call's. Every 30 calls the camera's moved, it steps the ratios by `+0xFC8` (0.029). The picture came out 392x397 and 432x426 by turns, and its texture was made again 200 times in `scp6`. A call-site hook skips it in the scope's render only. So `bRender` takes effect at the next start.
3. *The picture's size from the viewport the game used*, not the ratio's share. With the hook it's the share, 392x392 at 0.30, made once (`scp7`); the 397 was UpdateDynamicResolution's rounding. The texture still follows the viewport, in case another size comes out.

Proven where it's used: the left eye cropped round the scope's axis to the same tangents against the picture. At `fFieldDegrees=90` (`scp5`) the dead tree, the houses and the curb match at 6x and 4x. Only the near curb and grass shift, as they should from 10 cm right of and 11 cm below the eye. At the default 20 degrees (`scp6`), the eye has 46 pixels across where the picture has 392, and the content matches.

GPU, fake headset, 1307x1307 an eye, Sanctuary, 600-frame windows (measured):

| Run | Scope | Scope ms | World L | World R | Frame |
|---|---|---|---|---|---|
| `scp6`, before the gun | off | 0.00 | 2.40 to 2.45 | 1.27 to 1.36 | 4.08 to 4.25 |
| `scp6` | 6x and 4x, 392x397 and 432x426 by turns | 1.71 to 1.74 | 2.33 to 2.38 | 1.48 to 1.52 | 5.95 to 6.02 |
| `scp7`, before the gun | off | 0.00 | 2.42 to 2.50 | 1.32 to 1.43 | 4.15 to 4.37 |
| `scp7` | 6x and 4x, 392x392, the hook on | 1.65 to 1.73 | 2.33 to 2.35 | 1.51 to 1.56 | 5.94 to 6.04 |

The light and precull answers. The scope's render runs before the left eye and takes the right eye's (`bRightEyeLights` and `iPrecull=2` skip for eye index 1 and up), so it lights by the last frame's left eye, and the left eye runs precull's callbacks after it. Checked at the Vault 81 entry with the user's render settings, below: no light is lost in either eye. What the check found instead was the eyes' exposure, fixed by `bKeepEyeAdaptation`.

So the scope's render costs about 1.7 ms here, and the frame about 1.8 ms more. That's more than the 1 ms the `dyn` runs suggested: at this size the fixed cost of a world render is most of it. The right eye's world rises by about 0.2 ms with it; why isn't known. Ways to bring it down, untried: skip screen-space reflections, ambient occlusion and the volumetrics in its pass, or render it every other frame.

**Step 3: the picture on the eyepiece** (`bDraw`, `fReticleWidth`, `fReticleRed`, `fReticleGreen`, `fReticleBlue`, `fReticleAlpha`, `fRimShare`, `fRimDarkness`). Each eye keeps its camera as it drew: its place, its axes and its frustum. In CopyWorldTargetTo, after the eye's picture is copied and before the UI, `DrawScopeOnEye` lays the scope's picture over the eyepiece. That's a square of the eyepiece's radius round its middle, facing back along the barrel, put through the eye's camera (`ScopeLogic.h`, `DiscClip`). Its w is the depth, so the picture lands in perspective. The pixel shader (`Blit.cpp`, `PSScope`) cuts the square's inscribed circle with an antialiased edge. It darkens the outer `fRimShare` of it by up to `fRimDarkness`, and draws a duplex crosshair: `fReticleWidth` of the radius wide out to half the radius, three times that beyond. It's all drawn, with no image. It isn't drawn with the eye in front of the eyepiece's plane, or with a corner nearer the eye than 0.1 units.

| Run | What | Result | Measured or inferred |
|---|---|---|---|
| `scp8` | The left eye at 20 s, the game's 6x | The disc sits exactly in the eyepiece's bell, the crosshair on it | measured |
| `scp9` | The gun held so the right eye looks down the axis (`RA0,40,.031,-.093,-.056` at 22 s) | In the right eye the picture fills the eyepiece the right way up: the dead tree's trunk left, the blue house right, as in `flip01-scope` | measured |
| `scp9` | STS's 4x the same way | The same, smaller, its eyepiece being further forward | measured |
| `scp9` against `scp7` | GPU | `copy L` and `copy R` 0.06 ms with it and without | measured |

What wasn't like a real scope. The left eye, off the axis, saw the picture too. The picture was stuck to the disc, so how magnified it looked depended on how far the eye was from the eyepiece. And the crosshair moved with the disc, not with where the scope points. Step 4 fixes these. Nothing is tested against depth, so a hand between the eye and the eyepiece is drawn over.

**Step 4: as through a real scope** (`fEyeRelief`, `fExitPupil`, `fPupilEdge`; `fFieldDegrees` is now the field the eye sees). Each pixel of the disc reads the picture by the eye's ray through it, not by its place on the disc (`ScopeLogic.h`, `SampleDisc`, tested; `PSScope` is the same, line for line). The ray's tangents off the scope's axis, over the magnification, are what the scope's camera saw there. So the picture is at infinity, as a real scope's is: it's as magnified however far the eye is, and the crosshair, drawn in those tangents, stays on the scope's line. The field stop is the circle of `tan(fFieldDegrees / 2)`: inside the disc and beyond it, black. The rim's darkening and the crosshair go by it, not by the disc.

The ray, followed to the exit pupil's plane `fEyeRelief` behind the eyepiece, has to land within `fExitPupil` of the axis, and fades out across `fPupilEdge`. `fEyeRelief=0` puts the plane where the eyepiece's rim and the field stop meet for an eye on the axis: its radius over the field's tangent, 5.96 units for the game's 6x and 5.17 for STS's 4x. Off the axis at that distance, the whole picture dims at once. Further back or nearer, one side goes dark first. The same function, sampled on a 9 by 9 grid over the disc (`AnyLight`), decides whether to draw at all. With no light through, the gun's own eyepiece shows. A real exit pupil is about 0.2 units across its radius; the default 1 is a guess at what a head in a headset can hold, not tried in one.

The runs held the right eye on the axis with `RA0,40,.031,-.093,-.056`: about 6 units behind the game's eyepiece, at its relief, and 11.27 behind STS's, which is 5.3 units further forward on the gun. The magnification is measured where it's seen. For each pixel d from the scope's line in the right eye, the plain right eye's picture before the gun came up, at d/M, is the best match. M and a shift were fitted by correlation (`shots/work/fitscale.py`, gitignored: `fitscale.py PLAIN SCOPED LX LY RADIUS`).

| Run | Scope, eye | Pupil | What | Result | Measured or inferred |
|---|---|---|---|---|---|
| `sca1` | STS's 4x, 11.27 back, on the axis | 1000 | Magnification seen | 4.00 (r 0.59); step 3's drawing, `scp9`: 1.85 against 1.83 worked out | measured |
| `sca1` | The game's 6x, about 6 back | 1000 | Magnification seen | 6.00 (r 0.58); `scp9` 5.85, the same there as it's at the relief | measured |
| `sca1` | both | 1000 | The crosshair's middle | pixel (607, 630), where the logged scope line (607.8, 630.5) is | measured |
| `sca1` | both, the left eye, 4.4 units off | 1000 | Drawn? | no: its rays all miss the field stop. The gun's own eyepiece shows | measured |
| `sca2` | STS's 4x, on the axis | 1 | | the whole picture, the crosshair | measured |
| `sca2` | 0.97 units off | 1 | | drawn; the left side dimmer; the scope's line just off the disc, so no vertical line | measured |
| `sca2` | 1.97 units off | 1 | | drawn, black but for a dim band left of the middle: the pupil darkens the left and the field stop cuts the right | measured |
| `sca2` | the left eye throughout | 1 | | not drawn; the gun's red lens shows | measured |

**The Vault 81 check, and the eyes' exposure** (`bKeepEyeAdaptation`, on). `shots/work/scope-v81.sh NAME on|off`: scope.sh at the Vault 81 entry with the user's render settings: DLSS, borrowing, first-person history, `bRightEyeLights` and `fSharpen=1`. The right eye's on the 6x's axis from 22 s. Compared by `shots/work/eyediff.py` and by the top 40% of each eye, the cave's lit ceiling and walls, where the first person hardly reaches. In `v81s2` the gun didn't come back after STS's re-equip, so the whole-eye differences are mostly the first person.

With the scope on (`v81s1`) both eyes' world came out 6 to 10% brighter, the same share on the ceiling, a wall, the far room and the floor: 109.7 against 102.5 in the left eye's top at 24 s, fading to 105.6 by 44 s. That's the eye adaptation. The HDR effect's params (`FUN_14220a730`, entry 9 of `ImageSpaceEffectHDR`'s vtable at 0x1429158a8) blend the adapted luminance it reads toward the view's by `1 - (1 - speed k)^(dt k')`, the speed read from the image-space manager's +0x80. CommonLibF4 has that as `currentEOFData.baseData.hdrData.eyeAdaptSpeed`. The scope's image-space ran it with the vault door in view, darker than the eyes', and the eyes went on from there. `bKeepEyeAdaptation` sets the speed to 0 for the scope's image-space only, so it writes back what it read; the picture is then exposed as the eyes are.

| Run | Scope | Left eye's top, 20 to 44 s | Right eye's | Mean difference from `v81s0`, top | Frame, GPU ms | Scope ms | Measured or inferred |
|---|---|---|---|---|---|---|---|
| `v81s0` | off | 102.07 to 102.65 | 99.41 to 99.99 | | 5.08 to 5.09 | 0 | measured |
| `v81s2` | off again | 101.63 to 101.77 | 98.99 to 99.12 | 1.75 to 7.36 | | 0 | measured |
| `v81s1` | on, adapting | 103.97 to 109.71 | 101.30 to 106.97 | 2.05 to 7.20 | 6.03 | 0.78 | measured |
| `v81s3` | on, held | 102.06 to 102.64 | 99.43 to 100.01 | 0.55 to 1.21 | 5.98 | 0.75 | measured |

So with it held the eyes' world is as with the scope off, closer to `v81s0` than `v81s2` is. In both eyes the picture's in the eyepiece, the left eye shows the gun's own lens, and DLSS and borrowing leave the disc alone: it goes on after each eye's copy. The scope costs about 0.75 ms here against Sanctuary's 1.7, at the same 392x392. That the cave is cheaper to draw than the open town is likely why (inferred). In the headset, `fExitPupil`, `fPupilEdge` and `fEyeRelief` are the ones to tune.

**The body in the scope** (`bHideBody`, off in the repo, on in the user's INI since 2026-11-09). The user's play test saw the Vault suit's sleeve and the hand through the Institute rifle's scope. The scope's render culls the first-person tree, but the body is the player's third-person 3D (`Get3D(false)`), and its left arm reaches along the gun in front of the eyepiece. `bHideBody` culls it for the scope's render too and puts its flag back after. `shots/work/scopebody.sh NAME HIDE` (env `INPUT` moves the left hand): the Hunting Rifle's 6x, the left forearm put across the objective (hand at 0.25 right, 0.10 down, 0.9 forward). `sbody1` to `sbody5` didn't show it: `sbody1` and `sbody7` quit before their stills, `sbody3` never drew the gun, and in `sbody4` and `sbody5` the arm wasn't on the scope's line (the objective is about 0.65 m out).

| Run | bHideBody | The scope's picture at 24 s |
|---|---|---|
| `sbody6` | 0 | the body's Pip-Boy across its bottom third |
| `sbody8` | 1 | clear; the eyes still draw the arm |

*Play-test 33b, 2026-11-10: not reproduced.* The user, with `bHideBody=1` read: "Scope still shows body when aiming, especially through left eye". Their F10 (18:34:40, DebugRange, the Pipe Bolt-Action's 10x held at the chest) has dark navy scallops with light rims in the right eye's lens and no picture in the left (no light through, off the axis). `shots/work/scopeb.sh` (the user's INI, env `GUN`, `MOD`, `EXTRA`, `INPUT`) put the camera where their log had it, (-504 -263 118) looking (0.415 0.909 -0.052) against their (-494 -262 114) and (0.414 0.909 -0.056): `scb12` shows the wall and a mannequin, lit. With the arms on the gun (`scb5`) or the left hand at the muzzle (`sbu2`, `bHideBody=0`) the picture is clear. A trap: DebugRange's weather is random per load. `scb8`, overcast, drew the wall dark navy in the scope, and `scb9` with `[Stereo] bSunShadowsOnce=0` drew it lit, but `scb9` was sunny; sunny runs with the shared shadows (`scb10`, `scb12`) are lit. A `[Scope] bOwnSunShadows` built on that was taken out before committing. Pass `fw` (`EXTRA="fw 2B52A"`) when comparing pictures.

**What a third render costs: the renderer's own dynamic resolution** (`[Debug] fDynamicResTest`, `iDynamicResTestMode`, off). `BSGraphics::RenderTargetManager` keeps a width and a height ratio at +0xFB8 and +0xFBC. Two sources: CommonLibF4's `GetDynamicResolutionOffsets` for NG and AE, and `UpdateDynamicResolution` (ID 2277195, 0x141839ed0) writing 1.0 to both and setting +0xFE5 when either isn't 1. The game's code reads the two ratios in 56 places. The test sets them around the left eye's render and puts them back.

| Run | Eye size | Ratio a side | World L, GPU ms | Image L, ms | World R, ms | Picture |
|---|---|---|---|---|---|---|
| `dyn0` | 1307x1307 | off | 2.39 to 2.56 | 0.14 | 1.28 to 1.41 | normal |
| `dyn1` | 1307x1307 | 0.5, the world only | 2.38 to 2.48 | 0.13 | 1.24 to 1.30 | targets 2, 3 and 4 hold the whole view in their top-left quarter, last frame's picture round it; the finished eye full and right all the same |
| `dyn2` | `fRenderScale=1.6` | off | 4.00 to 4.04 | 0.43 | 3.72 to 3.75 | normal |
| `dyn3` | `fRenderScale=1.6` | 0.5, the world and its image-space | 1.58 to 1.62 | 0.18 | 3.74 to 3.76 | the finished picture in the top-left quarter, the rest stale |

Measured: the ratio is honoured, and it cuts the left eye's world from 4.0 to 1.6 ms at the larger size. Inferred from `dyn2` against `dyn3`: there the world's pixel work is about 3.2 ms, its fixed cost about 0.5 ms and the left eye's shadows about 0.3 ms. At 1307x1307 the pixel work is too small a share to show (`dyn1`). Why the finished eye came out whole in `dyn1`, with the ratio put back before image-space, isn't known.

**The first person left out by the game's switch (`[Scope] bHideFirstPersonBySwitch`, dev key, 1; `[Debug] fScopeCullWindowMs`;
2026-11-18).** Play-test item 76: at 23:38:34 on 2026-11-17 the hands and gun vanished and stayed gone, the log's "first person:
hidden" in camera state 0 with the recon-scoped 10mm's picture rendering every frame. The scope's render culled `firstPerson3D` (and
`bHideFirstPersonParts`' parts) by their flags, rendered, and put them back. The game's threads write the same flags word: one that read
it while NGVR had it culled and wrote it back after NGVR showed it latches it culled. That cause is inferred, not caught in the act.

- `Main::OnIdle` decides each frame whether the first person is drawn: not if `firstPerson3D` is AppCulled (`test [rax+0x108],1` at
  0x140c38eaa) among others, then 0x1421fa640 stores it at byte 0x142f97b40. The render's passes read that byte (MainAccum at
  0x1421f278a and others). With 1 the scope's render sets the byte to 0 and back, 1.11.240 only, and writes no node's flags.
- `fScopeCullWindowMs` (dev, 0 to 20) waits inside the scope's render with all it hides hidden, to make another thread's write land in
  the window more often.

| Run | What happened | |
|---|---|---|
| `ssw1` / `ssw0` | The recon-scoped 10mm at the eye in the test cell; 1 / 0 | The same pictures: the scope's picture with no gun or hands, the eyes with both. "left out of the scope's render by the game's own switch" / "the first person's 3 parts hidden" | measured |
| `rcw0` | 0, 95 s at the eye, `fScopeCullWindowMs=8` | "during the picture's render something showed 1 of the first person's 3 parts again" (31 s in) and the body (39 s): the game wrote those flags inside the window | measured |
| `rcw1` | 1, as `rcw0` | Only the body's line (the body is still culled by its flags); the first person's flags never written | measured |

Neither run latched the hands away in 95 s, so the fix is proven only in that it no longer writes the flags the game races on. The body
(the `[Body]` arms) is still culled by its flags in the scope's render; a latch there would hide the body's arms.

**No scope while the gun is hidden (`[Scope] bSkipHiddenGun`, dev key, 1, 2026-11-18).** The user's F10 of 2026-11-17 23:47:54: the
scope's picture drew over a pulled molotov where the scoped gun had been. The throwable hides the gun's node (Throw.cpp, as the
Pip-Boy does); the scope went on rendering and drawing its picture on the eyepiece. With 1, `hands::Update` hands `scope::Update` no
gun while the weapon node is AppCulled.

| Run | What happened | |
|---|---|---|
| `smo1` / `smo0` | The recon-scoped 10mm at the eye, then a molotov summoned at 11 s, `bTraceGpu`; 1 / 0 | Scope 0.00 ms in every GPU window after the summon / 0.28 to 0.31 ms in each, its renders logged every 600 | measured |

The stills at 15 s show no picture over the molotov either way at that pose: the log is the proof here, not the picture.

### The HUD on the hands (`HandHud.cpp`, `HandHudLogic.h`, `[HandHud]`)

**How FO4VR does it** (1.2.72, read from the decompile 2026-11-14; behaviour reference only). Each piece is a world-space menu with its own movie
from `Fallout4_VR - Shaders.ba2` (`world_primaryWand.swf`, `world_HMD_status.swf`, `world_HMD_info.swf`, `world_Compass.swf`, `world_Loot.swf`)
drawn onto its own mesh from `Fallout4_VR - Main.ba2` (`world_primaryWand.nif` and the rest; `HUDGlassFlat16x10.nif` when none). The movie binds
the flat HUD's widget classes by path. Each mesh is hung from a node the player's VR node builder (0x140ef2xxx to 0x140ef4xxx) makes, placed by
`[VRUI]` X, Y, Z, pitch and scale (the models' update, 0x140c8d280 and its siblings), with a setting-change callback on each:
- `world_primaryWand` (0x140c73a60), on `PrimaryUIAttachNode` (the gun hand): `tacticalHUD_mc.` HPMeter, RadsMeter, ActionPointMeter,
  FatigueWarning, AmmoCount, ExplosiveAmmoCount, HUDActiveEffectsWidget and CritMeter. `fPrimaryWandHUD*`, with a WinMR X; X flips sign with
  one flag, read as left-handed (inferred); `fLefthandedHUDAdditionalOffset`.
- `world_HMD_status` (0x140c73710), on `UprightHmdNode` (the head, level): the compass only. A seated variant swaps in.
- `world_HMD_info` (0x140c734d0), on `UprightHmdLagNode` (the head, lagging: `fHmdRotationLag*`): tutorial text, messages, quest and objective
  updates, the Vault Boys, XP, subtitles, crit meter, power armor battery warning, location, rads, stealth meter, VaultBoyCondition.
- `world_Compass` (0x140c71380): a second compass, `fPipboyCompass*` on the Pip-Boy; `bHideHMDCompassWhenPipboyVisible`. Its node isn't traced.
- `world_Loot`, `WSLootModel` (0x140c85560): on `PrimaryUIAttachNode`, a second node in another branch. The enemy bar: see the enemy bar row above.
What shows a piece and when it fades (`fMeleeDisabledAlpha`, `fMeleeLerpInOutTime`) isn't traced. NGVR cuts the flat HUD's own elements instead,
so UI mods such as FallUI keep working, and `sOn` puts each anywhere.

**Route 2, separate HUD pictures as FO4VR has them, on the user's own HUDMenu.swf** (the user chose it 2026-11-14; reads so far, nothing built):
- The flat HUDMenu constructor (0x14104e380) loads the movie with root `root1`, then news each component with its clip path, as FO4VR's pieces
  do: the health meter `HUDPlayerHealthMeter` (0x1409fc920) on `LeftMeters_mc.HPMeter_mc`, the
  compass (0x1409b9710), AP (0x1409aae40), ammo (0x1409b1aa0) and the rest. Each goes into `hudObjects` (+0xF0) and the +0x80 list.
  `AdvanceMovie` (vtable 4, 0x14104fe60) calls each component's slot 4; `ProcessMessage` (3) calls slot 2.
- The health meter takes its values from global value events (health, rads, wide subtitles) and holds nothing of the menu, so a second
  one should be fed too (read, not run). The vanilla movie asks its menu only for one button name (`BGSCodeObj.GetButtonFromUserEvent`).
- `HUDScreenModel` (0x1409aa890) makes an `Interface3D` renderer of that name, screen attached on HUDGlassFlat, post effect kHUDGlass.
  `bLogRenderers` (rnd1): it and FlatScreenModel are size class 1 with `customRenderTarget` -1 and take turns being enabled.
  `RenderPrepassesAndMenus` (0x140a3ce30) uses `customRenderTarget` when set, else 60, 63 or 64 by size class.
- `bTraceMenuDisplay` (rmd1, rmd2): HUDMenu's PreDisplay and PostDisplay run on the render thread and its movie's 22 to 67 draws come
  between them, into a 1304x736 RGBA8 texture that isn't one of the game's 101 targets. So the HUD alone can be copied at PostDisplay,
  before other menus draw into layer 18: a cheaper fix for other menus' pixels in a piece than a movie per piece. Not built.

Everything is in one layer, target 18, so pieces are rectangles cut from it. **Where they are comes from the movie**: `movie->GetVariable("root.X")`,
then `getBounds(root)`, on the UI thread four times a second (`F4SE AddUITask`). `[Debug] bDumpHudMovie=1` writes the movie's whole tree with bounds. The stage
is 1280 by 720 units on a 1280 by 720 window, mapped through `GetVisibleFrameRect` and `GetViewport` for others.

`CarryUiLayers` copies the layer for the next frame's eyes. The pieces' rectangles go from that copy to a texture of their own by
`CopySubresourceRegion`, and are cleared from the copy with `ClearView`, so the overlay takes one blit with holes rather than one for each part round them.
With a menu on the panel nothing is cut. Elements not found cut nothing, so an unknown UI mod's HUD stays whole on the overlay. In power armor
the HUD is `PowerArmorHUDMenu`, laid out differently, and stays whole on the overlay.

What the movie has, in stage units: `LeftMeters_mc`: `HPMeter_mc` (61 644 237 37), `RadsMeter_mc` (69 610 279 93), `LocationText_mc`.
`RightMeters_mc`: `ActionPointMeter_mc` (982 644 238 37), `AmmoCount_mc` (1167 560 52 84), `ExplosiveAmmoCount_mc`, `FlashLightWidget_mc`, `FatigueWarning_mc`,
`HUDActiveEffectsWidget_mc`, `PowerArmorLowBatteryWarning_mc`. `BottomCenterGroup_mc`: `CompassWidget_mc` (460 572 360 119), `CritMeter_mc`, `SubtitleText_mc`.
`CenterGroup_mc`: `HUDCrosshair_mc` (601 321 78 78), `RolloverWidget_mc` (731 346 325 74), `QuickContainerWidget_mc`, hit indicators. `TopCenterGroup_mc`:
`EnemyHealthMeter_mc`, `StealthMeter_mc`. `TopRightGroup_mc`: `VaultBoyCondition_mc`. `HUDNotificationsGroup_mc`: `QuestUpdates_mc`, `Messages_mc`, `TutorialText_mc`,
`XPMeter_mc`, `PromptMessageHolder_mc`. `FloatingQuestMarkerBase`: the markers over targets, placed through the overlay's frustum (`[UI] bMarkersOnOverlay`, below).

The bars fade at full, so `sAlwaysOn` sets `visible` and `alpha` on them at each reading. The game only fills HP's bar at the first change in health
(`MeterBar_mc.Percent` reads 0, against AP's 1), so `bFillHealthBar` sets it from the player's values while it reads 0. Mount values are NVVR's and untested here on real controllers.

**The loot list (`[HandHud.Loot]`, `sOn=target`, `sShownBy`, 2026-11-07).** The user: "The loot menu is a) cut off, and b) locked to the player's head. It should float next to the object". The quick container's list sits under the rollover's line: in stage units `QuickContainerWidget_mc` is (758 190 270 230), its five rows `ListItems_mc.ItemText0` to `4` from y 226 to 376 and its button bar at 388, and `RolloverWidget_mc` is (731 346 325 74) (`loot1`'s movie dump). The `Info` piece cut the rollover's box from the overlay for the right hand, so it took the list's lower rows and buttons with it: in the user's F10 the hand showed "Paintbrush" over TAKE and TRANSFER, and the overlay kept only the header and "Duct Tape".

Now `Loot` takes both widgets' box while the quick container shows (`sShownBy=CenterGroup_mc.QuickContainerWidget_mc`), and `Info` only while it doesn't (`!` first). A piece whose condition fails cuts nothing. Showing means `visible` and an `alpha` over 0.01; hidden, the widget reads `visible false alpha 0.00`. `sOn=target` hangs it beside where the hand's pick meets something (`hands::PickPoint`: the pick's own ray, `PickRay`, shared with the pick hook, cast 500 units), turned to face you and upright (`FacingFrom`), offset by `sMount` in that frame: 0.3 m right, 0.15 up, 0.3 towards you, 0.4 m wide. It stays where it came up, kept in the game's world and taken to the room each frame (`hands::TrackFromWorld`), until the pick lands more than `[HandHud] fTargetMoveMetres` (0.75) from there.

The point is cast on the layer the game's own pick goes on, read from the pick hook's argument (8 in Sanctuary; logged as "hands: the game's pick goes on layer"): the sight's layer 41, line of sight, went through the toolbox, so the piece was cut from the overlay and drawn nowhere (`loot6`). The cast runs in `hands::Update` before it sets `g_active`, so `PickRay` takes a flag for that caller. Measured on the fake headset, Sanctuary, a toolbox (`player.placeatme 670B1`), the head 35 degrees down, the right hand at `RA0,47` (`shots/work/loot.sh`; the pick goes along the gun's line, about 39 degrees below the controller's):

| Run | What happened |
|---|---|
| `loot8` | Hung from the box's lid, 1.42 m ahead and 0.47 m up in the room. Both eyes show the whole list beside the box: TOOLBOX, Duct Tape, Flip Lighter, Silver Fork, TAKE, TRANSFER; nothing of it on the overlay or the hand. Pointing away and back hung it again from the same spot |
| `loot10` | The head 0.3 m forward while it showed: the box and the list grew and moved down together, the list still just right of the box; no new anchor |

Untested: the headset, whether 0.4 m at that distance reads well, a body or a corpse's list, and a moving container.

The user's first look in the headset, 2026-11-07: "it should tilt to face the player's eyes, and be a little closer. I also saw the cut-off one flash up briefly before it moved." Now `FacingFrom` with `bTargetFacesEyes` (on) points the piece's z straight at the eyes, its x kept level, so it leans back like a lectern (tested). The mount is 0.25 right, 0.1 up and 0.5 towards you, and `fTargetNearestMetres` (0.5) keeps it from coming nearer the eyes than that when the container is close. The flash: the pieces' boxes were read every `fRefreshSeconds` (0.25 s), so for up to that long after the list came up, `Info` still cut the rollover's box and took the list's lower rows to the hand. Between readings a UI task now checks each `sShownBy` and reads at once when one changes ("hand HUD: a piece's sShownBy changed; reading now"). In `loot11` it fired twice as the list came up; the list leans back to the eyes, 2:1 as drawn against 2.8:1 upright in `loot8`.

**The workshop on the hands (`sMenu`, `sWithMenu`, `[HandHud.Workshop*]`, `sCoveringMenus`, 2026-11-08).** The user: "The workshop UI is all
messed up, it projects in front of the player but should be more like the f4VR one." FO4VR draws it on two wand meshes, `WS_InvWand.nif`
and `WS_PrimaryWand.nif`, which aren't on disk to copy from, so the parts are placed by name instead. Three changes.

First, the HUD's pieces cut whether or not the HUD showed there, and in workshop mode they cut its BUILD and CANCEL hints onto the left hand
with HP's bar. While a menu in `sCoveringMenus` (`WorkshopMenu`) is open, the HUD's own pieces cut nothing (run `wu1`).

Second, a piece names its movie with `sMenu` (default `HUDMenu`) and can need another menu open with `sWithMenu`. Each reading looks each
menu's movie up once, with its own stage-to-layer map. A piece cuts only while its menus are open. Between readings `ShownByChanged`
compares, for every piece, whether it would cut (its menus, `sShownBy`, and for HUD pieces the covering menu and power armor) with the
last reading, so opening the workshop moves the parts at once. `[Debug] sDumpMenus` logs any open menu's tree as `bDumpHudMovie` does.

Third, four pieces with defaults, not in the repo's `sPieces`. The workshop movie (1304 by 736 viewport, visible frame 0 −1 to 1280 721)
holds everything under `WorkshopBase_mc`; the hints are `ButtonBarMenu`'s `ButtonBarHolder_mc` (415 652 450 32 with four hints), a menu
other modes use too, hence `sWithMenu=WorkshopMenu`.

| Piece | Hand | Elements | Box in the layer, `wu7` |
|---|---|---|---|
| `WorkshopStats` | left | the eight `HappyBarBackground*_mc` and `Happiness*Base_mc` | 20 26 1255 38 |
| `WorkshopRow` | left | `DisplayPathBase_mc`, `RowBrackets_mc`, `SelectionBracket_mc`, `BuiltItemCountText_mc` | 41 520 1221 125 |
| `WorkshopItem` | right | `ItemNameBase_mc`, `RequirementsBase_mc`, `IconCardBase_mc`, `PerkPanel0_mc` | 638 132 603 401 |
| `WorkshopHints` | right | `ButtonBarHolder_mc` | follows the bar |

Units are 0.00025 m, half the HUD's, as the parts are wide: the row is 30 cm across. Overlapping pieces both show what they share. `wu6`
had `PerkPanel1_mc` (823 375 193 184) in `WorkshopItem`; it reaches the path, and "WOOD > PREFABS" showed on the right hand too. Without it
(`wu7`) that's gone, and the second perk panel stays in front when an item wants two perks. `RequirementsBase_mc` moves between y 164
and 229, so the item's box still meets the row's padding by 13 pixels, with nothing drawn there in `wu7`. With `[UI] sModelLayerMenus` the
row carries the models (`wu6`, left hand). Nothing of the workshop is left in front of the eyes in `wu6` or `wu7`.

Untested: every mount on a headset (the fake hands aim 40° up), whether 0.25 mm a unit reads, `DescriptionBase_mc` (413 60 454 68, hidden
in every dump, so it stays in front if it shows), and the two-perk layout.

**Pieces leave out each other's elements (`[HandHud] bLeaveOutOthers`, on, 2026-11-18).** The user's play test of 2026-11-17 (F10
00:04:07 to 00:04:51): "the build panel is repeated". With FallUI the item's box is (638 132 603 604) in the layer: its
`RequirementsBase_mc` reaches down to y 710 (257 by 546 though only the list's top is drawn), so the right hand showed the row's
brackets beside the row on the left. Each piece now keeps the box of each of its elements on show (visible, alpha over 0.01), and is
drawn as parts (`PartsLeftOut`, `HandHudLogic.h`): its box less the other pieces' element boxes, where a cell under both one of its own
and another's goes to the smaller (the row's 854 by 73 against the list's 257 by 546). One box when nothing's cut. Each part is a quad
at its share of the piece's corners. `sHideWith` pieces and overlay pieces cut nothing; an overlay piece is still cut by the others.

| Run | Setting | What | |
|---|---|---|---|
| `wrl4` | 0 | at the user's pose of F10 00:04:51 (the left and right hands from its log, at 21 s): a strip of the row (the chair icons) beside the right forearm under the item's panel, as the user's F10 | measured |
| `wrl3` | 1 | the same pose: the item's panel alone on the right forearm; "WorkshopItem ... drawn as 6 parts", "WorkshopRow ... drawn as 4 parts" | measured |
| `vci1` | 1 | VATS: the CRIT bar on the right hand only (see the CRIT entry) | measured |

**The crosshair (`[UI] bHideCrosshair`, 2026-11-06, the user: "Occasionally, the game's crosshair shows").** The `Crosshair` piece cut its rectangle from the
overlay, read four times a second, so a crosshair that moved or grew between readings, or came with a menu on the panel, showed: a small green dot, also in the
user's F10s. Now the game draws none: its own Display switch, a pref named plain `bCrosshairEnabled` with no section (`bCrosshairEnabled:Main` isn't found;
listing `INIPrefSettingCollection` at load found it, beside `fCrosshairAlphaPercent:Interface` in the INI collection), set off at load and kept out of
`Fallout4Prefs.ini`, which still says 1 after a run. Proof, the flat picture's centre: the dot in `cx1`, none in `cx7` with the switch and none in `cx3` with
the pref set by `sGameSettings`. With it off the brahmin corpse's loot list still shows, with its A and X hints (`cx6`). The bare activation prompt wasn't
in view in any run (`cx4`, `cx5`), as before, so that it shows is inferred.

**Power armor (`bPowerArmorAsNormal`, `bFusionCoreMeter`, both off in the repo, 2026-11-11).** The user: "Power armour: HUD should be the normal HUD but in the PA colours, with an additional fusion core meter and count." In power armor the game opens `PowerArmorHUDMenu`, which holds only a compass (custom renderer `PowerArmorRenderer`), and hides HUDMenu's HP, rads, AP, ammo and compass (visible false, alpha 0). Its own gauges never reach the headset. `bPowerArmorAsNormal` keeps the elements in `sPowerArmorShow` showing at each reading and hides the power armor movie's root, so the pieces cut to the hands as they do outside it. The game tints its own elements with the power armor colour there by itself (pah2: HP and the compass on the left hand, AP on the right, all amber). Rads are left out of the list, as outside power armor their meter shows only as rads come in.

`bFusionCoreMeter` adds a meter made with `CreateObject("ActionPointMeter")`, the HUD's own AP meter class. It goes into `RightMeters_mc` as `NGVRFusionCore_mc`, `sFusionCoreOffset` (-90,-46 stage units) from the AP meter. Its `MeterBar_mc.Percent` is `PowerArmorBattery` over its permanent value, 100 at full. Its `DisplayText_tf` reads `sFusionCoreLabel` and the cores carried. Cores are counted with the game's own test, `PowerArmor::IsPowerArmorBattery` (2219422; text.asm: an AMMO, MISC or ALCH with the battery keyword), so a mod's cores count too. The default core, `GetDefaultBatteryObject` (2194761; text.asm: a default object checked as an AMMO), logs as 00075FE4, which is one of the four AMMO forms `help "fusion core" 4` lists. A child added at run time isn't a member of its parent, so an element's path now falls back to `getChildByName` at each step (`Find`). The game doesn't tint an element it didn't make, and the AP meter has no colour transform or filter to copy, so the meter gets a `flash.geom.ColorTransform` of the Pip-Boy settings `fPAEffectColorR`, `G` and `B` (1.00 0.82 0.41). The `FusionCore` piece is in the default `sPieces`, on the right hand under AP (`sMount=0,0.08,0.095,-70,0,0`), and cuts nothing without the meter. `shots/work/pa.sh` puts the player in a frame (in by about 22 s after the load).

| Run | What | Result | Measured or inferred |
|---|---|---|---|
| pah3 | in the frame; `help "fusion core" 4` | PowerArmorBattery 100.0; AMMO 00075FE4, 000865EA, 00178D66 and 001BBFCA are all named Fusion Core | measured |
| pah4 | the meter; `additem 75FE4 3`; `damageav actionpoints 60` | made; 0 then 3 carried; 100 % then 97 %, as spending AP drains the core; drawn white; its box 920 to 1172 reached the ammo count's 1167 | measured |
| pah4 | `damageav powerarmorbattery 30` | "Item 'powerarmorbattery' not found": the console doesn't know the name | measured |
| pah5 | the AP meter's tint copied; offset -90 | the AP meter's colour transform is identity, with 0 filters: still white; box 892 to 1156, clear of the ammo count | measured |
| pah6, pah7 | tinted with fPAEffectColor | FC's bar (255,234,172) beside AP's and HP's (255,244,178) in the still | measured |

Not proven: a core running out and the next going in, with the bar refilling and the count dropping; the piece's place on a real hand; HP changing in power armor (pah2's 120 damage killed the level-1 player); a UI mod that renames `RightMeters_mc`, where the meter isn't made.

### The body (`Body.cpp`, `BodyLogic.h`, `BoneTree.cpp`, `[Body]`)

The third-person model (`player->Get3D(false)`) is your body. In first person the game culls it and stops running its animation graph, so its bones stay as last posed, and everything here poses them by hand. `body::Update` runs on the render thread after `hands::Update`, which it takes the head, gaze and hands from (`hands::LastTargets()`). 0.09 ms a frame on average, 0.26 at most, measured with `bDumpBody=1`.

Each frame, in the first-person camera state:

1. Un-cull the model. Hide the head parts (`bHideHead`) and the weapon in the third-person hand (`bHideWeapon`).
2. The heading follows the head's past a dead zone (`StepHeading`, `fYawDeadzoneDegrees`).
3. The size: `fScale`, or measured so the model's eyes (its `Camera` bone) are at your head (`ScaleToHead`), at every recentre and whenever the skeleton changes. The eyes and every rest local come from the first time each kind of skeleton (bone count and sex) is seen in first person, and are kept for the session: power armor rebuilds the skeleton, and the new one arrives mid-step with its `Camera` bone a metre and a half away on the exit's camera move, which made the body 7% too small. `EyesOf` falls back to the `Head` bone if the camera bone has wandered. Not covered: a save loaded while sneaking, seated or in power armor then left, where the first sighting isn't a standing pose. It lasts until the next game start, and `fScale` overrides it.
4. The neck goes under the head (`fEyeAheadUnits`, `fEyeAboveUnits`, turned as the gaze is). The root follows only once you've leaned past `fLeanUnits` (`FollowWithin`).
5. Legs. The rest locals are restored, COM drops by how far your head is below the model's eyes (`CrouchOf`), and each leg is laid to its foot with `SolveElbow`. The feet are planted and step when the place they'd stand has moved away (`StepFeet`). The idea follows FRIK's `Skeleton::walk`, written fresh. Foot height is `location.z`, so stairs and slopes wait for phase 6's ray casts.
6. Spine. The torso leans from the waist to reach the neck, half in SPINE1 and half in SPINE2 (`LeanFrom`, `fLeanMostDegrees`).
7. Head. A head you can see turns to the gaze (`bHeadFollowsGaze`).
8. Arms. `PoseArm` lays the third-person arms on the same hands as the first-person ones. Its hand is shrunk to 0.01 (`bHideHands`), since the first-person hand is there.

The first-person pass draws over the world, so where the two models overlap the first-person arm wins. `bFoldFirstPersonArm` shrinks the first-person collarbone and upper arm into the elbow, so that mesh ends there and the body's own upper arm shows.

**One forearm (`bFirstPersonArmFollows`, `hands::LayArmsOnBody`).** Each arm used to be solved from its own skeleton's shoulder. The first-person one hangs under the head, and the body's lags behind it (dead zone, lean), so the two elbows parted and two forearms showed when you looked down. The user saw it in the headset on 2026-11-06. Now, once the body's arms are posed, the first-person arm is laid again from the body's shoulder and elbow to the same hand, so what the hand holds doesn't move. Fake headset, `bDumpBody=1`, which logs it every 120 frames (`arm0` and `arm1` runs):

| Pose | Left elbows apart | Right elbows apart | After | Hands moved |
|---|---|---|---|---|
| Level, hands at rest | 4.3 units | 0.8 units | 0.0 | 0.0 |
| Head 55 degrees down, hands out and down | 15.4 units | 16.0 units | 0.0 | 0.0 |

In the eye's picture at that pose, with it off, a second dark sleeve lay over the body at the bottom right. With it on, there was only the hand. Not yet seen in the headset.

**Power armor's forearm (`[Hands] bHandParentFromSkeleton`, `[Body] bFirstPersonForearmKeepsLength`, dev keys, on).** On 2026-11-17 the user reported "a weird stretched texture where the forearm piece turns into the hands" in power armor.

- **The skeleton.** The power armor body's skeleton (`Actors\PowerArmor\CharacterAssets\skeleton.nif`) hangs `RArm_Hand` straight off `RArm_ForeArm1`, 26.96 units out. `ForeArm2` sits on `ForeArm1`, and `ForeArm3` is 10 units past it. They are side bones, and none of the 38 base-game power armor arm and frame meshes is weighted to them.
- **What went wrong.** `ArmOf` summed all three as the forearm, 36.96 units, and `PoseArm` put the hand against `ForeArm3`. The body's elbow was solved for a 37-unit forearm, which put it up by the shoulder. The first-person arm laid along it (`bFirstPersonArmFollows`) then ran 37 units from that elbow to the hand.
- **Why it smeared.** The first-person power armor meshes (`1stPersonPowerArmor.nif`'s `PAFrame:0`, `PA_T60_RArm_1st.nif`) are weighted to `ForeArm1` and `Hand` only. 64 vertices a side blend the two at the wrist, and they stretched over the 18.5 units past the forearm's own length. Out of armor nothing changes: there the hand hangs off `ForeArm3`, and the body's forearm is 18.45 units.
- **The first fix.** `ArmOf` now notes a hand on `ForeArm1` (`Arm::handOnFore1`, logged once), and `PoseArm` takes that bone as the forearm, 27 units, and as the hand's parent.
- **The second fix.** The power armor body's forearm is still longer than the first-person one, 27 units to 18.5. A first-person forearm laid along a longer one now keeps its length against it: its elbow slides down the body's forearm towards the hand by the ratio of the two skeletons' forearms (`ForearmLength`, passed to `LayArmsOnBody`). Out of armor the ratio is 1, so nothing moves, even with an arm held past its reach. 3888bf6 slid it by the drawn length instead, which an out-of-armor reach would have set off; 5d14130 fixed that.
- **FRIK.** FRIK treats the power armor arm the same way. In `solveArmToHandWorldTarget` with `_inPowerArmor`, the forearm's length is the hand's own translate, the `ForeArm2`/`ForeArm3` twist is skipped, and the hand is set against `ForeArm1`. Its power armor bone table puts the hand 26.96 units out with `ForeArm3` 10 units out.
- **The measure.** `bDumpBody`'s first-person arm line now ends with the forearm as drawn against its own length.

Fake headset, batch-596 to 599: `pam.sh`, the head 30 degrees down, the hands low in front, rolled 0 then ±90.

| Runs | Frame | Fixes | Forearm drawn (own 18.5) | The wrist in the still | |
|---|---|---|---|---|---|
| pfs1, pfs4, pfx0, pfb0, pfn0 | T-60 knight, random armor, bare | neither | 37.0 units | a long pale smear into the hand | measured |
| pfx1, pfb1, pfn1 | the same | the first | 27.0 units | armor plates; bare frame: a smooth band to the cuff | measured; the band being the 8.5 units of stretch is inferred |
| pfk2, pfb2, pfn2 | the same | both | 18.5 units | the same with plates; bare frame: the forearm's banded canister by the hand | measured |
| pfq2 | T-60 knight, hands 0.85 m out, past reach | both, by the ratio | 18.8 of the body's 27.4 | | measured |
| pfq1 | out of armor, hands 0.85 m out | both, by the ratio | the body's 25.7; the elbow not moved | | measured; the old test would have moved it 7.2 units, from its arithmetic |

Under plates the second fix can't be seen: pfb1 against pfb2 differs less than two runs of the same setting (pfs1 against pfs4). With the wrist rolled ±90 degrees the plates and rails cover the wrist in every still (pfn2, pfk2), so a pinch from the roll on those 64 vertices isn't ruled out. With the wrist rolled 90 degrees the body's elbows rise above the shoulder (FRIK arms' wrist turn), with or without the fixes. Not yet seen in the headset.

`fSelfieMetres` moves the view away from the body (`SelfieOf`) and shows the head, which is how every picture of the body here was taken. In other camera states the head parts and weapon are restored, and the model is culled again for the states that stay inside (`kIronSights`, `kFurniture`, `kMount`, `kBleedout`, `kDialogue`).

**Two hands on a gun in power armor (`[Hands] sPowerArmorTwoHandHide`, `LArm,RArm`, 2026-11-18).** The user's play test of 2026-11-17:
"Two-hand grip with the power armour causes the arm piece to interfere with the eyes. Hide the forearm pieces whilst twohand grip is
active." In the T-60 (`pam.sh`, the laser rifle, the hands from `paq1`), the left forearm's plate filled the view's lower left
(`pq0`). While both hands hold the gun in power armor, the shapes whose names hold a word of the list (any case) are culled, in the
first person (`PA_T60_LArm_1st`, `PA_T60_RArm_1st`, `T60_Larm_DECAL`) and in the third person's model that `[Body]` draws (`PA_T60_LArm`,
`PA_T60_RArm`): with the first person's alone the body's own plate stayed (`pq1`). Looked for ten times a second while hidden. What
was hidden is held by reference and shown again wherever it is then: found again by name, the body's stayed hidden after the player
left the armor two-handed, the pieces being the standing frame's by then (`pqd1`: the first person's shown again, the body's not;
`pqd2`: both). The first person also has the frame's own arm (`PAFrameArm01`) and the outfit's sleeves (`basesuit`), not hidden.

| Run | List | What | |
|---|---|---|---|
| `pq0`, `pqb0` | empty | the plate over the lower left third | measured |
| `pq1` | first person only | a plate still there: the body's | measured |
| `pqd1`, `pqh1`, `pqi4` | both; the laser rifle with its pistol grip (from each run's body dump) | clear | measured |
| `pqd2` | both, held by reference | out of the armor at 31 s, both trees' plates shown again ("the body's shown again") | measured |

**Open: a plate left with a stocked rifle.** With the laser rifle's Full Stock (pinned, `pqi1`) or a rolled stock (`pqf1`, `pqh2`,
`pqh3`), a plate stays at the lower left; with its pistol grip (`pqi4`, all else alike) none. Two things are there. A pale one near the eye is the body's frame, `PAFrame01`: it goes with the body off (`pqn1`) or that shape hidden
(`pqi2`, `pqk3`). Behind it a T-60 forearm plate with its round port stays with the body off and every shape of the first person's
tree hidden but the gun's (`pqn2`: hands, outfit, frame, both arms' plates); the scope's runs show it too (`pqg2`, `pqh2`). So the
first person draws an arm plate that isn't under `Get3D(true)` as walked (inferred), or one whose flag the game sets back each frame
(the hide's "found shown again" line never came). `[Debug] sFindShapes` (dev) then walked the whole scene from `WorldRoot Node` at the
stills: both models hang under `ObjectLODRoot` (with `bFirstPersonInWorld`), every shape named T60 or LArm anywhere is hidden but the
legs (`pqo1`), and nothing shown but the sky, land and the legs is within 40 units of the camera (`pqo2`, `@40`). So the plate is a
hidden shape drawn anyway (inferred): a draw list made before the hide, or a render that skips the culled flag. Not the gun's stock:
with the body's frame hidden too (`pqp1`, the forearm plate alone) the first person's `LaserRifleStock` culled by `[Debug] sCullNodes`
leaves it (`pqp2`); `pqj1` and `pqm1`, which culled the two stocks with the frame in front, couldn't tell. Out of the armor the same
gun, pose and spot put the bare left forearm, its sleeve, where the plate is (`pqp3`): the stocked hold brings the forearm up there.
Not traced further.

**FRIK's arms (`[Hands] bFrikArms`, `ArmLogic.h`, off by default, on in the user's installed INI).** Ported from FRIK's `Skeleton::solveArmToHandWorldTarget` at 0a2a61d, so the header says GPL-3.0-only. Two things change. The collarbone turns so the shoulder follows a hand held out: from half the arm's length away, up to `fArmShoulderReach` of the length by 1.35 lengths, less of it downwards. And the elbow's way comes from the wrist's turn and where the hand is against the body (behind it, across the chest, raised), instead of the fixed `fElbowOut`, `fElbowBack` and `fElbowDown`. The wrist's turn is smoothed by `fArmTwistRetention` a 90 Hz frame, the same at any rate. Laying the bones on those joints is still `PoseArm`'s. It runs where an arm is solved from its own shoulder: the body's arms in `Body.cpp`, and the first-person arm in `Hands.cpp` when it isn't folded. Each place keeps its own smoothing (`hands::ArmIk`), since `PoseArm` runs up to three times an arm a frame. The first-person arm still lies along the body's (`bFirstPersonArmFollows`). The collarbone starts from its rest each frame (`Arm::collarAtRest`), since nothing else puts the body's back. FRIK's distances of 10 to 60 units aren't scaled to the body, as in FRIK (`fArmZoneScale` if they need to be). Not ported: FRIK's forearm twist weights, its upper-arm twist bone and its own arm length setting (`fArmScale` does that here).

**The wrist-aware elbow (`[Hands] bWristAwareElbow`, on, `WristLogic.h`, tested in `WristTests.cpp`, 2026-11-07).** The user's F10: "The right arm contorts weirdly". The right hand held the 10mm up in front of the chest, canted left; the forearm came in level from the side and the hand bent straight up off it. Whichever way the elbow is solved, FRIK's or NGVR's, nothing looks at the wrist that leaves. `[Hands] bLogArms` logs each seen arm's wrist twice a second: the hand's length (its x) against the forearm's line, and its roll from the forearm's rest as `PoseArm` lays it. Both skeletons rest with the hand at 0 roll from the forearm (the log at the find), so a large roll in a pose is the elbow's doing. Now, once the elbow is solved and not given from elsewhere, it's turned round the line from the shoulder to the hand. That keeps both bones and the hand where they are and changes only the forearm's line and roll. The turn is the one that leaves the least bend past `fWristBendFreeDegrees` (35) and roll past `fWristRollFreeDegrees` (70), a degree of roll costing `fWristRollWeight` (0.5) of one of bend. `fWristStayWeight` (0.02 a degree squared) holds it near the solved elbow and near last frame's turn, searched every 5 degrees round, then every half degree near the best. The turn is smoothed by `fWristTurnRetention` (0.8 at 90 Hz). Runs on the fake headset at its own height with the user's arm settings (`bFrikArms`, `bHandDamping`, `bTwoHandAnimationGrip`, `bFrikPosture`; their `fHeightOffset=0.85` is for their real height and made the fake head 2.45 m tall in `wb3` to `wb5`), the head pitched down 35 degrees. Pose A is the F10's: `RA10,110,.06,-.15,-.35,-30`; `RA` now takes a sixth value, the controller's roll to the right. Pose B is `RA0,75,.15,-.15,-.4`.

| Run | Elbow turn | Pose A: wrist bend, roll, elbow from the shoulder (right, forward, up) | Pose B: bend, roll |
|---|---|---|---|
| `wb8` | off | 93, 131, (13.3 9.3 -7.7): the forearm level from the side, the hand bent up off it | 42, 61 |
| `wb7` | on | 38, -20, (1.0 2.7 -17.7): the forearm rising from below to the hand | 35, 48 |


Fake headset, a selfie, `bDumpBody=1`, runs `fa00` to `fa41`. The right elbow from the shoulder, in the body's right, forward and up, in units, read back from the drawn bones; the left was its mirror to 0.1 in every pose:

| Pose | NGVR's elbow | Bent | FRIK's elbow | Bent | Shoulder reached |
|---|---|---|---|---|---|
| Hands low in front | (7.4 2.7 -16.1) | 74 | (13.1 3.7 -11.8) | 80 | 1.5 |
| Across the chest | (-4.0 12.9 -11.8) | 84 | (2.9 17.3 4.0) | 89 | 1.2 |
| Overhead | (11.7 12.0 6.6) | 78 | (5.0 -2.8 17.0) | 86 | 1.8 |
| Reaching out, hand 50 units off | (1.6 17.8 2.3) | 1 | (3.3 21.9 4.4) | 10 | 5.4 |
| Low at the side | (1.3 -12.3 -13.0) | 114 | (11.7 -12.4 -5.6) | 114 | 0.1 |

In all ten the hand was 0.0 from its target and the first-person elbow 0.0 from the body's. `shots/t/frik-arms.png` has the pictures, NGVR left and FRIK right. Overhead, FRIK's elbows go up beside the head where NGVR's stuck out forward at shoulder height. Across the chest, FRIK lifts the elbows to shoulder height, its rule for hands in front of the chest. Low at the side, FRIK bows the elbows out where NGVR's hung back. Reaching out, NGVR's arm went straight and stretched; FRIK's shoulder came forward and the elbow kept its 10-degree floor. The fake controllers point where the pose says with no roll, which isn't how a wrist sits, and FRIK's elbow follows the wrist, so the headset is the real test. The cost isn't measured.

**FRIK's hand damping (`[Hands] bHandDamping`, `arm::Damp` in `ArmLogic.h`, off by default, on in the user's installed INI).** Ported from FRIK's `Skeleton::dampenHand`. Each frame the hands go `1 - fHandDampingRotation^(dt*90)` of the way to the controllers' turn, and the same with `fHandDampingTranslation` for their place: 0.6 each, FRIK's shipped values, kept for a 90 Hz frame at any rate. It takes out the shake of a hand held still, for a little lag on a quick move. It runs once a frame on the frame just read from the headset, in its tracking space, before `SetLatestFrame` (`hands::SteadyHands`, from `Stereo.cpp`). So everything that reads the hands has the same steadied ones: the drawn hands and gun, the shot's aim, the laser, two hands, grabs, throws, swings, reloads and pointing at menus. FRIK damps in the world, so it takes the player's own movement out; in tracking space there's none to take out, and a turn or a recentre doesn't drag the hands. A hand that comes back after being lost is taken as it is. Through a scope (`ScopeMenu`) the hands are as they are, as FRIK ships it (`DampenHandsInVanillaScope=false`); FRIK's separate scope strengths aren't ported. The head isn't damped. Throws and swings get the lag too, as in FRIK; if they feel dulled, a raw copy can be kept for their speed.

Fake headset, `tools/t/damp.sh`, the right controller jumping 20 cm and 30 degrees at 15 s, `[Debug] bLogHandDamping`. That headset runs unthrottled, a frame every 6.1 ms, so 0.6 at 90 Hz is 0.76 a frame there. On (`damp1`), the steadied controller kept 0.720 to 0.758 of what was left each frame, within 0.006 of `0.6^(dt*90)` for that frame's own time. The right hand bone as drawn, read from the tree after its update, kept 0.716 to 0.755 of its distance and turn to where it settled: 12.7 units and 22.5 degrees, then 9.6 and 17.0, 7.1 and 12.6, under 1 unit by the tenth frame. Off (`damp0`), the drawn hand was where it settled from the first frame logged. The fake input's first placement at 5 s, 9.9 units and 30.2 degrees from the controller's default (a pitch to 40 degrees, about the x axis the log prints, so the raw line doesn't show it), eased the same way on and was there at once off. On the very first frame the hand was read, at load, the steadied pose was the raw one: a hand that appears is taken as it is. That the aim and laser follow is by construction, from the shared frame, not measured. Not seen in the headset.

**FRIK's posture (`[Body] bFrikPosture`, `PostureLogic.h`, off by default, on in the user's installed INI).** Ported from FRIK's `Skeleton::getBodyPitch` and `setBodyPosture`, GPL-3.0-only like `ArmLogic.h`. Without it a head below the model's eyes only drops the hips (`CrouchOf`), torso upright. With it the torso pitches forward as the head comes down and the hips go back, so a low head is a bend as well as a crouch. The pitch is FRIK's: `fPostureDegrees` (105.3) times the share of the height the head is down, plus `fPostureLookDownShare` (0.1) a degree the head looks down, divided by `fPostureOutsidePowerArmor` (1.2) out of power armor. Standing height is the model's eyes at the body's size (`eyes * scale`), the reference `CrouchOf` uses, so the pitch is 0 at the height the body was fitted to at the last recentre; FRIK uses a set player height. A head above it doesn't bend the body (FRIK's takes the size of the difference, so standing taller than set bends it too). The torso turns about the neck, so the hips go back and come up a little from a plain drop. The pivot is SPINE1, the bone the lean turns, and the rest torso's own lean back (5.5 degrees in the game's model) is in the sum, so the lean that follows puts the neck where it's wanted. The drop is still capped at `fCrouchMostUnits`. With it on the lean runs twice: its half-and-half split over SPINE1 and SPINE2 falls short of the full turn, by more the further it leans. One pass left the torso 2.8 degrees short at 30% down and the neck 2.23 units off. The second pass leans only as far as `fLeanMostDegrees` has left after the first, so the torso still leans at most that; neither measured case comes near it (the whole turn at 30% down is 25.6 degrees of the 50 allowed), so the table stands without a rerun. Not ported: FRIK then puts the hips at two thirds of the height that gives (a half more in power armor), and moves the body by the head's pitch. Both belong to FRIK's own way of placing the body under the headset, and NGVR's placement does that here.

Fake headset, `tools/t/posture.sh`, the body fitted standing (scale 0.930, the eyes at 112 units), then the head lowered at 8 s, a selfie, `bDumpBody=1`. Read back from the drawn bones; the hips are COM on the root against where they were standing, in the model's units; the torso's pitch is SPINE1 to the neck, forward positive; the neck is its distance from where the placement wanted it, in units. Predicted before the runs, for an upright torso: 13.2 degrees, 9.2 back and 17.0 down at 15%; 26.3 degrees, 17.9 back and 31.9 down at 30%. The first runs drew 9.3 back and 17.0 down, then 18.0 and 32.0. Taking the rest torso's lean back into the sum puts the hips a little lower, which is the table.

| Head down | Posture | Hips back | Hips down | Torso pitch | Neck off |
|---|---|---|---|---|---|
| 0 | off or on | 0 | 0 | -5.5 | 0.66 |
| 0.24 m, 15% | off | 0 | 18.1 | -5.5 | 0.65 |
| 0.24 m, 15% | on | 9.3 | 18.0 | 7.3 | 0.49 |
| 0.48 m, 30% | off | 0 | 36.2 | -5.5 | 0.66 |
| 0.48 m, 30% | on | 18.4 | 33.7 | 20.1 | 0.42 | On, the torso turned 12.8 and 25.6 degrees from its rest, against FRIK's 13.2 and 26.3. `shots/t/frik-posture.png`: from the front, off the knees splay out under an upright torso; on, the torso tips towards you and the thighs go back. Runs `po00p` to `po481p`. Not seen in the headset.

**Fingers (`PoseFingers` in `Hands.cpp`, `HandPoseData.h`).** The trigger closes the index, the grip the other three, and where the thumb rests sets the thumb. A hand holding a weapon keeps the animation's fingers. A turn relative to the animation doesn't work: the first-person idle pose is half closed and changes as soon as the game starts another animation (holding LT raises the fists, for one), so a released hand stayed closed. The poses are absolute, a slerp between FRIK's open and closed rotation for each of the 30 bones (GPL-3.0, attributed in `HandPoseData.h`), with FRIK's touch thresholds (`FingerCurl`, `ThumbCurl`). Capacitive touch isn't proven, since a fake controller has none. When checking a picture, hold the hand edge-on or use `RA65,40,...`: from some angles the thumb sits exactly in front of the index, which looks as if the index doesn't move.

**Power armor.** The third-person skeleton changes to 144 bones with its eyes at 141 units instead of 120, and the first-person tree is rebuilt, still at 111. Three things follow:
- `[Camera] fPowerArmorHeightOffset` (0.28 m) lifts the head, or the camera sits in the armor's chest.
- The body is measured again when the tree changes, which gives the same scale as outside (0.93).
- Armor pieces are skinned straight onto the skeleton's root (`PA_T60_Helmet:0`, `HelmetNeck:0`), and the armor slot's `partClone` holds only a connection point (`P-HeadMod`). So `sHideSlots` doesn't reach the helmet and it filled the view. `sHideShapes` hides by name on the model's top two levels, with FRIK's list, once a second.

Looking well down in power armor shows the armor's chest filling the view. That's what's there, and `bPowerArmor=0` leaves only the first-person arms. The raider armor's body is one mesh with a cage of bars around the head, so `Raider_Body` is in `sHideShapes`; you lose its chest looking down, and get a clear view. Remove it from the list to see it.

To test: `sLoadedCommands=fw 2B52A; player.placeatme 1D9046` (`153392` for raider), `Activate.sHand=head`, walk in with `6:LY-1 6.4:LY0`, look at it with `8:Hy0,-15`, enter with `10:R1 10.3:R0`, leave with `28:R1 29:R0`. Don't add `tai` to the commands: it's what stopped an earlier run's exit from working, and made entering a coin toss. Without it both work first time. Entry and exit, including the skeleton's rebuild each way and the size coming back at 0.93, are seen in the nested test.

**Depth of field.** The game's depth of field blurred whatever's close, in blocky steps, with a streak where it reached the eye's edge. In VR that's your hands and gun. `[Stereo] bDepthOfField=0` and `bMotionBlur=0` turn them off in memory, leaving `Fallout4Prefs.ini` alone. Motion blur made no visible difference when standing still, and hasn't been checked moving. It's off because motion blur and VR don't usually mix.

**The near plane.** `[Camera] fNearUnits=3`, down from the game's 15, which cut the chest looking down. `BostonCommonExt` at 3 and at 15 showed no z-fighting at distance in a still picture. A moving look in the headset is still owed.

### Rays and two hands (phase 6, `Rays.cpp`, `TwoHand` in `HandLogic.h`)

**Rays.** `rays::Cast(from, to, layer)` is the game's own pick, `TESObjectCELL::Pick` (Address Library 2200263). Its own callers (0x140d73d5c, 0x1405c536f) go as the player's collision group in the top 16 bits and a layer in the low 7, so the player's own bodies don't get in the way. It takes the world's lock, and has run from the render thread without trouble. `allowFailedPicks` is off, or a frame's pick budget can make it miss. Hit point and fraction are good.

**Feet on the ground.** `[Body] bFeetOnGround`. Each foot's landing place gets a ray down from `fFootRayUpUnits` above the body's feet to `fFootRayDownUnits` below, as layer 42, the one pathing uses. That layer hit static (1) and ground (17). The foot lands on that height plus its ankle, and ground further off than `fFootMostUnits` is ignored. The hips drop up to `fHipDropMostUnits` for a foot below the body. Seen in logs on rough ground at the Diamond City wall: body 1338.7, ground 1329.7, foot 1335.3. Not seen in a picture on a real staircase.

**Two hands.** `[Hands] bTwoHand`. The left grip, pressed with the left palm within `fTwoHandReachMetres` of the barrel, takes hold of that point of the barrel. The gun then turns about the right hand the least it can to keep the point in the left palm, so the right hand's roll stays. Shots and the activate ray follow it, since `HeldByTwo` is applied to them all. While the left hand is near the barrel its grip doesn't go to the game, or it would open VATS. Hands further apart than `fTwoHandLetGoMetres` let go. `bTwoHandToggle` makes it press on, press off.

To test: draw with a trigger pull first, since `player.equipitem` doesn't draw, and a grip pressed before that goes to the game, which opened VATS while the left grip was LB. `th3` in the session's scratchpad: rifle level, left hand 25 cm along the barrel, `L4`, then move the left hand: the gun followed it left and up, a shot went where it pointed, and letting go returned it.

**VATS has no button.** The left grip was LB, which is VATS in play, so it opened VATS whenever nothing was in reach. The user asked for that to stop (2026-11-06), so `sLeftGrip` is `None` by default, and VATS waits for its own design. When it last opened in the headset it showed a bright picture with its HUD on a grey panel and a long green line. LB's other jobs go with it, read from the control map embedded in the exe, whose contexts are numbered by the blank lines between them (VATS's own `Cancel` lands in context 13, `kVATS`, and `PrevPerk` in 23, `kLevelUpMenuPrevNext`): `LShoulder` in workshop mode (16), `PrevPage` in a book (8), `PrevPerk` in the level-up menu (23) and `LShoulder` for the virtual controller (3). The menus on the panel use the mouse, so they never saw it.

### Settings while the game runs (`Config.cpp`, `ConfigLogic.h`, the start of the menu)

The menu needs settings that change while the game runs, and saving that doesn't spoil NGVR.ini. NGVR.ini was read once at load into one `Settings` that everything read through `GetSettings()`, on several threads.

- **A change makes a new set.** `ApplySetting(section, key, value)` takes the value as it would be written in the file. It reads every setting again from the file's values with that one changed, through the same `Read` as a load, so clamps and defaults are the same. The new set replaces the old by one atomic pointer. Every set made is kept for the process's life, since a reader may hold one through a frame; each is a few kilobytes and a new one comes only with a change. A setting the code doesn't read, or a value that doesn't read as its type, is refused and logged, and nothing changes.
- **Saving keeps the file as written.** `SaveSettings()` writes only the settings changed since the file was read. `config::WithValue` changes each value in place: the spacing, the comment after it, every comment line and the line endings stay. A setting the file doesn't have goes after the last setting of its section. A value that wouldn't read back as written, such as one with ` ;` in it, isn't written. The file is written beside itself and renamed over, so a failure leaves it as it was. `RevertSettings()` reads it again.
- **Some settings only take effect at a start.** `kAtLoad` lists 64: hooks put in or not (`Hands.bEnabled`, `Reload.bEnabled`), render target sizes (`fRenderScale`, `DLSS.sMode`), game settings set once at game data (`bZPrePass`, `bAmbientOcclusion`), the headset, the menu's picture and font. Found by where each setting is read; a setting used in both an `Install*` and a frame counts as at-load, since the hook isn't there to turn on. A change to one is kept and saved, logged as taking effect at the next start. A name in the list the code doesn't read is warned of at load. The rest are read each time they're used: no setting is kept in a static.
- **`[Debug] sTimedSettings`** changes settings at their own times after the game loads, as the menu will, and `bSaveTimedSettings` saves them after the last.

Run `live2`, fake headset: posture off, head 0.48 m down at 8 s, then `14:Body.bFrikPosture=1|16:Stereo.fRenderScale=0.9|17:Body.bNoSuchThing=1|18:Hands.fArmZoneScale=abc`, saved. The drawn hips were the off row of the posture table until 14 s, COM (0.0 -0.8 31.3), and the on row after, (0.0 -19.2 33.8), in the same run. `fRenderScale` was logged as taking effect at the next start. The unknown name and `abc` were refused. The saved file differed from the one the run started with in those two lines and nothing else. `live1` found the change's log line reading the records after the swap had freed them; it now copies the names first.

### NGVR's menu (`Menu.cpp`, `MenuLogic.h`, `[Menu]`, `tools/t/menu.sh`)

The user asked, 2026-11-06, for one menu for every feature, so they don't fight, with calibration; then said "Proceed with ImGui". All five phases are done: settings changed while the game runs and saved in place (phase 1, above), the menu with its Quick page, a page of every setting, features that bear on each other shown together, and guided calibration.

- **What it is.** Dear ImGui 1.91.9b (MIT, fetched by CMake) draws one opaque window into a 1100x900 RGBA8 picture of its own. The picture hangs in the room 0.9 m wide, 0.9 m ahead of the head as it opened and 0.2 m below eye level, and stays there. A change to `fWidth` shows at once, about its middle; `fDepth` and `fLift` at the next opening, so it doesn't move away as it's used. It's drawn over both eyes at Present, after the game's panel, with the pose the eyes were drawn from, the same way the panel is. ImGui's colours are gamma encoded, as the eyes are, so it's drawn as it is. Text is Tahoma at 34 pixels under Proton (`sFonts` tries Segoe UI first, for Windows); the default style is scaled to match.
- **Opening it.** With `[Menu] bEnabled=1`, the hold that starts grip adjust mode (both stick clicks, `[Hands] fAdjustHoldSeconds`, 2 s) opens and closes the menu instead, and the menu has a button for adjust mode. `bEnabled=0`, the repo default, leaves the hold as it was. The hold's timing is `menu::StepHold` now, tested; adjust mode's own code is unchanged. The recentre at `fRecentreHoldSeconds` still fires 0.6 s into every hold, as it always did for adjust mode. It won't open over a game menu, and a game menu coming up closes it, so the two lasers never fight.
- **Working it.** The laser from `[Laser] iHand`, with the panel's smoothing and click hold, becomes ImGui's mouse. The trigger on that hand clicks, right B closes, the right stick is the wheel (`fScrollSpeed`). A button already down as it opens counts for nothing until it's let go (`menu::Buttons`), so the hold that opened it and a trigger still held don't click. While it's open `hands::Adjusting()` is true, so the game gets an idle pad, nothing turns and the hands grab nothing, until every button is up after it closes.
- **The Quick page** (`kQuick` in `MenuLogic.h`): FRIK arms, steady hands, bend at the hips, the off hand from the animation, smooth turning. Each shows the setting as it is now (`SettingText`) and sets it by `ApplySetting`, so it takes effect at once. None is in `kAtLoad`. Then Recentre, adjust this weapon's grip, how many settings changed, Save, Revert and Close. Each item's place on the picture is logged once (`menu: 'X' is at u .. v ..`) and what the laser is on whenever it changes.
- **All settings.** Every setting the code reads (`GetSettingRecords`), by section in the order the code reads them, `[Debug]` last, each section folded until opened (`BySection`). A row: the name, yellow while changed and not saved, with "restart" if it's in `kAtLoad`; the value, a box for a switch and a drag for a number, set as the drag lets go (`DragSpeed`: 0.4% of the default a pixel, at least a unit of its last decimal; ints 20 pixels a step), saved with the default's decimal places (`DecimalsOf`, `FloatText`); a Default button while the value isn't the code's default (`SameValue`, so 0.60 is 0.6). Text values are shown, not edited, since there's no keyboard. `[Menu] bEnabled` is shown greyed: off, it would shut the menu with no way back to it (`Locked`). The records are taken again only when the settings change.
- **Under both pages,** what the setting under the laser does: its name, its default, a restart if it needs one, then the comment above it in the installed NGVR.ini (`config::Comments`, which gives a run of comment lines to each setting straight under it). The short facts come first, since a long comment runs past the three lines. Then Save, Revert, Close and how many changes aren't saved.
- **What bears on what** (`kRelations` in `MenuLogic.h`, the user's "so they aren't fighting"). Each Quick switch has the settings that tune it (FRIK arms' eight `fArm*`, the damping amounts, the posture's three, the animation grip's distance, the turn speed), what it needs (the posture needs `[Body] bEnabled`, the animation grip `[Hands] bTwoHand`), what it replaces (smooth turning replaces `iSnapTurnDegrees` and `fSnapTurnThreshold`), and what works alongside it, never idle: `bFoldFirstPersonArm` with FRIK arms, the laser's `fSmoothing` with steady hands, `fLeanMostDegrees` with the posture, `fTwoHandSeconds` with the animation grip. All from the code that reads them. The elbow hints against FRIK arms aren't listed: the folded first-person arm still takes the hints, so neither "tunes" nor "replaces" would be true. `IdleBecause` says why a setting does nothing as things are set. On either page such a row is drawn faint and still works, so it can be set before what it waits on, and the line under the page starts with the reason. Under a Quick switch: "Needs [Body] bEnabled: off" with a Turn on button (only for a need that isn't load-only), "Instead of ...", and its settings folded under "Its settings". `Hands.bEnabled` isn't listed as a need: it's load-only, and with it off the menu can't open.
- **Calibrate** (`CalibratePage` in `Menu.cpp`, `SeatedOffset` and `Stepped` in `MenuLogic.h`). Five steps, each saying what to do, with its result beside it; like every change in the menu, nothing reaches NGVR.ini until Save. 1, your height: "Measure standing" keeps how high your eyes are, puts a seated lift in `[Camera] fHeightOffset` back to 0, and recentres, so the body measures itself from your head (`body::Scale()` gives the result); "Keep this size" then fixes `[Body] fScale` at it, so a recentre seated or crouched doesn't shrink the body, and "Measure each recentre" puts 0 back. 2, seated: after a standing measure this session, "Measure seated" sets `fHeightOffset` to how much lower your eyes are now, to the centimetre, and recentres; "Standing again" puts 0 back. It needs `[Camera] bHeightFromHeadset`. Below that, by eye: "Lower eyes" and "Higher eyes" step `fHeightOffset` by 0.02 within -0.5 to 1.5 and the view moves at once, with "eyes N m up" beside them, so it can be set against a door handle or a counter (the user, 2026-11-07, had set 0.73 by hand: "an interactive calibration mode would be the best"). In `ht2` (`shots/work/ht.sh`), three Higher then one Lower: the camera logged the eyes 1.62, 1.64, 1.66 and 1.64 m over the feet, each within 3 ms of the click. 3 and 4: buttons that step `[Hands] fArmScale` and `[Camera] fWorldScale` by 0.02 within 0.5 to 2, with the value and a Default button, since the other hand is busy holding an arm out or looking around. 5: adjust this weapon's grip. `[Body] fScale` set while the game runs now shows at once; before, it was read only at a recentre. FRIK does the same jobs by hand: its height and arm length are set with the sticks while looking at yourself.
- **Which way the world scale goes.** The camera's height over the feet is your height times `70 * fWorldScale` units (`Camera.cpp`), and the gap between the eyes is multiplied by it too (`Stereo.cpp`). So a larger `fWorldScale` makes you bigger in the world and the world look smaller. NGVR.ini's comment said the opposite and was wrong; it's fixed in the repo, the user's installed copy and both scratchpad copies. The page's "Smaller world" raises it.
- **Aiming in a test.** `[Debug] sFakeInput` takes `RM<label>[@u,v]`: the right controller aims at the middle of the menu item with that label, `_` for each space, moved by u and v of the picture. It follows the item each frame and does nothing while the item isn't on show, so a test names what it clicks (`RMAll_settings`, `RMMenu.fWidth_default`) instead of working out angles. `menu::PointOf` gives the point.
- **The shader compiler.** ImGui's D3D11 renderer calls `D3DCompile`. It's delay-loaded (`/DELAYLOAD:d3dcompiler_47.dll`), so `NGVR.dll`'s import table still has no compiler and a missing one can't stop the plugin loading. ImGui starts only after `blit::Init` has loaded the same DLL by hand. The renderer puts back most of the context it changes, but not the render targets, and it clears the hull, domain and compute shaders: `Menu.cpp` saves and restores those itself. `io.IniFilename` is null, so nothing is written beside the game.

Fake headset, `tools/t/menu.sh`; `mn1` to `mn4` aim by angles worked out from the logged places, `mn5` on by label:

| Run | `bEnabled` | What it did | Result |
|---|---|---|---|
| `mn1` | 1 | hold, then right B | opened at 8 s, ImGui started, closed by B |
| `mn2` | 1 | head 0.48 m down, click "Bend at the hips", Save, B | `bFrikPosture = 1, was 0`; drawn hips back 0.0 then 17.1, COM (0.0 -0.8 31.3) then (0.0 -19.2 33.8), as in `live2`; the file the game left differs in that one line |
| `mn3` | 0 | the same input | no menu; the hold went to adjust mode ("Draw a weapon to adjust its grip"); hips stayed at 0.0; file unchanged |
| `mn4` | 1 | Recentre, "Steady hands", Revert, the adjust button | recentred; `bHandDamping = 1`, then 0 after Revert; the adjust button closed the menu and reached adjust mode; file unchanged |
| `mn5` | 1 | All settings, the stick down 2 s, open [Menu], drag `fWidth` | the page scrolled through every section header; [Menu] opened at the bottom of the page with its rows below sight, so the drag never found `fWidth` |
| `mn6` | 1 | as `mn5`, with a second scroll after opening [Menu], then its Default button | [Menu] opened; the drag set `fWidth = 1.23, was 0.9` (33 pixels at 0.01); Default put back 0.9; file unchanged |
| `mn7` | 1 | as `mn6`, and a click on the greyed `bEnabled` | the menu drawn 1.23 m wide straight after the drag; the click set nothing |
| `mn9` | 1 | the laser on the greyed `bEnabled` | the line under the page: "[Menu] bEnabled, default 0, not changed from here: ..." |
| `mn10` | 1 | `Body.bEnabled=0`; the laser on "Bend at the hips", Turn on, head 0.48 m down, then the posture box | faint, "does nothing while [Body] bEnabled is off"; `bEnabled = 1, was 0`; `bFrikPosture = 1`; hips back 17.1, COM (0.0 -19.2 33.8), as in `mn2` |
| `mn11` | 1 | `Input.bSmoothTurn=1`; open [Input], the laser on `iSnapTurnDegrees`; smooth off on its row; the laser on it and `fSmoothTurnSpeed` | snap faint, "not used while [Input] bSmoothTurn is on"; after, snap has no reason and `fSmoothTurnSpeed` "does nothing while [Input] bSmoothTurn is off" |
| `mn12` | 1 | `Body.bFrikPosture=1`; Calibrate, Measure standing, Keep this size, head 0.45 m down (`Hp0,-0.45,0`), Measure seated, two Smaller world | eyes 1.60 m; body measured 0.930 from the head at 112.0 units; `fScale = 0.93`. Seated, the posture had the head 31.5 units below standing and the hips 16.1 back. Measure seated set `fHeightOffset = 0.45` and the recentre measured the head at 112.0 again, 0.0 below standing. `fWorldScale` 1.02 then 1.04: the head 4.4 units above standing, as 112 x 0.04 = 4.5 predicts. The two arm clicks missed: the arms step was below the fold, so they landed on Measure seated again, which measured the same. File unchanged |
| `mn13` | 1 | `Camera.fHeightOffset=0.3`; Measure standing, scroll, Longer arms twice, Shorter arms, Default | with the lift the body measured 1.104 from 133.0 units; Measure standing set `fHeightOffset = 0, was 0.3` and it measured 0.930 from 112.0. The drawn upper arm, elbow from shoulder: 17.93, 18.34 at 1.02, 18.71 at 1.04, 18.34, and 17.93 after Default. File unchanged |

In `mn4`, with steady hands on, the laser glided from one aim to the next through the items between, which is the damping working on the hands the menu reads. `shots/t/menu-quick.png` is `mn2`'s left eye at 12 s: the box ticked, Save greyed after saving, the laser's dot on it. `shots/t/menu-all.png` is `mn6`'s: [Menu] open, `fWidth` yellow at 1.23 with its Default button, "restart" by the picture's size and font, `fDepth`'s comment under the page. `shots/t/menu-ties.png` is `mn10`'s at 10.5 s: "Bend at the hips" faint, with its need, the Turn on button and its folded settings. `shots/t/menu-calibrate.png` is `mn13`'s at 16 s: the page scrolled to the arms step at 1.02, its help under the page. Every change of the line under the page is logged (`menu: help:`), so a test reads the reasons without a picture. `fScrollSpeed` came down from 6 to 3 notches a second before `mn5`: a notch is five lines, 170 pixels at this font, so 6 was a screenful a second. Frame time in the 600-frame windows with the menu open, 6.41 and 6.46 ms, against 6.42 and 6.33 with it off (`mn3`): no difference that the fake headset, which runs unthrottled, can show. Its cost on the real GPU isn't measured. On in the user's installed INI (and both scratchpad copies of it) for a look; the repo default stays 0.

Not yet seen in the headset, so not known: a real hand's tremor on the trigger pull (the panel's cursor smoothing and click hold are used, but the fake hand doesn't shake); holding both stick clicks together on Quest 2 controllers; the recentre that fires 0.6 s into every hold; and the lag from `bHandDamping` under the cursor smoothing, which `mn4` showed as a glide.

Found in `mn10`: the body measures its scale from your head at the first update after a recentre or a new skeleton, and with `[Body] bEnabled` off nothing is measured. Turned on from the menu, it measures you as you are then, so turning it on while crouched fits a short body. In `mn10` the head went down after the body came on. The Calibrate page's first step is the way to measure on purpose.

The Calibrate page needs a standing measure before the seated one, so a player who can't stand sets `[Camera] fHeightOffset` on All settings instead. Its steps run long at this font: the arms and later steps are below the fold until the page is scrolled. Not seen in the headset: whether the eye height a real headset gives at "Measure seated" is steady enough to the centimetre, and whether 0.02 is a useful step for the arms and the world.

Not done: editing text values, and a choice list for the settings that take one of a few words (`[DLSS] sMode`, `[Pipboy] sMode`); the menu in the main menu or a loading screen, where no world frame runs the hold; text entry. FRIK's own config opens with the same two stick clicks held 1.5 s. FRIK isn't loaded with NGVR, and nothing of its menu is taken, so there's no row in `docs/UPSTREAM.tsv`.

### NGVR's menu from the pause menu (`PauseEntry.cpp`, `PauseEntryLogic.h`, `[Menu] bPauseMenuEntry`, `sPauseMenuEntry`, off)

The user asked, 2026-11-19, for an entry in the pause menu that opens NGVR's menu, for new players or controllers with no stick
clicks (Vive). The pause menu is `MainMenu.swf` with `PauseMode` set; its `MainMenu` object is `root.Menu_mc` (not the root), its list
`Menu_mc.MainPanel_mc.List_mc`, whose `entryList` holds `{ text, index }` and is filled by `InitList` (read locally from the game's
Interface archive with `shots/work/s1112/abc.py`; nothing of it is in the repo). Each frame, as a UI task, the entry (index 9100,
text `sPauseMenuEntry`, "NGVR SETTINGS") is spliced in after `$SETTINGS` (else before `$QUIT`, else last) if it's missing, and a
native function made by `Movie::CreateFunction` listens for the list's `BSScrollingList::itemPress`. On the entry's index it plays
the menu's OK sound and calls `BGSCodeObj.onContinuePress`, the pause menu's own cancel, which resumes the game; NGVR's menu opens
once no game menu is on the panel (`PauseEntryLogic.h` `Next`, 3 s at most). The game's `onMainListItemPress` gets the press too;
for an index it doesn't know it only updates the buttons. Needs `[Menu] bEnabled`. On in the user's INI.

| Run | `bPauseMenuEntry` | What it did | Result |
|---|---|---|---|
| `pme2` | 1 | the left menu button, the laser on the entry, the trigger | NGVR SETTINGS between SETTINGS and QUIT, whole; pressed; NGVR's menu open 0.02 s later, the pause menu gone in the next still |
| `pme3` | 0 | the left menu button | the list QUICKSAVE to SETTINGS, then QUIT; nothing logged |
| `pme4` | 1 | opened, closed with B, opened again, the entry clicked | a new movie each opening, so one listener each; one press, one menu |
| `pme5` | 1 | SETTINGS clicked, B back to the list | the settings panel shown, then hidden; the entry still in the list in every still, never put back |
| `pme6` | 1 | the 10mm drawn, one control shot, then the trigger held 0.7 s on the entry | the press came 7 ms after the trigger's release (the laser clicks on release), so nothing was held at the resume: one "hands: fired", the control's |

All measured (batches 712 to 715). Not tried: the pad's A on the entry (the laser's click is what the headset uses), and MCM's own
pause entry beside it (MCM isn't installed in the test game). If `InitList` runs again while the menu is open, the entry is put
back the next frame (logged "again", five times an opening at most). For release: it only reaches new players if `[Menu] bEnabled`
and `bPauseMenuEntry` both ship on; both are off in the repo by the rule for new features.

### The quick menu (`Quick.cpp`, `QuickLogic.h`, `[Quick]`, `shots/work/quick.sh`)

The user asked, 2026-11-08, for "either PALM directly or a PALM-style quick menu for quick select", modular so modded ammo types can be supported, for the stack in their FO4VR install. That stack is RobCo PALM 1.2 (`wheelmenu.dll`), which needs RPS UI Framework, which exists only for FO4VR: PALM can't load in the flat game. Its design and code are GPL-3.0-or-later (Bruno Catani), so they're ported with attribution in the file headers: the wheel's shape and hit tests (`WheelModel.h` `hitSlot`, `hitCenter`), how the inventory is sorted into sections (`Inventory.cpp` `classify`, `readInventory`) and how a choice equips, unequips or uses (`Equipment.cpp` `toggleEquipment`, `useInventoryItem`). PALM's icons aren't taken.

- **What it is.** A second mode of NGVR's menu picture: Cancel in the middle, the sections round it, the chosen section's things round those in eight fixed slots, 0 at twelve o'clock, as PALM has. More than eight: seven a page and More, which turns the page and wraps. ImGui's background draw list draws it, no window, into the picture's top left 900-pixel square; that square goes over the eyes with its alpha, 0.5 m wide (`fWidth`), 0.35 m ahead of the hand that opened it along the head's heading and 0.05 m above it (`fDepth`, `fLift`), facing the head, and stays there.
- **Opening it.** With `[Quick] bEnabled=1`, the lone click of the stick named by `sOpen` (`RightStickClick`, the default, as PALM's mode 1; `LeftStickClick`; `None`) opens and closes it. It's taken from `input::StepSticks`' lone click, so both clicks held are still NGVR's hold, and that click no longer reaches the game as its `[Input]` control. In the user's INI that's Sneak, which the right stick's flick down also presses. It won't open over a game menu or NGVR's settings, and a game menu closes it.
- **Working it.** The laser from `[Laser] iHand` with the panel's smoothing; the trigger's press on that hand chooses. On a section it shows that section; on a weapon or apparel it equips it, or takes it off if it's on; on aid or food it uses it; on a grenade it takes it in hand. Cancel, right B or the opening click close it; `bCloseOnSelect=1` closes it on a choice. While it's open `hands::Adjusting()` is true, as with the settings, so the game gets an idle pad until every button is up after it closes.
- **The sections** (`sSections`, in order): Weapons, Grenades, Aid, Food, Armor (shown as Apparel), Ammo. Weapons and apparel by stack, those with the same name taken together, the equipped one's stack kept; the rest by form, counted. Sorted by name. Equipped things are lit. The reading runs on the main thread as an F4SE task, at opening, twice a second while open, and straight after a choice; the render thread draws the last one. The equip manager is never called under the inventory's lock (PALM's rule).
- **Modules.** `quick::Add(Section)` puts a section on the wheel: an id, a name, a Read and a Choose, both on the main thread. `quick::AddAmmoSwitcher` does the same for the Ammo section: the first switcher in `sAmmoSwitchers` order whose Options takes the gun in hand has the section. With none, the section lists the ammo carried, the gun's own lit, and a choice says nothing switches it.
- **The Items switcher, for Loads of Ammo.** Loads of Ammo (Talkie Toaster, `Loads.esm`, in the user's FO4VR install) switches ammo with aid items of its own: `[Ammunition - Next Type]` (`Loads.esm|A5A`), Previous (A60), Default (A61), Anti-Armour, Anti-Personnel, Long Ranged, Short Ranged and Superior (A62 to A66). Each carries a magic effect whose script unequips the gun, attaches the ammo's OMOD and equips it again. They're made for nothing at its workbench. The Items switcher (`sAmmoSwitchers=Items`) shows the gun's ammo now, then those items (`sAmmoItems`); choosing one uses it, so the mod's own script does the switching, and they're left out of Aid. It takes any gun while one of the items is in the game. Not run with Loads of Ammo, which isn't in the flat install: qk3 ran it with the Stimpak standing in.
- **Addresses.** `ActorEquipManager::EquipObject` and `UnequipObject` (Address Library 2231392 and 2231395, 0x140ce5e20 and 0x140ce62c0) and `BGSObjectInstance`'s constructor (2197563, 0x140436b50). Second sources: Ghidra's decompile gives both equip functions exactly CommonLibF4's eleven parameters, with the types in the same places, and the constructor's code stores the form at +0, the instance at +8 with a reference taken, and fetches the default instance when there's none (`re/text.asm`). The gun's equip index is Reload's (4797725).

Fake headset, `shots/work/quick.sh` (Sanctuary, the 10mm drawn by the trigger at 17 s, a Hunting Rifle, Stimpaks and frag grenades carried, health down 30), inside `withini.sh`:

| Run | What it did | Result |
|---|---|---|
| `qk1` | open, aim at "Hunting Rifle", trigger | opened ahead of the right hand; the label didn't exist, so the trigger hit Cancel and closed it. The rifle's random mods named it "Short Hunting Rifle" |
| `qk2` | open, the rifle, Aid, Stimpak, Grenades, Cancel | `equip 0004F46A stack 0: accepted`, then Reload's `weapon 0004F46A` (it was 00004822): the gun in the hand changed. The Stimpak's use answered false and the count went 5 to 4 a second later. No grenade: `additem E56B` was the wrong form |
| `qk3` | `sAmmoSwitchers=Items`, `sAmmoItems=Fallout4.esm\|23736`; Ammo, Stimpak, Aid, Grenades, Weapons | Ammo showed "10mm Round, in the gun, x 109", lit, then "Stimpak x 5"; choosing it used one (5 to 4). The rifle was "Hunting Rifle" this time and the grenade "Fragmentation Grenade", so those two aims missed |
| `qk4` | Grenades, the frag grenade, Weapons, the 10mm twice, Cancel, then the stick click twice | the grenade's use answered true and went to the hand. The 10mm was "Tactical Calibrated 10mm Pistol" this time, so its aims missed; the stick click opened it and the next closed it (`closed (the stick click)`) |
| `qk5` | only the 10mm carried (`GIVE`); `slot 1` twice, Cancel | the unequip answered false, yet the next choice found it off and equipped it (answered true), and Reload found the gun again at that moment: the toggle works both ways, and neither answer can be trusted |

`additem` rolls a weapon's mods, so its name changes from run to run ("10mm Pistol", "Tactical Calibrated 10mm Pistol", "10mm Auto Pistol"). Each item slot is therefore also logged and aimable as `slot 1` to `slot 8`, whatever's in it.

Neither `EquipObject` nor `UnequipObject` answers whether it happened (qk2's Stimpak, qk5's unequip), so the code logs the answer and lets the next reading show the result, lit or counted, rather than calling anything refused. The wheel is drawn translucent, blended premultiplied (`blit::DrawQuad`'s `a_premultiplied`), since ImGui draws over a target cleared to nothing. It was blended with straight alpha until 2026-11-08, which drew its fills darker. wq13 repeats wq1's inputs: the Cancel disc went from 63 34 33 to 70 37 36 and an empty sector from 32 41 34 to 34 45 37, with the road beside the wheel 76 76 70 in both. `shots/dumps/qk2/flip02-left.png` and `qk3/flip00-left.png` show the wheel on Aid and on Ammo.

Not done: the OMOD switcher, which would name each ammo the gun can take and attach its OMOD directly (Loads of Ammo's OMODs sit in the `a0aLOADS_KYWD_Slot_Load` attach point, `Loads.esm|800`, and its calibre lists are FormLists). It needs the typed keyword index (`BGSKeywordGetIndexForTypedKeyword`), the OMOD's property list (`BGSMod::Container::GetData`) and `ObjectReference.AttachModToInventoryItem`, which `IVirtualMachine::DispatchMethodCall` reaches without a new address. Favourites as PALM has them; icons; the hand's own gestures; ROCK's equip into the selecting hand. Not seen in the headset.

**The game's font on the wheel (`[Quick] sFont`, `GameFont.cpp`, `FontLogic.h`, `InflateLogic.h`, 2026-11-08).** The user: "Make the quick
menu use the game's UI font". The game's fonts are Flash fonts in `Interface\fonts_en.swf`, named by `Interface\FontConfig.txt`
(`map "$MAIN_Font" = "Roboto Condensed" Normal`, `$MAIN_Font_Bold` the Bold one). The movie is in `Fallout4 - Interface.ba2`, stored raw,
and is CWS: zlib after the eight-byte header, 336290 bytes to 564820. Its fonts are DefineFont3 tags (75): flags 0x8c (layout, wide offsets
and codes), coordinates at 20 to a unit, an em of 1024, quadratic outlines with y down, and an empty bounds table. Roboto Condensed has
796 glyphs, ascent 973 and descent 256. The movie also holds Brody, Futura PT Cond Medium and Bold, the two controller-button fonts,
Share-TechMono and Handwritten_Institute.

Flash and TrueType both draw quadratic curves, so each glyph's edges become TrueType points directly: `FontLogic.h` writes a minimal
TrueType file (cmap format 4, glyf, head, hhea, hmtx, loca, maxp; no hinting, no checksums, which stb_truetype doesn't check) that
`AddFontFromMemoryTTF` takes. `InflateLogic.h` is NGVR's own inflater after zlib's puff.c (zlib licence), with the Adler-32 checked, so no
new dependency. `GameFont.cpp` reads FontConfig.txt and the movie loose under `Data` first, then from the archive by its own reading of a
general BA2's index; no game addresses. Nothing is written to disk. A font mod in a BA2 of its own isn't seen; one as loose files is.

The menu adds the font to ImGui's atlas after its own ([Menu] `sFonts`), at the same size, and `Quick.cpp`'s `Label`, which draws all the
wheel's text, takes it through `menu::QuickFont()`. Empty `sFont`, or a font that isn't found, keeps the menu's font, with the reason
logged. Read at the start (`kAtLoad`).

The first conversion put every glyph one along ("Quick" drew "Rvjdl"): `loca` lacked glyph 0's empty entry. `FontTests` now builds a
Flash font of its own (a square, a curve, a space, a square with a hole drawn the other way round), reads it back, rebuilds it and checks
through stb_truetype that each code finds its own box, advance and hole; with the old `loca` it fails. `InflateTests` has stored, fixed,
dynamic and mixed streams from Python's zlib, and refuses a bad checksum, a cut-off stream, a bad header and too much out.

| Run | What happened |
|---|---|
| `qf1` | "game font: $MAIN_Font is Roboto Condensed, from Interface\fonts_en.swf (Fallout4 - Interface.ba2): 796 glyphs, ascent 973 and descent 256 of 1024; 154096 bytes as TrueType". The still was missed: the quit came first |
| `qf2` | The wheel in the left eye with its labels in Roboto Condensed, narrower than `qk5`'s Tahoma; Weapons, Grenades, Aid, Ammo, Workshop, Cancel and Nothing all read |

Untested: the headset, `$MAIN_Font_Bold`, and a font mod.

**A glass sheet per ring (`[Quick] bHudStyleGlassPerRing`, on in the repo, 2026-11-18).** The user (play test of 2026-11-17, item 9)
wanted the glass behind the wheel to leave the gaps between the rings clear, not one dark disc. With `bHudStyleOneGlass`, 1 fills the
Cancel disc and each ring as its own band, so the spokes within a ring stay filled and the gaps show the world. 0 is the old disc.

| Run | What happened | |
|---|---|---|
| `qrg1` / `qrg0` | `quickpip.sh`, the wheel open in Sanctuary, 1 / 0 | Clear bands between Cancel, the sections and the items / one dark disc out to the items' edge | measured |

### Keeping up with FRIK, ROCK and PAPER (`docs/UPSTREAM.tsv`, `tools/upstream.sh`)

The user asked, 2026-11-06, whether to fork the three so they pull in updates and work with NGVR, or to take their code in. They're taken in, piece by piece. All three are FO4VR plugins: FRIK is built on CommonLibF4VR and F4VR-CommonFramework and works on FO4VR's own player nodes (the HMD and wand nodes, the room node) and VR-only addresses; ROCK runs inside FRIK's frame phases through FRIK's API v2.3; PAPER runs on ROCK. A fork that ran on flat 1.11.240 inside NGVR would replace the platform layer under all three, so almost every file would differ from upstream and every pull would conflict.

What does the job of a fork instead: each project is a plain clone under `refs/` (`frik`, `rock`, `paper`, and `cf`, the framework; `refs/` is kept out of git by `.git/info/exclude`). `docs/UPSTREAM.tsv` has a row for each piece taken: the NGVR file, the project, the upstream path, the commit it came from, and whether it's code (the file carries the upstream notice), data or an idea written fresh. `tools/upstream.sh [-p] [NAME...]` fetches (deepening a shallow clone once) and lists, for every row, the upstream commits since the recorded one that touch that path, with a diff stat, or the whole diff with `-p`. Nothing merges by itself: read the change, port it into the NGVR file, move the row's commit on. Tested against an older recorded commit: it listed FRIK's three later arm solver commits, with their 5 insertions and 2 deletions.

Licences. FRIK is GPL-3.0 with no "or later" (README and LICENSE), ROCK and PAPER say GPL-3.0-only, and F4VR-CommonFramework's LICENSE is GPL-3.0. A ported file says it's GPL-3.0-only in its header, and the released whole is GPL-3.0 (PLAN section 3). NGVR has no README yet; when it gets one, it needs to say so. Dear ImGui is MIT and spdlog is MIT: a release ships their copyright notices.

FRIK's per-weapon offsets (`data/config/weapons_offsets`, 66 weapons, plus 34 for the off hand, and power armor and left-handed variants) are the weapon's local in the hand, the same thing as the animation's hold NGVR already reads. Against the hold survey under "Grips": the 10mm is 0.2 units off, the combat shotgun 0.2, the Fat Man 0.7, the survey's bolt action against FRIK's pipe bolt-action 1.6, the combat rifle 2.6 (positions only; the rotations aren't compared), and FRIK scales the 10mm to 0.865 and the pipe bolt-action to 0.886. So they're tuned holds rather than copies of the animation; whether they're worth having in NGVR, whose gun sits on the controller and the hand follows, is open.

### Hands in the physics world (phase 6, `Physics.cpp`, `PhysicsLogic.h`, `[Physics]`)

A keyframed capsule on each hand, in the player's own world, moved by velocity each game update, so it pushes what it meets and nothing pushes it back. `WorldHand` in `Hands.cpp` gives the target from the latest tracked frame, any thread. `physics::Update` runs at the top of `AfterUpdate`.

**Proof it pushes.** `[Physics] iLogForm` (decimal base form) logs where things of that form are in the player's cell every two seconds, so a test has numbers and doesn't hunt for items in pictures. Six teddy bears, the hand spiralled through them from 1 m out:

| Run | `sCollidesWith` | Largest move of a bear | Result |
|---|---|---|---|
| `ph7` | the default, with clutter (4) | 480 units | thrown, one 7 m |
| `ph9` | `1`, static only | 0.1 unit | all six stay put |

The throw is exaggerated: fake input moves in 0.05 s steps, and each step becomes a burst of velocity. Real controllers are smooth. Judge `fMostUnitsPerSecond` in the headset, not from this.

**The layer.** `iLayer=43` is what ROCK uses for hands on FO4VR, with 44 for weapons, and it's a custom pick layer here. `bhkCollisionFilter` is at 0x1430f83c0 (ID 4797438), its 64 rows at +0x1A0. `SetLayerRow` writes our row and the matching bit in every other row, because the matrix must stay symmetric. Clutter (4) and weapon (5) collide with 33 (BipedNoCC) and 32 (DeadBip) and not with 8 (biped), so NPC bodies mean layer 33: that's for melee. The default row has neither projectiles (6) nor picks (40 to 42), so your hands don't stop your shots or your activate ray, and no ray can end on a bare body.

**A gun in the world (must-have 3b).** Two things, both from `[Physics]`:

- `bWeapon`: a capsule along what's in the right hand, on layer 44, so a gun or a bat pushes loose things. `Hands.cpp` measures it as a line ten frames after the weapon appears: from `fGunBehindUnits` behind the grip to the muzzle on a gun (47.7 units on a combat rifle), and from the node along its bound on anything else. Another weapon means another body, by `WeaponLine::serial`.
- `bGunStopsAtWalls`: a gun comes back from what it would go through. Two rays go as layer 42: head to hand, then hand to `fGunWallMarginUnits` past the muzzle. The picture, the shot, the activate pick and the body all use the result, `g_gunPush`. It's worked out from where the controllers have the gun, not where it was last drawn, so it can't feed on itself. Comes back at once, eases out over `fGunPushSeconds`.

Walking nose first into Diamond City's door and firing (`tools/t/wl.sh`):

| Run | Muzzle | Shot |
|---|---|---|
| `wl2`, stop on, 62 units back | on your side of the door | a bullet hole in the door |
| `wl3`, stop off | 63 units further on, through the door | no hole |

Not settled: at 62 units back the hand has gone behind your head with the gun, so you'd see a barrel with no arm. That's the extreme case, walking right up to a wall with the gun out. Tilting the barrel up instead is the other way to do it; judge in the headset.

**A bipod (`[Physics] bBipod`, `fBipodReachUnits`, `fBipodBreakUnits`, `fBipodReturnSeconds`, `fBipodRecoil`; 2026-11-09; repo off).** The user asked for ROCK's bipod. ROCK's idea (`WeaponSurfaceSupport.h` and `.cpp`, its tenth of the kick in `RecoilProfiles.h`'s `kBipod`, GPL-3.0-only), its 0.25 units and 0.2 s back, none of its code, rows in `docs/UPSTREAM.tsv`. ROCK latches whatever its gun's collision body touches, with the right stick click. Here five rays go down from the barrel as drawn, from a fifth of the way to the muzzle to the muzzle, as `iGunRayLayer`, from the top of the barrel's capsule (`fWeaponRadiusUnits`) to `fBipodReachUnits` under its underside. Only `sGunStopsAt` counts, so it rests on what the gun stops at. The least gap is the point it rests on (`bipod::RestsOn`). With the barrel resting, the gun hand's lone stick click latches it (`bipod::Latch`). Latched, the gun turns from as it latched the least that puts the gun hand's palm on the line from that point to where the controller has the palm, and moves so the point stays put (`bipod::Rested`), as ROCK aims it from its grip about its anchor. A second click lets go, as does the palm more than `fBipodBreakUnits` from where the rested gun has it, which walking away or pulling back does, putting the gun away, changing it, or losing the gun hand's tracking. Let go, it eases back to the hand over `fBipodReturnSeconds` (`bipod::EaseOff`). While it rests the kick is `fBipodRecoil` of what it would be, 0.1 as in ROCK.

The decision: the latch while held, not ROCK's frozen world weapon. ROCK keeps a latched weapon equipped with no hand on it while the headset is within 2 m of the anchor (`fBipodHandsFreeRadiusMeters`), and past that it becomes a frozen world object (`BipodFrozenRetirement.cpp`, `BipodRetentionPolicy.h`). NGVR's gun is always on the controller, with no grip to let go of, so there's no hands-free state to keep; and leaving it in the world would need the game's functions to drop the equipped weapon as a reference without physics, which haven't been found in this version from two sources. So walking away lets go.

How it reaches the rest. It's worked out once a frame in `hands::Update`, in the world (first-person space plus the player's location, as the wall stop has it), and handed on as the rested gun in the frame of the gun as the controllers have it (`g_bipodDelta`, under `g_gripMutex`, beside `g_twoHand` and `g_gunPush`). The six places that put the gun together, the picture, the shot, the activate pick, `WorldHand` and `WorldWeapon`, compose it after `HeldByTwo` and `CarriedGun`: their frames differ from Update's by a move, so the delta needs no world point. Latched, the wall stop's push as it latched is kept as a shift on the controllers' gun (`Rest::shift`), so the palm's distance doesn't count it as pulling away, and the push is handed on as 0, so the two don't fight over the same ground. The click: Input.cpp decides as each lone click of the gun hand's stick starts (`StepSticks`' pass) whether the bipod has it (`hands::BipodOwnsClick`: the barrel resting, or latched). If so it's the bipod's till it's let go (`hands::BipodClicked`), and it doesn't open the quick menu or reach the game, where `RS` sneaks. Both clicks together are still NGVR's hold. `bLog` adds the barrel's ends and what each ray found every 45 frames, and while latched the point it rests on, how far it is from where it latched, the gun's heading and pitch, and the palm's distance, every 30.

Finding the street. The barrel points 36 to 37.5 degrees under the fake controller's pitch: `RA` pitch -40 put it 77.5 down (`bip4`), and 30 put it 6.0 down (`bip5`). The first sweeps, with the barrel steep, touched the street near the muzzle and lost it (`bip1`, `bip2`, `bip3`); the log of the barrel's ends was added to find it. With pitch 30 the barrel is 6 degrees nose down, and 1.45 m under the head its muzzle rests on the street at z 7787 by the Sanctuary road.

`shots/work/bip6.sh`: the hunting rifle (`DF42E`) by Sanctuary's road, `Reload.bEnabled=0`, `Input.sRightStickClick=None` so a missed click doesn't sneak, the gun drawn by the trigger at 9 s. The hand 1.45 m under the head at 14 s; a click at 15 s; the hand 20 cm right at 16 s; a shot at 17.5 s; a click at 19 s; a click at 21 s; the hand 30 cm back at 23 s. The log's numbers are read from the gun NGVR builds; the shot lines' drawn muzzle is read from the game's muzzle node as the game drew it.

| Run | What | Measured |
|---|---|---|
| `bip6` | `bBipod=1` | the muzzle rested 0.8 units into the street; latched at (-80299.3 89637.7 7788.9), 39.7 units along the barrel; the hand 20 cm right: heading 45.0 to 26.1, the point 0.00 from where it latched, the palm 3.0 off; the shot from the drawn muzzle at (-80299.2 89637.7 7790.7) heading 26.1, the rested gun's muzzle at (-80299.2 89637.7 7790.7); "a kick while the bipod rests: 0.10 of it, the gun turned up 0.40 degrees" against 4.00; the click let go, back in the hand after 0.20 s; latched again at the next click; the hand 30 cm back: "the palm 21.0 units from the rested gun's", let go |
| `bip7` | `bip6` with `bBipod=0` and the click to `RS` | "the right stick click reaches the game as rs" at each click; the shot at heading 45.0, the gun on the controller; the kick 4.00 degrees |
| `bip9` | `shots/work/bip8.sh`: `bip6` with the head 50 degrees down from 13 s and the hands' places turned to match, a shot at 11.5 s appended at the end of `sFakeInput` | no latch, no shot from 15 s: the appended `12.3:R0` came after every later entry, and the entries in effect apply in the order written, so it cancelled each press. The barrel 62.9 units long against `bip6`'s 39.7: `player.additem DF42E` gives a hunting rifle with random parts, and this one had the long barrel |
| `bip10` | `bip9` with its extra entries in time order | latched with the gun drawn 21.7 units back from the street by the wall stop, and let go at once, "the palm 21.7 units from the rested gun's": the latch counted the push as pulling away. Since then the push as it latched is a shift kept on the controllers' gun (`Rest::shift`, `BipodTests` Latches) |
| `bip11` | `bip10` on the fixed build; this rifle had the automatic receiver | latched at (-80298.3 89638.7 7789.0) with the push 21.7; the hand 20 cm right: heading 45.0 to 32.5, the point 0.00 from where it latched, the palm 2.0 off; three shots resting from the drawn muzzle (-80298.3 89638.7 7789.4) heading 32.5, each kick "0.10 of it", the muzzle 0.2 units higher over the burst against 1.7 for the burst in the hand at 11.5 s; the click let go, back in the hand after 0.21 s; latched again; the hand 30 cm back: "the palm 21.0 units from the rested gun's", let go. The still at 16.6 s shows the muzzle where it latched and the stock swung right with the hand |
| `bip12` | `bip6` on the final build (`bip6` ran before a click that let go stopped also counting as a click with nothing under) | the same numbers: latched at (-80299.3 89637.7 7788.9), heading 45.0 to 26.1 with the palm 3.0 off, the shot from (-80299.2 89637.7 7790.7) heading 26.1, the kick 0.40 degrees, back in the hand after 0.20 s, latched again, let go at the palm 21.0 units; one line for the let-go click |

Not done. ROCK's hands-free rest and its frozen world weapon (above). Walls side-on: the rays go only down, so a barrel laid against the side of a wall or a door frame doesn't rest. Left-handed is the same code by the gun hand, not run. Melee weapons have no muzzle and never rest (`gun` is a muzzle and drawn). With `[Quick] bEnabled=1` on the right stick, the bipod has the click only while the barrel rests or is latched; not run with the menu on. While it rests the gun hand's lone click doesn't sneak or reach anything else; both clicks together are still NGVR's hold. The kick goes back from `fBipodRecoil` to all of it the frame it lets go, not over `fBipodReturnSeconds`. A tree log won't show the rested gun: the rest log's numbers and `bLogShots`' drawn muzzle are where to look.


**A bare body.** It's `hknpWorld::CreateBody` and `CreateMotion` called raw, since CommonLib's wrappers return a reference to their own local. `m_userData` is 0, so `bhkNPCollisionObject::Getbhk` returns null for it, and game code that doesn't check could crash on a contact. Nothing has crashed yet, with bears. ROCK wraps its bodies in `bhkPhysicsSystem` and `bhkNPCollisionObject`; that's the route if a crash shows it's needed (IDs: 2278008, 2277912, `AddToWorld` virtual 0x2E).

**World changes.** Interiors have their own world. The old world is held by `hkRefPtr`, so its bodies can still be destroyed after the player leaves it. `destroyBodies` has no Address Library ID: `DestroyBody` reads the call at 2255985 + 0xBD and checks the byte is 0xE8.

**Loads.** A load keeps the same world object, the same address, and rebuilds its slots: hands that were bodies 3451 and 3452 come back as 66 and 67. So a body id means nothing across a load. `OnLoadStarting` (F4SE's PreLoadGame) destroys the bodies before the load touches them, and none are made until PostLoadGame or NewGame. `StillOurs` checks id, shape and filter on the slot every frame, as a second line for whatever else might empty a world.

**Nothing touches the scene during a load.** `g_gameLoading` in `GameState.h` runs from PreLoadGame to PostLoadGame. The load thread frees the player's 3D while the render thread carries on presenting a loading screen, so `body::Update` and `hands::Update` return at once. Without this, 4 of 6 runs of `save X; load X` died, in the body code: the cached face node had been freed (`SetAppCulled` on an object with no vtable). A skeleton is now known by address and bone count, because a load can put another kind at the same address, and the face is looked up each frame, never kept.

**Licence.** This is ROCK's design and none of its code. See PLAN section 2: ROCK is GPL-3.0-only, FRIK reads as version 3 only, so the released whole is GPL-3.0.

### Grabbing (phase 6, `Grab.cpp`, `GrabLogic.h`, `[Grab]`, `tools/t/gb.sh`)

The grip picks up a loose thing near the hand, and letting go throws it. With nothing in reach, what the hand points at flies to it while the grip's held. All tested with faked controllers: throw strength, reach and how the hold feels are for the headset.

**How it holds.** The thing stays the dynamic body it is, and each frame gets the velocity that takes it to where the hand wants it. So it still stops at walls and pushes what it meets. A keyframed body has infinite mass and would go through both, and ROCK's motor constraint on a proxy body wasn't needed. Velocity goes to the centre of mass (`Servo`), since Havok spins a body about that and the origin can be elsewhere.

Letting go sets the velocity either way: the thing's average over `fThrowSeconds` for a throw, nothing for a drop. What it was last told may be the top speed, pressing it into the floor.

**Not fighting the hand.** `bhkCollisionFilter`'s pair test at 0x141887d50 reads: bit 14 on either filter means never; a system group of 0 on either means always; the same group means no, apart from ragdoll parts; otherwise the layer matrix. So a held thing takes the player's group, which keeps it off both hand capsules, the weapon capsule and the player's own capsule, while it still hits the world. It gets its own filter back `fLeaveSeconds` after it's let go, so it doesn't start inside the hand and get batted away.

**What can be taken.** Not an actor, under `fMostKg`, and not static. Presets run past what CommonLib names: loose clutter reads 5, and all of it did in Sanctuary, Red Rocket and Vault 81, for both MISC and MSTT. Keyframed (2) and frozen (3) are for things that can go in a pocket, woken with `SetMotionType`. No such thing has come up, so that path hasn't run.

`hknpMotion` isn't in CommonLib. Its offsets are from ROCK, which read them from FO4VR's reflection table, and they check out here: the centre of mass sits on the body, the inverse mass at +0x26 gives a teddy bear 1 kg and a 36-unit crate 45 kg. The w of the first vector isn't a factor to multiply by, despite the name: it read 108 on a bear.

**Which body.** A body id is only a slot in its own world, and `BodyIdOf` checks the object's system is in the world being read (bhkPhysicsSystem +0x18, then +0x18, as 0x141883ec0 does). A door or a coc has no PreLoadGame, so `g_gameLoading` doesn't cover them, and `Update` stops looking while `LoadingMenu` is up.

**One hang, not reproduced.** One run of `coc Vault81Entry` stopped dead, with its log ending at the console line and no crash reported. The likeliest cause was lock order. `ForEachReferenceInRange` runs its callback under the cell's lock, the callback read motions, and `AccessMotion` takes the world's lock, while a cell being attached can hold the second and want the first. The search now collects references and body ids under the cell's lock and reads motions after it's returned. Five runs of a `coc` into the vault since were clean, but one failure in an unknown number of runs doesn't make that proof.

**Its cost.** Boston Common with a search every 6 frames for each hand: on 8.71, 8.74, 8.71; off 8.76, 8.68, 8.75; on again 8.68, 8.78, 8.77 ms a frame. Nothing to tell apart.

**The grip's press.** `OwnsGrip` tells `Input.cpp` to keep the press from the game. It has to know before the press, or the game would see the first frame of it, so each hand looks for something every `iScanFrames`. The rest of the time the grip does what `[Input]` says, which for the left grip is nothing by default. A left hand on a gun's barrel is the two-handed grip, which wins. A right hand with a weapon out doesn't grab.

**Proof.** Six teddy bears, in the log (`physics: form` for all six, `grab:` for the held one):

| Run | Input | Result |
|---|---|---|
| `gb3` | Up 0.3 m | up 21.0 units, which is 0.3 x 70 |
| `gb3` | Right 0.4 m | 28.0 units along the right, height unchanged |
| `gb3` | Held still | 0.02 units from where it's wanted |
| `gb3` | 2 m/s forward, grip released | 118 units a second, lands ahead. The five others move under 0.1 unit |
| `gb9` | A touch at the default 14 units of reach | taken from 3.1 units, seen in the picture in both eyes |
| `gb5` | `bEnabled=0`, same hand | not taken, only pushed |
| `gc2`, `gc7` | Hand 24 units below the ground | the bear stays on the ground, within 0.2 units in height |
| `gc2`, `gc7` | Hand 122 units below it | dropped after 0.40 s, as set |
| `gc3` | Left hand takes it from the right | keeps the filter it first had, and gets it back after letting go |
| `gc6` | Pointed at from 112 units | there in 0.22 s, which is 500 units a second, then follows the hand. Seen in the fist |

After `gc2`'s drop, before velocity was set on a drop, the bear shot 77 units across the ground. Set to nothing it still moved 27 units, being pushed out of the ground.

**Weight.** Anything heavier than `fLightKg` (10) follows the hand at that much less of the top speed, in proportion to its mass, never under `fHeavyLeast` (0.25) of it, and turns that much slower too (`HeavyShare`, tested). So 20 kg follows at half speed and 40 kg at a quarter. A pull keeps its own speed, or a heavy one would run out of time before it arrived. `fLightKg=0` leaves weight out. Waving the hand 0.5 m side to side ten times a second, about 5 m/s (`tools/t/wt.sh`), sampled over the middle 2.6 s:

| Run | Held | How far it trails the hand |
|---|---|---|
| `wt1` | Sanctuary's 45 kg crate, capped at 250 units a second | median 18 units, never caught up in 14 samples |
| `wt0` | The same crate, `fLightKg=0`, 1000 units a second | median 0.07 units, caught up in 8 of 14 |
| `wt2` | A 1 kg bear | median 0.25 units, caught up in 9 of 14 |

How heavy should feel is for the headset.

**The marker.** A dot on what a press of the grip would take, in reach or to be pulled, so you can tell which of several it is (`bMarker`, `fMarkerDegrees`, `fMarkerRed` to `fMarkerAlpha`; on by default, cyan, 0.6 degrees). The look that already runs every `iScanFrames` publishes the candidate's centre of mass in the game's world. Hands turns it into tracking space on the render thread the way it does the sight, and `Sight.cpp` draws it with the sight's dot code, over the picture, so nothing hides it. It goes when the hand holds something, is busy or untracked, or the grip's down. Out of first person, or on any other early return from Hands, neither the sight nor the markers are drawn; before this, the last beam would have hung where it was.

| Run | Input | Result |
|---|---|---|
| `mk7` | One bear 2 m ahead and 1.4 m left, the reach opened to 300 units, no press | a cyan dot on the bear's chest in both eyes, at (151,528) and (83,528) at 800 px: 68 px apart, the 56 px the frusta give plus the parallax at 2.5 m |
| `mk6` | The same, `bMarker=0` | no cyan pixels |
| `mk3` | Bears at the feet, looking 80 degrees down | the dot over the player's own body, 12 degrees below the middle as predicted, 72 px apart at 1.4 m |
| `mk2` | The same, `bMarker=0` | no cyan pixels |

**The highlight** (`bHighlight`, default 0, `fHighlightRed`, `fHighlightGreen`, `fHighlightBlue`, `fHighlightIntensity`; `Highlight.cpp`, `HighlightLogic.h`, 2026-11-10). What a press would take is also lit with the game's own VATS highlight, the outline and tint VATS and the workshop draw, blue by default as ROCK's. Ported from ROCK's `VatsSelectionHighlight.cpp` (GPL-3.0-only, so `Highlight.cpp` is too): a `VatsEffectTarget` built from the thing's 3D and put in the game's target list, the effect turned on with `enable(false, true)`, the override colour saved first and put back after only while it's still ours. Two changes from ROCK. Stopping takes only ours out and turns the effect off only when the list is then empty; ROCK's last stop empties the list, the game's targets too. And nothing's lit while the game has targets of its own, in workshop mode or in VATS.

The game's functions were found from ROCK's FO4VR IDs through the original game's Address Library, which puts them in a row just after `ScreenSplatter::Clear`. CommonLibF4 maps that function OG 0x1401e4ee0 to 0x1403764d0 here, and the same row is at 0x140378880 to 0x140379300, in the same order and with the same 0x80 between `enable` and `disable`. Each is checked against what it does, and each has a 1.11.240 Address Library ID: the ctor 2194796, dtor 2194797, `enable` 2194803, `disable` 2194804, `add` 2194806, `remove` 2194808, the colour setter 2317986. The globals: the list 4797095 with its count at 4797097; the override's on byte 2712810 and its colour 2712811, both read by `ImageSpaceEffectVatsTarget::UpdateParams` (CommonLibF4 2317983). The setter raises each channel to 2.2 before storing it. The target is allocated through the game's `MemoryManager`, which the game's own release frees it to. At start-up the code is checked to reach those globals where it should (eight instructions), so a wrong ID turns the highlight off rather than writing to the wrong place.

| Run | Input | Result |
|---|---|---|
| `gh1` | `mk7`'s bear, `bMarker=0`, `bHighlight=1` | the bear tinted and outlined blue in both eyes: 1048 blue pixels left, 1016 right, their middles 68.6 px apart (`mk7`'s dot: 68) |
| `gh2` | The same, `bHighlight=0` | no blue pixels in either eye |
| `gh3` | `gh1`, then moved 1000 units away at 9 s, back at 13 s, `StartWorkshop` at 17 s | lit; unlit, "the effect off, the colour put back"; lit again; at the workshop the game empties the list, so ours was let go, then lit again in workshop mode (1037 and 632 blue pixels at 25 s), the workshop's pointer elsewhere |
| `gh4` | `gh3` with `bHighlight=0` | no blue pixels |
| `gh5` | `gh3` after the fix: nothing lit in workshop mode or VATS | unlit at the workshop's start, "the effect off, the colour put back", not lit again; no blue pixels at 25 s |
| `gh6` | `gh5`, then A pressed at 20 to 28 s: the tutorial shut, a Floor and Roof picked to place | the workshop's own green outline on the preview at 30 s: 17999 green pixels left, 14768 right; the bear unlit |
| `gh7` | `gh6` with `bHighlight=0` | 17984 and 14755: the workshop's outline the same after ours was on and off |
| `gh8` | `gh6` after a second fix: the effect isn't turned off when the game took ours out itself, nor in workshop mode or VATS | at the workshop's start "the effect left to the game, the colour put back"; the outline 17975 and 14756 |

Before gh8, the game emptying the list at the workshop's start was followed by our `disable(false)`, turning off the active byte the workshop had just set; the workshop set it again when it picked something, so gh6 still showed its outline. VATS may set it only once, on entering. So if VATS shows no highlight with `bHighlight=1`, the first suspect is any remaining path to `disable` while VATS is open.

Not tried: VATS (its menu's check is read, not run), and the headset.

**The highlight in the right eye, and the ghost over it (play-test item 2c, 2026-11-10).** The user's F10s of the workshop with borrowing on: the red outline on the bed in the left eye only, and "a weird outline of the bed" in the tree above it in the right eye. Two faults, one cause.

The highlight draws what it lights into a mask at the end of each eye's world, and its image-space outline reads that mask. `ImageSpaceEffectVatsTarget`'s Setup (slot 3 of vtable 0x142914550, 0x1421db0c0) passes 15 as its input target. The pixel trace (`sPixelTrace` mode 2, every target at the pixel scaled to its size) shows the draw into it: left eye draw 2838 in gh14, 3324 indices, into a 1304x736 RGBA8 target with the eye's 1307x1307 main depth bound. Logical target 15 (CommonLibF4's `kMenuBackground`) was in `sWindowSizeTargets` with the UI's layers since fe78cef, by assumption; only 63 was bisected. So the mask stayed at the window's size while the depth went to the eye's, and the lit thing's depth went in squashed toward the top of the eye. Borrowing read that phantom as real: the left pixels there moved by its near disparity, and the right eye drew for itself the holes left, in the phantom's shape. Its own pixels there differ a little from the borrowed ones round them, so the shape shows: the bed's outline in the tree. And the right eye's world draws skip borrowed pixels, the mask's draw with them, so its outline was missing.

The fixes: target 15 out of `sWindowSizeTargets` (the mask at the eye's size), and `[Stereo] bBorrowHighlight`: `KeepLeft` keeps the left eye's mask, and `FinishRight` puts it into every borrowed pixel from where the left eye saw it, nearest texel, as the motion vectors. The log names the slot: logical 15 is slot 16, 1307x1307, format 28. Runs on the user's INI, `shots/work/ghb.sh` (the bear lit by `[Grab] bHighlight`, then a Floor and Roof preview in workshop mode); counts are per 800-pixel still, blue on the bear at 14 s and green on the preview at 32 s (`lit.py`):

| Run | Borrowing | Target 15 | `bBorrowHighlight` | Bear blue L/R | Preview green L/R | Own pixels above the roof |
|---|---|---|---|---|---|---|
| `gh9` | on | window | - | 486/0 | 14001/132 | |
| `gh10` | off | window | - | 444/436 | 14005/13919 | |
| `gh11` | on, `bBorrowShowMask` | window | - | | | 2440 (1750 before the preview) |
| `gh17` | on, `bBorrowShowMask` | eye | 0 | | | 1795 |
| `gh18` | on | eye | 1 | 490/474 | 16025/16076 | |
| `gh19` | off | eye | - | 472/450 | 16062/15985 | |

- gh18's right eye against gh19's, by intersection over union of the lit pixels: the preview 0.97, the bear 0.72 to 0.74. The left eye, which borrowing doesn't touch, gives 0.98 to 0.99 and 0.77 between the same two runs, so that's run-to-run. By eye, no doubled outline and no seam.
- The outline is about 15% more pixels with the mask at the eye's size, in both eyes, borrowing or not. The squashed draw also tested depth in the wrong place before.
- In gh11 the holes above the roof look like posts: the preview's posts, squashed up. In gh17 they're gone and the box is back to its count before the preview.
- Menus with target 15 at the eye's size: the pause menu and the Pip-Boy look the same as with it at the window's size (`shots/work/mbg.sh`), with the blur behind menus off (`mbg1`, `mbg2`) and on (`mbg3`, `mbg4`). Every still is within the wind's 3 to 4 of the other run's, menus or none; the blur shows in `mbg4`'s pause menu.
- So the repo's `sWindowSizeTargets` is now `16,17,18,63`, and `bBorrowHighlight` is 0 in the repo, on in the user's INI. Not seen in the headset; VATS not run.

**Putting things away.** Let go of a held thing behind the shoulder and it goes into the inventory (`bStash`, `fStashForwardCm`, `fStashBelowCm`, `fStashSideCm`). The zone is measured from the headset along its own axes, as the reload's shoulder is (`FromHeadCm`), and a light tap says when letting go would put the thing away. It goes in through the game's own activation, so the message, the sound, scripts and whether it's theft are the game's. That's `TESObjectREFR::ActivateRef`, ID 2201147, 0x1405144b0. Its seven arguments match CommonLib's, and it calls the base object's `LoopingActivate` and `Activate`, slots 0x3F and 0x40. The count passed is the stack's own, from the game's reader at ID 2190227, 0x1402800f0, which returns 1 when there's no count and otherwise the 16 bits at +0x18 of extra data 0x24, as ROCK also reads it. The game's own activation passes that count at 0x140e00974. Passing 1, as many of its other callers do, took one round of a dropped stack of 20 and deleted the rest. The thing's own filter goes back before the activation, since its body goes with its 3D.

Only things to carry go in: MISC, WEAP, ARMO, AMMO, ALCH, BOOK, KEYM, NOTE and INGR, playable, and not a book that can't be taken. Anything else drops as before, with the reason in the log.

| Run | Input | Result |
|---|---|---|
| `st1`, `st3` | A teddy bear let go 15 cm behind and 20 cm right of the head | put away, 0 carried and then 1, the reference deleted |
| `st0` | The same bear let go in front | dropped as before |
| `st2` | 20 rounds of 10mm dropped as one stack, with a count of 1 passed | 1 carried, the reference deleted: 19 lost. Since fixed |
| `st4` | The same, with the stack's count | 20 put away, 0 carried and then 20 |
| `st5` | The same, let go in front | dropped as before |
| `st6` | A 45 kg crate (MSTT, taken with `fMostKg=100`) let go behind the shoulder | "can't be put away: not a thing to carry", dropped |
| `st7` | A bear put away, with the cell's references listed every 2 s | six bears in the cell before, the held one at the shoulder; five after, that one gone |

**A flick pulls it (`iPullMode`, `fFlickMetresPerSecond`, `fFlickSeconds`, `fPullArcShare`; 2026-11-09; repo 1, the old pull).** The user asked to port ROCK's "gravity gloves". ROCK's `iFarGrabMode=2` (its Higgs-style pull, `FarPullGesturePolicy.h` and the pull flight in `GrabCore.h`, GPL-3.0-only) is the idea; none of its code, row in `docs/UPSTREAM.tsv`. With `iPullMode=2`, a grip press that would pull something locks onto it instead (`Locked`). The dot stays on it and a light tap says it's locked. While the grip is held, each frame takes the hand's place in tracking space (`Recent`), and its average velocity over `fFlickSeconds` toward the headset (`TowardHead`). Once that's over `fFlickMetresPerSecond` (1.2, ROCK's figure), it's pulled (`StepFlick`). Letting go first, or the thing going, ends the lock with nothing pulled. Tracking space doesn't move with the stick, so stick movement isn't a flick. A real step back moves the hand toward where the head was and can be one. ROCK rotates the controller's reported velocity into the headset's axes; NGVR differences the places, and the dot product makes the axes not matter.

The pull goes in an arc: the servo is sent each frame to a point on a parabola from where the thing was to where the hand wants it (`ArcPoint`), peaking `fPullArcShare` (0.25) of the distance above the straight line. It takes the arc's length at `fPullMostUnitsPerSecond` (`ArcSeconds`). The end of the arc is where the hand is now, so it follows a hand that moves, and the servo may go twice that speed to keep up. ROCK throws it instead (a launch velocity, then Havok's gravity, caught near the hand); the servo keeps NGVR's walls and arrival as they were. `fPullSeconds` counts from the end of the arc. `bLog` logs every frame of the arc: where it's wanted, where Havok has the body, and how far above the straight line that is.

`tools/t/gb.sh` with `REACH=1`, `Grab.fPullDegrees=25` and gc6's path: hand down at a bear 112 units off, grip at 13 s, hand toward the face (0,-.2,-.1) at 14.5 s, out to the right at 16 s, let go at 18 s:

| Run | Mode, input | Result |
|---|---|---|
| `gflick1` | 2, flick | Locked at 13.0 s; nothing for 1.5 s; the flick read 1.82 m/s (1.79 by hand); arrived in 0.28 s of a 0.30 s arc; then followed the hand right |
| `gflick1` | The arc, from Havok's body places | 32.2 units above the straight line at its middle (0.50 along); 15 units at 0.87 along. A quarter of the 129 units from the bear to where the hand wanted it is 32 |
| `gflick2` | 2, no flick, the same sideways move at 16 s | Nothing pulled: "let go ... unpulled; the fastest toward the head was 0.00 m/s". All six bears where they were from 15 s to 29 s. The still at 17 s has the bear on the ground with the dot on it |
| `gflick3` | 1, the flick input | The old pull: at the press, there in 0.22 s (as `gc6`), no lock or arc lines. The still at 17 s has the bear in the right hand |
| `gflick4` | 2, flick, still at 17 s | Locked, flicked at 1.85 m/s, there in 0.28 s, 31.8 units above the line at most. The still has the bear in the right hand, as `gflick3`'s |

The still in `gflick1` at 15.5 s has the bear at the hand, with the forearm across the view: the flick leaves the hand 10 cm in front of the face. How hard a flick should be is for the headset.

**Alyx's gravity gloves (`iPullMode=3`, `fPullCatch*`, `fPullAim*`, `bPullCatchHeld`, `bFlickUp`, `bFlickAway`, `bPullLetKeepsSpeed`; 2026-11-17; repo mode 1, flicks off, `bPullLetKeepsSpeed` on).** The user, 2026-11-17: "the gravity gloves are still too unreliable. Ideally it should a) have quite a large area of activation from the palm, and b) work like Alyx with the two-stage flick up, release grab and it doesn't fall straight down but keeps its vector, then a second grab pulls it into the hand". Their 2026-11-15 log (`iPullMode=2`, `sPullFrom=palm`, `fPullDegrees=6`, `fPullRadiusUnits=21`) had three failures. 8 presses found nothing. 7 of 10 locks were let go unpulled, the fastest toward the head 0.46 to 1.13 m/s against the 1.2 needed. 2 of 3 flicks dropped "at 0 units a second" when the grip was let go mid-pull, because `Let` gave a thing still being pulled no velocity.

HIGGS's pull is the idea: `State::Pulled` in `src/hand.cpp`, with `widePullGrabRadius`, `triggerPressedLeewayTime`, `pullApplyVelocityTime`, `pullTrackHandTime`, `pullDestinationZOffset` and `pulledExpireTime` (GPL-3.0). Its velocity formula is ported into `HiggsLogic.h` (`PullVelocity`, tested), with rows in `docs/UPSTREAM.tsv`.

With `iPullMode=3` the press locks as in mode 2. The flick (`Launch`) wakes the thing and puts it in the player's collision group. It gives it the velocity that brings it to the palm in HIGGS's time for its distance: across, the gap over the time; up, the climb over the time plus half of g t. That's set again each frame for `fPullAimSeconds` (0.2) with what's left of the time, aimed at the palm as it moves for `fPullAimTrackSeconds` (0.1), `fPullAimAboveUnits` (0.7) above it. Then it flies under gravity on its own, whatever the grip does (`g_launched`, `StepLaunched`).

A grip press with the palm within `fPullCatchUnits` (63, HIGGS's 0.9 m) of it catches it (`Catchable`), and so does a press up to `fPullCatchLeewaySeconds` (0.3) before it gets there. It's then taken as a pull that lasts `fPullCatchSeconds` (0.1). A press while the hand's own thing is still in flight, or on any thing in flight, locks nothing new and waits for the catch. Not caught, it flies past and lands, and its collision filter comes back `fPullCatchAfterSeconds` (1) after its flight would have ended. While it's catchable the dot is on it: `alx2`'s still at 15.0 s, grip up, has the bear lit in the air, and `alx1`'s, caught, has it plain. `bPullCatchHeld` (off) lets the flicking hand's grip, held from the flick, catch it.

`bFlickUp` (repo off) adds the hand's upward speed in tracking space. `bFlickAway` (repo off) adds its speed away from the locked thing, HIGGS's direction (`controllerSpeedTowardsHand`): the tracking velocity is turned into the game's axes and laid on the line from the thing's centre to the palm. `FlickSpeed` takes the fastest that's on. The unpulled and flicked lines give all three. `bFlickUndamped` (repo on, a fix): the user INI has `[Hands] bHandDamping=1`, which keeps 60 % of last frame's place each frame, lagging a quick move and taking off its peak. `SteadyHands` now keeps each controller's own place in `Controller::rawPos`, and the flick reads that. It's about a tenth (`fud1`/`fud2`), so it explains at most the user's two readings of 1.13, not the five under 0.75. `bPullLetKeepsSpeed` (repo on, a fix, any mode): a thing let go while it's being pulled keeps its body's velocity and spin.

`gb.sh`'s flick path: Sanctuary, six teddy bears, `fPullDegrees=25`, `fReachUnits=1`, grip at 13 s, the hand toward the face at 14.5 s. "pointer" runs aim the pointer at a bear about 116 units off. "palm" runs use `sPullFrom=palm` with 25 and 35, the right palm turned down at the bear by the feet, and the hand going 0.15 m up and 0.1 m forward:

| Run | Settings, input | Result | |
|---|---|---|---|
| `alx1` | 3, pointer; let go at 14.6, pressed at 14.9 | Sent from 144 units, a 0.61 s flight; caught 19.7 units from the palm 0.38 s after the flick; in the hand 0.38 s later (before `fPullCatchSeconds`). The still at 15.5 s has the bear at the hand | measured |
| `alx2` | 3, pointer; let go at 14.6 | Came to 0.0 units of the palm (inside its radius) at 0.57 s, flew on past; filter back at 1.61 s. The still at 15.0 s has the bear in the air, gone from view at 15.5 | measured |
| `alxf2` | 3, pointer, walked back 0.8 s first | Sent from 357 units, a 0.70 s flight; 0.0 units of the palm at 0.68 s; not caught | measured |
| `alx7` | 3, pointer; pressed 0.1 s into the flight | "pressed while the flicked ... is on its way", 100 units off; caught at 62.5 units 0.12 s after the press, in the hand 0.10 s later | measured |
| `alx8` | `alx7` with `fPullCatchLeewaySeconds=0` | Not caught, flew past | measured |
| `alx9` / `alx10` | 3, grip held through, `bPullCatchHeld` 1 / 0 | Caught at 61.2 units, 0.21 s after the flick / not caught | measured |
| `alxf3` / `alxf4` | 3, pointer, far; pressed 0.48 s into the flight with another bear on the line | Before: that bear locked mid-flight. After: the press waits; caught 0.07 s later | measured |
| `alx3` / `alx4` | 2, let go 0.1 s into the pull, `bPullLetKeepsSpeed` 0 / 1 | "at 0 units a second", nothing in view at 15 s / "at 373 units a second", the bear in the air before the face at 15 s | measured |
| `alx5` / `alx6` | 3, the hand 0.15 m straight up, `bFlickUp` 0 / 1 | Unpulled, toward the head 0.69 m/s, up 1.53 / flicked at up 1.25, caught | measured |
| `apl2` / `apl3` / `apl4` | 3, palm, both off / `bFlickAway` only / `bFlickUp` only | Unpulled (toward 0.04, up 0.81, away 1.72) / flicked at away 1.36 / unpulled (up 0.79) | measured |
| `apl1` | 3, palm, both on; let go at 14.55, palm turned away and pressed at 14.62 | Locked at 162 units, flicked at away 1.24, the press waited; caught 0.15 s later | measured |
| `fud1` / `fud2` | 3, palm, the user INI with flicks off (never pulled), `bFlickUndamped` 0 / 1 | Fastest up 1.49, away 3.15 / up 1.67, away 3.43 | measured |
| `lhc1` | 3, pointer; the left hand locks and flicks, the right hand beside it presses at 0.4 s | The right hand caught it 14.5 units from its palm | measured |
| `apf1` | 3, pointer; let go, pressed again 0.9 s after the flick (the flight was 0.61 s) | Not held for the catch: it had flown past and was 43 units off, so it was caught, inside `fPullCatchAfterSeconds` | measured |
| `alx11` | 3, pointer; `alx2`, then pressed 1.3 s after the flick (a 0.60 s flight) and flicked again | A fresh lock on another bear and a second launch while the first's filter was still away; each body's filter came back at its own value, 0x56e0004 and 0x56f0004 | measured |
| `apl5` | the user INI as left (`fFlickSeconds=0.05`) | Locked at 159 units, flicked at away 1.65 (toward 0.04, up 0.78), the press 0.11 s in waited; caught at 61.4 units 0.12 s later, in the hand 0.10 s after that | measured |

The palm's cone, on the same six bears in the same places: nine presses with the right palm turned down at yaw -20, 0 and 20 and pitch -10, -30 and -50 (`palm-sweep.txt`), `sPullFrom=palm`, `iPullMode=3`:

| Run | `fPullDegrees`, `fPullRadiusUnits` | Presses that found a bear | |
|---|---|---|---|
| `pcn1` | 6, 21 (the user's) | 0 of 9. The nearest bear by angle was 14 to 45 degrees off, 38 to 112 units off the line | measured |
| `pcn2` | 25, 35 | 5 of 9, at 11.7 to 21.2 degrees and 33 to 59 units off the line. The 4 misses had the nearest bear 27 to 44 degrees off | measured |

HIGGS measures its 0.3 m from the thing's surface (a sphere cast); NGVR measures from its centre, so NGVR's 21 units is tighter than HIGGS's. The user INI now has `iPullMode=3`, `bFlickUp=1`, `bFlickAway=1`, 25 degrees and 35 units, and `fFlickSeconds=0.05` (the flick's speed nearer its peak; HIGGS reads the controller's own velocity). The fake hand's moves are one-frame jumps; the speeds that crept up to 1.2 in the early runs were `bHandDamping` easing them, not the fake input. How fast a real flick reads is untested; 0.05 s and 1.2 m/s are inferred, and the log lines give the user's three speeds. Every crash log these runs left that the logger still kept (it keeps 20: from `alx3` at 22:21 to `apf1` at 23:02) is the known `GetMusicType` quit crash. Parked: trying the next candidates when the best is behind a wall (`shots/work/s1112/pointed-sight-tries.cpp.txt`, a dev key `iPullSightTries`). No user log has "with something in the way", so it explains none of the misses.

**The palm's line tilted toward the fingers (`fPullPalmTiltDegrees`; 2026-11-18; repo 0).** The user's play test of 2026-11-17
(item 75): "the activation angle should be configurable. It feels like I have to tilt my wrist further back than I want to to pick
the object I'm looking at." With `sPullFrom=palm`, the line out of the palm is turned this far from the palm's facing toward the
fingertips, so a hand held out in front, the palm down, points ahead of the feet. With `bLog`, each press logs the palm's facing,
the fingers' way and the tilt. The user INI has 30.

| Run | What happened | |
|---|---|---|
| `ptm35` | 35, the right palm turned down | Palm (-0.02 -0.14 -0.99), fingers (0.84 -0.54 0.06), the line (0.47 -0.42 -0.77): cos 35 of the one plus sin 35 of the other | measured |

**A long thing turns to lie in the fist (`bPullPresents`, `fPresentLongRatio`, `fPresentTiltDegrees`; 2026-11-09; repo off).** The user asked for ROCK's pull presentation. ROCK's idea (its long-axis presentation, `bPullLongAxisPresentationEnabled`, GPL-3.0-only), none of its code, row in `docs/UPSTREAM.tsv`. On a pull, either mode, the thing's long side is found from its base form's bounds (`TESBoundObject::boundData`, `LongSide`): long when the longest side is at least `fPresentLongRatio` (2) times the next. That side, turned as the model is in the world (`NiMatrix3::entry[i]` is model axis i), goes into the body's own axes, so a body that sits off its model's axes still turns the right side. Its turn in the hand then goes from as it was to the least turn that lays the long side along the hand's grip line (`Presented`, `TurnOnto`), either end first. The grip line is the hand bone's z, through the fist, as a gun's grip runs (the gun's z is the hand's z in `HandOnGun`; `GripLine`), leaned `fPresentTiltDegrees` toward the fingers. The turn is spread over the pull's time with a smoothstep, its centre of mass kept at the palm. If it arrives first, the rest goes at once. The angle to the grip line, from Havok's own turn of the body, is on the arrival line and on `bLog`'s lines.

`tools/t/gb.sh` with `ITEM=DEDED` (BottleEmptyWine01, 25 by 6 by 6 units, found in Fallout4.esm by its bounds), `REACH=1`, `fPullDegrees=25`, `iPullMode=1`, gc6's path, a still at 15 s:

| Run | `bPullPresents` | Off the grip line: setting off, mid-flight, arrived, held |  The still |
|---|---|---|---|
| `prs1` | 1 | 43.8, 5.6, 0.4, then 0.0 in every line after | the bottle leans forward through the fist, neck away |
| `prs2` | 0 | 43.8, 43.8, 43.8, 43.8 | the bottle stands as it stood on the ground, mouth up |

Not done: ROCK also rolls a held thing's face to the palm and tilts its line 15 degrees by default; the tilt is here, at 0 until the headset says. Not tried on the left hand, whose grip line is its bone's -z. Not seen in the headset.

**A hold saved for each kind of thing (`bSavedHolds`, `fHoldEaseSeconds`; 2026-11-09; repo off).** The user asked for ROCK's saved grab offsets. ROCK's idea (`SavedGrabOffsetStore`, GPL-3.0-only), none of its code, row in `docs/UPSTREAM.tsv`. Holds live in `Data/F4SE/Plugins/NGVR-Holds.ini`, one section per base form, `plugin|id` as `NGVR-Weapons.ini` keys a weapon (`ObjectHoldsFromText`, `ObjectHoldsText` in `HeldPoseLogic.h`). A hold is a Grip in the hand's controller's axes for the body's origin, as a magazine's is: `sHold` the left hand's, `sHoldRight` the right's, and without `sHoldRight` the right hand takes `sHold` mirrored (`HoldFor`, `PutShownHold`). It's kept apart from the magazine and round keys and from `NGVR-Weapons.ini`, so magpose never sees it. `Hands::ControllerAxesInHand` turns a Grip into the hand bone's axes (`HoldFromGrip`), then units into Havok's metres.

Taking a thing that has a hold, it goes over from where it was taken to the saved hold: in `fHoldEaseSeconds` (0.15) when in reach, over the pull's time when pulled, instead of `bPullPresents`' turn. The way over is a smoothstep, a slerp for the turn and a straight line for the origin. To make one, the adjust mode's chord (both sticks in for `[Hands] fAdjustHoldSeconds`) with a thing in a hand adjusts its hold, before the menu, since the menu would make the hand let go. The grip can be let go: the thing stays in the hand while it's adjusted (`Grab.cpp`'s `adjusting`, and the adjust mode doesn't make that hand busy), and after it ends, till the grip is pressed again (`sticky`). The sticks turn it about the controller's own axes (`TurnedGrip`), not by its angles, as a gun's grip turns: a thing can be held turned any way, and near a yaw of 90 degrees its pitch and roll would turn about one axis. Left A puts it back as it was, right A saves, right B cancels, and losing the thing cancels. With `[Grab] bLog`, each periodic line gives the body's hold in the hand as a Grip, read from Havok's own transform of it, beside the wanted one.

`tools/t/gb.sh` with `ITEM=DEDED` (the wine bottle), `fPullDegrees=25`, `iPullMode=1`, `bPullPresents=0`, the right hand:

| Run | What | Measured |
|---|---|---|
| `hld1` | pulled, chord, grip let go, 2 s right stick x, 2 s right stick y, 1 s left stick y, A, grip pressed and let go | held with the grip let go from 17.5 s to 26 s, through the adjust and after it; the sticks then changed the angles themselves, before `TurnedGrip`: yaw -51.91 to -81.89, pitch -86.49 to -56.45, up -0.2358 to -0.2059 m; saved as `sHold=-56.45,81.89,-89.59,-0.0060,-0.2059,-0.0782`, the right hand's mirrored; let go when the grip was pressed and let go again |
| `hld2` | the next load, the same bottle pulled, `bSavedHolds=1` | "takes ... to its saved hold -56.45,-81.89,89.59,0.0060,-0.2059,-0.0782, the left hand's mirrored, over 0.22 s"; held as `-56.45,-81.89,89.59,0.0060,-0.2061,-0.0782` from then on; the still matches `hld1`'s after the adjust |
| `hld3` | the same, `bSavedHolds=0` | no hold read; the bottle upright in the hand, as pulled in `hld1` before its adjust |
| `hld4` | taken in reach, `fReachUnits` 300 | in its saved hold after 0.15 s, held as saved; chord, 1 s right stick, B: "Hold unchanged", back to `-56.45,-81.89,89.59`, the file's bytes as before |
| `hld5` | the same after `TurnedGrip`: 2 s right stick x, 2 s right stick y, B | from the saved hold at a yaw of 82 degrees, 29.96 degrees about the controller's -y, then 30.00 about its x: the turn between the logged Grips, worked out from their matrices |

`hld4` showed what `TurnedGrip` is for: the sticks then changed the angles themselves, and the yaw went past 90 degrees. Not done: the other hand drops what it holds while one hand's thing is adjusted, as it does for a gun's grip. Fingers don't shape to the hold. Not tried on the left hand, or a thing saved with the right hand then taken with the left. A thing whose body origin isn't where its model's is turns about the body's. Not seen in the headset.

**The trigger equips a weapon or armour held (`bTriggerEquips`; 2026-11-09; repo off).** The user asked for ROCK's grab-to-equip. ROCK's idea (its trigger equip of a held loose weapon, `heldWeaponTriggerEquipIntents` in `GrabInput.cpp`, GPL-3.0-only), none of its code, row in `docs/UPSTREAM.tsv`. ROCK does it for weapons; armour is NGVR's. Holding a loose weapon or armour that the stash would take (`Equippable`: `Unstashable` says nothing against it, and it's a WEAP or ARMO), a press of that hand's trigger puts it in the inventory with the stash's own activation (`Stash`), so the message, the sound, scripts and stealing are the game's. Then it's equipped with the call the quick menu's Toggle uses, `ActorEquipManager::EquipObject`, on the stack it went to: the player's stacks of that base are read before and after (`StacksOf`), and it's the one that's new, or else the one that grew. What `EquipObject` answers isn't whether it happened (Quick.cpp), so half a second later the stacks are read again and the log says how many are equipped. While the hand holds such a thing, `grab::OwnsTrigger` keeps its trigger from the game (`Input.cpp`, the button and the analogue axis), and after an equip it keeps it till the trigger's let go, so a gun just drawn doesn't fire on the press that drew it.

`tools/t/gb.sh` with one thing placed, taken in reach (`fReachUnits` 300), the right hand. Taken in reach, a thing is held where it was, so the 10mm sat 82 units below the hand and out of the stills. `teq2`, a pull of it, missed: it lay straight below the hand, the grip then went to the game and drew the fists, and the run says nothing about the equip.

| Run | What | Measured |
|---|---|---|
| `teq1` | 10mm (4822), grip, trigger at 16 s | put away, 0 carried then 1; "equips base 00004822 '10mm', stack 0 of 1, with its own instance (answered true)"; read back 0.5 s later, 1 equipped; at 19.5 s weapon state 3, drawn, the 10mm in the right hand in the still |
| `teq3` | the same with 50 rounds of 10mm carried; the trigger held from 16 s to 18 s, pressed again at 20 s | equipped at 16 s, the gun's parts read 0.58 s after; no shot while the trigger stayed down; "fired" at 20 s, on the new press |
| `teq4` | `teq3` with `bTriggerEquips=0` | no equip; the 10mm held till the grip was let go at 18.5 s; the trigger reached the game, which drew the fists; no shot |
| `teq5` | Baseball Cap (144F04), trigger at 16 s | put away, "equips base 00144F04 'Baseball Cap', stack 0 of 1 (answered true)"; read back, 1 equipped |

Not done: the gun goes to the gun hand whichever hand's trigger took it, where ROCK can equip into either hand. The weapon you had out before is put away as the game does on an equip, not kept in the hand as ROCK's `bKeepPreviousWeaponInHandOnEquip` can. The stash's log line now says "to equip it" for these, built after the runs. Not tried with a weapon that has mods, where the instance matters, or with a stack of identical weapons already carried. Not seen in the headset.

**Food, drink and chems used at the mouth (`bMouthUse`, `fMouthForwardUnits`, `fMouthBelowUnits`, `fMouthRadiusUnits`, `fMouthSeconds`, `fMouthMostSpeed`; 2026-11-09; repo off).** The user asked for ROCK's mouth use. ROCK's idea (its mouth consume, `MouthConsumeDetector.cpp`, GPL-3.0-only) and its numbers as the defaults, none of its code, row in `docs/UPSTREAM.tsv`. The mouth is a point 7 units in front of the headset and 7 below, along the headset's own forward and up (`MouthAt`), so it tilts with the head. The headset's place in the world is `hands::WorldHead`: the camera root, which the controllers are placed from as the head, with the head pose's axes through `TrackToGame`. An ALCH the stash would take (`Edible`) is at the mouth when its model bounds (`TESBoundObject::boundData`, on its 3D's world transform, `BoxGap`) come within 5.5 units of that point. Held there 0.08 s, its bounds' middle moving against the head no faster than 120 units a second (`AtMouth`), it's put in the inventory by the stash's activation and used with the quick menu's use call on the stack it went to (`UseHeld`, as `EquipHeld` finds it). The count is read back half a second later; since `bAidInjects`, 1.5 s later, as a Stimpak only counted a second after its use. Coming to the mouth logs a line, with a half-strength pulse, and so does leaving it; `bLog` adds the distance every 30 frames.

`tools/t/gb.sh` with `ITEM=4835D` (Nuka-Cola, 8 by 8 by 21 units), `REACH=1`, `fPullDegrees=30`, pulled from straight below the hand (`RA0,-50`), the right hand:

| Run | What | Measured |
|---|---|---|
| `mth1` | pulled with the hand 10 cm in front of the head and 30 cm below | at the mouth as it arrived, 4.8 units off: the top of the 30 cm bottle by the chin; used 0.09 s later; read back 0 carried, 1 before the use |
| `mth3` | pulled 45 cm below, then the hand raised 2.5 cm each 0.4 s, 15 cm in front | 18.6, 14.8, 9.9, 6.9 units from the mouth on the way; at the mouth at 5.5 and left the same frame, then at 4.1 with the hand 22.5 cm below the head; used 0.085 s later; read back 0 carried, 1 before |
| `mth4` | `mth3` with `bMouthUse=0` | held at the face till the grip was let go, nothing used; the still at 19.2 s has the can by the face |

Each step of the fake hand is a jump, so the speed read on the step's frame is 300 units a second, over `fMouthMostSpeed`, and the time at the mouth starts on the next. A thing held up to look at by the face will be used, as ROCK's is: `fMouthRadiusUnits` sets how close that is. A Stimpak at the mouth needs a weapon or the fists out, as against the body (below). Not done: ROCK's padding in and out; ROCK keeps poisons out by default, and this doesn't tell them apart; anything but the right hand. Not seen in the headset.

**An injector held against the body is used (`bAidInjects`, `fAidSeconds`, `fAidPointDegrees`, `fAidTorsoTopCm`, `fAidTorsoBottomCm`, `fAidTorsoBackCm`, `fAidTorsoRadiusCm`, `fAidArmCm`, `fAidArmRadiusCm`; 2026-11-09; repo off).** The user asked for ROCK's immersive aid. ROCK's idea, its list and its half second (`ImmersiveAid.cpp`, `ImmersiveAidPolicy.h`, GPL-3.0-only), none of its code, rows in `docs/UPSTREAM.tsv`. ROCK's list is ten forms, all Fallout4.esm's: the Stimpak, Curie's healthpak, Med-X, Calmex, Psycho, Psychobuff, Psychotats, Psycho Jet, and two quest cures, MS19's and MS09's Lorenzo serum (`IsInjector`, by plugin and id, each checked by its editor ID in the esm). ROCK tests the held thing's mesh triangles against capsules on the body's bones, which NGVR doesn't have. Here there are two capsules, tested against the thing's model bounds (`SegmentBoxGap`). The torso hangs straight down from 14 cm behind the eyes, from 20 cm to 100 cm below the headset, 17 cm round; looking straight down there's no telling behind, so it hangs from the eyes. The other forearm runs 25 cm back from that hand along its bone's -x, 5 cm round. The bounds' long side has to point into the capsule within 60 degrees (`IntoAngle`), which is NGVR's, so one held along the body at your side isn't used. Against one for 0.5 s (`HeldFor`), it's put away and used as the mouth's are (`UseHeld`), from a task on the main thread as the quick menu's use is. Coming against a part and leaving it log a line, with a half-strength pulse; `bLog` adds both capsules once and the distance every 30 frames. While this is on, an injector isn't drunk at the mouth (`Edible`).

**The syringe grip.** Taken with no saved hold, and not presented by the pull, an injector turns its long side along the grip line about its centre of mass, over the pull's time or `fHoldEaseSeconds` (`"the syringe grip"` in the log). Which end points down is the end that came down; a saved hold chooses.

**A weapon or the fists out.** The game uses a Stimpak only with a weapon or the fists drawn (`GetWeaponMagicDrawn`). With neither, its use answered false, and 1.5 s later it was still carried and health hadn't moved (`aid4` to `aid6`). It wasn't the thread, as the task changed nothing, nor the read-back's timing. With the 10mm or the fists drawn it was used, though the call still answered false (`aid7`, `aid8`). Med-X and RadAway were used with nothing drawn, and answered true (`aid15`, `aid16`). Curie's healthpak was used with nothing drawn too (`aid19`), though it has the Stimpak's model and both its keywords (184C3D, F4AEB). So it isn't all injectors, it isn't those keywords, and it isn't the Medicine flag, which RadAway has along with 22 other forms in the masters. `NeedsDrawn` is the Stimpak alone. `ReadyToUse` keeps one in the hand and tells the player once, "Draw a weapon or your fists to use the Stimpak", at the mouth as well as against the body. Draw one while it's held there and it's used then.

`tools/t/gb.sh` with `ITEM=23736` (Stimpak, 11 by 24 by 2 units) unless said, `REACH=1`, `fPullDegrees=35`, pulled from straight below the hand (`RA0,-50`), the right hand unless said, health damaged to 35 of 85 first. `R8` at 9 s is the trigger, which draws the fists.

| Run | What | Measured |
|---|---|---|
| `aid1` | `fAidTorsoBackCm=8`, pulled with the hand 30 cm in front | against the torso as it arrived, 1.7 units in, 7 degrees off; the torso's front was too far forward, so 14 cm since |
| `aid2` | the hand then stepped in to 15 cm in front, 50 cm below | 23.3, 21.4, 14.4, 7.4 units from the body on the way; against at 3.0 units in, 51 degrees off; the use went 0.5 s later; nothing drawn, so not used (below) |
| `aid3` | `aid2` with the controller rolled 90 degrees | touching, 1.5 units in, at 66 degrees off for 1.3 s: not against, nothing done; the next step turned it to 57 and 41 degrees, and the use went |
| `aid4` to `aid6` | the hand turned to point the Stimpak in, 8 cm in front, 50 cm below; nothing drawn | used into the torso, "answered false"; read back 1.5 s later still carried, health 35 before and after; the same from the task (`aid5`) and with 4 carried (`aid6`) |
| `aid7` | the left hand, the 10mm equipped and drawn | used, 1 carried then 0, health 35 then 39 |
| `aid8` | the fists drawn | used, 1 then 0, health 35 then 39 |
| `aid9` | `aid4` after the guard | against, "Draw a weapon or your fists to use the Stimpak" on the HUD once, kept in the hand |
| `aid10` | `aid9` with the fists drawn | used into the torso, 1 then 0, health 35 then 39 |
| `aid11` | `aid10` with `bAidInjects=0` | nothing used; held till the grip was let go |
| `aid12` | held across the left forearm, the controller 33 cm left of the head and rolled 90 | against the left forearm, 1.6 units in, 51 degrees off; used, 1 then 0, health 35 then 39 |
| `aid13` | `bMouthUse=1`, `fAidTorsoTopCm=60`; the mouth's `mth3` sweep up to 10 cm below the head | no mouth line; the torso's capsule still reached the Stimpak's tip at 45 cm below; the fists hadn't come out, so told and kept; held to the end |
| `aid14` | `aid13` with `bAidInjects=0`, the trigger held 0.8 s | 30.4 units from the mouth down to 5.6; at the mouth at 4.7; used "at the mouth", 1 then 0, health 35 then 39 |
| `aid15` | `aid14` with Med-X (33779), nothing drawn | at the mouth at 4.6; used, "answered true"; 1 then 0 |
| `aid16` | `aid15` with RadAway (23742), which has the Medicine flag | at the mouth at 4.7; used, "answered true"; 1 then 0 |
| `aid17` | `aid14` with nothing drawn, after `ReadyToUse` | at the mouth at 4.6; "Draw a weapon or your fists to use the Stimpak" 0.08 s later; kept till the grip was let go |
| `aid18` | `aid9` with Med-X, `bAidInjects=1` | in the syringe grip after 0.19 s; against the torso at 2.9 units in, 52 degrees off; used 0.5 s later, "answered true", 1 then 0 |
| `aid19` | `aid18` with Curie's healthpak (19C0D9) | against the torso at 1.2 units in, 52 degrees off; used, "answered true", 1 then 0, health 35 then 70 |

Each step of the fake hand is a jump, so the angle read as it comes against the body is a step's. `aid13` showed that a hand held at the chest touches the torso's capsule whatever `fAidTorsoTopCm` says, as the capsule's rounded top and the syringe's length reach above it. Not done: ROCK takes any part of the body but the hand holding it, and here it's the torso and the other forearm, so not the legs, the neck or the other hand. ROCK's captured Stimpak pose, with its fingers, isn't used: the syringe grip turns it instead, and the fingers don't close on it. Seven of the ten haven't been tried, nor the DLCs' own healing items, which could need a weapon out as the Stimpak does. Not tried with the left hand holding it against the right forearm. Not seen in the headset.

**Fingers close on what's held (`bFingersClose`, `fFingerRadiusUnits`, `fFingerTipUnits`, `fFingersRoundWithin`), and a pulled thing sits in front of the palm (`bPullSeats`, `fSeatUnits`); 2026-11-09; repo off.** The user asked for ROCK's fingers closing on the held thing. ROCK's idea (`GrabFinger.h`, and its close-grab seat, `GrabLocalGraspSolve.h`, GPL-3.0-only), none of its code, rows in `docs/UPSTREAM.tsv`. ROCK closes each finger till it meets a triangle of the held mesh. NGVR reads no meshes, so a finger closes on the thing's model bounds (`TESBoundObject::boundData`), or on a rod when its two short sides are within a fifth of each other, as a can, a bottle or a syringe is round (`ShapeOf`): a capsule along the long side, as thick as the wider short side, its ends inside the box. A box's corner would hold the fingers off a can (`fng4`'s 0.21, 0.17, 0.04, 0.04 on the box's flat face).

Grab keeps the model's bounds on the body as it's taken, and each frame puts them in the hand's frame from the hold the hand wants (`inHand`), not where the thing is, which lags while moving; so they're already where a pull will bring it, and follow the adjust mode. `grab::FingerBox` hands them to the render thread under their own mutex. In `PoseFingers` each finger, thumb too, is walked from open to closed in 24 steps with the bones' own places (`LocalOf`) and FRIK's open and closed turns (`FingerPoints`), and stops at the last step where none of its three bones, 0.6 units round, with a tip 2 units past the last joint, meets the shape (`CurlToTouch`). A bone already in it with the hand open says nothing, as it can't be moved out; with all three in, the finger closes all the way, as it would with nothing held. The controller's fingers count for nothing while it holds, so a thing kept with the grip let go stays wrapped.

The hold puts a pulled thing's centre of mass on the palm point, `fPalmUnits` along the hand's bone and in its plane, so a can lay through the knuckles and every finger started inside it (`fng2`: 0 for all five, an open hand). `bPullSeats` moves a pulled thing with no saved hold, at the take, along the way the palm faces till all its bounds, as they'll end up after the presentation or the syringe grip, are `fSeatUnits` (1.5) off the hand's bone (`SeatDepth`). Which way the palm faces is worked out from FRIK's closed index finger, its first bone's x with the part along the hand taken out (`PalmNormal`): (0, -0.99916, -0.04096) for the right hand, z the other way for the left, in `GrabTests`. Things taken in reach and saved holds aren't moved.

`tools/t/gb.sh` with `REACH=1`, `fPullDegrees=30`, `bPullPresents=1`, pulled from below (`RA0,-50`), the right hand, a still at 16 s. `fng5` to `fng8` hold the hand 20 cm right, 25 cm down and 35 cm ahead, so the palm faces the head's middle and touching reads as touching. The curls are what the log says (inferred: they're NGVR's numbers); the stills are measured.

| Run | What | Curls, thumb to little (inferred) | The still (measured) |
|---|---|---|---|
| `fng2` | Nuka-Cola (8 by 8 by 21), `bFingersClose=1`, the first rule: a finger already in the box stays open | 0, 0, 0, 0, 0 | an open hand under the can |
| `fng3` | the same, a bone in it says nothing | 1, 0.21, 0.17, 0.08, 1 | the back of the hand; the forearm hides the fingers |
| `fng4` | `bPullSeats=1` too, the palm rolled up: "seats it 6.0 units off the palm", the box | 1, 0.21, 0.17, 0.04, 0.04 | the can across, above the palm; the two eyes put it about as far as the hand |
| `fng5` | as `fng4` with the rod, the side view | 1, 0.21, 0.17, 0.12, 0.00, "on a rod 4.0 round" | the can upright against the palm, the fingers across its near side |
| `fng6` | `fng5` with both off | none logged; the grip makes a fist | a fist, the can through the hand |
| `fng7` | `fng5` with Med-X (2 by 32 by 2): "seats it 3.3 units off the palm" | 1, 0.42, 0.38, 0.38, 0.29, "on a rod 1.0 round" | the syringe upright in the hand, the fingers round it |
| `fng8` | `fng5` with `bSavedHolds=1`: the chord, 2 s of the right stick, then B | 1, 0.21, 0.17, 0.12, 0.00, then 1, 0.25, 0.25, 0.25, 0.21 as the can turned, then middle to little 1.00 when their bones started in it; after "Hold unchanged" 1, 0.21, 0.17, 0.12, 0.00 again | no `NGVR-Holds.ini` written |

The thumb read 1 in every run: its arc never met the shape, so it closes all the way, through a can. How the stills place the can against the hand couldn't be checked in numbers: the hand's frame on the render thread is the first-person skeleton's, not the world, and its tree holds the animation's pose when the fingers are posed. Not done: ROCK's ready pose while a thing's on its way, and its saved finger curls per thing; the thumb against the thing; a finger that turns into the thing as the adjust mode turns it closes through it; a thing taken in reach that lies through the hand isn't seated, so a finger whose bones all start in it closes through it. Not tried on the left hand. Not seen in the headset.

**Two hands on one thing (`bTwoHands`, `fTwoHandsBreakUnits`; 2026-11-09; repo off).** The user asked for ROCK's two hands on one loose thing. ROCK's idea (`Hand.cpp`'s `acquirePeerHeldCloseSelection`, `GrabInput.cpp`'s `makeGrabReleaseContext`, GPL-3.0-only), none of its code, rows in `docs/UPSTREAM.tsv`. Before, a press of the other grip in reach of a held thing took it from the first hand, and that's still so with the switch off (`tw1b`, `tw6`). With it on, both hold it (`Join`). ROCK holds it with a constraint for each hand. Here the first hand still drives it alone, to where the two holds together put it (`TwoHandTarget`). Each hold says where on the thing its hand is. The thing turns halfway between what each hold alone would turn it to, then the least more that lays the line between those two places along the line between the hands. The places' middle goes midway between the hands. So each hand keeps its place on it, and hands further apart than their places share the difference. Places nearer than 2 units make no line, and the first hand's hold is all. The second hand drives nothing; further than `fTwoHandsBreakUnits` (20) from its place for `fBreakSeconds`, it comes off (`OffItsPlace`, `LostHold`). As in ROCK, a pull never joins, and one hand letting go is no release: the other keeps it, its hold read again from where it is, so there's no throw and no jump (`KeepAlone`). The first hand's recent movement goes to the second, so a throw from the second has its speed. Not while a hold is adjusted or the thing's still being pulled. With both on, nothing is put away, equipped or used, and the adjust mode won't start (`g_two.on`). Each hand's fingers close on the bounds where the target puts them. `bLog` adds, every 30 frames, the angle between the thing's line and the hands', how far its middle is from theirs, and how far each hand is from its place; they're read from where the body is, not where it's sent.

The places are the hand bones. A thing pulled and seated sits 8 units in front of the first palm, while the second hand's bone, taken in reach, is inside the umbrella's bounds. So the line between the places is 43 degrees off the shaft, and stays so: it's held as a stick is, and the hands turn with it. A run's controllers keep their turn unless told. Turning the pair 90 degrees with the controllers unturned (`tw4`) swung the umbrella about the wrists, out of the right hand's fingers. Rolling both 90 degrees with the line (`tw5`) kept it in them.

`tools/t/gb.sh` with `ITEM=BA2F8` (an umbrella, 11 by 9 by 57 units, 0.5 kg), `REACH=14`, `fPullDegrees=75`, `bPullPresents=1`, `bPullSeats=1`, `bFingersClose=1`. The right hand pulls it from below at 13 s and holds it 20 cm right, 25 down and 35 ahead; the left grip is pressed at 16 s. The log calls the right hand 1 and the left 0. Distances are the log's, read from the body; the stills are measured.

| Run | What | Measured |
|---|---|---|
| `tw1` | control, `fPullDegrees=30` | the pull missed: "nothing there", the umbrella more than 30 degrees off the hand's line |
| `tw1b` | control, the build before, the switch absent | pulled at 47.4 degrees off; the left hand took it from the right; let go at 20 s, it fell at 0 units a second |
| `tw2` | `bTwoHands=1`, the left hand 20 cm under the right, then 20 cm back, then 15 cm right and 5 up; the left lets go at 20 s, the right at 23 s | "takes hold of body 37 too", places 14.6 units apart; line 0.0 degrees off the hands', middle 0.02 units off theirs throughout; each hand 0.02, then 2.8, then 2.0 units off its place; after the left let go the right held it where it was, to 0.1 units |
| `tw3` | the left hand to 30 cm left and 15 cm ahead; the right lets go at 19 s, the left throws at 22 s | each hand 6.45 units off its place, line 0.0 degrees; after the right let go the left held it where it was, to 0.1 units; thrown at 124 units a second, it came down 90 units from where it was held. Still: the umbrella between the hands, reaching neither, as they were 13 units further apart than their places |
| `tw4` | the left hand to 20 cm left of the right, the controllers unturned; 70 cm left at 19 s | each 1.79 units off; still: the umbrella above both hands, the right hand's fingers shut on nothing (all 1); at 19 s 26 units off, "came off body 37: 26 units off its place for 0.40 s", no throw; the right kept it |
| `tw5` | `tw4`'s turn with both controllers rolled 90 degrees | each 0.02 units off; the right hand's curls 0.25, 0.21, 0.17 for index to ring before and after; still: the hook between both hands |
| `tw6` | `tw1b` on the new build, the switch absent | as `tw1b`: the left took it, let go at 20 s, it fell at 0 units a second |
| `tw7` | `tw5` on the final build, with a guard for the first hand losing it unsaid; the right lets go at 19 s, the left at 21 s | each 0.02 units off, line 0.0 degrees; the left held it alone, then let it fall |

The second hand's fingers all read 1 in every run: its bone started inside the umbrella's bounds, so every finger had all three bones in. Not done: palms as the places instead of the bones; seating the second hand; ROCK's two-handed finger poses; a heavy thing needing both hands; anything but the umbrella. Not tried with the left hand holding first. Not seen in the headset.

**Not done.** The highlight (`bHighlight`, above) is off by default till it's been seen in the headset. Nothing's been put away that's owned, so stealing that way is untested. Hands shape to what they hold only with `bFingersClose`, and only to its bounds or a rod. Nothing here changes what's picked up by activating. Bodies, dead or alive, can't be taken. Only the first collision body is driven, so a thing made of several would trail the rest.

### Manual reloads (phase 7, `Reload.cpp`, `ReloadLogic.h`, `[Reload]`, `tools/t/rl.sh`, `rlp.sh`)

Tap right A with nothing to activate and the magazine drops out. A round in the chamber stays. Hold the left grip behind the head or over a shoulder and a fresh magazine is in that hand. Bring it to the gun and it seats. If the chamber was empty, hold the left grip at the slide, draw it back and let go. All with faked controllers: the shoulder zone, the reach to the slide and how it feels are for the headset.

**The rules** are VRReload's (`../fo4-vr-plus/mods/VRReload`, the same author's FO4VR mod), ported whole with their tests. What's new in `ReloadLogic.h` is the shoulder test, the hex lists, the sound table and who owns the left grip. ROCK's weapon parts are replaced by the scene graph: `WeaponMagazine`, `P-Mag` and `WeaponBolt` are found by name under the gun 10 frames after it appears, and their places on the gun are measured then. A gun missing any of them keeps the game's reload.

**Threads**, as Physics does it: the rules, the count and the sounds run on the game's update thread, from `WorldWeapon` and `WorldHand`. The render thread writes the nodes' `local` after the hands are placed (`PoseParts`). It uses Hands' own hand transforms, not the hand bones' nodes: those still follow the animation, which holds a pistol in both hands, so the first held magazine sat by the gun. Since the revolvers (2026-11-08) the render thread also reads the gun's key once per gun, as it measures the parts 10 frames after the gun appears (`KeyOf(EquippedGun(player).form)`), taking the player's equipped-items lock as the game thread does; everything else between the threads still goes through `g_parts` and `g_wanted` under `g_mutex`. `bLearnBreeches` adds `g_learnable` and `g_learnAsk` (atomics, set by the game thread), and `hands::SavedBreech` (under Hands' `g_breechMutex`), read by both.

**The held magazine** (`bHeldInGrip`, on, since 2026-11-07). It used to be turned as the gun is against the right hand and set with its origin on the palm. A mirrored left hand turned it over, and its origin is its top, so it hung upside down beside the hand (`mg0`). Now it takes the gun's frame as the right hand holds the gun by its grip, mirrored into the left hand (`GunInHand(0)`, the inverse of `HandOnGun(0)`), so it stands upright with its rounds up and forward, `fHeldDownUnits` below where the gun's frame would be. The fingers of the hand that isn't the gun's close to at least `fHeldCurl` while it's held, the thumb left to its control (`reload::HoldingMagazine`). Until 2026-11-08 that was always the left hand, so left-handed the right hand holding the magazine stayed open (`PoseFingers` tested `a_side == 0`; found by the magpose session). Built and unit-tested only: the game couldn't be run, the GPU being with the user's VM. The shoulder and the well use the same point, so a seat is judged where it's drawn. Its middle couldn't be measured: `worldBound` and the shapes' `modelBound` both give a sphere about 16 units across on its origin, so it's placed by its origin.

| Run | What | Result |
|---|---|---|
| `mg0` | the old way, a still with the magazine held | upside down beside the hand |
| `mg1`, `mg2`, `mg3` | the new way, two poses | in the fist, upright, the feed lips up, the thumb across it |
| `rs1` | a whole reload with the new way, a still 10 cm under the well | "seated 3.8 cm from the well", 12 waiting for the slide |

**Learning a magazine's hold** (`bLearnedHolds`, on). The user's idea: place it by hand in the game, for each weapon, and keep that. The grip's adjust mode does it. With a magazine in the left hand, holding both sticks in (or the menu's adjust button) adjusts the magazine instead of the gun. With `[Menu] bEnabled=1` the hold used to open the menu even then, and the menu's button can't reach a magazine, since a menu drops it. The hold now goes to the magazine whenever one is in the left hand and the menu is shut (the user, 2026-11-07); untested in the headset. The sticks move it as they move a grip, in the left controller's axes and turning about its top (`hands::MagazineHold`, on top of `HeldInGrip`); right A saves it as `sMagazine` beside the weapon's `sGrip` in `NGVR-Weapons.ini`, right B leaves it, left A starts again from none. While it's adjusted the magazine stays in the hand without the grip (`hands::AdjustingMagazine`, ORed into Reload's grip). The file is the report back: what's learned there can become defaults. It's stored as held in the left hand, in the controller's axes, so a left-handed mode can mirror it the way `GunOnController` mirrors a grip. Rejected: the game's own reload animation's hold (one gun's, right-handed only); fitting the magazine's mesh (its bounds are a sphere on its origin).

| Run | What | Result |
|---|---|---|
| `mh1` | taught, quit too soon (the quit counts from startup, the input from the load) | adjusting started, the grip let go at 33.5 s and the magazine still in the hand at 34 s |
| `mh3` | taught: left stick up and right stick right for 2 s, saved | `sMagazine=0.00,-30.04,0.00,0.0000,0.0601,0.0000` written; the still after is turned and raised against the one before |
| `mh4` | that file, nothing taught | "has a saved magazine hold" at the draw; the still matches `mh3`'s after (RMSE 0.089 against 0.133 for the one before) |

`NGVR-Weapons.ini` wasn't in the user's install; the test made it and the script removed it after (copies in `shots/t/mh3-Weapons.ini`).

**Teaching it by hand (`[Reload] bLearnByHand`, off in the repo, on in the user's INI since 2026-11-08).** The user's redesign of
2026-11-08: the sticks were too hard to place it with. Started the same way, with a magazine in the hand and both sticks held in.
- `sLearnGun` (RightB, the top button on the gun's hand; `bLearnGunSwaps` moves it left-handed) hides and shows the gun. Hiding sets
  the app-culled flag on every branch of the gun's model that doesn't hold the magazine (`HideGun` in `Reload.cpp`). Reload rewrites the
  parts' locals every frame, so a scale would be lost; the flag isn't touched. Only flags it set are cleared again. The laser sight is off
  meanwhile.
- With the gun hidden, the gun's hand takes the magazine with its grip within `fLearnGrabCm` (20) of it and carries it (`LearnByHand`, in
  `PoseParts`, so it uses the same hands the magazine is drawn with). Each frame `HoldFor`, `HeldInGrip` backwards, gives the move from where
  `bHeldInGrip` puts it, and `hands::SetMagazineHoldFrom` turns that into the grip (`GripFromHold` in `HandLogic.h`, `HoldOf` backwards,
  tested). Letting go leaves it there. Nothing goes into a hidden gun: `atWell` is false and the collision off.
- With the gun shown, the magazine goes in and comes out as in play. It's kept in the hand only while it's in the hand, so the grip can
  take it out of the gun again.
- `sLearnReset` (RightA,LeftA, A and X) pressed together put the hold back to none. With the magazine in the gun, A also frees it, as `sEject`.
- Pressing both sticks again saves `sMagazine` and ends it. It sets `menu::Hold::fired`, so sticks still held don't start it again or open
  the menu after `fAdjustHoldSeconds`. Only the gun put away or changed ends it unsaved. Rounds (`sRound`) still use the sticks.

Fake-headset runs, 10mm in Sanctuary, `shots/work/learn.sh` inside `withini.sh` with `WEAPONSINI=none`:

| Run | What | Result (measured, from the log and the saved file) |
|---|---|---|
| `lh1` | hide, take with the gun's grip, carry 5 cm down and 25 degrees round, let go, show, save | 8 parts hidden; taken at 14.5 cm; the frame after letting go the hold puts it 0.000 units and 0.00 degrees from where it was let go; `sMagazine=2.79,18.89,-16.69,-0.0150,-0.0305,0.0415`; the still shows no gun |
| `lh2` | an emptied gun: seat, eject, reset with A and X, save, sticks held 3 s more | seated with the mode on; reset to none; saved zeros; no restart and no menu |
| `lh5` | a chambered gun: seat, eject and pull out, hide and go up the well, show, save | seated; freed and taken back out with 12 rounds; hidden, nothing seated; shown, it seated at once, being in the well; saved; the still shows no gun and no laser |

`lh3` never drew the gun (its first trigger press was cut), so the hold opened the menu, rightly with no magazine. `lh4` quit too
soon: `QUIT` counts from startup and the input from the load.

Found on the way: in `lh2` a magazine seated in an emptied gun, its rounds waiting for the slide, was dropped by the eject as if
empty (`ReloadLogic.h` `Update`, `Phase::In`: the eject counted `count` less the chamber, not `waiting`). Its 12 rounds stayed in
the inventory, carried 194 before and after, so the gun was left with no magazine and the rounds back in the pool. Fixed 2026-11-08:
the waiting rounds leave with it, so with `bPullOut` it's freed for the hand and seats again with them. Without `bPullOut` it drops
at once as before, and with `bLoseDropped` its rounds now go with it, as that setting says. Two tests in `ReloadTests.cpp`; without
the fix the first fails at the eject. Not run in the game: the GPU was with the user's VM.

The user's first try, 2026-11-08 13:46 with `[Input] bSendActions=1`: each RightB hid the gun and opened the Pip-Boy, and the
magazine didn't seat in 17 s with the gun shown (`[Reload] bLog` was off). The adjust mode blocked only the pad. `Input.cpp` held each
control's action before its `hands::Adjusting()` return, and the flick actions weren't released there. Now no control's action is
held while the pad is blocked, and both flicks are let go. That covers the adjust modes and NGVR's menu. The pad stays blocked after
saving until every button is up, as before, so a grip still on the magazine keeps the game's input off. Runs with the user's
`NGVR-Weapons.ini` (10mm `sMagazine=-0.48,-0.40,0.00,0.0019,0.0542,-0.0941`) and their `bSendActions`, `bHandDamping`, `bFrikArms`,
`bTwoHandAnimationGrip` and `bFrikPosture`. The seat path is lh5's, moved by the hold (`shots/work/lhpath.py`):

| Run | Build | What | Result (measured, from the log) |
|---|---|---|---|
| `lh6` | fixed | seat, eject and pull out, B, sweep hidden, B, save | seated 1.7 cm; no action from either B; seated again when shown; saved. The plain-play B after saving logged nothing: the left grip was still down |
| `lh7` | old | seat, eject and pull out, B, B, then up the well, save, let go, B, B | the first B: `'Pipboy' pressed`, PipboyMenu opened; the second closed it; then seated 1.7 cm |
| `lh8` | fixed | as `lh7` | the gun never drew, so the hold opened NGVR's menu; the plain-play B opened the Pip-Boy |
| `lh9` | fixed | as `lh7` | no action from either B in learn mode, no Pip-Boy; seated 1.7 cm when shown; the plain-play B after letting go: `'Pipboy' pressed`, PipboyMenu opened and closed |

The no-seat isn't reproduced. The Pip-Boy opening mid-learn didn't stop it in `lh7`, and the user's hold seats in all three runs. The
entry is strict: the top comes up from below the mouth within `fWellCatchUnits` (2) of the well's line and `fWellAlignDegrees` (20) of it.
`[Reload] bLog=1` is on in the user's INI so the next try logs where it was.

**The magazine against the gun** (`bCollide`, on, `WellLogic.h`, tested in `WellTests.cpp`). The user asked for the magazine and the gun to collide. Two keyframed bodies in Havok don't push each other, so it's geometry, in the gun's frame. The gun is two capsules: one round the line a seated magazine fills, its top at `WeaponMagazine`'s place and down its own -z (the 10mm's axes lean back 27 degrees with the grip, run `mh4`), as long as the magazine (its bound's radius, 8 units on the 10mm); and one round `WeaponLine`, the slide and barrel. The held magazine is a capsule down its own -z from its top. It's pushed out of both, or, lined up within `fWellAlignDegrees` and within `fWellCatchUnits` of the well's line, it goes up that line and nowhere else, straightening as it goes in, and seats `fSeatCm` from home instead of `fInsertCm` from the well. The game's thread works it out for the rules and keeps what it gave (`well::Memory`), and the render thread draws with that memory and its own newer hands. The memory keeps the way in to the mouth: it's taken in only if it was in the well or below the mouth the frame before. It also keeps the side: a magazine pushed at the grip stays on the side it came from, and a hand that crosses up to twice the reach past the line in one step doesn't take it through. The capsule is round, so a magazine pressed at its middle slides round it towards the hand. Only the magazine moves; the hand stays on its controller.

| Run | Collision | What | Result |
|---|---|---|---|
| `wc2` | on | from 10 cm under the well up into it, then home | "into the well, 2.6 up it, 0.4 off its line"; "seated 0.1 cm from the well" |
| `wc1` | on | the same, stopping 3.7 cm short | in the well, not seated; let go, it drops |
| `wc3`, `wc5`, `wc7` | on | from 7 cm beside the grip onto the well's line | pushed 2.0 units, not taken in, no seat |
| `wc4` | off | the same | "seated 7.9 cm from the well", through the grip's side |
| `wc7` / `wc8` | on / off | the same, the drawn magazine read back from its node after the update | on the line: 2.0 off it against 0.4; 3 cm past: 2.2 both |

The stills of the side runs don't show it: from the eye, both hands hide the magazine there. Not done: pinning the side. The through-guard is proven in the tests; in the game (`wc7`) a hand held still on the well's line from the side left the magazine 2.0 off it, and its push turned round the capsule frame by frame, so after a long press it can come out on the far side. Keeping the first contact's direction in `well::Memory` would pin it. Also not done: the hand stopping with the magazine, the right hand as something in the way, guns whose magazine isn't `WeaponMagazine` with a top at its origin, and anything but the 10mm.

**Measured shapes** (`[Reload] bMeasureShapes`, on, `ShapeLogic.h` and `WellLogic.h`, tested in `ShapeTests.cpp` and `WellTests.cpp`, 2026-11-07). The user's F10: "The magazine does not properly collide with the gun", held level and going sideways through the 10mm's grip; and "guns can have differently-sized mags, so make sure you support that". The game keeps every gun part's vertices on the CPU: each `BSTriShape`'s renderer data has a vertex buffer whose `data` is set and `invalidCpuData` false (`shp4`). The layout is CommonLibF4's `BSGraphics::VertexDesc`: stride `(desc & 0xF) * 4`, position offset `(desc >> 2) & 0x3C`, flags `desc >> 44` with `VF_FULLPREC` 0x400. The 10mm's flags are 0x1b, stride 20, positions three half floats at 0, and each buffer's size is its vertex count times 20. Measured that way (`shp6`), the magazine runs from (-1.12 -2.18 -7.97) to (1.05 2.37 7.73) in its own axes: 15.7 units long with its origin in its middle, not at its top. So the old capsule, from the origin down 8 units, covered only the half below the hand; the upper half, the part in the F10, had nothing. Now, 10 frames after a gun appears, each part under it except `WeaponMagazine` becomes a box round its shape's points in that shape's own axes, carried into the weapon node's frame (`MeasureParts`; a part whose points can't be read becomes the box round its world bound, a skinned one too), and the magazine is the box round all its points in its own axes (`MeasureMagazine`). A different magazine, longer or a drum, is its own size, and the well's mouth is its whole length below seated. The held magazine moves from where it was towards the hand half a unit at a time (`MoveAgainst`). Each step that enters a part is pushed back out along an axis on which the last step was clear of that part, to the side it was on, the least such push (`PushOut`, separating axes). So it stops at the gun and slides along it, and can't be pushed through. A step that would still leave it in a part it wasn't in goes nowhere. Once up the well it stays on the well's line until its top is out of the mouth, however it's turned. A hand `fLetGoCm` (20) from where the magazine is held back takes it at once, but only if it's clear of the gun there. `fGapUnits` (0.1) is kept between them. With `bMeasureShapes=0`, or a gun that can't be measured, the capsules stand in. With `bLog`, the drawn magazine's box, read back from its node every 20 frames, is tested against the parts ("in N of its parts").

| Run | What | Result |
|---|---|---|
| `shp6` | the probe: each shape's box, the magazine's 158 points | the magazine z -7.97 to 7.73 about its origin; 7 parts, all readable |
| `mag1` | boxes: the hand from 15 cm left of the gun to 30 cm right of it, level with the grip | held at x -3.9 against the bolt release's box, in 0 parts every sample, pushed up to 12.8 units; past the let-go, at the hand on the far side, in 0 parts |
| `mag2` | the same, `bMeasureShapes=0` (the control) | in up to 5 of the gun's parts, and through |
| `mag3` | boxes: from 30 cm under the well straight up in head space | 8 units in front of the well's leaning line: held under the grip's front, not taken in; the hand 20 cm past then put it beside the grip (fixed: let go only where clear) |
| `mag4` | boxes: from 30 cm under along the line | "into the well, 16.3 up it, 0.2 off its line"; "seated 1.3 cm from the well" |

How the well is found, for mod weapons: by the node names `WeaponMagazine`, `P-Mag` and `WeaponBolt` under the gun. A mod weapon with those names gets the manual reload, and its sizes are measured from its own meshes; one without them keeps the game's reload. Not done: the hand stopping with the magazine (only the magazine stops); a turn against the gun is pushed out, not stopped; the boxes are a part's whole extent, so the 10mm's grip box takes in the space in front of the grip; the default hold has the magazine's middle in the fist, as its origin is there (the user's learned hold moves it).

**A cell either end first** (`[Reload] bCellEitherEnd`, off in the repo, on in the user's INI since 2026-11-09; `fCellCatchUnits`, 0). The user's play test: "the Institute rifle still won't accept the cell". In the 27 tries logged every 0.5 s, 15 had the cell turned 119 to 176 degrees, its far end going in first; the rest came 2.3 to 3.5 units off the line against `fWellCatchUnits` 2. A cell is held by the generic hold (no magpose hold for it) and is near symmetric, so on a gun on `sCellWeapons` a cell that misses the well while pointing up the gun's line is tried again turned end for end about its middle (`well::EndForEnd`, the magazine's measured box's middle, or half its length down its own line without shapes), and if that goes in it's placed and seated that way. `fCellCatchUnits` widens the catch for cells. Proven 2026-11-10 with cfl4's path moved 3 units across (`OFF=3 wellflip.py`): at 0, so `fWellCatchUnits` 2, the cell never went in and was pushed back 19.2 units (cfl6); at 4, "into the well, 9.7 up it, 3.0 off its line" and seated 1.9 cm from it, count 36 (cfl7). 4 in the user's INI.

`shots/work/cflip.sh NAME EITHER` (the Institute rifle 05A665; run with `BASEINI=shots/work/userbase-cell.ini`, the user's INI with the two keys, since the repo's `sCellWeapons` is empty): the cell ejected, a fresh one taken at the shoulder, the hand turned to yaw 180 so it's held end for end; `PATHS` from `shots/work/wellflip.py LOG 24` brings it up the well's line far end first (the probe `cfl3` showed the turn leaves its top in place on the gun, so the path is `cse2`'s moved 5.7 units out the line).

| Run | bCellEitherEnd | Result |
|---|---|---|
| `cfl3` | 1 | the probe: held at the shoulder, "turned 180 degrees" |
| `cfl4` | 1 | "into the well, 7.4 up it, 0.1 off its line, turned 0 degrees from it"; "seated 2.0 cm from the well: count 27" |
| `cfl5` | 0 | the same path: 0.1 off the line, turned 180 degrees, never in, pushed 18.6 units |

**The laser rifle's cell from the side (the user's INI, 2026-11-18).** The user's F10 of 2026-11-17 23:46: the laser rifle's cell slid
in along the barrel. `sCellWeapons` takes a way after the cell's node, as magazines do; the user's INI gives the Laser (09983b) `:x`,
so the cell comes in from the gun's left side (`lcp1`, `lcw1`), where with the way worked out it slid along the barrel (`lcp0`,
`lcw0`). The repo's list is empty, so nothing changed there.

**The off hand's trigger works the action** (`[Reload] bOffTriggerWorks`, off in the repo, on in the user's INI since 2026-11-09). The user's idea, after the hunting rifle wouldn't fire: their log (22:23:03 to 22:23:26) has the left grip retaking the bolt 0.4 to 1 s after each drop shut, 7.6 to 10 cm from it, every work after the first throwing a live round out, and the trigger refused with "the bolt open". With this on, the off hand's trigger takes a slide or bolt (the same reaches and grace), held to work it, and its grip only holds the gun and takes magazines; a trigger press made at one isn't sent to the game (`reload::OwnsOffTrigger`, Input.cpp). The crank, hammer and breeches still take the grip.

`shots/work/ot.sh NAME BUTTON ON`: the Pipe Bolt-Action, `bd.sh`'s bolt path with the left hand's BUTTON, a shot at 31 s that fires only if the bolt was worked shut.

| Run | Button | bOffTriggerWorks | Result |
|---|---|---|---|
| `ot1` | trigger | 1 | "bolt taken by the other hand, 3.8 cm from it"; back; dropped shut; the shot at 31 fired (count 5 to 4) |
| `ot2` | grip | 1 | the bolt never taken; "the trigger before the bolt's worked" at 31 |

**Stopping the game's reload.** Six places start one for the player. Each is a call-site hook that returns without calling through while the gun in hand is taken by hand:

| Site | In | When |
|---|---|---|
| 0x140b15aea | 0x140b158e0 (ID 2224722), `VATSMenu`'s message handler (slot 3 of its vtable, 0x1425418c0) | VATS closes on an empty gun, unless the pause menu, favourites or the Pip-Boy is open |
| 0x140d791bd | 0x140d78c30 (2233236) | read from its test of gun state 4 (reloading) after re-equipping; not confirmed |
| 0x140de052a | 0x140de01d0 (2234886), `ReadyWeaponHandler`'s button handler, slot 8 of its vtable | the reload button |
| 0x140ddada4 | `PlayerControls::DoAction` (2234796) itself, its fire actions | the trigger on an empty gun: this one calls through with `ActionFireEmpty` (0x75) instead, and plays the weapon's `attackFailSound` as the game does when there's no ammo at all |
| 0x140da2b08 | 0x140da2860 (2233939), slot 240 of `PlayerCharacter`'s vtable | straight after the last round |
| 0x140d5a2e8 | 0x140d58f50 (2232920), slot 207 of `PlayerCharacter`'s vtable, its update | after the last round, on the `fPlayerAutoReloadDelaySec` timer at player+0xBA0 |

The first four call `DoAction` (0x140dda940) with `kActionReload` (0x6C). The last two run the action directly through 0x140dc0250, and the first test run missed them: the game reloaded by itself 0.17 s after the last shot. Both are in the player's own vtable, so NPCs aren't touched. The proof: gun state 4 (reloading) appeared 0 times in three runs with the reload on, and once in the same run with `bEnabled=0`, where the reload button refilled the gun.

With the hooks in and no gun taken (`sWeapons=` empty, `rt1`), the game's reload still runs through them: the reload button gave gun state 4, and so did the last round, 0.16 s after it. The VATS site, the re-equip site and the timer have never fired, either way.

**The count** is `Actor::GetCurrentAmmoCount`/`SetCurrentAmmoCount` with the equip index the game's own fire path passes (0x1430f9f80, which holds 0). **The activate test** is the game's own (0x1409942b0 on the view caster at 0x1430f9ff8, as `DoAction` and `ReadyWeaponHandler` read it). With a teddy bear at the feet, the first press picked it up and didn't eject. The second, with nothing there, ejected. **Sounds** are the game's: `BSAudioManager::GetSoundHandle` then `Play`, as 0x1408288e0 does. The log says each played. Nobody has heard them.

**What the flat game does with the count.** Holstering and drawing keep it (9 stayed 9). Swapping to another weapon and back refills it (0 came back as 12), so `bKeepCount` matters. Putting a gun away also empties it a frame before it goes, which the rules read as shots. A count that falls to 0 from more than 1 at once is now given 0.5 s to turn out to be that.

**Proof, 10mm, Sanctuary** (`rl3`): 12 rounds; eject leaves 1; that round fired leaves 0 and the slide back, and the game's own reload is stopped; the trigger clicks; a magazine taken at the shoulder seats at 6.2 cm from the well with 12 waiting; the slide taken at 5.4 cm and drawn back racks it to 12. Stills (`rp1` to `rp7`): the magazine under the grip, the empty well after the eject, the magazine in the left hand, a dropped one on the ground under the hand, and the slide held back on the empty gun.

**All nine guns** (`rw2`, one run, with the reach opened up so only the rules are tested): 10mm, Assault Rifle, Combat Rifle, Combat Shotgun, Deliverer, Gauss Rifle, Hunting Rifle, Pipe, Submachine Gun each went capacity, eject to 1, fire to 0, take, seat with the full magazine waiting, rack to capacity, fire. The Flamer has the parts by name, and `sSkipWeapons` leaves it to the game. Adding the Deliverer by console opens the game's inspect menu, which a test has to close.

A test leaves `Fallout4Prefs.ini` differing from the backup only in `uPersistentUuidData0` to `3`, which the game rewrites at each launch.

**Not done.** A dropped magazine isn't a physics body: it slides out and falls, and vanishes after `fDropSeconds` or when the next is taken. With `[Reload] bDropLands` (2026-11-16, 4ace6e7, off in the repo, on in the user's INI) it stops on what a ray finds under it and tips onto its flattest side over `fDropSettleSeconds`; without, it stops level with the player's feet, through a table, upright. Proof: batch-440 on the test cell's metal table, mgl4 "landed ... on z 56.0" and flat on the top in the still, mgl3 under it. A real physics body was looked at the same day and left: the game's dynamic motion initialisers are IDs 2258371 (with mass, 0x1413ab7c0) and 2258372 (with density), and a lasting copy needs its own geometry, since a clone shares the gun's buffers. No outline or hand shape for the slide. The left-handed case. LOADS-style ammo choice. Magazines in the inventory aren't counted apart from loose rounds, as in VRReload. A reload half done when saving comes back as whatever count the save has.

**No "removed" or "added" on the HUD** (`[Reload] bQuietRounds`, 2026-11-08; repo off, on in the user's INI). The user: "the '10mm ammo removed/added' messages should be suppressed on reload". `TakeRounds` and `GiveRounds`, which every inventory change of the reload goes through (`bLoseDropped`, the shoulder, a breech's spent rounds), wrap the change in the game's own `PlayerCharacter::ScopedInventoryChangeMessageContext` (ID 2233292 at 0x140d80440, and 2233293 to end it). Two sources: CommonLibF4 has the class and both IDs, and the decompile shows the ctor counting up a thread-local at +0x8d4 (and +0x8d0 for the sound) that the HUD's handler of `HUDInventoryChangeMessageEvent` (ID 2220747, 0x1409d8940, the one function that reads the `sAddItemtoInventory` and `sRemoveItemfromInventory` settings) tests first and returns on. The game's own quiet changes use it the same way, the message silenced and the sound not. Proof, on and off, the 10mm with `bLoseDropped=1`, a still 0.6 s after the eject: `qr1` (off) shows "10mm Round (11) Removed." at the HUD's top left; `qr2` (on) has nothing there, with the same 11 rounds taken, carried 206 to 195 (crops in `shots/dumps/qr1/message.png` and `qr2/message.png`). The sound still plays; nobody has listened.

**Pulling it out, and losing what's dropped** (`bPullOut`, `bLoseDropped`, `fEjectSpeed`, 2026-11-07; repo off, on in the user's INI). The user: "hold A (or X if left handed) and pull out with the hand, then put over the shoulder to add whatever is left in the mag back to the inventory. If A is released or the mag is empty, it should drop out", "If the mag drops out, whatever is in it is lost", and the magazine "falls out through the gun's model, it should eject clearly out even if not dragged".

- *Pulling.* A press of `sEject` with nothing to activate frees the magazine (phase `Loose`: still drawn in the well, its rounds out of the gun's count). The left grip within `fPullReachCm` of where the hand would hold it as it sits takes it (`Held`); let go of `sEject` first, or eject an empty one, and it drops. The pulled magazine starts where it sat however far the hand is off along the well's line, either way, and catches up with the hand by the time it's out of the mouth (`well::PullBack`; measured, `pull1`, the hand took it 7 cm deeper than it sat, and without this the collision threw it 4 units off the line). Until it's out of the well it can't seat again (`g_pulling`). Over the shoulder it's put away; seated again, it goes in with what it held.
- *The inventory.* The game's count of the ammo includes what's loaded; the HUD's reserve is that minus the gun's count. With `bLoseDropped` a magazine's rounds leave the inventory as it leaves the gun or a fresh one is taken (`RemoveItem`, slot 0x6D, the player's override 0x140c9acd0, ID 2230239), and go back as it's seated, stowed, or the gun's put away or swapped with it out (`AddObjectToContainer`, slot 0x7A, 0x140c7aa20, ID 2229960; both slots read from `PlayerCharacter`'s vtable in the exe and matched to the address library). A dropped one is never given back. Without it the rounds stay carried whatever happens.
- *Ejecting clear.* A magazine let go of in the gun slides out along the well at `fEjectSpeed` on the gun's frame, so it goes with the gun, then falls from the mouth with that speed (`EjectFall`, `StepFall`). 0 is the old straight drop.
- *The camera root.* `AfterUpdate` (Camera.cpp) runs physics, grab, reload, melee and workshop before `ApplyHeadset`, so `WorldWeapon` and `WorldHand` there have the game's own camera root in them, not the headset's, which the arms and gun are drawn from. Measured with the fake headset: the root 7904.8 high at reload's update and 7896.3 when the gun's drawn, the gun 8.5 units apart the same way, x and y equal (`ej2`, `ej3`, head level and pitched). Reload now moves its three frames onto the headset's root as it sat off the player at the last update (`HeadsetRootOffPlayer`). Before that, a dropped magazine jumped 8.5 units as it left the gun, and the old straight drop started that far up, inside the gun. **Open:** grab, melee and physics still have it: hands 8.5 units high here, and on the move the game's root trails the player (23 units at a run, Camera.cpp) and has no lean. Two ways: run `ApplyHeadset` first in `AfterUpdate`, or have `WorldWeapon` and `WorldHand` use the headset's root. Not done: they're tuned and untested that way. 2026-11-11: `[Physics] bHandsAtView` (off) does the second: `WorldHand` and `WorldWeapon` add `hands::ViewShift`, the player's place plus the headset root's offset at the last update less the game's root now, and Reload's own shift is skipped with it on. Measured for the grab ("Things on a held tray", `ct12` against `ct13`) and the eject: `ej6` (on) has the magazine 16.5 out along the well's line and 0.0 off it the frame after it leaves the well, as `ej4` had (16.4, 0); `ej7` (off) 25.6 and 0.0, with a 24-round magazine. Melee's turn pivot is moved onto the same root with it (`Melee.cpp`; by reading, not run). The physics hands, measured by `[Physics] bLog`'s line of each hand's body against where the hand is drawn, read once the headset has placed the camera (`shots/work/phs.sh`: both hands out, standing, then a 2 s run):

| Run | bHandsAtView | Standing | At a run, 370 units a second | Measured or inferred |
|---|---|---|---|---|
| `phs0` | off | 0.0 across, 8.5 up | 24.5 to 25.0 across, 5.6 to 8.5 up | measured |
| `phs1` | on | 0.0 across, 0.0 up | 2.0 to 2.5 across, -1.1 to 0.0 up | measured |

The 2 units on is one physics step's travel: the body's read before the next step moves it.


| Run | What | Result |
|---|---|---|
| `pull1` | hold A, the hand to it, grip, pull back and down, shoulder; fresh one fumbled | freed with 11 (carried 208 to 197); taken; stowed (197 to 208); fresh taken (208 to 196), let go 20.8 cm from the well, lost; the take threw it off the line (fixed) |
| `pull2` | the same, pulled down the line, flipbook | taken seated, out along the line 1.9, 3.8 ... 10.5 units, 0 off; HUD 12/193, 1/193 freed, 1/204 stowed, 1/192 fresh in hand |
| `pull3` | then a fresh one seated from below, A tapped, the chambered round fired | seated: "put back 12 rounds", count 13; tapped: freed with 12 then dropped, "what was in it is lost", carried 194; HUD 1/193, 13/193, 1/193, 0/193 |
| `ej4` / `ej5` | the repo's tap, `fEjectSpeed` 1.5 / 0 | 1.5: out along the line 0.7 units a frame, in the well's hole only, out after 0.150 s, the next frame 16.4 out and 0 off, then in none of the gun's parts; 0: falls from seated and is in 4, 3, 2, 1 of the gun's parts for 25 frames |
| `pull4` | `pull1`'s fumble after the root fix | falls from where it was drawn (-4.8 along, 13.8 off), in 0 parts every frame; before the fix it started 8 units away, in a part for 22 frames |
| `pull6`, `pull7` | A held, the gun put away (`player.unequipitem`) | "gun put away: the 11 rounds in the magazine out of it put back, carried 197 to 208" |

Unit-tested only: an empty magazine dropping at once, the left-handed `bEjectSwaps` path, and a pulled magazine let go away from the shoulder (the fumble's path, `pull4`). The flipbook frames don't show the magazine leaving: from the eye the hand covers the grip's bottom. Bullet Counted Reloads (shavkacagarikia, no licence) was read for ideas only: it loads one round per loop of the reload animation by setting the instance's ammo capacity, for tube-fed guns; nothing taken from it.

**A round at a time: the lever-action rifle** (`bSingleRounds`, `sSingleWeapons`, `sGateNode`, `sLeverNode`, `sRoundNode`, `fGateCm`, `fLeverDegrees`; `bWorkLever`, `fLeverWristDegrees`; 2026-11-07; repo off, on in the user's INI). The user asked for one-round loading on tube-fed guns, "and the 45-70 from Far Harbour too", chose "by hand" (the left grip at the shoulder takes a round, it goes in at the loading gate), then: "The lever actions should also use the lever cocking motion as done in NVVR". NVVR's code after the fork is the user's own, so its design was reused as theirs, not ported as GPL.

- *The gun.* Far Harbor's Lever Action Rifle has no `P-Mag`, so the magazine rules never took it. Its nodes under `P-Receiver`, on the gun's frame (+y to the muzzle, z up): `WeaponBolt` (0, 10.72, 3.19); `WeaponMagazine` (-0.05, -9.33, -1.91), whose `WeaponMagazineChild1` holds `LeverActionCartridge:1`, the round drawn in the hand; `WeaponExtra1` the hammer; `WeaponExtra2` the loading gate (-0.65, 11.21, 1.61); `WeaponExtra3` `LeverActionGaurd`, the lever (-0.03, 12.06, -0.71); `ProjectileNode` at y 31.19. Measured in the game: the gate 0.2 x 2.4 x 1.2 units, the lever 0.7 x 19.4 x 9.7, the round 1.2 x 4.8 x 1.2.
- *Which guns.* `sSingleWeapons` is plugin|id, as `NGVR-Weapons.ini` names guns. `dlccoast.esm|02c8b0` and `|04d39b` load by hand (`04d39b` takes its own ammo, 0304D39C). `|02f835` 'Lever Gun' is equipped with capacity 0, so it keeps the game's reload. The survey `sv1` found no `P-Mag` on any of these, which all keep the game's reload: Double-barrel 0005DF30 (2), Western Revolver 060415B3 (6), .44 000CE97D (6), Pipe Revolver 0005BBA7 (6), Pipe Bolt-Action 0014831A (6), Railway Rifle 000FE268 (10), Syringer 0014D09E (1), Gamma Gun 000DDB7C (8). The Harpoon Gun 03010B81 has a `P-Mag` and no `WeaponMagazine`.
- *Loading.* The left grip over the shoulder takes a round (`take`, a round out of the inventory with `bLoseDropped`) if there's room and one to spare (`RoundRoom`, `SpareRounds`). Within `fGateCm` of the gate it goes in: into the count behind a chambered round, up to capacity plus one with `bExtraRoundInChamber`; into the count with the chamber empty after a shot (`bWorkLever`); into `waiting` on an empty gun, for the lever. Let go over the shoulder it's put back, anywhere else it drops (lost with `bLoseDropped`). Put away or swapped with a round in hand, it goes back. The eject button does nothing.
- *The lever, `bWorkLever=1`, the user's NVVR design.* After every shot the chamber is empty (`chambered` false with a count) and the trigger is kept from the game, as the melee swing keeps it (`reload::WithholdsTrigger`, Input.cpp): a fresh press plays the gun's `attackFailSound`. With both hands on the gun (`[Hands] bTwoHand`), the gun hand's wrist turned down `fLeverWristDegrees` and back up works it (`StepLever`: past 0.9 of the stroke, then back under 0.15, or the hands let go after the full stroke; `Cocked`). The wrist is measured in Hands.cpp beside `StepTwoHand`: the off palm in the one-handed gun's own axes, `atan2(z, y)`, from where it was as the hands took hold (`hands::WristOnTwoHands`); down is positive. Worked after a shot it chambers the next round; worked on an empty gun it brings up what was fed; worked with a round chambered it throws that round out (lost with `bLoseDropped`), as NVVR does. The lever is drawn swung `fLeverDegrees` at the full stroke, and the bolt goes back with it.
- *The lever, `bWorkLever=0`.* The game works it after each shot. On an empty gun the left grip within `fSlideReachCm` of the lever's middle takes it, and the hand going down swings it (`StepSlide`, the travel `fLeverDegrees` of the lever's reach).

| Run | What | Result |
|---|---|---|
| `lv2` | the hand swept round the receiver with a round | in at 5.4 cm; the gate at 12 right, 46 forward, -16 up of the head with the fake hands (3.6 cm), the lever at 12, 38, -22 (2.4 cm); count 5 to 6 |
| `lv3` | 5 shots, 3 rounds fed, the left-hand lever, a drop, a stow | waiting 1, 2, 3; racked to 3; dropped: carried 46 stays; stowed: 45 to 46; HUD 002/044 |
| `lv4` | stills | the round in the hand by the receiver; the lever swung down |
| `lv5`, `lv6` | swaps | a round in hand put back (54 to 55); 2 waiting kept through a swap and racked to 2 |
| `lv7`, `lw7` | the user's own INI | a round in, 5 to 6; a shot, a click, the wrist at 46 degrees, chambered |
| `lw1` | `bWorkLever`: shot, trigger, three strokes | 5 to 4 withheld; the trigger clicks, 4 stays; stroke chambers; a shot, a stroke; a stroke with one chambered: thrown out, 3 to 2, carried 51 to 50 |
| `lw3` | stills of the stroke | HUD 004/052 while withheld; the lever swung down at 50 degrees |
| `lw4` | five shots each worked, two fed, racked by the wrist | 0 to 2, then a shot |
| `lw5` | a round fed after a shot, before the stroke | 4 to 5 unchambered, the stroke chambers it, a shot 5 to 4 |
| `lw6` | `bWorkLever=0` | the left hand's lever racks 1 fed into the empty gun |

`lw2` never drew the gun: the trigger press at 17 s was missed (weapon state 0 all run). The same path as `lw3` worked. The `lv2` run name was used twice: the first was a `find.sh` form-ID lookup, now overwritten (its IDs are in the list above). `lv.sh` refuses a name that exists.

- *The round's hold* (`sRound` in NGVR-Weapons.ini, with `bLearnedHolds`; 2026-11-07). Adjust mode with a round in the hand used to take it for a magazine and move the gun's `sMagazine`, which nothing drew. A round now sets `reload::HoldingRound`, not `HoldingMagazine`, and the adjust mode moves the round's own hold (`g_heldRound`), saved as `sRound` beside the weapon's `sGrip`; `HeldRound` turns the round about its origin by it and moves it, in the hand's axes, as `HeldInGrip` does a magazine. The gate's distance follows, since it's measured from the drawn round. The hold kind is fixed when the adjust mode starts, so the cancel, save and lost-round paths are the magazine's. `shots/work/withini.sh` now keeps the user's NGVR-Weapons.ini aside and restores it, and `WEAPONSINI=path` installs a test one for the run.

| Run | What | Result |
|---|---|---|
| `rh1` to `rh3` | | the old DLL: `build.sh` without `--install`. Not evidence |
| `rh4` | a test Weapons INI: `sRound` roll 90 and up 0.05 m on `dlccoast.esm\|02c8b0`, and a decoy `sMagazine` pitch 45, right 0.1 m | "has a saved round hold"; the round's local 3.5 units (5 cm) from `rh5`'s, turned by 90 degrees (trace 1.0): the decoy unused |
| `rh5` | no Weapons INI | the round at (-23.05 -19.06 12.78), unturned |
| `rh6` | `rh4`'s file with `bLearnedHolds=0` | as `rh5` |
| `rh9` | a round in hand at the shoulder, both sticks in 3 s, the right stick up 1 s, B | "Adjusting the round for Lever Action Rifle"; "round hold now 0.11,..." and the drawn round turning; "Round hold unchanged" and it's back where it was, still in the hand |

`rh7` never drew the gun (the trigger at 17 s missed). `rh8` held the sticks 1.99 s against `fAdjustHoldSeconds` 2, so the adjust mode didn't start. In all of these the round was in the hand over the shoulder, where it was taken: `QUIT=27` ended `rh4` to `rh6` before the hand moved on, and `rh9` kept it there. The same poses in each run make the comparison fair, but a round held out in front wasn't seen.

- *The gun hand on the lever* (`bHandOnLever`; 2026-11-07; repo off, on in the user's INI). NGVR's own, not NVVR's: NVVR keeps the right hand on the gun and lets the wrist go free (its Arms.cpp). As the wrist works the lever (`reload::LeverStroke`, the stroke's share), the gun hand is drawn that share of the way from the grip to where its controller alone would put it (`Blend` toward `alone`, the gun in that hand before `HeldByTwo`), so it turns down as the wrist does. Swinging the hand about the lever's pivot instead was ruled out: the pivot is ahead of the grip, so the hand would pitch up while the wrist goes down. The gun stays on the two hands' line: right-handed its node hangs off the hand bone, so it's put back on the gun as the left-handed node is (`rodeRight`), and when the stroke ends the node goes back to the animation's place (`g_animWeapon`, now used for the right hand's hold too, so a written node isn't taken for the animation's).

| Run | What | Result |
|---|---|---|
| `hl1` | the `lw9` stroke, `bHandOnLever=1`, a still at the bottom | the drawn hand against the drawn gun: 20% 3.0 degrees, 60% 21.1, 100% 55.1 degrees and 6.4 units, back to 0.0 after; the gun against the left hand (-13.9 0.4 -1.8) throughout; worked, a shot |
| `hl2` | the same, `bHandOnLever=0` | 0.0 degrees all through; the gun at the same place; the still has the hand on the stock and the lever swung below it, where `hl1`'s has the hand dropped to the lever |
| `hl4` | the user's own INI | 100%: 55.1 degrees, 6.4 units; worked, a shot |

`hl3` never drew the gun (the trigger at 17 s missed); the same run as `hl4` worked.

**Not done.** A round has no collision, only a distance to the gate. NVVR's tube shell is the same in practice (checked 2026-11-07): it goes through `StepSocket` as a magazine does, which only blocks a part held turned off the port's line, and NVVR's default `MagazineAlignDegrees` 180 takes any turn, so a shell is caught by its distance from the port's line (`EntryRadius`, along it within the stroke and mouth either side) and is loaded as it's caught. NVVR does tick the hand and play a click as it's caught. No haptic guide to the gate. The Pipe Bolt-Action, the revolvers and the double-barrel are below.

**The bolt worked after every shot: bolt actions** (`bWorkBolt`, `fBoltReachCm`, `fBoltLiftDegrees`, `fBoltTravelCm`; 2026-11-07; repo off, on in the user's INI). The user asked for the lever, then "Likewise for shotgun pumping", "And lever racking", then "I mean on bolt action guns". This is the user's NVVR design: after every shot the bolt is taken by its handle, turned up, drawn back, pushed home and turned down, and it stays where it's let go.

- *Which guns.* A gun is a bolt action when its instance has `WEAPON_FLAGS` 0x400000 (`kBoltAction`). Source 1 is CommonLibF4's enum. Source 2 is the game: the flags logged in `Discover` were 00400100 on the Hunting Rifle 4F46A, the Pipe Bolt-Action 14831A and the Lever Action Rifle 302C8B0, and 00010100 on the Combat Shotgun 14831C. The bolt is worked only on a gun the magazine rules take (`g_manual` and all its parts) that isn't on the single-round path, so in the base game that's the Hunting Rifle. The Pipe Bolt-Action lacks `P-Mag`; the lever gun keeps its lever.
- *The rules.* The shot leaves the chamber empty and withholds the trigger as for the lever (`in.cocking`, `TriggerWithheld`); a press clicks. While the bolt is open the trigger is withheld too, chambered or not. `StepBolt` (ReloadLogic.h): the left grip within `fBoltReachCm` of the bolt where it is now takes it; the hand's angle about the bolt's axis turns it up, only while it's home; drawn along the gun it comes back, only once turned past 0.9 of the lift, and it can't turn down while out. Past 0.9 of the travel it's `back`; home and turned down after that it's `worked` (`Cocked`: chambers the next round, brings up what's fed, or throws a chambered round out, as for the lever). At the stops the hand's anchor follows it, so moving past a stop and back moves the bolt at once. Let go, it stays; taken again it carries on from there.
- *The hand.* In the gun's frame about the bolt's rest place: the angle `atan2(z, x)`, unwrapped, with the side (left or right of the gun) set only when the bolt is taken home; along is `-y`.
- *Each gun's motion, learned from the game.* In `PoseParts`, a bolt local that differs from what NGVR last wrote was the game's own fire animation. Its turn (`atan2(-r0.z, r0.x)` of rest-transposed-times-local) and travel (rest y minus y) are kept per form (`g_boltMotion`). A lift under 10 degrees or a travel under 1 unit isn't used; `fBoltLiftDegrees` and `fBoltTravelCm` stand in until it's seen, and their defaults are the Hunting Rifle's. While the bolt is worked by hand (`Wanted.byHand`) NGVR writes the bolt every frame, so the game's own cycle after a shot doesn't show. The turn is drawn as the game turns it, rows (c 0 -s)(0 1 0)(s 0 c).

| Gun (run `bm1`, `bWorkBolt=0`, `sLogNodes`) | Bolt turn | Bolt travel |
|---|---|---|
| Hunting Rifle | 90 degrees | 6.2 units (8.9 cm) |
| Pipe Bolt-Action | 40 degrees | 5.3 units |
| Lever Action Rifle | 0 | 6.5 units; its lever `WeaponExtra3` swings about 90 degrees 0.7 to 1.0 s after the shot |
| Combat Shotgun | 0 | 3.3 units |

| Run | What | Result |
|---|---|---|
| `bo1` | a shot, the hand held still | 5 to 4, withheld; the bolt 11.5 cm from the hand |
| `bo2` | strokes, stills | taken 3.5 cm off, back, worked, chambered, a shot; let go open at 90 degrees and 8.7 cm, then not taken again: the reach was to the bolt's rest place |
| `bo3` | let go open, taken again (`bo2.path`) | 5 to 4; open, the trigger clicks; taken again 4.3 cm off at 90 degrees and 8.9 cm, home: worked, a shot 4 to 3. Drawn at 90 degrees: first row (0.01 0 -1.00), y 10.60, as the game's animation. Stills: closed 0.9 s after the shot, open and back where let go |
| `bo4` | the user's own INI (`BASEINI`) | 5 to 4, a stroke, worked, a shot 4 to 3; the user's INI unchanged. The learner logged the game's animation turning the bolt to 90 degrees and back 8.9 cm |
| `bo5` | the learner's control: `fBoltLiftDegrees=45`, `fBoltTravelCm=5` | still "turned 90 of 90, back 8.8 of 8.8 cm" and let go at 90 and 8.8 cm: the learned motion, not the INI's |
| `lw8`, `lw9` | the lever after `byHand` | worked, chambered, 5 to 4 to 3; `lw9` with `sLogNodes=WeaponExtra3`: the lever never moved from 17.2 s to the stroke at 22 s, nor after the shot at 26 s (the control is `bm1`, where the game swung it) |

`[Debug] sLogNodes` (Stereo.cpp) logs first-person nodes' locals on each frame one has moved. The `bm1` run name was used twice: the first was an 11-05 picture run from `tools/t/gr.sh`, now overwritten. Test scripts check their names first (`shots/work/run.sh`, `lv.sh`, `bolt.sh`).

- *The left hand on the bolt* (`bHandOnBolt`; 2026-11-07; repo off, on in the user's INI). Holding the bolt, the left hand is drawn carried with it: its palm (`fPalmUnits` along the hand, as the reach is measured) is kept at the point in the bolt's frame where it was as the hand took it, while the hand keeps its controller's turn, so the bolt turning up 90 degrees doesn't roll the hand. Let go, it's back on its controller. `reload::BoltHeld` gives the bolt as drawn this frame in the gun's frame (`BoltDrawn`, shared with `PoseParts`); the reload itself reads the controllers (`hands::WorldHand`), not the drawn hand, so carrying it can't feed back into the bolt. The bolt's 0.5 s log line has the left palm in the bolt's frame.

| Run | What | Result |
|---|---|---|
| `hb3` | the `bo4` stroke, `bHandOnBolt=1`, a still with the bolt open | the palm at (1.95 1.00 -1.13) in the bolt's frame from taken to let go, through turned 90 and back 5.6 units; worked; the still has the hand at the receiver beside the bolt's knob |
| `hb2` | the same, `bHandOnBolt=0` | the palm from (-0.43 1.00 1.52) to (2.30 1.00 -2.53), up to about 4 units (6 cm) off where it was taken; the still has the hand ahead, over the scope |
| `hb5` | the user's own INI | the palm at (1.95 1.00 -1.13) all through; worked, a shot 4 to 3 |

`hb1` stopped at once: `testrun.sh` said `Reload.bHandOnBolt` was missing when it wasn't. With `pipefail`, `grep -q` quitting at the match left `sed` with a broken pipe now and then; the check reads it all now (`grep -c`). `hb4` never drew the gun (the trigger at 17 s missed); the same run as `hb5` worked.

NVVR has one more way to work a bolt that NGVR hasn't: with the left hand on the fore-end, the right grip at the bolt hands the gun to the left hand and the right works the bolt (`[TwoHand] RightWorksAction`, on by default there; its `StepHandOff`, `HoldGivesWay`).

- *Taken at the handle* (`bBoltGrabAtHandle`; play-test item 34c, 2026-11-10; repo off, on in the user's INI). The user: "bolt working works, but the point where you grab the bolt is wrong". The grip took the bolt within `fBoltReachCm` of the `WeaponBolt` node's origin. On the Hunting Rifle that origin is over the magazine, at (0.2 16.8 3.6) on the gun, well ahead of the handle. The user's log (18:38): every take was "on its left side" at 7.5 to 9.9 cm, and the reaches for the handle missed at 11.9 to 17.6 cm. Now, when the gun's parts are measured, every point of the bolt's shapes is read in the bolt's axes, and the one farthest from the line it turns about (its own y through its origin, as `BoltDrawn` turns it) is the handle's knob (`BoltHandle`, ReloadLogic.h, tested). The reach is to that point, turned and drawn back as the bolt is drawn. The stroke itself counts from where the hand took hold, so it's unchanged. `bHandOnBolt` keeps the palm in the bolt's frame from the take, so the drawn hand stays on the knob. Shapes that can't be read leave the origin. The test log gives both places: "the bolt at R, U, F; its handle at R, U, F". The Hunting Rifle's handle is on the gun's left, below the line: "the bolt 'WeaponBolt' has its handle at (-3.00 -11.45 -3.43) in its axes, 4.56 units from its line, of 791 points; on the gun at (-2.85 5.36 0.17)", 17.6 cm from the origin. `shots/work/bolt.sh` (the repo INI), the path in `shots/work/bhd.path`: a shot, the left hand to the handle, turned 105 degrees about the line, drawn back 10 cm, home, turned down, a shot.

| Run | bBoltGrabAtHandle | The grip | The stroke | The next shot |
|---|---|---|---|---|
| `bhd1` | 1 | at the old place, by the origin: "missed the bolt, 19.4 cm from it" | none | |
| `bhd2` | 1 | at the handle: "bolt taken by the other hand, 0.0 cm from it, on its left side" | turned 90, back 8.0 of 8.8 cm, "bolt worked: count 4 to 4, chambered true" | fired, 4 to 3 |
| `bhd3` | 0 | at the handle: "missed the bolt, 17.6 cm from it" | none | withheld |
| `bhu2` | 1, the user's INI (`BASEINI`, `fHeightOffset=0`), the left trigger as its `bOffTriggerWorks` has it | at the handle: taken, 0.0 cm, on its left side | back, worked, chambered; let go, dropped shut | fired, 6 to 5 |

Not run: the Pipe Bolt-Action (`sBoltFedWeapons`), whose handle is measured the same way.

- *Let go short of down* (`fBoltDropShare`, 0 in the repo, 0.6 in the user's INI since 2026-11-09). The user's play test let the Pipe Bolt-Action's handle go at 14 to 17 of 90 degrees before its lift was learned (0.16 to 0.19 of it) and at 21 of the learned 40 after (0.53): it stayed open, as NVVR's does, and the trigger only clicked. Let go home (drawn out no more than 5% of the travel) and turned up no more than this share of the lift, the bolt drops shut, and if it had been drawn back it's worked. `StepBolt`'s `a_drop`, with tests. `shots/work/bd.sh NAME SHARE`: `be4`'s bolt path, let go at 21 of 40 (the learned lift), a shot at 31 s.

| Run | Share | Result |
|---|---|---|
| `bd1` | 0.5 | not the case: the path turned the bolt fully down before letting go, so it was worked while held |
| `bd2` | 0.6 | "bolt let go, turned 0 and back 0.0 cm: dropped shut (fBoltDropShare)", worked, chambered; the shot fired, 5 to 4 |
| `bd3`, `bd4` | 0 | never drew the gun (the trigger at 17 s missed); `bd4` also loaded in 19 s and quit before the bolt |
| `bd5` | 0 | let go at 21 of 40 and stayed there, the trigger held; the shot at 31 s didn't fire |

**Rounds through the open bolt: the Pipe Bolt-Action** (`sBoltFedWeapons`, `sBoltFedGateNode`; 2026-11-07; needs `bSingleRounds` and `bWorkBolt`, both off in the repo, on in the user's INI). The game's reload (run `pm2`): the bolt opens, the casing comes out, rounds go in at the top of the open action ahead of the bolt, the bolt closes. NGVR now does the same by hand.

- *The gun.* Under `P-Receiver`, on the gun's frame: `WeaponBolt` (-0.03 12.81 1.01) with `PipeRifleSpring` and `PipeRifleBolt`; `WeaponMagazine` (-0.04 16.79 1.02), the cartridge in the chamber, whose `WeaponMagazineChild1` holds `PipeRifleBullet:0` and which the fire animation flings out as the casing about 0.7 s after a shot; `WeaponExtra1` the firing pin; `WeaponExtra2` the hammer, which is why `sGateNode` can't serve; `WeaponOptics1` the box magazine's shapes. There's no lever.
- *Which guns.* A gun on `sBoltFedWeapons` (plugin|id) that has `sBoltFedGateNode`, `sRoundNode` and `WeaponBolt`, the bolt-action flag, and no full set of magazine parts. It's a single-round gun (`g_single`) that is also bolt-fed (`g_boltFed`): what the lever gun does with the lever (`toBolt`, `travel`, `cocking`, the lever drawn, the gun hand riding it) is kept for `leverGun = g_single && !g_boltFed`; the bolt is the bolt-action one above. Without `bWorkBolt` or the flag it keeps the game's reload.
- *Loading.* A round from over the shoulder goes in within `fGateCm` of the gate only while the bolt's back (`in.atWell` needs `g_bolt.back`); at a closed bolt it stays in the hand. Then the bolt closes on it as on a box magazine: after a shot it chambers the round; on an empty gun the round waits and closing brings it up. The accounting is the lever gun's: a round in the hand is out of the inventory and back in as it enters the count (`lv7` and `bf3` log the same two lines).
- *Finding the hand.* `hands::GameMoveFromHead` turns a place on the gun into the fake controller's numbers (right, up, forward of the head, cm); Reload logs the gate's and the bolt's every few frames while the gun's single-round or bolting. From the repo's INI in `bf1`: the gate at 12.9 right, -14.1 up, 52.6 forward; the bolt at 13.0, -14.1, 48.9. The Hunting Rifle's bolt strokes moved by (+.005, -.031, +.081 back) fit the pipe (`shots/work/bf2.path`).
- *Drawing.* `PoseParts` finds the gate, round and bolt after the lever gun's search fails; the single path draws the round and then the bolt (`DrawBolt`, shared with the box-magazine path: the learner, the write, the 0.5 s log), with no lever to draw.
- *The round in the hand is the whole cartridge.* At first `WeaponMagazineChild1` was moved, as on the lever gun. Two things turned up. The game puts that node back at its rest every frame before `PoseParts` draws it (`br5`: found at (0 -0.65 0) in every sample, drawn at the hand). And its shape, `PipeRifleBullet:0`, is only the bullet: 1.0 x 1.8 x 1.0 units, about 1.4 x 2.6 x 1.4 cm, so drawn in the palm it sat inside the hand. Drawn six times its size (`bs1`, a build not kept) it was in the palm, pointing out of it. Now every shape under the gate node is drawn instead of its nodes: `PipeRifleCasing:0` (3.66 units back from the gate's origin) and the bullet, held by their middle, (0 -1.37 0) on the gate (`CollectShapes`, `RoundShape`). The game leaves the shapes alone, as it does the bolt (`br6`: found where they were drawn each time). The gun's chamber shows empty while a round's in the hand.
- *What the stills can't show.* No still shows the round at its real size: in every pose tried the hand hides it (`br2` to `br4`, `br6`, `bc1` to `bc3`). The tree dump (`bDumpFirstPersonTree`) is no help with this: it's taken before the hands are drawn for the frame, so it shows the gun where the game's animation has it, about 25 units lower and 15 back from where it's drawn (`br9`), and a node NGVR moves each frame at its rest (`br4`). `sRound` in adjust mode, with the round in the hand, moves it for the gun.

| Run | What | Result |
|---|---|---|
| `pm1`, `pm2`, `pt1` | the game's reload, the tree | the parts above; "the game's reload" |
| `bf1` | the first by-hand run | the found parts; the gate and bolt places for the path |
| `bf2` | | never drew the gun (the trigger at 17 s missed) |
| `bf3` | `bf2.path`: a shot, a round at the closed port, the bolt opened, a round, the bolt closed, a shot | 6 to 5; the round at the closed port put back over the shoulder; the bolt let go open at the learned 40 degrees and 7.6 cm; "a round in through the gate, 0.1 cm from it: count 6, chambered false"; "bolt worked: count 6 to 6, chambered true"; 6 to 5 |
| `be1` to `be3` | trying to start empty | the gun comes with 2 rounds of its own, and removing the ammo after it's equipped leaves its count; each still loaded and closed as `bf3` |
| `be4` | empty: the ammo removed between adding and equipping, 10 added at 19.6 s | "count -1 to 0"; a round in: "count 0, chambered false, 1 waiting"; "bolt worked: count 0 to 1, chambered true"; a shot 1 to 0, and the game's own reload after it stopped |
| `bu1` | the user's own INI (`BASEINI`, `bWorkLever=1`, both hands-on settings on), `bf3`'s path with the right wrist turned down and back after the shot | as `bf3`, the round in 5.1 cm from the gate; no lever line; the trigger withheld from the shot until the bolt was worked; the user's two INIs unchanged |

| `br2` to `br4` | a round held in front of the face, three hand turns; `br4` with the tree dump | the round hidden by the hand; the dump had `WeaponMagazineChild1` at its rest |
| `br5` | the round's node logged each 45 frames, `sLogNodes` | found at its rest every time, drawn at the hand: the game resets it each frame |
| `br6`, `br7` | the round's shape moved instead, the tree dump; `br7` the control, the grip held with no round | the shape found where it was drawn each time; no round to be seen in either; they differ in the fingers and the gun hand |
| `br8`, `br9` | logs of the hand drawn against its target, and of the gun's world as `PoseParts` sees it | the round at the drawn palm; the dump's gun 25 units higher than at the write |
| `bs1` | the round drawn six times its size (not kept) | in the palm, pointing out |
| `bc1` to `bc3` | the case drawn too; `bc2`, `bc3` held by its middle | the case at (0 0 0) on the gate, the bullet at (0 -0.65 0); hidden by the hand in each pose |
| `bu2` | `bu1` again on the build kept | as `bu1`: the round in 5.2 cm from the gate, "waiting for the bolt", worked, 6 to 5; no lever line; the user's two INIs unchanged |

`pf1` was refused as a name (a run of that name was there); the pipe runs are `bf` and on. `be4` used the bolt's defaults (`fBoltLiftDegrees`, `fBoltTravelCm`: let go open at 90 degrees and 8.9 cm), since with no shot yet the learner hadn't seen the game's animation. Any bolt gun loaded before its first shot does the same.

**Not done.** Pumps: no gun in the load order has one. The Combat Shotgun has a box magazine and a side `WeaponBolt`, the double-barrel breaks open. The right hand can't work the bolt (NVVR's hand-off, above). On the Pipe Bolt-Action the casing is still the game's, flung by the fire animation; opening the bolt throws nothing. Closing the bolt on a chambered round throws that round out, as the lever does, so topping up a loaded gun costs a round.

**Revolvers and the double-barrel: open, load, flick shut** (`bBreeches`, `sBreechWeapons`, `sBreechOpenerNode`, `sBreechLoadShapes`, `fBreechOpenSeconds`, `fBreechCm`, `fBreechHeldUnits`, `bBreechKeepsRounds`, `fFlickDegrees`, `fFlickSeconds`; 2026-11-08; repo off, on in the user's INI). The user's NVVR design for break-actions and revolvers: "Tap A to open: the spent cases come out. Shells or a speedloader from over the shoulder into the chambers... Flick the gun up to close." Reused as the user's own, not ported as GPL; `StepBreech` and its tests come from NVVR's `MagazineTests.cpp`, credited there.

- *The guns.* The .44 (`fallout4.esm|0ce97d`), the Western Revolver (`dlcnukaworld.esm|0415b3`, the .44's tree with other grips) and the Pipe Revolver (`fallout4.esm|14831b`; the runs used Valentine's copy, `05bba7`, on the same model, which can't be carried). `WeaponMagazine` is the crane: the game's reload turns it about its own y by 100 degrees (`rm3`, `rm4`: the node log's first row at its widest reads (-0.17 0 0.98)), with the cylinder, the ejector and the load on it. The .44's load is `44MagnumMoonClip:0`, `44MagnumBulletCase:0` and `44MagnumBullets:0` (`WeaponMagazineChild3` to `5`); the Pipe Revolver's is `RevolverSpeedLoader:0` to `2` and `RevolverSpeedLoaderBullets:0` (`Child2`, `Child3`). All show in the closed gun at scale 1, and the cylinder nodes turn a chamber a shot. In the game's reload the load goes back out of the cylinder and away, and a new one comes back in the same nodes (`rm3`). All three carry the bolt-action flag, which is harmless: bolt work needs the magazine parts or `sBoltFedWeapons`.
- *Which guns.* A gun on `sBreechWeapons` (`plugin|id:axis:degrees`, `OpeningOf`) with `sBreechOpenerNode` and at least one shape on it whose name has a part of `sBreechLoadShapes` in it (`NameHasAny`), and no full set of magazine parts. `PoseParts` now reads the gun's key (`KeyOf(EquippedGun(player).form)`) when it measures a gun, and finds a breech only for a listed gun, and the Pipe Bolt-Action's gate and round only for a gun on `sBoltFedWeapons`. Before, the bolt-fed search also took the revolvers, whose `WeaponMagazine` and `WeaponMagazineChild1` matched, and Discover turned them away (`rg1`). The breech parts are found with `bBreeches` off too, so the log says why such a gun keeps the game's reload.
- *The rules* (`StepBreech`, `StepFlick`, `Toward`, in `ReloadLogic.h`). Closed: a tap of `sEject` (with nothing to activate) opens it. Open: a tap or a flick closes it; the left grip pressed over a shoulder takes a load if the gun holds fewer than its capacity and more are carried. Held: the load within `fBreechCm` of its place in the gun, all the way open, goes in; the grip let go drops it (put back, if over the shoulder). The trigger only clicks while it's open (`g_withholdTrigger`, the game's `attackFailSound`). The flick is the muzzle's elevation, from the gun's frame, risen `fFlickDegrees` within `fFlickSeconds`; the fake controller's pitch moves it one for one (`bx1`: 40 degrees of pitch had the muzzle at -25, 70 at 5).
- *The count.* Opening sets the count to 0. The live rounds are still carried, as the inventory counts loaded rounds; with `bBreechKeepsRounds=0` they're taken out of it. A load going in sets the count to the capacity or what's carried, whichever is less. A dropped load loses nothing. `bKeepCount` keeps the count as for the box guns, and the game's refill after a draw is put back; neither is tested on a revolver yet.
- *Drawing.* The shapes are moved, not the nodes, as for the Pipe Bolt-Action's round: each shape on the opener turns about the opener's origin from where the nodes between have it now, so a cylinder turned by a shot opens turned. The load is in place while it's in the gun, hidden once it's out, in the hand, or falling. It falls once the crane is all the way open (`fBreechOpenSeconds`), back along the barrel's line at `fEjectSpeed` for its own length, then under gravity for `fDropSeconds`. The drawn turn's rows match the game's own at 100 degrees (`bx1`), and the open crane matches the game's in the stills (`bx1` against `rm3`).
- *The load in the hand.* Held as a round is (`HeldRound`), by its middle, then `fBreechHeldUnits` ahead along its rounds. At the palm the closed hand hid it all but one bullet's tip (`bx2`); 4 units ahead the moon clip's six rounds stand out of the fingers (`bx3`), and the speedloader's (`bx4`). Seen from the back of the hand it's still behind the hand. In adjust mode `sRound` moves it, as for a round.
- *Finding the hand.* The log gives the left controller's place for a held load on its place in the open gun, every 0.5 s: from the repo's INI the .44's and the Western's at 9.4 right, -17.0 up, 34.6 forward with `fBreechHeldUnits=0` (the controller 5.7 cm further back at 4), the Pipe Revolver's at 7.9, -19.0, 35.2.

| Run | Gun | What | Result |
|---|---|---|---|
| `cy1` to `cy3`, `rm3`, `rm4` | all three | the trees; the game's reload, the crane and load nodes logged | the parts above; 100 degrees |
| `rg1` | .44 | the Pipe Bolt-Action build on a revolver | the game's reload, unchanged |
| `bx1` | .44 | two shots, open, the trigger, a load taken and dropped, flick, open, tap | 6 to 5 (one shot missed); "breech open: 5 live rounds out, back in the inventory"; the load out 0.2 s later; the trigger clicked; dropped 24 cm from its place; closed by a flick at 5 degrees; opened again with nothing to fall; closed by the button |
| `bx2` | .44 | the load held palm up, then at its place, flick, a shot | "the load in, 0.0 cm from its place: count 6"; closed by a flick; 6 to 5. Only a bullet's tip shows out of the fist |
| `bx3` | .44 | `bx2` with the load 4 units ahead | the moon clip in the fingers; in at 0.1 cm, count 6; flick; 6 to 5 |
| `bx4` | Pipe Revolver | `bx3`'s path | 6 to 4; 4 live rounds out; the speedloader in the fingers; in at 0.1 cm, count 6; flick; 6 to 5 |
| `bx5` | Western | `bx3`'s path | as `bx3`, in at 0.0 cm |
| `bu3` | Pipe Bolt-Action | `bu2` again on this build, the user's INI | as `bu2`: the round in 5.7 cm from the gate, the bolt worked, 6 to 5; no lever line. The key gate keeps its parts |
| `bx6` | .44 | `bx3`'s path on the user's INI with `bBreeches=1`, no overrides but the test's | in at 5.1 cm, count 6; flick at 1 degree; 6 to 5; the user's INI unchanged |
| `bx7` | .44 | `bx3`'s path with `bBreechKeepsRounds=0`, and the trigger pulled loaded before the flick | "4 live rounds out, lost": carried 52 to 48; "the trigger with the breech open" with the count at 6, and 6 until the flick; then 6 to 5 |

- *The double-barrel* (`fallout4.esm|092217:x:55`, 2026-11-08; the runs used Cait's copy, `05df30`, on the same model and receiver, which can't be carried. The peer session found the player's two missing from the list on 2026-11-09. That the player's copies reload the same is inferred from the shared model and magpose's matching load middles, not run). `WeaponMagazine` (0 15.42 0.20 on the gun) is the hinge, below and ahead of the chambers. Under it: `WeaponMagazineChild1` and `2` with `ShotgunShellL:1` and `ShotgunShellR:1` at (-1.45 -0.85 3.00) and (1.45 -0.85 3.00), `P-Barrel` with `Shotgun_Barrel_Long:0`, and `Object007:0` and `ShotgunStock:0`, the forend, which goes with the barrels. `Child3` to `5` have no shapes. The game's reload turns the hinge about its own x to 55 degrees, muzzle down (`dx2`: the second row at its widest (0 0.586 -0.810)), and throws the shells back out of the chambers and brings new ones in through the same two nodes. The load is both shells, by `ShotgunShell` in `sBreechLoadShapes`, held side by side; its middle is (0 -0.85 3.00) on the hinge and its box 7.9 units long. A load falls out along the opener's own line backwards, so the double-barrel's shells come up out of the tipped chambers rather than back through the receiver (the revolvers' crane keeps the barrel's line, so it's the same for them).

| Run | What | Result |
|---|---|---|
| `dx1`, `dx2` | the tree; the game's reload with the hinge and shell nodes logged | the parts above; 55 degrees about x |
| `dx3` | a shot, open, the trigger, the shells taken and dropped, flick, open, tap | 2 to 1; "1 live rounds out, back in the inventory"; the drawn turn's rows (0 0.57 -0.82) against the game's (0 0.586 -0.810); the forend drawn at (0 8.54 5.47) on the hinge, muzzle down; the open barrels as the game's in the stills, the stock still; two shells in the fingers; closed by a flick and by the button |
| `dx4` | a shot, open, the shells to the logged place (13.0 right, -11.8 up, 49.7 forward), flick, a shot | "the load in, 0.0 cm from its place: count 2"; flick; 2 to 1 |
| `dx5` | `dx4`'s path on the user's INI, the double-barrel on its `sBreechWeapons`, no overrides but the test's | in at 5.9 cm, count 2; flick; 2 to 1; the user's INI unchanged. The user's hand settings put the fake hand's shells 5.9 cm off the place the repo's INI gives, inside `fBreechCm` by 0.1 |
| `dx6` | both barrels fired, the trigger on the empty gun, then open and load | 2 to 1 to 0; "the game's own reload after the last round stopped at site 0"; "the trigger on an empty gun"; "0 live rounds out", the spent shells out; in at 0.0 cm, count 2; flick; 2 to 1 |

**Learning a breech from the game's own reload** (`bLearnBreeches`, `fLearnSeconds`, `fLearnTurnDegrees`, `fLearnSlideUnits`, `fLearnTravelUnits`; `sBreech` in NGVR-Weapons.ini; 2026-11-08; off in the repo and the user's INI). The user: "this should be as generic as possible, with the idea that modded weapons should work even if they need some learning." NVVR compiles a motion table from the .kf files; FO4 has no table to read, so NGVR watches the game play its reload once, as it learns a bolt's throw from the fire animation.

- *When.* `Discover` marks a gun learnable: `bLearnBreeches`, the game's reload (not by hand), no magazine parts, not a lever gun (`parts.single`) or bolt-fed, allowed by `sWeapons`/`sSkipWeapons`, and no `sBreech` yet. Each of the six reload sites that passes the game's reload through bumps `g_learnAsk`. The equip animation is never watched: it moves the crane from (-5.7 4.5 3.0) to (-0.4 5.7 -1.1) (`rm3`), which would pass for a reload.
- *Watching* (render thread, `PoseParts`). From the next frame every node under the weapon (up to 512, 16 deep) is held by a reference and sampled for `fLearnSeconds` against its local at the start: its widest turn and the turn and shift then, the farthest its origin went, and where it ended. Geometry counts as shapes on its parent, named or not by `sBreechLoadShapes`.
- *Deciding* (`LearnBreech`, `ReloadLogic.h`, tested). The load: nodes with shapes under them that travel `fLearnTravelUnits` and come back, the top one where they nest. The opener: the highest node above the load that turns `fLearnTurnDegrees` or more, drifts no more than `fLearnSlideUnits`, swings back, and isn't the whole gun. Highest, so a cylinder spinning on the crane isn't taken; not the whole gun, so a reload that turns the gun's own root isn't. With no travelling load, the shapes `sBreechLoadShapes` names under a turning node. The ejector: a node with shapes on the opener, not the load, sliding 0.3 to 3 units and back; it may turn, as the .44's spins with the cylinder. The axis is the turn's own (`AxisOfTurn`, the inverse of `AxisTurn`), not snapped to x, y or z. Names must be unique to be found again.
- *Keeping.* `sBreech=opener ...|turn x y z degrees|shift x y z|load a,b,c|ejector name|push x y z` (`ParseBreech`, `BreechText`), saved through `hands::SaveBreech` with the grips (render thread, as the adjust mode saves). Writing the file now keeps each section's "; name" line. A record wins over `sBreechWeapons`; the load is its shapes by exact name. The gun is then found again from the next frame, so it's by hand within the same draw (`lx1`).
- *Using it.* `Opening` carries the axis as a vector and the shift; `TurnOf(axis, degrees, shift)` draws it.
- *The crane's drift was a misreading.* The "0.85 unit drift" above isn't in the game's reload: the crane's local stays at (-0.433 5.743 -1.090) while it turns (`rm3`), and the learning finds no shift. The ejector's push is 1.40 back along the crane's -y (`lx4`; `rm3` steps it 1.37 at 26.0 to 26.3 s).
- *Chambers.* The load's shapes are put in chambers by their boxes on the opener (`ChambersOf`, `fBreechChamberGap`): the .44's moon clip, cases and bullets are one (`lx4`), the double-barrel's shells two (`lx5`). `sBreechBulletShapes` marks its bullets (below).

| Run | Gun | What | Result |
|---|---|---|---|
| `lx1` | .44 | `sBreechWeapons` empty, learning on: two shots, the game's reload, then sEject | `sBreech=opener WeaponMagazine\|turn -0.001 1.000 -0.003 100.0\|shift 0 0 0\|load 44MagnumBullets:0,44MagnumBulletCase:0,44MagnumMoonClip:0`; the load's middle (0.44 -2.90 2.05) as `sBreechWeapons` found it; by hand in the same draw; opened by hand, the load out |
| `lx2` | double-barrel | the same, the reload from the last round | `opener WeaponMagazine\|turn 1.000 0 0 55.0\|load ShotgunShellL:1,ShotgunShellR:1`; middle (0 -0.85 3.00); opened and closed by hand |
| `lx3` | .44 | `lx1`'s record from the file, the list empty: shots, open, take, seat, flick, shot | 6 to 4; 4 out; took a load; in at 0.1 cm, count 6; closed by a flick at 5 degrees; 6 to 5 |
| `lx4` | .44 | `lx1` with the ejector rule fixed | as `lx1`, and `ejector WeaponMagazineChild2\|push 0 -1.40 0`; one chamber |
| `lx5` | double-barrel | `sBreechWeapons` as it is, a shot | `ShotgunShellL:1` chamber 0 at (-1.45 -0.85 3.00), `ShotgunShellR:1` chamber 1 at (1.45 -0.85 3.00); 2 to 1 |

**A chamber a push** (`bBreechChambers`, 2026-11-08, repo off). The user's NVVR design for separate chambers (`SpentSince` and NVVR's chamber order, the user's own code): as it opens only the spent cases come out and the live rounds stay, and each push loads one chamber, a shell in the hand at a time. Only for a load in as many chambers as the gun holds: the double-barrel's 2. A gun of one chamber, the revolvers, empties whole as before, as the game's own reload does.

- *Which chamber is which.* The game never says which barrel fired, so chambers 0 to count - 1 hold the live rounds and count to the count at the last close - 1 the spent cases (`ChambersNow`, ReloadLogic.h, tested). The chambers go in the order of their shapes' names, `ShotgunShellL` first, so a shot spends the right barrel and the left keeps its round. A case stays drawn in its chamber until the gun opens.
- *Drawing.* `Wanted` carries the chambers as bits: in place, falling and which one is in the hand. Each of the load's shapes is drawn by its chamber's bit. A shell in the hand is held by its own middle (`inChamber`), so it goes in at that chamber's middle, and a shell let go of falls from there. The cases thrown out together fall from the load's middle, keeping their spacing. A load of them all sets every bit or none, so the revolvers draw as before.

| Run | Gun | What | Result |
|---|---|---|---|
| `ch1` | double-barrel | a shot, open, a shell, flick | 2 to 1; "1 spent out, 1 live staying in their chambers; count 1"; a shell for chamber 1; in at 2.1 cm, count 2; closed by a flick. The dump while open: the left chamber's shell in, the right empty; seated, both in. The shot after came past `QUIT` |
| `ch2` | double-barrel | both fired, open, two shells, flick, a shot | 2 to 1 to 0; "2 spent out, 0 live"; chamber 0 in at 2.1 cm, count 1; chamber 1, count 2; flick; 2 to 1. Dumps: both empty with a shell in the hand, then the left in with the second in the hand |
| `ch3` | .44 | `bx3`'s path, the switch on | as `bx3`: 6 to 5; 5 live out; the moon clip in the fingers; in at 0.0 cm, count 6; flick; 6 to 5 |
| `ch4` | double-barrel | `ch1`'s path, the switch off: the control | 2 to 1; "1 live rounds out"; both chambers empty in the dump; both shells in at once, count 2; flick; 2 to 1 |

**Spent bullets hidden** (2026-11-08, with `bBreeches`). A chamber holding only spent cases has its bullet shapes (`sBreechBulletShapes`) drawn hidden, in the gun or thrown out, so the .44 shot dry shows empty cases. `Wanted.chambersSpent` carries the chambers: for a load of them all, spent while it's shut with the count at 0, or opened with no live round in it until it's thrown out; for separate chambers, `ChambersNow`'s spent ones and those thrown out. A load in the hand is fresh, so it always shows its bullets. The render thread's half-second line counts the bullet shapes it hid.

| Run | Gun | What | Result |
|---|---|---|---|
| `ch5` | .44 | fired dry, open, a moon clip, flick | 6 to 0 in six shots; shut and empty, 1 bullet shape hidden; opened with 0 live, still 1 while it falls; in the hand and seated, 0 |
| `ch6` | .44 | a shot and open (5 live out), reload, fired dry, open | the live load falls with 0 hidden, the spent one with 1. Dumps looking down didn't find the load: it lands under the arm |
| `ch8` | .44 | the muzzle turned to the camera, full and then fired dry | full: the bullets' noses in the chamber mouths; dry: the same chambers empty (`shots/dumps/ch8/cylinder-full-then-dry.png`). `ch7`'s pose aimed the muzzle at the body |

**Kept when put away** (2026-11-08, with `bKeepCount`). `KeepGun` keeps a breech gun's state with its count: open or shut (a load in the hand goes back), its load in, out or about to fall, and the count at its last close, which says what's spent in its chambers. Drawn again it comes back as it was. Two things were wrong on the way:

- *The put-away guard.* The game empties a gun a frame before it's gone, and the guard that tells that from a shot only waited when more than one round was in. Put away open with one live shell (`ch9`), the 1 to 0 was taken for a shot and the shell lost. It now waits for any drop while the breech is open, which can't fire.
- *Measured mid-animation.* A gun equipped from the console with the weapon out was measured 0.08 s in, inside the weapon-swap animation: the double-barrel's barrels at (-5.7 4.5 3.0) on the gun, both shells on one spot, so one chamber, and the seat 20 cm off (`ch9`, `ch10`). The weapon state read drawn all along. `PoseParts` now measures only once the state is sheathed or drawn and `WeaponMagazine` has held still for the measuring frames; the redraw waited 0.32 s (`ch11`).
- *Measured in the Pip-Boy* (the user's play test, 2026-11-09). Equipped in the Pip-Boy, the game's paused and the equip animation waits for it to close, so `WeaponMagazine` held still in the equip pose and the measuring frames ran out in about 25 ms: every cell gun's well, and the gates of the Broadsider, Fat Man, Gamma Gun, Harpoon Gun and lever rifle, were measured at (-5.7 4.5 3.0) or the gun's origin, so nothing went in where the gun draws its slot, the Tesla seated in the air, and the lever rifle's lever was put back off the gun. Nothing now counts as still while the game's paused (`UI::GameIsPaused`), and the waiting line says "the game paused". The user's next session: the Institute rifle `05a665` and `1633cc`, both equipped in the Pip-Boy, waited through it and were measured after it closed at (-1.78 6.78 4.30), the same as `cpr2`'s from the console.

| Run | Gun | What | Result |
|---|---|---|---|
| `ch9` | double-barrel | a shot, open, put away, drawn again, a shell, flick, a shot | kept with 0 loaded (the guard); measured mid-swap, one chamber; the shell let go 20.1 cm off |
| `ch10` | double-barrel | the same, the guard fixed | kept and drawn again with 1, open; still measured mid-swap, the seat 20.2 cm off |
| `ch11` | double-barrel | the same, measured once still | "kept as it's put away: open, 1 loaded"; measured with 2 chambers and the barrels at (0.0 15.4 0.2); drawn again open, the dump with the left shell in; a shell for chamber 1, count 2; flick; 2 to 1 |
| `ch13` | .44 | a shot, open, put away, drawn again, load, flick, a shot | kept open, 0 loaded, the load out; drawn again so, the dump with the cylinder out and empty; in at 0.1 cm, count 6; flick; 6 to 5 |
| `ch12` | Hunting Rifle | the stillness wait on a box gun | measured after one waiting frame and 9 more; 5 to 4; the bolt holds the trigger as before |

**The ejector's push** (`fBreechEjectorSeconds`, 0.3 by default as `rm3` measured, 0 not drawn; 2026-11-08). A learned `sBreech` with an ejector has the shapes turning with the opener that are under that node marked at measuring. As the load is thrown out, its own clock pushes them along the record's push, on the opener's frame, out in the first half and back in the second, before the opener's turn so a cylinder turned by a shot doesn't change it. The opener's learned shift was drawn already, with its turn (`TurnOf`); the .44's is 0. A gun from `sBreechWeapons` has no ejector known, and a listed gun is never learned, since only a gun the game reloads is, so the user's .44 needs learning once off the list to get it. The tests used `lx4`'s record in a Weapons INI (`WEAPONSINI=shots/work/weapons-44-learned.ini`) instead of learning each run.

| Run | What | Result |
|---|---|---|
| `ch14` | the .44 with `lx4`'s record, open, 0.3 s | "the ejector 'WeaponMagazineChild2': 1 shapes on it, pushed (0 -1.40 0)"; `44MagnumEjector:0` drawn at y -3.54 on the opener 0.54 out and -2.79 home: 0.75, which is 0.54 of 1.40 |
| `ch15` | the same at 2 s, dumped 0.8 out and home | the star standing out of the cylinder's back on its rod, then flush (`shots/dumps/ch15/ejector-out-then-home.png`). 0, the off setting, wasn't run |

`lx1` to `lx3` ran without `withini.sh`: their records went into the user's NGVR-Weapons.ini and testrun left the repo's NGVR.ini installed. Both were put back from the reference copies; `lx4` on ran inside it.

**The hammer by hand** (`bHammers`, off in the repo; 2026-11-08). The user's NVVR design (`StepHammer` in `nvvr-hands/src/MagazineLogic.h`, `Cock` in `Magazine.cpp`): a shot leaves a single-action revolver's hammer down and the trigger only clicks; the left grip within `fHammerReachCm` (12) of its pivot takes it, and drawn `fHammerPullCm` (2) back along the barrel or down, it's cocked, with the gun's bolt home sound (`sHammerSound` blank) and a pulse in both hands. Let go short, it falls back down. NVVR's back and down were FNV's gun frame (-x, -y); here they're the gun's -y and -z (`HammerAlong`).

- *What the game does.* `sLogNodes=WeaponExtra1` on the Western (`cm1`) and the .44 (`cm2`): the hammer rests cocked, turned 45 degrees about its own x (rows (0 .704 .710), (0 -.710 .704)); each shot drops it to straight in 0.24 s, it sits there 0.33 s, and the fire animation's thumb brings it back to 53 and settles at 45. Both guns carry the bolt-action flag (`00400100`, `00600100`), which is what plays that cycle. The .44 is animated the same way, so it can go on `sHammerWeapons`; the default is the Western alone.
- *Which guns.* `sHammerWeapons` (plugin|id, `dlcnukaworld.esm|0415b3`), opened by `bBreeches`. The hammer is `sHammerNode` (`WeaponExtra1`), or for a gun without that node the node holding a shape with "Hammer" in its name. Its rest is taken at measuring, and for a listed gun the stillness wait now watches it too: the .44's was a degree short at the end of its equip animation (`cm2`).
- *How far it falls.* The game's own, learned as `bWorkBolt` learns the bolt: for a second after each shot, in each frame the game wrote the node, the turn from rest (`AxisOfTurn`), the widest kept and handed over when the second ends, per form for the session. `sHammerTurn` (`1 0 0 45`, `sBreech`'s turn) is used until then; blank leaves the first shot the game's. A test turns `cm1`'s two matrices into (1 0 0), 45 and back.
- *Drawn.* Every frame while the gun's cocked by hand, `rest x AxisTurn(axis, degrees x (1 - share))`, so the game's thumbing never shows.
- *The trigger.* Withheld while the hammer's down and there's a round, with the game's `attackFailSound`. The breech's click now waits for the trigger to have been withheld the frame before, as the bolt's does, so the press that fired the shot never clicks. The grip at a down hammer is the reload's (`OwnsGrip`), not the two-handed hold.

| Run | Gun, setting | What | Result |
|---|---|---|---|
| `cm1` | Western, game's | `sLogNodes=WeaponExtra1`, three pulls | as above. QUIT counts from the startup commands, about 6.5 s before fake time 0, so the third pull was after it quit |
| `cm2` | .44, game's | the same, two pulls | the same motion |
| `cm3` | Western, on | finding the hammer | "the hammer 'WeaponExtra1', by sHammerNode, with '44MagnumHammer:0'"; the left controller's place for it logged |
| `cm4` | Western, on | pulls at 19 and 20.5, the left hand to the hammer, 1 cm then 4 cm down, a pull at 24.5 | the 19 s pull didn't fire (nothing withheld, no "prepare launch"; see below); the 20.5 one did, the hammer down; taken 0.1 cm from it; 0.38 back; cocked at 4 cm; let go cocked; fired at 24.5 and down again. The learned fall 45 about (1 0 0) |
| `cm5` | Western, off | `cm4`'s path | fired at 19, 20.5 and 24.5. Pixels at 21.4 s, both runs a shot at 20.5 and the game's thumb raised: down in `cm4`, cocked in `cm5`; the same at 25.6 s (`shots/dumps/cm4/hammer-on-against-off.png`) |
| `cm6` | Western, on | a shot, two pulls with it down, cocked by hand, a shot, a pull | fired at 19; 20.5 and 21.8 "the trigger with the hammer down" with sound 1DACD and no shot; taken, cocked, let go; fired at 25.5; 27.2 withheld |
| `cm7` | Western, on | the learned fall handed over once; meant to let it go short | one line, "drops this hammer 45 degrees about (1.00 0 0)", 1 s after the shot. The 19 s pull missed again, so the let-go came before any shot; the hammer taken 1.0 cm from it, cocked 3 cm on, fired at 25.5 |
| `cm8` | Western, on | a shot, a pull, drawn 1 cm and let go, a pull, taken again and cocked, a shot | fired at 19; 20.5 withheld; taken 0.1 cm from it, 0.39 back at 1 cm (the gun's tipped, so 1 cm down the head is 0.78 down the gun); "let go, short of cocked: down again"; 23.5 withheld; taken 1.0 cm from it, cocked; fired at 26.5 |
| `cm9` | Hunting Rifle, on | the stillness wait watching the hammer node only for a listed gun | measured after one waiting frame and 9 more, as `ch12`; 5 to 4 |
| `cm10` | Western, on | the same, a shot and two pulls | the hammer found and measured in 9 frames; fired at 19, down; 45 learned; 20.5 and 22 withheld |

*The thumb after a shot* (`bHammerThumbStill`; play-test item 28b, 2026-11-10; repo off, on in the user's INI). The user, on the Pipe Revolver: "the stick flick hammer works, but before that happens, the game's own hammer animation plays (but doesn't do anything)". The hammer node stays where NGVR draws it, down (`rvh1`, `sLogNodes=WeaponExtra1`: one change at the shot, none after). What moves is the gun hand's thumb: the fire animation brings it up to the hammer about 0.6 s after the shot and back down. The gun hand's fingers are the animation's while it holds a gun. Now, while a listed gun's hammer is down by hand (`reload::HammerDownByHand`, lapsing 200 ms after Update last said so), the three thumb bones are written back to their locals from the last frame it wasn't. `shots/work/rv.sh` (the user's INI, Sanctuary, the Pipe Revolver drawn and held up, a shot at 16 s and dry pulls at 17 and 17.7, the left eye every 0.15 s, `sLogNodes` on the hammer and the right thumb):

| Run | bHammerThumbStill | Thumb bone changes, 16 to 18 s (15 to 16 and 18 to 20: none) | The thumb in the stills, 16.6 to 16.9 s |
|---|---|---|---|
| `rvh4` | 0 | 71; `RArm_Finger11`'s first row from (0.434 -0.635 -0.639) to (0.289 -0.201 -0.936) | up over the cylinder to the hammer |
| `rvh3` | 1 | 0 | low by the grip |

Not run: the Western and the .44, which take the same path.

*The missed first pull.* Of 82 runs in `shots/dumps` with a pull at 19 s and a shot, 9 fired first at a later pull: `bx1`, `bx2`, `bx6`, `ch3`, `ch5` (revolvers, before the hammer), `be4`, `rm1`, and `cm4`, `cm7`. On the pull's frame nothing is withheld and the game never starts the shot ("prepare launch" isn't logged). Two of five runs with the hammer missed (`cm6`, `cm8` and `cm10` fired at 19), against 7 of 79 without it and 5 of the revolver runs listed: consistent with the game's own miss, not proof the hammer has no part in it.

**The thumb** (`bHammerFlick`, off in the repo, on in the user's INI since 2026-11-09). The user: the Western had to be fanned by the other hand while the .44 played the game's own cocking; "Make it so a grab + stick flick back on the gun hand flicks the hammer as well as fanning using the other hand", and the Pipe Revolver "also needs the cocking". With the hammer down, a round to fire and the breech shut, Reload publishes that the hammer can be thumbed (`HammerThumbable`, a timestamp that lapses after 200 ms so a skipped Update can't leave it set). Input then latches the gun hand's grip as the hammer's until it's let go: it's held back from the game (the user's `sRightGrip=Melee`, the gun's bash) and from the `bOffHandCarries` carry (`input::HammerHasGunGrip`). A flick down of the turning stick begun with that grip asks for the thumb (`ThumbHammerAsked`); the next Update cocks it (`ThumbHammer`, with tests), with the hammer's sound and a pulse in the gun hand. The flick is swallowed until the stick comes back, so it's never `sTurnStickDown` (Sneak). Only with the turning stick on the gun hand. The .44 (`fallout4.esm|0ce97d`) and the Pipe Revolver (`fallout4.esm|14831b`, its hammer `WeaponExtra1` too) are now on the default `sHammerWeapons` with the Western. `shots/work/hf.sh`: three shots, the grip at 21.5 s, the stick back at 21.8 and up at 22.1, the grip let go at 22.4, shots at 23.5 and 25.

| Run | Gun | Result |
|---|---|---|
| `hf1` | Western | not the case: the first shot after the draw missed, so the hammer was still cocked at the flick |
| `hf2` | Western | the grip the hammer's, "thumbed back by the gun hand", the 23.5 s shot fired, the 25 s one withheld; no sneak |
| `hf3` | .44 | the same |
| `hf4` | Pipe Revolver | the same |
| `hf5` | Western, off | "a flick down presses sneak"; the hammer stayed down |

**Not done.** On a revolver the whole load still falls, as the game's does. Shut with one round left and put away, the gun comes back empty: the count dropping from 1 can't be told from a shot. The hammer's learned fall isn't saved; each session's first shot of a gun uses `sHammerTurn`. No cock sound of the game's own was found in `Fallout4.esm`'s names, so it's the gun's bolt home sound.

### The weapon out of the hand while a laser shows (`[Laser] bHideWeaponInMenus`, `bHideWeaponInQuick`, `bHideWeaponInSettings`, off)

The user, 2026-11-11, through the menu and HUD list: "Hide the gun in the hand while a laser shows (menus and PALM)". The laser comes from `[Laser] iHand`, the gun hand by default, so the beam came out of a gun. Each key covers one laser: the game's menus on the panel, the Pip-Boy's included (`panel::LaserShows`, the panel's own flag for a beam drawn this frame), the quick menu (`menu::QuickOpen`) and NGVR's settings (`menu::IsOpen` but not the quick menu). While one shows, `Hands.cpp` culls the first-person weapon node, the bone the model hangs under, and shows it again when none has for 3 frames running (`StepLaserHide`, `HandLogic.h`, tested): the panel's flag is set on the render thread, so a read between its reset and its setting mustn't flash the weapon back. The node is culled only if it isn't already, and shown again only by what culled it: the game culls it itself while the Pip-Boy is open (hgw1's dump at 24 s), so there NGVR leaves the node alone, but the sight, scope and body still go, as they follow the wish, not the node. It's shown again only while the weapon is drawn: the game culls the node itself while the weapon's put away (hgw2) and shows it on the draw, so a weapon put away while hidden is left to the game. Not run, as nothing in the harness puts a weapon away while a menu's open; hgw4, with this, repeats hgw3. A new skeleton leaves the old node alone and hides the new one. The line and hulls are read from the model under the node (`partsOf` starts at the model), so an equip made in the Pip-Boy is measured as usual.

The settings and quick menus don't pause the game, so a hidden weapon that stayed in the physics world would still push things and land swings. So while it's hidden `WorldWeapon` says there's none: its body and parts go, and are made again when it comes back (a rifle's eight hulls took 3 ms, wsh1). The line stays, so bare fists don't take over. Its laser sight and its scope's picture go too.

`shots/work/lh.sh`: Sanctuary, the 10mm drawn by the trigger at 17 s; the pause menu opened by the left menu button (Start) at 21 s and closed at 25 s; the quick menu opened by a right stick click at 29 s and closed at 33 s; NGVR's settings opened by both stick clicks from 37 s and closed by right B at 41 s. The left eye every 4 s from 20 s.

| Still | Menu | hgw3, on: the weapon node | hgw0, off | Source |
|---|---|---|---|---|
| 20 s | none | shown | shown | flipbook dump |
| 24 s | pause menu | culled; the laser from an empty hand | shown | flipbook dump, still |
| 28 s | none | shown | shown | flipbook dump |
| 32 s | quick menu | culled; an empty hand | shown; the 10mm in the hand, the laser through it | flipbook dump, still |
| 36 s | none | shown | shown | flipbook dump |
| 40 s | settings | culled | shown | flipbook dump |
| 44 s on | none | shown | shown | flipbook dump |

| What | hgw3, on | hgw0, off | Source |
|---|---|---|---|
| "the weapon out of the hand" | 3, one for each menu, each followed by "back in the hand" as it closed | none | logged |
| the weapon's bodies made | 4: at the draw, and within 11 ms of each return | 1, at the draw | logged |
| the sight's readings in a menu | all off | all on | logged |

hgw1, the first run, opened the Pip-Boy instead of the pause menu and found the game had culled the node itself, while the sight still drew; that's what moved the sight, scope and body to follow the wish. hgw2 never drew the 10mm (a 0.2 s trigger; 0.5 s since) and proves nothing. Not run: a scoped gun, a container or barter menu, a conversation, left-handed, a headset.

### The HUD's notifications as a piece (`[HandHud.Notifications]`), and the marker types (items 5 and 7 of 2026-11-11)

The user, through the menu and HUD list: "If the HUD's notification/quest area can't be positioned already, add position settings", and "Configurable extra floating HUD items (e.g. the placed map marker)". No code changed for either.

**Notifications.** Any part of the HUD movie can already be cut out and hung on a hand or before the eyes (`[HandHud]`, above), so this is a ready piece, `[HandHud.Notifications]`, in `NGVR.ini` after the workshop's. The movie's dump (hnm2, `bDumpHudMovie` at a flipbook frame, 25 caps and 50 XP given at 10 s) shows one group in the top left, `HUDNotificationsGroup_mc` at (61 36 347 337) in stage units, whose parts lie over one another: `QuestVaultBoy_mc` (64 77 222 157), `QuestUpdates_mc` (61 244 180 65, "Started", "OUT OF TIME"), `ObjectiveUpdates_mc` (64 308 344 28), `XPMeter_mc` (62 308 266 65), `Messages_mc` and `TutorialText_mc`. So it's one piece of the whole group. Its default is `sOn=head` 2 m ahead, at the place and size the overlay gives it with `[UI]`'s defaults: in the left eye's still the overlay's corner sat at tangents -0.46 across and 0.18 up, and 347 units filled about 0.35 of tangent. Named in `sPieces` it looks the same, and `sMount` and `fMetresPerUnit` move it.

| Run | `sPieces` | `sMount` | The notification in the left eye, 900 px | Source |
|---|---|---|---|---|
| hnm2 | without | | on the overlay, left of centre, about (240-340, 320-410) | still |
| hnm3 | with | -0.4,0.17,-0.9, `fMetresPerUnit` 0.001 | one copy, (230-335, 305-415): cut from the overlay, drawn as the piece | still |
| hnm4 | with | 0.3,0.17,-0.9 | right of centre, (555-660, 300-415), nothing left at the old place | still |
| hnm5 | with | the default, -0.9,0.36,-2, 0.002 | where hnm2 has it, the same size | still, cropped side by side |

**Marker types.** `[QuestMarkers] sTypes` already takes any of the game's ten marker types (`MarkerIconTypes`: 1 quest, 2 quest door, 3 the one you set on the map, 4 enemy, 5 location, 6 targeted enemy, 7 your power armor, 8 Dogmeat, 9 companion, 10 recon), and the user's has 1, 2 and 3, so the placed map marker is drawn in the world when the HUD floats it. The doc now names all ten. The hook sees only what the HUD's update floats: hnm1, with all ten listed and Codsworth made a companion and moved to the player, logged one marker, the quest target. The map marker isn't proven: the harness can't place one without clicking on the Pip-Boy's map. Markers the game never floats, such as a companion's or the power armor's place, would need NGVR to find those references and draw them itself; not built, as the item's scope beyond the map marker isn't clear.

### Laser sight (phase 6, `Sight.cpp`, `[Sight]`)

On by default, for the user to judge. From the muzzle node along its +y, a ray as the game's line of sight goes (layer 41) out to 3500 units, and a beam to where it stops with a dot there. Hands works it out on the render thread once the gun's placed, so recoil, the two-handed grip and a gun pushed back from a wall all move it, and turns it from first-person space into tracking space with `GameToTrack`, the inverse of `TrackToGame` (tested both ways). It was drawn over the eye's picture with the HUD, the way the menu laser is, so nothing hid it, a hand between the eye and the beam included; since 2026-11-07 the gun, the hands and the world hide it (`bDepthTest`, below). The dot stays the same size to the eye at any distance (`FacingEye`, tested).

Proof (`ls1`, against `ls0` with it off): with the gun held 10 degrees down, the log put the far end on a bush 5.7 m from the muzzle, and the stills have a red dot on that bush in both eyes, 60 px apart at 800 px. That's what the eyes' asymmetric frusta and a point at that distance predict (56 px plus 4). A faint beam runs from the muzzle to it. With it off, 1 or 2 stray red pixels, none there. **Bullets land on the dot, aimed down too** (`tools/t/dn.sh`). The 10mm held 0.3 m below the head and 0.35 m ahead, the head looking down at where it points, a still before and after a pull of the trigger (this one rolled an automatic receiver: nine shots). Also the check for Daytripper4's `ProjectileDownwardAiming`, FO4VR's fix for "bullets collide at feet, if guns are aimed downward".

| Run | Aim | Result |
|---|---|---|
| `dn1` | 60 degrees down, the dot on the road 1.1 m ahead | one cluster of holes, centred on the dot |
| `dn2` | 85 degrees down, the dot 0.5 m ahead, by the feet | the holes on the dot |

In the headset: whether the dot's size and the beam's strength suit, and whether bullets still land on it at range, where the game's cone of fire spreads them.

**Drawn as light (`bGlow`, on, `fBeamDegrees`, `fHaloWidth`, `fDotCentimetres`, `fDotMinDegrees`).** The user, 2026-11-06: it "doesn't look like a laser. See NVVR for its implementation." NVVR's `GlowBeam` and `RoundDot` (the user's own code) as one D3D11 shader, `Blit.cpp`'s `PSGlow`: a core 0.1 degrees wide as the eye sees it, normally blended, in a halo six times as wide added to what's behind, at 0.55 of the core's strength and fading to 0.3 of that at the far end; and a round spot, its soft rim added and its middle covering, 1.6 times its size round a middle 0.45 times it, lightened towards white. The spot is 1.5 cm where it lands, so it shrinks with distance, but never under 0.3 degrees nor over `fDotDegrees` (0.5). The beam is as wide to the eye at both ends (`sight::BeamStrip`, tested), so in the world its far end is many times wider than its near one, and the shader's across-coordinate is carried as u times the half-width over the half-width: plain interpolation over a quad with unequal ends bends the profile along its diagonal. Alphas rose to NVVR's: the beam 0.45, the dot 0.6.

Proof, fake headset, the 10mm (`tools/t/dn.sh`): `lg1` against `lg0` (`bGlow=0`), aimed 10 degrees down at a bush 5.6 m off, left eye at 17 s: the glow's beam brighter with a soft edge, against a hard 1-pixel line, but its spot lost in the bush at the first minimum of 0.12 degrees, which was raised to 0.3. `lg3`, the road 2.3 m off: the spot a small round light at the beam's end. At 0.3 degrees the spot was still faint on the bush (`lg4`): red added to a bright surface barely changes it. So the spot's middle now covers what's behind it, as the beam's core does, and in `lg5` it shows as a clear dot on the bush.

**Hidden behind the gun, the hands and the world (`bDepthTest`, on).** The user's F10 shots had the beam "on top" of the gun. The sight is drawn per eye from `CompositeUI`, inside `CopyWorldTargetTo`, right after DLSS has read the same eye's depth, so the main depth target (kMain, platform slot 2) still holds that eye's. `Stereo.cpp`'s `EyeDepthNow` gives its shader view and the world projection's two terms (camera entry +0x90, row vectors: d = p22 + p32 / z, p22 1.0000085 and p32 -3.00003, a near plane of 3 units, 1 at infinity). The glow's vertex shader passes each corner's clip w, which is metres along the eye's view, and the pixel shader discards where that, less 1%, is beyond what the depth says is there. The 1% keeps the spot on the surface it lands on.

The first-person pass doesn't use the world's encoding. Measured in the depth dump of run `lg2` (`bDumpDepth`, 1307x1307, format 44): 19.7% of the eye between 0.005 and 0.01, the rest 0.5 and up, and nothing between 0.01 and 0.5. The hands read as d = 0.01 (1 - 1/z), a near plane of 1 unit squeezed into the bottom hundredth: the right hand 0.4 m out (the fake controller 0.45 m along the view) gave 0.00964 to 0.00968, which that reads as 39 and 44 cm, and the left forearm at the picture's edge 18 cm. Read with the world's terms the same values would all be 3.0 units. So below 0.01 the shader reads z = 1 / (1 - d / 0.01), and the world's terms only above. Those two constants are in `Sight.cpp`.

Proof (`lgd1` on, `lgd0` off, the 10mm turned so its muzzle is on the far side of the gun from the eye, the road 2.3 m off, left eye at 17 s): with it off, as in `lg3`, the beam starts inside the gun's silhouette and is drawn across its body; with it on, the beam starts at the gun's edge and the spot is still on the road. The same still shows the user's other complaint: the muzzle is on the far side of the gun from the eye, and the beam's first part is drawn over the gun's body.

### Grips, adjust mode and melee

Each weapon has a grip: pitch, yaw, roll, and an offset in metres, in the controller's axes. `[Hands] fGrip*` is the default for guns, `fMeleeGrip*` for swung
weapons, and `Data/F4SE/Plugins/NGVR-Weapons.ini` overrides by plugin and local id (`[fallout4.esm|004822]`). A plugin's load order doesn't matter. The form id comes
from the name of the weapon node's first child (`Weapon  (00004822)`). Nothing drawn: the default gun grip, so an empty hand still points.

Both stick clicks held for `fAdjustHoldSeconds` start adjust mode. With `[Menu] bEnabled` that hold opens NGVR's menu instead, which has a button for adjust mode. The sticks move the grip, right A saves, right B restores, left A goes to the default. While it's on
and until all buttons are up, the pad reads as idle (`hands::Adjusting`), so B doesn't reach the game. Proof: `adj3` cancels and opens no Pip-Boy, then 3 shots.

A gun stays on the controller and the hand follows it. A swung weapon goes the other way round, staying in the hand, since a bat's y axis runs along the hand's -z: laying it
on the barrel's line bends the wrist. A bat is seen upright in the hand (`bat1`).

**The off hand on the gun (`[Hands] bTwoHandAnimationGrip`, off by default, on in the user's installed INI).** With two hands on a gun, the left hand goes where the game's own first-person animation holds that gun, with the animation's fingers, instead of staying where its controller is. It swings there by `TwoHand::weight`, over `fTwoHandSeconds`. The aim still comes from the left controller (`HeldByTwo`), so the gun turns as before and the hand rides on it. ROCK's idea (`AuthoredWeaponGripCapture`, GPL-3.0-only), none of its code, row in `docs/UPSTREAM.tsv`. Each frame, before step 1 moves anything, the left hand and the Weapon bone are composed from the tree's locals (`ModelOf`), as ROCK does it, since the worlds are what was last drawn. That gives the left hand in the weapon's axes, and the left fingers' locals are read too. The game's hold counts only if it's within `fTwoHandAnimationGripMostUnits` (15) of the barrel's line (`OnTheGun`). The last one that did is kept for the weapon in the hand, so a reload or a swap that takes the animation's hand away doesn't take it off the gun. The right arm is now solved before the left, so the left can go where the right has put the gun.

Does the animation write the left hand every frame, or is it reading back what NGVR left? `[Debug] bLogGrip` compares the left hand's local at the start of the frame with what NGVR last wrote to it (after `LayArmsOnBody` too). Run `grip1`, combat rifle: 0.43 to 7.09 apart in every reading, so the animation rewrites it. The game's hold stayed at (-4.01 24.64 -2.91) against the weapon to 0.02 units, while the left controller went to three places off the gun. That's 24.6 units along the barrel, 4 left and 2.9 below: the handguard. The drawn left hand, read back from the bones after the tree update, was 0.00 units and 0.0000 in its axes from that hold in all 19 readings (`grip1c`, 20 in `grip1p`). With it off (`grip0c`), the same read-back has the left hand 13.51 units from the hold on the handguard, then 5.00 after the controller slides along, and turned well away from it (1.49 in its axes). The 10mm's hold is (-3.51 -5.50 -4.07), the left hand cupped under the right, 7.7 units from the barrel, so it counts, and it's drawn there to 0.00 (`grip1p`). Before the weapon is drawn, the hold reads (14.91 -16.84 37.59), well off any barrel, so it doesn't count. `shots/t/animation-grip.png`: off, the left hand is a fist resting on top of the gun; on, it wraps the handguard from below, and stays there when the controller slides 15 cm further along. `shots/t/animation-grip-pistol.png` has the 10mm. `tools/t/grip.sh` runs it; one trigger pull sometimes doesn't draw, so it pulls twice.

Not done: melee weapons, which have no two-handed hold here; a left-handed player; the HUD pieces on the left hand go with it, so on a gun they sit over it, as they already did with the hand at the controller. Not seen in the headset.

Survey of the game's own hold with a gun: SMG (-7.07 -3.58 -4.13), combat rifle (6.94 -1.87 -2.52), laser (6.72 -1.91 -6.62, barrel y (0.87 0.22 -0.44)), bolt (8.39 -1.76 -5.57),
shotgun (6.72 -2.17 -0.10), Fat Man (6.11 -2.38 -0.59). Muzzles run along y of the node.

**The other hand carries the gun (`[Hands] bOffHandCarries`, `fCarryRetakeMetres`, `fCarryRetakeRadiusMetres`; 2026-11-09; repo off).** The user asked whether FRIK had a gun hand-off, then "Port from ROCK". FRIK has none; ROCK has it (its firing grip letting go into the support hand's part carry, and a zone at the grip to take it back, `src/physics-interaction/weapon`, GPL-3.0-only). ROCK targets FO4VR 1.2.72 and runs inside FRIK, so this is its idea written fresh, none of its code, row in `docs/UPSTREAM.tsv`.

- *Taking it.* With two hands on the gun, a press of the gun hand's grip lets that hand go: the gun is kept where it is against the other controller (`gunInOff`, `Carry` in `HandLogic.h`) and goes where that controller goes. The gun hand is drawn on its own controller, with its controller's fingers. The weapon node is put on the gun as `bHandOnLever` does (`rodeRight`). A short pulse on the gun hand.
- *While carried.* The trigger does nothing (`swungNoTrigger`). Shots, the activate ray, walls, `WorldHand` and `WorldWeapon` all use the carried gun (`CarriedGun`). The gun hand can work the bolt (`bWorkBolt`): Reload reads the gun hand for the bolt while carried, and that hand's grip takes it, outside the retake zone. `bHandOnBolt` then draws the gun hand on the bolt instead of the other.
- *Taking it back.* A gun-hand grip press with its palm within `fCarryRetakeMetres` (0.143, 10 units) of the grip along the gun's sideways line, and within `fCarryRetakeRadiusMetres` (0.043, 3 units) of that line: ROCK's two side cylinders. The gun eases back to the gun hand over `fTwoHandSeconds`. The other hand letting go also ends the carry and eases it back.
- *What it costs.* With it on, the gun hand's grip doesn't go to the game while two hands are on the gun or it's carried. So no gun bash while two-handed. Reload's grip claim (`OwnsOffHand`) leaves out the bolt while carried, or the bolt in reach of the gun hand would take the other hand's grip and drop the carry (`cry2`).
- *Not done.* The freed gun hand can't pick anything up or pull anything: Grab counts the gun hand busy while a gun is out (`HandBusy`, `GunOut`), carried or not. Left-handed: every side is `gunSide` or `offSide`, but it hasn't been run. NVVR's hand-off at the action (a held grip at the bolt hands the gun over, letting go hands it back) isn't built. Not seen in the headset.

`shots/work/bolt.sh`, Hunting Rifle, the user's settings, with `bOffHandCarries=1 bLogGrip=1 bLogShots=1 bHandOnBolt=1`:

| Run | What | Result |
|---|---|---|
| `cry1` | Carried, then the gun hand moved off | The node 25.4 from the left hand bone throughout; 7.4 from the right, then 18.7 as it moved off, then 7.4 back |
| `cry1` | Taken back | The palm 0.2 units from the grip; fired, 5 to 4 |
| `cry2` | The trigger while carried | No shot, the count stayed 5 |
| `cry2` | The left hand up 5 cm while carried | The node 25.4 from the left hand bone still; from the right 7.4 to 9.4 |
| `cry2` | The gun hand at the bolt | The carry ended: Reload's grip claim counted the gun hand's bolt reach. Fixed |
| `cry3` | The gun hand works the bolt while carried | "bolt taken by the gun's hand", back 8.9 of 8.9 cm, "bolt worked: count 4 to 4, chambered true" |
| `cry3` | Taken back after the bolt | The palm 0.2 units from the grip; fired, 4 to 3 |

`cry3`'s stills: at 23.6 s the left hand holds the gun and the right hand is open beside the stock; at 27.6 s the right hand is at the bolt; at 31.6 s it's back near the grip. For the gun's controller the bolt is at 5.6 right, -12.8 up, 54.9 forward of the head (the log's test aid line); for the left controller, 11.6, -12.8, 54.9. `cry0` had the left hand at `.1,-.2,-.6`, in the bolt's reach, so its grip took the bolt and the two-hand hold dropped; the run keeps it at `-.75`.

### Recoil and haptics

`OnGameData` zeroes `aimModelRecoilMaxDegPerShot` and `Min` on every `BGSAimModel` and keeps them per form, unless `bViewRecoil`: your head is the camera, so the game's view
kick would throw it. An SMG burst holds heading 44.7, against 45.5 with `bViewRecoil=1`. The gun kicks instead: `GunFired`, on the launch hook, adds the gun's own kick over
`fRecoilReferenceDegrees` (clamped 0.25 to 3) if `bRecoilByWeapon`, `Update` turns it about x and pushes it back (`fRecoilPitchDegrees`, `fRecoilBack`), and it decays over
`fRecoilReturnSeconds`. A pulse goes to the controller: `Headset::Haptic`, `fHapticSeconds`, `fHapticStrength`. Haptics have never been felt, since the controllers were faked.

**Each gun's own aim model (`[Hands] bViewRecoilEquipped`, 559f195, repo off, on in the user's INI).** With `bViewRecoil=0`, zeroing the forms at load meant a modded gun's runtime aim model, copied from the form at equip, was zero too, so `bRecoilByWeapon` gave every modded gun the reference. With this key the forms are left alone; at a gun's first shot `EquippedKick` reads its equipped copy (`EquippedWeaponData`+0x20), keeps the average of its max and min, and zeroes the copy, so the view stays still. `rke1` (off) 1.50 from the reference; `rke2` (on) 1.25 from the copy, the pitch flat at -2.200; `rke3` (`bViewRecoil=1`) the pitch -2.2 to -11.45. `rcq1`, the user's INI: the Hunting Rifle's copy 5.20 degrees, its strength clamped to 3.

Each gun's own kick on the user's INI (`batch-428.sh`, `batch-430.sh`; one hand 3 for rifles, shotguns and heavy guns, 1 for pistols; a laser 0.3 in any hold; strength = the copy's degrees / 1.5, clamped 0.25 to 3). Measured in the log, not felt:

| Run | Gun | Its copy's kick | Strength | One hand | Two hands |
|---|---|---|---|---|---|
| `rcq1` | Hunting Rifle | 5.20 | 3.00 (clamped) | up 36.00, back 9.00 | up 12.00, back 3.00 |
| `rcq2` | 10mm | 1.25 | 0.83 | up 3.33 (pistol 1) | not run |
| `rcq3` | Combat Shotgun | 3.60 | 2.40 | up 28.80, back 7.20 | up 9.60, back 2.40 |
| `rcq4` | Laser Gun | 0.81 | 0.54 | up 0.65 (laser 0.3) | up 0.65 |
| `rcq5` | Minigun, 41 shots held | 0.15 | 0.25 (clamped) | up 3.00 a shot, at most 7.93 together | not run |


**Recoil for the kind of gun and the hold (`[Hands] bRecoilProfiles`, `fRecoil<Family>OneHand`, `fRecoil<Family>TwoHands`, `fRecoilLaser`, `fRecoilPowerArmor`; 2026-11-09; repo off).** The user asked for ROCK's recoil profiles. ROCK's idea (`weapon/recoil/RecoilProfiles.h`, GPL-3.0-only), none of its code. ROCK's percentages scale FO4VR's own recoil, which NGVR doesn't have, so its numbers don't carry over; NGVR's are multipliers of its own kick, 1 being the kick as it was. `GunFired` sorts the gun (`RecoilLogic.h`, tested) and stores a scale (`g_kickScale`). `Update` multiplies the kick by it where it's drawn (`KickOf(s_kick * kickScale)`), so the kick's ceiling of 3 and how it dies away are as they were, and a scale of 1 changes nothing (`rcp2`). The pulse doesn't change with it.

- *The family.* From the instance's keywords, as its mods leave them, else the weapon's (`InstanceData::keywords`, +0x80). By editor ID, which a keyword keeps (`BGSKeyword::formEditorID`, +0x20): a laser (`WeaponTypeLaser`, `LaserMusket`, `GatlingLaser`) first, then `HeavyGun`, `Shotgun`, `Pistol`, then a rifle (`Rifle`, `AssaultRifle`, `GaussRifle`, `Sniper`), else other. Several guns have no pistol or rifle keyword in their own record and get one from their mods: the assault rifle, Gauss rifle, Deliverer, pipe guns, laser and plasma guns (Fallout4.esm read directly). The keywords' form IDs, from ROCK's table, are a second source: `OnGameData` checks each against its editor ID and logged 7 of 7. A third: Fallout4.esm's KYWD records give the same seven.
- *The scale.* A laser's own in any hold, else power armour's in any hold, else the family's for one hand or two (`g_twoHandsOn`). The defaults are guesses for the headset: two hands 1 for all, one hand 1.5 for rifles, shotguns and heavy guns, 1 for pistols and others, lasers 0.3, power armour 0.5. Heavy one-handed was 2 for `rcp4`, where a minigun burst turned the gun up 21.1 degrees, against 10.6 at 1; it's 1.5 now.

`shots/work/bolt.sh`, `bLogShots=1 Reload.bWorkBolt=0`, one shot at 19 s with one hand, then the left grip on the barrel and a shot at 22 s. The "kick drawn" line is logged in `Update` on the frame the kick lands, from what `KickOf` gets:

| Run | Gun | Family, keywords | One hand | Two hands |
|---|---|---|---|---|
| `rcp1` | Hunting Rifle | rifle; Rifle Ballistic Sniper | 1.50, up 6.00 degrees, back 1.50 units | 1.00, up 4.00, back 1.00 |
| `rcp2` | the same, `bRecoilProfiles=0` | not sorted | up 4.00, back 1.00 | up 4.00, back 1.00 |
| `rcp3` | Combat Shotgun | shotgun; Rifle Ballistic Shotgun | 1.50, up 6.00 | 1.00, up 4.00 |
| `rcp4` | Minigun, trigger held 2.5 s | heavy; Ballistic HeavyGun Minigun | 2.00 then; 41 shots, at most up 21.13 | not run |
| `rcp5` | Laser Gun | laser; Laser Automatic Rifle, from its mods | 0.30, up 1.20 | 0.30, up 1.20 |
| `rcp6` | 10mm | pistol; Pistol Ballistic | 1.00, up 4.00 | not run |

Not run: power armour; a gun whose mods change its family mid-play (the keywords are read at each shot, so it should follow). Not felt in a headset.

### Melee (phase 6, `Melee.cpp`, `MeleeLogic.h`, `[Melee]`)

Each game-thread frame with a weapon drawn (`AfterUpdate`, after `physics::Update`), the strikers are what's in the right hand (`hands::WorldWeapon`, a gun only under `bGunBash`) or both fists (`hands::WorldHand` plus `fHandLengthUnits`) with nothing held. Above `fSlowestMetresPerSecond` at the far end, three rays go as `iRayLayer`: the far end's path, the path at 0.6 along it, and along the whole line as it is now. A ray that ends on a living actor who isn't you lands a blow, once per target per `fCooldownSeconds`, with a pulse to that controller. Holstered, nothing strikes.

The way in, from the Address Library and the decompile. `HitFrameHandler` (vtable 846835) queues command 9 (2231141, 2229201) on `ProcessLists`. The queue's executor 2229323, case 9 at +0x7BA, calls the hit frame 2231149, which finds its targets by reach and cone and calls **2231181 once per target, `(attacker, target, equip index, projectile or 0)`: the blow**. `LandBlow` calls that with our own target. `bNoNativeHit` hooks the call at 2229323+0x7BA and drops the player's hit frame; everyone else's goes on. The hook at 2231181+0x28B, on HitData's melee setup 2236845, scales `healthDamage`, `totalDamage` and `physicalDamage` by the swing's speed (`fDamageAtSlowest` to `fDamageAtFastest`) and writes the contact into `DamageImpactData`. `REL::THook` is a hook at a call only, so both are call sites.

What a swing is: `Carried` moves last frame's line by the player's walking and by a change in `PlayYaw - PlayHeading` (the stick or a snap turn, which go round the camera; turning your head doesn't change it), and speed and rays go from there. A line measured afresh (`line.serial`) resets, or it counts as a swing: the rifle showed 124.9 m/s on that frame. The attack button is masked with a melee weapon drawn (`bTriggerSwings`), since it'd only play the game's swing and land nothing. The right grip still sends RB, which plays the game's bash and lands nothing.

Bare fists (2026-11-09, the user's play test). With `bFists=1` the trigger still reached the game with bare fists out, so each press threw the game's punch too: its action points, whoosh and shake. Bare fists out (drawn, nothing in the weapon node, `hands::FistsOut`, logged as "bare fists out") are now masked as a melee weapon is, unless `bTriggerSwings=1`. `shots/work/fist.sh NAME SWINGS`: triggers at 17, 18.5 and 20 s, the grip (`sRightGrip=Melee`) at 22. `fist2` (1): the player's hit frame at 18.5 and 20 s. `fist4` (0): fists out at 17.1 s, no hit frame from the triggers, one from the grip's bash. `fist1` and `fist3` showed no hit frames but couldn't show the fists were out; that's why the log line was added.

Proof, all with faked controllers and a brahmin (DR leaves 10.82 of the bat's 17.6). Fake input moves in steps, so a sweep has to be small steps to read a true speed: `tools/t/ml.sh`, `SPEEDS="metres a second:seconds ..."`, entries 8 ms apart. Past 128 KB of `sFakeInput` the shell refuses it.

| Test | Result |
|---|---|
| Bat at 2.3, 3.3, 6.5 m/s (`ml2`) | 6.9, 8.6, 13.5 of health; 0.64, 0.79, 1.25 of 10.82, and health falls by just that |
| The game's own swing, trigger, hook passing (`ml9`) | 10.82, flags 40000: ours matches before scaling |
| The game's own rifle bash, right grip (`ml8`) | 4.2, flags 60000, its `meleeAttackGun` data |
| Rifle swung (`ml5`) | 4.2 scaled, flags 40000 |
| `bGunBash=0` (`ml5b`) | no blows |
| Fists (`ml4`) | 4.2 scaled (3.3 to 5.3) |
| Snap turns with a bat held out, past a brahmin (`ml6`) | far end 77 to 109 m/s in the world, 0.0 in the room; no blows |
| The player's own hit frame with the trigger (`ml3`) | dropped, logged |
| A raider and Codsworth fighting (`ml3`) | their hit frames pass: 3.5 on him, 74.6 on the raider |
| Killing blows (`kc1`, `kc0`, `kc2`, at 3 and 50 times) | no crash; the body moves 85 to 107 units, contact on or off |

The false trail: `meleeAttackState = kBash` (6, bits 25-27 of +0x130, in `ActorState.h` and in 0x140cd2260) makes the setup take its bash route, flags 48000 and 0.06 of health, a formula from strength and the weapon's weight. The game's gun swing doesn't go that way at all. `HitData.flags` from the game's own bash is the measure.

A blow has no attack data, since no animation set `HighProcessData::attackData`: `attackData` null, so a multiplier of 1, no attack spell and no power attack flag or perk entry 0x1C. Stagger doesn't read it (0x140e38100). The race's map has `meleeattackPowerStart` at 1.5 and `meleeAttackGun` if a fast swing should be a power attack. A ray's `normal` on a body reads (0, 1, 0) however it arrives, so the impact's normal goes against the swing. `bImpactAtContact` shows no difference you could measure in where a body goes.

Not proven: a real arm's speeds against the 1.5 and 6 m/s, haptics, the player as target of an NPC's blow, a raider crippled by a first blow (flags 40100) falls below chest height and the test's sweep didn't reach it again, a swing's sound (the game's comes with its animation, which no longer runs).

**Locational damage (`bLimbAtContact`, off in the repo, 2026-11-11).** The user: "if dismemberment/locational melee damage mods exist, build off those". None with source was found (`docs/DRS.md`), so it's the game's own. A blow's limb comes from the setup's limb finder (2236863, called at 2236845+0x677). With no projectile it picks into the target's 3D along the player's eye, and when that finds nothing, as on every NPC tried, it takes the node nearest a point by the attacker. So every blow on a raider facing the player crippled its left arm, wherever it landed. With the setting on, during NGVR's blow the eye looks along the swing through the contact (2236863+0x51D, `call [rax+0x738]`, GetEyeVector, patched in place as an FF 15 call) and the nearest-node point is the contact (the call at +0x727). The impact's location is never read: writing it before the setup (the first try) changed nothing. The limb is at HitData+0xD0, not CommonLib's +0xD4. `shots/work/lc*.sh`, a raider (1B498C) with AI off, 30 health; a 14 to 17 damage blow writes 100 limb damage, 200 on the head, and cripples that part.

| Run | Setting | Where the bat met it | The finder's node | Limb | Crippled | Measured or inferred |
|---|---|---|---|---|---|---|
| lc5k, lc7k | off | 22 units above its feet, by the left calf | LArm_UpperArm | 6 | left arm | measured |
| lc0r | off (first build) | 121 units up, the right side | | 6 | left arm | measured |
| lc6k | on | 22 units up, by the left calf | LLeg_Calf | 10 | left leg | measured |
| lc6r | on | 121 units up, the right side by the head | Head | 1 | head, and it died | measured |
| lc4k, lc5k | on and off | | the pick along the eye or the swing finds nothing | | | measured |

Not proven: a killing blow taking the struck part off (the flags allow it; no run dismembered), creatures, power armor.

**Soft body (`bSoftBody`, `SoftBody.cpp`, `DrsLogic.h`, off in the repo, 2026-11-11).** The user: "Softbody physics for melee". It's Dynamic Ragdoll System's hit reaction (`docs/DRS.md` row 1), written fresh from DRS's notes and address map, each call site read again in text.asm, with its formulas ported into `DrsLogic.h` (GPL-3.0-only, tested). On a blow of NGVR's, the next frame: the graph is enrolled with the world as a knockdown does it, the ragdoll goes to layer 33 and dynamic, and a frame later each body gets a change of velocity along the swing, the one nearest the contact most. For `fSoftBodySeconds` the driveToPose hook writes the rigid-body controls (track 13) softly at first, and slot 19 tells the graph's and the movement's updates "not ragdolled", so the NPC walks on. At the end it's keyframed, layer 8 and unenrolled. Stands down if `DynamicRagdollSystem.dll` is loaded. `shots/work/sbbatch*.sh`: a raider with AI off, blows at a twentieth of the damage so it lives; `[Melee] bLog` logs the ragdoll body nearest the blow at marks, with its path frame by frame against its net movement, on or off.

| Run | What | Result | Measured or inferred |
|---|---|---|---|
| sbc1 | on | 18 bones to layer 33; the struck arm's body "moving" through the reaction, layer 8 and keyframed after; driveToPose written 244 times, "not ragdolled" 732 times | measured |
| sbd1 | push a frame after going dynamic (the same frame did nothing) | the struck body from (-4, -67) to (-43, -344) units a second | measured |
| sbd0, sbe0 | off | the arm moves 4.2 and 6.4 units along the swing in 0.1 s: the game's own stagger | measured |
| sbd1, sbe1 | on, push 8 (DRS) | 9.5 and 11.0 units | measured |
| sbd5 | on, push 40 | 34.8 units, back with the animation by 0.25 s | measured |
| sbe1 | most stiffness 1 (DRS) | shook: 153.8 units frame by frame for 12.5 net at 0.75 to 1 s, 312.4 for 3.9 at 1 to 1.5 s | measured |
| sbf6 | 0.6, the default now | 13.9 for 13.1, 5.4 for 2.5 | measured |
| sbf3 | 0.3 | 50.5 for 2.8 at 1 to 1.5 s, while it fades | measured |
| sbg24 | 0.6, push 24, near 16 | 29.7 units along the swing in 0.1 s, back by 0.25 s; 58.2 for 5.0 at 1 to 1.5 s | measured |
| sbh24 | the same, no fade (`fSoftBodyBlendOut=0`) | 74.8 for 2.8 at 1 to 1.5 s: the fade isn't the cause | measured |
| sbcw1 | on, AI back on at 24 s | stood till then, then walked about 1800 units: the unenrol frees it. Run at most stiffness 1, before 0.6; the end is the same code | measured |
| sba1, sbbw1 | first tries | skipped: a placed raider's stale `inSyncAnim` (now checked with the sync manager) and its scale (now `fSoftBodySizeWithin`) | measured |

A smaller shake stays late in the reaction at push 24 and at 0.3 stiffness, not at push 8 with 0.6: one run each, so the line between them is a guess. DRS's push of 8 moves the arm about 5 units more than the stagger alone, hard to see; 24 is about 25. The push scales with damage up to `fSoftBodyMostScale` (2): a 50-damage blow at push 24 would set 48 Havok units a second (34 m/s) on the arm, not run. The user's INI has `bSoftBody=1` at push 8, with 24 and 16 as commented lines.

Pushed: 10 of the 18 bodies when the upper arm is struck, 4 for the hand, 6 for the head (sbd5). All 18 have mass by then in every run's log; the rest are more than three joints from the one struck, past DRS's `kPushRings` (`PushSpeed`), as in DRS. An earlier note here had 8 of 18 without mass: wrong. Not proven: how it looks in the headset; the shaking was measured on one body (the arm struck), not the feet, which stay at full strength as in DRS; a 0.9 or 1.1 NPC's joints (now `bSoftBodyFitJoints`, below); DRS's firmer drive during the NPC's own melee attack isn't ported; killing blows (no reaction: the engine's death ragdoll); power armor (`fSoftBodyPowerArmorSoftness`, not run); a reaction during a save; the undo for a downed essential NPC and for a feral ghoul's legless crawl (knock state 7), both animated, which mirrors DRS (`EnginesRagdoll`).

**Joints sized to the skeleton (`bSoftBodyFitJoints`, `SoftBody.cpp` `SizeJoints`, `MeleeLogic.h` `JointsWantSizing`, off in the repo, 2026-11-11).** The user: "do the DRS". A ragdoll's joints are a grown-up's: on an NPC sized 0.8, every one of its 17 joints is 20 % apart at the blow, and while it reacts the ragdoll pulls the body out to a grown-up's size (sbj7: each joint's two bodies, and the bones drawn on them, 1.25 times as far apart 0.3 s in). DRS's `FitJointsToSkeleton` fixes this by moving one pivot onto the other where the bodies are at the blow. That was ported first (sbj8: 1.02) and then dropped, because the ragdoll has no clavicle: a shoulder's two pivots are apart with the pose, 13 to 29 % on a raider of size 1 (sbj1 to sbj3, sbj9), so DRS's fit keeps that blow's shoulder for the NPC's life, fits a size-1 adult too, and fits its own copy again at the next blow; on sbj9's raider a later pose had the shoulder 57 % apart. Now, where the middle joint is apart by at least half of what the size would make it (`JointsWantSizing`, not the widest joint, which is a shoulder's), both pivots of every joint are multiplied by the skeleton's size, which holds in any pose. A copy of the joint's data is made on Havok's heap, as DRS makes it, each motor it points to given a reference (DRS doesn't, and the copy's destructor releases them), and each copy remembered so it isn't sized twice. What's kept from DRS (`DrsLogic.h` `JointGap`, GPL-3.0-only) is the measure: the gap as a share of the longer pivot, the body order both ways, the 8 % and 50 % lines, now only logged. DRS's 50 % line refuses nothing in its reaction path; an early port here refused the NPC and remembered it, and sbj9's raider stopped reacting at its fourth blow. That's gone.

| Run | NPC, size | Fit | At the blow | 0.3 s in: bodies apart against the blow, average and most | Measured or inferred |
|---|---|---|---|---|---|
| sbj7 | Sturges, 0.8 | off | 17 of 17 joints 20 to 23 % apart | 1.25, 1.29; widest gap 2 to 4 % | measured |
| sbj8 | Sturges, 0.8 | DRS's, one pivot moved | 17 fitted | 1.02, 1.11; widest 11 % | measured |
| sbj10, sbj12 | Sturges, 0.8 | sized | 17 sized; 35 motors referenced, each count up one; later blows: 17 sized already, each held once | 1.02, 1.10 to 1.12; widest 10 to 12 %, SPINE1 and COM | measured |
| sbj13 | Sturges, 1 | sized | middle joint 0 %, none sized | 1.00, 1.03 to 1.04; widest 0 % | measured |
| sbj11 | a raider, 0.98 | sized | middle joint 0 %, shoulders 12 to 69 %: none sized; reacted at every blow | 0.98 to 1.00, 1.00 to 1.03 | measured |
| sbj9 | the raider, 0.98 | DRS's, with a 50 % refusal | the shoulders fitted at each blow; the fourth refused at 57 % | | measured |
| sbj1 to sbj6 | | | the size never set: `ngvr.prid` finds a levelled raider by its own base, not 1B498C, and at 3 s Sturges wasn't placed yet | | measured |

Left: at 0.8 the root's joint, SPINE1 to COM, stays 10 to 12 % of its pivot apart 0.3 s in, 0 % at size 1 (sbj12, sbj13). It's a short joint; why only the root's isn't known. A lead, not tested: `PoseScale` scales track 2, the local pose, while the root comes from track 16's input, so a difference of size between the two would land on the root's joint and no other. A copy's release isn't seen: neither `disable` and `enable` nor `kill` and `resurrect 1` rebuilt the joints (the copies were still in place after, sbj8, sbj10), and the `coc QASmoke` that should unload Sturges left no trace either way; the run reached its quit with no crash log at all (sbj10, sbj11). Not run: sizes above 1, power armor, creatures (`Humanoid` leaves them out). `fSoftBodySizeWithin` (0.1) still decides who reacts; with sizing on it can be wider, untried in the headset. `shots/work/sbjbatch*.sh` run these.

**Stabbing (`bStab`, `StabLogic.h`, off in the repo, 2026-11-12).** The user's decisions: a list of weapons, knives and swords first; a thrust sticks and a slash still works; no soft-body push; the blade sinks and holds; damage once; a pulse. A blow from the right hand's weapon is a stab when the far end moved within `fStabConeDegrees` of the blade's own way, hilt to tip (`stab::IsThrust`), and the weapon is on `sStabWeapons` by its own id or by a keyword it or its mods carry (`reload::OnKeys`). The blow lands as any other, scaled by speed, but without `bSoftBody`'s push unless `bStabPush`. Then the blade is pinned (`stab::PinAt`) to the bone nearest the contact, in the place the weapon is drawn, and the render thread's posing holds it there each frame (`stab::HeldAt`). It moves with the bone, slides along its own way as the hand pushes or pulls, and goes no deeper than `fStabDepth` of its length. The drawn weapon and `WorldWeapon` both get the hold as a delta, as the bipod's do. It comes out when it's pulled back past where it went in, when the hand is `fStabBreakUnits` from the stuck hilt, or when the weapon is put away or changed, the bone is gone or the hand isn't tracked. Then a pulse at `fStabOutHapticStrength`, and the blade is back in the hand over `fStabReturnSeconds`. While it's stuck or coming back, the weapon strikes nothing. After that, the one it was in can't be struck until the weapon's whole line no longer ends on them, or for a second at most.

Two things the first runs found. A living body's capsule is on its root, `skeleton.nif`, and the ray's object is that: pinned there, the blade moved 6 units with the root's stagger while the chest stayed. So it was "pulled back out" with the tip still in the chest, and the pull-out landed a second blow, which killed the dummy (stb2). It now takes the nearest named node. And without `bHandsAtView`, `WorldWeapon` has the game's camera root in it, 8.5 units above the headset's, where the weapon is drawn (Reload.cpp found the same, ej2 and ej3). The hold measured the hand 8.5 units off for the whole of stb2. The pin is now made where the weapon is drawn (`hands::DrawnShift`, nothing with `bHandsAtView` on). `shots/work/stab-input.py` and `shots/work/stab-slash.py` write the fake input for `shots/work/tc.sh`; the controller at pitch -50 points the Knife's blade ahead (its line runs along the weapon frame's +z). The dummy is the test cell's first melee dummy, from 60 units south (`AT="2300 -1460" FACE=0`).

| Run | Settings | What | Result | Measured or inferred |
|---|---|---|---|---|
| stb1 | repo | the Knife at pitch 40, as a pistol is held | blade pointing up, short of the dummy; no ray met it | measured |
| stb2 | repo | pitch -50, a thrust at 3 m/s, pulled out in 0.1 s steps | stab at 2.8 m/s, 5.1 of 9.4 units in, on `skeleton.nif`; hand 8.5 to 10 units off the hold; a second blow at 15.8 m/s 0.2 s after it came out | measured |
| stb3 | repo, both fixes | the same, pulled out smoothly at 0.4 m/s | into `Chest_skin`, drawn 8.5 units under `WorldWeapon`; the tip moved about 6 units with the chest; 5 cm sideways took the hand from 6.8 to 10.1 units off the hold and back to 6.4; pulling out went 7.9, 4.1, 0.1 units deep, then out, clear 0.19 s later; one blow, health 30 to 14.6 half a second after | measured |
| stb4 | repo, `bHandsAtView=1` | pulled out at 2.5 m/s | no shift; in at height 89.0, the tip held at 88.4 to 90.3; out, clear 0.1 s later, no blow | measured |
| stb5 | repo, `bHandsAtView=1` | a slash across at 3 m/s and back | two blows, 2.4 and 2.6 m/s, one each way; no stab | measured |
| stb6 | the user's, `fHeightOffset=0` | the thrust | into `SPINE2` 76 units up; `bLimbAtContact` made it the torso, not the head that the eye's pick gives (stb2, stb3); no soft-body reaction; the body slid off the still hand from 8.8 to 6.9 units deep as it staggered back; health 30 to 23.2, the torso 100 to 56 | measured |
| stb7 | repo, `bHandsAtView=1`, `fStabReturnSeconds=0` | pulled out at 3 m/s | three blows stopped in the 22 ms after it came out ("no blow on ...: the blade's coming out of them"), then clear; health 14.5, one blow | measured |

Not proven: how it looks in the headset (the stills at 14 s show the hand on the hilt at the body, the blade hidden in it); the pulses; a sword's longer blade; a match by keyword (the Knife matched by its id); a death or a ragdoll with the blade in; creatures; two hands on the hilt (`bTwoHandMelee`).

**The stab's blow once the blade is in (`[Melee] fStabDamageDepth`, 0.5, 2026-11-18).** The user's play test of 2026-11-17 (item 63):
"the hit is counted before the knife plunges in". The blow, its damage and the game's hit, used to land as the blade met them. Now a
stab that sticks keeps its blow (who, the scale, the contact) and lands it once the stuck blade is that share of its most in
(`hands::BladeDepthShare`, the render thread's `h.blade / most`), checked each frame in `melee::Update`; pulled out first, or 0.25 s
without sticking, no blow. A stab that doesn't stick (no part of them to go into) lands at once. 0 = as before.

| Run | `fStabDamageDepth` | What happened | |
|---|---|---|---|
| `sdr0` | 0 | "a stab on FE0099E8 at 2.9 m/s, 0.74 of the damage", the blade 0.6 units in of 9.4: the blow as it met him | measured |
| `sdr5` | 0.5 | "its blow once the blade's in"; then "the stab's blow on FE0099E8, the blade 0.51 of its most in, 0.02 s after it met them" | measured |
| `sdr5b`, `sdr10` | 0.5, 1 | the raider wasn't where the push went in those loads: no stab | measured |
| `sdp*`, `sdq*` | 0.5 and up | the first still at 12.0 s fell on the push's frame (35 ms), and the fake hand jumped past the raider | measured |

### Throwing by hand (`Throw.cpp`, `ThrowLogic.h`, `[Throw]`, off in the repo)

The user, 2026-11-13: "throwables. The equipped throwable should be summoned into the hand by reaching the on-hand behind the back and holding grab. The offhand should then pull the pin which starts the cooking. If the grab is released before the pin is pulled, then it is returned to inventory".

**The steps** (`ThrowLogic.h`, tested in `tests/ThrowTests.cpp`). Idle: a press of the gun hand's grip while that hand is behind the back (`sBack`: no further forward than 8 cm behind the eyes, 15 to 100 cm below them, within 50 cm to either side, in the headset's own axes) with a grenade or mine equipped and one in the inventory brings it into the hand (Held). The gun is put out of sight (`bHideWeapon`) and the hand's fingers close round the grenade (`bFingersClose`, as `[Grab] bFingersClose` does, on the sphere of the model's bounds). The other hand's grip pressed within `fPinReachCm` of it, measured from that hand's palm (`[Grab] fPalmUnits`), takes the pin (Pinning); pulled `fPinPullCm` further off, the pin's out and the fuse burns (Armed). Let go of the gun hand's grip while Held or Pinning: it goes back, nothing taken. Armed and let go: thrown, at the fastest of the last 8 frames' hand speed (`fStrength`, eased from a tenth at rest to whole at `fFullSpeed`; a frame past `fMaxSpeed` is skipped as a glitch; slower than `fMinSpeed` is dropped at the hand). Held past its fuse, it goes off in the hand. A tap in each hand at each step and a tick as it burns, faster in its last second (`bHaptics`). The throw's speed, cooking budget, fuse and ticks come from the user's FNV mod (nvvr-hands `ThrowLogic.h`, its post-fork code).

**The grips.** Each grip is ours from its press to its let-go, or not at all, so the game never sees half a press: the gun hand's while behind the back with one to take (claimed ahead of the press, as Input reads the grips first) or holding one; the other hand's within reach of the pin or holding it. RB's bash and the game's own grenade throw never see those presses. Melee and stabbing are off while one's in the hand, and so are the reload and the two-handed hold.

**The throw is the game's.** `TESObjectWEAP::Fire` (ID 2198960) with the equipped throwable's instance, the player and its equip index, as its throw animation would. Hands.cpp's launch-preparation hook hands the launch to `throwing::TakeLaunch`: the origin is the throwable in the hand and the angles the swing's. A hook on the call that makes the projectile (+0x6e6, to ID 2236958, the call and its target checked before hooking) checks the projectile is the throwable's, from the player, and sets its velocity and speed multiplier and, cooked, its fuse. The game takes one from the inventory itself, or one is taken here if it didn't. A fault inside the fire turns throwing by hand off till the game restarts and logs the code and address.

**What the game does with a throw** (`[Debug] sTestThrow`: the equipped throwable thrown from the gun hand along the head's heading, no buttons; the flight logged from 0.1 to 5 s out). The frag grenade is 0EEBED; 0E56C2 is the Fragmentation Mine.

| Run | What | Result | Measured or inferred |
|---|---|---|---|
| `thr1` | the mine, 10 m/s 30 degrees up, god mode | launched (form type 68), from the hand, along the swing's heading; its velocity reset by the game to 400 u/s along the same way (its projectile's speed, inferred: not logged then); god mode kept the count, so one was taken here (5 to 4) | measured |
| `thr2` | the grenade, 15 m/s 20 degrees up | the game's fire took one itself (5 to 4); no fuse at the launch, 2.41 s left 0.11 s out of its 2.5, gone at 2.5 s; its projectile's speed 1400 u/s, gravity 0.5 | measured |
| `thr3` | the same, cooked 2 s | the fuse set at the launch was overwritten: it still burnt 2.5 s. Now the cooking comes off on the first frame the game has set the fuse | measured |
| `thr4` | the game's own speed (`bSetVelocity=0`) | 8.7 m out; the flight about 0.6 across and 0.75 up of the projectile's velocity: a grenade flies as its Havok body | measured |
| `thr8` | the body's velocity set on its first frame | going the 1050 u/s asked at 0.01 s, then down to 870 at 0.1 s and 379 at 0.5 s: heavy air drag; landed 6.5 m out | measured |
| `thr9` | `bKeepSpeed=1`: the drag taken back each frame till it hits something | 14.1 m/s across held; up 297, 25 and -315 u/s at 0.1, 0.5 and 1 s against 290, 16 and -328 for a drag-free arc; "it hit something" at 1.22 s, 17 m out; rolled to 20.2 m | measured |
| `thr7` | cooked 2 of its 2.5 s | "its fuse set 0.01 s out: 2.50 s ... 0.50 s left"; gone at 0.52 s, in the air 6.8 m out | measured |


By hand, with fake controllers (the right hand behind the back and its grip, then in front with the left beside it):

| Run | What | Result | Measured or inferred |
|---|---|---|---|
| `thr5` | summon, the pin, a swing | "taken from behind the back (5 left)", the gun out of sight; the pin not taken: "the off-hand's grab 172326.0 cm from it". The grenade's own world place was used, and the first person's tree is drawn in a space of its own near its origin. Now the hand's game-world place with the grenade's place on the bone | measured |
| `thr6` | summon, let go | "let go with the pin in: put back" | measured |
| `thr10` | thr5 again after the fix, the hands in view, `fPinReachCm` 12 | the grenade drawn in the right hand with the fingers closed round it (radius 5 units, its middle 5.9 units out on the bone); "the off-hand has the pin (5.4 cm)"; "the pin's out: cooking"; thrown, the fuse 1.61 s left after 0.89 cooked, gone at 1.64 s. Thrown at 0.3 m/s: the test let go 80 ms after its swing stopped, past the 8 frames the speed is taken from | measured |
| `thr11` | thr10 with the grip let go at the swing's end | thrown at 4.8 m/s (the swing about 5 m/s), 338 u/s set on its body; cooked 0.81 s, 1.69 s left; hit the ground 0.82 s out, rolled to 3.5 m, gone at 1.71 s | measured |
| `thr12` | thr11 with `bFingersClose=0` | the same flow (4.7 m/s, 1.68 s left). The hand box of the first still against `thr10`'s: 4893 of 57600 pixels differ by 30 or more; on, two fingers rest on the grenade below it, off, the fist curls through it and they're hidden inside | measured; which fingers, read by eye |
| `thr13` | the grip never let go, god mode | "thrown (cooked off in the hand)" 2.505 s after the pin, at the hand, 0.01 s left, gone at 0.03 s | measured |

**Where the grenade is.** The copy hangs on the hand bone, but the first person's tree is drawn in a space of its own near its origin (the flipbook's `skeleton.nif` at (0 0 27)), so its own world place isn't the game world's (`thr5`: 1723 m off). The pin's reach and the throw's origin use the hand's game-world place (`hands::WorldHand`) with the grenade's place on the bone.

Not checked: a mine (thrown as a grenade is, inferred, `thr1` launched one from the hand); a left-handed player; whether a relaxed arm at the side reaches `sBack` (8 cm behind the eyes) so the grip summons instead of bashing; the throw with the headset on, where a real swing is faster than the harness's.

**The MIRV's own pin (`[Throw] sPinParts`, 2026-11-18).** The user's play test of 2026-11-17 (item 16): "the mirv frag has a pin, but
it falls back to the wedding ring". Nuka-World's MIRV (`DLC04_FragGrenadeMIRV`, 06033905; `DLC04\Weapons\RaiderGrenades\
MIRVGrenadeFrag.nif`) is the frag grenade's body (`MIRVGrenadeFrag:0`, the same 862 vertices and 44 parts as `GrenadeFrag:0`, the same
ring and pin in the frag's box) with nine bomblet shapes ahead of it. `ShowOwnPin` read only the first shape, a bomblet. It now takes
the first of the model's shapes with parts both in the box and out of it. The MIRV is in the user INI's `sPinParts` with the frag's box.

| Run | What happened | |
|---|---|---|
| `mrv1` | The MIRV summoned, the off hand on its pin, `sPinParts` with the MIRV's entry | "'MIRVGrenadeFrag:0', 10 of its 10 shapes", 234 triangles in the box onto the left hand, the sound | measured |
| `mrv0` | The same, `sPinParts` the frag's alone (the user's INI) | "sPinModel 'meshes\Props\WeddingRing.nif' in the left hand": the user's report | measured |

In the harness the fake hand jumps 13 cm in a frame, so the pull fires with the hand already away and the pin hangs 13 units off its
bone, where it was on the grenade. A real hand moves through the pull distance first.

**A lighter in the off hand with a molotov (`[Throw] sLighterModel`, `sLighterHold`, `fLighterScale`; empty in the repo, 2026-11-18).**
The user's play test of 2026-11-17 (item 16): "it would be nice if the left hand had a lighter in it". With a lit model in the hand
(`sLitModels`), the off hand holds the model named, loaded as `sPinModel` is (`ModelInHand`, shared with `ShowPin`), from its palm at
`sLighterHold` (as `sHold`) and `fLighterScale`, from the summon until the throw or the put back. `Props\Cigar\LighterOn.nif` is the
game's lit Zippo, its flame part of the model, 6.8 units tall. The user INI has it.

| Run | What happened | |
|---|---|---|
| `lit1` | A molotov summoned, `sLighterModel=Props\Cigar\LighterOn.nif` | "sLighterModel 'meshes\Props\Cigar\LighterOn.nif' in the left hand"; the stills show the lit lighter in the left fingers, its flame up | measured |
| `lit0` | The same, empty | No lighter | measured |

### Holsters (`Holsters.cpp`, `HolstersLogic.h`, `[Holsters]`, off in the repo)

The user, 2026-11-19: "look at https://github.com/CylonSurfer/VirtualHolsters and implement something similar, or bring across the code as it's MIT licenced". VirtualHolsters (MIT, CylonSurfer, `refs/VirtualHolsters` at ff9d233) is FO4VR's: VR addresses, FRIK's body and Papyrus calls, an esp whose containers hold the slots' names, OpenVR input. None of its code is used; its design is (`docs/UPSTREAM.tsv`, kind idea): spheres on body bones, a press inside, its table (a drawn weapon into an empty slot is holstered, with nothing drawn a full slot's is drawn, else nothing).

Built in three steps; the first two are done, the hands' part (0ec4b56) and the weapon shown on the body:
- Slots: five keys, `sRightHip`, `sLeftHip`, `sChest` on, `sRightShoulder`, `sLeftShoulder` empty (off). Each is "Bone, right, forward, up[, radius[, turn x, y, z]]" in centimetres along the body's facing, radius 0 for `fRadiusCm`, then the shown weapon's turn in degrees (`FromEulerDegrees` on the body's right, forward and up). The bones are where `Body.cpp` last drew them (`body::LastAnchors`, kept after the torso and legs are posed, a quarter second fresh); without the body, under the headset from a grown body's proportions (`BoneFromHead`, not measured on the skeleton).
- The gun hand (the right, the left with the left-handed switch) against them each camera update; in once within the radius, out beyond it plus `fMarginCm`. A pulse coming into a slot that would act (`fHapticSeconds`, `fHapticStrength`).
- `sButton` (Grip) pressed in a slot that acts: holster (`UnequipObject` of the equipped stack, its instance's address kept as a key, never read through) or draw (the stack with that instance, else by name, else the form; `EquipObject`, then `DrawWeaponMagicHands(true)` with `bDrawOnEquip`). The press is the holsters' from its start to its let-go (`Owner`, as Throw's grips) and doesn't reach the game; a press begun outside a slot stays the game's.
- The unequip leaves the fists up (weapon state 3, no weapon). `DrawWeaponMagicHands(false)` 3 updates later was taken and changed nothing (`hol4`); from 0.3 s on, tried each update till the state is 0, 4 or 5 (put away or going), they go in 1 to 11 tries (`hol8`, `hol14` to `hol21`). `bSheatheAfterHolster`.
- Throw: a hand in a slot that acts isn't behind the back for it (`AtSlotThatActs`). The defaults' middles, fronts, sides, tops and bottoms are outside Throw's box (`HolstersTests`); the back of a hip's sphere reaches into it.
- Not in a menu that pauses, the Pip-Boy, VATS or workshop mode; not while the hand holds something grabbed; not while the weapon is being drawn or put away.
- `bShow` (1): as the weapon's holstered, its third-person model, with its mods, is cloned from under the skeleton's `Weapon` node (one child, 'Weapon  (00004822)' for the 10mm: 8 shapes, none skinned) before the unequip, its collision taken off and any skinned shape culled. The game's thread posts that copy, never attached, under a mutex; Body.cpp's update on the render thread (`ShowOnBody`, after the torso pass) clones it onto the body's root and places it each frame at the slot, from the bones as drawn and the body's facing, at the weapon's own size. Only that thread attaches and detaches there. A root it isn't on (a new skeleton) gets its own copy; one on a root that's gone is culled and never detached through its stale parent; a copy let go of is kept culled 90 frames before it's released. Hidden when the body isn't drawn (another camera, power armor without the body). The defaults: the hips barrel down, the right one grip back, the left butt forward for the right hand; the chest flat on it, barrel down and left.
- What the slots hold is this game's only: a load empties them. Next: kept in the save.

In the harness the body stands 31 to 36 cm behind the eyes and faces 19 degrees off the view (its turn's deadzone with the head still), and with the user's `fHeightOffset` the eyes are moved but not the hands: harness runs use `Camera.fHeightOffset=0` and place the hand from `bLog`'s line, which gives each slot's middle in the view's axes.

| Run | Setting | What | Result | Measured or inferred |
|---|---|---|---|---|
| `hol2` | on, `bLog=1`, `fHeightOffset=0` | the test cell, the 10mm drawn | the right hip's middle at (37 -20 -113) cm from the eyes in the view's axes; the hand at (23 -3 -104) | measured |
| `hol3` | on | the hand moved by that (`RA0,-60,.34,-.84,.17`), the grip at 13 s, out, back in, the grip at 18 s | "a press would holster", "'10mm Pistol' ... into the RightHip"; "a press would draw", "drawn from the RightHip ... the same instance"; the open hand in the still between, the pistol in it after | measured |
| `hol4`, `hol5` | the fists put away 3 updates on; off | the same | both: weapon state 3, drawn, between the holster and the draw | measured |
| `hol8` | the fists put away from 0.3 s, retried | the same | "weapon state 5 after 9 tries"; state 0 at 15 s; drawn again from the slot, state 3 at 19 s | measured |
| `hol6` | on, the slots empty | the frag grenade from behind the back (batch-658's recipe) | "taken from behind the back" as without holsters | measured |
| `hol7`, `hol9` | on; off | the grip in front with the 10mm drawn | no 'Melee' action logged in either: it goes to the game as the pad's 0x200, never as an action, so this shows nothing | measured, proves nothing |
| `hol12`, `hol13` | on; off, `Melee.bGunGripBash=1`, `Hands.bLogShots=1` | the same | no "buttons now" in either: the game polled the pad once at its start in these runs, so the pad's bash can't be seen in the harness | measured |
| `hol14` to `hol21` | on, `bLog` says whose each press is | the grip in front, at the hip with nothing to do there, and at the hip to holster or draw | "not at a slot that acts: the game's" for the first two, "the holsters', not the game's" for the last: Input.cpp leaves the game's alone (`OwnsButton`) | measured (the holsters' answer); the game's bash itself inferred |
| `hol14`, `hol15` | `bShow=1`; 0 | holstered at the right hip, the head 75 degrees down | the 10mm by the right thigh; none | measured |
| `hol20` | `bShow=1`, the gun drawn by the trigger at 8 s | holstered at 13 s, drawn at 20 s | the copy by the thigh at 17 s; at 24 s the 10mm in the hand and none by the thigh; "the same instance" | measured |
| `hol21` | the selfie 1.5 m out (`Body.fSelfieMetres`) | holstered at 13 s, the hand at the estimate's hip (a selfie's slots are the estimate's) | the 10mm barrel down on the outside of the right thigh, the slide's top forward, the grip back | measured |

### What you activate

The game's pick isn't in the input code. `AutoAim_PickRef` is a job on the job list (`.data` 0x142f30d30 is { function 2227564, its name }). It reaches 2233116, which at +0x12d calls
the view caster's pick, 2219554, with `r8` the origin and `r9` the direction read from the world camera. The hook replaces them with the hand's barrel line (`[Activate] sHand`, right, left or head). With a gun out that's the gun's line by its own grip; otherwise the default gun grip, so adjusting a bat doesn't move what you point at.
It runs on worker threads (seen on 520, 524, 528, 540), so it uses only what's safe there: `GetLatestFrame`, the atomics, `g_gripMutex`. `fActivatePickLength` is the reach, measured from the new origin.

Proof, on a brahmin corpse at arm's length (`killall`, `player.setpos`). The list is random per run, so the inventory is the measure, with `bLogActivate`:

| Head | Hand | `sHand` | Loot list | A |
|---|---|---|---|---|
| away | on it | right | yes | item 4A13F taken |
| on it | away | head | yes | item 4A13F taken |
| away | away | right | no | nothing taken |
| away | on it | head | no | not run |
| on it | away | right | no | not run |

The game didn't refuse it, unlike NVVR, where the game measured activation from the eye and needed `EyeReach`. Only tried at arm's length: watch for that at the edge of the reach, and on doors.
The bare prompt, a `RolloverName_tf` that isn't blank, hasn't been seen: the corpse gives the loot list, which is on the overlay at the centre of the view, not on the hand. The button hints come along with `Info` on the right hand.

### Settlements: no object limit (`Workshop.cpp`, `[Workshop]`, `tools/t/ws.sh`)

`[Workshop] bNoObjectLimit=1`, the default, makes the game's budget function answer 0, so nothing is refused for a full settlement and the size bar stays empty. The game still counts what's built. Proven with the limit kept and removed on a Sanctuary pushed over its maximum: refused with the refusal sound, against built twice (the table in `docs/BASE-BUILDING.md`). `WorkshopMenu` is a world menu by default, so the world stays in view, its bars ride the HUD overlay and the controllers stay a gamepad, which is what builds (run wr1). The rest of base building is a plan in that file: how to enter workshop mode from VR is the user's call, then steps 3 to 8.

**Grid snap, outlines, the look ray and the wheel's Workshop section (2026-11-08, `shots/work/wsq.sh`):** `bGridSnap` (default 0) and `bOutlines` (default 1) go onto the game's own settings, read live, kept out of `Fallout4Prefs.ini`. `sPointer=right|left|head` (default `head`) points placement, picking and scrapping with a hand: the 17 callers of `ContextData`'s constructor are hooked and its eye ray overwritten in workshop mode. The quick menu's Workshop section enters, leaves and flips the switches, and in workshop mode the wheel shows `[Quick] sWorkshopSections`. Runs wq1 to wq3, the addresses and the tables are in `docs/BASE-BUILDING.md`. The mode sink is registered whatever `bLog` says, since `workshop::InMode` needs it.

**Object snap and ground snap (2026-11-08):** `bObjectSnap` (default 1) sets the game's `uWorkshopSnapTargetOnlyThreshold` to 0 while off, which stops the snap search; `bGroundSnap` (default 1) skips the solver's two calls that drop the item to the ground, so it stays where it's held and the game calls it floating. Both on the wheel. Runs wq8 to wq12; tables in `docs/BASE-BUILDING.md`.

**Rotating with the stick (2026-11-08):** the game's workshop rotate is on the pad's triggers. Measured by 0.1 s taps: the right trigger turns the item anticlockwise seen from above, the left clockwise. LB and RB do nothing there. `bStickRotates` (default 0) turns the turning stick's x into trigger presses while something's held, so a stick pushed further turns it faster, and the stick doesn't turn the player meanwhile. `bStickRotatesReversed` (default 0) swaps the direction. Runs wq14 to wq20; the table is in `docs/BASE-BUILDING.md`. wq15's reading, the right trigger clockwise, was wrong: the item went round more than once between the half-second samples.

**Place in red (2026-11-08):** `bPlaceInRed` (default 0, on the wheel) with `sPlaceInRedReasons`. It hooks the solver's last call before it publishes its status, and PlaceCurrentReference's own test. The outline stays red. Runs wq4 (off, both red spots refused) and wq5 (on, both placed); the table and addresses are in `docs/BASE-BUILDING.md`. wq3's item-position log only looked as if it stopped: `wsq.sh` drops a line that repeats the one before, and the item hadn't moved. Open: wq5 logged no put-down sound on a success.

`[Workshop] bLog=1` logs workshop mode, what's placed (the game's own event), the meter, the item in hand with its status, the workshop's counts and the menu's sounds. `[Debug] bLogConsole=1` logs what the console prints, which is how the budget's actor values turned out to be unknown to the console by name (their form ids work: 34A and 34B for draws, 348 and 349 for triangles). Building needs a press shorter than 0.25 s; a longer one is a hold, which builds nothing.

### Threads

356 is the render thread (world render, Present, `hands::Update`). 584 is the game's update thread (camera update, XInput poll, console tasks, `TESObjectWEAP::Fire`). They take turns, and on a real headset the update's turn is during the wait for the next pose (see "How old the head's pose is"). "Take turns" isn't strict. `stereo: the game read the pad during N of the last 600 world renders, and placed the camera during M` counts camera updates landing inside a render, on the real headset in one 90 s run: M is 7 and 9 in the first two windows after a load, then 0 for six windows, then 1 in the last, just before quitting. The pad count did the same in runs with `bLateHeadPose=0`, so this was there before the late placement. The update and the eye renders both write the root's local transform with no lock, and so does the late placement, so one of those frames can draw a stale or mixed camera for that frame. It rights itself the next frame and hasn't been seen, and it isn't fixed. Check those counts again on the OpenXR backend, where the wait works differently. Worker threads run job-list jobs such as the pick.

### What runs on which core (`bTraceWaits`, `bTraceD3dCalls`)

The user asked whether rendering can be split across cores. Boston Common, 2144x2337, fake headset, still head, DLSS off, memory at 2133. The same settings gave frames of 10.27, 10.78 and 10.77 ms across runs, so read small differences with care.

| Thread | Share of one core |
|---|---|
| Render thread | 83%, blocked for the other 17% |
| `dxvk-cs` | 45% |
| Six game workers | 22% each, blocked 76% of the time |
| `dxvk-descriptor`, `dxvk-queue`, `dxvk-submit` | 10%, 8%, 5% |
| The whole game | 2.9 cores of 16 |

**The render thread's time**, from 222 stack samples with `eu-stack`, by wall clock, so about 3 points either way. It's a submission thread, with no hot function to fix.

| Where | Share | ms of 10.8 |
|---|---|---|
| DXVK's `d3d11.dll` | 35% | 3.8 |
| The game's exe, top function 2.3% | 33% | 3.6 |
| Blocked, in the kernel wait | 16.5% | 1.84, timed by `bTraceWaits` |
| libc, other than the wait | about 5% | 0.6 |
| Wine's ntdll | 7% | 0.8 |
| ucrtbase | 2% | 0.2 |

**D3D calls: 88,985 a frame, about 43 ns each in DXVK.** `PSSetShaderResources` 17,128, `Map` and `Unmap` 12,014 each, `IASetVertexBuffers` 8,157, `IASetIndexBuffer` 8,156, `VSSetShaderResources` 7,600, `DrawIndexed` 6,516, `PSSetConstantBuffers` 4,312, `Draw` 2,801. Maps: 11,986 discards on buffers 199 bytes wide on average, 28 no-overwrites on 266 KB, no reads, none off the render thread.

**The waits: 1.84 ms a frame.**

| Return address | ms | What |
|---|---|---|
| 0x1421b216e | 0.86 | In `FUN_1421b1f80`, the stretch with no draws before the left eye's first. It merges three jobs' bit arrays, and looks like culling |
| 0x1421b2665 | 0.28 | The same function, a second job set |
| 0x140c346c0 | 0.56 | Through 0x140bd51c0, the event at `[0x1432a12f0]+0x60`. Looks like the render and update threads' turn, above, which on a real headset falls in the pose wait. Not measured there |
| 0x142202621 | 0.06 | Accumulation's own jobs, 24 waits a frame |

**The game's threaded rendering is gone.** `bMultiThreadedRendering` and its DFL, FWD, PPM, PPLD and UNP variants have no code reading them. `tMTR` and `tMTRDFL` only print a string. None of the 32 call sites at vtable offset 0x390, where `FinishCommandList` sits, is in the renderer's address range, though I didn't check each one's type. Don't try these settings again.

`bMultiThreadedAccumulation` is live, on by default, toggled by `tMTA` through 0x143e62458. One run with it off gave 10.3 to 10.5 ms and the same stage times, inside the spread above, so no measured effect.

**More workers wouldn't shorten those waits.** The decompiled splits are fixed: `FUN_142202540` posts three jobs and runs a fourth itself, and `FUN_1421b1f80` merges three. Read from the code, not tested. `iMaxJobThreads` is read once and looks unused, `iNumHWThreads` is only clamped to at least 4.

**The routes, none built:**

1. Fewer calls. Scene-list reuse for the right eye: measured 2026-11-16, below, and not built.
2. A submission thread: hook the immediate context's vtable and queue every call for one new thread. The stream is nearly one-way, with no read maps, so it fits. The game's code wouldn't change. The cost is lifetimes, the 28 no-overwrite maps, and draining before Present, OpenVR's Submit and Streamline. Estimate, not measured: 1.5 to 2.5 ms off the render thread, since queueing a call isn't free next to DXVK's 43 ns. Worth building only if the headset shows the render thread is the limit.
3. Deferred contexts, recording draws on the idle workers. The engine has a per-thread context with a global fallback, but the draw path's shared state is unproved. This is the single-pass problem in another form.

Rendering the eyes at the same time isn't on the list: they share one set of render targets, and the game's camera and accumulator are global.

**Things tried that gave nothing.** Same place and settings, unless noted:

- Pinning the render thread and `dxvk-cs` to separate physical cores mid-run: no gain beyond the drift below. The pinned render core ran at 4.34 to 4.42 GHz and `dxvk-cs`'s at about 3.5 GHz, so CPU power settings aren't a lever either.
- `DXVK_CONFIG=d3d11.relaxedBarriers=True`: 10.60 ms against a control of 10.42.
- Addictol 1.8.0 (`BSMTAManager`, `BSPreCulledObjects`, its allocators, thread priorities), one run each way: 10.65 to 10.90 ms on, 10.30 to 10.39 off. The stages and draw counts match. It also added `fMipBias=-1` to `Fallout4Prefs.ini` through the game's own prefs write, since restored. It's out of the game again.
- Buffout 4 1.28.6 has no `F4SEPlugin_Version`, and F4SE 0.7.9 refuses a plugin without one. Buffout 4 NG 1.38.5 declares 1.10.984 and VR 1.2.72 with the 1.10.980 layout, so not 1.11.240. Read from the DLLs, not run. Most of Addictol's list is Buffout's list, so the result above covers what they'd share.

**Foveated shading through NGVR's own DXVK (`[Stereo] bFoveatedShading`, 2026-11-16, built, off).** D3D11 has no shading rates and
neither Proton's DXVK nor dxvk-nvapi gives them, so `tools/dxvk/ngvr-vrs.patch` (against Proton Experimental's DXVK, commit a78a467c;
`tools/dxvk/build.sh` builds it into `~/dxvk-ngvr`) adds them: VK_KHR_fragment_shading_rate's pipeline and attachment rates; every
monolithic pipeline takes the larger of its own rate and the attachment's (the MAX combiner); an R8_UINT texture made with
`D3D11_RESOURCE_MISC_RESOURCE_CLAMP` is a shading-rate image; `ID3D11VkExtContextNgvr::SetShadingRateImage(texture, w, h)` attaches it
to render passes exactly w by h. Pipeline libraries must be off (`DXVK_CONFIG="dxvk.enableGraphicsPipelineLibrary = False"`), since
only the monolithic pipelines carry the combiner; DXVK warns and ignores the image otherwise. `Foveate.cpp` builds an image an eye,
centred on the eye's own axis (`PointAheadInEye`; 0.535 and 0.465 across, 0.482 down on the fake headset), and sets it around the
G-buffer, lights, composite and forward stages (`[Debug] iFoveatedStages`), off around the borrow mask's passes.

The first build attached the image and did nothing: DXVK's `DxvkImageView::createView` makes a Vulkan view only for sampled, storage
and attachment usages, and `DxvkResourceImageViewMap::createImageView` a legacy view only for render targets, so the shading-rate
view's handle was null, which is valid and ignored. The validation layer stayed silent for that reason (its texel-size rule applies
only to a non-null view; an invalid texel size of 8 drew nothing). Found by elimination (batch-487 to 495): the image read back right
(every texel 10, 4x4), attached to about half the render passes, its own layout instead of GENERAL changed nothing, the legacy pipeline
flag changed nothing, and a pipeline rate of 2x2 with a 4x4 image gave only 2x2 blocks (pixel pairs equal at x%4 0 and 2, not 1).
The patch now adds the usage to both. With the view real the validation layer still reports nothing about shading rates (fov13,
batch-498); its other messages are the same set as in the runs with the view null (fov6, fov11).

Sanctuary at the user's real eye (2144x2337, DLAA K, borrowing, bAoDepthView), DLLs in for every run:

| Run | Full / 2x2 / 4x4, % | Frame ms | GPU ms | Basis |
|---|---|---|---|---|
| vrs4 stock DXVK | | 12.62, 12.71 | 12.37 | measured |
| vrs0 NGVR's DXVK, rate off | | 12.76, 12.99 | 12.39 | measured |
| vrs1 every pipeline 2x2 (`DXVK_NGVR_RATE=2`, NGVR's passes too: the picture wrong) | | 10.70, 10.56 | 10.12 | measured |
| fw0, fw3, fx0, fx5 off | 100 / 0 / 0 | 12.76 to 13.04 | 12.35 to 12.46 | measured |
| fw1 inner 0.6, outer 1.0 | 28 / 49 / 23 | 11.67, 11.91 | 11.32 | measured |
| fx1 inner 0.6, outer 2 (the default) | 28 / 72 / 0 | 11.76, 11.98 | 11.40 | measured |
| fx2 inner 0.5, outer 2 | 20 / 80 / 0 | 11.89, 11.73 | 11.31 | measured |
| fx3 inner 0.7, outer 2 | 38 / 62 / 0 | 11.86, 12.11 | 11.53 | measured |
| fw2 everything 4x4 | 0 / 0 / 100 | 11.21, 10.98 | 10.62 | measured |
| fx6 DLSS Quality F, off | | 7.66, 7.50 | 7.20 | measured |
| fx7 DLSS Quality F, on (0.6, 1.0) | 28 / 49 / 23 | 7.22, 7.00 | 6.64 | measured |
| fy0, fy4 DLAA F, off (batch-498) | | 11.34, 11.01; 11.25, 11.02 | 10.65, 10.66 | measured |
| fy1 DLAA F, on at the INI defaults | 28 / 72 / 0 | 10.37, 10.12 | 9.82 | measured |
| fy2 DLSS Quality K, off | | 9.60, 9.39 | 9.01 | measured |
| fy3 DLSS Quality K, on at the INI defaults | 28 / 72 / 0 | 9.06, 8.79 | 8.45 | measured |

The uniform 2x2 saves more (2.3 ms) because it also coarsens image-space (0.22) and the eye copy, which bFoveatedShading leaves at
full rate. The picture, full size before DLAA (fvp0 off, fvp1 0.6/1.0, against fop0, an earlier off run): inside the full-rate ring
on against off is within off against off (3.35 against 3.52 left, 2.98 against 3.23 right, mean per texel); in the rings about twice
the floor. The borrow mask differs in 3.0% of pixels against a 1.6% floor, all in alpha-tested foliage: its cut-outs are decided per
coarse pixel, so its depth edges move in the outer view. The 4x4 corners showed as blocky branches at the right eye's outer edge in the
finished picture, so fFoveatedOuter defaults to 2 (no 4x4).

Not done: pipeline libraries. With them off DXVK compiles each new pipeline when it's first drawn, which can hitch on entering a new
area; the runs here measured steady state. Carrying the combiner into the pre-rasterisation and fragment-shader libraries and the fast
link would lift that. Not tested: the headset (SteamVR's texture sharing through this DXVK), and how the 2x2 outer view looks in the
lens. The user's INI has `bFoveatedShading=0`; the DLLs aren't installed.

**On in the user's game since 2026-11-18 (their request).** `d3d11.dll`, `dxgi.dll` (built from `tools/dxvk/ngvr-vrs.patch`) and a
`dxvk.conf` turning pipeline libraries off stay beside `Fallout4.exe`; the user INI has `bFoveatedShading=1`. Deleting the three files
goes back to Proton's DXVK. Headset sessions at 19:01 and 19:11 ran through it. The user saw no difference in the lens, which is the
aim. Proof through that same install (`batch-641`, `batch-642`, the user's Sanctuary spot and INI, harness eye 2144x2337):

| Check | On | Off | |
|---|---|---|---|
| DXVK log | `dxvk.conf` read, "shading-rate image attached to a 2144x2337 pass" | `dxvk.conf` read, no image | measured |
| Neighbouring pixels equal, outer view, at even x against odd x (`nfa1`, `nfa0`, both eyes) | 54/20%, 51/21% | 18/18%, 18/18% | measured |
| The same within 0.4 of the axis | 6.9/6.8%, 7.1/7.0% | 6.8/6.7%, 7.1/7.0% | measured |
| GPU ms a frame (`nfa1b`, `nfa1c` against `nfa0b`, `nfa0c`) | 9.68, 9.66 | 10.45, 10.44 | measured |
| Harness frame ms | 10.03, 10.01 | 10.79, 10.80 | measured |

So it saves 0.78 ms of GPU a frame there: 0.40 in the left world, 0.28 in the right, the rest in the image stages. Equal pairs at even x
only, outside the full-rate ring, is 2x2 shading; the ring is untouched.

Stronger, and with AO on (`batch-648`, the user's question; same spot and INI, borrowing on unless said):

| Run | AO | `fFoveatedInner`, `fFoveatedOuter` | Full, 2x2, 4x4 | GPU ms | Frame ms | |
|---|---|---|---|---|---|---|
| `fva1` | off | 0.6, 2.0 | 28, 72, 0% | 9.72 | 9.95 to 10.07 | measured |
| `fva6` | off | 0.4, 1.2 | 12, 82, 6% | 9.63 | 9.87 to 10.00 | measured |
| `fva2` | the six keys at 1 | 0.6, 2.0 | 28, 72, 0% | 10.90 | 11.17 to 11.25 | measured |
| `fva3` | on | 0.4, 2.0 | 12, 88, 0% | 10.75 | 11.03 to 11.11 | measured |
| `fva4` | on | 0.4, 1.2 | 12, 82, 6% | 10.72 | 10.98 to 11.07 | measured |
| `fva5` | on | 0.3, 0.9 | 7, 56, 37% | 10.56 | 10.81 to 10.91 | measured |
| `fva7` | on, `bBorrowRightEye=0` | 0.6, 2.0 | 28, 72, 0% | 10.53 | 10.79 to 10.88 | measured |

Shading rate reaches only the world stages' pixel work. DLSS (3.5 ms both eyes), AO's compute (`s4130`, 0.47 and 0.59) and
the image passes don't change, so even 37% at 4x4 saves 0.34 ms, and its blocks show in the full-size still (vines,
grass at the edge). AO with the six keys costs 1.18 ms; borrowing still costs 0.37 with AO on.

AO's lines without the AO-borrow keys (`batch-649`, the user: is there another way rid of the banding?). The lines are
borrowing's, so with `bBorrowRightEye=0` there's nothing for `bBorrowAoDepth` and `bBorrowAoNormals` to fix. The right
eye's final AO (`rt28`, red) against `fva9` (borrowing off, both keys 0):

| Run | Borrowing, AO-borrow keys | Right eye's AO: mean difference, texels darker by over 0.05 | GPU ms | |
|---|---|---|---|---|
| `fva7` | off, 1 | 0.0074, 2.05% (the run-to-run floor: they do nothing here) | 10.53 | measured |
| `fva2` | on, 1 | 0.0073, 2.17% | 10.90 | measured |
| `fva8` | on, 0 | 0.0193, 6.73%: the old band, in straight-edged blocks round the right eye's own zone | 10.70 | measured |
| `fva9` | off, 0 | the reference | 10.45 | measured |

So AO on with borrowing off has no band and is the cheapest AO-on setting. `bAoDepthView` still serves `iAoFirstPerson=1`.
The sky banding of `bBorrowBeforeForward=0` is borrowing's too: its forward hook installs only with borrowing ready
(inferred from the code, not run).

**DLSS Quality at the user's real eye (batch-484).** Sanctuary, GPU-bound: DLAA K 12.75 to 12.97 ms a frame (GPU 12.37, dlq0, dlq4),
DLAA F 11.16 to 11.39 (10.76, dlq3), Quality K 9.36 to 9.60 (9.02, dlq1), Quality F 7.52 to 7.60 (7.16, dlq2). Quality renders
1429x1558 an eye into the same 2144x2337; DLSS's own cost follows the output, not the input (1.74 against 1.79 an eye with K). The
raster stages cost about 0.44 ms a megapixel in the left eye and 0.29 in the right (borrowing).

**The AO's depth without writing the game's (`[Stereo] bAoDepthView`, 2026-11-16).** What NGVR adds round the game's AO, measured by frame
time in like windows at the user's real eye in Sanctuary (batch-481; SteamVR closed, so its baseline, 12.6 to 12.7 ms of GPU, is lower than
the table below's): the right eye's depth and normals fills about 0.38 ms (gph1), the first person hidden about 0.55 (gph3, both eyes; 0.13
an eye of it is p.6010a, the first person's group with the depth copy after it), the per-eye AO history about 0.1 (gph2). The fills and the
hiding wrote the game's depth before the AO and put it back after: four full-screen depth writes in the right eye, two in the left. With
`bAoDepthView=1` one pass an eye makes a depth of NGVR's own (R32 float: the borrowed depth rounded to 24 bits, the far plane where the first
person is seen, the game's depth elsewhere), and the Dispatch hook hands it to the AO's one dispatch that reads the depth (its first, which
linearises it into slot 39; `bTracePasses` in lk31: cs#3 reads the main depth at srv0, cs#4 to cs#7 slot 39). The game's depth isn't written.

| Run, the setting | Frame ms (two windows) | GPU span ms | s4130 left, right | Basis |
|---|---|---|---|---|
| adv4 off | 12.98, 13.20 | 12.61 | 0.40, 0.61 | measured |
| adv5 on | 12.72, 12.95 | 12.35 | 0.35, 0.47 | measured |
| adv6 off | 13.25, 13.01 | 12.65 | 0.40, 0.61 | measured |
| adv7 on | 12.70, 12.91 | 12.33 | 0.35, 0.47 | measured |

About 0.28 ms a frame. What's left of NGVR's share: the depth copy after the first person's group (in p.6010a, 0.13 an eye with the
group's own draws), the normals and motion fill, the history copies.

The picture, both eyes' AO (rt28) and finished colour, on against off, mean per texel: the lockers with the hands (adv0, adv1) AO 0.37 and
0.34, colour 0.46 and 0.53, against 0.38 and 0.34 between two earlier runs of that pose (aoh1, aoi1); the rifle levelled into the lockers
(adv2, adv3) AO 0.46 and 0.38, against 0.50 and 0.42 between two runs of it off (adv2, adv8). The differences lie along the rifle's
muzzle in both eyes, where it sways. adv9 (on) drew a scoped rifle (`additem` rolls the scope), so it isn't compared.

**The right eye's AO from the left eye's (2026-11-16, measured offline, not built).** The ceiling: the right eye's AO not run
(`[Debug] bAoLeftEyeOnly`, gpe1) saves about 0.65 ms a frame. Prototyped on 42 dumps with both eyes' depth and AO
(`shots/work/s1112/tools/aowarp.py` and `aowarp2.py`, the table in `shots/work/s1112/aowarp-all-2026-11-16.txt`): each right texel
reprojected by its depth into the left eye, kept where the left eye's depth agrees within 2%, else filled from the nearest texel of like
depth. Where the left eye has the point (75 to 85% of texels) the warp is within about 2 of the right eye's own AO, against 0.2 to 0.5
between repeat runs, part of which is the AO's own difference between the eyes. With a gun raised near the face (agc, agx, mrg: the scoped
rifle, the rifle levelled) 8 to 19% of the right eye has no left texel even after the fill, the world beside and behind the gun, and the
right eye's own AO there is darker than average (222 to 233): the AO would go missing or smear there, in one eye, mid-view. Not built for that.

**GPU levers at the user's real eye (2026-11-16, measured, nothing built).** The fake headset at the Quest 2's 2624x2860 with the user's
INI (fRenderScale 0.817, so 2144x2337 an eye; DLAA K; borrowing), `bTraceGpu` and `bTraceStages`, no flush. Sanctuary is GPU-bound there:
the main thread waits 5 to 7 ms at present, so frame time is the measure. Boston Common is not (12.2 ms of main thread against 11.8 of
GPU, gpb2a and gpb2; gpb2a ran as `gb2` and overwrote that name's dump from 2026-11-06, which is gone). The baseline read 13.17 to
13.51 ms a frame in sixteen windows of eight runs (gpb1, gpb5, gpc0, gpc4, gpe0, gpe4, gpf0, gpf4), GPU span 12.77 to 12.90; gpe2 and
gpe3 ran as baselines too, their prefs edit having missed, and read the same.

| Change, Sanctuary | Frame ms | GPU span ms | Main thread, world L | Picture | Runs |
|---|---|---|---|---|---|
| None | 13.17 to 13.51 | 12.77 to 12.90 | 3.72 | | as above |
| DLAA model E (`[DLSS] sPreset=E`) | 11.53, 11.81 | 11.23 | 3.74 | NVIDIA's older model, called deprecated; the user's to judge | gpb3 |
| DLAA model F | 11.59, 11.76 | 11.12 | 3.73 | as E | gpb4 |
| The right eye's AO not run (`[Debug] bAoLeftEyeOnly`) | 12.55, 12.82 | 12.17 | 3.75 | wrong: the ceiling of any right-eye AO saving | gpe1 |
| Two sun cascades, not three (`iDirShadowSplits:Display=2` in Fallout4Prefs.ini) | 13.03, 13.21 | 12.61 | 3.27 | sun shadows' far split coarser, not looked at | gpf2 |
| Sun shadows to 2000, not 3000 (`fDirShadowDistance:Display`, the prefs) | 13.10, 13.28 | 12.69 | 3.36 | shadows end nearer, not looked at | gpf3 |

DLSS per eye reads 1.82 ms with K and 0.90 with E or F. Two cascades took the left eye's lights stage from 2208 draws and 1.27 ms of
main thread to 1304 and 0.80, so they're main-thread time far more than GPU time. At Boston (gpg0, gpg1, gpg2) they took the left
eye's world from 7.3 to 5.8 ms of main thread (its lights 2.2 to 1.36 ms, 1964 draws to 1123), yet the frame stayed at 12.2 ms: the
present wait rose from 0.01 to 1.05 ms, so the GPU (11.9 ms) became the limit. Boston sits where both are near the limit, and neither
lever alone moves it there; together they should, untested. In the stills neither shadow setting shows a difference at 826x900
(gpf0 against gpf2 and gpf3, a mean difference of 3.4 against 2.7 between two baselines), which says little at that size. Both shadow settings are read before NGVR can set them: through `sGameSettings` the draws
didn't change (gpc2, gpc3). The prefs file was edited for the run and restored after it (`cmp` against the backup); its lines end in
CR LF. The right eye's AO costs more than the left's (s4130 0.62 against 0.40), which isn't explained.

What's left in the right eye at this size, per frame: world 3.14 ms of GPU (borrow mask 0.39, G-buffer 0.85, AO 0.62, lights 0.41),
image-space 0.64 and DLSS 1.81, against the left's 4.09, 0.88 and 1.83. The right eye's image-space and DLSS run over the whole eye
though most of it is borrowed.

**The right eye's DLAA and image-space over only what it draws (Fable's idea, 2026-11-16): dead.** Its test: how big a box the right
eye's own pixels fill. In all 81 borrow masks in the dumps (`borrow-mask.png`, `[Debug] bDumpDepth`), the box round them covers 97 to
100% of the eye: the strip past the left eye's right edge runs its full height, and slivers beside near objects lie all over. Left of
that strip, the median is 79%. The right eye drew 11 to 76% of its pixels itself, median 55%, but those masks are mostly the test
cell's gun poses at 1307 wide, so that median says little about play.

**Lever 1, the right eye drawing the left eye's scene lists (2026-11-16, not built).** Boston Common and Sanctuary, the user's INI,
fake headset. Tools: `[Debug] bTraceGpuFlush`, `sSkipStage` as a list with `name:1` for the right eye only, MainAccum's calls as
`a.` stages, `bKeepLeftLists`.

| Finding | Runs | Basis |
|---|---|---|
| The GPU doesn't idle while the right eye culls: its `accum` reads 0.01 ms of GPU with every stamp flushed, at 1307 and 1752 wide. It's busy with the left eye's lights, image-space and DLSS then. So lever 1 saves main-thread time only | lv1b, lv1d | measured |
| The flush works: the left eye's own cull (its `accum`) reads 0.85 ms of GPU idle with it (precull 0.25, light update 0.03, the rest 0.57), its CPU time, and 0.01 without. That's GPU time a CPU-bound frame could get back. Lever 2's stretch, before the left eye's first stage (1.6 ms of CPU), read only 0.13 ms of GPU idle in the same run (world L 5.07 against its stages' 4.94): the GPU was still busy then | lv1a, lv1d | measured |
| Of the right eye's 0.81 ms in MainAccum: the main group's cull (`FUN_1417e08c0` at 0x1421f280a) 0.31, precull's pass 0.25, the light update 0.03, the other groups' culls about 0.2; the three accumulations (`FUN_1421c3c00`) and the threaded cull's open and close 0.00. Accumulation isn't threaded here | lv1e | measured, the 0.2 by difference |
| Leaving all of MainAccum out of the right eye crashes in `DeferredLightsImpl`, `BSCullingGroup::Add`: MainAccum sets up the deferred lights' groups each eye | lvs1 to lvs3 | measured |
| Leaving out only the main cull leaves the right eye 110 of 1356 draws, and leaving out MainAccum's head (`FUN_1422cfc00` on both accumulators) and the group's reset too, 111. The left eye's drawing empties the lists, not the right eye's MainAccum | lvs5, lvs7 | measured |
| What empties them: each batch renderer's `autoClearPasses` (+0x350). `FUN_14221f620` zeroes a list's head after drawing it; `FUN_142220ac0` a geometry group's. Each geometry group has its own batch renderer (made at 0x142220a7d), and walking the groups at the batch renderer's +0x358 as CommonLibF4 lays them out crashed | lvk1 to lvk3 | read from the code; crash measured |
| The flag off on the two accumulators' batch renderers alone changed nothing (108 draws); on the groups' own too, the game hangs at the right eye's first frame | lvk4 to lvk9 | measured; why it hangs inferred |

What building it would take: every right-eye accumulation into a kept batch renderer stopped, not just the main cull (the hang
looks like a pass linked twice); the deferred lights' groups still set up per eye; precull's pass handled apart (its 0.25 is in
the 0.81); the left eye culled against both eyes' frustums; bClearZPrepass off for it. The ceiling is about 0.55 ms of main-thread
time with precull left in, 0.8 with it out, and none of it is GPU time. The test that would settle the hang: `bKeepLeftLists` with
every right-eye cull left out, not only the first (the other three `FUN_1417e0270` and `FUN_1417e08c0` pairs, 0x1421f281f to
0x1421f28af, need adding as stages).

**How to compare runs.** Frame time drifts down for a minute or more after load, so compare at the same time since load. It's also bimodal from run to run, with the right eye's `p.6cd0b` at 1.00 ms or 1.57 ms for the same draws and the left steady at 1.05. That's most of a spread of 10.4 to 11.1 ms in identical runs, and it's not explained. A single on and off pair can't show a main-thread gain under about 0.7 ms, and the first reading of `SSR` off as a 0.3 ms frame gain doesn't survive that. The GPU figures hold still far better. A pass over the logs in `shots/dumps` on 2026-11-06 (96 runs with both eyes' stage times) puts that split with the z-prepass on. With today's defaults, the z-prepass off and the sun's shadows once at 2144x2337, the right eye's `p.6cd0b` held at 0.95 to 1.02 ms in 30 Boston Common runs, 0.97 to 0.99 in 9 at Vault 81 and 1.00 to 1.03 in 6 in Sanctuary. With the z-prepass on, four Boston runs read 0.74, 0.78, 1.23 and 1.10. The left eye has a rarer slow mode of its own: 1.52 and 1.56 ms in 2 of the 30, against 1.23 to 1.28 in the rest, at the same draw counts. Not chased further.

**GPU by stage, `bTraceStages` with `bTraceGpu`.** Timers include any idle wait for the CPU, so the left eye's first stage after a long stretch of main-thread work reads high. `p.5ea0a` has no draws of its own: it's the z-prepass, which runs just before it.

| Right eye, ms, 2144x2337 | Base | No SSR |
|---|---|---|
| `p.5ea0a` (z-prepass) | 0.26 | 0.26 |
| `p.6cd0b` (G-buffer) | 0.78 | 0.74 |
| `s4130` (SAO) | 0.30 | 0.30 |
| `lights` | 0.60 | 0.60 |
| `composite` | 0.65 | 0.37 |
| `forward` | 0.40 | 0.40 |

**Screen-space reflections (`bScreenSpaceReflections`, off by default).** They cost 0.27 ms an eye in `composite` and each eye traces only its own view. Against a repeat control at Boston Common in clear weather there's no visible difference: mean 1.82 and 3.40% of pixels past 16, where a repeat of the control gives 2.41 and 4.31%. Not yet seen indoors or in rain, which is where they'd show. Setting `bScreenSpaceReflections:LightingShader` once the game's up does nothing, because the renderer copies it at startup to a byte (0x143e5dfc1), and that's what's written.

Don't compare brightness between frozen runs: the exposure a frozen picture lands on varies from run to run with identical settings (mean difference 22.94 between two such runs, sky included). Use unfrozen pairs at a later time, `fDumpAfterSeconds=24` with no timescale command, and a repeat of the control as the baseline.

**`SAO` on its own at the console does nothing:** it prints usage. `sao off` is the command, and the AO already runs downscaled by default. `TSSS` saves 0.05 ms an eye.

**What's in the FO4VR stack, and what's worth having.**

| Mod | What it does there | Verdict |
|---|---|---|
| vrperfkit (`dxgi.dll`), CAS, 0.9 scale, fixed foveated | Its own log says "Mod features are currently not supported on Vulkan output", so under DXVK it does nothing | Nothing to bring over. Its foveation needs NVAPI's D3D11 VRS. The software version is the radial density mask already in the plan |
| `fTAAPostSharpen=0.675`, `fTAAPostOverlay=0.675` in `Fallout4Custom.ini` | The game's own TAA sharpening, against defaults of 0.21 | Worth testing: it's one setting, and the blur complaint is open |
| Daytripper4 | VR-only backports: ESL support, Creation Club, free build, book text. Plus a few VR fixes | The flat game has most of this natively. `ProjectileDownwardAiming` ("fixes bullets collide at feet, if guns are aimed downward") isn't needed: shots aimed 60 and 85 degrees down land on the sight's dot ("Laser sight") |
| HighFPSPhysicsFixVR | Speed untied from frame rate | Already in NGVR, `bUntieSpeedFromFPS` |
| Buffout 4 VR | As above | Nothing for frame rate |
| `place.dll`, `placeinred_vr.dll` | Place anywhere, red placement, snap and outline toggles | Into the building plan, `docs/BASE-BUILDING.md` |

### The hint audit (2026-11-19, `[Debug] fDryPressesAfterSeconds`, `[Prompts] bLog`)

The user, after the 18 November play test: "a lot of the control hints are wrong ... we'll need to support more than just the
Quest 2", and asked for one way in for the input rather than three (the pad's XInput, the gameplay actions as events, the mouse
mode's keys). Before the rework, every menu's hints were checked against what each control does there, on the user's INI with
FallUI. Each run opens one menu with real presses; from `fDryPressesAfterSeconds` each control is pressed once and logged as what
it would send ("input: dry: the pad would have buttons", "panel: dry: key"), the game getting none of it. `[Prompts] bLog` writes
one "audit" line per hint: its label, what its icon shows, the control NGVR takes it for. `[Debug] bLogInputEvents` now logs every
input context's map for all three devices (the scratch copy is `shots/work/aud/maps.txt`).

What each control sends in the game's menus (pad menus; the user's INI): right trigger nothing (the laser's click: `ClickHand` is
the laser's hand in every pad menu), left trigger nothing (`sLeftTrigger=VATS`, so `fVatsNearHeadMetres` 0.13 gates it in every
context), right grip RB (or the grab's far lock takes it, `aud2`), left grip nothing, right A A, left A X, right B B, left B Start
(`sLeftB=Pause`) but Y in the Pip-Boy (`bPipboyYIsPadY`), left menu Start, left stick click LS, right stick click the quick wheel.
In the mouse mode: right A E, left A R, right B Tab, left B T, left menu Esc, the trigger the click.

| Menu (run) | Hint | Wrong because | Cause |
|---|---|---|---|
| Conversation (`aud9`) | the Y choice | left B sends Start there: no control picks it, the Quest's Y opens the pause menu | a control remapped for play |
| Pip-Boy inventory (`aud2`), perk chart in pad mode (`aud3`), FallUI's container and workshop bars | LB (FallUI's settings, PREV RANK) | shown as the left trigger, which the VATS gate holds back | the same |
| Pip-Boy STAT (`aud2`) | PERK CHART (Y) | right on Touch by chance: the rule can't see `bPipboyYIsPadY` (control "none") | the same |
| Perk chart, pad mode (`aud3`) | NEXT RANK (RB) | showed the stick click: `bFavouriteStickClick` applied to every hint while the Pip-Boy was open. Fixed (6cc7271, `fav1`) | wrong mapping |
| Perk chart, mouse mode (`aud3`) | ACCEPT (Enter), PREV RANK (Ctrl), NEXT RANK (Alt) | no control sends those keys; right A sends E, which no context there maps | key nothing sends |
| VATS (`aud8`) | CYCLE TARGET, BODY PART | a stick's glyph (K, F): marks have no sticks or d-pad | no mark |
| FallUI container (`aud4`, `aud17`), workshop (`aud18`) | the whole bar: FallUI, STORE, TAKE ALL, INSPECT, EXIT | never found: FallUI's `BetterButtonBar` holds `BetterButton`s (a `bsHint` member) whose glyph is the TextField `tfKey1` of a child, in the controller font, not BSButtonHint's `IconHolderInstance` | walk can't see it |
| Workshop's first box (`aud7`) | "Move between options with ... press (A) to build" | glyphs in MessageBoxMenu's `Body_tf` text; only the power armor tutorial's text has a swap | running text |

Right as they are: the HUD's loot list (TAKE, TRANSFER) and rollover, the Pip-Boy's STIMPAK, RADAWAY, DROP, FAV, ACCEPT, CANCEL,
the perk chart's CLOSE, VATS' SELECT, ACCEPT, RETURN (its bar hidden by `sHiddenHints`), the terminal's EXIT and LOAD HOLOTAPE,
lockpicking's EXIT, the Pip-Boy map's PLACE MARKER (the laser's click), LOCAL MAP (R) and PERK CHART (T) in the mouse mode
(`aud16`: R and T are the VirtualController context's XButton and YButton keys). The pause menu shows none.

Other readings: the pad's own X at the loot list is named `ReadyWeapon` too (`aud15p`), the gameplay map's, so the game names it by
context 0 there. The loot list at the test cell's locker came and went every 0.1 s (context 25 pushed and popped), so the TRANSFER
press test (`aud15`, `aud19`, events and pad) drew the weapon both ways and proves nothing about TRANSFER.

The plan from it, each its own commit with an on/off proof: (1) a route that says what each control does now, which Input.cpp
presses by and Prompts draws by, first with no change in behaviour; (2) a menu layout, each control its own pad button in menus,
and play's features (the grab) standing aside there; (3) the VATS gate only where VATS opens; (4) stick and d-pad marks; (5) FallUI's
`BetterButton`s; (6) glyphs in a message box's text; (7) the mouse mode's keys from the context maps (the perk chart's Enter, Ctrl,
Alt); (8) events in menus last, behind a setting.

### Answers to the play test of 18 November (2026-11-19)

The user's answers are in `shots/work/playtest-open-2026-11-18.md`; the new list is `playtest-open-2026-11-19.md`. Each fix is its
own commit with its runs; the commit messages have the numbers. What isn't obvious from them:

- **Conversations** (`Dialogue.cpp`, `[UI] bDialogueChoicesStay`). The conversation update (ID 2227151) hides the choices on any
  frame the player doesn't face the speaker, not only on the looking event (ID 2249660): hooking the event kept DialogueMenu's flag
  and lost the choices (dlg1d). Both of its camera questions (+0x679, +0x891) have to answer yes. Testing it needs a turn of 135
  degrees: at 90 Codsworth stayed under the crosshair (dlg0d).
- **The perk chart** (`Panel.cpp`, `[Laser] fPerkChartStickSpeed`). LevelUpMenu's PerkGrid takes arrows only off a PC, and the
  laser's mouse mode is a PC. Its `MoveGrid(dx, dy, tween)` is public and kept to its bounds, so the stick calls it on the UI thread.
  `onLeftStickInput` is public too, unused. The grid runs y 0 to -1185 with seven columns that all fit.
- **Hints** (`Prompts.cpp`, `PromptsLogic.h`, `[Prompts] bTrueHints`). The rule for which presses reach the game is one function,
  `input::ReachesGame` (`InputLogic.h`), used by `Input.cpp` and the hints. Only the quick menu's stick click is taken now. A hidden
  hint leaves its gap in the bar: `BSButtonHintBar` lays out by the hint data's `ButtonVisible`, and `BSButtonHint` has no getter for
  its private `_buttonHintData`. In the laser's mouse mode every hint is clickable (`BSButtonHint`'s CLICK calls `onTextClick`), but
  that doesn't make a key hint the trigger's: in the perk chart the laser moved onto NEXT RANK unhovers the perk and its description
  goes before the click (pkk2), so keys no control sends stay as keys (90f83e6). Only the Pip-Boy's inventory and the perk chart
  were run. Perk chart clicks: `RQ0.61,0.87` is Gun Nut, the hint bar is at v 0.935, NEXT RANK u 0.60, PREV RANK u 0.47.
- **The lighter** (`Throw.cpp`, `[Throw] sLighterHold`, `bLighterFlameUp`, `fLightReachCm`, `sLighterFlameAt`). `LighterOn.nif`:
  body x +-0.85, y +-3.43, z 0 to 6.8; billboard `flame` (mode 1, about up) at 0,1.51,4.80 over the flame shape (z 0 to 6.39) and
  billboard `GlowMesh08` (mode 4); the flame's card faces along x with z up. The mode is the low 3 bits of `NiBillboardNode::flags`
  (+0x140). The game's billboard turn is 0x1416dbc80, called from its UpdateWorldData (vtable slot 0x34, 0x1416dbae0, which sets only
  the world place and scale): mode 1 turns about one of the node's own level axes; mode 5 sets the world turn to the world's axes,
  then turns about the world's up toward the camera; modes 3 and 4 face a centre (0x1416dc920). Reading the matrix's rows said mode 5
  faces the node's y, but the card (facing x) was edge on after a quarter turn (lfu5) and full without one (lfu7): it faces x. So the
  fix is mode 5 alone. Turning the node or its parent each frame (lfu1, lfu3) or mode 0 (lfu2) failed too. The billboard node's
  world place read from Throw's update was a fixed 12 m off (ltp), so the lighting point is the billboard's model place carried by
  the hand bone plus the height up the world's up (d11f14a). Rolled 53 degrees, `LA15.9,43.7,0.170,0.234,-0.364,53.0` lights at
  3.7 cm (ltr4). The fake off hand at `LA15.9,43.7,0.109,0.216,-0.357,-37.0` with the molotov recipe
  of `batch-763.sh` puts the flame 2.5 cm from the rag; the arm covers the eyes there, so the lit flame shows only at the top of the
  right eye.
- **The combat knife** was tilted 30 degrees forward in the user's NGVR-Weapons.ini (`sSwungHold`, rotation about the bone's y),
  backup `shots/work/NGVR-Weapons.before-knife30.ini`. The other blades share the old hold and weren't changed.
- **The hand HUD's sizes** (`HandHud.cpp`). A piece's place is logged again when its size changes by more than 8 pixels, forty lines
  a session, for the workshop's ") EX" on the right wrist (the user's F10 of 18 Nov 18:28:58). WorkshopHints was 42 wide as workshop
  mode opened in that log; the harness's workshop bar was empty (748b), so it waits for the next F10.

### Busy places (2026-11-19)

The user asked for performance runs in busy places such as Diamond City, and in their F4VR save's Red Rocket, whose settlement
is large. The harness used the user's INI at their eye size (2624x2860 scaled by fRenderScale 0.817, so 2144x2337), with
`bTraceGpu`, `bTraceStages`, 2 pm, clear weather and the head still. It ran on an idle machine, with empty hands in every run (the
plasma rifle's equip hadn't drawn by then). The timing windows are 600 frames each.

| Place | Frame ms | GPU ms | Main thread world L + R | Present wait | GPU lights L, R | Runs |
|---|---|---|---|---|---|---|
| Sanctuary, the user's spot | 9.92 to 10.04 | 9.66, 9.69 | 3.53 + 1.90 | 3.6 | 0.80, 0.27 | sct1 |
| Boston Common | 9.45 | 9.13, 9.14 | 4.25 + 2.40 | 1.8 | 0.50, 0.27 | bcp1 |
| Red Rocket, a new game | 10.52 | 10.21 | 3.85 + 2.10 | 3.6 | 1.10, 0.62 | rrv0 |
| Outside Diamond City's gate (`coc DiamondCityExt`) | 11.29 | 10.91, 10.93 | 5.20 + 2.27 | 2.9 | 1.95, 1.00 | dcp1 |
| Diamond City's market (`coc DiamondCityOrigin`) | 12.30 to 12.36 | 12.02, 12.04 | 5.70 + 2.63 | 3.1 | 1.70, 0.98 | dcp2 |
| Diamond City's upper stands (`coc DiamondCityUpperStands`) | 11.93 to 11.98 | 11.60, 11.64 | 6.31 + 2.95 | 1.75 | 1.35, 0.73 | dcp3 |

All of these are measured. The GPU sets the frame everywhere: the main thread waits at present in every row. Diamond City's
market costs 2.3 ms more GPU than Sanctuary. Most of it is the deferred lights (left 1.70 against 0.80, right 0.98 against
0.27) and the G-buffer (1.05 against 0.84). The upper stands have the most main-thread work of any spot: about 10.2 ms (frame
less present wait) against 11.6 of GPU. The right eye's world there is 2.95 ms of it. On a CPU about 15% slower than the
user's 5800X3D, the main thread would set that frame (inferred). That is the kind of place SINGLE-PASS.md's second decision
waits for. The same session's harness reads 9.7 ms of GPU at the Sanctuary spot. The user's headset log read 14.05 ms a
frame there on 18 November with these settings (SteamVR's game GPU 13.2). Adding the market's 2.3 ms to that gives about
16.4 ms, past the 13.9 ms slot at 72 Hz, so expect missed frames in the market (inferred). One run against another of the
same place differs by about 0.25 ms here (rrv3, a second fresh Red Rocket that happened, read 10.46 GPU against rrv0's 10.21).

**The user's F4VR save: not loaded.** Its Quicksave0 of 4 November names 65 plugins. Fallout4_VR.esm, FRIK, Homemaker,
Snap'n Build, Scrap Everything and about 40 more aren't in the flat game. `shots/work/s1112/vrsave.sh` isolates a run's saves:
`[General] sLocalSavePath=Saves\NGVRTestSaves\` in Fallout4Custom.ini, with only a copy of the `.fos` there. The ini was
restored byte for byte, and the folder was removed after. The user's 55 flat save files were never in reach.

The load itself failed in the harness:
- rrv1: an A press at the main menu got past "Press any button to start" by the laser's click. It then opened Bethesda.net's
  sign-up box, which has an email field. Four more A presses followed while the box was up (at 17, 20, 24 and 30 s), and the
  box's A is CREATE ACCOUNT. The email field was empty, so nothing was sent (inferred: the box stayed up).
- rrv2 and rrv3: a dev command queued BGSSaveLoadManager's `kLoadMostRecentSave`. The load went back to that start screen,
  both from the main menu and from a game already going. In rrv3 the timed `coc` then started a second new game, so rrv3's
  numbers are rrv0's.
- rrv4: fake B presses don't pass the start screen.
- rrv5: a save the same run made (console `save` into the isolated folder, so the newest) bounced back the same way.

So the harness's load path fails whatever the file is, and whether the flat game accepts the F4VR file at all is unknown.
The save list was never built by hand (the task `kBuildSaveGameList`), and the start screen was never passed, so either
could be the cause. The command was reverted. A load in the headset by the user would answer whether the file works; it
isn't known to. Homemaker 1.79.6 NG (3 files, 1.75 GB) is in Downloads and not installed. The settlement's Snap'n Build,
FunctionalDisplays and NukaVimRack pieces would still be missing. Without Scrap Everything, the precombined meshes it broke
would come back, so the flat scene would be lighter than F4VR's for a reason that isn't NGVR (inferred).

### No z-prepass (`[Stereo] bZPrePass`, `ShaderPatch.cpp`)

On by default in the game, off by default here. The z-prepass was the largest main-thread item left: about 1,900 draws an eye. `bZPrePass:Display` only decides whether `FUN_14217a050` adds the extra pass, so turning it off is cheap, but three things then break, each found by looking at the picture:

1. **The G-buffer doesn't write depth.** 3,480 of its draws a frame test only, leaving the writing to the z-prepass, so whatever's drawn later paints over them and buildings vanish. While the prepass stage (`kPrepassSite`) runs, `HookedSetDepth` swaps each test-only state for a writing twin.
2. **Blended draws mustn't write.** The 90 or so decal draws (`p.6010a`, `p.6010b`: blend on, write mask 7) keep their own state, or they'd claim depth where they're see-through. `HookedSetBlend` tracks that.
3. **75 pixel shaders write depth before they discard.** They force the early depth test and also discard. That's fine under a test-only state. With a writing one, an alpha-tested card leaves depth with no colour, and the G-buffer isn't cleared, so a hard-edged patch of the other eye's old picture shows on the tree. `ShaderPatch` clears the flag (`dcl_globalFlags` bit 13) as the game creates them and recomputes the container's checksum, which native D3D11 checks. All 75 write 5 or 6 render targets, so they're all G-buffer shaders; the 53 that force it without discarding are left alone. The checksum code's test vectors come from a script that reproduces all 3,939 stored checksums in `Fallout4 - Shaders.ba2`.

`[Debug] sPixelTrace` is what found the third: it logs every draw that changes one pixel's colour or depth in one frame. Since 2026-11-10 it's `eye,x,y,wait[,through]`: eye 2 traces both eyes in one frame; the wait is frames or `dump`, the first dump frame, so the traced frame is the first still's; `through` 1 goes on through the eye's image-space pass, where every target is watched at the pixel scaled to its size; compute dispatches are checked too, and each logged draw lists its pixel shader's inputs with their values at the pixel. Only targets of the eye's size, the main depth's, are watched in the world, so a square eye works now. `tools/ptdecode.py LOG` decodes the values by format, from the image-space part on (`--all` for the whole trace). It showed a 21-index draw moving depth and not colour. Colours that look like another view with black where the sky was are that buffer's old contents.

Measured on the fake headset, 2133 memory, two runs each unless noted. Frame ms, z-prepass on then off:

| Scene | On | Off | What limits it |
|---|---|---|---|
| Boston Common, 2144x2337 | 10.33 to 10.68 | 8.63 to 8.71 | main thread |
| Boston Common, stage trace off, one run each | 10.34 | 8.67 | main thread |
| Boston Common, 2624x2860, one run each | 10.34 | 9.72 | GPU, which also fell by about 0.5 ms |
| Boston Common, DLSS on, one run each | 11.28 | 10.49 | |
| Diamond City walls, night, one run each | 8.99 | 8.77 | |
| Goodneighbor, rain, 9pm, one run each | 8.49 | 8.13 | |
| Sanctuary | 6.88, 6.96 | 7.09, 7.11 | GPU: overdraw |
| Sanctuary, gun drawn | 6.91, 7.01 | 7.17, 7.19 | GPU: overdraw |
| Vault 81 entry | 5.75, 5.76 | 6.60, 6.67 | GPU: overdraw |

It takes most off the frames that are closest to the budget and adds a little to those with room to spare. In the G-buffer, overdraw is why: with a z-prepass Vault 81 shades each pixel once, 0.17 + 0.42 ms an eye, and without it 1.0 ms. A dense forest wasn't tested. If a place turns up where the GPU is the limit and this hurts, `bZPrePass=1` puts it back; a hybrid that keeps a z-prepass for the largest occluders only hasn't been tried.

Picture checks, control against test with a repeat of the control as the baseline: Boston Common mean difference 2.00 and 2.18 against 2.16, Sanctuary 2.99 and 3.07 against 2.39, Vault 81 0.45 and 0.47 against 0.31, with the extra in Sanctuary being moving foliage in both. Single pairs: Diamond City 0.18, Goodneighbor 0.55 (rain streaks and a settling body). Not yet looked at in the real headset.

### Screen-space reflections, off by default (`[Stereo] bScreenSpaceReflections`)

Each eye traces its own, so they can disagree between the eyes. The cost is in `composite`: 0.42 to 0.47 ms an eye at the sizes tried. Vault 81 falls from 7.53 to 6.58 ms a frame with them off. No visible change in dry Boston Common, in rain there (`fw 1CA7E4`), or in Vault 81: on against off is the same size of difference as a repeat of the same settings, 1.67 against 1.51 in the rain. Foreground debris and weeds are placed at random on load, so they differ between any two runs at that spot. Not tried: a really wet floor indoors, where they'd show most.

### Ambient occlusion (`[Stereo] bAmbientOcclusion`, on by default)

Setting it to 0 clears the toggle and the active flag on `EFFECT_SAO_CS` at game data, the same fields the console's `sao off` changes. The `s4130` stage then disappears from the GPU trace, and at Vault 81 the picture differs from `sao off` by a mean of 0.26 and 0.46 with no pixel past 16.

The saving is 0.32 ms an eye. Vault 81 falls from 6.65 to 5.88 ms a frame. Boston Common doesn't move, 8.91 to 8.89, because it's CPU-bound there. It stays on because turning it off visibly brightens grates and contact shadows: a mean of 3.06 and 1.19 in the left and right eye against the picture with it on.

### Sharpening (`[Stereo] fSharpen`, default 0.5, `Blit.cpp`)

`fTAAPostSharpen:Display` does nothing with `bDisableTAA=1`: setting it to FO4VR's 0.675 moves the picture by a mean of 2.19, no more than two runs of the same settings do. So FO4VR's sharpen doesn't carry over and NGVR has its own pass.

The pass runs once per eye in `CopyWorldTargetTo`, after DLSS, and follows AMD's CAS: a negative lobe from the four neighbours, scaled back where the local contrast is high so edges don't ring. It works on the sRGB encoding, since that's what the eye sees.

| Scene | `fSharpen` | Frame ms | GPU ms |
|---|---|---|---|
| Boston Common | 0 | 8.71 | 7.07 |
| Boston Common | 0.5 | 9.01 | 7.22 |
| Boston Common | 1 | 8.70 | 7.12 |
| Sanctuary, DLSS on | 0 | 10.84 | 10.49 |
| Sanctuary, DLSS on | 0.5 | 11.13 | 10.67 |

Total GPU time moves by under 0.2 ms a frame, within the noise (see "How to compare runs"). The pass has no stamp of its own, since it falls after `kDlss` and so lands in the next interval, so this is an upper bound and not a measurement of the pass.

From stills at the eye's native size (`iEyeWidth=800,iEyeHeight=872`): 0.5 is clearly crisper on walls and branches with no obvious halos, and 1 starts to bring out faint texture in the sky and accent stair-stepping. Shimmer in motion can't be judged from stills, and aliasing is already prominent with TAA off, so 0.5 is a first guess for the user to judge in the headset.

### Hidden area mesh: parked

ALVR supplies no mesh. `GetHiddenAreaMesh` returns 0 triangles for both eyes and all three types, asked of the running SteamVR with the Quest 2 as the headset. So a mask would have to be a shape of our own, and that's a poor bet here.

How much of each eye the panel shows, from real captures: the Quest's own screen (`adb screencap`, after the lens warp) against the eye's dump, fitting a radial warp with the lens centre fixed at the middle of the lit area, plus a head rotation since the two weren't taken at the same moment. The fit's correlation is given because a poor one is meaningless; a fourth capture, at 0.34, was discarded.

| Capture | Correlation | Eye that never reaches the panel | What an ellipse hiding 11% would cut that the panel shows |
|---|---|---|---|
| `pl1` | 0.85 | 4.9% | 76% |
| `pl2` | 0.88 | 9.6% | 55% |
| `fix2` | 0.70 | 9.3% | 68% |

About 15% of the panel is never lit, but that's the panel's rounded shape, and most of it lies beyond what the eye picture covers. The picture's corners barely fall off it. The 11% ellipse assumed earlier would have cut mostly pixels you can see.

The most it could save: 5 to 10% of an eye's pixels, at the earlier estimate of 0.43 ms a megapixel an eye, is 0.11 to 0.21 ms an eye, only when GPU-bound, and only in passes that test depth. The compositor's reprojection also reads past that edge when the head moves fast, so the mask would come into view then. It's worth building with OpenXR for headsets that supply a mesh.

To repeat the fit: it needs only a Quest capture and an eye dump of the same scene from `tools/vrrun.sh`. The lens model used is `t = s * p * (1 + k1 r^2 + k2 r^4)`, with p in panel pixels from the centre over 916.

### Radial density mask: parked

The question was whether shading the outer part of each eye at a lower density could pay. The test: each eye at 1716x1870 against 2144x2337, 36% fewer pixels (1.80 megapixels an eye), on the fake headset with the stage timer, and a repeat at full size as the baseline. Runs `rd0`, `rd1`, `rd8` in Sanctuary and `rv0`, `rv1`, `rv8` at the Vault 81 entry.

| Scene | Frame, full size | Frame, 64% | GPU stages, both eyes, full | At 64% | Per megapixel an eye |
|---|---|---|---|---|---|
| Sanctuary | 7.32, 7.32 ms | 6.08 to 6.17 ms | 6.09, 6.06 ms | 4.48 ms | 0.44 ms |
| Vault 81 entry | 6.75, 6.82 ms | 4.68 ms | 5.48, 5.54 ms | 3.85 ms | 0.46 ms |

Sanctuary at 64% turns CPU-bound: its present wait falls from 1.9 ms to 0. The two eyes' G-buffer passes match at full size (1.05 and 1.03 ms) but not at 64% (0.93 and 0.72 ms for the same draws), and why isn't known, so the table gives both eyes rather than one figure.

Where that cost lies, per eye, for the 1.80 megapixels taken away (left eye, right eye):

| Pass | Sanctuary | Vault 81 | Can a mask reach it? |
|---|---|---|---|
| G-buffer (`p.6cd0b`) | 0.12, 0.31 ms | 0.26, 0.28 ms | Yes |
| Forward | 0.15, 0.17 ms | 0.06, 0.05 ms | Yes, but its holes need filling |
| Lights | 0.10, 0.17 ms | 0.31, 0.07 ms | Only where the light volumes' depth test rejects masked pixels, and the holes need filling |
| SAO (`s4130`), a compute pass | 0.12, 0.12 ms | 0.13, 0.13 ms | No |
| Composite | 0.13, 0.12 ms | 0.12, 0.12 ms | No |

A mask that skips a quarter of each eye's pixels (1.25 megapixels) in the outer view, Valve's checkerboard, reaches at most the first three rows: about 0.7 ms a frame in both scenes. But in a deferred renderer the holes have to be filled before the lights and the screen-space passes read them (SAO, TAA or DLSS). That means rebuilding every G-buffer target in the outer view, and then the lights shade the filled pixels at full cost anyway. What's left is the G-buffer's own share, 0.3 ms a frame in Sanctuary and 0.4 ms at Vault 81, less the cost of the fill. The fill would also shimmer in the outer view under TAA and DLSS.

Against that: both scenes run at 6.8 to 7.3 ms a frame against 13.89 ms at 72 Hz, and Boston Common, the slowest scene here at 10.5 to 11 ms, is CPU-bound, so it gains nothing. So it's parked.

The better tool for the same idea is variable-rate shading. It shades the outer view at 2x2 with no holes to fill, in every pass that rasterises, the lights and the composite included. On D3D11 it exists only through NVAPI, and DXVK-NVAPI doesn't implement it. Its D3D11 source (`src/nvapi_d3d11.cpp`, master, read 2026-11-06) defines 23 calls and none for shading rates, and its `NvAPI_D3D1x_GetGraphicsCapabilities` sets `bVariablePixelRateShadingSupported` to 0. The installed copy carries the names (`NvAPI_D3D11_CreateShadingRateResourceView` and the rest), but it carries all 676 NVAPI names and answers "Not implemented method" for those it lacks. So under Proton it's out. On Windows, NVIDIA's own driver has it on Turing and later, which is where most users will play. If it works there, about 0.37 ms per megapixel an eye is within reach (everything but the compute pass). Shading half of each eye at 2x2 cuts 37% of the shading, at most about 1.4 ms a frame in Sanctuary and Vault 81, less in practice since depth and blending don't shrink with the rate. It can't be built or checked on this machine, so it waits for a Windows tester.

### The Unofficial Patch

Installed in `Data` as the user asked, 2.2.2a, enabled through `AppData/Local/Fallout4/Plugins.txt`. It's for bugs, not speed. Boston Common with the files out of `Data`: 8.72, 8.72 ms. With them in: 8.90, 8.67 ms, where the 8.90 is the right eye's `p.6cd0b` run-to-run difference (1.19 or 1.38 ms for the same draws, still unexplained). The game opened its archives in both on runs and neither off run. The game enables it by itself once the files are in `Data`, so a control has to take them out.

### What else changed in input

`PostKey` sets `RI_KEY_E0` for the arrows, Home, End, Page Up and Down, Insert and Delete. `tools/testrun.sh` takes `Section.key=value` and refuses a bare key
that's in several sections: one test silently turned the pad's B into Tab that way. Fake input: `Hy<degrees>[,<degrees up>]` and `Hp<x>,<y>,<z>` for the head.

**Movement after NGVR's menu or adjust mode (2026-11-06, the user in the headset: "movement is disabled for a while").** The pad stays idle after either closes
until no button is down, so the press that closed it can't reach the game. That test took every bit in `Controller::buttons`, the capacitive touch bits too, and on
Touch controllers a thumb rests on a stick and a finger on a trigger nearly all the time: movement came back only when every finger left every control. Now only
presses count (`kPressBits`, `AnyPressed` in `Headset.h`, tested in `MenuTests.cpp`). The fake headset never sets touch bits, which is why no test saw it. Proof,
fake headset, the player's place from `bLogCamera`: with a stick touch held after a B close (`tb1`) the left stick walked 312 to 370 units a second at once; with
the trigger held (`tb2`) nothing moved until it was let go, then it walked. The old code wasn't run as an off control: that it waited for the touch bits is read
from the code.

**The two-stick hold sprinted or sneaked (`InputLogic.h`, `[Input] fStickClickWaitSeconds`).** Both stick clicks down are NGVR's hold, and the pad never saw them
then. But hands don't press both on one frame: the first down reached the game as `LS` (sprint) or `RS` (sneak) until the other joined, and with nothing open
to idle the pad, the last let go did too. Logged now as `input: the left stick click reaches the game as ls`; `tb1` and `tb2` had one at the start of each hold.
Now a click alone waits 0.15 s; the other joining in that time makes the hold, and nothing of either reaches the game until both are up. A tap shorter than the
wait is shown to the game for the wait after it's let go, so a quick click still sprints or sneaks. With the left 0.1 s ahead and let go 0.3 s after (`tb4`, the
menu off so the hold recentres): no line at either end, both holds recentred, and a lone 0.05 s tap reached the game. With the left 0.3 s ahead (`tb3`) it
still sprints: that's longer than the wait, and the setting is there for slower hands. A sneak that the user didn't ask for is one reading of "my character is
still squatting" after the calibration; the other is the eye height (see the menu section).

### DLSS (`Dlss.cpp`, `DlssLogic.h`, `[DLSS]`)

Off by default. Everything below ran on the fake headset. Streamline's swap chain proxy has never run with SteamVR and ALVR, and only the user can judge the picture in the headset.

**To try it.** `tools/get_streamline.sh` once, then `tools/quickload.sh bEnable=1 DLSS.sMode=DLAA`, or `DLSS.sMode=Quality`, or add `sPreset=F`. `tools/launch_fo4.sh` turns NVAPI on when the installed INI has `[DLSS] bEnable=1`, or with `NGVR_NVAPI=1`. Launched by hand or from Steam, it needs `PROTON_ENABLE_NVAPI=1 DXVK_ENABLE_NVAPI=1 %command%`. NGX takes about 8 s to start at GameDataReady, and the first evaluation of a session stalled about 12 s.

**Neither DLSS nor single-pass stereo is in the game.** The user asked whether the next-gen update supports them natively. A search of `Fallout4.exe` 1.11.240 finds no DLSS, nvngx, NVSDK, Streamline, sl.interposer, FidelityFX, FSR, XeSS, d3d12, vulkan, Multiview, VPAndRT or SV_ViewportArrayIndex. `SinglePass` appears once, as `bSinglePassDirShadow:Display`, which is about shadows.

**What it's fed.**

| Input | Where | Proof |
|---|---|---|
| Colour | Slot 3 at the end of `DrawWorld::Imagespace` with TAA's effect off, so the finished tonemapped picture | Picture |
| Depth | `iDepthTarget=1`, the logical ID of kMain, looked up each frame; not inverted | `[Debug] bDumpDepth` at the dump frame, DLSS Quality at 3149x3432, Sanctuary: until 2026-11-06 it read platform slot 1, which is all zeros by then in both eyes, so DLSS had no depth at all. kMain is platform slot 2: render-sized, 2099x2288, 0.0095 at the hands, 1.0 on 37% of the picture, the sky. Near is low, so not inverted |
| Motion | `iMotionTarget=29`, the platform slot. Texture units, previous = current + vector | 23,000 samples per run, yaw and pitch, against what the frame's camera matrices predict: slope 0.997 to 1.000, p10 to p90 of the ratio within 0.996 to 1.001, x and y, both eyes |
| Jitter | Halton, written into `proj[8]` and `proj[9]`, `fJitterSign` 1 | Still head, frame-to-frame change on edges. Off 4.76, DLAA 1.85, Performance 4.25, Performance with the sign flipped 8.01 and visibly smeared |

**Mip bias (`bMipBias`, `fMipBias`, `dlss::MipBias`).** NVIDIA's guide (DLSS Programming Guide 310.6.0, section 3.5) asks for log2(render width / output width) - 1 + epsilon, added to the engine's own bias. Until this change NGVR used log2 alone and skipped DLAA, so DLAA sampled textures at the game's bias, a level blurrier than NVIDIA asks, and Performance at -1 instead of -2. Now 0 means NVIDIA's value, -1 at DLAA. Unit tested only: not yet measured in the game. To check it at the consumer, dump a textured wall at DLAA with `bMipBias` 1 and 0 and compare the fine detail. If textures flicker or show moiré in the headset, NVIDIA says to back it off toward log2 alone, which at DLAA is `bMipBias=0`.

Each eye keeps its own previous frame (`1a95379`), or the motion vectors hold the distance between the eyes. `cameraPinholeOffset` stays at 0,0, as in CSAH-VR.

**What it costs.** Boston Common, 2144x2337, fake headset, still head, with the HUD, z-prepass and sun shadow fixes in. Runs vary about 3%. There's no compositor or encoder in these figures.

| Config | Frame ms | GPU span ms | DLSS per eye ms | Right eye GPU, world + image + DLSS, ms |
|---|---|---|---|---|
| Off | 10.3 | 8.7 | | 3.3 + 0.32 = 3.6 |
| DLAA, K | 11.5 | 11.2 | 1.80 | 3.19 + 0.33 + 1.80 = 5.3 |
| Quality, K | 11.3 | 10.4 | 1.74 | 2.0 + 0.22 + 1.74 = 3.9 |
| Performance, M (its default) | 10.9 | 10.4 | 2.37 | 1.42 + 0.18 + 2.37 = 4.0 |
| Performance, F | 10.9 | 8.8 | 0.82 | 2.3 + 0.21 + 0.82 = 3.3 |

Before the fixes, J cost the same as K, and E the same as F. Balanced, K took 12.33 ms with its extra main-thread time landing as a stall in a right-eye stage that moved between stages, so it reads as queue backpressure. Not understood further, and not re-run.

So at this eye size on this GPU, K and M buy anti-aliasing, not headroom. F costs about nothing at Performance, and NVIDIA calls it deprecated. DLSS adds 0.6 to 1.2 ms to the frame on the main thread. The stretches in `bTraceGpu` include GPU idle between command buffers, so they're upper bounds and don't add up across configs: F's right eye world stretch is longer than M's at the same render size. The DLSS ones are tight.

**The picture in motion.** Sanctuary, 1600x1600, yaw sweep at 60 degrees a second, fine detail median: off 733, DLAA 314, Performance M 192, Performance M with the vectors flipped 92 (clearly smeared, the control), Performance F 98 (soft, without that smear). A bare hand swept the same way read off 746, DLAA 347, Performance 283.

The 10mm drawn in the hand and swept at 45 degrees a second, three consecutive flips each, cropped at full size: off, DLAA and Performance M show a clean gun, and Performance M with the vectors flipped (`fMotionScaleX=-1 fMotionScaleY=-1`, the control) shows an obvious double image of it. The gun has to be drawn for this test, and equipping it doesn't draw it: a trigger press does (`12:R8 12.1:R0`), and an earlier run with neither showed only a bare hand. Particles and muzzle flash aren't tested. They have no motion vectors of their own, so that's the next place to look for ghosting.

**Other UI at Performance, against DLAA, by eye.** The pause menu and the Pip-Boy on the panel look the same. The main menu has no black bars (0.4% of the window pure black).

**The right eye's z-prepass (`bClearZPrepass`).** The game queues its z-prepass lists once a frame and clears them once a frame, so the second eye drew the first eye's lists again on top of its own. `FUN_14181f780` (2276968) between the eyes clears them. Right eye draws 7,176 to 5,265, against 5,278 in the left. Right eye main thread 4.80 to 4.03 ms, GPU 4.22 to 3.46 ms, frame 12.04 to 11.30 ms. Picture whole.

**The table mixes model and render fraction.** One model across the fractions, and what that does and doesn't show, is in `docs/DLSS-AND-Z3D.md` under "Render fraction on its own". The main thread is the limit in these runs, so they don't say what the fraction buys when the GPU is the limit. DLSS hasn't been run at 2624x2860.

**GPU-bound at the 1.2 eye, 2026-11-06.** Fake headset, 3149x3432 per eye (fRenderScale 1.2 on the Quest 2), DLSS Quality K, `fSharpen=1`, Sanctuary, `bTraceGpu` with the copy marks (`6dc5b97`). The frame is 15.7 ms of GPU against 13.9 at 72 Hz. Per eye: world 3.65 / 3.34, image 0.35, DLSS 3.64, NGVR's copy with sharpening and HUD 0.36. DLSS is 46% of the frame, and its cost follows the output size: 1.74 ms an eye at 2144x2337, 3.64 at 3149x3432. Inside the world stage, left eye: the G-buffer pass (p.6cd0b, about 1,000 draws) 1.35, lights 0.91 (0.57 on the right, which reuses the sun's maps), forward 0.55, composite 0.34.

One change a run, same build, runs `tg0base` to `tg6base`; the two baselines read 15.73 and 15.98, so differences under about 0.3 ms are noise. The picture changed in each run, against 1.6 between the baselines.

| Change | GPU frame ms | Where |
|---|---|---|
| None, twice | 15.73, 15.98 | |
| `fSharpen=0` | 15.35 | copy 0.36 to 0.15 an eye |
| `bAmbientOcclusion=0` | 15.21 | world 0.30 less an eye |
| `uiShadowFilter` and `uiOrthoShadowFilter` 1, through `sGameSettings` | 15.77 | no stage moved |
| `bScreenSpaceSubsurfaceScattering:LightingShader=0` | 15.93 | none |
| `iShadowMapResolution:Display=1024` | 15.88 | none |

The settings that didn't move may only take effect at the renderer's start, which `sGameSettings` comes after; that's untested. The DLSS depth fix (`e5e46cf`) was in for all of these and didn't change DLSS's cost.

**What DLSS does at these sizes, and the stream's cap, 2026-11-06.** ALVR streams 2144x2337 an eye (`transcoding_view_resolution` Absolute 2144, read from `~/.config/alvr/session.json` on 2026-11-06, unchanged). Anything NGVR submits bigger is shrunk to that before it's encoded, so past the stream's size a higher `fRenderScale` buys smoother edges, not detail.

| Setup | Game renders | DLSS outputs | DLSS an eye, SteamVR closed |
|---|---|---|---|
| Quality at the 1.2 eye, 3149x3432 | 2099x2288 | 3149x3432 | 3.64 ms, measured |
| DLAA at `fRenderScale=0.817` | 2144x2337 | 2144x2337 | about 1.74, measured in Quality at that output |
| DLAA at `fRenderScale=1.25`, the user's setting until 2026-11-06 | about 3280x3575 | the same | not measured |

So at Quality at the 1.2 eye the game renders a little under the stream's size. DLSS upscales by 1.5, and ALVR throws the upscale away. What survives is DLSS's anti-aliasing: NGVR turns the game's TAA off, so without DLSS there's none beyond that shrink. DLAA at the stream's size shades 4% more pixels and puts nothing through the shrink.

Inferred, not measured, on the fake headset with SteamVR closed:
- DLAA at 0.817: about 12 ms. That's the 1.2 eye's world and image-space times 1.04, DLSS at 1.74 an eye, and NGVR's copy scaled to the smaller output.
- The same with borrowing: about 10.5 ms.
- On the headset, add about 1 ms for SteamVR's compositor and ALVR's encoder, judging by the user's 17 ms at Quality K.

The user moved to DLAA at 0.817 with borrowing on, to revisit later. To settle it: a run at DLAA and 0.817 with SteamVR closed, with `bBorrowAlternate`, and the user's look in the headset. More detail in the headset would need a bigger stream, which is the user's ALVR setting. Every way of linking a Quest to a PC sends compressed video (Quest Link and Air Link too, from general knowledge, untested here), so a cable link would raise the bitrate but not remove the encoding.

**SteamVR left running skews fake-headset runs.** With SteamVR, its compositor and ALVR still up after a headset session, the same DLSS Quality K run at 3149x3432 read 19.68 ms against 15.73 to 15.98 without them, and DLSS itself 4.6 ms an eye against 3.64. The compositor and encoder take GPU time between NGVR's timestamps. Close them before measuring, and compare only runs made under the same conditions.

**Drawing only part of the second eye, measured 2026-11-06 (`[Debug] fMaskRightEye`).** The idea is Oculus's stereo shading reprojection: borrow the left eye's colour wherever the right eye sees the same surface, and shade only the rest. The test puts the near plane over the inner 90% of the right eye's depth right after the game clears it, by a CopyResource from a texture made once, so no pipeline state is touched. Odd GPU timer windows are masked, so both states share the same conditions: run `maskA`, 3149x3432, DLSS Quality K, SteamVR still running, which inflates every figure by about a quarter. Mean of four windows each, right eye, ms:

| Stage | Unmasked | Masked 90% |
|---|---|---|
| p.6cd0a | 0.23 | 0.01 |
| p.6cd0b, the G-buffer | 1.74 | 0.59 |
| forward | 0.59 | 0.19 |
| s4de0 | 0.13 | 0.08 |
| s4130 | 0.32 | 0.30 |
| lights | 0.59 | 1.22 |
| composite | 0.59 | 0.72 |
| setup, which holds the mask's copy | 0 | 0.33 |
| world, whole | 4.25 | 3.46 |
| image | 0.61 | 0.33 |

- The model draws skip cleanly: about 1.8 ms gone at 90%, about 1.45 without SteamVR's share.
- Lights, composite and s4130 don't skip pixels by depth. Lights and composite got dearer, probably because every masked pixel reads as being at the near plane. A real version would keep the right eye's true depth there, so they'd cost what they do now: to save them they'd need a stencil test, or a change to their shaders.
- The masked area showed the left eye's G-buffer, relit from the right eye: the G-buffer isn't cleared between the eyes.
- Unexplained: the left eye's world read 0.3 ms slower in masked windows, and the right eye's image stage 0.28 faster.
- The game clears the main depth once per eye with depth and stencil (flags 3), then the stencil alone (flags 2).

**The depth bounds test makes lighting and composite skip the mask (`[Debug] bMaskDepthBounds`, run `maskB`).** Windows go round off, the mask, and the mask with `SetDepthBoundsTest(TRUE, 1e-6, 1)` from the mask's copy to the right eye's own copy, over every depth target. Same conditions as `maskA`, SteamVR running. Means over 4, 5 and 4 windows, ms:

| | Off | Mask | Mask and bounds |
|---|---|---|---|
| Frame | 19.91 | 19.15 | 17.88 |
| Right world | 4.23 | 3.45 | 2.16 |
| Right image | 0.58 | 0.34 | 0.42 |
| G-buffer, p.6cd0b | 1.81 | 0.72 | 0.71 |
| lights | 0.58 | 1.03 | 0.46 |
| composite | 0.53 | 0.68 | 0.12 |
| forward | 0.63 | 0.20 | 0.26 |
| s4130 | 0.31 | 0.43 | 0.26 |
| setup, the test's copy | | 0.28 | 0.25 |

The mask alone repeats `maskA`. With the bounds, lights and composite skip the masked pixels: the dump, in a bounds window, shows the left eye's finished colour still there in the masked 90%, untouched, beside the real right eye in the strip. What the right eye still costs at 90%: about 0.7 of G-buffer that's the thousand draws' vertex work, about 0.45 of lights that's the local lights' shadow maps (other depth targets, drawn per eye; only the sun's are shared), and s4130's dispatches. The frame falls 2.0 ms here, about 1.8 without SteamVR's share and the test's own copy, inferred. A real version adds finding the borrowed pixels and shifting the left eye's colour into place.

**A self-built DXVK, for foveation (VRS).** Proton Experimental's DXVK is upstream v3.1.1-97-ga78a467c, commit a78a467cadb22bee928904290cf8e7921b121851. Built outside this repo, in `~/dxvk-ngvr`, with MinGW (Fedora's `mingw64-gcc-c++`, GCC 16.2.1), meson 1.11.2 and glslang, 64-bit only:

    git clone https://github.com/doitsujin/dxvk.git src && cd src && git checkout a78a467cadb22bee928904290cf8e7921b121851 && git submodule update --init --recursive
    meson setup --cross-file src/build-win64.txt --buildtype release build.w64 src && ninja -C build.w64

98 s from clean. `README.md` has a line added so `git describe --dirty=+` ends in `+`, which DXVK's own log then shows, proving which build loaded. Proton marks d3d11 and dxgi native, so `d3d11.dll` and `dxgi.dll` beside `Fallout4.exe` load before Proton's. They affect every launch while there, so a test run puts them in and takes them out.

Spike, with the user's go-ahead, runs `spikeOwn` and `spikeProton`: fake headset, 3149x3432, DLSS Quality K, SteamVR running in both, `PROTON_LOG=1 WINEDEBUG=+loaddll DXVK_LOG_LEVEL=info`. It passed all five checks:
- loaddll: `Z:\...\Fallout 4\dxgi.dll` and `d3d11.dll` in the first run, `C:\windows\system32\` in the second
- DXVK's log: `v3.1.1-97-ga78a467c+`, and Proton's `v3.1.1-97-ga78a467cadb22be`
- DLSS ran, 4.63 ms an eye in both
- the frame, 19.77 against 19.86 ms
- the left eye's picture: 2.47 apart against 1.6 between two baselines; the difference is grass in the wind and a quest popup in one picture only.

Not tested: the headset, where SteamVR's texture sharing goes through DXVK. That needs the user.

**Which passes a mask could skip (`[Debug] bTracePasses`, run `passA`).** One frame of the right eye, DLSS Quality:

| Stretch | Draws | With a depth-stencil view | Dispatches |
|---|---|---|---|
| Model stages (p.*) | 1,113 | all, the main depth | 0 |
| s4de0 | 5 | 5 | 1 |
| s4130 | 0 | 0 | 5 |
| lights | 18 | 18, 7 the main depth | 0 |
| composite | 20 | 20, read-only | 0 |
| forward | 121 | 121, 69 read-only | 0 |
| image-space | 34 | 17 | 0 |

Lighting is draws, not compute. But no stencil bit is free for a mask: the G-buffer writes 0, 1 and 129 with write mask ff, lights read 0x80 and use 0x7f as scratch (always, with keep, zero and invert), and composite and forward use bit 1. A depth bounds test needs no stencil: DXVK's `ID3D11VkExtContext::SetDepthBoundsTest` (stock, Proton's build too) turns `VK_DYNAMIC_STATE_DEPTH_BOUNDS_TEST_ENABLE` on whenever the bounds aren't 0 to 1, for every pipeline with a depth attachment, whether the draw tests depth or not.

**Borrowing the right eye's pixels from the left (`[Stereo] bBorrowRightEye`, `Borrow.cpp`, `BorrowLogic.h`, off by default).** The right eye takes from the left eye every pixel the left eye saw and draws for itself only the rest. Proton only: it needs DXVK's depth bounds test. Without that, the G-buffer still skips borrowed pixels but the lights don't; NVAPI's depth bounds on Windows isn't done. How it runs:

1. Right after the left eye's world, `KeepLeft` copies the main depth, slot 4 (the lit colour after forward, `iBorrowColourTarget`) and slot 29 (motion vectors, `[DLSS] iMotionTarget`), and the camera cache entry: view-projection at +0x110, projection at +0x90, position at +0x210.
2. At the right eye's first main-depth clear, `MaskRight` runs. The renderer's camera is already the right eye's there, 4.42 units from the left.
   - A compute pass moves each left pixel through one matrix (`EyeToEye`: undo the left's view-projection, move by the eyes' difference, apply the right's) and keeps the least depth landing on each right pixel with an atomic min.
   - Left pixels under `fBorrowFirstPersonDepth` aren't moved. Their columns are kept per row instead.
   - A second pass widens those columns by the shift of anything from `fBorrowFirstPersonNear` to infinity, plus `iBorrowMargin`. The right eye never borrows inside that zone, so it always draws its own hands.
   - A full-screen pass writes depth 0 into the game's main depth where a pixel is borrowed, and the borrowed depth into NGVR's own R32 target. It also borrows gaps up to `iBorrowCrackWidth` wide whose two sides are within `fBorrowCrackTolerance` in distance.
   - The depth bounds test then goes on.
3. After the right eye's world, the depth bounds test goes off and `FinishRight` composes. For each borrowed pixel it goes back into the left eye at the borrowed depth, takes the colour there (bilinear) and the motion vector (nearest), and writes both with the borrowed depth (`SV_Depth`, test always). Image-space and DLSS then see a whole eye.

Measured on the fake headset at Sanctuary, a 3149x3432 eye:
- 86.4% of the right eye is borrowed at DLSS Quality, 40.6% of that sky (`borrowA`). The zone runs from the left eye's first person's leftmost column -780 to its rightmost -130, ±16 rows. The right eye's hand lies wholly inside it, with margin.
- DLSS's right-eye depth reads non-zero at 100% of pixels (`borrowE`).

GPU at DLSS Quality, borrowing in odd windows (`bBorrowAlternate`, run `borrowD`, SteamVR running, 2 windows each), ms:

| | Off | Borrowing |
|---|---|---|
| Frame | 20.05 | 18.30 |
| Right world | 4.05 | 2.40 |
| mask: the splat, the zone and the mask | | 0.27 |
| compose | | 0.11 |
| G-buffer, p.6cd0b | 1.71 | 0.90 |
| lights | 0.56 | 0.26 |
| composite | 0.55 | 0.15 |
| forward | 0.61 | 0.17 |
| s4130 | 0.39 | 0.34 |

At the user's own settings, DLAA at the same eye, so a 3149x3432 render with `fSharpen=1` (run `userA`, one window each, so rough): frame 29.36 to 26.59 ms, right world 8.12 to 4.97. The mask is 0.59 and the compose 0.26 at that size.

**Picture, DLSS off.** Runs `borrowB` (on) and `borrowC` (off). Wind in the grass and trees and moving shadows make two runs differ by 5.97 on the left eye alone, so only still pixels are scored. Still means the left eye's own difference between the runs stays under 3 over ±120 columns and ±8 rows (`tools/borrowdiff.py`). These runs' mask was saved 800 pixels wide and scaled back up, so its edges are approximate; `testrun.sh` now keeps it full size.

| Still pixels of the right eye | Share of the eye | Mean of 255 | Over 8 | Over 16 |
|---|---|---|---|---|
| Borrowed, not sky | 7.5% | 2.13 | 1.74% | 0.57% |
| Drawn | 5.2% | 0.67 | 1.89% | 0.01% |
| The left eye, the same pixels | | 0.19 | 0% | 0% |

- The error is a one-pixel softness where small objects meet what's behind them (pebbles, fence posts) and finer road texture, from the bilinear resample.
- **No halo where drawn meets borrowed**, despite depth 0 in borrowed pixels during s4130's dispatches. Across the zone's top edge, the signed difference by row is flat, -0.5 to -1.2 on both sides.
- In a head-yaw sweep, ±30° at 60°/s (`tools/t/headsweep.py yaw`, runs `borrowF` and `borrowG`), DLSS Quality's right eye shows no trails or ghosting on the tree or the houses.

**The borrowed pixels' motion vectors (`[Stereo] bBorrowMotionFix`, on).** The user, 2026-11-07, on F10s taken while moving: "when moving fast, something feels wrong to me. I can't tell if it's the borrowing, or maybe if it's the video artifacting". The right eye's near road showed streaks the left eye didn't, in the window's picture too, which is before the encoder. The compose copied the left eye's vector, which is right for a turn (both eyes turn alike) and wrong for a near point when the head moves: the eyes see it move by different amounts. Now each borrowed pixel gets the left eye's vector less the share the left eye's own camera move gave that point, plus the right eye's share. Each eye's this-frame and last-frame view-projection and position are in the camera entry (+0x150 with +0x21c, +0x190 with +0x228; `HookedShiftCameras` keeps them per eye). What the point did itself, such as an NPC walking, stays as the left eye saw it.

`tools/mvcheck.py` measures it from a `bDumpDepth` dump, which now also writes each eye's motion vectors (`eyeN-motion.raw`) and those matrices. Fake headset, Sanctuary, DLAA at 1307x1307, about 145 fps, running forward with the head 35° down, the first person left out. Pixels in px:

| Run | What | All | Under 2 m | 2 to 5 m | 5 to 20 m |
|---|---|---|---|---|---|
| `mvA`, borrowing off | the left eye's copy against the right eye's own | 0.221 | 0.561 | 0.141 | 0.018 |
| `mvA`, borrowing off | corrected against the right eye's own | 0.021 | 0.064 | 0.004 | 0.001 |
| `mvB`, borrowing, fix on | borrowed pixels against the corrected sum | 0.001 | 0.006 | 0.002 | 0.000 |
| `mvC`, borrowing, fix off | borrowed pixels against the left eye's copy | 0.000 | 0.000 | 0.000 | 0.000 |

So the shader does what the sum does, and the sum is about ten times nearer the game's own right-eye vectors. At the user's 2144-wide eye and 72 fps the copy's error near the feet scales to about 1 px a frame running, more sprinting (inferred). The camera-only prediction is itself 0.56 px off the game's own vectors under 2 m, the same in both eyes, so it cancels in the difference; not chased. Not known: whether it's what the user felt. DLAA can also ghost in both eyes, and the right eye stays about 10% softer from the bilinear resample.

Open: the drawn still pixels' 1.89% over 8, against the left eye's 0%. Likely the coarse mask calling edge pixels drawn, not explained. The next pair of runs, with the mask full size, settles it.

Not done or not measured:
- the headset
- a gun raised
- an interior
- water or glass in the borrowed area: forward in borrowed pixels is the left eye's, placed at the opaque depth behind it
- the stencil in borrowed pixels, which is 0 where the left's might be 1 or 129: image-space's 9 stencil draws could differ there, and the diff didn't show it
- an interior: at the Vault 81 entry the right eye is broken without borrowing (below), so there's nothing true to compare with

**The right eye is nearly black at the Vault 81 entry, borrowing or not. Found 2026-11-06; cause found and fixed 2026-11-08, see "The right eye's lights (`[Stereo] bRightEyeLights`)" below.** Fake headset, 3149x3432, DLSS off, `coc Vault81Entry`. Without borrowing the right eye is missing the big light on the cave's ceiling and walls; fog and the small lamps are there. Means of 255:

| Run | Frame dumped | Left eye | Right eye |
|---|---|---|---|
| `vaultC`, borrowing off | 600 | 44.5 | 4.6 |
| `vaultE`, borrowing off | 1800 | 44.6 | 4.7 |
| `vaultF`, borrowing off, `bSunShadowsOnce=0` | 600 | 44.4 | 4.5 |
| `vaultD`, borrowing on | 1800 | 35.1 | 30.9 |

So it isn't the eye adaptation settling, and it isn't the sun's shadows shared.

**Likely what the user saw as "a weird shadow under my hands" (F10s 2026-11-07 12:30; inferred, not measured; the cause is below).** With borrowing on, the right eye draws only the zone round its first person, and in shade its own lighting there was about 30% darker than the left eye's borrowed lighting round it: a cabinet face read 55 to 57 inside the zone against 75 to 85 outside and in the left eye, with the zone's top edge a straight line. So the borrow would show a right-eye lighting fault as a patch that moves with the hands. The user's spot was a shaded garage outdoors at about 30% darker; Vault 81 is an interior at about 75%, so one cause for both is plausible, not shown. Bisect at the Vault 81 entry, borrowing off, the current build at `fRenderScale=0.817`, each eye's mean of 255 from the dumped eye (runs `vb0` to `vb6`): the defaults 110.2 and 27.8; `bAmbientOcclusion=0` 112.6 and 28.4; `bCullPerEye=0` 110.1 and 27.7; `bLockImagespace=0` 109.8 and 27.7; `bPerEyeTemporal=0` 109.7 and 27.7; `bCullWholeView=0` 109.8 and 27.7; `bSkyOnEye=0` 109.8 and 27.7. None of them. A second round (`vc1` to `vc6`): `bBeginSecondEye=1` 110.2 and 27.8; `fEyeOffsetScale=0` 109.7 and 27.8; `iPrecull=1` 109.8 and 27.7; `bClearZPrepass=0` 109.8 and 27.7; `bFirstPersonPerEye=0` 109.8 and 27.7. None of them either. With `fEyeOffsetScale=0` both eyes stand in one place and the right is still dark, so it isn't where the right eye stands. The right eye lacks the big light on the cave's roof and walls; the small lamps and fog are there. With borrowing on, 86% of the right eye is the left eye's lighting. The pixels it draws for itself, such as the hand zone, are dark as before. The left eye is darker then too, which suggests the exposure is shared between the eyes and each eye's image-space moves it. Not known: when it started, whether other interiors do it, the headset. Sanctuary's eyes match: 72.2 and 69.7.

Ways to save more:
- The zone is wide because `fBorrowFirstPersonNear` is 0.1 m. The controllers' real distance would narrow it.

**The right eye's lights (`[Stereo] bRightEyeLights`, off in the repo, on in the user's INI since 2026-11-08).** The cause of the dark right eye at Vault 81. Each render, MainAccum (0x1421f2360) runs precull's pass (FUN_1421ae5d0, called at 0x1421f1184 in FUN_1421f1010), which ends in FUN_1421af1b0 (the tail jump at 0x1421aeaa4). That calls, for each light registered with precull at load (FUN_1421add90, callback FUN_14051d0b0), whether its form is among what precull found visible. The callback sets the light's byte +0x17c (unnamed in CommonLibF4's BSLight), and the light update right after (FUN_1421f0e90 at 0x1421f1189, then FUN_1421ba6f0 and the gate FUN_1421fd330) culls any light with it set: no tiled entry, no light draw. On the right eye's pass every light came out hidden, with the same 184 IDs in precull's visible list (0x143e5e678, count 0x143e5e688) as the left eye's. Why the second pass hides them isn't known. Precull's visibility depends on where the camera stands, and the eyes are 64 mm apart, so with the setting on the right eye's pass skips the callbacks and the left eye's visibility stands; the set the pass filled is cleared by the next left eye's pass.

How it was found, at the Vault 81 entry, fake headset, a 1300x1400 eye (`sPixelTrace` skipped square targets then, and the fake headset's eye is square; it watches the eye's size since 2026-11-10), `bTraceStages=1`, borrowing off (`shots/work/px.sh`, runs `px1` to `px11`; measured):

| What | Left eye | Right eye |
|---|---|---|
| A ceiling pixel after the composite, linear (`px2`, `px3`) | 0.078 0.096 0.080 | 0.0002 0.0002 0.0003 |
| Draws in the lights stage (`px3`) | 725 | 3 |
| Lights FUN_1421ba6f0 found visible, of 100 (`px4`) | 54 | 0 |
| The culler's planes as the light update runs (`px5`) | a view frustum | the same, within the eye offset |
| Each light's sphere against them (`px6`) | inside | inside |
| +0x17c on the first eight lights, after precull's pass (`px9`) | 00001111 | 11111111 |
| Precull's visible list as the pass starts (`px10`) | 184 | 184 |

Dead ends, kept so they aren't retried: the culler's planes (a first version of the setting kept and restored them: no change, they were right); `iPrecull=2` (`px8`), which answers QEnabled only at Render_PreUI's two call sites, so MainAccum still runs the pass; and the tiled lights' double buffer (0x143e710a0), which both eyes fill.

With the setting, means of 255 and the light log, measured:

| Run | Left eye | Right eye | Right eye's lights-stage draws | Lights visible, left and right |
|---|---|---|---|---|
| `px10`, Vault 81, off | 109.7 | 27.7 | 3 | 54, 0 |
| `px11`, Vault 81, on | 96.2 | 95.3 | 733 (left 733) | 54, 54 |
| `el1`, Sanctuary, off | 135.7 | 133.1 | 19 | 8, 2 |
| `el2`, Sanctuary, on | 135.9 | 133.1 | 25 | 8, 8 |

- The left eye falls from 109.7 to 96.2 at Vault 81 with the setting on: the exposure is shared between the eyes, and the dark right eye was pushing it up (inferred).
- The right eye's main thread is unchanged at Sanctuary: 1.54 ms off, 1.55 on.
- At Sanctuary's spawn the six restored lights light nothing in view: each eye differs between `el1` and `el2` by a mean of about 4 of 255, the wind's run-to-run noise, in both eyes alike.
- The user's F10 of 2026-11-08 12:09 (`shots/f10/shot-20261108-120941-quest.png`), borrowing on: a cabinet face in the right eye matches the left above a straight row (right over left 0.96 to 1.00) and is 0.86 to 0.88 below it, the right eye's own zone. That is this fault's signature; that the setting removes it there is inferred until the user looks.
- With `bTraceStages=1`, `LogLightLists` logs each eye's tiled counts, the shadow scene nodes' list sizes and visible counts, and the first six lights' cull inputs; `TraceLightFlag` logs the first eight lights' +0x17c and precull's visible count wherever they change, over two frames; and three stages inside MainAccum (`a.b9050`, `a.precull`, `a.lights`) are timed and traced.
- The mask's 0.27 ms has two clears of 19 MB and an atomic per left pixel.
- What's left of the right eye is the G-buffer's vertex work, the local lights' shadow maps and s4130.

**The sun's shadows once a frame (`bSunShadowsOnce`, on by default).** Each eye used to fit the cascades to itself (slot 14 of `BSShadowDirectionalLight`, 0x142250a00), cull for them (0x142250400) and draw them (slot 10, 0x142250340). Now the right eye uses the left eye's maps, which also gives both eyes the same shadow edges. The first attempt skipped all three and left the right eye with no sun shadow at all, while the frame time looked great. Two things have to survive:

- Each cascade's draw (0x14224f510, shared with the other shadow lights) also works out the matrix the light pass reads, so slot 10 still runs. With no cull there's nothing in it to draw, and a hook on its depth bind (0x14224f5e2) stops it clearing the map.
- The other shadow lights write into the sun's map after the sun's light pass: target 6, slice 0, with a clear, 11 draws at Sanctuary. So a slice is copied the first time another light is about to write over it in the left eye, and put back before the right eye's sun pass. It's a 2048x2048 16-bit slice, and no copy happens if no other light draws.

Skipping the draw calls while keeping the cull crashes the game, so don't go that way. Only the sun is shared. The other shadow lights still draw per eye.

Not proved: the cascades are fitted while the camera holds the left eye's own projection, not `WholeView`, and the right eye sees further to the right. That could leave a strip of missing shadow at the right edge of the right eye, on distant ground. In the outer eighth of the right eye's lower half, the difference between per eye and once is no bigger than a repeat of the control: Sanctuary day 3.11 and 4.13 against 4.46, Sanctuary night 1.31 against 1.31, Goodneighbor 0.28 against 0.56. A thin distant strip wouldn't move those means, and the scenes weren't chosen for it, so it wants a look in the headset. If it shows, fit with `WholeView`'s tangents for that one call.

**Shadows lost near the view's edge, user report 2026-11-06.** Two F10 shots 2 s apart on the headset: tyres on the kerb at Sanctuary with sun shadows, then without, in both eyes, the tyres lower left in the second. Not reproduced on the fake headset. `[Debug] bTraceCull` shows the fit (slot 14) handed the world camera with the left eye's own frustum, 1.111 up and -1.192 down, so it isn't fitted to the game's narrow view. At the tyres (`player.setpos` to -79487 90226, heading 48.6, pitch 0 to -50) no near object had a visible shadow with the defaults, `bSunShadowsOnce=0` or `bCullWholeView=0` (`shots/dumps/tyreC` to `tyreF`), so that scene can't show a loss. `bCullWholeView=0` there drops one of the two stacked tyres at the left edge. The game holds the sun's shadow direction until it moves `fSunUpdateThreshold` (0.5 degrees) and then changes over `fSunShadowUpdateTime` (1 s), about every 6 s at the 20x clock. A still view at the spawn, a frame every 0.5 s for 22 s, showed no dip in brightness with the default or with 0 (`blinkA`, `blinkB`). That metric would miss a jump in the shadows' direction, so it only says no fade was seen. Control `tyreG`: the same spot at game hour 11.02 (`show gamehour`), the user's own, with the tyres turned to mid-view and then to the edge. No tyre shadow on the near side anywhere: the player's own shadow falls ahead and to the left, so the sun is behind and the tyres' shadows fall behind them. In the user's first shot they fall toward the camera and to the right, so their light came from somewhere this test doesn't have. Next: a headset session at the tyres with `bSunShadowsOnce=0`, then with the head held still, to tell a view-dependent loss from a timed one.

Right eye diffed against a repeat run of the control, still head, game time frozen, stills at 16 s, 1600x1600. Run-to-run noise from wind is the same size as the difference:

| Scene | Frame ms, per eye then once | Right eye's lights stage, ms and draws | Right eye mean diff, repeat of per eye | Right eye mean diff, per eye against once |
|---|---|---|---|---|
| Sanctuary, day | 7.65, 6.87 | 0.81/1346, 0.03/19 | 2.50 | 2.43 and 2.70 |
| Sanctuary, night | 8.5, 7.35 | 1.18/2050, 0.04/19 | 1.04 | 1.06 |
| Goodneighbor, night | 8.5 to 8.8, 7.0 | 1.54/2163, 0.05/29 | 0.20 | 0.22 |
| Vault 81 entry, interior | 3.83, 3.83 | 0.01/3, 0.01/3 | 0.40 | 0.79, fog with no shadow change in the pass |

A dark shadow on the road by the bush in Sanctuary is the patch to look at: in `sc1` and `sm6` it's gone from the right eye alone. Mean of that patch: per eye 80.9, the broken version 94, this version 80.4. Boston Common at 2144x2337: frame 11.1 to 10.5 ms, right eye 3.92 to 3.40 ms and 5,204 to 4,111 draws, GPU span 9.0 to 8.9 ms. Most of the gain is main thread, and the shadow draws were cheap on the GPU.

**Turning the z-prepass off isn't a saving on its own.** `ToggleZPrepass` took the frame from 11.56 to 9.52 ms and buildings, a lamp post and the Ferry building vanished, because the G-buffer doesn't write depth. Check the picture before believing a faster number. `[Stereo] bZPrePass=0` now makes it safe: see "No z-prepass".

**The UI at modes below eye size.** The UI's width follows the eye's output while the world's targets shrink. A colour target larger than its depth target can't be bound, so the HUD fell through to the back buffer with black boxes. So, when `RenderFraction` is below 1:

- `MakeUiDepth` gives the UI a depth target at the eye's size, with views matching the world's. `UseWorldDepth` swaps the contents of the main depth slot. The world's goes in at the start of `Render_PreUI`, the UI's goes in at the end of the last `DrawWorld::Imagespace`.
- `WrapInterfacePointer` wraps the two function pointers `DrawWorld::Imagespace` calls for the interface's 3D pieces (IDs 2712900 and 2712901), since the HUD's widgets draw from inside the second one, in each eye's image-space pass. The game stores both every frame, so they're wrapped at each world render.
- `sUiEyeSizeTargets=62` keeps the copy the HUD's glow is made from at the eye's size.

| Bright HUD pixels, same scene | Left | Right | Slot 18 | Slot 17 | Back buffer |
|---|---|---|---|---|---|
| DLAA | 1137 | 1085 | 3062 | 4862 | 4186 |
| Performance | 1122 | 1075 | 3471 | 4856 | 4169 |
| Performance, 62 at render size | 1028 | 966 | 2962 | 4859 | 3718 |

**Debug settings.** `bTraceStages` (main thread per stage of the world, per eye), `bTraceGpu` (GPU stretches), `bTraceMotion` (motion vectors against the matrices), `bTraceUiBinds` (each render target bind from `iDumpFrame`'s last image-space pass to the next frame's), `bTraceTaa` (needs `bDisableTAA=0` and DLSS off). NGX's updater thread logs an attempted over-the-air update, reported as unavailable.

## State at the end of session 2 and what's open

Installed in the game: F4SE 0.7.9, the Address Library, `NGVR.dll` + `NGVR.ini` (repo defaults), `openvr_api.dll`.
`Fallout4Prefs.ini` and `Fallout4Custom.ini` are at their originals.

To look in the headset: SteamVR and ALVR streaming, `tools/launch_fo4.sh`, load or start a game. Expect the world in stereo,
your hands on the controllers with the gun in the right when drawn, HP and the compass by the left hand, AP, ammo and prompts by the right, the rest of
the HUD on an overlay, menus and videos on a panel, your body under you. `shots/vr/hands1/quest2-small.png` is that through the headset's own display, with the controllers faked.

Open, in the order to take them:
- Borrowing (`bBorrowRightEye`) is on in the user's installed INI with DLAA at `fRenderScale=0.817`, for the user's look in the headset. The repo default stays 0 until then. Revisit the render size and the stream later: see "What DLSS does at these sizes".
- The right eye lost the scene's lights to precull's second pass (dark at Vault 81, darker in the hand zone in shade): `[Stereo] bRightEyeLights` keeps the left eye's, on in the user's INI 2026-11-08 for their look in the headset; the repo default stays 0 until then. See "The right eye's lights".
0. DLSS and the render work since session 2's first sight: the user's judgement in the headset (DLAA, Quality, presets, the new shadows, including distant shadows at the right edge of the right eye), the frame rate on the real headset with the culling, z-prepass and shadow fixes in, and the licence decision on NVIDIA's DLLs (`PLAN.md`). Next levers on the main thread are in `PLAN.md` 4.2 Phase B. The hidden area mesh and the radial density mask are parked with their numbers ("Hidden area mesh: parked", "Radial density mask: parked"); variable-rate shading through NVAPI isn't in DXVK-NVAPI, so it waits for a Windows tester.
1. The user's check: comfort, scale (`fWorldScale`), IPD, and whether the TAA-off aliasing is tolerable.
2. Phase 3, done: controllers into the game's input as a gamepad, stick locomotion, snap turn, camera height and position from the
   headset, recentre, heading from the head, the HUD on each eye, flat frames and menus on a panel in the room, the laser with mouse
   mode, the Pip-Boy projected and on the wrist, conversations in first person. Left over: entering workshop mode from VR (the
   workbench in a real save, or a control the user picks; see `docs/BASE-BUILDING.md`); no walk through a real load door (`player.moveto` loads work); walking
   across the room doesn't move the capsule; the stick in Pip-Boy lists and a laser click on a dialogue line are not verified since
   the E0 fix. `bStereo=0` shows a black world with the UI (a debug mode; not caused by `bFreshLayers`).
3. Phase 4: the gun on the controller, arms to the hands, shots from the muzzle, the HUD on the hands are done and seen in the headset, but only with faked
   controllers. Also done, the same way: grips per weapon with adjust mode, recoil on the gun, activating what the hand points at. The laser sight waits for phase 6's ray casts (NVVR's is off by default too). Left: the user's check of the grip angle, hand and wrist orientation, handedness,
   elbows, the HUD pieces' mounts, haptics, adjust mode's feel, the per-eye first-person frustum. Floating quest markers sit over their targets but at the overlay's depth (`bMarkersOnOverlay`).
4. Phase 5, done with faked controllers: body, feet, lean, head, fingers, power armor, seated, every setting in `[Body]` and `[Hands]`. FRIK's arm solve is in (`bFrikArms`), and the off hand on the gun where the game's animation holds it (`bTwoHandAnimationGrip`), both on in the user's INI for a look. FRIK's hand damping too (`bHandDamping`), and its posture (`[Body] bFrikPosture`), all on in the user's INI for a look. Not taken from FRIK yet: the body turning towards the hands (`getNeckYaw`). Left:
   stairs and slopes (foot height waits for phase 6's rays), the user's check of the menu's Calibrate page, which sets the body up in the game (done with the fake headset; see "NGVR's menu"), hiding the third-person
   hands' gloves in a selfie, capacitive thumb and finger touch on real controllers, power armor frames with parts missing, furniture, a head that looks like a cone in a selfie
   (brown taper with a dark band, no face, with `bHeadFollowsGaze` on or off; only seen in a selfie or with `bHideHead=0`, and normal in the game's own third person, so `bHeadFollowsGaze` isn't proven by a picture).
5. Phase 6, under way. Done with faked controllers: rays, feet on the ground, two hands on a gun, hand and weapon bodies in Havok, a gun that stops at walls, melee that lands where it touches. Grab and pull done the same way (see "Grabbing"). Next: a home for VATS, if the left grip staying VATS away from anything loose doesn't do. The laser sight is waiting for a way to draw it. Then manual reloads (7); OpenXR, single-pass stereo, settings menu, left-handed mode, release (8).
7. Phase 7, manual reloads, done with faked controllers on all nine box-magazine guns (see "Manual reloads"). For the headset: the shoulder zone, the 20 cm reach to the slide, the magazine's angle in the hand, the sounds, and whether the left grip ever goes to the reload when meant for the barrel.
   To check in a run, raised by the magpose session from the NIFs on 2026-11-08: in `Meshes\Weapons\HandMade\Recievers\PipeRifleSA_1.nif`, `WeaponMagazine` and `WeaponExtra3` are siblings under `WEAPON`. `WeaponMagazine` holds only the empty `WeaponMagazineChild1` to `5`, and `P-Mag`, where the magazine mod hangs, is on `WeaponExtra3`. The Flamer is the same but is in `sSkipWeapons`. The Gauss Rifle is fine: its magazine is built into `GaussRifle_1.nif` under `WeaponMagazine`, and its `P-Mag` mods are capacitors on the receiver. `Reload.cpp` uses `P-Mag` only for the completeness check, which finds the three nodes anywhere under the gun and doesn't test that `P-Mag` is under `WeaponMagazine`. It then moves, sizes and measures `WeaponMagazine` alone, so on a Pipe that would move nothing visible, and its length falls back to 8 units. Every tree dump so far is the 10mm or the Combat Shotgun, where it is under it. Run `pp1` confirmed it. Step 2 below moves `P-Mag` instead.
   The rest of the reload, from the magpose session's survey of every player gun in the load order on 2026-11-08 (base, DLC, Creation Club, UFO4P; `shots/work/magpose/reload-survey.txt`). It's read from the NIFs, put together by connect points from each gun's first object template, not from a running tree: each item needs a run. Done without one: `sWeapons` and `sSkipWeapons` take plugin|id beside hex (`Listed` in `ReloadLogic.h`, tested, with the off side failing at the Heavy Incinerator), and the Heavy Incinerator, `ccbgsfo4116-heavyflamer.esl|000809`, is skipped as the Flamer's kind. `KeyOf` keys a light plugin's form by its 12-bit id, so ESL guns can be named. The plan, in order:
   1. Done 2026-11-08, faked controllers: the four guns that should already work, each the whole way. Capacity, eject to 1, fire to 0, a magazine over the shoulder, up the well, seated with the full magazine waiting, the slide drawn back, racked to capacity, fired. Gage's Handmade `|0496ea` is non-playable (record flag 0x4), like the companions' copies. `shots/work/mag.sh` with `GUN`, `AMMO` and the left hand's path from `shots/work/wellpath.py` (both gitignored), which reads a probe run's log: the well's place, its line and mouth (the `on the gun` line now gives both), the slide, and where the magazine is drawn at the shoulder. With `RA0,40` and the default grip the gun is level, so 70 units a metre maps the gun's axes onto the head's; a second held place came within 0.05 units of that on three guns. Runtime ids are for this load order (DLCCoast 03, DLCNukaWorld 06, the Grenade ESL light slot 7).

      | Gun | Runtime id | Capacity | Probe, run | Seated | Racked, fired | Still after |
      |---|---|---|---|---|---|---|
      | Radium Rifle `dlccoast.esm\|025fc4` | 03025FC4 | 20 | `dg1`, `dg2` | 1.8 cm, 0.0 off the line | 20, then 19 | the magazine in the well, 020/186 |
      | Handmade Rifle `dlcnukaworld.esm\|033b60` | 06033B60 | 30 | `dg3`, `dg4` | 0.7 cm | 30, then 29 | the curved magazine in the well, 030/175 |
      | Nail Gun `ccsbjfo4003-grenade.esl\|000204` | FE007204 | 34 | `dg5`, `dg8` | 1.2 cm | 34, then 31 (automatic) | 034/172; the magazine is in the grip, under the hand |
      | Chinese Grenade Launcher `ccsbjfo4003-grenade.esl\|000071` | FE007071 | 4 (`dg9`'s copy had 6: a different template) | `dg11`, `dg12` | 1.9 cm | 4, then 3 | the magazine under the receiver, 004/198 |

      The Nail Gun's well and slide are the 10mm's to the decimal, its line raked the same: it's built on the 10mm's receiver. The two rifles and the Nail Gun sit alike against the hand (the magazine at (-21.0 -28.0 12.0) on each at the shoulder). `dg6`, `dg7` and `dg10` never drew the gun (the trigger at 17 s missed, as before); a second press at 16.4 s in mag.sh's `START` drew it in `dg11` and `dg12`, and if the first draws, the second only fires a round before the eject. `dg9` died: the grenade fired at the road 3 m ahead killed the player, and the game went to the main menu. `EXTRA="player.modav health 100000"` keeps them alive; `tgm` would also stop the count. Not shown in a still: the Nail Gun's held magazine is its `StandardMag` (measured from 104 points under `WeaponMagazine`).
   2. Done 2026-11-08, faked controllers: the Pipe guns (`[Reload] bMagazineOnPlug`, commit 81263e8; repo off, on in the user's INI). `pp1`, the build before, confirmed the magpose session's finding above: `P-Mag` is on `WeaponExtra3`, `WeaponMagazine` has no shapes, and the reload moved nothing you could see. With the setting on, a gun whose `WeaponMagazine` has no shapes and doesn't hold `P-Mag`, while `P-Mag` has shapes, has `P-Mag` moved as its magazine (`HoldsShapes`). The Gauss (its magazine under `WeaponMagazine`) and the Harpoon Gun (no `WeaponMagazine`) don't qualify. `pp2` showed the magazine in the hand and the gun's side empty. The way a magazine runs out of the well is now each gun's own (`well::Gun::ownDown`, `Parts::ownDown`): -z as before for every other gun, and for `P-Mag` the face of its measured box farthest from its origin (`well::FarthestFace`, tested in WellTests on the boxes of the five guns so far). The straight magazines run along -x, in from the gun's left side; the drum along -z, from below. `WellLength` measures along that line, and the probe log's mouth is now the length the logic uses. The drum and large magazine were fitted by console: `EXTRA='player.cf "ObjectReference.AttachModToInventoryItem" 24F55 BB016'` (drum) or `1483C7` (large).

      | Pipe Gun `fallout4.esm\|024f55` | Capacity | Line, mouth | Probe, run | Seated | Racked, fired | Still after |
      |---|---|---|---|---|---|---|
      | Short magazine | 12 | (-1 0 0), 6.5 | `pp3`, `pp4` | 1.3 cm, turned 0 degrees | 12, then 11 | the magazine in the gun's left side, 012/194 |
      | Drum Magazine `0bb016` | 48 | (0 0 -1), 9.8 | `pp5`, `pp6` | 1.2 cm, turned 0 | 48, then 45 (automatic) | the drum under the gun, 048/153 |
      | Large Magazine `1483c7` | 24 | (-1 0 0), 11.9 | pp3's log with the mouth changed, `pp10` | 1.7 cm, turned 0 | 24, then 21 | the long magazine in the side, 024/176 |

      With the user's reload settings (`bPullOut`, `bLoseDropped`, `bQuietRounds`, `bHandOnBolt`, `bLearnByHand`), `pp11` on the short magazine: freed with 10 rounds (carried 203 to 193), taken 0.2 cm from where it sat, out of the well 11.2 units along the line, 0.1 off it, turned 0. The still at 24 s shows it end-on in the left hand, 20 cm from the gun's empty side. Stowed over the shoulder (193 to 203), a fresh one seated 0.4 cm from the well with the chambered round, count 13, fired to 12.

      In each run the magazine came in 0.0 to 0.1 units off the line. The eject slides it out the side and lets it fall 7.3 units out, past its 6.5 (`pp3`). `player.additem 24F55` gives a different template run to run: a pistol in `pp4` and `pp9`, an automatic rifle with a stock and a long barrel in `pp6` and `pp10`, a scoped one in `pp8`. **Open:** the stills of the stocked guns (`pp6`, `pp10`) show a skin-coloured shape like a forearm across the top of the grip, with something dark and rough reaching to it from the bottom right. `pp4`'s pistol has none. It has no Pip-Boy, so it isn't the left arm, which `pp8` and `pp11` show with one, and the left controller was parked 40 cm away. The measured parts on those guns include one 24 units behind the grip (y -24.2 to 0), where a stock held as a pistol would reach back to the camera. So it may be the stock, but that isn't shown. The control `pp9`, the drum with the setting off, rolled a pistol: it has no shape, the drum stays in the gun and the rack gives 0, but it doesn't separate the setting from the template. The run that would: a stock fitted by console, so the template is fixed, with the setting off and then on. Not run, inferred: `dlccoast.esm|054448` and the Paintball guns (`dlcworkshop02.esm|000d98` to `000d9a`) have the same receiver and short magazine (magpose's `pmag-facts.txt`). The Flamer and the Heavy Incinerator hang theirs the same way but are in `sSkipWeapons`. mag.sh's `QUIT` counts from the startup commands, its inputs and `DUMP` from the load about 9 s later (`pp7` quit before the gun was drawn).
   3. Done 2026-11-08: the Broadsider `fallout4.esm|0fd11b` is on `sSkipWeapons`, in the repo and the user's INI. It has no default magazine mod, so it kept the game's reload anyway; with the Multi Shot Canister `mod_Broadsider_Mag_Multi` (00167871) fitted it has all three nodes. `bdr5`, the canister fitted and no skip: "has its parts, capacity 3 ... by hand", the magazine measured (-12.0 -62.6 -17.2) to (12.0 21.9 19.5), 84 units long, and the eject left the frame with no barrels in the still. `bdr6`, skipped: "the game's reload", the barrels and canister in place, 003/207 after the game's reload. Fitting a mod with `player.cf "ObjectReference.AttachModToInventoryItem" FD11B 167871` opens the Examine menu on this gun, which pauses the game: right B doesn't close it, right A does (`PRE='12:R1 12.2:R0'` in `shots/work/gamereload.sh`), and the gun must be equipped again after it. The Pipe's mods didn't open it. 12 of the 13 firework Mortars in DLCWorkshop02 (the Broadsider's mesh, `ma_Broadsider` 0018897E) could take the canister too, but they're the workshop mortar's and only reach a player by console, so they aren't listed. `bdr1` to `bdr4` never drew the gun: the Examine menu was open.
   4. Done 2026-11-08: a sound in `sSounds` or `sGunSounds` can be plugin|id as well as hex, resolved through `TESDataHandler::LookupForm<BGSSoundDescriptorForm>` when the gun is found (`LookupSound`, Reload.cpp; a sound that isn't there WARNs and keeps the default). The `|` between guns in `sGunSounds` and the one in a plugin|id sound are told apart by `SoundsEnd` (ReloadLogic.h, tested): a `|` after a `.` in the same place belongs to that place, since a hex id has no `.` and a plugin's name has its extension. The old entries read as before. `SoundsFrom` takes the lookup as a function pointer, so ReloadTests passes a table. New entries, from the SNDR editor ids: the Radium Rifle `dlccoast.esm|025fc4` takes `DLC03WPNRifleGammaReload*` (05d430 out, 05d42f in, 05d42e open, 05d42d close), the Handmade Rifle `dlcnukaworld.esm|033b60` `DLC04WPNRifleHandmadeAssaultReload*` (030088 to 030085). `snd1`, the Radium Rifle: "sounds 305D430 305D42F 305D42E 305D42D", and "sound 305D430: playing" at the eject. The Handmade's entry isn't run, inferred: the same code with Nuka-World at 06. ccSBJFO4003-Grenade.esl has no reload sounds at all (its SNDRs are fire, equip and mine sounds), so the Nail Gun and the Chinese Grenade Launcher keep `sSounds`; the Nail Gun's receiver is the 10mm's, so the 10mm's sounds are likely the game's own, not checked. A sound in a light plugin, at an FE slot, isn't tested. Base-game guns with sounds of their own and no entry yet, for when they're by hand: Minigun C7D69 to C7D6C, Cryolator 176E0D to 176E0F, Plasma 11F861 to 11F863, Alien Blaster 109858 to 10985A, Gatling Laser EB493 to EB497, Tesla Rifle `dlcrobot.esm|004ea0` (in), `|004e9f` (open), `|004e9e` (close).
   5. Done for two guns 2026-11-08: `[Reload] sCellWeapons`, plugin|id:shape or plugin|id:shape:way (`CellOf`, `NameStarts`, ReloadLogic.h, tested). For a listed gun the render thread finds the first object under `WeaponMagazine` whose name starts with the shape, any case, and moves that as the magazine; the rest of `WeaponMagazine` stays. It's complete without `P-Mag`, and with no `WeaponBolt` the slide is the cell itself, never wanted. The way it runs out is the given axis, or the face of its measured box farthest from its origin, as `P-Mag`'s (`FarthestFace`). The rules have `Gun::cell`/`Frame::cell`: no chamber, so an eject takes every round, a seat sets the count to `Fill(capacity, magazine)` at once, nothing is locked back or waiting for a slide, and `SlideWanted` is false. Repo empty; the user's INI has the two proven. Faked controllers, `shots/work/mag.sh` with `wellpath.py`'s path from the probe:

      | Gun | Shape found | Runs out | Probe, run | Eject | Seated | Fired | Still |
      |---|---|---|---|---|---|---|---|
      | Laser `fallout4.esm\|09983b` | `LaserRifleMicrofusionCell:0`, box (-1.8 -1.8 0) to (1.8 1.8 5.7) | its +z, the gun's -y: out of the back of the receiver | `cl1`, `cl2` | 30 to 0 | 1.7 cm, count 30 | 29 | the cell back at the rear |
      | Plasma `fallout4.esm\|100ae9` | `PlasmaCellMagazineNew:0`, box (-1.7 -3.5 -2.0) to (1.7 4.1 4.3), no `WeaponBolt` | its +z: up out of the top | `celp1`, `celp2` | 30 to 0 | 0.3 cm, count 30 | 29 | the cell on top |

      Not run, from the survey: the Institute's laser `05a665` (`LaserRifleMicrofusionCell`, likely as the Laser), the Alien Blaster `0ff995` and `dlcnukaworld.esm|01a5be` (`AlienBlasterAmmo`), the Tesla Rifle `dlcrobot.esm|003e07` (`LightningGunMicrofusionCell`), the Minigun `01f669` (`Minigun_AmmoDrum`), the Cryolator `171b2b` (four shapes; which is the canister needs a look), the Gatling Laser `0e27bc` (`GatlingLaserFusionCore`, the arms and claws staying). The Gatling's fusion core counts charge, not rounds, so its count needs checking before it's listed. `pl1` is an older run of that name, not this.
   6. Done for one gun 2026-11-08: `[Reload] sAmmoModelWeapons`, plugin|id or plugin|id:gate (`AmmoModelOf`, ReloadLogic.h, tested; the gate defaults to `WeaponMagazine`), with `bSingleRounds`. The frame is settled as the single round's: the held round is drawn by `HeldRound`, so its hold is taught as `sRound`, by the sticks or by hand, and magpose can pose it there. When the gun is measured the render thread takes the ammo's model path (`TESModel::GetModel` on the equipped ammo), loads it with `BSModelDB::Demand` (ID 2275154, 0x1417b43c0; CommonLibF4's IDs.h, and the decompile prefixes "meshes\\" and hands back the cached root with a reference added), copies it with `NiObject::Clone` (ID 2269854, 0x1416bad20; IDs.h, and the decompile calls vtable 0x1A CreateClone and 0x20 ProcessClone, as NiObject.h numbers them), names the copy `NGVRAmmoRound` and attaches it to the gate, culled. A gate that already has one, from an earlier draw, reuses it. It's shown only while held or falling. The rules treat it as single rounds with `Gun::cell`: no lever (`leverGun` excludes it), no chamber, each round straight into the count up to the capacity (`RoundRoom`, the `Held` single branch). The bolt, if any, stays put. Its box came out empty, read then as the model's vertices not being on the CPU; it was the copy's cull and its zero rotation (below, 2026-11-09), and the round now measures, so the gate is its middle. Runs on the Syringer `fallout4.esm|14d09e`, capacity 1, `AmmoSyringer` (0018506B):

      | Run | What | Result |
      |---|---|---|
      | `am1` | probe: fired, a round taken at the shoulder | "its round is the ammo's model 'meshes\Ammo\Syringer\SyringerAmmo.nif': loaded onto the gate"; the gate at (-3.5 10.9 5.2); the round held at (-23.1 -28.4 10.9) on the gun at the shoulder |
      | `am2` | the left hand along the line from there to the gate, let go, fired | in 0.1 cm from the gate: count 0 to 1; fired, 1 to 0 |
      | `am3` | the same, the still at 28.7 s | the dart drawn under the left hand 15 cm before the eye, on its way in; in at 0.1 cm, count 1, fired to 0 |

      The game's HUD showed 000/000 for the Syringer throughout while the log counted 201 carried; not looked into. The run's left hand is the probe's line mapped at 70 units a metre with the gun level, as `wellpath.py` does, and the new bLog line "the round held at (...) on the gun, the gate at (...)" gives both ends. Still to do, with what's known: the Fat Man (`FatManSled` under `WeaponMagazine`), Missile Launcher, Railway Rifle, Gamma Gun, Junk Jet (no single ammo model), Flare Gun (`FlaregunBarrel` and `FlaregunShell` in its model: more a breech, for `bLearnBreeches`), the Harpoon Gun `dlccoast.esm|010b81` (no `WeaponMagazine`; `AmmoHarpoon_1.nif` on `P-Mag` under `WeaponExtra1`, so its gate is `WeaponExtra1`), the Pipe Grenade Launcher `ccsbjfo4003-grenade.esl|000f99` (its 40mm under `WeaponMagazine` with receiver parts). Each needs its gate named and a run; none animates its own parts (the sled, the Railway's lid). Also no held object today: Thirst Zapper, Acid Soaker, Tesla Cannon `ccbgsfo4046-tescan.esl|00003e`, Baseball and Saw Blade Launchers, Laser Musket (crank), Salvaged Assaultron Head (charge).
   7. Done 2026-11-08: Kellogg's .44 `fallout4.esm|2492a8` and the Disciples' .44 `dlcnukaworld.esm|05221e` are on `sBreechWeapons` at `y:100`, as the .44 is. `bLearnBreeches` learns both from the game's reload (`k44a`, `d44a`, `WEAPONSINI=none`, fired twice, the game's reload at 26 s) with the .44's record to the decimal: `opener WeaponMagazine|turn -0.001 1.000 -0.003 100.0|shift 0.00 0.00 -0.00|load 44MagnumBullets:0,44MagnumBulletCase:0,44MagnumMoonClip:0|ejector WeaponMagazineChild2|push -0.00 -1.40 -0.00`. Listed, they aren't learned, so they open by hand without the ejector's push, as the listed .44 does; take one off the list and learn it once to have the push.
   8. Done 2026-11-09, faked controllers: every other player gun the game reloads, in Sanctuary, each the whole way in one run or two. The user: "Proceed with EVERY weapon not done for the reloads". `shots/work/cellprobe.sh` (probe: each gun drawn in turn, ejected, a magazine or round taken at the shoulder and dropped) and `shots/work/cellseat.py` (the seat run's left-hand paths from the probe's log, through `wellpath.py`; `KIND=round` for a round straight to the gate), both gitignored. Fake inputs are applied in the order written, so the scripts sort them by time. Measured, with the fake headset every gun's magazine is held at (-21.0 -28.0 12.0) on the gun at the shoulder, a round at (-23.1 -28.4 10.9).

      **Cells, cores, drums and tanks** (`sCellWeapons`). The lookup is depth first from `WeaponMagazine`, the first name starting with the shape; with `bMagazineOnPlug` and no shapes under `WeaponMagazine`, from `P-Mag`. A seat fills the gun to capacity from what's carried.

      | Gun | Entry | Probe, run | Seated | Fired |
      |---|---|---|---|---|
      | Institute Rifle `fallout4.esm\|05a665` and `\|1633cc` | `:LaserRifleMicrofusionCell` | `cpr2`, `cse2` | 1.7 cm | yes |
      | Alien Blaster `fallout4.esm\|0ff995`, `dlcnukaworld.esm\|01a5be` | `:AlienBlasterAmmo` | `cpr2`, `cse2` | 1.4 cm | yes |
      | Tesla Rifle `dlcrobot.esm\|003e07` | `:LightningGunMicrofusionCell` | `cpr2`, `cse2` | 1.8 cm | yes |
      | Minigun `fallout4.esm\|01f669` | `:Minigun_AmmoDrum` | `cse2`, `cse3` | 0.0 cm | 350 to 336, the trigger held |
      | Cryolator `fallout4.esm\|171b2b` | `:WeaponMagazineChild1`, the canister and its frost | `cse2` | 1.9 cm | yes |
      | Baseball Launcher `ccsbjfo4003-grenade.esl\|000152` | `:BaseballCan01` | `cse3` | 0.0 cm | 9 to 7 |
      | Saw Blade Launcher `ccsbjfo4003-grenade.esl\|00004b` | `:Mag` | `cse2` | 0.8 cm | 16 to 15 |
      | Acid Soaker `dlcnukaworld.esm\|007bc6` | `:WeaponMagazine`, the jar whole | `cse3` | 0.8 cm | yes |
      | Flamer `fallout4.esm\|0e5881` | `:P-Mag:x`, needs `bMagazineOnPlug` | `cse4` | 1.8 cm | yes |
      | Heavy Incinerator `ccbgsfo4116-heavyflamer.esl\|000809` | `:P-Mag:x`, needs `bMagazineOnPlug` | `cse4` | 1.7 cm | yes |
      | Gatling Laser `fallout4.esm\|0e27bc` | `:WeaponMagazineChild5`, the core without its claws, and on `sGameCountWeapons` | `cse3`, `cse4`, `cse5`, `lrn1`, `pgl1` | 0.0 cm | 500 to 486; see below |
      | Paintball Gun `dlcworkshop02.esm\|000d9a` | not a cell: `P-Mag` through `bMagazineOnPlug`, as the Pipe guns | `cse5` | 1.2 cm, count 49 with the drum | yes |

      Both flamers push their tank out along their barrel's +y by the farthest face, so the way is given as `x`. The Paintball Gun's template is random per `additem`; `cse5` fitted the drum (`0bb016`) with `cf "ObjectReference.AttachModToInventoryItem"`, and ran it first, since an instant swap can leave the last gun's animated pose on the new gun's nodes when it's measured (`cse4` measured the Paintball Gun that way).

      **The Gatling Laser's count** (`[Reload] sGameCountWeapons`, plugin|id or hex; Reload.cpp). A fusion core's charge is the count, and the carried cores are a separate count. For a listed gun the eject keeps the count (`bLoseDropped` is off for it), and the seat sets the count back to what was kept and then calls the game's own `PlayerCharacter::ReloadWeapon` (ID 2232907, 0x140d576c0: CommonLibF4's IDs.h, the address library, and a function start in text.asm), so the game decides about the core. Full, the seat is a no-op: 500 given back, 500 after, cores 301 to 301 (`cse5`), then fired to 486. Part-used (`lrn1`, `pgl1`): fired 500 to 486, ejected, seated: "count 486 given back, 500 after (it said true); carried 301 to 301", and the next eject 10 s later still had 301 cores. So after the game's call the count is 500 and the cores carried are unchanged. That can't tell a refill from a swap: the cores are one form id, so a part-used core put back and a full one taken also reads 301 to 301. The game's own reload looked the same: with the gun on `sSkipWeapons` (`vis1`), fired for 1.5 s and reloaded the game's way (`L1`), the HUD read 500/301 after, and the inventory log (`[Debug] bLogActivate`) showed no change in cores. The vanilla count before that reload isn't logged, so that the shots took charge is inferred from the two launches logged. NGVR leaves it to the game's call; whether the game refills or swaps isn't settled.

      **A round at a time with the ammo's own model** (`sAmmoModelWeapons`, with `bSingleRounds`). New: a third field `all` (any case) loads the whole of what's carried in one, up to capacity (`Gun::whole`, ReloadLogic.h, tested). A listing now wins over a found magazine (the Broadsider's canister) and over the lever-gun detection (the Assaultron Head has nodes by those names).

      | Gun | Entry | Round | Gate on the gun | Run | In | Count |
      |---|---|---|---|---|---|---|
      | Fat Man `fallout4.esm\|0bd56f` | `:WeaponMagazineChild2` | `Ammo\FatMan\AmmoFatMan.nif` | (0.0 -28.0 20.3) | `cse4` | 4.4 cm | fired |
      | Missile Launcher `fallout4.esm\|03f6f8` | `:WeaponMagazineChild1` | `Ammo\Missile\Missile.nif` | (0.0 28.3 11.0) | `cse4` | 0.1 cm | fired |
      | Gamma Gun `fallout4.esm\|0ddb7c` | the default gate | `Ammo\GammaGun\GammaGunAmmo.nif` | (0.0 -7.3 2.8) | `cse4` | 5.7 cm | 7 to 8, fired |
      | Railway Rifle `fallout4.esm\|0fe268` | `:WeaponMagazineChild5` | `Ammo\RailwaySpikes\RailwayRifleSpikes.nif` | (0.3 14.3 4.9) | `cse4` | 0.1 cm | 9 to 10, fired |
      | Harpoon Gun `dlccoast.esm\|010b81` | `:WeaponExtra1` | `DLC03\Weapons\HarpoonGun\AmmoHarpoon.nif` | (0.0 27.9 4.1) | `cse4` | 2.0 cm | fired |
      | Broadsider `fallout4.esm\|0fd11b` | `:WeaponMagazineChild1` | `Ammo\BroadsiderAmmo\CannonBall.nif` | (0.0 65.5 -14.2) with the canister | `cse4`, `cse5`, `lrn1` | 0.1 cm (`lrn1`) | 2 to 3, fired 3 to 2 |
      | Tesla Cannon `ccbgsfo4046-tescan.esl\|000f99` | `:CoreLight:all` | `Ammo\LaserAmmo\MicroFusionCell.nif` | (4.0 -6.0 15.5) | `cse4` | 0.0 cm | 14 to 15 |
      | Assaultron Head `dlcrobot.esm\|0100b7` | `:Panel02:all` | the same cell | (-3.0 7.0 8.7) | `cse5` | 0.1 cm | 0 to 5, fired 5 to 0 |

      **The round was a point** (2026-11-09, the user's play test: the Broadsider, Fat Man, Gamma Gun, Harpoon Gun, Railway Rifle and MIRV each showed "an empty hand" for a round from over the shoulder). The copy's local was set with `{}`, and CommonLibF4's `NiMatrix3` starts all zeros, so its rotation was zero: the round, and the held round's chain taken from it, drew as a point. `sLogNodes=WeaponMagazineChild1,NGVRAmmoRound` (`bsr5`) showed the rows all 0, and the gate drawn, not culled, so the guess that the game hid an empty gate was wrong. The copy's rotation is now the identity. Its size measured (0 0 0) for a second reason: `MeasureMagazine` skips what's culled, and the copy is culled till held, so it's measured with the cull lifted. `shots/work/br.sh` (the Broadsider's examine screen comes up as it's added, `bsr2` to `bsr4`; A at 10 s takes it). The table's runs above counted rounds in by the distance from the gate, which the point didn't change, so they passed with nothing drawn.

      | Run | What | Result |
      |---|---|---|
      | `bsr5` | the repo's `sSkipWeapons` has the Broadsider, so the game's reload; the node log | the copy's rows (0 0 0) (0 0 0) (0 0 0) |
      | `bsr6` | the user's empty `sSkipWeapons`, the identity | the rows the identity; the cannonball drawn in the left hand (still at 23.5 s) |
      | `bsr7` | the round brought to the logged place for the gate | let go 7.6 cm off, over `fGateCm` 6; my aim, 5.3 units right |
      | `bsr8` | aimed 7.6 cm left; measured shown | the round 9.6 units a side; in at 0.7 cm, count 1; fired, 1 to 0 |

      **Turning a crank: the Laser Musket** (`[Reload] sCrankWeapons`, plugin|id:node[:axis], `fCrankReachCm` 10, `fCrankRadiusCm` 1.5, `sCrankSound`; `Crank`, `StepCrank`, `CrankAngle`, `CrankTurn`, `Charged` in ReloadLogic.h, tested). The left grip within reach of the node takes the crank. The hand's angle round the node's axis, in the gun's frame, accumulates signed; a whole turn (359.5 degrees, so float drift doesn't lose the third) is one charge, and turning back undoes, so shaking it gets nothing. Each charge takes one cell, up to capacity; after that "full already". The render thread turns the crank's node by the angle each frame, so the handle follows the hand. `fallout4.esm|01dacf:WeaponMagazine:x`: the pivot on the gun at (-5.19 2.61 5.55), the fake left controller at `LA0,40,0.056,-0.076,-0.343` from the log's "for the left controller" line (cm right, up, forward of the head map to m right, up and back with the forward negated). `cse5`: charged 1, 2, then "full already"; fired 2 to 0; charged 1, fired. `cse4`'s still at 90 s shows the left hand on the crank, HUD 001/910.

      **Breeches: the Flare Gun and the Pipe Grenade Launcher.** The Pipe Grenade Launcher `ccsbjfo4003-grenade.esl|000f99` is a breech. `bLearnBreeches` learns it from the game's own reload (`lrn1`, `pgl1`, `vis1`, `WEAPONSINI=none`): `opener WeaponMagazine|turn -0.007 1.000 0.001 100.0|shift 0.14 0.00 1.29|load 40mmFragShell:0,40mmFragProjectile:0`. The load is found by its travel (`WeaponMagazineChild2` and `3` out 37 and 39 units and back), so `sBreechLoadShapes` needn't name it. The opener sits at (0.0 11.3 -1.8) on the gun, the load's middle at (0.00 -0.53 3.54) on the opener, one chamber. A reload of a full gun moves nothing, so nothing is learned (`pgl1`'s first watch); fire it empty first. With `fBreechHeldUnits=4`, `bBreechChambers` and `bHammers` on as in the user's INI, the load's place for the left controller is 8.2 right, -17.1 up, 40.2 forward of the head (`pgl1`). `vis1`: learned; fired 1 to 0; opened, "0 live rounds out"; "the load in, 0.1 cm from its place: count 1"; "closed by a flick, the muzzle at 5 degrees"; fired 1 to 0. The Flare Gun `fallout4.esm|1025ac` isn't: it has capacity 0 (`lrn1`), and it fired again 4 s after a shot with nothing pressed (`pgl1`), so the game reloads it by itself; NGVR takes only guns with capacity above 0, as for the Thirst Zapper.

      **Not by hand.** The Junk Jet keeps the game's reload: its reload is a `ContainerMenu`, the junk picker (its dry fire opened it). The Thirst Zapper has capacity 0, and NGVR only takes a gun with capacity above 0.

      **Run hazards.** A fired saw blade, railway spike or harpoon becomes a pickup, and right A then activates it, so those guns go last in a run. An instant console swap can leave the last gun's animated pose on the new gun's nodes when it's measured; run a gun first when its measure matters.

      **What the in-gun rounds look like** (`vis1`, `[Debug] fDumpEverySeconds=13`, a still loaded and one empty for each). From the shooter's eye the Missile Launcher, Railway Rifle and Harpoon Gun look the same loaded and empty: the round is inside the gun, and nothing shows doubled or out of place. The Fat Man's tube hides its sled. Not looked at from the side.
   **magpose's keys** (spec in `tools/magpose/README.md`, "The keys, for NGVR"). The user asked for them on 2026-11-09. `SaveGrips` writes back every setting in a section it doesn't make itself, as written (`KeptGripFileLines`, HandLogic.h, tested in HandTests), so saving a grip in the game keeps them. `HeldPoseLogic.h` reads them from those kept lines (`HoldsFromLines`, tested in HeldPoseTests): `sMagazineRight` and `sRoundRight`, the right hand's own hold in the right controller's axes, unmirrored; `sMagazineFingers`, `sMagazineFingersRight`, `sRoundFingers`, `sRoundFingersRight`, 15 curls each; and the four magazine keys again per magazine mod, `sMagazine.<plugin|id>` and so on. Rounds have no per-mod keys. A key that doesn't read is left out, so its fallback stands, and a mod with nothing that reads isn't a set.
   - *Step A, the right hand's own hold* (2026-11-09, no setting of its own: it goes with `bLearnedHolds`). The hand that holds a magazine or a round takes, in order: `sMagazineRight` if it's the right hand and has one, as it is; else `sMagazine`, mirrored for the right hand as before (`HoldFor`). The adjust mode's sticks change the hold as it's kept: the right's own when there is one, else the left's, so left-handed with no right key they still act mirrored, as the gun's grip does (`StoredHold`, `SetStoredHold`). Right A saves it to the key it came from (`ShownHoldKey`): `sMagazineRight` stays `sMagazineRight`, and `sMagazine` isn't touched. Teaching by hand (`SetMagazineHoldFrom`) puts the hand's grip back where it came from the same way (`PutShownHold`). With `[Reload] bLog`, `HeldInGrip` logs the held magazine's axes and its hold's turn every 300th frame. Runs: left-handed 10mm, `shots/work/lmag.sh` inside `withini.sh`, `WEAPONSINI` a test file:

| Run | Test Weapons INI | Result (measured, from the log, the saved file and the stills) |
|---|---|---|
| `lmg0` | `sMagazine=0,0,0,0,0,0` | "has a saved magazine hold … (the right hand's, sMagazine, mirrored)"; the hold's turn trace 3.000, the magazine's y (0.895 0 0.446); left A ejected 12 to 1; the right hand took a magazine at the shoulder, 20 right of the head. The still shows it along the hand |
| `lmg1` | the same and `sMagazineRight=90,0,0,0,0,0` | "(the right hand's, sMagazineRight)"; trace 1.000, y (0.446 0 -0.895), 90 degrees round its x; the still shows it end-on in the hand. The adjust mode with the right grip held turned the roll to 29.99; saved as `sMagazineRight=90.00,0.00,29.99,…`, `sMagazine` left at zero |

     Not run: seating the magazine left-handed (no input took the hand to the well), `sRoundRight` (the same code as the magazine's), and the real headset. The user's NGVR-Weapons.ini has no magpose keys yet, so nothing changes for them until magpose exports some.
   - *Step B, the fingers* (`[Reload] bHeldFingers`, with `bLearnedHolds`; 2026-11-09, repo off, on in the user's INI). While the hand that isn't the gun's holds a magazine or a round, and the set has curls for it, each of its 15 joints steps to its own saved curl over `[Hands] fFingerSeconds`, the thumb too, in place of the controller and `fHeldCurl` (`PoseFingers`, whose curls are now per joint; `JointCurl`, `FingersFor`, `FingersKey`). The right hand takes `sMagazineFingersRight`, else `sMagazineFingers` as it is; curls don't mirror. With `[Reload] bLog` the change is logged: "the right hand's fingers from sMagazineFingers", and back to "from its controller". Runs, `lmag.sh` as above:

| Run | Test Weapons INI, with `bHeldFingers=1` | Result (measured, the log and the stills against `lmg0`) |
|---|---|---|
| `lfg0` | `sMagazineFingers=1,1,1,0,0,0,1,1,1,1,1,1,1,1,1`, a pointing hand | "the right hand's fingers from sMagazineFingers" as the magazine was taken; the thumb, open in `lmg0`, is closed over the magazine. The index is behind the hand from the eye; the right eye shows a straight finger up the magazine's side |
| `lfg1` | the same and `sMagazineFingersRight` all 0 | "from sMagazineFingersRight"; the right hand wide open, its fingers straight out past the magazine |

     Not run: a round's curls (the same path), and letting go, which steps back to the controller's curls.
   - *Step C, a magazine mod's own set* (2026-11-09, with `bLearnedHolds`, no setting of its own). When the gun in hand changes and its section has any per-mod keys, `FittedModKeys` reads the mods on the player's equipped copy (the stack's `BGSObjectInstanceExtra`, as `Scope.cpp` logs them), named as weapons are (plugin|id, a light plugin's by its 12-bit id). The first with a set of its own replaces the gun's, all four keys as a set (`MagazineSetFor`). It doesn't check that the mod hangs on `C-Mag`, as magpose's README puts it: only magazine mods get these keys, so the first with any that read is the magazine; in it a missing right hold or fingers falls back to that mod's left ones, as for the gun. The adjust mode then saves to the mod's key, `sMagazine.<mod>` or `sMagazineRight.<mod>`, adding the line if it's new. Logged: "has 6 mods fitted and holds for 2 magazine mods; the magazine's are fallout4.esm|091fc1's". A refit rebuilds the gun's node, so it's read again then. Runs, `lmag.sh` with `shots/work/lmag-mod.ini`: `sMagazine` zero, the Large Magazine (`091fc1`) with `sMagazineRight.fallout4.esm|091fc1=90,0,0,0,0,0`, and a decoy roll 90 on the Large Quick Eject Mag (`14b73e`), not fitted:

| Run | What | Result (measured, the log, the saved file and the stills) |
|---|---|---|
| `lmd0` | the Large Magazine fitted by console before the draw (`player.cf "ObjectReference.AttachModToInventoryItem" 4822 91FC1`), with the adjust mode | capacity 24; "the magazine's are fallout4.esm\|091fc1's", "(the right hand's, sMagazineRight.fallout4.esm\|091fc1)"; the still shows the long magazine end-on in the hand. The adjust saved `sMagazineRight.fallout4.esm\|091fc1=90.00,0.00,29.92,…`; the gun's `sMagazine` and the decoy's keys as they were |
| `lmd1` | none fitted | capacity 12; "the magazine's are the gun's", "(the right hand's, sMagazine, mirrored)" |
| `lmd3` | fitted by `sTimedCommands` 22.5 s after the load, the gun drawn | at 22.5 s the gun was redrawn 22 ms later with capacity 24, "the magazine's are fallout4.esm\|091fc1's". The console attach also filled it to 24, so no magazine was taken after |

     `lmd2`, the same as `lmd3`, never drew the gun at its first trigger press (as `lh3`, the second such flaky draw), so it shows nothing. `player.additem 4822` rolls the gun's other mods run to run (`lmd1` came out automatic), as `pp4` to `pp10` found. Not run: a refit at a workbench (inferred to rebuild the node as the console's does), and a magazine mod from a light plugin.
6. Smooth turn, done 2026-11-06: `[Input] bSmoothTurn` and `fSmoothTurnSpeed`. It turns the player's heading in the camera update, the way snap turn does, by the stick past `fStickDeadzone` times the speed times the real time since the last update (`SmoothTurnStep` in `MathLogic.h`). It doesn't use the game's own stick look, which never moved the heading (`st0`, cause still unknown). The step is capped at 0.05 s, and nothing turns while a menu pauses the game. Fake headset, rendered heading from `bLogHeadLag` in half-second windows: full stick at 90 gave 89.95°/s, 89.25 to 90.67 (`turnA`); stick 0.575 gave 44.99, 44.82 to 45.18 (`turnB`); the pause menu held it at 0.00 for its 4 s, and it went on at 90 after with no jump (`turnC`). In grip adjust mode (`hands::Adjusting()`) the right stick moves the grip, so nothing turns: with the stick held right it stayed at 0.00 for the 3.5 s the grip's yaw went from 0 to -45, and once B put the grip back and the buttons were let go it went on at 89.6 to 89.8 (`turnF`; the gun is drawn with left A after `player.equipitem`, as in `tools/t/adjust.sh`, or adjust mode says to draw a weapon). Untested: a melee swing while turning smoothly. `Carried` in the swing code moves last frame's line by the change in the player's heading, which a smooth turn makes a little each frame, as a snap turn makes in one; nothing has measured it. `tools/t/turnrate.py`'s degrees a second assume 72 Hz; the fake headset ran at about 145, so read the rate from the timestamps. On in the user's installed INI at 120 for the headset; the repo default stays snap. Note that `build.sh --install` leaves an existing installed `NGVR.ini` alone; `testrun.sh` copies the repo's over it.
6. A new prefix may need XAudio2, as in fo4-vr-plus `tools/setup_prefix.sh`.
