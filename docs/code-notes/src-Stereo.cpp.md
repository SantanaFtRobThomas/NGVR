# Comments from src/Stereo.cpp

Every comment taken out of `src/Stereo.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 89**, after `ID3D11Texture2D* g_eye = nullptr;`: a copy of the back buffer, shown to both eyes for now

**Line 94**, before `struct Stat { double sum = 0; std::uint64_t n = 0; void add(double v) { sum += v; ++n; } double avg() { return n ? sum / static_cast<double>(n) : 0; }`:

Timing: wall-clock per stage, averaged over the frames between two log lines.

**Line 96**, after `double g_lateWaitMs = 0;`: [VR] bLatePoseWait: this frame's wait at the world's render, added to the present's in g_tWait

**Line 97**, before `bool g_predicted = false, g_waitArmed = false, g_gBufferWaitHooked = false;`:

[VR] bWaitAtGBuffer: this frame's poses were predicted at the world's render (g_predicted), so its wait is owed at the left
eye's G-buffer, armed once the scope's render is done (g_waitArmed). g_gBufferWaitHooked: the G-buffer's site is hooked.

**Line 100**, after `double g_gBufferWaitMs = 0;`: [VR] bWaitAtGBuffer: this frame's wait at the left eye's G-buffer, out of world L, in g_tLateWait

**Line 101**, after `Stat   g_tGBufferWait;`: [VR] bWaitAtGBuffer: g_tLateWait's share made at the left eye's G-buffer

**Line 102**, after `Stat   g_tLateWait;`: [VR] bLatePoseWait: g_tWait's share made at the world's render; the rest is the present's (PostPresentHandoff)

**Line 103**, after `Stat   g_tToWorld;`: from the end of the present's wait to the world's render: the work bLatePoseWait lets run beside the GPU

**Line 104**, after `std::chrono::steady_clock::time_point g_waitEnded{};`: the end of the last present's wait

**Line 106**, before `Stat g_tCompGpu, g_tTotalGpu, g_tSubmit;`:

The runtime's own timing of each frame it timed (Headset::LastFrameTiming), each frame number once: the compositor's GPU work
shares the card with the game's, so a frame longer than the game's GPU work alone shows where the rest went.

**Line 114**, before `std::map<int, ID3D11Texture2D*> g_uiCopy;`:

A UI layer as the last frame left it, when [UI] bFreshLayers carries the layers from frame to frame.

**Line 116**, after `std::map<int, blit::MipCopy> g_uiMips;`: the same with mipmaps, which is what the eyes draw

**Line 117**, after `double g_secondBeginMs = 0;`: [Debug] bTraceStages: the second eye's DrawWorld::Begin this frame

**Line 122**, after `bool g_censusGBuffer = false;`: [Debug] bShaderCensus: the left eye's G-buffer is being drawn

**Line 126**, after `int  g_uiBindSlot = -2;`: [Debug] bTraceUiBinds: the render target slot the first bound view is (-1: not a game target)

**Line 127**, before `std::atomic<ID3D11Texture2D*> g_skipCopyOf{ nullptr };`:

[UI] bInspectNoGameCopy: the other menu's target NGVR draws onto the panel itself (set at Present for the next frame's draws), and
whether the menus' layer is bound now; while both, a draw into the layer that reads that target is the game's copy, and skipped.

**Line 132**, before `bool g_inInterface = false, g_noteBound = false, g_noteTexOk = false;`:

[Book] bNoteText: inside the game's interface calls; render target 19 bound there and the draw count then, and NGVR's copy of it
as its binding ended, the book menu's movie, a note's text (book::NoteQuad).

**Line 140**, after `bool g_layersDumpNow = false;`: this Present dumped the eyes: CarryUiLayers dumps the UI layers too, before it clears them

**Line 141**, before `ID3D11Texture2D* g_turnsTex = nullptr;`:

[UI] bMenuTurns: the menus' turns laid over each other since the last Present, in the layer's own format; a turn whose glow went
back into the layer, so its picture there is whole; this frame's turns kept so far.

**Line 147**, before `bool g_worldWatch = false;`:

[Stereo] iWorldTargetOther: while an image-space pass runs, which of iWorldTarget and iWorldTargetOther it last bound to draw
into (-1: neither yet). Its last draw goes to the other when a pass runs after the tonemap (the refraction pass, the highlight's
outline), and the game shows that one (pixel traces wpt3 to wpt5).

**Line 169**, before `bool ModelMenuOpen(const std::vector<std::string>& a_menus);`:

The target the last image-space pass finished in: iWorldTarget unless iWorldTargetOther was drawn into after it.

**Line 175**, before `if (g_worldLast == s.worldTargetOther && ModelMenuOpen(s.worldTargetOnlyMenus)) return s.worldTarget;`:

[Stereo] sWorldTargetOnlyMenus: the game draws an inspected item into the other at its flat-screen place.

**Line 181**, after `ID3D11Texture2D* g_world = nullptr;`: the back buffer right after DrawWorld::Render_PreUI, before the UI

**Line 196**, before `void LogNonFinite(ID3D11Texture2D* a_tex, std::string_view a_what)`:

[Debug] bLogNonFinite: the texels of a float colour target that are infinite or not a number, counted, with the box they lie in.
One such texel in the scene goes into image-space's blurs and comes out as a black block (play-test item 24's steps, ex9: the
tonemap read a nonzero pixel and wrote 0).

**Line 237**, before `bool DumpBmp(ID3D11Texture2D* a_tex, const std::filesystem::path& a_path, bool a_alphaOnly = false)`:

Writes an R8G8B8A8/B8G8R8A8 texture as a 24-bit BMP, through a staging copy. For looking at what the headset gets.

**Line 316**, before `REL::THook<void(RE::UI*)>* g_uiProcessHook = nullptr;`:

[Stereo] bWaitForUiJob. The UI's frame job (ID 2227547, 0x140bd54f0) calls UI::ProcessMessages (0x141a80610) at +0x5e, then the
menus' advance (0x141a81810) at +0x6a, and ends by signalling an event. The main thread waits for that event (0x140c383a5) just
before DrawWorld::Imagespace (0x140c383c2), whose interface renders read VATSMenu's parts for the target highlights
(TransferCachedShaderFXQuadsForRenderer) and the menus (UI::CustomRenderHasMenus). The left eye's Imagespace runs inside the
world render, before that wait, so it raced the job: VATSMenu's part list was spoilt and its destructor crashed as VATS
closed (gvt1b, gvt3a, gvt3b, the user's 2026-11-15). The job holds g_uiJobMutex from the first call to the end of the second;
the left eye's pass holds it around its Imagespace. Each side waits a bounded time, so neither can hang the game.

**Line 331**, after `std::atomic<std::uint32_t> g_rightOverlaps{ 0 };`: the game's own pass, after its wait for the job: the control, 0 if the game serialises

**Line 362**, before `struct EarlyPassUiGuard`:

Around an Imagespace of ours before the game's wait (the left eye's, the scope's): the job's lock taken (bWaitForUiJob), and
whether a job ran during the pass counted.

**Line 405**, after `int           g_presentsWithoutWorld = 0;`: presents in a row with no world render since the one before ([Stereo] iBlackAfterPresents)

**Line 406**, after `ID3D11Texture2D* g_post = nullptr;`: the back buffer right after DrawWorld::Imagespace (tonemapped), before the UI

**Line 408**, after `ID3D11Texture2D* g_preUi = nullptr;`: [UI] bConsoleNoWorld: the back buffer after the last image-space pass of a world render, before the UI

**Line 410**, after `std::uint64_t    g_preUiAt = 0;`: the world render it's from

**Line 415**, before `bool             g_stereoFrame = false;   // this frame is being rendered per eye`:

The finished, tonemapped world of this frame before the HUD: render target [Stereo] iWorldTarget (3 in 1.11.240,
R11G11B10_FLOAT, linear) after DrawWorld::Imagespace. The back buffer has the HUD on it by then.

**Line 417**, after `bool             g_stereoFrame = false;`: this frame is being rendered per eye

**Line 432**, before `dlss::Jitter g_eyeJitter[2]{};`:

---- what DLSS needs from each eye ------------------------------------------------------------------------

**Line 435**, after `bool g_boundsThisEye = false;`: [Debug] bMaskDepthBounds: the right eye's world, in a window masked with the depth bounds test

**Line 436**, after `bool g_boundsOn = false;`: the depth bounds test is on now

**Line 437**, after `bool g_boundsAvailable = false;`: DXVK's extension context was found

**Line 441**, after `bool g_passHooked = false;`: [Debug] bTracePasses: Dispatch is hooked

**Line 442**, after `bool g_dispatchHooked = false;`: Dispatch is hooked (bTracePasses or bAoDepthView)

**Line 443**, before `bool                      g_aoDepthViewReady = false;`:

[Stereo] bAoDepthView: while the AO's Render runs, its dispatches that read a view of g_aoDepthTex (the game's depth) at slot 0 read
g_aoDepthSwap instead; g_aoDepthSwaps counts them.

**Line 449**, after `bool g_passTrace = false;`: noting each draw and dispatch of the right eye, this frame

**Line 450**, after `const char* g_passStage = nullptr;`: the stage being drawn, for bTracePasses

**Line 453**, after `UINT g_lastDispatch[3]{};`: the group counts of the dispatch being noted

**Line 454**, after `bool g_dumpPending = false;`: the dump frame ([Debug] iDumpFrame and the like), from the world render's start to the Present that writes it

**Line 456**, before `struct NodeHistory { std::unordered_map<const RE::NiAVObject*, RE::NiTransform> last, now; };`:

[Stereo] bFirstPersonHistory. A node's update (NiAVObject::UpdateWorldData, 0x1416c8ac0 in 1.11.240: world at +0x70 copied to
previousWorld at +0xc0 first; ROCK's HeldScenePresentationPolicy.h says the same) makes what it was this frame its "last frame".
NGVR updates the first person again after the game, two or three times a frame (the skeleton under the head, the hands and gun,
the arms on the body), so by the render a moving gun's previousWorld is where it already is: its motion vectors read 0, which
DLSS takes for a gun standing still. The still Pip-Boy's read 40 px. So before each eye renders, every node in the first person gets back where
it was when that eye last drew it. A node new this frame keeps previousWorld = world: no motion.

**Line 484**, after `if (a_eye == 1) {`: the left eye's of this frame, as it drew them: anything that moves the first person between the eyes

**Line 503**, before `char* CameraEntry(const RE::NiCamera* a_camera, bool a_jitter)`:

The renderer's cache of camera data, the entry for a camera: BSGraphics::State+0x140, 0x250 each, camera at +0x238, jitter flag at +0x240.

**Line 516**, before `struct DynamicFrame`:

[Debug] iDynamicResTestMode 3: the renderer's own dynamic resolution over both eyes, DLSS taking the corner each eye drew. The
ratios as they were, put back once the right eye's picture is upscaled; each eye's viewport as its world render left it.

**Line 523**, after `std::uint32_t drawn[2][2]{};`: each eye's drawn width and height, 0 = the whole target

**Line 524**, after `bool          viewportSet = false, viewportWas = false;`: [Debug] bDynamicResViewport: told, and as it was

**Line 525**, after `float         asked = 0;`: the share of each side asked for this frame

**Line 526**, after `float         atStart[2][2]{};`: the renderer's ratios as each eye's world began

**Line 528**, after `struct { std::uint32_t w = 0, h = 0; float asked = 0; } g_dynGood[2];`: each eye's last plausible drawn size, and its ask

**Line 529**, after `int g_dynDiffer = 0;`: frames an eye drew another size than asked, for the log

**Line 530**, before `dynres::Controller g_dynCtl;`:

[DLSS] bDynamic's controller (DynamicResLogic.h), and the share of each side the eyes draw this frame through the renderer's dynamic
resolution: the controller's, or [Debug] fDynamicResTest in iDynamicResTestMode 3. 0 = the whole target, the renderer left alone.

**Line 534**, after `bool g_frameDynamic = false;`: this frame's eyes went through DLSS with the controller on: it's given the frame's time

**Line 535**, after `bool g_dynTimer = false;`: the GPU timer started for it

**Line 536**, after `bool g_frameMenuWhole = false;`: [DLSS] sDynamicWholeMenus or bDynamicWholeWithScope: the whole size this frame for that

**Line 537**, before `void FreshScreenUvs()`:

[DLSS] bDynamicFreshUvs. The image-space draws a dynamic resolution's frame through ImageSpaceManager's dynamic screen shape
(+0x38), whose texture coordinates FUN_142186110 writes as the render's ratio times 2 (from Render_PreUI at 0x1421f9f3b). The
draw uploads them once a frame: it skips while the shape's stamp (+0x174) is the frame counter (ID 2704653; 0x14221f2ca,
0x141821268). So after [Scope] bRender's picture the eyes' tonemap read 0.626 (the scope's 0.313) for 1.074 (ptZ7, ptY7 at
0.40, ptO7 without the scope: batch-1289). The upload writes one of 5 slots of its vertex buffer, one a frame (0x1438e13c4),
no-overwrite, so a second this frame would change what the scope's still queued draws read: a discard first leaves them theirs.

**Line 550**, before `if (!holder || *reinterpret_cast<std::uint32_t*>(holder + 0x44) > 0) return;`:

The game waits on +0x28's event while +0x44 counts a pending creation (0x141821288).

**Line 564**, before `float FrameRatioAndRung(const Settings& a_s, bool a_dlss, bool a_scopeRendered, int& a_rung);`:

The renderer's ratio for this frame's eyes, a share of each side of their targets: [DLSS] bDynamic's, or the share [DLSS] sMode and
fRenderFraction ask live under the size the targets were made at (fRenderFractionMax). 0 = their whole size, the game's own path.

**Line 574**, before `float FrameRatioAndRung(const Settings& a_s, bool a_dlss, bool a_scopeRendered, int& a_rung)`:

a_rung: [DLSS] bDynamic's ladder for this frame (dlss::SetRung), 0 unless the controller's share asks for another.

**Line 581**, before `const bool corner = a_s.dlssDynamic || a_s.dynamicResTestMode == 3 || share < top - 1e-4f;`:

A corner of the targets this frame, unless one of these below takes it to their whole size.

**Line 583**, before `const int wholeRung = corner ? dlss::WholeRung() : 0;`:

A guard below draws the targets' whole size, at the frame's mode where it takes that, else at Quality's rung (a live
UltraPerformance on larger targets). No mode takes targets under half the eye: the corner stays then.

**Line 591**, after `const auto ratioFor = [&](float a_share) {`: the renderer's ratio drawing that share of the eye, in whole pixels

**Line 598**, before `if (guarded && ModelMenuOpen(a_s.dlssDynamicWholeMenus)) {`:

[DLSS] sDynamicWholeMenus: a container's item drew small in the top left of its menu under the dynamic viewport (ctH0,
ctN1, ctN4, ctN5; ctH1 with the list, as at the whole size), and the Pip-Boy INV's (piH1; piD1 with it). The whole size
while one's open.

**Line 607**, before `if (guarded && a_scopeRendered && a_s.dlssDynamicWholeWithScope) {`:

[DLSS] bDynamicWholeWithScope: [Scope] bRender's picture renders first in the frame at its own ratio, and eyes drawn at a
ratio after it came out zoomed into their top left by their ratio over the scope's (scH1, scH3, scR1, scR3: batches 1212
to 1215), whatever theirs. Not in the renderer's state, the world camera or the render target manager (batches 1216, 1217).

**Line 623**, after `if (a_s.dlssDynamic) {`: the controller's ratio is a share of what sMode and fRenderFraction ask

**Line 630**, after `const bool wasUltra = g_dynCtl.AtUltra();`: on the last ask's tuning

**Line 631**, before `g_dynCtl.t.floor = std::max(a_s.dlssDynamicMin, std::max(dlss::MinDrawnShare(), dlss::SharesOf(mode).lo) / asked);`:

The floor: the mode's own least share as well as DLSS's last report of it, which a new mode's evaluate gives a frame late
and the ultra rung's never (Quality to DLAA there kept Quality's half, and its third).

**Line 634**, before `g_dynCtl.t.ultra = a_s.dlssDynamicUltra && asked > 0.34f ? (1.0f / 3.0f) / asked : 0.0f;`:

[DLSS] bDynamicUltra: UltraPerformance's third, a rung under the floor

**Line 636**, before `g_dynCtl.t.modelBelow = a_s.dlssDynamicModelBelow > 0 ? a_s.dlssDynamicModelBelow / asked : 0.0f;`:

[DLSS] fDynamicModelBelow: sDynamicLowModel under it

**Line 658**, before `void DynamicStep(double a_frameMs, Headset* a_hs)`:

Once a frame at its present, for a frame the controller ran in.

**Line 684**, before `waitlogic::Governor g_waitGov;`:

[VR] bWaitWhenLate: whether this frame's wait is made at the left eye's G-buffer (WaitLogic.h), judged at each present

**Line 686**, after `bool g_frameWaitJudged = false;`: this frame drew the world with the governor deciding its wait: it's given the frame's time

**Line 687**, after `int  g_waitPresentsAway = 0;`: presents since the governor's last frame: a load's run of them is a new place

**Line 688**, before `bool   g_meterWorld = false;`:

[PerfMeter]: this frame drew the world in stereo, and where its pose wait was made (0 none, 1 the world's render, 2 the G-buffer)

**Line 691**, after `double g_meterWaitMs = 0;`: the render thread's waits for the headset this frame

**Line 703**, before `void WaitStep(double a_frameMs, Headset* a_hs)`:

Once a frame at its present, for a frame the governor decided.

**Line 753**, before `if (auto* const main = MainDepthTexture(); main && g_dynFrame.asked > 0) {`:

Another size than asked (seen at the fake head's steps, mvH0: 1105x1205 for 1049x1143): logged with the renderer's ratios.

**Line 758**, before `auto& good = g_dynGood[a_eye];`:

[DLSS] bDynamicDrawnFallback: a viewport well under the ask is a later pass's, not the world's: about 3 s after a load,
now and then, 16x1 for 17 frames and each evaluate failed (piH0, batch-1219). The last good size at this ask.

**Line 786**, before `void PrepareDynamicEye(const Settings& a_s, int a_eye)`:

Before each eye's world render in mode 3: the renderer's state as the eye starts (logged for the first frames), and with
[Debug] bDynamicResViewport its dynamic viewport made the default.

**Line 814**, before `void SetEyeJitter(int a_eye, std::uint32_t a_width, std::uint32_t a_height)`:

The sample's place in the pixel for this eye's next frame, into the renderer's state: FUN_14182d750 adds it to the projection.

**Line 827**, before `void LogDepthStats(const char* a_what, int a_eye, ID3D11Texture2D* a_tex)`:

[Debug] bDumpDepth at the dump frame: what a depth texture holds, for checking the one DLSS is given.

**Line 846**, before `auto* const manager = RE::BSGraphics::RenderTargetManager::GetSingleton();`:

[DLSS] iDepthTarget is a logical ID, looked up each frame; the platform slot it maps to isn't the same number (kMain, 1, is
slot 2 in 1.11.240, and slot 1 holds a target that's empty by then).

**Line 862**, before `static thread_local float proj[16];`:

ViewData's fields from BSGraphics.h, already in Streamline's order: logged, the projection's rows end (0 0 -3 0) and
(x y 1 1), so they're row major for row vectors, depth 0 at the near plane and 1 at infinity. The projection carries
the jitter in that third row, and Streamline wants it without.

**Line 878**, after `std::memcpy(&f.nearZ, reinterpret_cast<const char*>(&camera->viewFrustum) + 0x10, sizeof(float));`: NiFrustum's near and far, which <windows.h> makes macros of

**Line 881**, before `const auto* const posNow = reinterpret_cast<const float*>(e + 0x21c);`:

A jump in the camera means a load or a teleport: the history is of somewhere else. BSGraphics' current and previous position.

**Line 897**, after `DumpBmp(a_colour, DumpDir() / std::format("eye{}-dlss-in.bmp", a_eye));`: DLSS's input, the drawn corner in its top left

**Line 899**, after `LogDepthStats("platform slot 1", a_eye, reinterpret_cast<ID3D11Texture2D*>(rd->depthStencilTargets[1].texture));`: what it was given before 1.11.240's mapping was found

**Line 904**, before `bool ReadDepth(ID3D11Texture2D* a_tex, std::vector<float>& a_out, D3D11_TEXTURE2D_DESC& a_desc)`:

A depth target's contents as floats, row by row from the top, through a staging copy. False for a format it doesn't read.

**Line 933**, before `void DumpEyeForWarp(int a_eye, ID3D11Texture2D* a_colour)`:

[Debug] bDumpDepth, at the dump frame: the eye's colour before the HUD (eyeN-colour.bmp), the main depth target (eyeN-depth.raw:
"NGZ1", width, height and DXGI format as uint32, then a float per pixel, row by row from the top, 0 at the near plane) and the
camera (eyeN-camera.txt). For tools/warpeye.py, which builds one eye from the other to see what a depth warp would get wrong.
It also logs what every depth target of the eye's size holds, to show which one has the world's depth at this point.

**Line 973**, before `std::ofstream t(dir / std::format("eye{}-camera.txt", a_eye));`:

The renderer's camera entry, as EvaluateDlss reads it: the projection (row vectors, 0 at the near plane, 1 at infinity),
the view-projection with no translation, and the 12 floats from +0x210, which hold the eye's position.

**Line 991**, before `const int motionSlot = GetSettings().dlssMotionTarget;`:

The motion vectors ([DLSS] iMotionTarget) as they are now, after any borrowing composed into them (eyeN-motion.raw: "NGM1", width,
height and DXGI format as uint32, then each pixel's bytes as stored, row by row from the top). For tools/mvcheck.py.

**Line 1012**, before `void LogRenderers()`:

[Debug] bLogRenderers: the named UI renderers' targets and modes, a line for each when any of it changes (at most 60).

**Line 1045**, after `if (gputimer::PassTracing() && !g_passTrace) g_passStage = nullptr;`: the image-space labels end here

**Line 1049**, after `if (a_eyeIndex == 1) RestoreDynamicFrame();`: [Debug] iDynamicResTestMode 3: both eyes drawn and upscaled

**Line 1060**, before `D3D11_TEXTURE2D_DESC d = b;`:

SteamVR refuses R11G11B10_FLOAT (error 105), so the eye is RGBA8 and the blit encodes sRGB on the way.

**Line 1068**, before `const float grey = g_stereoFrame ? DeathGrey() : 0.0f;`:

[Camera] fDeathGreySeconds: the world in grey once the player's dead, darker by fDeathGreyBrightness, eased in.

**Line 1071**, before `const bool edgeAa = g_stereoFrame && GetSettings().edgeAntialias && !dlss::Ready();`:

[Stereo] bEdgeAntialias: only while nothing else antialiases the eye (DLSS off or given up).

**Line 1077**, after `if (a_valid && g_stereoFrame) DrawNoteOnEye(a_dst, a_eyeIndex);`: [Book] bNoteText

**Line 1079**, before `if (const float fade = armorspeed::FadeAlpha(); a_valid && g_stereoFrame && fade > 0.0f) {`:

[Camera] fPowerArmorFadeSeconds: black over the eye through the way into or out of power armor.

**Line 1088**, after `std::atomic<bool> g_firstInWorldNow{ false };`: what the game was last told for the first person's depth ([Stereo] bFirstPersonInWorld)

**Line 1090**, before `sight::EyeDepth EyeDepthNow(int a_eyeIndex)`:

The eye's depth as the game left it after this eye's world, which is still in the main depth target here, for the laser
sight ([Sight] bDepthTest): its view and the world projection's two terms that give the distance.

**Line 1120**, before `ID3D11Texture2D* g_keptDepth[2]{};`:

[Workshop] bPointerBeamDepth: each eye's depth as its world left it. In workshop mode the game clears the main depth after the
world and before image space (wpt2: kMain held the ground's depth to the world's end, then the next draw found 1.0 and stencil
0, and DLSS and the depth dump read 1.0 everywhere), so the placing beam reads this copy instead.

**Line 1158**, before `bool DlssTakesKeptDepth() { return GetSettings().dlssWorkshopDepth && workshop::InMode() && dlss::Ready(); }`:

[DLSS] bWorkshopDepth: in workshop mode DLSS is given each eye's depth as its world left it. The game clears kMain there
between the world and image space (wpt2) in its own pass, the right eye's: DLSS read it at 1.0 everywhere, as if that eye's
whole view were sky, and its history smeared as the player moved, in the right eye only (30b's 22:30 F10s). wsm11 (off): the
left eye's depth 29.6% at 1.0, the right's 100%; wsm12 (on): 30.3% and 30.8%, and wsm18 the same with [Workshop]
bPointerBeamDepth and [Sight] bWorldEndDepth off. The sky motion pass ([DLSS] bSkyCameraMotion) reads it too, so at 1.0 it would have given every
pixel the camera's motion (inferred: the motion dumps read 0).

**Line 1176**, before `const bool keep = !s.sightWorldEndDepthArmorOnly || RE::PowerArmor::PlayerInPowerArmor();`:

[Sight] bWorldEndDepthOnlyInArmor: the 3D interface that draws into the depth after the world is the power armor's (pbk4);
out of it the depth holds the world still (pbk6), and the copy is 0.3 ms of GPU a frame at the headset's size (sxd1, sxf1).

**Line 1187**, before `sight::EyeDepth EyeDepthKept(int a_eyeIndex)`:

The eye's depth for the placing beam: the copy from the world's end when one was kept this frame, else as EyeDepthNow.

**Line 1195**, before `void CompositeUI(ID3D11Texture2D* a_eye, int a_eyeIndex)`:

The Scaleform layers ([UI] iHudLayers, 17 and 18 in 1.11.240: HUD on black with alpha, laid out for the
window) alpha-blended into a rectangle on the eye: fHudScale of the eye's width, centred on where a point
fHudDepth metres straight ahead lands in that eye, plus offsets. Centring it on the image instead made the eyes
diverge by 8.6 degrees on the Quest 2, whose eye images are asymmetric: the HUD was double in the headset.

**Line 1209**, before `float vw = 0, vh = 0;`:

The game draws the UI into the top-left window-sized part of the layer (BSScaleformManager::InitMovieViewport
sizes the viewport from the screen size), whatever the layer's own size. Measured on a 1600x1600 layer:
the HUD's bounds ended at x 791, y 683 for a 1280x720 window.

**Line 1236**, after `sight::Draw(g_context, a_eye, a_eyeIndex, g_renderFrame, GetSettings().sightWorldEndDepth ? EyeDepthKept(a_eyeIndex) : EyeDepthNow(a_eyeIndex));`: [Sight] bWorldEndDepth

**Line 1239**, after `menu::DrawMarkerLabel(g_context, a_eye, a_eyeIndex, g_renderFrame);`: [QuestMarkers] bPlayerMarkerLabel

**Line 1244**, after `menu::DrawPerfMeter(g_context, a_eye, a_eyeIndex, g_renderFrame);`: [PerfMeter]

**Line 1247**, before `bool ModelMenuOpen(const std::vector<std::string>& a_menus)`:

The game never clears its UI layers. Each widget clears its own rectangle, draws there, and that rectangle goes to the back buffer,
so the window is right, but a layer keeps whatever closed or moved away: a pause menu stays in it for good, over the world if
the eyes take the layer whole. The layer as this frame made it goes to a copy for the eyes of the next frame, which take
the UI before the game draws that frame's, and is cleared, so it holds next frame's widgets alone. Seen in the dumps with stereo
on and off: the same stale pixels.
[UI] sModelLayerMenus: one of these menus is open, so its 3D models go into the eyes.

**Line 1264**, before `std::uint64_t g_targetBoundAt[101]{};`:

[UI] bInspectLayerWhenDrawn: the Present count at each game render target's last bind as a target, for the item targets. A menu
with no item to show leaves its target alone, holding the last item drawn there (cmda: a container's pistol over an empty barter).

**Line 1289**, before `const bool drawn = g_targetBoundAt[a_slot] && g_frames - g_targetBoundAt[a_slot] <= 2;`:

Its binds this frame come before this frame's Present counts it: one behind is this frame's.

**Line 1300**, before `int OtherDrawn(const char* a_menu, int a_own)`:

[UI] bInspectLayerOtherDrawn: another of sInspectLayerMenus' targets than a_own that the game drew into this frame, -1 for none.
ExamineMenu shows a magazine or bobblehead picked up in 45, the container's, not the bench's 25 (zbkC's rt45, the whole comic).

**Line 1319**, before `int InspectLayerOpen(bool& a_other)`:

[UI] sInspectLayerMenus: the render target of the first of them that's open, its own ("Menu:target") or iInspectLayer; -1 if
none is open, or with bInspectLayerWhenDrawn, if the game didn't draw into that target this frame (nor, with
bInspectLayerOtherDrawn, into another of the list's, which sets a_other).

**Line 1343**, before `void ConsoleOver(ID3D11Texture2D* a_flat, ID3D11Texture2D* a_layer)`:

[UI] bConsoleFromScreen: the console isn't drawn with the menus (its menu lacks kCustomRendering, con3) but straight onto the
flat screen, where it is by Present (con8's present.bmp): its part of that, opaque, over a_layer, the menus' layer the panel shows.

**Line 1357**, before `const bool toldApart = s.consoleNoWorld && g_preUiValid && g_preUiAt == g_worldFrames;`:

[UI] bConsoleNoWorld: only where the flat screen differs from itself before the UI, this world render's

**Line 1368**, before `void KeepTurn(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_tex, ID3D11RenderTargetView* a_rtv)`:

[UI] bMenuTurns: the menus' layer, a_tex, as a menu's turn left it, laid over the turns before it, then blanked for the next.
Each turn starts by blanking its own rectangles there; nothing else of the game reads the layer once that turn has gone to the
flat screen.

**Line 1380**, before `if (!g_turnsTex || !blit::DrawPremultipliedOver(a_ctx, a_tex, g_turnsTex)) return;`:

The layer's colour already carries its alpha: Scaleform blends onto a cleared rectangle, and the HUD's glow is colour with
none (mtv1: kept as straight alpha, the compass lost its glow).

**Line 1387**, before `void MenuTurnBind(ID3D11DeviceContext* a_ctx, UINT a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv)`:

At each OMSetRenderTargets, before the game's: the menus' layer bound without a depth target is a turn's glow going back in, after
which its picture is whole; bound with one, the next turn starts.

**Line 1415**, before `struct OwnImage { ID3D11Texture2D* tex = nullptr; std::uint64_t at = 0; int said = 0; std::uint64_t draws = 0; int held = 0; int heldSaid = 0; };`:

[UI] sOwnImageMenus: each named menu's own picture, and the Present count it was kept at. The game draws the menus' movies one
after another into the menus' layer in one turn (bTraceUiBinds, own4 and own6: the workshop's 15 draws, then the tutorial box's,
between one bind of the layer and the next), each by 2287380 (0x141b19a20: the menu's movie's display handle to the Scaleform renderer),
which 2284760 (0x141a81f20) calls for each menu on the stack that draws there, at +0x105. Around a named menu's call, the layer as
the menus before it left it is set aside and the layer cleared, so the menu draws onto nothing; that is its own picture, and the
layer is then put back with it over what was set aside, as it would have been. Scaleform blends colour by its alpha and alpha by
one onto the layer, so a picture drawn onto nothing carries its alpha in its colour, and one laid over another by
DrawPremultipliedOver is the two drawn in turn (bMenuTurns, mtv0 and mtv2: within 1 of 255).

**Line 1426**, after `ID3D11Texture2D* g_ownBelow = nullptr;`: the menus' layer as the menus before the named one left it

**Line 1427**, after `ID3D11Texture2D* g_ownSpare = nullptr;`: where its picture goes over its background quads

**Line 1438**, before `int BackgroundQuads(RE::IMenu* a_menu, ID3D11Texture2D*& a_pic, const D3D11_VIEWPORT& a_vp)`:

The menu's background quads (GameMenuBase's cachedBackgroundFXInfos with kBackgroundQuad, fractions of its movie's viewport) filled
with their own colour under its own picture, as FO4VR shows a box: a script's box (0.016 0.22 0.018, alpha 1, logged in own8) with
its middle (4 57 5) through (fvui1's db_0). The flat game lays that colour over the world see-through, later, by its last pass
over the menus' quads (own14's flat frame), so the layer has none of it (own9: the workshop's tutorial box only its own black at
0.9 alpha). a_vp: the viewport its
movie drew in. Returns how many there were.

**Line 1474**, before `struct GameReticleImage`:

[Scope] bGameReticle: NGVR's reticle menu (GameReticle.cpp) draws with the HUD's renderer, onto nothing, and its picture is
kept apart: a square round its movie's middle, as tall as the movie (ScopeMenu.swf's stage is 1280 by 720, NoBorder), with
mipmaps for the scope's small picture. The target is then put back as the menus before it left it, so nothing of it shows on
the HUD's overlay, a panel or the flat window. A target NGVR can't copy, it isn't drawn into (the call's result is unused,
0x141a82025).
The game may draw the menu twice a Present, the first draw empty (gew8, gew9: from about 8 s into a run, the same target,
thread and flag), and a change of frame reaches the drawing a draw or more late (gov7). So the picture is the largest of
each channel over the draws after a change, the first kSkip of them left out: an empty draw adds nothing. The movie stands
still on its frame, so after kKeep draws it isn't drawn again until the frame changes.

**Line 1485**, after `ID3D11Texture2D*          tex = nullptr;`: the picture, with mipmaps

**Line 1487**, after `ID3D11Texture2D*          crop = nullptr;`: one draw's square

**Line 1488**, after `std::uint64_t             seen = 0;`: the Present count the game last asked the menu to draw at

**Line 1489**, after `int                       frame = -1;`: the overlay's frame drawn since the last change

**Line 1490**, after `int                       draws = 0;`: draws of it since

**Line 1491**, after `int                       kept = 0;`: of those, in the picture

**Line 1493**, after `std::uint32_t             dumped = 0;`: [Debug] bDumpGameReticles: the frames kept as bmp, a bit each

**Line 1497**, after `ID3D11Texture2D* g_reticleBelow = nullptr;`: the target as the menus before NGVR's reticle menu left it

**Line 1514**, before `double MeanAlpha(ID3D11Texture2D* a_tex)`:

[Debug] bDumpGameReticles: the picture's alpha, its mean, read back (a stall: dumping only).

**Line 1542**, after `if (g.tex && g.kept >= kKeep) return 0;`: still on its frame: the picture stands

**Line 1564**, after `g_context->RSGetViewports(&viewports, &vp);`: the movie's, as it drew

**Line 1577**, after `td.MipLevels = 0;`: all of them

**Line 1610**, before `if (auto* const one = CloneLike(g.tex, 0, D3D11_USAGE_DEFAULT, 0)) {`:

Its first mip in a texture of one: DumpBmp's CopyResource needs the same mips (gew10's were empty).

**Line 1624**, before `ID3D11ShaderResourceView* GameReticlePicture(int a_frame)`:

[Scope] bGameReticle: the overlay's picture of a_frame, once settled, while the game still asks for the menu (this frame or the last).

**Line 1650**, before `if (which < 0 || !layerRtv || bound != layerRtv || !blit::Init(g_device) || !EnsureLike(g_ownBelow, layer) || !EnsureLike(o.tex, layer)) {`:

Only into the menus' layer: a menu drawn anywhere else (an offscreen renderer's) is left as it is.

**Line 1667**, after `g_context->RSGetViewports(&viewports, &vp);`: the movie's, as it drew

**Line 1668**, before `const bool hold = s.ownImageHoldFrames > 0 && o.draws > 2 && drawn * 2 < o.draws && o.at + 1 >= g_frames && o.held < s.ownImageHoldFrames;`:

[UI] iOwnImageHoldFrames: a draw cut short, under half the draws of the last picture kept (this frame or the one before), keeps
that picture. As a hint's text changes the sleep menu draws 1 of its 7 here (bed20: 1 draw in each frame of a hover change, 7
or 8 in the others), so its own picture was its lines alone and the small panel's text blinked out (bed16 to bed18, six of six
hover changes); the window had it all, so the rest is drawn elsewhere in that frame (inferred). A script's box is drawn here
twice a frame, 0 draws then 4 (mbx5): the first is held, the second kept, each frame. Never more than that many in a row: a
menu that's really drawn with less shows so.

**Line 1687**, after `if (static int s_dumped = 0; s.dumpTargets && s.traceMenuDisplay && g_uiBindTrace && s_dumped < 2) {`: [Debug] the layer under the menu, as the game drew it

**Line 1719**, before `ID3D11Texture2D* OwnImageFor(std::string_view a_menu)`:

[UI] sOwnImageMenus: the named menu's own picture, if one was kept this frame or the last.

**Line 1731**, before `void FinishTurns()`:

[UI] bMenuTurns, first thing at Present, before anything reads the menus' layer: with menus kept from this frame's earlier turns,
the last turn over them, and all of them copied back into the layer as they are. The next frame's turns start from nothing.

**Line 1745**, after `const bool done = g_turnsKept > 0;`: the last turn kept too

**Line 1777**, before `if (auto* models = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[s.modelLayer].texture)) {`:

The models are drawn across the whole of their target, which is stretched over the whole layer, as the flat screen has it,
and shown only inside sModelLayerRegion, as the flat screen clips them to the workshop row's brackets.

**Line 1818**, before `ID3D11Texture2D* g_eyeTex[2]{};`:

---- true stereo: the world rendered once per eye ----------------------------------------------------------

**Line 1825**, before `struct KeptGroup { std::byte* br = nullptr; bool was = false; };`:

[Debug] bKeepLeftLists (lever 1's spike): the batch renderers clear each list of passes as they draw it when their
autoClearPasses (BSBatchRenderer +0x350) is set (FUN_14221f620 zeroes the list's head after drawing it, FUN_142220ac0 a
geometry group's). With it off through the left eye's draw, its lists stay for the right eye to draw again, if the right eye
doesn't cull and accumulate its own (sSkipStage). The two accumulators are at 0x143e622a8 and 0x143e622b0 (MainAccum's head
clears both), each with its batch renderer at +0xC8. Reading the geometry groups off the batch renderer's +0x358 as CommonLibF4 lays
them out crashed (lvk1 to lvk3), so only the two batch renderers are set; that alone left the lists emptied (lvk4 to lvk6),
and with the groups' own (KeepGroup) the game hangs at the right eye's first frame (lvk7 to lvk9), likely a pass the right
eye accumulates again being linked into a list that still holds it.

**Line 1846**, before `for (auto& kept : g_keptGroups) {`:

And the geometry groups' own batch renderers (each made with its own flag, 0x142220a7d), as the left eye's draw met them.

**Line 1856**, before `void KeepGroup(std::uint64_t a_accum, std::int64_t a_index)`:

A geometry group's batch renderer (the accumulator's +0x420 + index * 8, then its first word), its flag off for the left eye.

**Line 1872**, before `std::uint64_t g_isDraws[3][3]{};   // [eye][the pass, interface 0, interface 1]`:

[Debug] bLogImagespace with bTraceStages (which counts the draws): each eye's image-space pass's draws, and the two interface calls' within it.

**Line 1875**, after `bool g_maskHooked = false;`: [Debug] fMaskRightEye: ClearDepthStencilView is hooked

**Line 1876**, after `bool g_borrowReady = false;`: [Stereo] bBorrowRightEye: the shaders are made and ClearDepthStencilView is hooked

**Line 1877**, after `bool g_borrowThisEye = false;`: the right eye's world render, borrowing from the left eye

**Line 1878**, before `int g_eyeWorld = -1;`:

[Stereo] bBorrowBeforeForward: the eye whose world render is running (0, 1; -1 outside both), how often each reached the game's
forward stage, and whether this frame's left eye was kept before it and the right eye composed before its own.

**Line 1885**, before `void PixelTraceBegin(int a_eye)`:

[Debug] sPixelTrace: the eye's size is the main depth's, so only targets that size are watched.

**Line 1899**, before `ID3D11Texture2D* HighlightMask(RE::BSGraphics::RendererData* a_rd)`:

[Stereo] bBorrowHighlight: the mask the game's VATS and workshop highlight draws what it lights into, at the end of each eye's world
render, and its image-space outline reads. Null with the setting off.

**Line 1917**, before `borrow::Camera EyeCamera()`:

The renderer's cache entry for the world camera as the eye being drawn has it: the one with the jitter, which EvaluateDlss
reads, else the other. Pointers into the cache, good until the next eye.

**Line 1925**, before `return { reinterpret_cast<const float*>(e + 0x110), reinterpret_cast<const float*>(e + 0x90), reinterpret_cast<const float*>(e + 0x210),`:

+0x150 and +0x21c: this frame's view-projection and position for the motion vectors; +0x190 and +0x228: the eye's own last
frame's, which HookedShiftCameras keeps per eye.

**Line 1931**, after `bool g_maskThisEye = false;`: the right eye's world render, in a masked window

**Line 1932**, after `int g_maskClears = 0;`: clears of the main depth seen in this eye

**Line 1934**, after `RE::NiTransform  g_headLocal;`: the camera root's transform before the eyes were applied

**Line 1936**, after `float            g_headFirstPerson[3]{};`: the first-person camera's position before the eyes were applied

**Line 1937**, after `bool             g_scopeRendered = false;`: the scope's world render ran this frame, before the left eye's

**Line 1939**, before `float* FirstPersonCameraPosition() { return reinterpret_cast<float*>(REL::ID{ 2712911 }.address()); }`:

DrawWorld::Move1stPersonToOrigin (2318293) draws the arms and the weapon in their own space near the world origin,
from a camera that shares the world camera's rotation and frustum but takes its position from these three floats.

**Line 1943**, before `struct PauseTrace`:

[Debug] iTraceAfterPause: the world renders after the game unpauses (the Pip-Boy closing, say), a line each, to catch the hands
drawn somewhere else for a moment. Two ways that could happen: the hands not placed that frame, or placed and then moved again before
the eyes draw them. The game sets the first-person camera's floats in Main::OnIdle (ID 2228974, 0x140c3910e) from the first-person
state's position before the render, and ApplyEye replaces them with the head the hands were placed from, or keeps the game's when
they weren't. Its other writer, 0x1401dbdb0, is a static initializer.

**Line 1967**, before `void LogTree(RE::NiAVObject* a_obj, int a_depth)`:

[Debug] bDumpFirstPersonTree: the first-person skeleton, a line per node.

**Line 1983**, before `void LogLights(RE::NiAVObject* a_obj, const char* a_tree, int a_depth = 0)`:

[Debug] bDumpLights: each light node under a_obj, with the names of its parents, where it is and which way its axes point.

**Line 2000**, after `math::Mat3 RowsToMat(const RE::NiMatrix3& m)`: NiMatrix3 rows are the local axes: transpose into column form

**Line 2007**, before `bool& GameFovSetsFrustum()`:

While this is set the game rebuilds the world camera's frustum from its FOV setting and the screen's aspect:
once in DrawWorld::Begin and twice in Render_PreUI, just before the renderer makes its matrices. A frustum
written beforehand is gone by then. Clear, the camera keeps what it was given and the first-person camera
copies it from there. Put back after the eye renders; nothing else sets it again until the game's settings do.

**Line 2017**, before `namespace culltrace`:

[Debug] bTraceCull. FUN_1417fe9e0 (Address Library 2276370) takes a camera and builds cull planes from its frustum at +0x160 and its
world transform at +0x70; the main loop's cull functions 2317489 and 2317490 call it from these seven places (re/text.asm). Also
sampled: the camera between renders, after ApplyEye(-1), as the frame's render starts, after the game's own Begin, and the camera the sun's
cascades are fitted to (slot 14 of BSShadowDirectionalLight).

**Line 2067**, before `void RenderStarts()`:

At the start of each world render, before NGVR moves the camera.

**Line 2115**, before `void PutWholeView(RE::NiCamera* a_cam)`:

Between renders the game culls what's in the cells from the camera's frustum (the main loop's cull and the worker jobs read it straight off the camera),
and everything it drops is gone from both eyes. So it holds all they can see. With the game's own, about 80 by 50 degrees, looking up by 25 lost the ground.
Near and far stay as the game set them.

**Line 2132**, before `REL::THook<void(void*, float, void*, void*, bool)>* g_idleFovHooks[2]{};`:

While a menu pauses the game, Main::OnIdle (2228917) takes a path that sets the camera's FOV every frame outside VATS: FUN_1421c8cc0 (2317601) on
the world root (Address Library 2698065), called at 0x140c3408c and 0x140c34531 (re/text.asm). That rebuilds the whole frustum from the game's FOV,
and the same path then culls the cells (0x140c345f7) from it. [Debug] bTraceCull with the Pip-Boy open: the cull read the game's 0.472 every frame
while the camera held the whole view between renders, and the ground went below 25 degrees, as before bCullWholeView. So the whole view goes back on.

**Line 2158**, before `REL::THook<void(bool)>* g_firstInWorldHook = nullptr;`:

[Stereo] bFirstPersonInWorld (play-test items 9 and 10: the hands and weapons drawn in front of everything). DrawWorld::Begin
(2318286, 0x1421f0ac0) shares the depth range out by a flag (2712889, 0x143e62250). Clear, the first-person pass gets 0 to 0.01
(4784622 is set to the constant 0.01 at 4585284) and the world 0.01 to 1 (2712859 to the same), so the arms and the weapon are
over everything; set, the first person gets 0 to 1.0 (4585305) and the world 0 to 1, and the render (0x1421f3271) gives the
first-person camera the world camera's frustum, near plane and all, after Move1stPersonToOrigin set its near to 1. The constants
were read from the exe; the log below has what Begin made of them. Main::OnIdle (2228974) sets the flag each frame by calling
2318348 at +0x448 with what it read from the player's behaviour graph (variable 0x11 by a virtual call, which the game's static
list of graph variable names calls bRenderFirstPersonInWorld: inferred, not traced). The setting passes 1 there instead.

**Line 2172**, before `static int s_game = -1;`:

A line when the game's own value or what Begin last made of it changes: the first person's range, then the world's.

**Line 2206**, before `void ApplyEye(int a_eye)`:

Moves the camera root to the eye (the headset's eye-to-head offset, in the root's own axes) and sets the
NiCamera's frustum to the eye's projection. a_eye < 0 restores the head.

**Line 2254**, before `{`:

The same offset in the first-person space, or the hands and the gun have no depth at all. With the hands on the controllers, the head
is what they're placed from, so the first-person camera starts there and not at the game's own place for it.

**Line 2266**, before `nicam->viewFrustum = g_headFrustum;`:

NiFrustum: left/bottom negative, right/top positive, at distance 1.

**Line 2279**, before `void CameraPlaced(RE::NiAVObject* a_root, RE::NiCamera* a_nicam, int a_eye)`:

After the camera root's been given a place and the world camera a frustum: the tree updated, and what DrawWorld::Begin set for the
head once a frame set again for this camera. a_eye 0 and 1 are the eyes, 2 the scope's render, below 0 the head.

**Line 2285**, after `if (a_eye == 0) WatchRenderCamera(a_root);`: [Debug] bLogCamera

**Line 2286**, before `if (GetSettings().skyOnEye) {`:

The sky is a small dome, its clouds 300 to 600 units out, that looks infinitely far away only because it's kept on the camera. DrawWorld::Begin does that once a
frame, at the head. Left there, each eye sees it from a little to one side, and the clouds sit about 4 metres away, following your head around.

**Line 2292**, after `skyData.camera = a_nicam;`: as Begin has it

**Line 2295**, before `static RE::NiPoint3 s_lastEye[2]{};`:

That move reads as motion: the objects' previousWorld is now the other eye's, which puts the distance
between the eyes in the sky's motion vectors. So: where this eye saw them on its last frame.

**Line 2307**, before `if (GetSettings().cullPerEye && REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {`:

DrawWorld::Begin gave the culling processes the head's frustum once per frame; each eye needs its own, or
the wider headset view loses objects at its edges. 1.11.240 only until the globals have IDs.

**Line 2310**, after `for (auto off : { std::uintptr_t{ 0x3e622a8 }, std::uintptr_t{ 0x3e622b0 } }) {`: Address Library 2712909, 2712910

**Line 2314**, before `if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {`:

[Stereo] bFirstPersonOwnFrustum. With the first person in the world's depth range (the flag 2712889, bFirstPersonInWorld), the
render gives the first-person camera (0x143e622d0) the world camera's frustum (0x1421f3271, NiCamera::SetViewFrustum), but
only after MainAccum has culled the arms and the gun from that camera (FUN_1421f1fd0, the culler 0x142f97f20). So each render
culled them with the frustum of the render before it: the left eye with the scope's, a few degrees wide, which dropped the
gun from the scoped eye unless it crossed that narrow view (psr7). Given here, before the render, each culls with its own.
With the flag clear (bFirstPersonInWorld 0, the default) the render gives it the same sides with the first person's own near
plane instead (0x1421f2bd0, called at 0x1421f317e), after the cull too, and the scoped eye lost the gun the same way (psr29):
given here with the near plane it kept from the render before.

**Line 2326**, before `static int s_said = 0;`:

The first three left eyes after a scope's render, given or not: the frustum the cull would have had.

**Line 2345**, before `constexpr std::uintptr_t kLightCullers[]{ 0x3e622a8, 0x3e622b0 };`:

[Stereo] bRightEyeLights. Every render, MainAccum runs precull's pass (FUN_1421ae5d0), which ends in FUN_1421af1b0: for each light
registered with precull (FUN_1421add90, at load) it calls FUN_14051d0b0 with whether the light's in what precull found visible,
and that sets light+0x17c, which makes the light update (FUN_1421fd330) cull the light. On the right eye's pass every light came
out hidden, with the same 184 visible IDs in the list: at the Vault 81 entry 0 of 100 lights lit, against 54 in the left eye, so
the right eye's cave was dark. Precull's visibility depends on where the camera stands, and
the eyes stand 64 mm apart, so the right eye's pass skips the callbacks (the tail jump at 0x1421aeaa4) and the left eye's
visibility stands. The set the pass filled is cleared by the next left eye's pass. Why the right eye's pass hides them isn't known.
The culling processes the light update tests against (Address Library 2712909, 2712910), for [Debug] bTraceStages's light log.

**Line 2354**, after `constexpr std::size_t kCullPlanesAt = 0x3c;`: NiCullingProcess::planes (CommonLibF4 RE/N/NiCullingProcess.h; FUN_1421fd330 reads +0x3c to +0x9c)

**Line 2366**, before `REL::THook<void(void*, void*, void*, void*, void*)>* g_dynamicResolutionHook = nullptr;`:

[Scope] bRender. Render_PreUI (ID 2318321, 0x1421f9c90) calls UpdateDynamicResolution (ID 2277195, 0x141839ed0) at 0x1421f9f2f, its
one caller in re/text.asm, with the camera's place and turn against the last call's. Every 30 calls the camera's moved it steps the
ratios by +0xFC8 (0.029), so the scope's picture came out 392x397 and 432x426 by turns, its texture made again 200 times (scp6). The
scope's render skips it and keeps the ratio it set. So do the eyes at [DLSS] bDynamic's or test mode 3's ratio: at the fake
head's steps eye 0 began at 0.500 and drew 1105x1205, 0.527 (mdA0, batch-1211), and eye 1 began there.

**Line 2377**, before `using EffectRangeFn = std::uint64_t(void*, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);`:

[Stereo] bImageSpaceTailOnce. DrawWorld::Imagespace (0x1421fa200) runs the image-space effects in two ranges, 0 to 13 and then,
after the interface's first call, 15 to 21 (the gamma LUT, its resize, FXAA, TAA, bokeh depth of field, the dynamic resolution's
upsample) through FUN_142185420 at 0x1421fa2b7, into the window's back buffer. Each eye's picture is taken from iWorldTarget,
finished before the second range, so the left eye's second range went only to the back buffer, which the right eye's then
draws again. Five arguments: the manager, the first and last effect, 1, and the target from 0x143e62240 on the stack. The
return goes unread (0x1421fa2bc on).

**Line 2385**, before `bool IsTargetView(ID3D11ShaderResourceView* a_view)`:

[Stereo] bImageSpaceTailUnbind. The game binds a texture only when its record of the stage's slot (the render thread's
BSGraphics::Context shadowState, +0x1B70; psTexture at +0x3E0, compared at 0x1418176d8) holds another, and D3D takes a texture
off a stage by itself when its resource is bound as a target. Effects 15 to 21, or the interface's second call, rebound the
slots between the eyes; with both skipped the left composite's sixth texture stayed in the record, the right eye's world drew
into it (so D3D unbound it), and the right composite went without it (ptA9 against ptC9, batch-1294). So the textures that are
also targets come off the device and out of both records (shadowState and lastDrawCallShadowState, +0x2480).

**Line 2408**, before `RE::BSGraphics::Context* RenderThreadContext()`:

The render thread's context: the game's thread-local block (its TLS index, ID 2787938) + 0xB20 (0x1418176c1).

**Line 2460**, before `const auto* site = reinterpret_cast<const std::uint8_t*>(REL::Offset{ 0x21fa2b7 }.address());`:

The site: call 0x142185420 with 15 and 21 set up just before it (mov edx,0xf; lea r9d,[rdx-0xe]; lea r8d,[rdx+0x6]).

**Line 2483**, after `if (ok) g_dynamicResolutionHook = &hook;`: RenderScope waits for it

**Line 2497**, before `REL::THook<bool()>* g_precullHooks[2]{};`:

After the game's world render (geometry, lights, forward) and after its image-space pass: copies of the back buffer.

**Line 2499**, before `REL::THook<bool()>* g_precullHooks[2]{};`:

Precull (previs, "BSPreCulledObjects"): the game's precomputed visibility, applied at the top of Render_PreUI.
[Stereo] iPrecull: 0 leave it; 1 SetTempDisabled while stereo renders; 2 answer QEnabled with false for the
second eye only, so the first eye's visibility pass is reused.

**Line 2522**, before `void LogTree(RE::NiAVObject* a_node, int a_depth, int a_most, int& a_budget)`:

[Debug] sWatchActor: what's being shot at, logged once a second while testing shots. "nearest" locks on to the actor
nearest the player after ten seconds, and goes on watching it, even dead.
The third-person model, for the body: what's there while the camera is in first person. Test aid.

**Line 2530**, before `if (auto* geo = a_node->IsGeometry(); geo && geo->skinInstance) {`:

A skinned shape: the bones it's drawn on and where they are, for a piece that shows where it shouldn't (the armor's floating
piece, the user's F10 of 16:56:28).

**Line 2545**, before `void LogShapes(RE::NiAVObject* a_node, const char* a_parent, int a_depth, bool a_hiddenAbove, int& a_budget)`:

Every shape under a model at any depth, with where its bound is: a piece hung deep, on a bone, that the three-level tree
above doesn't reach (the armor's floating piece).

**Line 2561**, before `struct Near`:

[Debug] sFindShapes: every shape named with one of the words (any case) under a root, with its path, its own culled flag or a
parent's, and its bound: a piece drawn that the models' own trees don't hold (Q's arm plate left with a stocked rifle, pqn2).

**Line 2565**, after `float               reach = -1;`: "@N" in the list: shapes shown within N units of the camera, whatever their names

**Line 2567**, after `std::vector<const RE::NiAVObject*> skip;`: the player's models, logged by name instead

**Line 2646**, before `void WatchInventory()`:

What you carry, as it changes: the proof that an activation took something.

**Line 2707**, before `void LogHeadLag()`:

[Debug] bLogHeadLag: the head this frame against the camera the renderer's own matrices have, for 1500 frames from the 1000th. What was written
to the camera proves nothing here: read it where it's used. tools/t/headlag.py turns a fake head's sweep into frames behind.

**Line 2712**, before `const float after = GetSettings().logHeadLagAfter;`:

[Debug] fLogHeadLagAfterSeconds: from that long after a load instead, for a moment late in a test run (a menu opening).

**Line 2721**, after `const auto* const dir = reinterpret_cast<const float*>(e + 0x40);`: ViewData::viewDir

**Line 2732**, before `struct SunMapSave`:

The sun's shadows in Render_PreUI: BSShadowDirectionalLight's slot 14 (0x142250a00) fits the cascades to the camera, 0x142250400 culls for them, and
slot 10 (0x142250340) draws them. All three run for each eye, and each eye's maps are fitted to where that eye is. The right eye can use the left's,
since the cull frustum already holds both eyes' views: that's 1,300 draws fewer at Sanctuary, and both eyes get the same shadow edges.
Two things have to survive to the right eye:
- Each cascade's draw (0x14224f510, shared with the other shadow lights) also works out the matrix the light pass reads, so slot 10 still runs. With no
  cull there's nothing left in it to draw, so all it has to skip is clearing the map.
- The other shadow lights draw into the sun's map after the sun's light pass: target 6, slice 0, with a clear, 11 draws at Sanctuary. Left alone that
  wipes the near cascade and the right eye has no sun shadow. So a slice gets copied the first time another light is about to write over it.

**Line 2747**, after `bool g_shareSunShadows = false;`: this frame, the left eye's maps are for both eyes

**Line 2748**, after `bool g_skipSunShadows = false;`: the right eye, while they are

**Line 2832**, before `ID3D11Texture2D* g_scopeTex = nullptr;`:

[Scope] bRender: the scope's picture, a third render, from the eyepiece along the barrel (scope::ViewThisFrame), narrowed by the
magnification. It's drawn at fRenderScale of the eye's render a side by the renderer's own dynamic resolution (RenderTargetManager
+0xFB8 and +0xFBC: HANDOFF's dyn runs), kept through its image-space, so the finished picture is the top-left corner of the world
target. It comes first in the frame, before the left eye: between the eyes the ratio read 0.30 and the world drew at full size all
the same (scp4). Copied by blit, not CopyWorldTargetTo, which would run DLSS on it. The eye index is 2: the per-eye camera history,
the stage timers and the pixel trace leave it alone, and it gets the right eye's light and precull answers. The camera root and
frustum are put back after, for ApplyEye(0) to take as the head.

**Line 2841**, after `scope::View      g_scopeView;`: what the picture was drawn from, for bDraw

**Line 2842**, after `float            g_scopeTan[3]{};`: for bDraw, as tangents at the eye: the field stop, the picture's half width and half height

**Line 2857**, before `float fp[3];`:

First-person space is drawn from the first-person camera as the world is from the world camera, turned the same way: so the
eyepiece is in the world where it's drawn, by the left eye's two cameras' difference.
The head: where ApplyEye starts the first-person camera, and the world camera as Camera.cpp left it.

**Line 2863**, after `const RE::NiMatrix3 eyeTurn = nicam->world.rotate;`: for the log

**Line 2867**, before `const auto look = scope::LookAxes(v.forward, v.up);`:

The root turned to look down the barrel, as Camera.cpp turns it for the head, then moved so the world camera, which hangs off
it, comes out at the eyepiece.

**Line 2883**, before `static struct { UINT targetW = 0, targetH = 0, w = 0, h = 0; float scale = 0; } s_drew;`:

The picture's size: what the game's viewport came out as last time at this size and scale (392x397 of 1307x1307 at 0.3, scp5:
it rounds the ratio its own way), else the ratio's share of the target.

**Line 2909**, before `auto* const fp3d = player->firstPerson3D.get();`:

The gun and the hands would fill the view from inside the scope.

**Line 2911**, before `std::uint8_t* const drawFirst = s.scopeHideFirstPersonBySwitch && REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }`:

[Scope] bHideFirstPersonBySwitch: Main::OnIdle decides each frame whether the first person is drawn (0x140c38eaa: not if its
node is culled), into 0x142f97b40, which the render's passes read (MainAccum's 0x1421f278a among them). Off for this render,
and back after, the first person is left out without writing any node's flags. Culling the node itself raced the game's
threads, which write the same flags word: one that read it while it was hidden here wrote it back hidden after it was shown
again, and with it the hands and gun stayed gone (the user's play test of 2026-11-17, 23:38:34, a recon-scoped 10mm; inferred).

**Line 2924**, after `auto* const fpHidden = drawFirst ? nullptr : fp3d;`: the node whose flags this render writes, if any

**Line 2927**, before `static std::vector<std::pair<RE::NiPointer<RE::NiAVObject>, bool>>& s_fpParts = Forever<std::vector<std::pair<RE::NiPointer<RE::NiAVObject>, bool>>>()`:

[Scope] bHideFirstPersonParts: the game's first-person pass shows that node again for its own cull (MainAccum, 0x1421f2793
and 0x1421f2b47: SetAppCulled(false) on the player's Get3D(true), FUN_1421f1fd0 its children into the first person's list;
Render_PreUI puts the node's flag back at the render's end). So the gun was drawn into the picture anyway, from the head's
first-person place with the scope's turn and frustum (psr8: grey metal; psr13, the first person's group not drawn: none).
Its children are hidden as well, which the game leaves alone.

**Line 2945**, before `auto* const body = GetSettings().scopeHideBody ? player->Get3D(false) : nullptr;`:

[Scope] bHideBody: the body is the player's third-person 3D, its arms along the gun in front of the eyepiece.

**Line 2949**, before `if (s.scopeCullWindowMs > 0) std::this_thread::sleep_for(std::chrono::microseconds(static_cast<int>(s.scopeCullWindowMs * 1000.0f)));`:

[Debug] fScopeCullWindowMs: a test's wait with all that hidden, so another thread's write to those flags lands in it more often.

**Line 2978**, before `const bool dump = s.dumpDepth && s_logged == 300;`:

[Debug] bDumpDepth: once, at the 300th, the colour targets as the scope's world render leaves them, the viewport, and the world target after
its image-space, to see where its picture is.

**Line 2994**, before `auto* const ism = s.scopeKeepAdaptation ? RE::ImageSpaceManager::GetSingleton() : nullptr;`:

[Scope] bKeepEyeAdaptation. The HDR effect blends the adapted luminance it reads toward this view's by 1 - (1 - speed k)^(dt k')
(its params, FUN_14220a730, vtable entry 9 of ImageSpaceEffectHDR), the speed being the manager's +0x80: CommonLibF4's
currentEOFData.baseData.hdrData.eyeAdaptSpeed. At 0 it writes back what it read, so the eyes' adaptation goes on from theirs.

**Line 3000**, before `auto* const nvIsm = v.nightVision ? RE::ImageSpaceManager::GetSingleton() : nullptr;`:

[Scope] bNightVision: the pass reads the manager's current data as it runs (as the adaptation speed above shows), so a
night-vision scope's look goes into its cinematic and tint settings for this pass only, and they're put back after.

**Line 3026**, before `auto* const finished = GameTarget(RE::BSGraphics::GetRendererData(), WorldTargetSlot());`:

[Stereo] iWorldTargetOther: the scope's picture from the target its own image-space pass ended in.

**Line 3057**, after `{`: Another thread may change the culls while the picture renders (rls4: the body shown again during it). Logged, to find

**Line 3058**, before `if (drawFirst) *drawFirst = drawFirstWas;`:

who hid the first person for good after a weapons bench (the user's play test, F10 115213).

**Line 3082**, before `if (s.clearZPrepass) { static REL::Relocation<void (*)()> clear{ REL::ID{ 2276968 } }; clear(); }`:

What this render put on the z-prepass list would be drawn again by the left eye.

**Line 3086**, before `scope::EyeCamera g_eyeCamera[2];`:

[Scope] bDraw: each eye's camera as it drew, in first-person space, so the picture goes on the eyepiece where the gun was drawn. The
first-person camera is turned as the world camera is (DrawWorld::Move1stPersonToOrigin), and its frustum is the same.

**Line 3090**, after `math::Vec3       g_eyeWorldAt[2];`: the eye's place in the world, where g_eyeCamera's is the first person's (the scope's space)

**Line 3091**, before `struct EyeCameraCheck`:

[VATS] bLog: whether anything rewrote the world camera's frustum while an eye was being drawn. In VATS the flat game's own
camera did, from the menu's job thread, so the left eye alone came out zoomed toward the target (vez0 to vez4, until [VATS]
bLeaveView). Counted each frame in VATS, logged once a second.

**Line 3142**, before `constexpr int kMostHeldBalls = 12;`:

[Stereo] bBorrowEdgeParts: the first person's forearms and hands, and what the hand holds, as balls where they're drawn, and the
right eye's first-person camera they're drawn from. The radii are generous, a forearm in a sleeve: its three bones are about 6
units apart, so balls of 7 leave no gap along it. The hand is the wrist, the knuckles, and the thumb's and middle finger's ends.
What's held is the box round its points (hands::HeldBox) as a row of balls, else its bound's one ball.

**Line 3150**, before `auto* const player = RE::PlayerCharacter::GetSingleton();`:

The first-person root is culled through the world's pass, which draws it in a pass of its own, so it can't say whether it's
shown: the camera's state does.

**Line 3193**, before `void DrawNoteOnEye(ID3D11Texture2D* a_eye, int a_eyeIndex)`:

The eye's place on the scope's frame decides what it sees (ScopeLogic.h, SampleDisc): with no light through the exit pupil it's
not drawn, and the gun's own eyepiece shows.
[Book] bNoteText: the note's text, the book menu's movie as NGVR kept it from render target 19, over the page of the note's copy in
the world, from this eye: its corners from the page's shape, the part of the texture the page spans. Straight alpha, no depth:
the page is the nearest thing ahead while the menu's up.

**Line 3236**, after `ep.window = v.window;`: [Scope] sEyepieces' five numbers: a sight's window

**Line 3242**, before `const bool placed = v.screen ? scope::FacesScreen(on, s.scopeScreenViewDegrees) && scope::RectClip(v.at, v.forward, v.up, v.halfWidth, v.halfHeight, e`:

[Scope] sScreenShapes: a recon screen is a display, seen by an eye anywhere behind it within fScreenViewDegrees, not only
through an exit pupil.

**Line 3250**, before `float ax = 0, ay = 0;`:

Where the scope's line is in this eye, for the crosshair: a direction, so as far away as anything.

**Line 3267**, before `if (!v.screen || light) scope::NoteLookedThrough();`:

A screen seen from the side isn't looking through: scripts that wait for the player's sights (the recon scope's marking)
still need the eye on the axis.

**Line 3289**, before `look.ownCount = v.screen ? 0 : v.reticleCount;`:

[Scope] sReticleShapes: the scope's own reticle where it points, in place of the crosshair.

**Line 3301**, before `if (v.gameFrame >= 0)`:

[Scope] bGameReticle: the game's overlay in place of the scope's own shapes and the crosshair, once its picture of the frame
wanted is kept; until then, those as they were.

**Line 3316**, before `if (v.screen ? s.scopeScreenDepth : s.scopeEyepieceDepth) {`:

[Scope] bScreenDepth: the eye's depth as the laser sight reads it, so the scope's own rim over the screen's edge (the
pistols' recon models, rtn1) and a hand in front stay in front. [Scope] bEyepieceDepth: a round eyepiece's picture the same.

**Line 3324**, before `look.depthMargin = v.screen ? s.scopeScreenDepthMargin : v.window ? s.scopeWindowDepthMargin : s.scopeEyepieceDepthMargin;`:

[Scope] fEyepieceDepthMargin: an eyepiece's own, so the scope's glass just behind its picture doesn't hide it: the Harpoon
Gun's Short Scope has its glass tilted 42 degrees, half of it up to 1.0 unit nearer than the picture's middle, and the
user saw the picture "still occluded by the model" (the weapon test of 27 November, F10 23:34:21).
[Scope] fWindowDepthMargin: a window's, so the sight's frame round it stays in front of the picture's corners.

**Line 3333**, before `void WaitBeforeLeftEye()`:

[VR] bWaitAtGBuffer with iWaitSite 1: the frame's wait made after NGVR's frame setup (the hands, the body, the scope's render),
which ran while the GPU finished the frame before, and the camera placed again from the wait's head pose before the left eye's
setup, so both eyes are drawn from it. The hands keep the poses predicted at the world's render.

**Line 3380**, after `wetao::BeforeWorld(false);`: [Stereo] bAoForRain, the scope's render and the left eye's

**Line 3382**, before `g_frameWaitJudged = hs && s.latePoseWait && s.waitAtGBuffer && s.waitWhenLate && g_gBufferWaitHooked && g_stereoFrame;`:

[VR] bWaitWhenLate: the governor says where this frame's wait is made

**Line 3385**, before `const auto tw0 = std::chrono::steady_clock::now();`:

[VR] bLatePoseWait: the frame's wait made here, once the game's update is done, so the update ran while the GPU finished the
frame before. The camera (PlaceCameraFromNewestPose) and the hands (hands::Update) below take these poses.
[VR] bWaitAtGBuffer: the poses predicted here instead, and the wait made at the left eye's G-buffer (WaitAtGBuffer).

**Line 3401**, after `g_meterWorld = g_stereoFrame;`: [PerfMeter]

**Line 3422**, after `if (g_stereoFrame) lamp::Update();`: [Pipboy] bLightFollowsHead

**Line 3435**, before `auto t0 = std::chrono::steady_clock::now();   // taken again after the scope's render, so the left eye's time is its own`:

Left eye: world, then the image-space pass the caller would only run once, then keep the picture.

**Line 3440**, before `auto* const gfx = RE::BSGraphics::State::GetSingleton();`:

The camera jitters for TAA on the renderer's own TAA state, whether or not the resolve runs: with the resolve
off, that's a picture that shakes by half a pixel every frame. The game clears this for menus the same way.

**Line 3444**, before `const bool useDlss = dlss::Ready();`:

DLSS wants the jitter, with its own values, and the resolve off: HookedTaaIsActive answers false.

**Line 3468**, after `if (useDlss) dlss::LatchFrame();`: [DLSS] sMode, sPreset and fRenderFraction, live

**Line 3471**, after `if ((g_frameDynamic || s.perfMeter) && !s.traceGpu && !std::exchange(g_dynTimer, true)) gputimer::Init(g_device, g_context);`: its GPU span, or [PerfMeter]'s

**Line 3472**, after `if (useDlss) dlss::FollowRatio(g_frameRatio > 0 ? g_frameRatio : 1.0f);`: [DLSS] bMipBias: log2 of what's drawn over the output, less 1

**Line 3477**, after `{`: Each change of the first person's cull as the left eye starts, with the camera's state: who hid the gun and hands.

**Line 3504**, before `const bool dynTest = s.dynamicResTest > 0 && s.dynamicResTestMode != 3;   // modes 1 and 2: the left eye only, for tests`:

[Debug] fDynamicResTest: the renderer's own dynamic resolution for the left eye, to see whether a small third render for a scope
can be had this way. The ratios are RenderTargetManager +0xFB8 and +0xFBC: CommonLibF4's GetDynamicResolutionOffsets, and
UpdateDynamicResolution (ID 2277195, 0x141839ed0) writing 1.0 to both. The game's code reads them in 56 places.
Mode 3 ([Debug] iDynamicResTestMode, with DLSS only): both eyes, the ratio left in place through the right eye's image-space and
put back once its picture is upscaled (RestoreDynamicFrame).
[DLSS] bDynamic: the same as mode 3 at the controller's ratio (g_frameRatio).

**Line 3510**, after `const bool dynTest = s.dynamicResTest > 0 && s.dynamicResTestMode != 3;`: modes 1 and 2: the left eye only, for tests

**Line 3544**, before `if (g_dumpPending && s.dumpDepth) {`:

[Debug] bDumpDepth: the colour targets as the left eye's world render leaves them, to see which holds the lit scene.

**Line 3583**, before `if (s.clearZPrepass) { static REL::Relocation<void (*)()> clear{ REL::ID{ 2276968 } }; clear(); }`:

The z-prepass list (ID 2276968 clears it, DoZPrePass 2276973 draws it; the game clears once a frame, from 0x1403715b5 and 0x140a3e060) still
holds what the left eye just drew. Left there, the right eye draws all of it again on top of its own: at Boston
Common 3,742 z-prepass draws against the left eye's 1,873. It's depth only, so nothing shows but the time.

**Line 3588**, before `g_eyeIndex = 1;`:

Right eye: world now; the caller's own Imagespace follows and HookedImagespace keeps that picture.

**Line 3647**, before `DepthBounds(false);`:

Image-space has to run on every pixel.

**Line 3677**, before `void DumpRenderTargets()`:

[Debug] iDumpFrame: every 8-bit colour render target after the image-space pass, to find where the picture is.

**Line 3707**, after `if (d.Format == DXGI_FORMAT_R8G8B8A8_UNORM && d.Width >= 512) DumpBmp(tex, dir / std::format("rt{:02}a.bmp", i), true);`: the alpha, for a layer

**Line 3711**, before `constexpr std::uintptr_t kProbeSites[]{ 0xc383dd, 0xc383e8, 0xc383f1, 0xc383f6, 0xc383fb, 0x21fa3bd, 0x21fa3cb, 0x21fa3d7, 0x21fa3e5, 0x21fa3ea };`:

The five calls after DrawWorld::Imagespace in its caller (re/text.asm 0x140c383dd .. 0x140c383fb, IDs 2284888,
2284747, 2224097, 2318323, 2318369): the back buffer is dumped after each at the dump frame, to see where the
finished picture and then the UI arrive.
Round two: the five calls that follow Imagespace in its caller, then the five calls inside ID 2318323
(0x1421fa3b0). With [Debug] bMarkBackBuffer the back buffer is magenta until the frame paints it.

**Line 3730**, before `ID3D11Texture2D* g_panelEye[2]{};   // the eyes on frames with no world of their own: black, with the panel`:

---- the flat panel: what the game draws flat, floating ahead of the eyes ----------------------------------

**Line 3731**, after `ID3D11Texture2D* g_panelEye[2]{};`: the eyes on frames with no world of their own: black, with the panel

**Line 3732**, after `ID3D11Texture2D* g_shown[2]{};`: what the headset was last given for each eye, for the window and the flipbook

**Line 3735**, before `bool MenuNeedsPanel()`:

The game's menu stack holds a menu that doesn't leave the world on show ([UI] sWorldMenus, bPanelOnlyForInput).

**Line 3743**, before `bool WholePictureMenuUp()`:

[UI] sWholePictureMenus: a menu is up that the game draws straight into its picture, not into the UI's layer
(iMenuLayer). The perk chart is: lz15's dump of every render target had none of it, the UI's layer only the HUD's
HP and AP, while the presented frame had the whole chart (lz16 present.bmp). Its flags (0x40d04c3) are a plain flat
menu's, renderer FlatScreenModel, but for kLargeScaleformRenderCacheMode, which no other menu measured had.

**Line 3756**, before `using InterfaceFn = std::uint64_t (*)(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t);`:

DrawWorld::Imagespace calls two function pointers that draw the interface's 3D pieces (re/text.asm 0x1421fa293 and 0x1421fa2d0). The game stores
them every frame, through 0x1421fa6f0 and 0x1421fa700, as the same function with a flag (0x140a3b640, 0x140a3b650). The second is where the HUD's
widgets reach the UI's layers, with the main depth target bound: a bind trace shows it inside the world's window. So those calls get the UI's depth.

**Line 3761**, before `ID3D11Texture2D* g_keptScreen = nullptr;`:

[Stereo] sKeepScreenMenus: the game draws a menu's screen in the world (a terminal's monitor) from one render target, [Pipboy]
iScreenTarget, which the first interface call rewrites in each picture's image-space pass: in the left eye's, NGVR's extra one,
it binds slot 53, draws nothing there and copies it into 52; in the right eye's it draws the menu into 53 (6 draws) and copies
that (trm1's bind trace). So the right eye's world showed an empty screen and the left eye's the last frame's (tc18, trm0).
While a listed menu is up, the target is copied aside before the left eye's call and back after it.

**Line 3767**, before `bool InterfaceOnceMenuUp()`:

[Stereo] sInterfaceOnceMenus: whether a listed menu is up; the change logged.

**Line 3784**, before `class DrawLast`:

[Stereo] sInterfaceDrawLast: these renderers drawn after the others of their depth in each interface call. At each call the game
sorts its menu renderers by depth with a sort that swaps two of equal depth every time (0x140a3cbe0, 0x140a3f550), so the order of
FlatScreenModel and HUDScreenModel, both drawn in the second call, flipped at each call: with three calls a frame it flipped each
frame, with four it held one way or the other for the whole menu. The weapons bench's highlight of the picked part shows only with
FlatScreenModel drawn last: the user's flicker of 26 November, item 4. For the call its depth is raised by one, which only the
sorts read, while no renderer drawn in the call has a greater depth; put back after it, under the renderers' lock.

**Line 3889**, before `ID3D11Texture2D* g_tintSource = nullptr;`:

[Terminal] bTintScreen: with the game's screen effect off ([Pipboy] bScreenEffects=0) the screen target is grey, so a terminal used
on its monitor showed white text that bloomed (the user's F10 134956). After the right eye's interface call, the game's last write
to it this frame, it's drawn over in the Pip-Boy colour, each pixel's brightness in that colour: the next left eye's world and
this right eye's (by the left call's keep, sKeepScreenMenus) both show that.

**Line 3935**, before `bool g_itemDepthCall = false;`:

[UI] sItemWorldDepthMenus: inside the interface's first call with the world's depth target kept; a bind of targets bigger than
that gets the UI's own view in its place, as the call had before, so nothing it draws there is cut to the world's size.

**Line 3961**, before `if (g_stereoFrame && g_eyeIndex == 0 && InterfaceOnceMenuUp()) return 0;`:

[Stereo] sInterfaceOnceMenus: the left eye's call is NGVR's extra one; the UI draws once, after both eyes, from the last.
The game reloads what it needs after the call, so its return goes unread (re/text.asm 0x1421fa299, 0x1421fa2e3).

**Line 3965**, before `if (g_stereoFrame && g_eyeIndex == 0 && GetSettings().interfaceLayersOnce) {`:

[Stereo] bInterfaceLayersOnce: the second call (re/text.asm 0x1421fa2d0) draws the HUD's widgets and their glow into the
UI's layers, which the UI draws once, after both eyes. Its return goes unread too (0x1421fa2d6 jumps on to 0x1421fa2f5).

**Line 3974**, before `bool itemDepth = false;`:

[UI] sItemWorldDepthMenus: a menu's item is drawn into the world's G-buffer in the first call and lit from the main depth
target, so the world's stays there; a bind bigger than it gets the UI's own (BindDepth).

**Line 3989**, after `if constexpr (N == 0) kept = ScreenToKeep();`: [Stereo] sKeepScreenMenus

**Line 3991**, before `const bool label = gputimer::PassTracing() && !g_passTrace;`:

[Debug] bTraceGpuPasses: DrawWorld::Imagespace (0x1421fa200) runs effects 0 to 13, the first call, effects 15 to 21 and the
second: the passes named by where they fall.

**Line 3995**, after `const char* const outerStage = threadtrace::EnterStage(N == 0 ? "interface 0" : "interface 1");`: [Debug] sPixelTrace's draws named by it

**Line 3996**, before `static int s_iftDone = 0;   // bit 0 the left eye's, bit 1 the right's`:

[Debug] iDumpInterfaceTarget: a game target at the first call's start and end in each eye, once (the left eye's, then the right's).

**Line 4006**, before `auto* const gfx = GetSettings().dlssInterfaceNoJitter ? RE::BSGraphics::State::GetSingleton() : nullptr;`:

[DLSS] bInterfaceNoJitter: DLSS's sample offset (the eye's jitter, set before its world) out of the projection for the
call. The item a menu shows turning (the weapons bench's gun) is drawn in it with no temporal pass after, so it shook by
the offset from frame to frame: the user's "flickers/shimmers" of 26 November, item 5 (wbS: four presents, four pictures of
the still gun; wbT, DLSS off, and wbU, this on: two, alternating). The world's frame already has its offset; it's put back
for the rest of the eye's pass.

**Line 4016**, after `drawLast.emplace(N == 1);`: [Stereo] sInterfaceDrawLast

**Line 4029**, after `if constexpr (N == 0) if (g_stereoFrame && g_eyeIndex == 1) TintScreen();`: [Terminal] bTintScreen

**Line 4047**, after `GetSettings().interfaceOnceMenus.empty() && !GetSettings().interfaceLayersOnce && GetSettings().interfaceDrawLast.empty()) return;`: [Stereo] sKeepScreenMenus needs the first call wrapped

**Line 4052**, before `void LogImagespace(int a_eye)`:

[Debug] bLogImagespace: what an eye's image-space pass works from, as it starts.

**Line 4062**, before `std::string active;`:

The top-level effects (ImageSpaceEffectEnum below 72) whose own IsActive says yes as the pass starts: the flag above can be
set and the effect still skip itself, or the other way round (play-test item 2, the right eye's extra draws in workshop mode).

**Line 4084**, before `if (g_stereoFrame && g_dumpPending && GetSettings().dumpDepth) {`:

[Debug] bDumpDepth: the right eye's world as its render leaves them, beside the left's leftworld-rt*.

**Line 4095**, after `treeguard::RenderEnds();`: [Camera] bTreeEditsBetweenRenders: the world's drawn, this frame or not a stereo one

**Line 4107**, before `if (g_interfaceFn[0])`:

The interface calls are counted only while they're wrapped (WrapInterface3D, with the UI's depth).

**Line 4124**, before `static std::uint32_t s_frames = 0, s_overlapped = 0, s_cameraOverlapped = 0;`:

Does the game's update run alongside the world's render? Poses written here race with it if so.

**Line 4135**, before `if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {`:

DrawWorld::Begin (0x1421f0ac0) takes the frame's camera from the global at 0x143e62218 (Address Library
2712878) and gives its frustum to the culling processes at 0x143e622a8 / 0x143e622b0 (2712909 / 2712910).

**Line 4158**, before `bool PipboyScreen(panel::Screen& a_out)`:

With the Pip-Boy open: its screen's texture, and where the game has it in the window. The game constrains the cursor to that
part of the window (MenuCursor's constraints) and maps it onto the movie, so drawing the texture there makes the laser line up.

**Line 4170**, before `if (float uv[4], aspect = 0; !open && book::NoteOnUi(a_out.tex, uv, aspect)) {`:

[Terminal] bProjected: the terminal's screen, which the game draws into the same target, projected as the Pip-Boy's is; its
movie hears the laser itself, the whole texture its buffer (as bLaserOnMonitor's glass takes it).
[Book] bNoteOnUi: a note's paper and its text, kept from target 19, drawn on the panel; the laser works the panel as with no
screen, for the menu's buttons.

**Line 4193**, before `if (RE::PowerArmor::PlayerInPowerArmor()) std::copy_n(s.pipboyArmorCrop, 4, a_out.crop);`:

[Pipboy] sPowerArmorCrop: in power armor the game draws the screen in the middle of its texture, black round it (pmad1: u 0.18
to 0.82, v 0.18 to 0.82), and the whole texture on the panel showed it small in its frame (the user's F10 of 16:54:28).

**Line 4203**, before `bool DrawPanel(ID3D11Texture2D* a_flat, ID3D11Texture2D* a_eyes[2], bool a_clear, bool a_blend)`:

a_flat (the game's flat picture) drawn as the panel over both of a_eyes. a_blend: by its alpha, over the world.

**Line 4213**, before `auto* own = a_blend ? OwnImageFor(panel::PartMenu()) : nullptr;`:

[UI] sOwnImageMenus: the small panel's menu by its own picture, as it drew alone: nothing of the menus drawn before it.

**Line 4233**, before `void DrawMenu(ID3D11Texture2D* a_left, ID3D11Texture2D* a_right, const Frame& a_frame)`:

[Menu] NGVR's menu over both eyes, after everything else, with the pose its Update had.

**Line 4236**, before `menu::DrawSubtitles(g_context, a_left, 0, a_frame);`:

[Subtitles] bOwn: the line below the eyes, over a conversation's panel too.

**Line 4239**, before `menu::DrawWeaponTest(g_context, a_left, 0, a_frame);`:

[WeaponTest]: what's in hand, above the line of sight.

**Line 4242**, before `menu::DrawOffPrompt(g_context, a_left, 0, a_frame);`:

[Activate] bBothPrompts: the other hand's own prompt, on that hand.

**Line 4250**, before `bool EnsurePanelEyes()`:

The eyes for a frame with no world, made at the headset's size the first time they're needed.

**Line 4291**, after `if (gputimer::PassTracing()) gputimer::PassMark("present hook");`: [Debug] bTraceGpuPasses: what the game drew after the eyes ends here

**Line 4310**, before `const bool dumpNextFrame = [] {`:

Set for the next frame, so its image-space pass can dump the render targets ([Debug] bDumpTargets) before its Present.

**Line 4317**, after `bool eyesBlack = false;`: iBlackAfterPresents' black eyes this present: the back buffer is cleared after it (below)

**Line 4325**, after `keyboard::Unfilter(menuFrame);`: [Input] bOwnKeyboard: its keys typed on with the trigger the game's held from

**Line 4326**, after `lockpick::WorldTick();`: [Lockpick] bWorld: its copies out of the scene once the menu's gone

**Line 4327**, after `book::WorldTick();`: [Book] bWorld: the same for the book's

**Line 4329**, after `ID3D11Texture2D* skipCopyNext = nullptr;`: [UI] bInspectNoGameCopy, for the next frame's draws, set as this block ends

**Line 4335**, before `const bool staleEyes = s.blackAfterPresents > 0 && g_presentsWithoutWorld >= s.blackAfterPresents && s.flatOnPanel && MenuNeedsPanel();`:

[Stereo] bEyesBeforeUI: the headset gets the world without the 2D UI (the window keeps it)
[Stereo] iBlackAfterPresents: no world for that long (a loading screen) while a menu needs the panel, so the panel
goes on black, not once more over the last world the eyes had (the user's F10 of 12:55:42: a trail of its frame).

**Line 4347**, before `auto* rd = RE::BSGraphics::GetRendererData();`:

The panel goes over the world the eyes already have: the menus alone, from the UI's layer with its
alpha, or the whole flat picture.

**Line 4354**, before `bool fromOther = false;   // [UI] bInspectLayerOtherDrawn's: another menu's target`:

[UI] sInspectLayerMenus: the item a menu shows turning, as the weapons bench's ExamineMenu does, drawn into
iInspectLayer across the whole target, which is stretched over the whole layer, as the flat screen has it (run
wbt2's rt25 and present.bmp). Its alpha is 0 there, so it goes over where it isn't black. Onto the menus' layer
as the panel takes it (wbw2: onto the HUD layer's copy, it never reached the panel).
The container's and barter's item is in a target of its own, 45 on 1.11.240 (cmd0's rt45): "Menu:target".

**Line 4359**, after `bool fromOther = false;`: [UI] bInspectLayerOtherDrawn's: another menu's target

**Line 4362**, before `static ID3D11Texture2D* s_underCopy = nullptr;`:

[UI] bInspectUnderMenus: under the menus, as the flat screen has it (the user's F10 of 23:18:42:
the bench's 10mm over the menu's title).

**Line 4365**, before `const bool noCopy = fromOther && s.inspectNoGameCopy;`:

[UI] bInspectOtherOver: an item from another menu's target (a comic) over the game's copies of it.
[UI] bInspectNoGameCopy: those copies not drawn, so under, as the flat game has its text over a comic.

**Line 4379**, after `if (s.dumpFlipLayer && s.dumpEverySeconds > 0 && s.dumpAfterSeconds > 0) {`: [Debug] bDumpFlipLayer

**Line 4438**, before `if (const auto& ds = GetSettings(); !ds.logNodes.empty()) {`:

[Debug] fDumpEverySeconds: a flipbook of the Pip-Boy's screen and the left eye, each with the cursor where the game has it.
[Debug] sLogNodes: these first-person nodes' local transforms, on each frame one has moved since it was last logged, such as
a gun's bolt as the game's own animations work it.

**Line 4443**, after `static std::map<std::string, std::pair<bool, float>> s_shown;`: culled, and the world scale, as last logged

**Line 4459**, before `bool culled = false;`:

Culled, by itself or a node above it, and its world scale: whether it's drawn at all.

**Line 4486**, before `auto*       vats = RE::VATS::GetSingleton();`:

The game's clock and VATS: the global time multiplier and its target, VATS's mode and slowdowns, the camera's
state and the player's action points.

**Line 4567**, after `if (ds.dumpFlipUi) {`: [Debug] bDumpFlipUi

**Line 4577**, before `if (gputimer::PassTracing()) gputimer::PassMark("before the window's picture");`:

The window: one eye, letterboxed, instead of the game's own copy (the right eye squashed, with the HUD).

**Line 4586**, before `const float ww = static_cast<float>(wd.Width), wh = static_cast<float>(wd.Height);`:

Fit the eye's aspect into the window, centred. The headset's projection is asymmetric, so the
picture's centre isn't the gaze, but it is the right shape.

**Line 4608**, before `if (eyesBlack && g_device) {`:

iBlackAfterPresents: a loading screen draws over the back buffer without clearing it, so what was last in it stayed under the
next present's panel: the eye mirrored into it, panel and all, shown again smaller each present (the user's F10 of 17:01:00,
run lsc0), or with no mirror the last world the game drew, frozen (lsm1). Black after each such present, the next has its own.

**Line 4624**, before `ID3D11Texture2D* bb = nullptr;`:

Paint the back buffer magenta so a dump shows whether the frame has painted it yet.

**Line 4637**, before `const auto tw0 = std::chrono::steady_clock::now();`:

Blocks until the runtime is ready for the next frame; that pose is what the next camera update uses.

**Line 4640**, after `if (!frame.late) threadtrace::SetPath(true);`: the frame's wait was this one

**Line 4641**, before `if (frame.late) TakeLatestPoses(frame);`:

[VR] bLatePoseWait: no wait was made; the update reads the poses the world was last drawn from, steadied then.

**Line 4644**, after `keyboard::Update(frame);`: [Input] bKeyboard: while it's up, the controllers reach nothing in the game

**Line 4661**, after `if (std::exchange(g_frameDynamic, false) && g_lastPresent.time_since_epoch().count()) DynamicStep(Ms(g_lastPresent, now), hs);`: [DLSS] bDynamic

**Line 4662**, after `if (GetSettings().perfMeter && g_lastPresent.time_since_epoch().count()) {`: [PerfMeter]

**Line 4676**, after `if (const auto* ui = RE::UI::GetSingleton()) f.menus = ui->menuStack.size() | (ui->menuMode << 16);`: counts only

**Line 4680**, after `if (std::exchange(g_frameWaitJudged, false) && g_lastPresent.time_since_epoch().count()) {`: [VR] bWaitWhenLate

**Line 4725**, before `using DrawIndexedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);`:

[Debug] bTraceTaa: the game's state at the TAA pass's draw call. The engine binds through a shadow state flushed at
the draw, so this has to be read there. Virtual table of ID3D11DeviceContext: DrawIndexed 12, Draw 13.

**Line 4780**, before `void BookTextBind(ID3D11DeviceContext* a_ctx, UINT a_count, ID3D11RenderTargetView* const* a_rtvs)`:

[Book] bNoteText: the book menu's movie reaches render target 19 (1024 square) in the first interface call of the right eye's
pass, one draw, just before the menu's model is drawn with it on its page; the left eye's call binds 19 and draws nothing, so
its page was blank (nta7's bind trace). As a binding of 19 in that call ends with draws into it, it's kept in NGVR's own texture.

**Line 4812**, after `shaderswap::Originals DrawOriginals();`: after the hooks' originals below

**Line 4813**, before `bool IsGameItemCopy(ID3D11DeviceContext* a_ctx)`:

[UI] bInspectNoGameCopy: this draw is the game laying the inspected item's target into the menus' layer. The game draws the item
into a target the eye's size (853 square at Quality), then lays it into the 1280x720 layer with the flat screen's mapping, which
cuts and enlarges it (zcF's pixel trace, draw 483: rt45 read into the layer). NGVR draws the target whole itself.

**Line 4832**, before `void STDMETHODCALLTYPE HookedDrawIndexed(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_start, INT a_base)`:

Unbinds the render target to read it back: not needed, CopyResource reads a bound target.

**Line 4900**, before `struct StageSpec { const char* name; std::uint32_t site; bool inside; };   // inside: a part of another stage, not added to the total`:

[Debug] bTraceStages: main thread milliseconds per stage of the world render for each eye, with draw calls. MainAccum (2318292)
is the cull and the scene lists; the stages after it submit them. The split says what drawing each eye once could save.

**Line 4902**, after `struct StageSpec { const char* name; std::uint32_t site; bool inside; };`: inside: a part of another stage, not added to the total

**Line 4908**, before `{ "a.b9050", 0x21f2417, true }, { "a.precull", 0x21f1184, true }, { "a.lights", 0x21f1189, true },`:

Inside MainAccum: FUN_1421b9050 (the shadow scene node and the light culler), and in FUN_1421f1010 precull's pass
(FUN_1421ae5d0) and the light update after it (FUN_1421f0e90). All take four register arguments or fewer.

**Line 4911**, before `{ "a.mtopen", 0x21f26d2, true }, { "a.mtclose", 0x21f27db, true }, { "a.cull", 0x21f280a, true }, { "a.e1c10", 0x21f2959, true },`:

And the rest of MainAccum (lever 1, the right eye reusing the left eye's scene lists: where its 0.8 ms goes). With
threaded accumulation (FUN_1417de920 true) FUN_1417de930 opens the culling groups' jobs, FUN_1417dea10 (six arguments, not
hooked) posts each group, FUN_1417de950 closes; without, FUN_1417e0270 and FUN_1417e08c0 cull each group here. Then
FUN_1417e1c10 twice, FUN_141800150, and FUN_1421c3c00 three times: the accumulators' lists. FUN_1417de970 after.

**Line 4918**, before `{ "a.head1", 0x21f2386, true }, { "a.head2", 0x21f2392, true }, { "a.reset", 0x21f27f7, true },`:

MainAccum's head: FUN_1422cfc00 on each of the two accumulators (0x143e622a8, 0x143e622b0), and the main group's reset
(FUN_1417e0270) just before its cull: what might empty the left eye's lists before the right eye could draw them.

**Line 4921**, before `{ "a.reset2", 0x21f281f, true }, { "a.cull2", 0x21f2832, true }, { "a.reset3", 0x21f2847, true }, { "a.cull3", 0x21f285a, true },`:

The other groups MainAccum culls the same way: the main group's other (0x142f97c40, when FUN_1421ae520 says no), the
group at 0x142f97db0 with its FUN_1417e0a40 after, and the array at 0x143e62380 (0x170 each, count at 0x143e62390), each
reset, culled and finished. Left out of the right eye with [Debug] bKeepLeftLists, every one, the game hangs at its first
stereo world as with the main group's alone (batch-1316, 26 Nov): lever 1 stays closed.

**Line 4931**, before `using SetDepthFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11DepthStencilState*, UINT);`:

[Stereo] bZPrePass=0. The game's G-buffer draws only test depth and leave writing it to the z-prepass, so with no z-prepass
whatever's drawn later paints over them. While the G-buffer fills, every draw's state that tests without writing becomes its
writing twin, unless it blends: a decal would claim depth where it's see-through. Shaders that discard would too, until
ShaderPatch takes their forced early depth test off. The game caches what it last set, so both ends of that stretch put the
right state back for it.

**Line 4940**, after `ID3D11DepthStencilState* g_depthAsked = nullptr;`: what the game last asked for

**Line 4994**, after `constexpr std::uint32_t kPrepassSite = 0x21f9f73;`: FUN_1421f38b0: every group that fills the G-buffer

**Line 4995**, before `constexpr int FoveateKind(std::uint32_t a_site)`:

[Stereo] bFoveatedShading: the world stages it shades coarser, by the call site the stage hooks take.

**Line 5003**, before `if (a_kind == foveate::kGBuffer && g_eyeIndex == 0 && onepass::Drawing()) foveate::EnterSideBySide(foveate::kGBuffer, MainDepthTexture());`:

[Stereo] bSinglePass: the left eye's G-buffer, drawn into NGVR's targets two eyes wide, takes both eyes' rates side by side

**Line 5008**, before `void WaitAtGBuffer()`:

[VR] bWaitAtGBuffer with iWaitSite 0: the frame's wait, owed since its poses were predicted at the world's render, made as the left
eye's G-buffer starts: what the render thread did before it (the eye's setup, the culls) ran while the GPU finished the frame before.

**Line 5016**, before `gputimer::StageStamp(0, "before the pose wait");`:

[Debug] bTraceStages with bTraceGpu and bTraceGpuFlush: the GPU's stretch over the wait is how long it idled for it

**Line 5028**, before `const int eye = g_eyeIndex;`:

[Stereo] bSinglePass: the left eye's G-buffer drawn for both eyes, the right eye's put in from it and left out

**Line 5042**, before `bool EnsureGBufferHook()`:

The G-buffer's site, for bZPrePass=0 and bFoveatedShading both, unless bTraceStages has it.

**Line 5054**, before `constexpr std::uint32_t kFirstPersonGroupEndSite = 0x21f3bdc;`:

[Stereo] iAoFirstPerson 1. FUN_1421f38b0 draws the first person's group (accumulator 0x143e62330, from its own camera) before
the world's; this is its last call for it. With no z-prepass the depth then holds the first person alone (AoHands.h).

**Line 5072**, after `double g_stageBeforeMs[2]{}, g_stageAfterMs[2]{};`: from the eye's start to the first stage; from the last stage to the eye's end

**Line 5075**, before `void TraceLightFlag(const char* a_when, const char* a_where)`:

With bTraceStages, on the frame the stages are logged: the first eight lights' +0x17c (which makes FUN_1421fd330 cull a light),
logged wherever it has changed since the last look, to find what sets it between the eyes.

**Line 5093**, before `void LogLightLists(int a_eye)`:

With bTraceStages, once per 600 frames as each eye's lights stage (0x1421f4fd0) starts: the tiled lights' double buffer
(index 0x143e710a0, counts 0x143e62630, used when 0x143e62254 is set) and each shadow scene node's (0x143e5df60, five) light lists:
sizes of the lists at +0x158, +0x170, +0x188 and what FUN_1421be060 found visible in each (+0x148, +0x14c, +0x150). 1.11.240.

**Line 5115**, before `const auto* cull = reinterpret_cast<const std::uint8_t*>(LightCuller(0));`:

Why FUN_1421fd330 gave each of the first six 0xff: the light node's flag bit 0, the light's +0x17c, its colour (with
+0x171), and its sphere (the node's world translate, radius +0x138) against the culler's planes: the least margin.

**Line 5133**, before `void BeforeForward()`:

[Stereo] bBorrowBeforeForward. The game's forward stage draws the effects (a laser's glow among them) over the lit world. Kept
after it, the left eye's colour took them into the right eye's borrowed pixels by the depth behind them, so a glow with no depth
of its own landed off where the right eye saw it, a step part way along the laser's (play-test item 26: lbr1, and lbr0 without
the borrowing; lbk0: sSkipStage forward:1 took the glow out of the right eye). The left eye is kept as it reaches its forward
stage, and the right eye composed as it reaches its own, so each draws its effects for itself, over every pixel. Only the
first time each eye's world render reaches the stage; without it, the keep and the compose stay at the end of the world.

**Line 5147**, before `const int fill = s.borrowFillTarget;`:

Not the highlight mask: kept here it held a stale picture (vhb1); it is kept at the end of the world (KeepLeftHighlight).
[Debug] iBorrowFillTarget: that target kept in the normals' place, to be filled at the right eye's borrowed pixels too

**Line 5162**, before `if (s.borrowWaterTarget) {`:

[Stereo] bBorrowWaterTarget: the water draws over every pixel here too, and reads render target 24, which the right eye's
world never drew at the borrowed pixels: it bent nothing under it there (21b, F10 10:42:41; bft24 against wpw1).

**Line 5175**, before `constexpr UINT kSlots = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;`:

[Debug] iBorrowFillTarget: the left eye's that target at the borrowed pixels too. Binding it to draw nulls any view of it
the game has bound to read, past the eight SavedDraw puts back: every pixel shader view goes back after.

**Line 5191**, before `int g_skipStage[kStageCount]{};`:

[Debug] sSkipStage: for each stage, whether each eye leaves it out (bit 0 the left, bit 1 the right).

**Line 5201**, after `if constexpr (kStages[N].site == kPrepassSite) { if (g_waitArmed && eye == 0) WaitAtGBuffer(); }`: [VR] bWaitAtGBuffer

**Line 5207**, before `if (GetSettings().keepLeftLists && g_stereoFrame && eye == 0) {`:

[Debug] bKeepLeftLists: the group this pass draws, as the game names it: FUN_1421d6cd0's fourth argument, FUN_1421d6f50's
second, and 2, 3 and 4 inside FUN_1421d5ea0 and FUN_1421d6010.

**Line 5268**, before `using OmSetFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*);`:

[Debug] bTraceUiBinds: from the end of the world's last image-space pass of frame iDumpFrame to the next world render, each OMSetRenderTargets:
the targets, their sizes and the depth target's size, with the draws made since the last. What the UI really draws on.

**Line 5273**, before `bool g_passMarkCompute = false;`:

[Debug] bTraceGpuPasses: a mark at each change of the bound targets, and at the first of a run of compute dispatches, named by
the eye, the stage and the target (the game's platform slot, -1 for one that isn't the game's, such as NGVR's or the swap chain's).

**Line 5356**, before `static int s_dumps = 0;`:

A menu's turn starts with the menus' layer (18) bound with a depth target: the layer as the menus before it left it.

**Line 5368**, after `BookTextBind(a_ctx, a_count, a_rtvs);`: [Book] bNoteText

**Line 5369**, after `if (g_skipCopyOf.load(std::memory_order_relaxed)) {`: [UI] bInspectNoGameCopy

**Line 5383**, before `void TraceUiDraw(ID3D11DeviceContext* a_ctx, UINT a_count)`:

[Debug] bTraceUiBinds: each draw into the UI's layers (17, 18), or a target that isn't the game's (-1: the back buffer, or
Scaleform's own), with the viewport, the scissor and whether the rasterizer clips to it.

**Line 5412**, before `std::string reads;`:

What it reads: each of the pixel shader's first four textures, as a game target or its size.

**Line 5443**, before `const bool atFrame = GetSettings().dumpFrame > 0 && g_worldFrames >= static_cast<std::uint64_t>(GetSettings().dumpFrame);`:

At iDumpFrame, or with fDumpAfterSeconds, the frame its stills are taken at.

**Line 5453**, before `struct IDxvkExtContext : public IUnknown`:

[Debug] fMaskRightEye: after the game clears the main depth in the right eye's world render, a copy puts the near plane over the
mask, so the world's depth-tested draws skip it. No pipeline state is touched: it's a CopyResource from a texture made once.
DXVK's extension context, as d3d11_interfaces.h in DXVK (zlib licence) lays it out, up to the depth bounds test. Proton's stock
DXVK has it; plain D3D11 doesn't, and QueryInterface fails there.

**Line 5534**, after `if (borrow::MaskRight(g_context, a_dsv, camera)) DepthBounds(true);`: from here to the end of the right eye's world

**Line 5541**, after `if (g_boundsThisEye) DepthBounds(true);`: from here to the right eye's copy, every draw with a depth target skips depth 0

**Line 5563**, before `using SaoRenderFn = void (*)(void*, void*, void*);`:

[Stereo] bBorrowAoDepth. The game's AO (ImageSpaceEffectScalableAmbientObscuranceCS) is compute passes from the main depth, which
the depth bounds test can't mask: in the right eye they read the near plane at every borrowed pixel, and the pixels it drew
itself beside them came out darkened, with a line along the first person's zone's straight top and bottom (batch-298: abr1's right
eye, one-row steps of 0.075 and 0.12 in the AO's share; none past 0.01 without borrowing). Its Render, vtable slot 1 (0x14220d540
in 1.11.240), gets the borrowed depth in place of the near plane while it runs.

**Line 5570**, before `constexpr int kAoHistorySlots[2]{ 48, 49 };`:

[Stereo] bAoOwnHistory. The AO steadies itself with its last result: two half-size targets, slots 48 and 49, which it takes in
turn by a count at +0x110 that each Render steps and wraps at 2 (0x14220d58b): one way round it writes 48 and reads 49, the other
the reverse. Two Renders a frame give each eye the same way round every frame, so each eye's history was the other eye's
result, reprojected by its own motion vectors: a ghost of the hand in the left eye where the right eye saw it (F10 103949,
agh1's dumps: 49 held the left eye's view, 48 the right's, after both). With it, each eye keeps its own copy of both targets and
its own count, put back before its Render and taken after, so each eye sees what the flat game would.

**Line 5584**, after `AoHistory g_aoHistory[3];`: the left eye, the right, and [Scope] bRender's render (eye 2), which had been sharing the left's

**Line 5602**, before `if (GetSettings().aoLeftEyeOnly && g_stereoFrame && g_eyeIndex == 1) return;`:

[Debug] bAoLeftEyeOnly: the right eye's AO not run at all, so the left eye's runs once a frame, its count and both targets
taking turns as in the flat game: the reference the per-eye history is measured against. The right eye's picture is wrong.

**Line 5605**, after `if (wetao::DrawBlank(g_context)) return;`: [Stereo] bAoForRain

**Line 5607**, before `const bool hideFirst = GetSettings().aoFirstPerson == 1;`:

[Stereo] iAoFirstPerson 1: the first person reads as the far plane while the AO runs, on top of the borrowed fill, and the
depth goes back before the borrowed fill comes out. Its draw wants the depth bounds test off too.

**Line 5612**, before `const bool view = g_aoDepthViewReady && (fill || hideFirst);`:

[Stereo] bAoDepthView: the AO reads a depth of NGVR's own, made in one pass, and the game's depth isn't written; else the borrowed
depth and the far plane go into the game's depth and come out after.

**Line 5627**, before `static int s_said = -1, s_lines = 0;`:

A line when it changes, the first 6: a world render with no first person kept (the scope's) would flip it every frame.

**Line 5635**, before `if (filled && GetSettings().borrowAoNormals) {`:

[Stereo] bBorrowAoNormals: the rest of what the AO reads at a borrowed pixel (its compute pass binds the normals, slot 20, and the
motion vectors, slot 29, beside the depth and its last result: lk31's trace).

**Line 5646**, before `if (filled && g_dumpPending && GetSettings().dumpDepth) {`:

[Debug] bDumpDepth: the depth as the AO reads it, borrowed pixels filled (eye1-aodepth.raw, eyeN-depth.raw's "NGZ1" layout).

**Line 5691**, before `if (g_stereoFrame && g_dumpPending && GetSettings().dumpDepth) {`:

[Debug] bDumpDepth: each eye's AO as its passes leave it: every half-size target (the AO's passes run at half the eye's size).

**Line 5705**, before `static int s_said = -1;`:

A line the first time, and if a Render's dispatches never read the game's depth (its own was made for nothing).

**Line 5738**, before `void InstallAoFirstPerson()`:

[Stereo] iAoFirstPerson 1: the AO's Render hooked, and the depth kept after the first person's group.

**Line 5752**, before `void InstallBorrow()`:

[Stereo] bBorrowRightEye.

**Line 5763**, before `void LogBorrowed()`:

[Debug] bDumpDepth with bBorrowRightEye, at the dump frame: how much of the right eye was borrowed, in the log, and borrow-mask.pgm:
black where the right eye drew for itself, grey where it borrowed sky, white where it borrowed anything else.

**Line 5801**, before `struct PassStats`:

[Debug] bTracePasses: for each stage of the right eye's world, and its image-space pass, what the draws have bound. A pass could only
skip pixels by a stencil mask if a depth-stencil view is bound, or could be; compute dispatches can't be masked at all.

**Line 5807**, after `std::set<std::string> targets;`: the render targets drawn to: platform slot, size and format

**Line 5809**, after `std::map<std::string, std::pair<int, std::uint32_t>> forwardReads;`: the forward stage's draws by what each slot reads: how many, and the first's place

**Line 5811**, after `std::vector<std::pair<std::string, PassStats>> g_passStats;`: in the order the stages came

**Line 5819**, before `auto* const rd = RE::BSGraphics::GetRendererData();`:

the first UAV's and SRV's texture and size, to compare a compute pass's reach with the eye's (the AO's blur tiles)

**Line 5839**, before `std::string more;`:

and every other SRV bound, which the AO's normals showed were there (lk30)

**Line 5859**, before `{`:

which of the game's targets the pixel shader can read: does anything after the AO read its own depth (iAoFirstPerson)?

**Line 5892**, before `for (int k = 0; !found && rdr && r && k < 13; ++k) if (reinterpret_cast<ID3D11Resource*>(rdr->depthStencilTargets[k].texture) == r) { p.psReads.insert`:

and the depth targets (platform slot 2 is the main depth on 1.11.240): which the forward stage's water reads (21b)

**Line 5898**, before `ID3D11RenderTargetView* rtv0 = nullptr;`:

and what it draws to, and its pixel shader, so the water's draw can be told from a copy's

**Line 5911**, before `std::string tests = "no depth state";`:

and its depth and stencil tests: the stencil at borrowed pixels is 0, the left eye's isn't

**Line 5976**, before `if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {`:

The SAO effect's numbers (its UpdateParams, 0x14220cff0 in 1.11.240, fills +0xB0 to +0x10C from the frustum, the render
target manager's size at +0x20 and +0x24 and its dynamic resolution at +0xFB8 and +0xFBC), and that size.

**Line 6025**, before `ID3D11ShaderResourceView* was = nullptr;`:

[Stereo] bAoDepthView: the AO's dispatch that reads the game's depth (its first, linearising it into slot 39) reads NGVR's, and the
game's view goes back after, as the game caches what it bound.

**Line 6054**, before `using MenuDisplayFn = void (*)(void*);`:

[Debug] bTraceMenuDisplay: HUDMenu's PreDisplay (5), AdvanceMovie (4) and PostDisplay (6), each logged with its thread, the render
target bound (its index in the game's list, -1 for another, -2 for none) and the draws counted since PreDisplay.

**Line 6078**, after `if (index == -1 && res) {`: not the game's: its size and format, once each

**Line 6092**, after `if (!g_uiBindTrace && g_menuSaid.fetch_add(1) >= 40) return;`: and all of the frame [Debug] bTraceUiBinds traces

**Line 6151**, before `void InstallAoDepthView()`:

[Stereo] bAoDepthView: with bBorrowAoDepth (and borrowing) or iAoFirstPerson=1, the AO reads NGVR's own depth.

**Line 6163**, before `void GuardOrderedList(void* a_accumulator, std::uint32_t a_site)`:

[Game] bFixDrawListHang: each call of the game's back-to-front draw of a scene's sorted passes (FUN_1421d7120, nine callers)
checks the accumulator's ordered list first (OrderedListLogic.h), so a head left on it with a count of 0, or a node linked
twice, can't hold the draw in its loop for ever. Logged each time it writes the list: what was wrong, the head's shape and its
parent, the eye, and the view the draw sorts along.

**Line 6181**, before `std::string camera = "none";`:

NiAccumulator::camera (+0x10): which render this is. Its world place, and its x axis (the way an NiCamera looks).

**Line 6194**, before `void PlantOrderedListFault(void* a_accumulator)`:

[Debug] bPlantDrawListFault: once, in a stereo frame with the player in a cell, a list with passes on it gets the count 0 the
freezes had, just before the forward stage's sorted draw (and the guard, which runs after this).

**Line 6213**, before `template <std::uint32_t Site>`:

[Game] bFixDrawListHang inside the sorted draw's loop: each look for the next pass (FUN_142221890, called at 0x1421d71df and
0x1421d7217 with the batch renderer, the accumulator's +0xc8) checks for the freeze's state first, a head with a count of 0, in
two reads; the walk only then. tkk6 froze so with the check before the draw passing: the list went wrong inside the loop.
[Debug] bPlantDrawListFaultInLoop: once, in a stereo frame, the forward stage's list given that state at the loop's second look.

**Line 6298**, before `template <std::uint32_t Site>`:

[Stereo] bFoveatedShading: the lights, composite and forward stages' own hooks, unless bTraceStages has their sites.

**Line 6382**, before `std::string_view list = GetSettings().skipStage;`:

A list, comma-separated, of stages, each "name" (both eyes) or "name:0" / "name:1" (that eye only).

**Line 6403**, before `void InstallBorrowForward()`:

[Stereo] bBorrowBeforeForward: the forward stage's hook alone, unless bTraceStages put them all in.

**Line 6440**, before `struct EyeCameraHistory { const void* camera; bool jitter; std::array<std::uint8_t, 0x40> viewProj; std::array<std::uint8_t, 12> position; };`:

The renderer keeps one "previous frame" per camera: FUN_14182c050 moves current to previous, once per world render.
With two renders a frame, each eye's previous is the other eye's, and the motion vectors hold the distance between
the eyes: with a still head, x runs -0.17 to -0.07 of the picture. So each eye gets its own last frame put back first.

**Line 6446**, before `void LogEyeHistory(int a_eye, const char* a_base, std::uint32_t a_count)`:

[Debug] bLogEyeHistory: per eye and camera entry, the largest gap between this frame's view-projection (+0x150) and the last
(+0x190), and between the positions (+0x21c, +0x228), over 600 of that eye's shifts. Motion vectors come from these.

**Line 6519**, before `REL::THookVFT<bool(RE::ImageSpaceEffectTemporalAA*)>* g_taaActiveHook = nullptr;`:

TAA keeps one history; with two eyes through it per frame each eye reprojects the other's picture and smears.
Until each eye has its own history, [Stereo] bDisableTAA answers IsActive with false while stereo renders.

**Line 6529**, before `REL::THookVFT<bool(RE::ImageSpaceEffectBokehDepthOfField*)>* g_bokehActiveHook = nullptr;`:

[Stereo] bBokehDepthOfField=0. The game's caller sets the depth of field's strengths before its own image-space call (the
checks in ImageSpaceEffectBokehDepthOfField::IsActive, 0x142215b90, read the ImageSpaceManager's +0x10c and +0x11c), so in
workshop mode it runs in the right eye's pass and not the left's (wst2: effect 20 active in the right's only). After the colour
grading (effect 15) it moves the graded output into render target 3, which NGVR copies and encodes again (wst1).

**Line 6552**, before `auto** vtable = *reinterpret_cast<void***>(sc);`:

IDXGISwapChain's virtual table: IUnknown 0-2, IDXGIObject 3-6, IDXGIDeviceSubObject 7, Present 8.

**Line 6566**, before `static REL::THookVFT<bool(RE::ImageSpaceEffectTemporalAA*)> taaHook{ "ImageSpaceEffectTemporalAA::IsActive", REL::Offset{ RE::VTABLE::ImageSpaceEffect`:

ImageSpaceEffect's virtual table: 0 dtor, 1 Render, 2 Dispatch, 3 Setup, 4 Shutdown, 5 BorrowTextures,
6 ReturnTextures, 7 UpdateComputeShaderParam, 8 IsActive (RE/I/ImageSpaceEffect.h).

**Line 6572**, before `static REL::THookVFT<bool(RE::ImageSpaceEffectBokehDepthOfField*)> bokehHook{ "ImageSpaceEffectBokehDepthOfField::IsActive",`:

CommonLibF4's VTABLE::ImageSpaceEffectBokehDepthOfField (ID 795043, 0x142915fc0), whose RTTI in the exe is
.?AVImageSpaceEffectBokehDepthOfField@@; slot 8, 0x142215b90.

**Line 6589**, after `if (const auto& s = GetSettings(); s.bookWorld && s.bookNoteText) { InstallDrawHooks(); InstallOmSetHook(); }`: [Book] bNoteText

**Line 6591**, after `InstallDrawHooks();`: [UI] bInspectNoGameCopy

**Line 6596**, before `InstallDrawHooks();`:

[Stereo] bSinglePass: the left eye's G-buffer binds swapped and its draws made again for the right eye

**Line 6603**, after `if (GetSettings().traceGpu && GetSettings().traceGpuPasses) {`: [Debug] bTraceGpuPasses: marks at the targets' changes and the dispatches

**Line 6618**, after `InstallOwnImageHook();`: [UI] sOwnImageMenus

**Line 6619**, before `if (const auto& s = GetSettings(); g_menuRender && s.ownImageHoldFrames > 0 && !s.ownImageMenus.empty()) {`:

[UI] iOwnImageHoldFrames: a menu's draw cut short is told by its draws, counted by the hooks on the draw calls (in only for some
settings before: the repo INI's run counted none, mbx4).

**Line 6628**, after `else shaderpatch::LogCounts();`: [Stereo] fNormalAwayLimit's count

**Line 6629**, before `if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {`:

DrawWorld::Render_PreUI (CommonLibF4 ID 2318321, 0x1421f9c90 in 1.11.240) has one caller, re/text.asm
`call 0x1421f9c90` at 0x140c3831a: the frame's world render, before the UI.

**Line 6632**, before `static REL::THook<void(RE::BSGraphics::State*)> shiftHook{ "BSGraphics::State shift cameras", REL::Offset{ 0x21f32dd }, 0, &HookedShiftCameras };`:

FUN_14182c050 has three callers (re/text.asm); this one, 0x1421f32dd in FUN_1421f30b0, is the one each eye's world render goes through.

**Line 6641**, before `static REL::THook<bool()> pc0{ "BSPreCulledObjects::QEnabled call 1", REL::Offset{ 0x21f9d05 }, 0, &HookedPrecullEnabled<0> };`:

BSPreCulledObjects::QEnabled (ID 2317324) is called twice inside Render_PreUI (re/text.asm 0x1421f9d05 and
0x1421f9f40): the precull setup and the accumulation both ask it.

**Line 6648**, before `static REL::THook<void()> hook2{ "DrawWorld::Imagespace call", REL::Offset{ 0xc383c2 }, 0, &HookedImagespace };`:

The same caller runs DrawWorld::Imagespace (ID 2318322, 0x1421fa200) at 0x140c383c2, after the world render;
the tonemapped picture is on the back buffer after it, still without the UI.

**Line 6655**, after `uilists::Install();`: [Stereo] bGuardUiLists, [Debug] bTraceUiLists

**Line 6661**, after `InstallImageSpaceTail();`: [Stereo] bImageSpaceTailOnce

**Line 6684**, before `bool MenuDrawHooked() { return g_menuRender != nullptr; }`:

[Scope] bGameReticle: NGVR's reticle menu is opened only with the menus' draw hooked, which keeps its picture off the HUD.
