# fo4-ngvr: turning flat Fallout 4 into a VR game

A plan for an all-in-one F4SE plugin that gives the current Steam Fallout 4 (1.11.240, the
"Anniversary" line) stereo rendering, head tracking, motion controls, physical hands and weapons,
a body, and VR UI. Written 2026-11-04 from the feasibility investigation below. The verdict is
**feasible**, with the rendering path as the one risk that has to be retired first.

What's in this file:

1. The verdict and why
2. What was found and set up today
3. Language, libraries and licences
4. Architecture, module by module, against the must-have list
5. Phases with exit criteria
6. Risks
7. Testing
8. Open decisions for the user

---

## 1. Verdict

Feasible. Every must-have has a working precedent on this engine family, and the pieces that were
missing for the flat game (a script extender and address database for 1.11.240, deep renderer hooks,
Havok access, a cross-compiling toolchain on this host) are all in place or proven today.

| Must-have | Precedent that proves the mechanism | Where the code can come from |
|---|---|---|
| 1. Performant VR rendering | Fallout 4 VR itself is this engine rendering twice per frame; NVVR (the user's own flat-to-VR for New Vegas) does the same from a plugin; FO4 Community Shaders hooks every stage of the 1.11.240 deferred renderer from an F4SE plugin, with a shader recompilation pipeline we can reuse for single-pass stereo | NVVR `Stereo.cpp` design; FO4 Community Shaders (GPL-3.0) for hook sites and shader injection |
| 2. Motion controls | FO4VR, NVVR `Hands.cpp` | NVVR, FRIK |
| 3a. Manual reload | VRReload (`../fo4-vr-plus`), NVVR `Magazine.cpp` + tested `MagazineLogic.h`, PAPER | VRReload/NVVR (ours), PAPER (GPL-3.0) |
| 3b. Guns collide with the world | ROCK on FO4VR (Havok `hknp` bodies for weapon parts) | ROCK (GPL-3.0) |
| 3c. Two-hand grip | ROCK, FRIK `weapon-position/GripMode` | ROCK, FRIK (GPL-3.0) |
| 4. HIGGS-style hands and melee that hits | ROCK ("the original inspiration for ROCK" is HIGGS), Dynamic Ragdoll System already drives `hknp` ragdolls on **flat** FO4 | ROCK, HIGGS (GPL-3.0), DRS (GPL-3.0) |
| 5. FallUI and other UI mods | The flat game's Scaleform menus are untouched: we redirect where the UI *pass* draws, not what it draws (NVVR `Ui.cpp`) | NVVR |
| 6. Projected and wrist Pip-Boy | The flat game already renders the Pip-Boy SWF onto the arm model's screen; FRIK's wrist Pip-Boy | FRIK (GPL-3.0) |
| 7. HUD on the hands | NVVR `HudTiles`/`HudLayer` (HUD cut into pieces on overlays), FRIK's back-of-hand panel | NVVR |
| 8. Configurable FRIK-style body | FRIK (GPL-3.0, 80 source files, actively maintained) | FRIK |
| 9. Seated play | FRIK height offset, NVVR | trivial once the camera is ours |

Two facts make this *easier* than the FO4VR route, not harder:

- The flat exe is **not SteamStub-encrypted** (code entropy 6.4), so no decryption step, and
  `objdump` gives a usable disassembly in 7 s. Addresses are stable at the preferred base
  `0x140000000` under Proton (confirmed in F4SE's log).
- The flat modding ecosystem is far deeper than FO4VR's: Address Library covers 12 versions,
  CommonLibF4 forks have the renderer and Havok types reverse-engineered, and FO4 Community Shaders,
  Addictol and Dynamic Ragdoll are current, open, GPL-3.0 references for exactly the subsystems we
  must hook.

What's *not* there: the flat exe has no dormant VR code to switch on (the only "Stereo"/"LeftEye"
strings are face-morph names). Everything VR is ours to build.

## 2. What was found and set up today

### Environment

| Item | State |
|---|---|
| Game | `/run/media/callum/gam/steamapps/common/Fallout 4`, Fallout4.exe **1.11.240.0**, built 2026-08-05, Steam build 24564252, all DLC + CC content. 218,102 functions in `.pdata`, 9,236 RTTI classes |
| F4SE | **0.7.9 built from source** (ianpatt/common + ianpatt/f4se tag v0.7.9) with msvc-wine, CMake and Ninja. Installed: `f4se_loader.exe`, `f4se_1_11_240.dll`. Verified: game reaches the main menu under Proton Experimental, F4SE log says `init complete`, image base `0x140000000` |
| Address Library | `version-1-11-240-0.bin` (652,306 IDs) and `version-1-10-163-0.bin` installed to `Data/F4SE/Plugins`; copies of 240/984/163 in `re/addrlib/` |
| Proton prefix | `/run/media/callum/gam/steamapps/compatdata/377160`; INIs now exist in `My Games/Fallout4` (1280x720 windowed) |
| Launcher | `tools/launch_fo4.sh [--debug] [--no-f4se]`, modelled on `../fo4-vr-plus/launch_fo4vr.sh` minus SteamVR/ALVR |
| Disassembly | `re/text.asm` (11M lines), `re/strings*.txt` (never publish; `.gitignore` covers `re/`) |
| Address tool | `tools/addrlib.py FILE [ID...|--rev ADDR|--dump]` reads the FO4 database format (u64 count + id/offset pairs) |
| Toolchain | msvc-wine (MSVC 14.44 + SDK) in `~/.local/opt/msvc`; clang 22 + clang-cl; CMake 4.3; Ninja; Ghidra 12.2 in `~/.local/opt`; Rust 1.99 (no Windows targets, no rustup); Python 3 |
| Host | Fedora 44, 16 cores, **31 GB RAM + 8 GB zram** (the FO4VR Ghidra analysis needed a 40 GB heap, see risks), RTX 5060 Ti (SteamVR/ALVR side), AMD card for the desktop |
| Screenshot | `shots/launch-test1.png`: the main menu, captured from the game window alone |

### Reference projects and their licences (checked on GitHub, 2026-11-04)

| Project | Licence | Why it matters |
|---|---|---|
| F4SE (ianpatt/f4se) | none; "no redistribution"; plugins must be open source | Runtime only; we ship nothing of it |
| Address Library (meh321) | Nexus-hosted database, no source licence | User-installed dependency, as every CommonLib plugin does |
| CommonLibF4: libxse / Dear-Modding-FO4 fork | **GPL-3.0** | Most active, used by Community Shaders, Addictol, DRS; best 1.11.240 renderer coverage |
| CommonLibF4: LucaDotGit "AV" fork | MIT | CMake, OG+NG+AE in one DLL |
| CommonLibF4: powerof3, alandtse, Ryan-rsm-McKenzie; CommonLibF4RD | MIT | Alternatives; RD resolves IDs without a per-version database |
| FO4 Community Shaders (northaxosky) | GPL-3.0 | Renderer hook registry for 1.11.240, shader recompilation from HLSL, DLSS/FSR, frame generation; Linux needs a Windows `d3dcompiler_47.dll` |
| CSAH-VR (brunocatani) | GPL-3.0 | Community Shaders on FO4VR: its "VR renderer fixes" list (stereo SAO, SSR, lens flare, sun occlusion) is our checklist of single-camera assumptions |
| FRIK (rollingrock) | GPL-3.0 | Body IK, hand poses, wrist Pip-Boy, weapon position config, smooth movement |
| ROCK, PAPER, RobCo PALM, RPS UI (brunocatani) | GPL-3.0 (ROCK: only) | Physical hands, grabbing, weapon collision, animation authority, wheel menu, world-space UI |
| HIGGS, PLANCK (adamhynek) | GPL-3.0 | The Skyrim VR originals; design reference, Havok `hkp` not `hknp` |
| True Scopes (rollingrock) | GPL-3.0 | Render-to-texture scopes |
| Dynamic Ragdoll System (80x08) | GPL-3.0 | `hknp` body/constraint manipulation on flat FO4, Havok world update hooks |
| High FPS Physics Fix (AntoniX35) | MIT | Decoupling physics from frame rate; source on GitHub |
| Addictol, DearModdingUI (Dear-Modding-FO4) | GPL-3.0 | Engine fixes; in-game ImGui menu framework |
| NVVR (Naragorn), the user's fork | GPL-3.0 | The architecture template |
| Virtual Reloads (CylonSurfer) | MIT | Reference only |
| FidelityFX CAS (AMD) | MIT | `[Stereo] fSharpen`'s formula; the notice is in `src/Blit.cpp` |
| fnvvr, Neanka/f4sevr, F4SEVR | no licence | Address sources only, never copy |
| UEVR | all rights reserved | Design reference only |

Consequence: **the project should be GPL-3.0-or-later.** Almost everything worth porting is GPL-3.0,
and the GPL CommonLibF4 fork is the best-maintained one. MIT pieces can still be used inside a GPL
project with their notices kept.

Checked again 2026-11-05, because "GPL-3.0" in the table above hides a difference that matters:

| Source | Exact terms | Where it says so |
|---|---|---|
| ROCK (Bruno Catani) | GPL-3.0-only | Its LICENSE header and README |
| FRIK (rollingrock) | "GPL-3.0", no "or any later version" grant anywhere, so read as version 3 only | README line 129, LICENSE is the plain text |
| Dear-Modding CommonLibF4 | GPL-3.0-or-later with its Modding and Linking exceptions | README, EXCEPTIONS |

So NGVR's own files can be offered as GPL-3.0-or-later, but the work as released cannot be. It already
holds FRIK's hand pose data (`src/HandPoseData.h`), and any code ported from ROCK would add to that.
**Release the combined work as GPL-3.0, and say so in the README.** Physics.cpp takes ROCK's design and
none of its code, and its header says that; if that changes, the ported file carries ROCK's notice.

### NVIDIA's DLLs (a decision for the user before release)

Streamline's headers and code are MIT, and `extern/streamline/license.txt` keeps the notice. `nvngx_dlss.dll` is under NVIDIA's own licence, which doesn't sit well with a GPL release. From the licence shipped in the SDK:

- Clause 1c allows distribution only as object code incorporated in an application.
- Clause 3b forbids distributing it stand-alone.
- Clause 3e: "You may not use the SDK in any manner that would cause it to become subject to an open source software license."
- The supplement limits it to NVIDIA GPUs and asks for attribution and NVIDIA's marks on splash screens, in any about box and in the credits of a game.

So the DLLs stay out of this repository and any release. NGVR loads them at run time from `[DLSS] sFolder`, and the mod runs without them. `tools/get_streamline.sh` fetches NVIDIA's own release for a user, which is the shape to keep until someone has read this properly. A linking exception wouldn't settle it either, because the GPL-3.0-only sources (ROCK, FRIK) can't take one. This isn't legal advice.

## 3. Language, libraries and build

**C++23 with CommonLibF4**, not Rust, for the plugin itself. The case for Rust was considered and
rejected for the core:

- Every reusable artefact (CommonLibF4's thousands of reverse-engineered class layouts, FRIK, ROCK,
  HIGGS, Community Shaders, NVVR) is C++. Porting means reading and adapting C++; binding RE'd C++
  class hierarchies through bindgen is not practical.
- All game interaction is raw memory and vtable calls, which Rust can't make safe anyway; the
  safety win would be confined to our own logic, which the house rule already isolates into tested
  `*Logic.h` headers.
- Rust on this host has no Windows target or rustup, and would need its own cross toolchain.

Rust or Python remain fine for host-side tools (`tools/`), where Python already does the job.

**Build:** CMake + Ninja + msvc-wine x64, the toolchain proven on F4SE today
(`msvc-wine-x64.cmake`, to be copied into `cmake/`). The clang-cl + xwin route
(hxef/commonlibf4-linux-cross, Apache-2.0) is the fallback if msvc-wine turns out to be slow; it
needs `lld-link` (not installed; `dnf install lld`). Tests are Windows executables run under Wine by
CTest, as in NVVR.

**CommonLibF4 fork:** start with the Dear-Modding-FO4/libxse fork (GPL-3.0), because its renderer
and `hknp` coverage is what Community Shaders and Dynamic Ragdoll build on for 1.11.240. It is
xmake-based, so either add a thin CMake wrapper over its `include/` and `src/` (the library is plain
C++ with fmt/spdlog dependencies) or vendor via FetchContent. Decide in phase 1 after a trial build;
the LucaDotGit AV fork (CMake, MIT) is the alternative.

**Game versions:** 1.11.240 first. Keep every address behind `REL::ID` so 1.10.163 ("OG", what
many large mod lists are frozen on) can be added later from the Address Library's 163 database; the
AV/RD-style forks make that a build option, not a rewrite.

**Headset API:** an internal `Headset` interface with two backends. **OpenVR first**, because FO4VR
on this exact host already proves the Proton path (SteamVR through Proton's `vrclient`, D3D11
textures submitted directly, ALVR to the Quest). **OpenXR second** for release, since Quest Link,
Virtual Desktop, Pimax and WMR users expect it; Proton's `wineopenxr` carries D3D11 OpenXR apps.

**Distribution:** a DLL, an INI, a few meshes (laser, hand panel), no ESP. Save games stay plain
Fallout 4 saves. Dependencies the user installs: F4SE, Address Library. Recommended: Addictol or
High FPS Physics Fix, and FO4 Community Shaders for upscaling.

## 4. Architecture

Modules, each owning one hook family, with the decisions pulled into tested headers as NVVR does.

### 4.1 Core
Plugin entry, INI (`Data/F4SE/Plugins/NGVR.ini`, every key documented in the repo copy, hot-reload
for debug keys), logging to `My Games/Fallout4/F4SE/NGVR.log`, a frame clock, and a hook registry so
each module installs its patches from one place with byte-checks before writing. Two independent
sources per game address, cited in a comment (Address Library ID + disassembly, or a CommonLib name
+ a Community Shaders / DRS ID).

### 4.2 Stereo renderer (the risk to retire first)
The game renders a frame roughly as: shadow maps, deferred pre-pass (G-buffer), deferred lights,
composite, forward (sky, water, transparents), image space (SAO, SSR, bloom, TAA, tonemap), then UI,
then present, with a render thread replaying command buffers (`bMultiThreadedRenderingUNP`).
Community Shaders exposes named hook points for every one of these on 1.11.240 (`RenderHooks.cpp`:
`PreDeferredPrePass` ... `PostImagespace`, `PreCommandBufferReplay`, `PostResetState`), which gives us
the addresses and the threading rules.

**Phase A, pass-doubling (what FO4VR and NVVR do):** at the frame's top, for each eye, write the eye's
pose and off-axis projection into the world `NiCamera` (and the culling frustum: union of both eyes
so culling runs once), run the world render through to the end of image space, and copy the
resolved back buffer into that eye's texture. The sun's shadow maps are rendered once per frame, not per eye.
Render targets are re-created at the headset's recommended per-eye size (hook the target-size
readers, as FO4VR's `fRenderTargetSizeMultiplier` does). TAA needs per-eye history, or is replaced by
DLAA through Community Shaders. The UI pass is skipped for the eyes and drawn separately (4.6).
Submit both textures to the runtime; present a mirror to the window.

**Phase B, single-pass stereo (performance), phase 8 at the earliest.** The game has no such mode. The user asked whether the next-gen update supports it natively: a search of `Fallout4.exe` 1.11.240 finds no `Multiview`, `VPAndRT` or `SV_ViewportArrayIndex`, and `SinglePass` only in `bSinglePassDirShadow:Display`, which is about shadows. Community Shaders for Fallout 4 now targets 1.11.240 (its Nexus listing, posted early November 2026, not read further), so a way to replace the game's shaders exists to build on. Splitting the render thread across cores is assessed in `HANDOFF.md`, "What runs on which core".

Building it means a stereo variant of every shader family, with instanced draws, an eye index choosing the viewport and a projection from a per-eye constant. The game ships compiled shaders, so that means Community Shaders' recompilation from HLSL or patching bytecode, under DXVK on this machine and native D3D11 on Windows. Every image-space pass needs teaching about two views or stays per eye, DLSS stays per eye either way, and shader mods have to follow it.

What it can buy, measured at Boston Common at 2144x2337 on the fake headset, after the z-prepass and sun shadow fixes: the right eye holds about 3.3 ms of the main thread's 10.4, of which 2.0 is z-prepass and G-buffer draws, 0.85 culling and building its lists, and 0.2 forward. That 3.3 is the ceiling, before instanced draws cost more than plain ones and before the shared part of culling comes off some other way. It does nothing for pixel work on the GPU, and the right eye's GPU time is mostly pixels.

The earlier claim here, that this is "the biggest performance lever available", was written before any of this was measured. The cheaper levers came first, and two have already paid: not redrawing the left eye's z-prepass (0.75 ms) and sharing the sun's shadow maps (0.6 ms). Next are reusing the left eye's scene lists (measured 2026-11-16: about 0.55 ms of main-thread time, 0.8 with precull's pass, and no GPU time, since the GPU is busy with the left eye while the right eye culls; the batch renderers clear their lists as they draw them, and keeping them hung the game; HANDOFF has the table; the GPU does idle through the left eye's own cull, 0.85 ms) and the 1.9 ms stretch with no draws at the top of the left eye's render.

Started 2026-11-18: `docs/SINGLE-PASS.md` has what's built (a census of the G-buffer's vertex shaders, and one of the game's rebuilt from Community Shaders' HLSL and swapped in), the cost at the user's settings, and the decisions left.

Single-camera assumptions to fix (CSAH-VR's list, learned on FO4VR): SAO, screen-space reflections,
lens flare, sun occlusion queries, god rays, precipitation occlusion, image-space modifiers. Each
is a hook or a per-eye state swap.

Frame pacing: `iPresentInterval=0`, wait on the runtime's frame sync, and decouple physics from
frame rate (High FPS Physics Fix's method, MIT) so 72/90/120 Hz don't speed the world up.

### 4.3 Camera and head tracking
Hook the first-person camera update to compose the HMD pose (relative to a recentre frame) onto
the player's position: yaw from the stick (snap or smooth), pitch and roll from the head only,
height from the headset plus a seated offset (`fHeightOffset`, FRIK-style, plus a recentre
button). Roomscale: the player's physics position follows the head's floor projection each frame
through the character controller, so walls still stop you (FO4VR's and FRIK's behaviour).
Disable mouse-look pitch, the game's head bob, kill cams, vanity camera, and camera transitions
(Pip-Boy, terminals, workbenches, furniture, sitting, power armour entry) which become instant or
fade-through-black.

### 4.4 Input
Controllers come in through the runtime's action system (OpenVR `IVRInput` / OpenXR actions, with
default bindings for Index, Touch/Quest, Vive, WMR). Two layers:

- **Game actions** (menu navigation, Pip-Boy, sprint, jump, sneak, VATS, favourites, activate)
  are synthesised into the game's own input pipeline as gamepad events so every menu and every
  mod that listens to controls keeps working, with F4SE's `CustomControlMap.txt` for remaps.
- **VR actions** (grip, trigger as fire, gestures, laser click, recentre, wheel) are read directly
  by the modules below.

A true left-handed mode swaps hands only, not movement (wishlist 15).

### 4.5 Hands, weapon and body
Port FRIK's model: hide the first-person arms, render the third-person body in first person with
the head hidden, IK the arms to the controllers, pose fingers from the controller's finger data,
attach the equipped weapon to the hand with a per-weapon grip offset editable in a config mode and
saved per form. The body is fully configurable (scale, arm length, offsets, hide parts, hide power
armour gloves per wishlist 34). Seated play is a height offset and a body that stays upright.

Aim: the flat game fires from the camera's view direction; hook projectile launch and hit-scan
origin/direction to the weapon's `ProjectileNode`, as FO4VR did. Recoil as a transient offset on the
hand (FRIK `WeaponHandRecoil`). Laser sight from VRPlus (shape cast along the muzzle): done as a ray along the muzzle drawn over the eyes (`[Sight]`, 2026-11-06).

Two-hand grip: ROCK's and FRIK's grip detection: an off-hand grip near a grip point on the weapon
(the fore-end node, or a configurable point) orients the weapon along the two hands with a strong
pull, releases on distance, and a tap of the main grip hands the weapon off (wishlist 1).

### 4.6 Physics hands, grab, melee (ROCK port)
Fallout 4 uses Havok's newer `hknp` physics; CommonLibF4 has `hknpWorld`, `hknpBody`,
`bhkNPCollisionObject`, `bhkWorld` update hooks and `bhkUtilFunctions`, and ROCK and DRS use them
in anger. Port ROCK's `physics-interaction` core: kinematic collision bodies for the hands and the
weapon's parts, tracked to the controllers with velocity; pair collision filters so they touch the
world, loose items and actor ragdolls but not the player; grab by constraint; distance pull;
shoulder stash; weight on held items. Melee: the weapon body's contact with an actor's ragdoll
bodies at a swing velocity above a threshold calls the game's melee-hit path on that actor, with
the native melee attack suppressed (ROCK `NativeMeleeSuppressionPolicy`), so hits land where the
blade is (wishlist 8). Guns use the same bodies to collide with the world (3b).

### 4.7 Manual reload
Port VRReload's design (and NVVR's tested `MagazineLogic.h` rules): eject on a button, a magazine
from the shoulder, seat it at the well within tolerance, rack the slide or bolt with the off hand;
chambered round kept; count preserved across equips; per-gun sound sets. On the flat game we
also own the animation authority (PAPER's job on FO4VR): suppress the game's reload animation for
managed guns and drive the `WeaponMagazine`/`P-Mag`/`WeaponBolt` nodes ourselves. Generic for modded
weapons by node names, with a skip list.

### 4.8 UI: panel, laser, HUD on hands, Pip-Boy
Redirect the UI render pass (Scaleform draws the HUD and menus into the back buffer) into our
own texture, as NVVR's `Ui.cpp` does. Because FallUI and friends only replace SWFs and the game
still renders them, they work unchanged (must-have 5).

- **Menus** show on a room-anchored panel placed where the head looks when the menu opens,
  worked with a laser pointer: the cursor position is written into `MenuCursor`/Scaleform mouse
  state, trigger clicks. Loading screens and movies on a full-field "cinema" panel.
- **HUD on the hands:** render the HUD movie a second and third time with different element sets
  visible (or lift rectangles out of the UI texture by AS3 display-list positions as NVVR does) into
  small textures placed on the backs of the hands and around the head; which element goes where is
  INI configuration, with element names so FallUI layouts can be mapped.
- **Pip-Boy:** the flat game already renders the Pip-Boy SWF onto the arm model's screen texture.
  Wrist mode attaches that model to the left controller and keeps the render-to-texture; projected
  mode shows the same texture on the panel; input by laser or the right stick. Holotapes, the
  flashlight and radio stay the game's.
- Terminals and workbenches on the panel first; on their own screens in-world later (wishlist 22).
- Button prompts show controller icons.
- An in-game settings menu through DearModdingUI (ImGui, GPL-3.0) drawn into the panel, so
  everything the INI holds is adjustable in the headset.

### 4.9 Locomotion
Stick movement relative to head or hand, snap/smooth turn, teleport optional, crouch-to-sneak,
jump, stick swimming with dive by gaze (VRPlus's design), power armour kept usable (normal HUD, no
hidden weapon in stealth, wishlist 14 and 16).

### 4.10 Performance plan
Baseline the flat game at the headset's per-eye resolution on the 5060 Ti, then the doubled pass.
Levers in order:
1. **Hidden area mesh: parked, nothing to gain on this headset (2026-11-06; see `HANDOFF.md`).** Don't shade the pixels the lens can't show. FO4VR has `bUseHiddenAreaMesh:VR`. OpenVR gives the mesh through `GetHiddenAreaMesh`, OpenXR through `XR_KHR_visibility_mask`. ALVR gives none, and on the Quest 2 only 5 to 10% of each eye never reaches the panel. Worth building with OpenXR for headsets that supply a mesh, where it needs no guessing.
2. **Radial density mask: parked, too little to gain (2026-11-06; see `HANDOFF.md`).** Shade the outer view at a lower density and fill in the gaps. FO4VR has `bUseRadialDensityMask:VRDisplay`; the technique is Valve's. Measured at 64% of the pixels: 0.44 to 0.46 ms per megapixel an eye in Sanctuary and Vault 81, of which a mask in this deferred renderer reaches only the G-buffer's share once the holes are filled, 0.3 to 0.4 ms a frame, in scenes with 6 ms to spare. Variable-rate shading through NVAPI is the better tool for it, at most about 1.4 ms a frame, but DXVK-NVAPI doesn't implement the D3D11 calls (its source has none, and it reports the feature unsupported), so it can only be built and checked on Windows with NVIDIA's driver.
3. **DLSS/DLAA** per eye through NVIDIA Streamline: built, off by default. At the user's eye (2144x2337), Sanctuary is GPU-bound, and DLAA with model E or F instead of K takes the frame from about 13.3 to 11.7 ms (2026-11-16, "GPU levers at the user's real eye" in `HANDOFF.md`); the older models' look is the user's to judge. Where the main thread is the limit, as at Boston Common, the model doesn't move the frame. See "DLSS" in `HANDOFF.md`.
4. The sun's shadow maps once per frame: done (`[Stereo] bSunShadowsOnce`). The other shadow lights are still per eye. Culling once; fixed-foveated rendering via the runtime; single-pass stereo (4.2 B).

FO4VR's known CPU-bound behaviour in downtown Boston is the engine's, not VR's, and the 2024-2026 engine updates plus Addictol help it. Per-frame dynamic resolution is `WISHLIST.md` item 3.

**Render size against the stream.** See `HANDOFF.md`, "Render size, the stream and sharpness": `fRenderScale` is set by hand to ALVR's stream today. Before release it comes from the runtime, or goes back to 1.

**Sharpening (done, `[Stereo] fSharpen`, default 0.5; see `HANDOFF.md`).** With TAA off nothing sharpens the picture, and the stream softens it. The pass follows AMD's CAS (MIT; the notice is in `src/Blit.cpp`), per eye, on the way into the eye texture and after DLSS. The game's own `fTAASharpen:Display` and `fTAAPostSharpen:Display` (1.0 and 0.675 in FO4VR's prefs) do nothing with TAA off, and stay worth a setting once TAA or DLAA is back on. ALVR has its own sharpening under `color_correction`, off here, which works on the stream instead and is the user's to set.

**Anti-aliasing: not MSAA.** MSAA beats TAA for sharpness in a forward renderer, with no ghosting, which is why Half-Life: Alyx uses it. This engine is deferred (G-buffers in render targets 22, 24, 26 and 27), and the game's only options are `sAntiAliasing` FXAA and TAA, with no MSAA setting in its strings. It would mean multisampled G-buffers, lighting per sample and every image-space effect reworked, at a large cost in memory and GPU on a machine already over budget. It also leaves foliage's alpha-tested edges and shimmering highlights as they are, and those are much of what aliases in the Commonwealth. Considered and turned down, 2026-11-05. The route is DLAA, or per-eye TAA history as the fallback.

**Menus and HUD at their own resolution (done, 2026-11-05; see `HANDOFF.md`).** FO4VR draws its UI into its own 4096 by 4096 target (`iVRUIRenderTargetWidth:VRUI`, `iVRUIRenderTargetHeight:VRUI`). Ours draws at `[UI] iUiWidth`, up to the eye's size, whatever the size of the window. Past the eye's size the UI would need a depth target of its own, since its layers share the world's.

## 5. Phases

Each phase ends with something runnable in the headset and a short write-up in `HANDOFF.md`.

| Phase | Deliverable | Exit criterion |
|---|---|---|
| 0 (done) | Environment: F4SE 0.7.9, Address Library, launcher, disassembly, address tool, this plan | Game runs through F4SE under Proton |
| 1 Skeleton (done 2026-11-04, headset check pending) | Plugin loads, INI/log, CommonLibF4 trial build under msvc-wine, OpenVR session opened from inside the game, the flat frame copied to both eyes, head pose applied to the game camera | Look around the main menu and a save in the headset (mono) |
| 2 Stereo (2026-11-04: per-eye render, projections, per-eye culling, eye-sized targets, parallax verified, 72 fps at the Quest's width; left: per-eye TAA via DLAA, a headset check; game speed and Havok step are frame-rate independent, window mirror done) | Pass-doubling with per-eye projections, eye-sized render targets, UI pass separated onto a panel, shadows once per frame, frame pacing, physics decoupled from frame rate | Correct stereo (checked by the NVVR shot-shift test), a save playable at the headset's refresh rate in Sanctuary |
| 3 Controls (2026-11-05: done in the fake headset and the Pip-Boy in the real one; see HANDOFF for what is left) | Controller actions into the game's input, stick locomotion, snap turn, recentre, seated height offset, laser-pointer menus, loading screens | Play with controllers through the Pip-Boy and a load door without touching the keyboard |
| 4 Weapon in hand (2026-11-05: gun, arms, aim, grips, recoil, activate, hand HUD done with faked controllers; laser sight moved to phase 6; see HANDOFF for what is left) | Weapon on the controller with per-weapon offsets and config mode, aim from the muzzle, recoil, laser sight, hand meshes, HUD on the hands, wrist and projected Pip-Boy | Fire the 10mm accurately at the range; read HP/AP/ammo from the hand |
| 5 Body (2026-11-05: body, feet, lean, fingers, power armor and seated done with faked controllers; the config UI moved to phase 8; stairs and slopes wait for phase 6; see HANDOFF for what is left) | FRIK port: IK body, finger poses, hide head/gloves, seated body, config UI | A full body in a mirror of a shot, feet on the floor seated and standing |
| 6 Physics (2026-11-05: rays, feet on the ground, two-hand grip, hand and weapon bodies that push loose items, a gun that stops at walls, melee that lands where it touches, grab and pull, putting things away behind the shoulder a marker on what a grip would take and weight on held things (2026-11-06), all with faked controllers) | ROCK port: hand and weapon collision, grab, distance pull, two-hand grip, melee hits, shoulder stash | Grab a can, two-hand a rifle, kill a raider with a bat by hitting them |
| 7 Reloads | VRReload/NVVR port with our own animation authority, generic by node names, LOADS-style ammo choice | The nine base box-magazine guns reload by hand; the others fall back cleanly. **Done with faked controllers** (HANDOFF, "Manual reloads"): all nine cycle, the game's six reload paths stopped, the Flamer left to the game. Open: the headset, ammo choice, a magazine that's a physics body |
| Base building (investigated 2026-11-06; the object limit removal done and tested the same day, the rest not started; `docs/BASE-BUILDING.md`) | Object limit removed by default, placement on the controller's ray, place in red and snap switches, a PALM-style wheel to flip them, workshop mode reachable from VR | Place an item past the old limit, in a wall and outside the build area with the switches on and off, in the headset |
| 8 Polish and release | OpenXR backend, single-pass stereo with Community Shaders, in-game settings including the body and hands, controller icons, left-handed mode, Windows packaging and a Nexus/GitHub release | A stranger installs it from a README and plays |

Rough effort, with the user doing all headset testing and ROCK/FRIK/CS as references: phases 1-2
are the uncertain ones (weeks); 3-4 are NVVR-shaped and known; 5-7 are ports whose size is known
(FRIK 80 files, ROCK 680 files, so ported selectively); 8 is open-ended.

## 6. Risks

| Risk | Likelihood | Mitigation |
|---|---|---|
| The render thread and command-buffer replay make "run the world twice" hard to place | medium | Community Shaders' `PreCommandBufferReplay`/`PostResetState` hooks show where per-frame GPU state is safe to change; FO4VR's own build is a map of what Bethesda changed, visible in `../fo4-vr-plus/re` |
| Screen-space effects assume one camera (TAA, SSR, SAO, lens flare, god rays) | certain | Per-eye history/state, or disable and use CS replacements; CSAH-VR's fix list |
| CPU cost of two passes in dense cells | high | Shadows and culling once, upscaling, then single-pass stereo in phase 8 |
| `hknp` is less reverse-engineered than Skyrim's `hkp` | medium | ROCK and DRS already do what we need on this engine; CommonLibF4 GPL fork has the types |
| Animation authority for weapons (the game's first-person graph fights our poses) | medium | PAPER solved this on FO4VR; FRIK's `ExternalAuthority`; worst case keep the game's reload for guns we can't manage |
| Pip-Boy/terminal/workbench camera transitions | medium | Instant transitions, the panel for the menu, screens in-world later |
| Ghidra | solved | A full analysis of the flat exe took 15 minutes with a 52 GB heap on 2026-11-05 and is in `re/ghidra`. See HANDOFF. |
| Mod compatibility: other renderer mods (ENB, upscalers, CS) hooking the same sites | medium | Register with CS's hook registry when it is present; document incompatibilities |
| Legal | low | GPL-3.0 project; no Bethesda assets or code shipped; `re/` never published; unlicensed references used for addresses only |
| Windows users | n/a | The DLL is a normal Windows F4SE plugin; the Linux/Proton host only affects how we build and test |

## 7. Testing

- Unattended runs under Proton as in NVVR: a QuickLoad-style helper plugin (port of
  `../fo4-vr-plus/mods/QuickLoad`: skip intro, load a save, run console lines, quit after N frames),
  the debug range cell idea from `WISHLIST.md`, a log the tests read, `tools/launch_fo4.sh` in the
  background and an until-loop on the log.
- Headset shots and recordings through ALVR with `/home/callum/vmshare/fnv-vr/tools/vrshot.py`
  (F10/F11) once the stereo path exists; the shot-shift stereo check from NVVR.
- Logic headers with CTest suites run under Wine; warnings as errors.
- Performance: per-stage timings and compositor timing in the log (NVVR `Perf.cpp`), with the
  flat game at eye resolution as the baseline.

## 8. Decisions (made 2026-11-04)

1. **Licence: GPL-3.0-or-later**, chosen so that code from FRIK, ROCK, PAPER, HIGGS, Community
   Shaders and the Dear-Modding CommonLibF4 fork can be ported with attribution rather than
   reimplemented. MIT pieces (High FPS Physics Fix, the MIT CommonLibF4 forks) keep their notices.
   Since FRIK and ROCK are version 3 only, the released whole is GPL-3.0; see section 2.
2. **Game versions:** 1.11.240 first; 1.10.163 later as a build option.
3. **Headset API:** OpenVR first, OpenXR before any public release.
4. **CommonLibF4 fork:** Dear-Modding/libxse (GPL) unless the phase-1 trial build under msvc-wine
   favours the LucaDotGit AV fork.
5. **Name:** NGVR (`NGVR.dll`, `NGVR.ini`).
6. **Repository:** local git from today; publishing on GitHub is a later call by the user.
