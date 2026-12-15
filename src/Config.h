#pragma once
// Config.h - NGVR's settings. Every tunable in the mod lives here with its code default; NGVR.ini overrides.
#include <vector>
#include "ArmLogic.h"
#include "WristLogic.h"
#include "BodyLogic.h"
#include "PostureLogic.h"
#include "HandLogic.h"
#include "RecoilLogic.h"
#include "ConfigLogic.h"
#include "WorkshopLogic.h"

namespace ngvr
{
    struct Settings
    {
        // [General]
        bool        enabled = true;
        bool        harnessOnly = false;   // [General] only the [Debug] test harness: no headset, no other hook or setting
        int         logLevel = 1;          // 0 trace, 1 debug, 2 info, 3 warn, 4 error
        bool        watchFile = true;      // [General] bWatchFile: NGVR.ini saved while the game runs is read again (WatchSettingsFile)
        // [VR]
        bool        vrEnabled = true;      // open a headset session at all (0 = plain flat game with the plugin loaded)
        std::string backend = "openvr";    // openvr | openxr | none
        bool        latePoseWait = false;  // [VR] bLatePoseWait: the pose wait made as the world's render starts, not after the present
        bool        lateHandoff = false;   // [VR] bLateHandoff: with bLatePoseWait, PostPresentHandoff after the submit (dev)
        bool        waitAtGBuffer = false; // [VR] bWaitAtGBuffer: with bLatePoseWait, poses predicted at the world's render, the wait at the left eye's G-buffer
        bool        waitWhenLate = false;       // [VR] bWaitWhenLate: with bWaitAtGBuffer, the wait at the G-buffer only while the frames run late without it (WaitLogic.h)
        float       waitLateShare = 0.01f;      // [VR] fWaitLateShare: a window's mean over the period by more than this share is late (dev)
        float       waitFirstProbeSeconds = 5.0f;   // [VR] fWaitFirstProbeSeconds: on, this long before it's tried off (dev)
        float       waitMaxProbeSeconds = 60.0f;    // [VR] fWaitMaxProbeSeconds: failed tries double the time to the next, to this (dev)
        bool        ownHeadPrediction = false;  // [VR] bOwnHeadPrediction: with bWaitAtGBuffer, the head told ahead from its own samples when the runtime gives it no velocity (ALVR snaps it back: shudder)
        float       ownHeadGain = 0.75f;        // [VR] fOwnHeadGain: how much of the fitted turn rate is told ahead (dev)
        float       ownHeadWindowMs = 40.0f;    // [VR] fOwnHeadWindowMs: the samples the turn rate is fitted over (dev)
        bool        submitPredictedPose = true; // [VR] bSubmitPredictedPose: with bWaitAtGBuffer, the frame submitted with its pose (dev)
        bool        markSubmittedPose = false;  // [VR] bMarkSubmittedPose: that pose moved 0.01 mm, so the compositor's report of it is its own (dev)
        bool        logHeadPoses = false;       // [VR] bLogHeadPoses: the head's poses at each predict, wait and submit to NGVR-HeadPoses-date-time.csv (dev)
        int         waitSite = 0;               // [VR] iWaitSite: with bWaitAtGBuffer, 0 at the left eye's G-buffer, 1 before the left eye (the camera from the wait) (dev)
        std::string openxrHandPose = "grip";             // [VR] sOpenXRHandPose: grip or aim, the OpenXR pose that stands for OpenVR's controller
        std::string openxrHandOffset = "0,0,0,0,0,0";    // [VR] sOpenXRHandOffset: metres right, up, back, then degrees up, left, rolled right
        std::string openxrSpace = "stage";               // [VR] sOpenXRSpace: stage (the floor at 0) or local
        bool        requireHeadset = false; // 1 = refuse to run without a headset; 0 = carry on flat if the runtime fails
        bool        shutdownOnQuit = true;  // [VR] bShutdownOnQuit: the headset's session closed as the game starts to quit
        bool        holdHeadWhenOff = false;   // [VR] bHoldHeadWhenOff: while the headset's activity level says it's not worn, the head stays where it last was worn
        // [PerfMeter]: a meter beside the off hand (PerfMeter.h)
        bool        perfMeter = false;          // [PerfMeter] bEnabled: the frame's CPU and GPU time against the headset's period, DLSS, the wait, reprojections
        float       perfMeterMount[6]{ 0.1f, -0.01f, 0.03f, -43.0f, 32.0f, 0.0f };   // [PerfMeter] sMount: on the off hand, as [HandHud]'s sMount
        float       perfMeterWidth = 0.1f;      // [PerfMeter] fWidth: metres across
        float       perfMeterUpdateSeconds = 0.25f;   // [PerfMeter] fUpdateSeconds: how often its figures are taken (dev)
        bool        perfMeterMenusApart = true;       // [PerfMeter] bMenusApart: reprojections at menus and loads on a line of their own
        float       perfMeterMenuSeconds = 1.0f;      // [PerfMeter] fMenuSeconds: how near a menu's opening or closing a frame is at it (dev)
        bool        perfMeterLog = false;             // [PerfMeter] bLog: log the reprojected counts as they change (dev)
        // [Camera]
        bool        headTracking = true;
        bool        treeEditsBetweenRenders = false;   // [Camera] bTreeEditsBetweenRenders: Throw, Grab and Reload's update skips a frame while the world's drawn
        bool        heightFromHeadset = true;  // the camera's height is the headset's above the floor (plus fHeightOffset)
        float       heightOffset = 0.0f;   // metres added to the headset's height (seated play)
        float       sneakDropCm = 0.0f;    // [Camera] how far the view lowers while sneaking; 0 = it doesn't
        float       powerArmorHeightOffset = 0.28f;   // and in power armor, whose eyes are higher
        bool        powerArmorHeightHeld = false;     // [Camera] bPowerArmorHeightHeld: a held view keeps the armor's height it began with
        float       worldScale = 1.0f;     // game metres (70 units) to a real metre, 1.0 = the game's own scale; larger makes the world look smaller
        int         cameraForwardAxis = 2; // which local axis of the camera root node looks forward: 1 x, 2 y, 3 z, negative for the opposite
        int         cameraUpAxis = 3;      // (measured in the game: forward +y, up +z, right +x; a wrong-handed triad makes a
        int         cameraRightAxis = 1;   //  reflection, which culls the front faces of single-sided meshes such as roads)
        // [Stereo]
        bool        eyesBeforeUI = true;   // the headset gets the world before the 2D UI is drawn on it
        int         blackAfterPresents = 0; // [Stereo] iBlackAfterPresents: after this many presents in a row with no world render, while a menu needs the panel, the eyes are black with the panel (0 = never)
        bool        stereo = true;         // render the world once per eye (0 = the same flat picture in both eyes)
        bool        stereoLockImagespace = true;  // take the renderer lock around our extra image-space pass, as the game does
        bool        stereoWaitForUiJob = false;   // [Stereo] bWaitForUiJob: our extra image-space passes and the UI's job never run at once; hooked at load
        bool        guardUiLists = false;   // [Stereo] bGuardUiLists: the 3D menu renderers' glass-shape lists aren't emptied while a walk reads them (UiLists.h); at load
        int         worldTarget = 3;      // the render target holding the tonemapped world after Imagespace (1.11.240: 3)
        std::vector<std::string> worldTargetOnlyMenus{ "ContainerMenu", "BarterMenu", "PipboyMenu", "ExamineMenu" };   // [Stereo] sWorldTargetOnlyMenus: while one is open, the eyes take worldTarget, never worldTargetOther
        int         worldTargetOther = 4;  // [Stereo] iWorldTargetOther: the other target the image-space pass may end in (1.11.240: 4); -1 = always worldTarget
        bool        uprightParticles = false;   // [Stereo] bUprightParticles: particle sprites turned by the view without the head's roll
        bool        lateHeadPose = true;   // the camera takes the newest head pose just before the eyes are drawn
        bool        logHeadLag = false;    // [Debug] log the head against the camera in the renderer's matrices
        bool        logEyeHistory = false; // [Debug] bLogEyeHistory: each eye's camera entries, this frame's against the last, once the shift is done
        float       logSlowWorkMs = 0;      // [Debug] fLogSlowWorkMs: NGVR's per-frame calls longer than this logged (SlowWork.h); 0 = off
        float       logHeadLagAfter = 0;   // [Debug] fLogHeadLagAfterSeconds: from this long after a load instead of the 1000th frame; 0 = the 1000th
        int         traceAfterPause = 0;   // [Debug] a line for each of this many world renders after the game unpauses (0 = none)
        bool        useEyeFrustum = true;  // each eye rendered with the headset's projection (0 = the game's own FOV, for tests)
        float       dumpEverySeconds = 0;  // after fDumpAfterSeconds, a flipbook at this interval
        float       dynamicResTest = 0;    // [Debug] fDynamicResTest: the left eye at the renderer's dynamic resolution, this ratio a side; 0 = off
        int         dynamicResTestMode = 1; // [Debug] iDynamicResTestMode: 1 = its world render only, 2 = its image-space too, 3 = both eyes into DLSS
        bool        dynamicResViewport = true;    // [Debug] bDynamicResViewport: mode 3 sets the renderer's dynamic viewport as the default before each eye
        std::string dlssSwitchTest;        // [Debug] sDlssSwitchTest: "SECONDS:PRESET", DLSS's model changed mid-run, the frames around it logged
        float       dlssExtentTest = 0;    // [Debug] fDlssExtentTest: every other frame DLSS's input extent this share a side
        bool        dlss = false;          // [DLSS] start NVIDIA Streamline, if its DLLs are installed
        std::string dlssFolder = "NGVR_Streamline";   // [DLSS] where they are, under Data/F4SE/Plugins
        int         dlssLogLevel = 1;      // [DLSS] Streamline's log: 0 off, 1 errors and warnings, 2 everything
        std::string dlssMode = "DLAA";     // [DLSS] DLAA, Quality, Balanced, Performance, UltraPerformance
        std::string dlssPreset = "Default";   // [DLSS] NVIDIA's model: Default, J, K, L, M
        float       dlssRenderFraction = 0;   // [DLSS] how much of each eye's width and height to render, instead of what sMode asks. 0 = what sMode asks. Live, under fRenderFractionMax
        float       dlssRenderFractionMax = 0;   // [DLSS] fRenderFractionMax (at load): the share of each side the render targets are made at. 0 = what the start's sMode and fRenderFraction draw
        bool        dlssMipBias = true;    // [DLSS] sample textures sharper while DLSS runs, DLAA included
        bool        dlssWorkshopDepth = true;   // [DLSS] bWorkshopDepth: in workshop mode DLSS reads each eye's depth copied at the world's end (the game clears it)
        float       dlssMipBiasValue = 0;  // [DLSS] the bias itself. 0 = NVIDIA's guide: log2 of the render fraction, minus 1
        bool        dlssDynamic = false;   // [DLSS] bDynamic: the world drawn smaller while the GPU can't keep the headset's rate, DLSS upscaling it (DynamicResLogic.h)
        float       dlssDynamicModelBelow = 0.667f;   // [DLSS] fDynamicModelBelow: under this share of each side of the eye bDynamic runs sDynamicLowModel; 0 = never
        std::string dlssDynamicLowModel = "M";         // [DLSS] sDynamicLowModel
        bool        dlssDynamicUltra = true;           // [DLSS] bDynamicUltra: at the floor and still late, UltraPerformance's third
        std::string dlssDynamicUltraModel = "Default"; // [DLSS] sDynamicUltraModel: the model there
        bool        dlssDynamicRungViewports = true;   // [DLSS] bDynamicRungViewports: each of those its own DLSS, made once, so a switch doesn't make one again
        float       dlssDynamicMin = 0.5f; // [DLSS] fDynamicMin: the least share of each side drawn, never under what the mode's DLSS allows
        float       dlssDynamicStep = 0.05f;      // [DLSS] fDynamicStep (dev): a step's share of each side
        int         dlssDynamicWindow = 45;       // [DLSS] iDynamicWindow (dev): frames judged together
        float       dlssDynamicLateShare = 0.05f; // [DLSS] fDynamicLateShare (dev): a window's late frames past which it may step down
        float       dlssDynamicDownShare = 0.9f;  // [DLSS] fDynamicDownShare (dev): the GPU's span over the period past which it may step down
        float       dlssDynamicUpShare = 0.85f;   // [DLSS] fDynamicUpShare (dev): the span expected a step up, over the period, under which it steps up
        float       dlssDynamicHoldSeconds = 5;   // [DLSS] fDynamicHoldSeconds (dev): no step down for this long after one is undone
        bool        dlssDynamicDrawnFallback = true;    // [DLSS] bDynamicDrawnFallback (dev): a viewport well under the ask taken as the last good size
        bool        dlssDynamicKeepRatio = true;        // [DLSS] bDynamicKeepRatio (dev): the game's own ratio step skipped while the eyes draw at bDynamic's
        bool        dlssDynamicWholeWithScope = true;   // [DLSS] bDynamicWholeWithScope (dev): the whole size while [Scope] bRender's picture renders
        bool        dlssDynamicFreshUvs = false;   // [DLSS] bDynamicFreshUvs (dev): after [Scope] bRender's picture, the eyes upload their own screen texture coordinates
        std::vector<std::string> dlssDynamicWholeMenus{ "ContainerMenu", "BarterMenu", "ExamineMenu", "PipboyMenu", "LooksMenu", "PowerArmorModMenu" };   // [DLSS] sDynamicWholeMenus (dev): the whole size while one's open
        int         dlssJitterPhases = 32; // [DLSS] how many steps the camera's jitter takes before it repeats, per eye
        int         dlssMotionTarget = 29; // [DLSS] the render target slot holding the game's motion vectors
        int         dlssDepthTarget = 1;   // [DLSS] the depth target, as a logical ID (1 = kMain), not a platform slot
        float       dlssMotionScaleX = 1;  // [DLSS] motion vectors to DLSS's units and direction
        float       dlssMotionScaleY = 1;
        bool        dlssDepthInverted = false;   // [DLSS] nearer is a higher depth value
        float       dlssJitterSignX = 1;   // [DLSS] test: which way DLSS is told the sample moved
        float       dlssJitterSignY = 1;
        bool        dlssSkyCameraMotion = true;   // [DLSS] bSkyCameraMotion: the sky's motion vectors made the camera's move before DLSS reads them
        bool        dlssInterfaceNoJitter = true;   // [DLSS] bInterfaceNoJitter: no sample offset in the game's interface calls (a menu's item)
        float       dlssResetDistance = 300;   // [DLSS] a camera jump this far in one frame, in game units, starts its history again
        bool        zPrePass = false;      // [Stereo] the game's z-prepass; off, the G-buffer writes depth itself
        float       normalAwayLimit = 0.95f;   // [Stereo] fNormalAwayLimit: how far a G-buffer normal may lean away from the view's centre line (the game: 0)
        bool        ambientOcclusion = true;  // [Stereo] the game's ambient occlusion
        bool        aoForRain = true;         // [Stereo] bAoForRain: with AO and SSR both off, wet surfaces get a blank AO picture; without one the game's rain whitens them
        bool        aoRunsInWet = false;      // [Stereo] bAoRunsInWet: with bAoForRain, the AO itself runs while surfaces are wet, instead of the blank picture
        float       sharpen = 0.5f;           // [Stereo] contrast adaptive sharpening of each eye, 0 to 1; 0 = none
        bool        screenSpaceReflections = false;  // [Stereo] the game's SSR, which each eye would trace in its own view
        bool        clearZPrepass = true;  // [Stereo] clear the z-prepass list between the eyes, or the right eye redraws the left's
        bool        sunShadowsOnce = true;  // [Stereo] the right eye uses the left eye's sun shadow maps
        bool        rightEyeLights = false; // [Stereo] the right eye keeps the left eye's precull light visibility
        bool        perEyeTemporal = true; // [Stereo] each eye's motion vectors compare with its own last frame, not the other eye's
        bool        firstPersonHistory = false; // [Stereo] the first person's previousWorld is where each eye last drew it, not where NGVR's updates left it
        bool        borrowRightEye = false; // [Stereo] the right eye takes from the left eye the pixels the left eye saw, and draws only the rest
        bool        borrowAoDepth = false;  // [Stereo] with borrowing, the right eye's AO reads the borrowed depth, not the near plane
        bool        aoLeftEyeOnly = false;  // [Debug] bAoLeftEyeOnly: the right eye's AO skipped, the left eye's as the flat game runs it
        bool        aoOwnHistory = false;  // [Stereo] bAoOwnHistory: each eye's AO steadied by its own last result, not the other eye's
        int         aoFirstPerson = 0;     // [Stereo] iAoFirstPerson: 0 the game's AO sees the arms and weapon; 1 they read as the far plane to it
        bool        aoDepthView = false;   // [Stereo] bAoDepthView: the AO reads NGVR's own depth (borrowed filled, first person far), not the game's written and put back
        bool        foveatedShading = false;   // [Stereo] bFoveatedShading: the world's outer view shaded coarser, through NGVR's own DXVK build
        float       foveatedInner = 0.6f;   // [Stereo] fFoveatedInner: full rate within this of each eye's axis, in half-images
        float       foveatedOuter = 2.0f;   // [Stereo] fFoveatedOuter: 2x2 out to this, 4x4 beyond (2: never 4x4)
        bool        foveatedForward = false;   // [Stereo] bFoveatedForward: the forward stage (effects, glass, particles) foveated too
        int         foveatedStages = 15;    // [Debug] iFoveatedStages: which world stages, bits: 1 G-buffer, 2 lights, 4 composite, 8 forward
        bool        borrowAoNormals = false;  // [Stereo] bBorrowAoNormals: and the left eye's normals and motion at borrowed pixels
        int         borrowColourTarget = 4; // [Stereo] the render target slot holding the lit world before image-space (1.11.240: 4)
        float       borrowFirstPersonDepth = 0.01f;   // [Stereo] depth under this is the first person, which the right eye always draws for itself
        float       borrowFirstPersonNear = 0.1f;     // [Stereo] metres: the nearest the first person comes to the eyes
        float       borrowNearMetres = 1.5f;          // [Stereo] with bFirstPersonInWorld, what's nearer than this counts as the first person
        int         borrowMargin = 16;     // [Stereo] pixels added round the first person's zone
        bool        borrowEdgeZone = false; // [Stereo] where the left eye's first person leaves by its right edge, the rows below keep the strip past it for the right eye
        bool        borrowEdgeParts = false; // [Stereo] the rows where the right eye's own hands, forearms and what's held reach past the left eye's right edge keep that strip too
        bool        borrowMotionFix = true; // [Stereo] the borrowed pixels' motion vectors corrected from the left eye's to the right eye's
        int         borrowCrackWidth = 1;  // [Stereo] gaps this many pixels wide between borrowed pixels on one surface are borrowed too
        bool        borrowHighlight = false;   // [Stereo] the right eye's borrowed pixels get the left eye's VATS and workshop highlight mask
        bool        borrowBeforeForward = true;   // [Stereo] with borrowRightEye, the left eye kept and the right composed before the forward stage
        bool        borrowWaterTarget = true;   // [Stereo] bBorrowWaterTarget: with borrowBeforeForward, render target 24 filled at borrowed pixels for the water
        bool        borrowBeforeForwardOwnSky = true;   // [Stereo] with borrowBeforeForward, the sky's pixels not borrowed: the right eye draws its own
        int         borrowHighlightTarget = 15; // [Stereo] that mask's render target, a logical id
        float       borrowCrackTolerance = 0.02f;   // [Stereo] how far apart in depth, as a share, a gap's two sides can be and be one surface
        bool        borrowShowMask = false; // [Debug] the right eye's borrowed pixels tinted magenta
        int         borrowStencilTest = -1; // [Debug] iBorrowStencilTest: this stencil value written at the right eye's borrowed pixels by the compose; -1 none
        int         borrowFillTarget = -1;  // [Debug] iBorrowFillTarget: this render target (platform slot) filled from the left eye's at borrowed pixels too; -1 none
        bool        borrowAlternate = false; // [Debug] borrow only in odd GPU timer windows, to compare with and without in one run
        std::vector<int> uiEyeSizeTargets;   // [Stereo] sUiEyeSizeTargets: stay at the eye's size when DLSS renders the world smaller
        bool        uiOwnDepth = true;     // [UI] the UI gets its own depth target when DLSS renders the world smaller than the eye
        std::vector<std::string> itemWorldDepthMenus{ "ExamineMenu" };   // [UI] sItemWorldDepthMenus (dev): with one open, the interface's first call keeps the world's depth
        bool        traceUiBinds = false;  // [Debug] what the UI binds after the world, once, at iDumpFrame
        bool        traceGpu = false;      // [Debug] GPU milliseconds for each stretch of a stereo frame, in the log
        bool        traceGpuFlush = false; // [Debug] bTraceGpuFlush: each stamp sent to the GPU at once, so a stretch with no draws shows its idle
        bool        traceGpuPasses = false; // [Debug] bTraceGpuPasses: with bTraceGpu, the whole frame's GPU time by pass, the costliest in the log
        bool        keepLeftLists = false; // [Debug] bKeepLeftLists: the left eye's scene lists kept through its draw (lever 1's spike)
        bool        menuShowDevSettings = false;   // [Menu] bShowDevSettings: the menu lists developers' settings (ConfigDev.h) too
        bool        traceMenuDisplay = false;   // [Debug] bTraceMenuDisplay: around HUDMenu's PreDisplay and PostDisplay, the thread, target and draws
        bool        logParticleAxes = false;   // [Debug] bLogParticleAxes: the particle builder's view axes, every 600th call
        bool        borrowAoKeepFill = false;  // [Debug] bBorrowAoKeepFill: bBorrowAoDepth's filled depth left in after the AO, a test of where its seam comes from
        bool        whereOnF10 = false;        // [Debug] bWhereOnF10: F10 logs where the player, head and controllers are, and the harness input for it
        bool        wherePipboyModels = true;  // [Debug] bWherePipboyModels (dev): with bWhereOnF10, each Pip-Boy mesh's hidden, fade and alpha too
        bool        logMenuSounds = false;     // [Debug] bLogMenuSounds (dev): every UIUtils::PlayMenuSound name, for tests
        bool        logRolloverColours = false; // [Debug] bLogRolloverColours (dev): the HUD rollover's colours as it changes
        bool        logGraphEvents = false;    // [Debug] bLogGraphEvents (dev): every animation graph event the player's sink gets, for tests
        bool        atomicMenuRef = true;   // [Debug] bAtomicMenuRef: 0 = NGVR takes its references to menus as CommonLibF4 does, unlocked, test only (MenuRef.h)
        bool        logStretch = false;     // [Debug] bLogStretch: in VATS, once a second, how far the nearby actors' cloth bones (hair) reach from their heads
        bool        logRenderers = false;   // [Debug] bLogRenderers: each named Interface3D renderer's target and modes, as they change
        bool        traceUiLists = false;   // [Debug] bTraceUiLists: each emptying of a 3D menu renderer's glass-shape list, its thread, and walks it overlapped (UiLists.h); at load
        bool        tracePasses = false;   // [Debug] once, what the right eye's draws have bound, by stage, and its dispatches
        bool        maskDepthBounds = false; // [Debug] test only: with fMaskRightEye, a third window state adds the depth bounds test
        float       maskRightEye = 0.0f;   // [Debug] test only: this share of the right eye's width gets no world draws, in every other GPU timer window
        bool        traceWaits = false;    // [Debug] what the render thread blocks on, by return address, in the log
        bool        traceVisQuery = false; // [Debug] bTraceVisQuery: the game's culling jobs and the render thread's wait for them, timed
        bool        traceCull = false;     // [Debug] the frustum the camera holds and the one the cell cull reads, in the log
        bool        traceD3dCalls = false; // [Debug] D3D calls a frame on the immediate context, by method, and how buffers are mapped, in the log
        bool        traceSameDiscards = false; // [Debug] bTraceSameDiscards: with bTraceD3dCalls, constant buffers rewritten with the bytes they had, counted
        std::string findConstantFloats;   // [Debug] sFindConstantFloats: with bTraceSameDiscards, "lo:hi,..." ranges of floats looked for in those buffers
        int         sampleRenderThread = 0; // [Debug] iSampleRenderThread: samples a second of the render thread's instruction pointer, logged by place
        int         sampleBlocks = 80;     // [Debug] iSampleBlocks: how many of the busiest 64-byte blocks it logs
        int         sampleOtherThreads = 0; // [Debug] iSampleOtherThreads: with it, the busiest this many other threads sampled too
        std::string pixelTrace;            // [Debug] eye,x,y,wait[,through]: one pixel's history through one eye (2 both) after that many frames or at the first dump frame, in the log
        bool        logNonFinite = false;  // [Debug] at the dump frame, each eye's scene colour's infinite and not-a-number texels counted, before image-space
        std::string findShapes;            // [Debug] sFindShapes: shapes named with these words, anywhere in the scene, logged at the flipbook's frames
        std::string cullNodes;             // [Debug] names of nodes, under the weapon in the hand or a flame's of the player's, to leave undrawn, ',' separated
        std::string skipStage;             // [Debug] a stage named by bTraceStages to leave undrawn, to find what paints what; needs bTraceStages
        bool        traceDepth = false;    // [Debug] the depth states each stage's draws use, in the log; needs bTraceStages
        bool        traceStages = false;   // [Debug] main thread time and draw calls for each stage of each eye's world render, in the log
        bool        shaderCensus = false;  // [Debug] bShaderCensus: with bTraceStages, the vertex shaders the left eye's G-buffer draws most
        std::string shaderReplace;         // [Debug] sShaderReplace: checksum=file pairs, vertex shaders of the game's made from other bytecode
        bool        logFrameConstants = false;   // [Debug] bLogFrameConstants: with bTraceStages, one frame's per-frame and per-object constants, the eyes compared
        std::string singlePassShader;      // [Debug] sSinglePassShader: checksum=file, the doubled vertex shader for one of the game's (iSinglePassTest)
        int         singlePassTest = 0;      // [Debug] iSinglePassTest: 1 that shader's G-buffer draws doubled into a side-by-side target and compared, 2 the control, 3 by viewport index
        int         singlePassReplay = 0;    // [Debug] iSinglePassReplay: 1 each left-eye G-buffer draw drawn again with the right eye's block, 2 the binds alone (timing)
        bool        singlePass = false;      // [Stereo] bSinglePass: the world's G-buffer drawn once for both eyes (OnePass.h)
        int         singlePassCheck = 0;     // [Debug] iSinglePassCheck: 1 every 600 frames the right eye's G-buffer drawn after and compared, 2 the control (buffer 12 not written)
        int         singlePassStencilBits = 0x81;   // [Debug] iSinglePassStencilBits: the stencil bits the copies carry
        int         singlePassCopy = 0;      // [Debug] iSinglePassCopy: 1 the left eye's G-buffer copied into a side half, cleared and copied back; 2 the control, not back
        int         rightCameraBlock = 0;        // [Debug] iRightCameraBlock: 1 the right eye's G-buffer uploads of buffer 12 made from the left eye's, 2 the same with the offset change doubled (the control), 3 compared only
        bool        traceMotion = false;   // [Debug] the game's motion vectors beside what the camera matrices predict, in the log, with DLSS on
        bool        traceTaa = false;      // [Debug] what the game's TAA pass has bound when it draws: the inputs DLSS needs
        bool        noTaaAlways = false;   // [Debug] TAA off in flat frames too, to compare one eye with stereo fairly
        bool        disableTAA = true;     // turn the game's temporal AA off while rendering stereo (its history smears between eyes)
        bool        edgeAntialias = false; // [Stereo] bEdgeAntialias: NGVR's own edge smoothing on each eye while DLSS isn't running
        bool        bokehDepthOfField = true;   // [Stereo] 0 = the game's bokeh depth of field answers inactive while stereo renders (workshop mode's right eye)
        bool        depthOfField = false;         // the game's, which blurs what's close
        bool        motionBlur = false;           // the game's
        bool        radialBlur = false;           // the game's, an explosion's or a hit's: a blur round the screen's middle, which in a headset turns with the head
        bool        godRays = false;              // the game's volumetric lighting: hard-edged sheets of haze across the sky at the eyes' view
        int         precull = 0;           // precomputed visibility while stereo renders: 0 as the game, 1 off, 2 the second eye reuses the first's
        float       eyeOffsetScale = 1.0f; // scales the eye-to-head offset (0 = both eyes from the head, a test setting)
        bool        beginSecondEye = false; // run DrawWorld::Begin again before the second eye's world render (a test setting)
        bool        skyOnEye = true;        // the sky's dome is centred on each eye, so it's infinitely far away (0 = on the head, as the game leaves it)
        bool        cullPerEye = true;      // give the culling processes each eye's frustum (0 = the head's, set once a frame)
        bool        cullWholeView = true;   // between renders the camera's frustum, which the game culls the cells from, holds what both eyes see (0 = the game's narrower view)
        float       cullMargin = 1.15f;     // and this much more than the eyes' tangents, for a head still turning when it's drawn
        // [Hands]
        bool        handsEnabled = true;    // the first-person arms and weapon on the controllers
        float       gripPitch = -40, gripYaw = 0, gripRoll = 0;  // the gun against the controller, degrees; negative pitch tips the barrel down
        float       gripX = 0, gripY = 0, gripZ = 0;             // and its place, metres: the controller's right, up and back
        float       armScale = 1;           // the arm's bones against the skeleton's, for where the elbow goes
        float       powerArmorForearmScale = 1; // [Hands] fPowerArmorForearmScale: in power armor, the forearms drawn this many times as thick, their length kept
        float       elbowOut = 0.5f, elbowBack = 0.2f, elbowDown = 1;  // the way the elbows stick out, against the body
        float       forearmTwist = 0.67f;   // how much of the wrist's roll the forearm takes up
        bool        frikArms = false;       // FRIK's arm solve: the shoulder reaches after the hand and the elbow follows the wrist (ArmLogic.h)
        bool        logArms = false;        // each arm's wrist bend and roll and its elbow against the shoulder, twice a second
        bool        handParentFromSkeleton = true;   // an arm whose hand hangs off ForeArm1 (the power armor body's) laid as it is, its forearm that one bone
        bool        wristAwareElbow = true; // the solved elbow turned round the shoulder-to-hand line for a wrist that can be made (WristLogic.h)
        arm::wrist::Settings wrist;
        arm::Settings frikArm;              // and its tunables
        bool        handDamping = false;    // FRIK's hand damping: the controllers' poses eased each frame, against shake (ArmLogic.h's Damp)
        bool        untrackedAtSide = true;  // bUntrackedAtSide: a hand whose controller lost tracking hangs at the side
        float       untrackedHoldSeconds = 0.5f, untrackedDropSeconds = 0.4f;   // fUntrackedHoldSeconds, fUntrackedDropSeconds
        float       untrackedSide = 0.4f, untrackedDown = 0.72f, untrackedForward = 0.0f;   // fUntrackedSide, fUntrackedDown, fUntrackedForward (m)
        float       handDampingRotation = 0.6f, handDampingTranslation = 0.6f;   // how much of last frame's turn and place each keeps, at 90 Hz
        float       meleePitch = -40, meleeYaw = 0, meleeRoll = 0, meleeX = 0, meleeY = 0, meleeZ = 0;   // the hand on the controller with something swung
        bool        strayWeaponInHand = true;   // [Hands] bStrayWeaponInHand: a weapon model the game hung on the first-person root goes on the weapon bone
        float       swungTurnPitch = 0, swungTurnYaw = 0, swungTurnRoll = 0;   // [Hands] fSwungTurn{Pitch,Yaw,Roll}Degrees: every melee weapon turned in the hand
        float       adjustHoldSeconds = 2.0f;    // holding both sticks in this long starts and stops adjusting; 0: never
        float       adjustDegreesPerSecond = 15.0f, adjustMetresPerSecond = 0.03f;
        bool        fingers = true;               // the fingers follow the controller
        float       fingerSeconds = 0.08f;        // a finger takes this long to close from open
        float       fingerRestCurl = 0;           // how closed a finger stays with nothing on it, 0 to 1
        float       fingerTouchCurl = 0.35f;      // how closed a finger is resting on its control
        float       thumbCurlA = 0.7f;            // how closed the thumb is on A or X, on B or Y, and on the stick
        float       thumbCurlB = 0.2f;
        float       thumbCurlStick = 0.4f;
        bool        bodyEnabled = true;           // the third-person model as your own body
        bool        bodyPowerArmor = true;        // a body in power armor too
        bool        bodyHeadFollowsGaze = true;   // a head you can see looks where you look
        bool        bodyHideHead = true;          // not the head, which the camera is inside
        bool        bodyHideWeapon = true;        // not its weapon in the hand, since the first-person one is there
        bool        bodyArms = true;              // its arms on the controllers too
        bool        bodyHideLowPipboy = true;     // bHideLowPipboy: with bArms, its own low Pip-Boy hidden in first person (the first person's is on that wrist)
        bool        bodyHideHands = true;         // its hands shrunk away, since the first-person ones are there
        bool        bodyFirstPersonArmFollows = true;   // the first-person forearm lies along the body's, from its elbow, so one arm shows
        bool        bodyFirstPersonForearmKeepsLength = true;   // and along a longer one (the power armor body's), its elbow slides towards the hand to keep its own length
        bool        bodyLogFace = false;          // [Body] bLogFace (dev): what's under the face node, as it changes
        bool        bodyFoldFirstPersonArm = true;// the first-person arm's mesh ends at the elbow, and the body's arm goes on from there
        float       bodyKneeOut = 0.2f;           // knees go this far out for each unit forward as they bend
        float       bodyCrouchMost = 45;          // the hips drop this far at most, for a head lower than the model's eyes
        bool        frikPosture = false;          // FRIK's posture: the torso pitches forward and the hips go back as the head comes down (PostureLogic.h)
        posture::Settings posture;                // and its tunables
        float       nearUnits = 3;                // the world's near plane; 0 leaves the game's 15
        body::WalkSettings bodyWalk;              // how the feet step
        bool        bodyFeetOnGround = true;      // feet on what's under them, not level with the body
        float       bodyFootRayUp = 40;           // a foot looks for the ground from this far above the body's feet, in units
        float       bodyFootRayDown = 60;         // to this far below
        float       bodyFootMost = 40;            // ground further off than this is a ledge or a gap, and the foot ignores it
        float       bodyHipDropMost = 25;         // the hips drop this far at most for a foot below the body
        std::vector<int> bodyHideSlots{ 30, 31, 32, 46, 47, 48, 49, 52 };   // armor slots worn on the head
        std::vector<std::string> bodyArmorHideShapes;   // [Body] sPowerArmorHideShapes: in power armor, in first person, its pieces named these too
        std::vector<std::string> bodyHideShapes{ "Helm", "Head", "Hair", "Hood", "Mask", "Cowl", "Visor", "Goggles", "Glasses", "Eyes", "Beard", "Mouth", "Wig", "Bandage", "Crown", "Cap", "Fedora", "Shades", "NeckGore", "Raider_Body" };   // and shapes named these
        float       bodyEyeAhead = 13;            // your eyes this far ahead of the neck and
        float       bodyEyeAbove = 8;             // this far above it, in the model's units
        float       bodyLeanUnits = 18;           // lean this far before the hips and feet come along
        float       bodyLeanMostDegrees = 50;     // the torso leans this far at most; 0 keeps it upright
        float       bodyUp = 0;                   // and this many above the floor
        float       bodyScale = 0;                // the model's size; 0 measures it from your head at each recentre
        float       bodyScaleLeast = 0.8f;        // measured, no smaller than this: a body seated lower than this has to crouch
        float       bodyScaleMost = 1.2f;
        float       bodyYawDeadzoneDegrees = 20;  // the head turns this far before the body follows
        float       bodyYawDegreesPerSecond = 360;
        float       bodySelfieMetres = 0;         // above 0: the body stands this far ahead, facing you
        bool        looksThirdPerson = false;     // [Looks] bThirdPerson: third person while LooksMenu is up, the eyes ahead facing the player
        bool        looksDoneOnRightGrip = true;   // [Looks] bDoneOnRightGrip: LooksMenu's Done on the right grip (RouteLogic.h Why::LooksDone)
        bool        looksNoFaceScreen = true;      // [Looks] bNoFaceScreen: LooksMenu's FACE (sculpt, type, colour) switched off (Prompts.cpp FixLooks)
        bool        looksNextOnLeftGrip = true;    // [Looks] bNextOnLeftGrip: LooksMenu's next preset (the pad's RT) on the left grip (RouteLogic.h Why::LooksNext)
        bool        looksGripsMenus = true;        // [Looks] bGripsAreTheMenus: those grips' presses start none of NGVR's own uses (input::PlayButtons)
        float       looksAheadUnits = 48.0f;      // [Looks] fAheadUnits: that far ahead
        float       looksSettleSeconds = 0.3f;    // [Looks] fSettleSeconds: the view follows the player into the menu's place till still this long
        std::string pickHand = "right";          // what you activate is what this hand points at: right, left, or head for the game's own
        bool        viewRecoil = false;          // the game's kick to the view; off, the kick is the gun's alone
        bool        skipEquipAnimation = true;   // [Hands] bSkipEquipAnimation: each draw's equip animation skipped (g_weapForceEquipInstant)
        float       equipAnimationSpeed = 4.0f;  // [Hands] fEquipAnimationSpeed: the player's animation this much faster through a draw (1 = as ever)
        bool        viewRecoilEquipped = false;  // with viewRecoil off: zeroed in the equipped gun's own copy, mods and all, not in every form at load
        bool        physicsEnabled = true;        // [Physics] anything of ours in the physics world
        bool        physicsHands = true;          // a capsule on each hand
        bool        handsAtView = false;          // [Physics] bHandsAtView: the hands' places from the headset's camera root, not the game's
        int         physicsLayer = 43;            // a collision layer the game doesn't use: 43 and 44 are named unused
        std::vector<int> physicsCollidesWith{ 1, 2, 4, 5, 9, 10, 13, 17, 19, 20, 29 };   // the layers it touches
        bool        physicsWeapon = true;         // and one along what's in the right hand
        int         physicsWeaponLayer = 44;      // on its own layer, to be set apart from hands
        std::vector<int> physicsWeaponCollidesWith{ 1, 2, 4, 5, 9, 10, 13, 17, 19, 20, 29 };
        float       physicsWeaponRadius = 2.5f;   // units
        float       physicsGunBehind = 8;         // how far a gun's capsule reaches back behind the grip, in units
        float       weaponLineMost = 50;          // [Physics] fWeaponLineMostUnits: something swung is measured only with the animation's hold this near the hand; 0 = anywhere
        float       weaponLineStillSeconds = 0.15f;   // [Physics] fWeaponLineStillSeconds: and only once that hold has stayed within half a unit this long; 0 = moving or not
        float       weaponLineMove = 3;           // [Physics] fWeaponLineMoveUnits: measured again once that hold settles this far from the measured one; 0 = never
        bool        weaponLineFromMeshes = true;  // [Physics] bWeaponLineFromMeshes: something swung's far end where its drawn meshes reach, effect-shader meshes left out
        bool        physicsWeaponShape = false;   // the weapon's own shape: a hull round each of its parts, not one capsule
        int         physicsWeaponShapeMost = 12;  // parts at most, the longest first
        float       physicsWeaponShapeLeast = 3;  // units: a part shorter than this every way has none
        float       physicsWeaponShapeRadius = 0.5f;   // units: the hulls' rounding, which is part of their size
        int         physicsWeaponPartsPerFrame = 1;    // [Physics] iWeaponPartsPerFrame: hulls built a frame; 0 = all on the first
        int         physicsWeaponHullDirections = 256; // [Physics] iWeaponHullDirections: a part's points thinned to the furthest along this many; 0 = all
        float       physicsHandLength = 12;       // the capsule along the hand, in units
        float       physicsHandRadius = 3.5f;     // and its radius
        float       physicsMostSpeed = 1400;      // units a second, at most: 20 metres a second
        float       physicsSnap = 300;            // a hand further than this from its body is there at once, in units
        bool        gunStopsAtWalls = true;       // [Physics] a gun comes back from what it'd go through
        bool        meleeStopsAtWalls = false;    // [Physics] bMeleeStopsAtWalls: and so does something swung, to its line's far end
        int         gunRayLayer = 42;             // what its rays go as: 42 is the one pathing uses
        std::vector<int> gunStopLayers{ 1, 2, 9, 10, 13, 17 };   // what stops it
        float       gunWallMargin = 2;            // units kept clear of the wall
        float       gunPushSeconds = 0.12f;       // how long it takes to come out again
        bool        bipod = false;                // [Physics] bBipod: a gun resting on something solid latches there at the gun hand's stick click
        float       bipodReach = 3;               // units: how far below the barrel's underside a surface still holds it up
        float       bipodBreak = 20;              // units: the palm this far from where the rested gun has it lets go
        float       bipodReturnSeconds = 0.2f;    // how long it takes to come back to the hand
        float       bipodRecoil = 0.1f;           // the share of the kick while it rests
        bool        meleeEnabled = true;          // [Melee] a swing lands where it touches
        bool        meleeNoNativeHit = true;      // the game's own hit frame does nothing for the player
        bool        meleeTrigger = false;         // the attack button still swings a melee weapon in the game
        std::string meleeTriggerWeapons = "fallout4.esm|0fa2f6";   // [Melee] sTriggerWeapons: melee weapons whose trigger still goes to the game (the Ripper's rev)
        bool        meleeTriggerPowerAttack = false;   // [Melee] bTriggerPowerAttack: a blow with its hand's trigger held is a power attack
        float       meleePowerAttackTrigger = 0.5f;    // [Melee] fPowerAttackTrigger: how far the trigger is pulled for it, 0 to 1
        std::string meleePowerAttackEvent = "meleeattackPowerStart";   // [Melee] sPowerAttackEvent (dev): which of the race's power attacks
        bool        meleeGunGripBash = false;     // [Melee] bGunGripBash: with a gun out, the bash button still bashes in the game
        bool        meleeAwayGripBash = false;    // [Melee] bAwayGripBash: with no weapon out, the bash button still reaches the game (and draws it)
        bool        meleeBash = true;             // [Melee] bBashSwings: the bash button still bashes, and punches, in the game
        bool        meleeLogBlock = false;        // [Melee] bLogBlock: log the action the game's aim and block step asks for, and its answer
        bool        meleeBlocks = true;           // [Melee] bBlocks: the aim button still blocks in the game with fists or a melee weapon out
        // [Melee] bRaiseToBlock and its fBlock settings: a melee weapon held across in front of the face is a block (BlockLogic.h).
        bool        raiseToBlock = false;
        float       blockYawMin = -135, blockYawMax = -40;      // fBlockYawMin/Max: the blade's way, degrees right of where the head faces
        float       blockPitchMin = -20, blockPitchMax = 20;    // fBlockPitchMin/Max: degrees up from level
        float       blockForwardMinCm = 0, blockForwardMaxCm = 60;    // fBlockForwardMinCm/MaxCm: the blade's middle in front of the eyes
        float       blockBelowCm = 40, blockAboveCm = 25, blockSideCm = 40;   // fBlockBelowCm, fBlockAboveCm, fBlockSideCm: and below, above, to the side
        float       blockMargin = 10;           // fBlockMargin: degrees and cm wider to stay raised than to raise
        float       blockHoldSeconds = 0.1f;    // fBlockHoldSeconds: held this long first
        float       blockMaxSpeed = 1.5f;       // fBlockMaxSpeed: metres a second; faster is a swing going through
        float       blockCooldownSeconds = 2;   // fBlockCooldownSeconds: no block this long after a hit that does damage (FO4VR's fBlockCooldown)
        float       blockHapticStrength = 0.6f; // fBlockHapticStrength: a pulse in the weapon's hand as a block starts and a hit is blocked (fHapticSeconds long); 0 none
        bool        meleeFists = true;            // bare hands strike
        bool        meleeGunBash = true;          // and a gun, swung
        int         meleeRayLayer = 6;            // what the rays go as: projectiles hit bodies
        float       meleeSlowestMetres = 1.5f;    // metres a second at the far end, to count as a swing
        float       meleeGunBashSlowestMetres = 3;   // fGunBashSlowestMetresPerSecond: a gun's, at its muzzle
        float       meleeFastestMetres = 6;       // and for the most damage
        float       meleeDamageAtSlowest = 0.5f;  // of the game's damage
        float       meleeDamageAtFastest = 1.25f;
        float       meleeCooldownSeconds = 0.4f;  // before the same target can be struck again
        bool        meleeShove = false;           // [Melee] bShove: a bare hand fast into someone, no weapon drawn, staggers them (PLANCK)
        float       meleeShoveMetresPerSecond = 2.5f;
        float       meleeShoveMagnitude = 0.35f;  // the game's staggerMagnitude, with iShoveStagger 0
        bool        meleePainGrunts = false;      // bPainGrunts: a shove, a hold's take and aggression's bump make the one handled grunt
        float       meleePainGruntCooldownSeconds = 2;   // fPainGruntCooldownSeconds
        std::string meleePainTopics = "219CC,SuperMutantRace:6DFC5,FeralGhoulRace:A02C4,FeralGhoulGlowingRace:A02C4";   // sPainTopics
        bool        meleeShoveStaggerMirrored = true;   // bShoveStaggerMirrored: the way's sides swapped, as the game's stagger reads it
        int         meleeShoveStagger = 2;        // iShoveStagger: the game's own stagger at this level, 1 small to 4 extra large; 0 = PLANCK's
        float       meleeShoveCooldownSeconds = 2.0f;
        float       meleeShoveActionPoints = 0;   // [Melee] fShoveActionPoints: what a shove costs (PLANCK's stamina 40); 0 none
        float       meleeHapticSeconds = 0.08f, meleeHapticStrength = 1.0f;
        bool        meleeImpactAtContact = true;  // tell the game where and which way it landed
        bool        meleeLimbAtContact = false;   // [Melee] bLimbAtContact: the game picks the limb along the swing, through the contact
        // [Melee] bStab and its settings: a thrust with a blade on sStabWeapons sticks in and holds until it's pulled out (StabLogic.h).
        bool        stab = false;
        std::string stabWeapons = "fallout4.esm|0913ca,fallout4.esm|062aa3,fallout4.esm|0fdc81,fallout4.esm|033fe0,fallout4.esm|147be4,fallout4.esm|143ab5,"
                                  "fallout4.esm|0fa2fb,dlcnukaworld.esm|01aabc";   // sStabWeapons: weapons, or keywords they carry, as plugin|id
        float       stabConeDegrees = 35;         // fStabConeDegrees: a thrust is the tip moving within this of the blade's way
        bool        stabByHilt = true;            // [Melee] bStabByHilt: or the hilt moving within it
        bool        stabLogThrusts = true;        // [Melee] bLogThrusts: each blade hit's thrust gates, and touches too slow to hit, in NGVR.log
        float       stabHiltLeastSpeed = 0.75f;   // [Melee] fStabHiltLeastMetresPerSecond: bStabByHilt judges the hilt's move only at this speed or faster
        float       stabHiltConeDegrees = 75;     // [Melee] fStabHiltConeDegrees: bStabByHilt's push is the hilt moving within this of the blade's way
        float       stabHiltMostTurn = 1.0f;      // [Melee] fStabHiltMostTurn: and the tip turning about it at most this times as fast (stab::TurnShare)
        float       stabDepth = 0.5f;             // fStabDepth: how deep it goes at most, a share of the blade's length
        float       stabDamageDepth = 0.5f;       // fStabDamageDepth: the stab's blow lands once the blade's this share of fStabDepth in; 0 at contact
        float       stabBreakUnits = 20;          // fStabBreakUnits: the hand this far from the stuck hilt pulls the blade out
        float       stabPullUnits = 0;            // fStabPullUnits: the blade holds as deep as it got until the hand's tip is this far back; 0 slides out
        bool        stabPush = false;             // bStabPush: a stab gives bSoftBody's push as a blow does
        float       stabReturnSeconds = 0.1f;     // fStabReturnSeconds: the blade back in the hand, once out, over this
        float       stabOutHapticStrength = 0.4f; // fStabOutHapticStrength: the pulse as it comes out (fHapticSeconds long); 0 none
        // [Melee] bSoftBody and its f settings: the body part a blow lands on gives and is pulled back to its animation (SoftBody.cpp, DRS's defaults).
        bool        softBody = false;
        float       softBodySeconds = 1.5f;          // fSoftBodySeconds: how long a reaction lasts
        float       softBodySoftness = 0.1f;         // fSoftBodySoftness: how stiff the body is at the blow, 1 as animated
        float       softBodyPowerArmorSoftness = 0.5f;
        float       softBodyRecoverSeconds = 0.8f;   // back to fSoftBodyMostStiffness over this
        float       softBodyMostStiffness = 0.6f;    // fSoftBodyMostStiffness: the stiffness it recovers to; DRS's 1 shook here (sbe1)
        float       softBodyBlendOut = 0.3f;         // and the controls fade out over the reaction's last this
        float       softBodyHitPush = 8.0f;          // the struck body's push, Havok units a second (one is 70 game units)
        float       softBodyNearPush = 5.5f;         // the next body's, halved for each joint after, three joints at most
        float       softBodyDamageRef = 25.0f;       // a blow of this much damage pushes as set
        float       softBodyLeastScale = 0.5f;
        float       softBodyMostScale = 2.0f;
        float       softBodyCatchUp = 7.0f;          // how fast the bodies may catch up with the animation, Havok units a second
        float       softBodyDamping = 0.75f;         // [Melee] fSoftBodyDamping: the share of the velocity gain kept as the body softens
        float       softBodySizeWithin = 0.1f;       // only skeletons sized within this of 1 react: a ragdoll's joints are a grown-up's
        bool        softBodyFitJoints = false;       // bSoftBodyFitJoints: a sized skeleton's ragdoll joints are sized to it
        bool        touch = false;                   // [Melee] bTouch: a body near a hand or the weapon is solid to them (PLANCK's active ragdoll)
        float       touchReachUnits = 30.0f;         // fTouchReachUnits: that near one of its ragdoll's bodies
        float       touchSeconds = 1.0f;             // fTouchSeconds: and solid this long after
        float       touchStiffness = 0.6f;           // fTouchStiffness: how hard it's pulled back to its animation meanwhile, 1 as animated
        bool        getUpOnGround = true;      // [Melee] bGetUpOnGround
        bool        meleeLog = false;
        bool        physicsLog = false;
        float       physicsPlayerRadius = 0;             // [Physics] fPlayerRadiusUnits: the player's controller's reach, 0 = the game's
        float       physicsPlayerRadiusPowerArmor = 0;   // fPlayerRadiusUnitsPowerArmor: in power armor
        std::uint32_t physicsLogForm = 0;         // log where things of this base form are, for a test
        bool        physicsHandsTraps = false;    // a hand in a trap's trigger sets it off, as you would (HIGGS's)
        std::vector<std::uint32_t> physicsTrapTriggers{ 0xEB4D4, 0x10BE7F, 0x10BE8C, 0x112877, 0x198849, 0x115BA7, 0x163EB3, 0x163EB5, 0x163EB6 };
        float       physicsTrapReach = 2;         // units: a hand this near a trap's model bounds is in it
        bool        sightEnabled = true;          // [Sight] a laser sight on a gun
        bool        sightDrawnOnly = true;        // [Sight] bDrawnOnly: only with the weapon state drawn, not as it's drawn or put away
        bool        sightBeam = true;             // the beam as well as the dot
        float       sightRange = 3500;            // units it reaches
        int         sightLayer = 41;              // what it stops at, as a collision layer: 41 is the game's line of sight
        float       sightBeamWidth = 0.002f;      // metres
        float       sightDotDegrees = 0.5f;       // the dot, across, as the eye sees it; with bGlow, the most it's drawn
        bool        sightGlow = true;             // the beam and the dot as light, as NVVR draws them
        bool        sightDepthTest = true;        // with bGlow: hidden behind the gun, the hands and the world, as a real one is
        bool        sightWorldEndDepth = false;   // [Sight] bWorldEndDepth: that test against the eye's depth as its world left it
        bool        sightWorldEndDepthArmorOnly = true;   // [Sight] bWorldEndDepthOnlyInArmor: that copy only in power armor
        float       sightBeamDegrees = 0.1f;      // with bGlow: the beam's bright core, across, as the eye sees it
        float       sightHaloWidth = 6.0f;        // with bGlow: the soft halo round it, as many times as wide
        float       sightDotCentimetres = 1.5f;   // with bGlow: the dot's size where it lands, so it shrinks with distance
        float       sightDotMinDegrees = 0.3f;    // with bGlow: the least it's drawn, so it doesn't vanish far off
        float       sightBeamColor[4]{ 1.0f, 0.15f, 0.1f, 0.45f };
        float       sightDotColor[4]{ 1.0f, 0.15f, 0.1f, 0.6f };
        bool        reloadEnabled = true;         // [Reload] magazines and slides by hand
        std::string reloadWeapons = "*";          // which guns, as form ids in hex, or * for any with the parts
        std::string reloadSkipWeapons = "E5881,ccbgsfo4116-heavyflamer.esl|000809,fallout4.esm|0fd11b";  // left to the game's reload whatever else says
        std::string reloadEject = "RightA";       // the button that drops the magazine, with nothing to activate
        bool        reloadKeepCount = true;       // a gun comes back as it was put away
        bool        reloadQueuedModsWait = true;  // [Reload] bQueuedModsWait: a patch's queued change (Loads of Ammo's ammo kind) waits for the gun's load
        bool        reloadExtraRound = true;      // a chambered round takes no place in the magazine
        std::string reloadNoExtraRoundAmmo = "fallout4.esm|0c1897,fallout4.esm|01dbb7,fallout4.esm|18abdf,fallout4.esm|1025aa,fallout4.esm|0df279,fallout4.esm|18abe2,fallout4.esm|075fe4";   // sNoExtraRoundAmmo: plugin|id, guns firing these get no extra round in the chamber (energy weapons)
        bool        reloadDryFire = true;         // the trigger on an empty gun clicks
        float       reloadTapSeconds = 0.4f;      // how long the button can be held and still eject
        bool        reloadPullOut = false;        // the eject button held frees the magazine for the other hand to pull out; let go, it drops
        bool        reloadEjectKeepsPress = true; // bEjectKeepsPress: a press of the eject button that ejects doesn't reach the game too
        bool        reloadEjectAtEnemies = true;  // [Reload] bEjectAtEnemies: a living enemy on the game's pick isn't something to activate
        float       reloadPullReachCm = 15;       // with bPullOut: how near the loose magazine the hand takes it
        bool        reloadLoseDropped = false;    // a magazine's rounds leave the inventory with it, so a dropped one's are lost
        bool        reloadMagazineOnPlug = false; // P-Mag is the magazine moved when WeaponMagazine holds nothing to see and P-Mag isn't under it
        bool        reloadBoltByShapeName = true; // [Reload] bBoltByShapeName: WeaponBolt empty, the node holding only shapes named as a bolt's is the bolt
        bool        reloadMeasureAfterDraw = true; // [Reload] bMeasureAfterDraw: a gun's parts not measured inside a draw (BeginWeaponDraw till initiateStart)
        float       reloadSlideOffShapes = 4.0f;  // [Reload] fSlideOffShapesUnits: a slide's origin this far off its shapes: reached for at their middle; 0 = its origin
        int         reloadBoltCompanions = 2;     // [Reload] iBoltCompanions: WeaponExtra parts holding only bolt shapes move with the bolt: 0 never, 1 worked by hand, 2 on the lock too
        std::string reloadBoltCompanionShapes = "bolt,charginghandle,-release,-catch,-stop";   // [Reload] sBoltCompanionShapes: shape-name words that make one; -word rules one out
        std::string reloadBoltHandleShapes = "charginghandle";   // [Reload] sBoltHandleShapes: of those, the charging handles, which stay forward on the lock
        std::string reloadMagazineWithoutPlug;    // sMagazineWithoutPlug: plugin|id, comma-separated: WeaponMagazine is a magazine to take out though the gun has no P-Mag
        std::string reloadCellWeapons = "fallout4.esm|09983b:LaserRifleMicrofusionCell:x,fallout4.esm|100ae9:PlasmaCellMagazine,fallout4.esm|05a665:LaserRifleMicrofusionCell:x,fallout4.esm|1633cc:LaserRifleMicrofusionCell:x,fallout4.esm|0ff995:AlienBlasterAmmo,dlcnukaworld.esm|01a5be:AlienBlasterAmmo,dlcrobot.esm|003e07:LightningGunMicrofusionCell,fallout4.esm|01f669:Minigun_AmmoDrum:0.06 -0.86 0.51,fallout4.esm|171b2b:WeaponMagazineChild1,fallout4.esm|0e27bc:WeaponMagazineChild5:z,ccsbjfo4003-grenade.esl|000152:BaseballCan01:0.71 0 0.71,ccsbjfo4003-grenade.esl|00004b:Mag,dlcnukaworld.esm|007bc6:WeaponMagazine,fallout4.esm|0e5881:P-Mag:y,ccbgsfo4116-heavyflamer.esl|000809:P-Mag:y,fallout4.esm|0d1eb0:WeaponMagazine:z";   // plugin|id:shape[:way], comma-separated: a cell, core or drum under WeaponMagazine is the magazine, with no chamber (the user's 16, 30b Q5)
        std::string reloadGraphEvents = "dlcnukaworld.esm|007bc6:weaponFireEffect";   // sGraphEvents: plugin|id:event/event..., told to the gun's own graph after a seat by hand
        std::string reloadLogGunNode;      // [Reload] sLogGunNode: a node of the gun whose place is logged as it moves, with bLog
        std::string reloadGateShifts = "fallout4.esm|0fd11b:0/-12/9,dlccoast.esm|010b81:-6.3/-14.1/5";   // sGateShifts: plugin|id:x/y/z, where a round goes in, moved from its gate on the gun
        std::string reloadGateNearGun = "fallout4.esm|0fd11b,dlccoast.esm|010b81,fallout4.esm|0ddb7c,ccbgsfo4046-tescan.esl|000f99";   // sGateNearGun: plugin|id, a round in within fGateCm of anywhere on the gun
        std::string reloadMagazineWays = "fallout4.esm|00463f:-x,fallout4.esm|0d1eb0:z";   // sMagazineWays: plugin|id:way, comma-separated: WeaponMagazine goes in that way, not up -z
        std::string reloadGameCountWeapons;       // plugin|id, comma-separated: cell guns whose seat is counted by the game's own reload (fusion cores)
        // plugin|id[:gate], comma-separated: loaded a round at a time with the ammo's own model (bSingleRounds). The user's list, made NGVR's
        // default on 2026-12-01 with the Prototype Railway Rifle's entry, 221235 (playtest 30c Q2).
        std::string reloadAmmoModelWeapons = "fallout4.esm|14d09e,fallout4.esm|0bd56f:WeaponMagazineChild2:gun,fallout4.esm|03f6f8:WeaponMagazineChild1,fallout4.esm|0fe268:WeaponMagazineChild5,fallout4.esm|0ddb7c:WeaponMagazineChild3:all,dlccoast.esm|010b81:WeaponExtra1,fallout4.esm|0fd11b:WeaponMagazineChild1,ccbgsfo4046-tescan.esl|000f99:CoreLight:all,dlcrobot.esm|0100b7:Panel02:all,fallout4.esm|221235:WeaponMagazineChild5";
        bool        reloadHandReloadAll = true;   // [Reload] bHandReloadAll: a gun on no list, short of a hand reload's parts, loaded as sAmmoModelWeapons' "all"
        std::string reloadHandReloadAllGates = "WeaponMagazine,WeaponMagazineChild1,WeaponMagazineChild2,WeaponExtra1";   // sHandReloadAllGates: its gate, the first it has
        bool        reloadShowGunRound = false;   // [Reload] bShowGunRound: a round in by hand shows those guns' gate again, which the game hides as it fires
        bool        reloadHideEmptyGate = true;   // [Reload] bHideEmptyGate: a sAmmoModelWeapons gun's gate hidden while it's empty
        bool        reloadQuietRounds = false;    // rounds the reload takes from or gives back to the inventory put nothing on the HUD
        float       reloadEjectSpeed = 1.5f;      // m/s: a magazine let go of the gun slides out along the well, then falls; 0 = straight down
        bool        reloadSingleRounds = false;   // sSingleWeapons are loaded a round at a time through their gate, and chambered with the lever
        std::string reloadSingleWeapons = "dlccoast.esm|02c8b0,dlccoast.esm|02f835,dlccoast.esm|04d39b";   // plugin|id: the lever-action rifle
        std::string reloadGateNode = "WeaponExtra2";            // the loading gate: the lever-action's door
        std::string reloadLeverNode = "WeaponExtra3";           // the lever, which turns about its origin: the lever-action's guard
        std::string reloadRoundNode = "WeaponMagazineChild1";   // the round shown in the hand: the lever-action's cartridge
        std::string reloadBoltFedWeapons = "fallout4.esm|14831a";  // plugin|id: loaded a round at a time through the open bolt (the Pipe Bolt-Action)
        std::string reloadBoltFedGateNode = "WeaponMagazine";      // where their rounds go in: the round in the chamber
        float       reloadGateCm = 6;             // how near the gate a held round goes in
        bool        reloadBreeches = false;       // sBreechWeapons open with the eject button, take a load from over the shoulder and close with a flick (NVVR's way)
        std::string reloadBreechWeapons = "fallout4.esm|0ce97d:y:100,dlcnukaworld.esm|0415b3:y:100,fallout4.esm|14831b:y:100,fallout4.esm|092217:x:55,fallout4.esm|05bba7:y:100,fallout4.esm|05df30:x:55,fallout4.esm|1025ac:x:55,fallout4.esm|2492a8:y:100,dlcnukaworld.esm|05221e:y:100";   // plugin|id:axis:degrees
        std::string reloadBreechOpenerNode = "WeaponMagazine";   // what turns to open them: the revolvers' crane, the double-barrel's barrels
        std::string reloadBreechLoadShapes = "MoonClip,BulletCase,Bullets,SpeedLoader,ShotgunShell,FlaregunShell";   // the shapes that are the load, by parts of their names
        float       reloadBreechOpenSeconds = 0.2f;   // how long the opener takes to swing open or shut
        float       reloadBreechCm = 6;           // how near its place in the open gun a held load goes in
        float       reloadBreechHeldUnits = 4;    // a held load's middle this far ahead of the palm along its rounds, so it's in the fingers, not the fist
        bool        reloadBreechKeepsRounds = true;   // live rounds thrown out as it opens go back into the inventory; 0 = lost
        float       reloadFlickDegrees = 25;      // the gun's muzzle raised this far within fFlickSeconds closes an open breech; 0 = only the eject button closes it
        float       reloadFlickSeconds = 0.15f;
        std::string reloadBreechBulletShapes = "Bullets";   // the load's live rounds' shapes, hidden when all it holds is spent; '!' rules a name out
        float       reloadBreechChamberGap = 0.3f;   // the load's shapes this near each other, in units, are one chamber; apart, separate chambers
        bool        reloadBreechChambers = false;   // separate chambers, as many as the gun holds, are loaded one a push, and only the spent come out
        float       reloadBreechEjectorSeconds = 0.3f;   // a learned ejector pushes out and back this long as the load's thrown out; 0 = not drawn
        bool        reloadWatchAmmoGate = true;    // bWatchAmmoGate: a gun on sAmmoModelWeapons is measured once its gate node is still too
        bool        reloadHammers = false;        // a single-action revolver's hammer falls with each shot and is cocked by hand before the next (with bBreeches)
        float       reloadNearEnoughCm = 20;   // [Reload] fNearEnoughCm: how near for those, fInsertCm if that's further
        std::string reloadNearEnoughWeapons = "ccbgsfo4116-heavyflamer.esl|000809,fallout4.esm|01f669,ccsbjfo4003-grenade.esl|00004b";   // [Reload] sNearEnoughWeapons: plugin|id: seated within fInsertCm from any side, bCollide or not
        std::string reloadHammerWeapons = "dlcnukaworld.esm|0415b3,fallout4.esm|0ce97d,fallout4.esm|14831b,dlcnukaworld.esm|05221e";   // plugin|id: the guns cocked by hand (the Western, the .44, the Pipe Revolver, Nuka-World's .44)
        std::string reloadHammerNode = "WeaponExtra1";   // the node the hammer turns on; a gun without it, the node holding a shape named with "Hammer"
        std::string reloadHammerTurn = "1 0 0 45";   // its fall from cocked, as sBreech's turn reads (axis, degrees), until the game's own fire animation has shown it
        float       reloadHammerReachCm = 12;     // the left grip this near the hammer's pivot takes it
        float       reloadHammerPullCm = 2;       // drawn this far back or down, it's cocked
        std::string reloadHammerSound;            // played as it's cocked, a sound form; blank = the gun's bolt home sound (sSounds, sGunSounds)
        bool        reloadHammerFlick = false;    // the gun hand's grip held and its stick flicked back thumbs a down hammer back too
        bool        reloadHammerFlickMoveStick = true;   // bHammerFlickMoveStick: that with the moving stick on the gun hand too, as left-handed
        std::string reloadCrankWeapons;           // plugin|id:node[:axis], comma-separated: guns charged by turning a crank, a turn a shot
        std::string reloadCovers = "fallout4.esm|0ff995:WeaponExtra1:80:-z,dlcnukaworld.esm|01a5be:WeaponExtra1:80:-z,fallout4.esm|0fe268:RailwayRifleLid:0:105:-x,fallout4.esm|221235:RailwayRifleLid:0:105:-x";   // sCovers: plugin|id:node:degrees:way, a cover opened while the magazine's out
        float       reloadCoverSeconds = 0.15f;   // fCoverSeconds: how long the cover takes to open or shut
        bool        reloadCoverFlickShuts = true; // bCoverFlickShuts: and an open one shuts with a flick of the muzzle up, as a breech
        bool        reloadCoverOnEject = true;    // bCoverOnEject: a one-round gun's cover opened and shut by the eject button, its round in only while open
        // sLatches: a cover the off hand turns open before the magazine comes out or goes in ("key:node:degrees:way", as sCovers)
        std::string reloadLatches = "fallout4.esm|0e27bc:WeaponExtra2:50:-y,ccsbjfo4003-grenade.esl|000152:WeaponExtra2:50:-y";
        float       reloadLatchReachCm = 8;       // fLatchReachCm: the off grip this near the latch's hinge takes it
        bool        reloadLatchHandle = true;     // bLatchHandle: near its handle, from the hinge out, not the hinge alone
        float       reloadLatchOpenShare = 0.7f;  // fLatchOpenShare: turned this share of its way, it's open
        float       reloadCrankReachCm = 10;      // the left grip this near the crank's pivot takes it
        float       reloadCrankRadiusCm = 1.5f;   // the hand nearer the crank's axis than this doesn't turn it
        std::string reloadCrankSound;             // played for each charge, a sound form; blank = the gun's magazine in sound (sSounds, sGunSounds)
        bool        reloadCrankTellsGraph = true;  // bCrankTellsGraph: the gun's own graph told its charge (iWeaponCharge) and ReloadComplete with each charge
        bool        reloadLearnBreeches = false;  // a gun the game reloads, without a magazine or a breech known, is watched through its reload: what turns, what comes out and goes back, saved as its sBreech in NGVR-Weapons.ini
        float       reloadLearnSeconds = 6;       // how long it's watched from the reload's start
        bool        reloadWatchGameReload = false;   // dev [Reload] bWatchGameReload: the game's reload watched and its moving nodes logged, nothing learned
        float       reloadLearnTurnDegrees = 20;  // the least an opener turns
        float       reloadLearnSlideUnits = 2;    // the most an opener's origin drifts as it turns
        float       reloadLearnTravelUnits = 5;   // the least the load travels out of the gun and back
        float       reloadLeverDegrees = 45;      // how far the lever swings down
        bool        reloadWorkLever = false;      // the lever worked by the gun hand's wrist after every shot, both hands on the gun (NVVR's way)
        bool        reloadEmptyTubeCounts = true; // bEmptyTubeCounts: with bWorkLever or bWorkBolt, a round fed into an empty gun counts at once
        float       reloadLeverWristDegrees = 50; // the wrist's turn down for the lever's whole swing
        bool        reloadHandOnLever = false;    // the gun hand drawn going with the wrist as it works the lever, not left on the grip
        bool        reloadHandOnBolt = false;     // the left hand drawn carried with the bolt it holds, not where its controller is
        bool        reloadBoltGrabAtHandle = false;   // the grip takes a bolt at its handle's knob, measured from its shapes, not at its origin
        bool        reloadHammerThumbStill = false;   // bHammers: the gun hand's thumb held as it was before the shot while the hammer's down
        bool        reloadHammerFallsOnFire = false;   // [Reload] bHammerFallsOnFire: the gun's own shot lets the hammer fall when the count missed it
        float       reloadHammerThumbStillSeconds = 2;   // fHammerThumbStillSeconds: and this long after each shot the game's graph says
        bool        reloadHammerThumbStroke = true;   // bHammerThumbStroke: with bHammerFlick, the gun hand's thumb drawn reaching the hammer's spur and drawing it back
        float       reloadThumbReachSeconds = 0.08f, reloadThumbPullSeconds = 0.12f, reloadThumbBackSeconds = 0.15f;   // (dev) its three parts
        bool        reloadHammerHoldStill = false;    // bHammers: the gun hand's hold on the gun as before the shot, for a while after it
        float       reloadHammerHoldStillSeconds = 1.2f;
        bool        reloadWorkBolt = false;       // a bolt action's bolt worked by the left hand after every shot (NVVR's way)
        float       reloadBoltReachCm = 10;       // how near the bolt the left grip takes it
        bool        reloadOffTriggerWorks = false; // the off hand's trigger takes slides and bolts, not its grip
        bool        reloadTakeWithBoltOpen = false; // sBoltFedWeapons: a round is taken from the shoulder only with the bolt back
        float       reloadBoltLiftDegrees = 90;   // how far a bolt turns up, until the game's own animation has shown this gun's
        float       reloadBoltTravelCm = 8.9f;    // how far it comes back, likewise
        float       reloadBoltLearnSeconds = 2;   // the game's bolt writes learned only this long after a shot; 0 = any time, as before
        float       reloadBoltDropShare = 0;      // let go home, turned up no more than this share of its lift, it drops shut; 0 = it stays
        bool        reloadBoltShutCue = true;        // [Reload] bBoltShutCue: a shoulder take refused for a shut bolt is felt (a long pulse) and logged
        float       reloadBoltShutCueSeconds = 0.3f; // [Reload] fBoltShutCueSeconds: that pulse's length
        bool        reloadMagazineInCue = true;      // [Reload] bMagazineInCue: a shoulder take refused for a magazine still in the gun, felt and logged
        bool        reloadBoltHoldsShot = true;   // bWorkBolt: the game's bolt cycle after a shot keeps its sounds and casing for the hand
        float       reloadBoltHeldSeconds = 4;    // how long after the shot that cycle is held
        std::string reloadBoltHeldSounds = "Reload,Bolt";   // parts of the names of its SoundPlay events held
        // [Reload] bWorkPump: the guns on sPumpWeapons are loaded a round at a time at their gate (sPumpGateNode, the round sPumpRoundNode)
        // and worked after every shot by the off hand drawing the forend (the gun's bolt node, which carries it) back fPumpTravelCm along
        // the barrel and pushing it home, both hands on the gun. The game's own pump after a shot (its sounds holding sPumpHeldSounds) waits
        // for the hand.
        bool        reloadWorkPump = true;
        std::string reloadPumpWeapons;                 // plugin|id; the game has no pump gun, so mods' come from NGVR-WeaponMods
        std::string reloadPumpGateNode = "WeaponExtra1";   // where a round goes in: the SPAS-12's feed, the China Lake's latch
        std::string reloadPumpRoundNode = "WeaponMagazine";   // the round its own reload shows, all its shapes: a shell, a grenade, a cell
        float       reloadPumpTravelCm = 8;            // how far the forend comes back, the hand with it
        std::string reloadPumpHeldSounds = "Pump";     // parts of the names of the after-shot SoundPlay events held, and played as the hand pumps
        float       reloadInsertCm = 11;          // how near the well a magazine seats
        float       reloadPalm = 6;               // units along the hand from the wrist
        float       reloadHeldLiftCm = 0;         // the magazine above the palm
        bool        reloadHeldInGrip = true;      // held upright in the hand's grip, the fingers round it; 0 = the old way, on the palm
        float       reloadHeldAtMiddle = 5.0f;    // dev: a magazine whose origin is this far outside its measured box taken by the box's middle; 0 = off
        float       reloadHeldDown = 2.0f;        // with bHeldInGrip: its origin this many units below where the gun's frame would be
        float       reloadHeldForward = 0.0f;     // and this many forward
        float       reloadHeldCurl = 0.8f;        // with bHeldInGrip: the left hand's fingers at least this closed while it holds one
        bool        reloadLearnedHolds = true;    // with bHeldInGrip: a hold saved for the weapon by the adjust mode moves it from there
        bool        reloadHeldFingers = false;    // with bLearnedHolds: the holding hand's fingers take magpose's saved curls (sMagazineFingers...)
        bool        reloadLearnByHand = false;    // the adjust mode with a magazine: placed by hand, the gun hidden or tried in it, the sticks to save
        std::string reloadLearnGun = "RightB";    // bLearnByHand: the button that hides and shows the gun
        std::string reloadLearnReset = "RightA,LeftA";   // bLearnByHand: the buttons pressed together that put the hold back to none
        float       reloadLearnGrabCm = 20.0f;    // bLearnByHand: the gun's hand takes the magazine with its grip within this of it
        bool        reloadCollide = true;         // a held magazine can't go through the gun, and goes in only by the well (WellLogic.h)
        float       reloadGunRadius = 1.5f;       // with bCollide, in units: round the slide and barrel's line
        float       reloadGripRadius = 1.5f;      // round the line a seated magazine fills
        float       reloadMagazineRadius = 0.5f;  // round the held magazine's own line
        float       reloadWellCatch = 2.0f;       // how near the well's line its top is taken in, from the mouth; twice that keeps it there
        float       reloadWellAlignDegrees = 20;  // how far from the well's line it may be turned and go in; twice that once in
        float       reloadCellCatch = 0;          // sCellWeapons: the catch off the well's line in place of reloadWellCatch; 0 = that
        bool        reloadSeatClearsParts = false;   // bMeasureShapes: on a cell's gun, the parts the seated cell overlaps are left out
        bool        reloadWellMouthAtParts = false;  // bMeasureShapes: the magazine's taken in from where the parts round its seat end
        bool        reloadCellEitherEnd = false;  // sCellWeapons: a cell goes in either end first
        bool        reloadCellAnyRoll = true;     // bCellAnyRoll: a round cell is taken at the well's roll about its length
        bool        reloadWellStraightensRoll = true;   // bWellStraightensRoll: a box magazine in the well is rolled to its seat as it goes in
        bool        reloadHideMagazineCopies = true;    // bHideMagazineCopies: a copy of the magazine where it sits is hidden while it's out
        bool        reloadCellGoesInStraight = true;    // bCellGoesInStraight: a cell taken in is drawn as it sits seated at once
        bool        reloadCellFromAnySide = true;       // bCellFromAnySide: a cell near its well's line is taken in wherever it came from
        float       reloadCellAlignDegrees = 60;        // fCellAlignDegrees: a cell's reloadWellAlignDegrees; 0 = that
        std::string reloadWellMouths = "fallout4.esm|0e5881:3,ccbgsfo4116-heavyflamer.esl|000809:3,dlcnukaworld.esm|007bc6:2,ccsbjfo4003-grenade.esl|000152:3";   // sWellMouths: plugin|id:units, a gun's well taken in from that far down its line
        std::string reloadCapacities = "fallout4.esm|1025ac:1";   // sCapacities: plugin|id:n, how many a gun holds in place of the game's
        std::string reloadGateCmWeapons;          // sGateCmWeapons: plugin|id:cm, a gun's fGateCm
        float       reloadCellRoundShare = 0.1f;  // fCellRoundShare: a cell's box is round about an axis when its other widths are this share apart
        float       reloadSeatCm = 2;             // with bCollide: up the well, it seats this near home, in place of fInsertCm
        float       reloadMagazineLength = 0;     // units, its top to its bottom; 0: from its bound
        bool        reloadMeasureShapes = true;   // with bCollide: the gun's parts and the magazine as boxes from their meshes, not the capsules
        float       reloadMagazineShapeReach = 50.0f;   // [Reload] fMagazineShapeReachUnits: a shape under the magazine wholly further from its node is left out
        float       reloadCollideGap = 0.1f;      // with bMeasureShapes, units kept between the magazine and the gun's parts
        float       reloadLetGoCm = 20;           // a hand this far from where the gun holds the magazine back takes it at once
        float       reloadSlideReachCm = 20;      // how near the slide the palm takes it
        float       reloadSlideGraceSeconds = 0.4f;   // how long before reaching it the grip can have been pressed
        float       reloadSlideTravelCm = 4;      // how far the slide moves
        float       reloadRackShare = 0.9f;       // how much of that counts as right back
        float       reloadDropSeconds = 3;        // how long a dropped magazine stays
        bool        reloadDropLands = false;      // [Reload] bDropLands: a dropped magazine stops on what's under it, by a ray, and tips onto its flattest side
        float       reloadDropSettleSeconds = 0.25f;   // [Reload] fDropSettleSeconds: how long that tip takes
        float       reloadGuideCm = 50;           // ticks in the hand from this far out of the well
        float       reloadShoulderForwardCm = 10; // where a fresh magazine is: no further forward than this from the head
        float       reloadShoulderBelowCm = 35;   // no further below
        float       reloadShoulderSideCm = 60;    // and no further to either side
        std::string reloadSounds = "C7D61,C7D62,C7D63,C7D64";   // magazine out, in, slide back, home
        std::string reloadSoundTake = "347DF";    // taking a magazine
        std::string reloadGunSounds = "463F:C7D65,C7D66,C7D67,C7D68|DF42E:C7D65,C7D66,C7D67,C7D68|14831C:B811A,B8119,B8117,B8118|DC8E7:E1F60,DDB83,,DDB84|D1EB0:,D20BB,D20BA,D20BC|4F46A:5A29C,5A29E,5A29B,5A29D|24F55:BDAE8,BDAE9,BDAEA,BDAEB|15B043:1A6E93,1A6E92,1A6E91,1A6E90|dlccoast.esm|025fc4:dlccoast.esm|05d430,dlccoast.esm|05d42f,dlccoast.esm|05d42e,dlccoast.esm|05d42d|dlcnukaworld.esm|033b60:dlcnukaworld.esm|030088,dlcnukaworld.esm|030087,dlcnukaworld.esm|030086,dlcnukaworld.esm|030085|FE268:0,12C0A1,12C0A0,12C09F|221235:0,12C0A1,12C0A0,12C09F";   // each gun's own: gun:out,in,back,home|..., the gun in hex or as plugin|id
        bool        reloadHaptics = true;
        float       reloadHapticSeconds = 0.03f;
        float       reloadHapticStrength = 0.8f;
        bool        reloadLog = false;
        bool        reloadLogTree = false;        // each gun's model tree into the log as it's measured
        bool        scopeLog = false;             // [Scope] bLog: a scoped gun's scope logged once as it's drawn
        std::string scopeNode = "P-Scope,P-MarksmanScope,P-Scope2";  // [Scope] sScopeNode: where the scope hangs on the gun, the first of these names the model has
        float       scopeLensWindowAspect = 1.3f; // [Scope] fLensWindowAspect: a lens shape this much wider than tall (or taller) is a window
        float       scopeReflexReticleUnits = 40.0f;   // [Scope] fReflexReticleUnits: its own reticle further in front than this: a reflex sight, no picture
        std::string scopeLensShapes = "Glass,Lens"; // [Scope] sLensShapes: parts of a lens shape's name
        std::string scopeScreenShapes = "Screen,!Warp";   // [Scope] sScreenShapes: parts of a recon scope's screen's name, ! for a part ruled out; the picture fills it
        float       scopeScreenEyeCm = 20.0f;       // [Scope] fScreenEyeCm: an eye this far behind the screen sees the scope's magnification
        float       scopeScreenViewDegrees = 75.0f; // [Scope] fScreenViewDegrees: the screen's picture for an eye within this of its axis
        bool        scopeScreenDepth = true;        // [Scope] bScreenDepth: the screen hidden where the eye's depth has something nearer
        float       scopeScreenDepthMargin = 0.05f; // [Scope] fScreenDepthMargin: by more than this, in units
        bool        scopeEyepieceDepth = true;      // [Scope] bEyepieceDepth: a round eyepiece's picture hidden as bScreenDepth's screen
        float       scopeEyepieceDepthMargin = 1.5f;   // [Scope] fEyepieceDepthMargin: by more than this, in units
        float       scopeWindowDepthMargin = 0.05f;    // [Scope] fWindowDepthMargin: a window's (sEyepieces' five numbers), by more than this
        bool        scopeLensRearFace = true;       // [Scope] bLensRearFace: a lens shape's picture on its back, not its middle
        bool        targetingLock = false;          // [Scope] bTargetingLock: a targeting computer locks on while the eye looks down the gun
        float       targetingEnterDegrees = 30;     // fTargetingEnterDegrees: the muzzle this near the view's middle to start
        float       targetingLeaveDegrees = 35;     // fTargetingLeaveDegrees: and past this to stop
        float       targetingAwayDegrees = 80;      // fTargetingAwayDegrees: the barrel this near the line from the eye to the muzzle to start
        float       targetingAwayLeaveDegrees = 85; // fTargetingAwayLeaveDegrees: and past this to stop
        bool        targetingLog = false;           // bTargetingLog: the eye down the gun and off it, and the lock's changes
        float       targetingSwitchSeconds = 0.5f;  // fTargetingSwitchSeconds: a new auto-aim actor takes the lock once it has been it this long
        std::string scopeHideNodes;          // [Scope] sHideNodes: plugin|id:name/name, a scope mod's nodes not drawn
        std::string scopeEyepieces = "dlccoast.esm|037cf3:-1.73/-13.78/5.78/1.1";   // [Scope] sEyepieces: plugin|id:x/y/z/r, a scope mod's eyepiece on its node; x/y/z/w/h a window
        std::string scopeReticleShapes = "TritiumDot,Reticle,Dot:0";   // [Scope] sReticleShapes: parts of the name of a scope's own reticle shape, drawn in the picture
        float       scopeReticleSpreadPixels = 0.5f;   // [Scope] fReticleSpreadPixels: each pixel takes the strongest of that reticle within this many
        bool        scopeGameReticle = true;            // [Scope] bGameReticle: a scope with kHasScope takes its reticle from the game's scope overlay
        int         scopeGameReticleFrame = -1;         // [Scope] iGameReticleFrame: that overlay's frame for every such scope, -1 the zoom data's
        float       scopeGameReticleAperture = 1.0f;    // [Scope] fGameReticleAperture: the share of half the overlay's height on the picture's edge
        bool        dumpGameReticles = false;           // [Debug] bDumpGameReticles: the overlay steps through its frames, each kept as a bmp
        bool        scopeRender = false;          // [Scope] bRender: a third render from a scoped gun's eyepiece, into a picture of its own
        float       scopeRenderScale = 0.3f;      // [Scope] fRenderScale: that picture's size a side, as a share of the eye's render
        float       scopeFieldDegrees = 20.0f;    // [Scope] fFieldDegrees: the angle the eyepiece is taken to fill at the eye
        float       scopeMinMagnification = 2.0f; // [Scope] fMinMagnification: less than this, no picture (reflex and iron sights)
        bool        scopeDraw = false;            // [Scope] bDraw: the picture on the eyepiece in each eye
        bool        scopeSightedForScripts = false;   // [Scope] bSightedForScripts: Papyrus IsInIronSights true for the player while an eye looks through
        bool        stealthSolidWeapon = false;   // [Stealth] bSolidWeapon: the held weapon drawn without the game's stealth refraction
        bool        stealthSolidArms = false;     // [Stealth] bSolidArms: everything in first person drawn without it
        bool        stealthLog = false;           // [Stealth] bLog: the game turning its refraction on and off
        bool        vatsFire = false;             // [VATS] bFire: the trigger fires in VATS, as in FO4VR, rather than queueing an attack
        bool        vatsWalk = false;             // [VATS] bWalk: the stick walks while VATS's targets are picked, not while its shots play
        float       vatsWalkAPPerMetre = 3.0f;    // [VATS] fWalkAPPerMetre: with bWalk, the AP a metre walked costs; 0 = free
        bool        vatsFireCrit = true;          // [VATS] bFireCrit: with bFire, the game's critical button in VATS makes the next shot there a critical
        bool        vatsCritPrompt = true;        // [VATS] bCritPrompt: with bFireCrit and the meter full in VATS, the meter's label shows the buttons
        int         vatsCritHands = 2;            // [VATS] sCritHand: whose lower button arms the critical, 1 the on hand's, 2 the off hand's, 3 both
        bool        vatsFireFillsCrit = true;     // [VATS] bFireFillsCrit: with bFire, each shot landed on someone in VATS fills the critical meter as a VATS hit does
        bool        vatsShowHands = false;        // [VATS] bShowHands: the hands and the gun stay drawn in VATS, as in FO4VR
        bool        vatsEndAtNoAP = false;        // [VATS] bEndAtNoAP: with bFire, VATS ends when AP is 0 or below, as in FO4VR
        bool        vatsKeepUpdating = false;     // [VATS] bKeepUpdating: grab, throw, reload by hand go on in VATS, where the camera's update stops
        float       vatsShotAPMult = 0.0f;        // [VATS] fShotAPMult: AP each shot in VATS takes, times its cost; 0 = none (FO4VR's 0.75)
        bool        vatsGunPick = false;          // [VATS] bGunPick: VATS's target is the one the gun points at, as in FO4VR
        float       vatsGunPickDegrees = 5.0f;    // [VATS] fGunPickDegrees: how far outside a target's bound the gun may point and still pick it
        float       vatsGunPickRadius = 64.0f;    // [VATS] fGunPickRadius: a target's bound at most this round its middle, in units
        float       vatsGunPickEvery = 0.1f;      // [VATS] fGunPickEverySeconds: how often it looks (FO4VR's fVATSTargetUpdateSec 0.1)
        bool        vatsGunPart = false;          // [VATS] bGunPart: with bGunPick, the selected target's part is the one the gun points at
        float       vatsGunPartDelay = 0.1f;      // [VATS] fGunPartChangeSeconds: on another part this long to change
        float       vatsGunPartKeep = 0.0f;       // [VATS] fGunPartKeepDegrees: another part must be this much nearer the gun's line to take over
        float       vatsGunPartKeepShare = 0.2f;  // [VATS] fGunPartKeepShare: and nearer by this share of the selected part's angle off the line
        float       vatsGunPickDelay = 0.25f;     // [VATS] fGunPickChangeSeconds: on another this long to change (FO4VR's fVATSTargetChangeDelay 0.25)
        bool        vatsLeaveView = false;        // [VATS] bLeaveView: VATS's own camera doesn't turn or zoom the view toward the target
        bool        vatsKeepHeading = true;       // [VATS] bKeepHeading: the turn VATS gives the player toward its target is undone as it closes, so the view stays
        bool        vatsPartsOnOverlay = false;   // [VATS] bPartsOnOverlay: VATS's part boxes projected so the overlay shows them over their parts
        bool        vatsFloatChance = false;      // [VATS] bFloatChance: the selected part's box, its hit chance, hangs above the target, as FO4VR's panel
        bool        vatsFloatHideOthers = true;   // [VATS] bFloatHideOtherParts: with bFloatChance, the other parts' boxes hidden, as FO4VR has none
        float       vatsFloatUp = 45.0f;          // [VATS] fFloatUpUnits: above the target's head (FO4VR's fVATSZ:VRUI)
        float       vatsFloatScale = 0.6f;        // [VATS] fFloatScale: its size, times the piece's own (FO4VR's fVATSScale:VRUI)
        float       vatsFloatScaleFrom = 40.0f;   // [VATS] fFloatScaleFromUnits: it grows from this far (FO4VR's fDynamicScaleMinDist:VRUI)
        float       vatsFloatScalePerUnit = 0.003f;   // [VATS] fFloatScalePerUnit: by this a unit further (FO4VR's fDynamicScaleFactor:VRUI); 0 = no growth
        float       vatsFloatPartsSpread = 0.003f;    // [VATS] fFloatPartsSpread: the parts' still layout on the stage, its fraction a unit off the target's chest
        bool        vatsLog = false;              // [VATS] bLog: what NGVR changes in VATS, as it changes it
        bool        throwEnabled = false;         // [Throw] bEnabled: the equipped throwable by hand: behind the back, the pin, the swing
        float       throwStrength = 1.0f;         // [Throw] fStrength: the hand's speed times this
        float       throwMinSpeed = 0.5f, throwFullSpeed = 3.0f, throwMaxSpeed = 40.0f;   // [Throw] fMinSpeed, fFullSpeed, fMaxSpeed: metres a second
        bool        throwFromPlayer = true;       // [Throw] bFromPlayer: fStrength on the hand's speed beside the player's, the run added back as it is
        float       throwPinReachCm = 12.0f;      // [Throw] fPinReachCm: the off-hand's grab takes the pin this near the throwable
        float       throwPinPullCm = 6.0f;        // [Throw] fPinPullCm: and pulls it out this much further off
        std::string throwPinModel;                // [Throw] sPinModel: a model in the off hand once the pin's out (under meshes\), or model|box: its parts in the box; empty, none
        float       throwPinHold[6]{ 3, 0, 0, 0, 0, 0 };   // [Throw] sPinHold: its place from the off hand's palm, as sHold
        std::string throwPinSound;                // [Throw] sPinSound: plugin|id of a sound as the pin comes out; empty, none
        float       throwPinScale = 1.0f;         // [Throw] fPinScale: sPinModel's size, times its own
        std::string throwLighterModel;            // [Throw] sLighterModel: with sLitModels, a lighter in the off hand while one is held; empty, none
        float       throwLighterHold[6]{ 4, -4, -3, 0, 0, 0 };   // [Throw] sLighterHold: its place from the off hand's palm, as sHold
        float       throwLighterScale = 1.0f;     // [Throw] fLighterScale: its size, times its own
        bool        throwLighterFlameUp = true;   // [Throw] bLighterFlameUp: the lighter's flame stands up in the world, whichever way it's held
        float       throwLightReachCm = 12.0f;    // [Throw] fLightReachCm: the lighter's flame this near the rag lights it, no grab; 0 = only by the grab
        bool        throwLightAlongFlame = true;  // [Throw] bLightAlongFlame (dev): measured from anywhere along the flame, not its tip alone
        float       throwLighterFlameAt[3]{ 0, 1.5f, 7.0f };   // [Throw] sLighterFlameAt: the flame's lighting point on the lighter's model
        std::string throwPinParts = "Weapons\\Grenade\\GrenadeFrag.nif|-3,1.9,-1,-0.6,4.7,0.9;DLC04\\Weapons\\RaiderGrenades\\MIRVGrenadeFrag.nif|-3,1.9,-1,-0.6,4.7,0.9;DLC04\\Weapons\\RaiderGrenades\\GrenadeFrag.nif|-3,1.9,-1,-0.6,4.7,0.9;Weapons\\Grenade\\BaseballGrenade.nif|-3.29,2.17,-0.73,1.11,4.1,0.88;DLC04\\Weapons\\RaiderGrenades\\BaseballGrenade.nif|-3.29,2.17,-0.73,1.11,4.1,0.88;CreationClub\\ccSBJFO4003\\PiggyBankBomb\\PiggyBankBomb.nif|32.01,1.57,1.6,36.42,3.53,3.23;Weapons\\Grenade\\PulseGrenade.nif|-0.96,-7.35,-0.39,1.79,-4.62,0.39;Weapons\\Grenade\\PulseGrenadeInstitute.nif|-0.96,-7.35,-0.39,1.79,-4.62,0.39;Weapons\\Grenade\\Stick\\StickGrenadePulse.nif|-1.36,-10.39,-0.38,1.37,-7.68,0.38;Weapons\\Grenade\\NukeGrenade.nif|-0.83,6.07,-0.38,1.52,8.96,0.39;DLC04\\Weapons\\RaiderGrenades\\NukeGrenade.nif|-0.83,6.07,-0.38,1.52,8.96,0.39;DLC04\\Weapons\\RaiderGrenades\\NukeGrenadeCherry.nif|-0.83,6.07,-0.38,1.52,8.96,0.39;Weapons\\Grenade\\Concussion\\ConcussionGrenade.nif|-1.46,2.56,0.93,1.98,5.88,2.26;Weapons\\Grenade\\Flash\\FlashGrenade.nif|-2,1.83,0.87,3.92,7.31,3.35;Weapons\\Grenade\\Flash\\FlashGrenade.nif|1.3,5.67,-1.54,1.87,6.59,1.84;Weapons\\Grenade\\Flash\\FlashGrenade.nif|-0.75,6.38,-1.54,0.14,7.28,1.84;Weapons\\Grenade\\MoleRat\\MoleRatGrenade.nif|-0.02,3.76,-1.52,3.15,7.13,3.42;Weapons\\Grenade\\Incendiary\\IncendiaryGrenade.nif|-2.61,2.08,-2.72,-0.08,4,-0.58";   // [Throw] sPinParts: model|box;...: the throwable's own pin, its parts in the box taken off it at the pull
        bool        throwPinInFingers = true;     // [Throw] bPinInFingers: a throwable's own pin goes on the middle finger's knuckle, not where it was beside the hand
        bool        throwCook = true;             // [Throw] bCook: the fuse burns from the pin, not the throw
        float       throwMinCookSeconds = 0.0f;   // [Throw] fMinCookSeconds: a shorter fuse burns this long in the hand
        float       throwCookFrom = 2;            // [Throw] fCookFrom: a fuse shorter than this starts at the throw, not at the pin
        bool        throwMinesWithoutPin = true;      // [Throw] bMinesWithoutPin: a mine comes into the hand armed, no pin; its fuse starts at the throw
        bool        throwThrownWithoutPin = true;     // [Throw] bThrownWeaponsWithoutPin: so does a knife or dart (an arrow with no timed fuse)
        float       throwKnifeHoldFromBack = 0.25f;   // [Throw] fKnifeHoldFromBack: a knife held this share of its length from its back; 0, its middle
        std::string throwKnifeHold = "-3,1,0,-90,180,0";   // [Throw] sKnifeHold: a knife's hold in place of sHold: blade up out of the fist; empty, sHold
        bool        throwArrowsAsThrown = true;       // [Throw] bArrowsFlyAsThrown: a knife, dart or stick grenade at the throw's speed, the world's gravity
        bool        throwAsObjects = true;            // [Throw] bThrownAsObjects: those three leave the hand as physics objects, as a grabbed thing does
        float       throwObjectHitSpeed = 2;          // [Throw] fObjectHitMetresPerSecond: slower than this, one that touches somebody only bounces off
        float       throwPastHandsSeconds = 0.3f;     // [Throw] fPastHandsSeconds: NGVR's hand and weapon bodies touch nothing this long from a throw
        bool        throwModelFromProjectile = true;  // [Throw] bModelFromProjectile: one whose own model draws nothing is held as its projectile's
        float       throwBack[4]{ -8, -30, 25, 40 };   // [Throw] sBack: over the shoulder: forward, below from, below to, side; cm from the headset
        bool        throwBackLevel = true;             // [Throw] bBackLevel: sBack from the head held level, not along its own axes
        bool        throwBeforeHolsters = true;        // [Throw] bBeforeHolsters: at sBack with one to take, the grip is the throw's, not [Holsters]'
        float       throwHold[6]{ 0, 0, 0, 0, 0, 0 };  // [Throw] sHold: the throwable on the hand bone: x y z units, pitch yaw roll degrees
        std::string throwHoldModels;              // [Throw] sHoldModels: model|sHold;...: a throwable's own hold in place of sHold; empty, none
        bool        throwSavedHolds = false;      // [Throw] bSavedHolds: a throwable's sThrowHold in NGVR-Weapons.ini before sHoldModels and sHold
        bool        throwSavedFingers = false;    // [Throw] bSavedFingers: a throwable's sThrowFingers in NGVR-Weapons.ini pose the holding hand
        std::string throwPinAt;                   // [Throw] sPinAt: model|x,y,z;...: where on its own model the off hand takes the pin; empty, its middle
        std::string throwLitModels;               // [Throw] sLitModels: models;...: lit at the pull, its projectile's flames on it, no pin; empty, none
        bool        throwHideWeapon = true;       // [Throw] bHideWeapon: the gun hidden while the throwable's in the hand
        bool        throwFingersClose = true;     // [Throw] bFingersClose: the hand's fingers closed on the throwable it holds
        bool        throwFingersFitModel = true;  // [Throw] bFingersFitModel: they close on its own shapes' box, turned as it's held, not on its sphere
        bool        throwSetVelocity = true;      // [Throw] bSetVelocity: it leaves at the swing's speed, not the game's throw
        bool        throwKeepSpeed = true;        // [Throw] bKeepSpeed: no air drag on it till it first hits something
        bool        throwHaptics = true;          // [Throw] bHaptics
        bool        throwInVats = true;           // [Throw] bInVats: 0 = no throwable from behind the back while VATS is up
        float       throwHapticSeconds = 0.03f, throwHapticStrength = 0.6f;   // [Throw] fHapticSeconds, fHapticStrength
        bool        throwLog = false;             // [Throw] bLog
        bool        holstersEnabled = false;      // [Holsters] bEnabled: weapons put away on the body and drawn from it by hand
        bool        holstersTwo = true;           // [Holsters] sLayout=Two: the side slot (the game's holstering) and the chest (a pistol's); Body: sRightHip...
        std::string holstersSideSlot = "22, -10, -45, 18, -90, 0, 0";   // [Holsters] sSideSlot: from the eyes with the head level, the gun hand's side
        std::string holstersChestSlot = "-12, 5, -24, 11, 0, -60, 90";  // [Holsters] sChestSlot: the same, the chest across from it
        float       holstersNeckBackCm = 8.0f;    // [Holsters] fNeckBackCm: sLayout=Two's slots hang from this far behind the eyes
        bool        holstersZones = true;         // [Holsters] bZones: sLayout=Two's slots as large zones, the drawn gun pointing down, a square at each
        float       holstersZoneSideCm = 12.0f, holstersZoneTopCm = -10.0f;   // [Holsters] fZoneSideCm, fZoneTopCm (HolstersLogic.h Zones)
        float       holstersZoneChestAcrossCm = 35.0f, holstersZoneChestBottomCm = -55.0f, holstersZoneChestBackCm = -5.0f;   // fZoneChestAcrossCm, ...
        float       holstersZoneFrontCm = 20.0f;   // [Holsters] fZoneFrontCm: both zones end this far ahead of the eyes
        bool        holstersZoneDrawAtSlot = true;  // [Holsters] bZoneDrawAtSlot: with bZones, an empty hand draws only within its slot's radius
        float       holstersDownDegrees = 30.0f;  // [Holsters] fDownDegrees: with bZones, the drawn gun this far below level to go in
        float       holstersSquareCm = 3.0f;      // [Holsters] fSquareCm: with bZones, iShowSlots' square at a slot, this wide
        bool        holstersChestPistolsOnly = true;   // [Holsters] bChestPistolsOnly: only a pistol (WeaponTypePistol) goes in the chest
        bool        holstersLog = false;          // [Holsters] bLog
        std::string holstersButton = "Grip";      // [Holsters] sButton: the gun hand's button that holsters and draws: Grip, A, B or Trigger
        float       holstersRadiusCm = 12.0f;     // [Holsters] fRadiusCm: a slot's size, unless its own key gives one
        float       holstersMarginCm = 3.0f;      // [Holsters] fMarginCm: a hand in a slot stays in until this much further out
        float       holstersHapticSeconds = 0.05f;   // [Holsters] fHapticSeconds, fHapticStrength: the pulse coming into a slot that acts
        float       holstersHapticStrength = 0.5f;
        bool        holstersDrawOnEquip = true;   // [Holsters] bDrawOnEquip: a weapon taken from a slot comes out drawn
        float       holstersSideRetrySeconds = 2.0f;   // [Holsters] fSideRetrySeconds: the side's holster asked again till the game puts it away
        bool        holstersSheathe = true;       // [Holsters] bSheatheAfterHolster: the fists the unequip leaves up are put away
        bool        holstersShow = true;          // [Holsters] bShow: a holstered weapon is drawn on the body, in its slot
        int         holstersShowSlots = 0;        // [Holsters] iShowSlots: 0 none, 1 the slot the hand's in, 2 slots it's near, 3 every slot
        float       holstersShowNearCm = 20.0f;   // [Holsters] fShowNearCm: with 2, this far from a slot's edge
        float       holstersShowColor[4]{ 1.0f, 1.0f, 1.0f, 0.5f };      // [Holsters] fShowRed ... fShowAlpha: a slot's ring; its inside a quarter as strong
        float       holstersShowActColor[4]{ 0.3f, 1.0f, 0.4f, 0.9f };   // [Holsters] fShowActRed ...: the slot a press would act on
        bool        holstersShowDepthTest = true;  // [Holsters] bShowDepthTest: the hand, the gun, the body or the world in front of a slot hides it
        float       holstersCopyMostScale = 4;   // [Holsters] fCopyMostScale: a copy's size past this (or under its inverse) from its nodes' own
        bool        holstersCopyWithoutControllers = true;  // [Holsters] bCopyWithoutControllers: the shown copy made without the model's controllers (the Tesla Cannon crash)
        bool        holstersSideShowWhenAway = true;        // [Holsters] bSideShowWhenAway (dev): the side's copy shown once the game has the weapon away
        bool        holstersSideHideAtPress = true;         // [Holsters] bSideHideAtPress: the gun out of the hand, and at the side, at the press
        std::array<std::string, 5> holstersSlots{ "RLeg_Thigh, 8, 19, 11, 0, -90, 0, 0", "LLeg_Thigh, -8, 19, 11, 0, 90, 0, 180", "Chest, -10, 20, 0, 0, 0, -60, 90", "", "" };   // [Holsters] sRightHip ... sLeftShoulder
        float       testThrow[4]{ 0, 0, 0, 0 };   // [Debug] sTestThrow: seconds after load, metres a second, degrees up, seconds cooked
        float       scopeReticleWidth = 0.006f;   // [Scope] fReticleWidth: the crosshair's thin line, a share of the picture's width
        float       scopeReticleColor[4]{ 0.0f, 0.0f, 0.0f, 0.9f };   // [Scope] fReticleRed, Green, Blue, Alpha
        float       scopeRimShare = 0.12f;        // [Scope] fRimShare: the darkened ring, a share of the picture's radius
        float       scopeRimDarkness = 0.85f;     // [Scope] fRimDarkness: how dark its edge gets
        float       scopeEyeRelief = 0.0f;        // [Scope] fEyeRelief: the exit pupil's distance behind the eyepiece, units; 0 = from its radius
        float       scopeExitPupil = 1.0f;        // [Scope] fExitPupil: its radius, units
        float       scopePupilEdge = 0.75f;       // [Scope] fPupilEdge: how far across its edge fades, units
        bool        scopeKeepAdaptation = true;   // [Scope] bKeepEyeAdaptation: the scope's render doesn't move the eyes' exposure
        bool        scopeFitTube = true;          // [Scope] bFitTube: a scope whose back isn't round gets the tube's ring there as its eyepiece
        bool        scopeMeasureWhenStill = true; // [Scope] bMeasureWhenStill: a new gun model's scope measured once it's held still on the gun a few frames
        bool        scopeSkipHiddenGun = true;    // [Scope] bSkipHiddenGun: no scope or its picture while the gun's node is culled
        bool        scopeHideFirstPersonBySwitch = true;   // [Scope] bHideFirstPersonBySwitch: the game's draw-the-first-person switch off for the scope's render, no node's flags written
        float       scopeUnstickFirstPersonSeconds = 1.0f; // [Scope] fUnstickFirstPersonSeconds: the first person's root culled this long in play with a weapon drawn is shown again; 0 = never
        float       scopeCullWindowMs = 0;        // [Debug] fScopeCullWindowMs: a test's wait inside the scope's render, with whatever it hides hidden
        bool        scopeHideFirstPersonParts = true;   // [Scope] bHideFirstPersonParts: the scope's render hides the first person's children, which the game's own pass doesn't show again
        bool        scopeHideBody = false;        // [Scope] bHideBody: the scope's render leaves out the player's body as well as the first-person gun and hands
        bool        scopeNightVision = false;     // [Scope] bNightVision: a night-vision scope's picture gets the look below in its own image-space pass
        std::string scopeNightVisionModifiers = "zd_ScopeNightVision";   // [Scope] sNightVisionModifiers: the zoom data's image-space modifiers (editor IDs) that mean night vision
        float       scopeNightVisionLook[7]{ 0.0f, 2.5f, 1.1f, 0.8f, 0.3f, 1.0f, 0.3f };   // [Scope] sNightVisionLook: saturation, brightness, contrast, tint amount, tint red, green, blue
        bool        grabEnabled = true;           // [Grab] grip picks up a loose thing near the hand
        bool        grabHeldHits = false;         // [Grab] bHeldHits: a held thing swung into someone lands a [Melee] blow
        bool        grabHeldHitsAsPunch = true;   // [Grab] bHeldHitsAsPunch: that blow made as a punch, whatever weapon's equipped
        float       grabReach = 14;               // units from the palm to the thing's surface, as near as a sphere says
        float       grabPalm = 6;                 // units along the hand from the wrist
        float       grabSearchMargin = 150;       // and how much further to look for a thing's reference, since a big thing's origin is far from its surface
        float       grabMostKg = 40;              // heavier stays where it is
        float       grabMostSpeed = 1000;         // units a second, at most
        float       grabLightKg = 10;             // heavier than this follows the hand slower, in proportion
        float       grabHeavyLeast = 0.25f;       // but never slower than this share of the top speed
        bool        grabKeepUp = false;           // [Grab] bKeepUpWithPlayer: the top speed counts from the player's own movement
        bool        grabCarry = false;            // [Grab] bCarryContents: what rests on or in a held thing gets its change of speed
        float       grabCarryAbove = 12;          // units above the held thing's bounds that still count as resting on it
        float       grabCarryMostChange = 2000;   // units a second passed on in one frame, at most
        float       grabPlayerSpeedSeconds = 0;   // the player's speed is its average over this long; 0, the last frame
        bool        grabLead = false;             // [Grab] bLeadWithPlayer: the player's own velocity on top of the drive's
        float       grabLeadSpeedSeconds = 0.1f;  // [Grab] fLeadSpeedSeconds: that velocity's average over this long
        bool        grabHeavySlows = false;       // what's held slows the player, HIGGS's way
        float       grabSlowPerKg = 0.675f;       // percent of the player's speed for each kg
        float       grabSlowExponent = 1;         // the kg raised to this first
        float       grabSlowMost = 75;            // percent, at most
        float       grabSlowFade = 5;             // seconds it fades over once nothing's held
        float       grabThrowSeconds = 0.1f;      // the throw is the average velocity over this long
        float       grabThrowScale = 1;
        bool        grabThrowLikeGrenades = true;   // bThrowLikeGrenades: a throw's scale is [Throw] fStrength, not fThrowScale
        bool        grabThrowEased = true;          // bThrowEased: and less of it below [Throw] fFullSpeed, as a grenade's
        bool        grabThrowFromPlayer = true;     // bThrowFromPlayer: on the hand's speed beside the player's, not the run's
        float       grabThrowMost = 2800;         // units a second: 40 m/s, a grenade's [Throw] fMaxSpeed
        float       grabThrowSpinScale = 1;       // the share of its spin a thrown thing keeps (HIGGS's 0.6)
        float       grabThrowSpinMost = 0;        // m/s: its centre of mass goes round the palm no faster than this; 0, no limit (HIGGS's 5)
        float       grabBreak = 70;               // stuck further than this from the hand, in units
        bool        grabBodies = false;           // a dead body's part held by a constraint, HIGGS's way
        float       grabKnockedPullUnitsPerSecond = 120;   // [Grab] fKnockedPullUnitsPerSecond: a live ragdoll's part brought to the palm this fast; 0 = at once
        bool        grabKnockedDown = false;      // [Grab] bKnockedDown: with bBodies, a live one's too while it's knocked down
        bool        grabKnockedStaysDown = true;  // [Grab] bKnockedStaysDown: with bKnockedDown, one held doesn't get up (PLANCK)
        bool        grabStanding = false;         // [Grab] bStanding: with bBodies, a part of a living one on its feet whose body is solid ([Melee] bTouch)
        bool        grabOutOfFurniture = true;       // [Grab] bOutOfFurniture: a press on someone in furniture lets them out, the held grip takes them
        float       grabOutOfFurnitureSeconds = 1.5f;   // [Grab] fOutOfFurnitureSeconds: how long the held grip waits for them to come free
        float       grabOutOfFurnitureSettleSeconds = 0.75f;   // [Grab] fOutOfFurnitureSettleSeconds: the stretch measured from where they are till then
        bool        grabYank = false;             // [Grab] bYank: a standing one let go by a fast hand is knocked down along the pull (PLANCK)
        float       grabYankMetresPerSecond = 4;  // the hand's speed in the room past which a let-go is a yank
        float       grabYankSpeedSeconds = 0.06f; // the hand's speed is its movement over this long
        bool        grabYankUndamped = true;   // bYankUndamped: the yank's speed from the controllers as they are, not as bHandDamping steadies them
        float       grabYankLookBackSeconds = 0.25f;   // fYankLookBackSeconds: the fastest of this long before the let-go counts
        float       grabYankAcross = 0.45f;       // the share of the hand's velocity a body takes across, up and down
        float       grabYankUp = 0.35f;
        float       grabYankDown = 0.35f;
        float       grabYankJointFade = 0.9f;     // times this for each joint from the part held
        int         grabYankJoints = 8;           // bodies further than this many joints take none
        float       grabYankKnock = 0;            // KnockExplosion's own push, from the player
        // [Grab] bFootTrip: PLANCK's foot yank. A standing one held by one of sFootTripBones, its held point pulled more than
        // fFootTripUnits from where its animation has it, is knocked down, once each fFootTripCooldownSeconds, for fFootTripActionPoints.
        bool        grabFootTrip = false;
        float       grabFootTripUnits = 22;
        float       grabFootTripCooldownSeconds = 2;
        float       grabFootTripActionPoints = 30;
        std::string grabFootTripBones = "LLeg_Foot,RLeg_Foot,LLeg_Calf,RLeg_Calf";
        // [Grab] bStretchLetGo: with bStanding, a part held (any, a foot or calf too without bFootTrip) pulled more than fStretchUnits
        // from where its animation has it lets go; with the hand at fStretchYankMetresPerSecond or faster (0 never) it's a yank.
        bool        grabStretchLetGo = true;
        float       grabStretchUnits = 22;
        float       grabStretchYankMetresPerSecond = 2;
        float       grabStretchWalkingUnits = 600;   // [Grab] fStretchWalkingUnits: bStretchLetGo's, while the held walk walks them
        float       grabLivingActionPoints = 0;        // [Grab] fLivingActionPoints: a second, holding a living one (PLANCK's stamina 3); 0 none
        float       grabLivingHostileActionPoints = 0; // [Grab] fLivingHostileActionPoints: a hostile one (PLANCK's 10)
        // [Grab] bAggression: PLANCK's aggression without lines. Seconds held add up (a shove fAggressionShoveSeconds, a knock-down
        // fAggressionKnockSeconds); past Low a bump now and then, past High bumps in furniture too, past Assault the game's assault alarm.
        bool        grabAggression = false;
        float       grabAggressionLowSeconds = 0.5f;          // PLANCK's aggressionRequiredGrabTimeLow
        float       grabAggressionHighSeconds = 4.5f;         // aggressionRequiredGrabTimeHigh
        float       grabAggressionAssaultSeconds = 9;         // aggressionRequiredGrabTimeAssault
        float       grabAggressionMostSeconds = 20;           // aggressionMaxAccumulatedGrabTime
        float       grabAggressionForgetAfterSeconds = 10;    // aggressionStopDelay: then down a second a second
        float       grabAggressionShoveSeconds = 2.5f;        // shoveAggressionImpact
        float       grabAggressionKnockSeconds = 10;          // ragdollAggressionImpact
        bool        grabAggressionBump = true;                // PLANCK's enableBump: the game's ActionBumpedInto
        float       grabAggressionBumpEverySeconds = 2;       // aggressionBumpCooldownTime
        float       grabAggressionForgiveUnits = 1600;        // aggressionStopCombatAlarmDistance; 0 never
        // [Grab] bHeldWalks: PLANCK's grabbed-actor movement, by the game's movement planner. Its units and numbers are PLANCK's.
        bool        grabHeldWalks = false;
        float       grabHeldWalkStartUnits = 3;               // grabbedActorMovementStartThreshold
        float       grabHeldWalkStopUnits = 2;                // grabbedActorMovementStopThreshold
        float       grabHeldWalkStartUnitsTwoHanded = 6.5f;   // ...TwoHanded
        float       grabHeldWalkStopUnitsTwoHanded = 3.5f;
        float       grabHeldWalkInfluence = 8;                // grabbedActorMovementRagdollOffsetInfluence: a second
        float       grabHeldWalkLeastUnitsPerSecond = 45;     // grabbedActorMovementZeroSpeedThreshold
        float       grabHeldWalkMostUnitsPerSecond = 300;     // NGVR's
        bool        grabHeldWalkMotionDriven = true;   // bHeldWalkMotionDriven: switched to motion-driven, as PLANCK does
        bool        grabHeldWalkNormalised = true;     // bHeldWalkNormalised: the planner's speed against the NPC's walk, run, sprint
        float       grabHeldWalkSpeedScale = 1;               // what the planner's given for a unit a second
        bool        grabHeldWalkThroughClips = true;          // bHeldWalkThroughClips: the game's start and turn clips don't take it over
        bool        grabHeldWalkTurns = true;                 // bHeldWalkTurns: pulled to one side, it turns to face the pull before it walks
        float       grabHeldWalkTurnStartDegrees = 45.0f;     // fHeldWalkTurnStartDegrees: the pull this far off its facing
        float       grabHeldWalkTurnStartUnits = 12.0f;       // fHeldWalkTurnStartUnits: and this long
        float       grabHeldWalkTurnStopDegrees = 15.0f;      // fHeldWalkTurnStopDegrees: it walks again once it faces the pull this near
        float       grabHeldWalkTurnDegreesPerSecond = 180.0f; // fHeldWalkTurnDegreesPerSecond
        float       grabBodyBreak = 40;           // and let go once the held point's further than this from the palm, for grabBreakSeconds
        float       grabBreakSeconds = 0.4f;      // for this long, and it's dropped
        float       grabLeaveSeconds = 0.3f;      // a thing let go passes through you for this long
        float       grabLeaveClearUnits = 20.0f;  // [Grab] fLeaveClearUnits: unless it's this far clear of your middle, across the floor; 0 = always
        bool        grabLeaveOverHeld = true;     // [Grab] bLeaveOverHeld: or over what a hand still holds
        bool        grabPull = true;              // a thing pointed at comes to the hand
        float       grabPullReach = 420;          // units
        float       grabPullDegrees = 6;          // how far off the line it can be
        float       grabPullRadius = 0;           // fPullRadiusUnits: or this near the line, in units, the nearest the line taken
        float       grabPullLeeway = 0;           // fPullLeewaySeconds: what was pointed at stays the one a press takes this long after
        bool        grabPullFromPalm = false;     // sPullFrom=palm: the line comes out of the palm, not along the controller
        float       grabPullPalmTilt = 0;         // fPullPalmTiltDegrees: with sPullFrom=palm, the line turned from the palm's facing toward the fingertips
        float       grabPullMostSpeed = 500;      // units a second
        float       grabPullSeconds = 2;          // and it's let go if it hasn't arrived by then
        float       grabPullArrive = 8;           // units from the palm counts as there
        bool        grabPullTimeByDistance = false;   // HIGGS's pull time from the distance (HiggsLogic.h PullSeconds), not a top speed
        float       grabPullTimeA = 0.715619f, grabPullTimeB = -0.415619f, grabPullTimeC = 0.656256f;   // its A + B e^(-C metres)
        int         grabPullMode = 1;             // 1: the pointed thing comes at the press; 2: the press locks it and a flick toward you pulls it; 3: the flick sends it flying, a press near it catches it
        float       grabFlickSpeed = 1.2f;        // metres a second toward the head, for mode 2
        float       grabFlickSeconds = 0.1f;      // over this long
        float       grabPullArc = 0.25f;          // mode 2's arc: its height as a share of the distance; 0 is the straight line
        bool        grabFlickUp = false;          // bFlickUp: a flick upward counts too, the faster of up and toward the head taken
        bool        grabFlickAway = false;        // bFlickAway: the hand's speed away from the locked thing counts too, HIGGS's direction
        bool        grabFlickUndamped = true;     // bFlickUndamped: the flick reads the controllers as they are, not as bHandDamping steadies them
        float       grabPullCatch = 63;           // fPullCatchUnits: mode 3, a press with the palm this near a flicked thing catches it
        float       grabPullCatchLeeway = 0.3f;   // fPullCatchLeewaySeconds: or a press this long before it got there
        float       grabPullCatchAfter = 1;       // fPullCatchAfterSeconds: it's left alone this long after it would have reached the hand
        float       grabPullAimSeconds = 0.2f;    // fPullAimSeconds: mode 3's velocity set each frame for this long after the flick
        float       grabPullAimTrack = 0.1f;      // fPullAimTrackSeconds: aimed at the palm as it moves for this long
        float       grabPullAimAbove = 0.7f;      // fPullAimAboveUnits: this far above the palm
        bool        grabPullCatchHeld = false;    // bPullCatchHeld: the flicking hand's grip held from the flick catches it
        float       grabPullCatchSeconds = 0.1f;  // fPullCatchSeconds: a caught thing comes the rest of the way into the hand in this long
        bool        grabPullLetKeeps = true;      // bPullLetKeepsSpeed: let go on its way, a pulled thing keeps its speed
        bool        grabPullForgetsSpeed = true;  // bPullForgetsSpeed: let go just after a pull arrives, it drops
        bool        grabGroupWholeModel = true;   // bGroupWholeModel: a taken or flicked thing's other bodies leave the player's way with it
        bool        grabPullCatchLetDrops = true; // bPullCatchLetDrops: let go in a catch's last stretch, it drops beside the player
        bool        grabPullKeepsUp = true;       // bPullKeepsUp: a pull that isn't an arc goes at its speed beside the player
        bool        grabPullPresents = false;     // a long thing pulled turns on the way to lie along the hand's grip line
        float       grabPresentRatio = 2.0f;      // long: its longest side this many times the next
        float       grabPresentTilt = 0.0f;       // degrees the grip line leans from through the fist toward the fingers
        bool        grabSavedHolds = false;       // a thing picked up takes the hold the adjust mode saved for it (NGVR-Holds.ini)
        float       grabHoldEaseSeconds = 0.15f;  // a thing taken in reach goes over to its saved hold in this time
        bool        grabTriggerEquips = false;    // a weapon or armour held, that hand's trigger takes it and equips it
        bool        grabMouthUse = false;         // food, drink or a chem held to the mouth is used
        float       grabMouthForward = 7.0f;      // units in front of the headset, along its forward
        float       grabMouthBelow = 7.0f;        // units below it, along its up
        float       grabMouthRadius = 5.5f;       // units from there to the held thing's bounds
        float       grabMouthSeconds = 0.08f;     // held there this long
        float       grabMouthMostSpeed = 120.0f;  // units a second, and no faster, against the mouth
        bool        grabAidInjects = false;       // an injector held against the body a moment is used, and isn't drunk at the mouth
        float       grabAidSeconds = 0.5f;        // against it this long
        float       grabAidPointDegrees = 60.0f;  // its long side within this of pointing into the body part
        float       grabAidTorsoTopCm = 20.0f;    // the torso, a capsule from this far below the headset
        float       grabAidTorsoBottomCm = 100.0f;// to this far
        float       grabAidTorsoBackCm = 14.0f;   // its line this far behind the eyes
        float       grabAidTorsoRadiusCm = 17.0f;
        float       grabAidArmCm = 25.0f;         // the other forearm, a capsule this long back from its hand
        float       grabAidArmRadiusCm = 5.0f;
        bool        grabPullSeats = false;        // a thing pulled, with no saved hold, sits in front of the palm instead of through it
        float       grabSeatUnits = 1.5f;         // how far in front of the hand's bone its near side sits, the way the palm faces
        bool        grabSeatByMesh = true;        // bSeatByMesh: that seat measured on the model's points, not its bounds' corners
        float       grabSeatSlabUnits = 4;        // fSeatSlabUnits: those points within this of the palm along the grip line; 0 = all of them
        bool        grabTakeDrawsIn = true;       // bTakeDrawsIn: a thing taken in reach comes to the palm, its nearest point fSeatUnits in front
        float       grabTakeDrawInLeast = 0.5f, grabTakeDrawInMost = 60.0f;   // fTakeDrawInLeastUnits, fTakeDrawInMostUnits: moves it's given
        bool        grabFingersClose = false;     // the holding hand's fingers close till they meet the held thing's bounds, whatever the controller says
        float       grabFingerRadius = 0.6f;      // units: how thick a finger is taken to be, half across
        float       grabFingerTip = 2.0f;         // units: how far a fingertip is past its last joint
        float       grabFingersRoundWithin = 0.2f;// a thing whose two short sides are within this share of each other is round: a capsule, not its box
        bool        grabFingerHint = false;       // the fingers curl a little on what a press would take, with the hand slow, and just after letting go
        float       grabFingerHintCurl = 0.1f;    // 0 open to 1 closed: HIGGS's 0.9 of the way open
        float       grabFingerHintMostSpeed = 0.9f;   // m/s: the hand faster than this, no hint
        float       grabFingerHintSpeedSeconds = 0.06f;  // the hand's speed is its movement over this long
        float       grabFingerHintAfterLet = 0.3f;    // seconds the hint stays after the hand lets go of what it held
        bool        grabThrownNoise = false;      // a thing let go makes a noise NPCs about can hear when it lands, as loud as it's heavy (HIGGS's)
        float       grabNoiseLeastSpeed = 3;      // m/s against what it lands on: slower is no noise
        float       grabNoiseSilentKg = 5;        // lighter lands silently
        float       grabNoiseNormalKg = 10;       // lighter is the game's normal, 50
        float       grabNoiseLoudKg = 50;         // lighter is loud, 100; this or more is very loud, 200
        float       grabLandChange = 1;           // m/s: its velocity changed this much in a frame is a landing
        float       grabLandWatchSeconds = 10;    // a thing let go is watched for landings this long
        float       grabLandPartingSeconds = 0.05f; // a change of way this soon after the let-go with nothing under the ray is the hand parting
        float       grabLandEverySeconds = 0.25f; // one landing a thing in this long at most: a box tumbling hits several frames running
        bool        grabThrownBreaks = false;     // a thing let go that lands fast enough damages itself, and what it lands on if it's no lighter (HIGGS's)
        float       grabBreakLeastSpeed = 5;      // m/s against what it lands on
        float       grabBreakDamage = 1;          // to what it lands on
        float       grabBreakSelfDamage = 1;      // to itself
        // [Grab] bSmashGlass: a thing let go whose model is glass by name smashes as it lands fast: a sound, pieces, and it's gone.
        bool        grabSmashGlass = true;
        bool        grabSmashPersistent = false;   // [Grab] bSmashPersistent: a master's persistent reference smashes too
        float       grabSmashLeastSpeed = 5;      // m/s against what it lands on
        std::string grabSmashModels = "Bottle,Beaker,Flask,Glass,Vase,Jar,Pitcher,Jug";
        std::string grabSmashNotModels = "BottleCap,FiberGlass,Component_";
        std::string grabSmashSound = "Fallout4.esm|03285A";        // FXBulletImpactGlass
        std::string grabSmashPieces = "Fallout4.esm|1C3598";       // VertibirdGlassExplosion: no damage
        float       grabSmashPiecesScale = 0.2f;   // [Grab] fSmashPiecesScale: the pieces' size, of the explosion's own
        bool        grabThrownHurts = true;       // a thing let go landing on someone hurts them where the game's own physics damage wouldn't (PLANCK's)
        float       grabHurtLeastSpeed = 8.0f;    // m/s against them; PLANCK's 400 units a second is 5.7, raised for casual tosses (play test 6 December)
        float       grabHurtLeastKg = 0.1f;       // Havok's kilograms: PLANCK's
        bool        grabThrownByWeight = true;    // [Grab] bThrownByWeight: thrown damage by the game's weight and Strength, the throw costing action points
        float       grabThrownDamagePerWeight = 2.5f;   // damage a pound at Strength 5, times Strength / 5
        float       grabThrownPointsPerWeight = 2;      // [Grab] fThrownActionPointsPerWeight: action points a pound at Strength 5, times 5 / Strength
        float       grabThrownWeightPerKg = 1;          // a thing the game gives no weight: its physics mass, this many pounds a kilogram
        bool        grabThrownPushes = false;     // a thing let go landing on someone pushes the part it met, as a blow does with [Melee] bSoftBody
        float       grabPushMomentum = 10;        // kg m/s that push as a blow of [Melee] fSoftBodyDamageRef; less, less
        bool        grabTwoHands = false;         // a press in reach of what the other hand holds puts both hands on it, instead of changing hands
        float       grabTwoHandsBreak = 20;       // units: the second hand that far off its place on the thing, for fBreakSeconds, comes off it
        int         grabScanFrames = 6;           // how often to look for something in reach
        bool        grabMarker = true;            // a dot on what a press would take
        float       grabMarkerDegrees = 0.6f;     // across, as the eye sees it
        float       grabMarkerColor[4]{ 0.35f, 0.85f, 1.0f, 0.85f };
        bool        grabHighlight = false;        // what a press would take is lit with the game's VATS highlight
        float       grabHighlightColor[3]{ 0.0f, 0.25f, 1.0f };
        float       grabHighlightIntensity = 0.8f;
        bool        grabStash = true;             // let go behind the shoulder and it goes into the inventory
        float       grabStashForwardCm = -5, grabStashBelowCm = 30, grabStashSideCm = 45;   // where, from the headset
        bool        grabHaptics = true;
        float       grabHapticSeconds = 0.03f, grabHapticStrength = 0.6f;
        bool        grabHapticByMass = false;     // the pick-up pulse from the mass, HIGGS's way
        float       grabHapticBase = 0.25f, grabHapticPerKg = 0.06f, grabHapticExponent = 0.6f;
        bool        grabLog = false;
        int         grabLogEvery = 30;            // [Grab] iLogEveryFrames: the held thing's line every this many frames
        bool        twoHand = true;               // the left grip near the barrel holds a gun with both hands
        bool        twoHandMelee = false;         // and something swung, by its handle
        bool        handsArmorHideOnReload = true;   // [Hands] bPowerArmorHideOnReload: those plates hidden too while the off hand holds a magazine or round
        std::vector<std::string> handsArmorTwoHandHide{ "LArm", "RArm" };   // [Hands] sPowerArmorTwoHandHide: in power armor, the first-person shapes named these hidden while both hands hold the gun
        bool        swungHolds = false;           // [Hands] bSwungHolds: something swung held where its sSwungHold in NGVR-Weapons.ini says
        std::string swungHoldTwoHanded = "4.944,-2.220,4.891,90.981,-6.040,-179.070";   // [Hands] sSwungHoldTwoHanded: a two-handed one's hold, none saved
        bool        mirrorByShape = true;         // [Hands] bMirrorByShape: left-handed, what's swung or thrown is in the hand as its right-hand hold looks in a mirror (MirrorLogic.h)
        bool        mirrorGunFingers = true;      // [Hands] bMirrorGunFingers: left-handed, each hand's fingers on a gun are the other's right-handed, from the game's animation, mirrored
        bool        twoHandReachBox = true;       // [Hands] bTwoHandReachBox: the grip takes hold in reach of the box round the gun too, not only of its barrel's line
        float       twoHandMeleeLeast = 5;        // [Hands] fTwoHandMeleeLeastUnits: the off hand takes hold no nearer the main hand than this
        hands::TwoHandSettings twoHandSettings;   // the distances in units, from the INI's metres
        float       twoHandPalm = 6;              // the palm, ahead of the hand bone, in units
        bool        turnsAtWrist = true;          // [Hands] bTurnsAtWrist: a drawn gun's animation hand put on its controller, and a kick and two hands on a melee weapon turn it about that wrist
        bool        wristMoveAlongBarrel = true;  // [Hands] bWristMoveAlongBarrel: that move only along the gun's barrel
        bool        twoHandTurnsAtGrip = true;    // [Hands] bTwoHandTurnsAtGrip: two hands turn a gun about where the fGrip keys put it on the controller
        bool        twoHandAnimationGrip = false; // two hands on a gun: the left hand sits where the game's animation holds the gun, with its fingers
        bool        offHandCarries = false;       // two hands on a gun: the gun hand's grip lets go, the other hand carries it, the gun hand's free
        float       carryRetakeReach = 10.0f;     // the gun hand takes it back within this of the gun's grip along the gun's x, either side, in units
        float       carryRetakeRadius = 3.0f;     // and within this of that line, in units
        float       twoHandAnimationGripMost = 15; // and only if the animation's left hand is this near the barrel's line, in units
        float       twoHandAnimationTurn = 0.5f;   // [Hands] fTwoHandAnimationTurn: the share of the animation's turn the hand takes there
        float       twoHandSlide = 21.0f;          // [Hands] fTwoHandSlideMetres: that hold slides back along the barrel to the hand by up to this, in units
        float       twoHandSlideNearest = 7.0f;    // [Hands] fTwoHandSlideNearestMetres: never nearer the gun hand's grip than this, in units
        bool        twoHandSlideFollows = false;  // [Hands] bTwoHandSlideFollows: that slide follows the hand while held; 0 = taken once, where the hand took the barrel
        bool        twoHandMeleeHandStays = true; // [Hands] bTwoHandMeleeHandStays: two hands on something swung, the off hand kept where it took it
        float       twoHandWristBackMost = 180.0f; // [Hands] fTwoHandWristBackMostDegrees: the off hand there bent back no further from its forearm
        float       twoHandWristInMost = 180.0f;   // [Hands] fTwoHandWristInMostDegrees: nor in, towards the palm
        float       twoHandWristSideMost = 180.0f; // [Hands] fTwoHandWristSideMostDegrees: nor to either side (180 = no limit, each)
        std::string twoHandGrips = "fallout4.esm|01f669:-9.9 -6.0 6.5 -9.9 -1.0 5.0";   // [Hands] sTwoHandGrips: plugin|id:x y z[ x y z], a weapon's own place (or stretch) for the off hand, on its node
        bool        leftHandedSwapsPlaces = true;   // [Hands] bLeftHandedSwapsPlaces: left-handed, a gun on both lists is held by the left hand at sTwoHandGrips' place, the right at sGunHandPlaces'
        std::string gunHandPlaces;                // [Hands] sGunHandPlaces: plugin|id:x y z, where a gun's own hand holds it on its node, in place of its origin
        bool        twoHandGripKeptInReload = true; // [Hands] bTwoHandGripKeptInReload: and not taken while the game reloads: the hold before it's kept
        float       twoHandHoldAfterShotSeconds = 2.5f; // [Hands] fTwoHandHoldAfterShotSeconds: nor after a shot till the animation's hand is back (0 = off)
        float       gunHoldMost = 0;       // [Hands] fGunHoldMostUnits: the animation's hold of the gun farther from the hand than this is passed over for the last near one; 0 off
        float       gunHoldEaseSeconds = 0.2f;   // [Hands] fGunHoldEaseSeconds: the hand goes back over to the animation's hold in this time once it's near again
        float       recoilPitchDegrees = 4.0f, recoilBack = 1.0f, recoilReturnSeconds = 0.07f;   // the gun's kick for a weapon of the reference size
        bool        recoilByWeapon = true;
        float       recoilReference = 1.5f;      // the game's degrees of kick a shot that makes the gun's kick its full size
        bool        recoilProfiles = false;      // [Hands] bRecoilProfiles: the kick scaled for the kind of gun and the hold
        recoil::Profiles recoilProfile;
        float       hapticSeconds = 0.04f, hapticStrength = 1.0f;
        bool        aimFromMuzzle = true;   // shots leave the muzzle along the barrel (0 = the game's: from the camera at the crosshair)
        float       muzzleAwayDegrees = 45;  // [Hands] fMuzzleAwayDegrees: a projectile node turned more than this from the gun's forward: the gun's forward for shots and the laser
        bool        casingsPassShots = true; // [Hands] bCasingsPassShots: spent cases on the projectile layer near the player moved to the shell casing layer after a shot
        std::string casingNames = "casing";  // [Hands] sCasingNames: name parts, any case, that make a loose body a spent case for bCasingsPassShots
        float       spreadScale = 1.0f;     // [Hands] fSpreadScale: the player's shots spread this share of the gun's hip-fire cone (1 the game's, 0 none)
        bool        spreadAtSights = false; // [Hands] bSpreadAtSights: the share is each gun's own at its sights, as the game's aimed shots have it
        bool        placeMuzzleFlash = true; // a shot's flash and smoke go on the gun in the hand (0 = the game's: where its animation holds the gun)
        bool        placeBeams = false;      // the player's beams (the Gatling Laser's, the Cryolator's) start at the gun in the hand, not where its animation holds it
        bool        turnBeams = true;        // [Hands] bTurnBeams: with placeBeams, each beam also turned onto its own line from the drawn muzzle
        bool        placeFlames = false;     // the player's flames (the Cryolator's stream) moved, in their own update, as far and turned as the gun is from where its animation holds it
        bool        aimFlames = true;            // [Hands] bAimFlames: a flame's own per-frame aim from the drawn muzzle, as its shot's
        bool        weaponLightsFollow = true;   // [Hands] bWeaponLightsFollow: the held weapon's lights (the Minigun's overheat glow) shine from the drawn weapon
        std::string weaponParticlesLocal = "fallout4.esm|0fa2f6,fallout4.esm|0e942b,fallout4.esm|0fe268,fallout4.esm|221235";   // [Hands] sWeaponParticlesLocal: these weapons' particle systems move with them, not the world
        bool        logShots = false;       // a line for every shot, not just the first few

        bool        firstPersonPerEye = true;  // the arms and the weapon get the eye offset too (0 = both eyes at the head: they look infinitely far)
        bool        firstPersonInWorld = false; // [Stereo] the arms and the weapon drawn with the world's depth, so what's in front hides them
        bool        firstPersonOwnFrustum = true;   // [Stereo] bFirstPersonOwnFrustum: the first-person camera given each render's frustum before its cull
        std::string keepScreenMenus;   // [Stereo] sKeepScreenMenus: while one's up, the screen target ([Pipboy] iScreenTarget) kept through the left eye's interface call
        std::string interfaceOnceMenus;   // [Stereo] sInterfaceOnceMenus: while one's up, the interface's 3D pieces drawn in the right eye's image-space pass only
        bool interfaceLayersOnce = false;   // [Stereo] bInterfaceLayersOnce: the interface's second call in the right eye's image-space pass only
        std::vector<std::string> interfaceDrawLast{ "FlatScreenModel" };   // [Stereo] sInterfaceDrawLast: renderers drawn after the others of their depth in each interface call
        bool imageSpaceTailOnce = false;    // [Stereo] bImageSpaceTailOnce: image-space effects 15 to 21 in the right eye's pass only
        bool imageSpaceTailUnbind = true;   // [Stereo] bImageSpaceTailUnbind (dev): with it, the render targets' textures taken off as those passes would
        bool        eyeSizedTargets = true; // the engine's screen-sized render targets are made at the eye size, not the window's
        int         eyeWidth = 0, eyeHeight = 0;  // that size; 0 = what the headset recommends
        float       renderScale = 1.0f;     // multiplies the eye size (0.7 for performance, 1.3 for supersampling)
        bool        windowVsync = false;    // keep the window's vsync while a headset is active (0 = the headset paces frames)
        // [UI]
        // [HandHud]: pieces of the HUD on the hands and around the head.
        bool        handHudEnabled = true;
        float       handHudRefresh = 0.25f;     // seconds between readings of where the HUD movie has the pieces
        float       handHudPad = 6.0f;          // stage units added round each piece, for the glow
        bool        handHudLeaveOutOthers = true;    // [HandHud] bLeaveOutOthers: a piece is drawn without the other pieces' elements its box takes in
        bool        handHudFindDisplayedChild = true;    // [HandHud] bFindDisplayedChild (dev): a sizeless member gives way to the display list's child
        bool        handHudReadOnShownChildren = true;   // [HandHud] bReadOnShownChildren: a bShownChildrenOnly piece read again as its shown children change
        bool        handHudSkipStageCovers = true;   // [HandHud] bSkipStageCovers: an element's bounds without a part that covers the whole stage
        bool        handHudRestLeavesOthers = true;  // [HandHud] bRestLeavesOthers (dev): sElements=*'s parts leave out the other pieces' elements
        float       handHudUnit = 0.0005f;      // metres per stage unit, for a piece with no width of its own
        bool        handHudFillHealth = true;   // HP's bar filled from the player's health until the game first does it
        bool        handHudPowerArmorNormal = false;   // [HandHud] bPowerArmorAsNormal: in power armor the HUD as outside it
        std::vector<std::string> handHudPowerArmorShow;  // [HandHud] sPowerArmorShow: the HUD's elements kept showing in power armor
        bool        handHudPowerArmorShowInPipboy = true;   // [HandHud] bPowerArmorShowInPipboy: and while the Pip-Boy is up (0 = left to the game then)
        bool        handHudFusionCore = false;       // [HandHud] bFusionCoreMeter: with bPowerArmorAsNormal, a fusion core meter and count in power armor
        bool        handHudFusionCoreInPipboy = true;   // [HandHud] bFusionCoreInPipboy: that meter kept while the Pip-Boy is up
        std::string handHudFusionCoreLabel = "FC";   // [HandHud] sFusionCoreLabel: its label, before the count
        float       handHudFusionCoreOffset[2]{ -150, -46 };   // [HandHud] sFusionCoreOffset: its place from the AP meter's, stage units
        bool        handHudGlance = false;      // pieces on a hand show only while it's turned towards the eyes
        bool        handHudFaceEyes = true;     // [HandHud] bFaceEyes: sOn=body and lag pieces turned to face the eyes
        float       handHudGlanceEnter = 35, handHudGlanceLeave = 50, handHudLook = 35, handHudFade = 0.15f;
        struct HudPiece
        {
            std::string name;
            std::vector<std::string> elements;   // display objects under the movie's root
            std::string menu = "HUDMenu";       // the menu whose movie has them
            std::string withMenu;                // a menu that must be open too, or the piece cuts nothing; empty: none
            std::string on = "left";             // left, right, head, target (beside what you'd activate), hide, or overlay (stays with the rest)
            std::string shownBy;                 // an element whose showing the piece follows: only while it shows, or with ! first only while it doesn't
            std::vector<std::string> alwaysOn;   // of these elements, the ones kept showing when the game would fade them out
            float mount[6]{};                    // x y z metres, pitch yaw roll degrees
            float width = 0;                     // metres across; 0 goes by metres per unit
            float metresPerUnit = 0;             // 0: [HandHud] fMetresPerUnit
            float alpha = 1;
            float pad = -1;                      // stage units; below 0: [HandHud] fPadUnits
            float region[4]{};                   // fractions of the screen, when no element is found
            bool  inGeneralMode = true;          // [Workshop] bTwoModes: drawn in General (and Carry) too; 0: in Spawn only
            std::vector<std::string> hideWith;   // sHideWith: while one of these menus is open, the piece's elements are faded out (the HUD's pieces)
            bool  shownChildrenOnly = false;     // bShownChildrenOnly: an element measured by its children that show, not its hidden ones
            bool  cutsWhenCovered = false;       // bCutsWhenCovered: a HUD piece that cuts under sCoveringMenus too, only what of it shows
            bool  rest = false;                  // sElements=*: every element of its menu no other piece names, each that shows where it sits
            std::vector<std::string> leaveOnOverlay;   // sLeaveOnOverlay: with sElements=*, elements it leaves on the overlay
            float stageMove[2]{};                // sStageMove: stage units its elements are moved by in their movie, out of another piece's box
            std::vector<std::string> stageHide;  // sStageHide: elements hidden while those are moved (FallUI's shadow of the prompt, which stays put)
        };
        std::vector<HudPiece> hudPieces;
        std::string handHudEnemyName{ "TopCenterGroup_mc.EnemyHealthMeter_mc.DisplayText_tf" };   // [HandHud] sEnemyNameElement: the text field with the enemy's name
        float       handHudEnemyUp = 45.0f;            // [HandHud] fEnemyUpUnits: sOn=enemy pieces this far above its head (FO4VR's fEnemyHealthZ:VRUI)
        float       handHudEnemyScale = 0.6f;          // [HandHud] fEnemyScale: their size, times the piece's own (FO4VR's fEnemyHealthScale:VRUI)
        float       handHudEnemyScaleFrom = 40.0f;     // [HandHud] fEnemyScaleFromUnits (FO4VR's fDynamicScaleMinDist:VRUI)
        float       handHudEnemyScalePerUnit = 0.003f; // [HandHud] fEnemyScalePerUnit (FO4VR's fDynamicScaleFactor:VRUI); 0 = no growth
        bool        handHudLog = false;            // [HandHud] bLog: the enemy bar's place once a second, each piece's parts and elements as they change
        bool        handHudEnemyGameChoice = false;    // [HandHud] bEnemyGameChoice: the bar's actor is the game's own choice (VATS, auto-aim, pick), as FO4VR; 0 = by gaze
        float       handHudEnemyAboveVats = 0.3f;      // [HandHud] fEnemyAboveVatsMetres: in VATS, raised this much more (times its size), over VATS's box
        float       handHudTargetMove = 0.75f;   // [HandHud] metres the pick moves from a target piece's place before the piece follows it
        bool        handHudTargetTilt = true;    // [HandHud] a target piece leans to face the eyes, not only turns
        std::vector<std::string> handHudHideWithMenus;   // [HandHud] sHideWithMenus: while one of these is open, the HUD's pieces' elements are faded out
        std::vector<std::string> handHudCovering{ "WorkshopMenu" };   // [HandHud] menus drawn over the HUD's places: while one's open, the HUD's pieces cut nothing
        float       handHudTargetNearest = 0.5f; // [HandHud] metres from the eyes a target piece comes no nearer than
        float       handHudTargetMinDegrees = 16.0f;   // [HandHud] fTargetMinDegrees: a target piece far off grows to this many degrees across; 0 off
        bool        handHudOneBodyYaw = true; // [HandHud] bOneBodyYaw: sOn=body pieces share one body heading, kept whether or not one shows
        float       handHudTargetSettle = 0.2f;   // [HandHud] fTargetSettleSeconds: a target piece moves once the pick has stayed by its new point this long
        bool        handHudTargetMovesWithRef = true;   // [HandHud] bTargetMovesWithRef: a target piece leaves at once when the game's pick is on another reference
        float       handHudTargetNewList = 0.25f;       // [HandHud] fTargetNewListSeconds: then the longest wait for the game's list to close
        bool        handHudTargetOnlyWhilePicked = true;   // [HandHud] bTargetOnlyWhilePicked: a target piece moves only while the pick's on something, within reach
        bool        pickFromHeadsetRoot = true;   // [Activate] bPickFromHeadsetRoot: the pick's line from the root as the headset placed it
        float       pickSmoothSnap = 50.0f;   // [Activate] fSmoothSnapUnits: a pick start that jumps further than this isn't eased; 0 always eased
        bool        handHudTargetOnPickLine = true;   // [HandHud] bTargetOnPickLine: a target piece's ray along the game's pick's eased line
        float       handHudTargetReach = -1;   // [HandHud] fTargetReachUnits: that reach; -1 the game's fActivatePickLength
        int         handHudTargetLayer = -1;     // [HandHud] iTargetLayer: the collision layer the target piece's ray goes as; -1 the game's pick's group word, as before
        bool        hudInEyes = true;      // the game's HUD layers composited onto each eye as a fixed overlay
        std::vector<int> hudLayers{ 18 };   // the render targets holding the Scaleform layers
        std::vector<std::string> modelLayerMenus;   // [UI] while one of these menus is open, modelLayer goes over the first HUD layer's copy
        int         modelLayer = 25;       // [UI] the render target the game draws menus' 3D models into, for the flat screen only
        float       modelLayerRegion[4]{ 0.167f, 0.765f, 0.665f, 0.101f };
        std::vector<std::string> inspectLayerMenus;   // [UI] sInspectLayerMenus: while one is open, inspectLayer goes over the menus' layer the panel shows, where it isn't black
        std::vector<int> inspectLayerOf;   // [UI] sInspectLayerMenus' "Menu:target": that menu's own target, -1 for inspectLayer; one per name above
        bool        inspectUnderMenus = true;   // [UI] bInspectUnderMenus: the inspected item goes under the menus, not over them
        int         inspectLayer = 25;     // [UI] iInspectLayer: the render target the game draws an inspected item into, for the flat screen only
        bool        inspectLayerOtherDrawn = true;   // [UI] bInspectLayerOtherDrawn (dev): with bInspectLayerWhenDrawn, another listed target drawn this frame
        bool        inspectOtherOver = true;   // [UI] bInspectOtherOver (dev): the item from that other target over the menus' layer, whatever bInspectUnderMenus
        bool        inspectNoGameCopy = true;   // [UI] bInspectNoGameCopy: the game's copy of that item into the menus' layer skipped, the item under it
        bool        inspectLayerWhenDrawn = false;   // [UI] bInspectLayerWhenDrawn: only on frames the game drew into that target
        bool        consoleFromScreen = false;   // [UI] bConsoleFromScreen: the console's part of the flat screen goes over the menus' layer
        float       consoleRegion[4]{ 0.0f, 0.58f, 1.0f, 0.42f };   // [UI] sConsoleRegion: x y w h fractions of both   // [UI] x y w h fractions of both: the part of modelLayer that goes over
        bool        consoleNoWorld = false;      // [UI] bConsoleNoWorld: of that part, only what differs from the world before the UI (the lines, the HUD) goes over
        float       consoleShade = 0.5f;         // [UI] fConsoleShade: with it, the share of the world the console's backdrop leaves (measured 0.5 on 1.11.240)
        bool        consoleAnyShade = false;     // [UI] bConsoleAnyShade: any even darkening from fConsoleShade to none is the backdrop's (its soft top edge)
        bool        consoleSmallPanel = false;   // [UI] bConsoleSmallPanel: with only the console up, the panel is its part alone, the world round it
        std::string smallPanelMenus;             // [UI] sSmallPanelMenus: "Menu:x,y,w,h;...", a menu alone on the panel shows that part alone
        bool        smallPanelFits = true;       // [UI] bSmallPanelFits: a MessageBoxMenu's part grows to hold what of it shows
        float       smallPanelFitMargin = 0.01f;   // [UI] fSmallPanelFitMargin: round that, a fraction of the screen
        std::vector<std::string> ownImageMenus{ "MessageBoxMenu" };   // [UI] sOwnImageMenus: on the small panel, a menu's own turn of the menus' layer, alone
        int ownImageHoldFrames = 2;   // [UI] iOwnImageHoldFrames: frames in a row a menu's own picture is kept over a draw cut short
        bool        panelOnlyForInput = false;      // [UI] bPanelOnlyForInput: an unlisted menu that takes no input stays on the overlay
        std::string inputMenus;                    // [UI] sInputMenus: menus counted as taking input whatever their flags
        std::string hiddenHints;                      // [Prompts] sHiddenHints: button hints hidden, by menu and path
        std::string noBackdropMenus = "DialogueMenu";   // menus that keep the world behind them clear of the panel's backdrop
        std::string closeMenus;   // [UI] sCloseMenus: game menus closed as they open
        std::string wholePictureMenus = "LevelUpMenu,PlayBinkMenu";  // [UI] sWholePictureMenus: drawn into the game's picture, not iMenuLayer
        bool        noMenuBlur = true;     // the world stays sharp behind menus
        bool        benchQuickExit = true;   // [UI] bBenchQuickExit: a bench left while the game still sits you at it closes at once (BenchExit.cpp)
        bool        benchQuickStand = true;  // [UI] bBenchQuickStand: a bench's way out ended as its menu closes (Camera.cpp QuickStand)
        bool        benchKeepPlace = true;   // [UI] bBenchKeepPlace: the view stays where you stood at a workbench, the player put back after (Camera.cpp)
        bool        noTestCard = true;     // [UI] bNoTestCard: no loading screen's grid over the world while the Pause menu is open (Panel.cpp)
        bool        hideCrosshair = true;  // the game's crosshair off (its own bCrosshairEnabled): the gun and the laser are the aim
        bool        hideCrosshairElement = true;   // bHideCrosshairElement: with bHideCrosshair, the crosshair's picture (CrosshairBase_mc) faded out too
        std::vector<std::string> hideHudElements{ "RightMeters_mc.FlashLightWidget_mc" };   // sHideHudElements: the HUD movie's elements faded out
        std::string weaponKeywords = "fallout4.esm|05a665+fallout4.esm|0b2bee,dlcnukaworld.esm|01a5be-dlcnukaworld.esm|042c62,dlcnukaworld.esm|01a5be+fallout4.esm|10a2be";   // [Game] sWeaponKeywords: weapon+keyword (given) or weapon-keyword (taken), plugin|id, as the data loads
        bool        skipFeaturedItems = false;  // [UI] bSkipFeaturedItems: no paused inspect screen when a legendary item is first picked up
        std::string featuredKeep = "BOOK,MISC";   // [UI] sFeaturedKeep: with the skip, base forms of these types that carry the keyword keep their screen
        bool        workshopNoObjectLimit = true;   // settlements have no object limit: the budget always reads empty
        bool        workshopLog = false;   // log workshop mode, what's placed and the budget meter, for tests
        bool        workshopGridSnap = false;   // the game's bWorkshopEnableGridBasedSnapping:Workshop
        bool        workshopOutlines = true;    // the game's bWorkshopShaderOutlineByDefault:Workshop
        bool        workshopObjectSnap = true;  // things snap to each other's snap points, as the game does
        bool        workshopGroundSnap = true;  // things drop to the ground under where they're held, as the game does
        bool        workshopStickBrowses = false;  // [Workshop] bStickBrowses: in workshop mode the turning stick is the menu's d-pad
        bool        workshopStickRotates = false;  // the turning stick's x rotates what's held, as the game's triggers do, instead of turning
        bool        workshopStickRotatesReversed = false;  // stick right works the left trigger's rotate instead: clockwise seen from above
        int         workshopPointer = -1;       // sPointer: what workshop mode points with, 1 right, 0 left, -1 the head (the game's own)
        bool        workshopPointerSwaps = true;   // bPointerSwaps: left-handed, the other hand
        int         workshopPointerHand = -1;   // the hand it is then (Config.cpp's Placed)
        bool        workshopFacingPointer = true;   // [Workshop] sFacing=pointer: with sPointer a hand, what's held faces by its line's heading, not the head's
        float       workshopSmoothSeconds = 0;   // [Workshop] fSmoothSeconds: the hand's pointing line averaged over this long; 0 = not
        float       workshopSmoothResetUnits = 6;   // [Workshop] fSmoothResetUnits: a held point moved further than this in a frame starts it again
        bool        workshopTriggerAccepts = false;   // [Workshop] bTriggerAccepts: the pointing hand's trigger is the pad's A in workshop mode
        bool        workshopLaserTriggerClicks = true;   // [Workshop] bLaserTriggerClicks: not while its laser is on a menu's panel
        bool        workshopLeaveHoldKeepsButton = true; // [Workshop] bLeaveHoldKeepsButton: a press begun in workshop mode stays its own till let go
        bool        workshopHoldToEnterOverLoot = true;  // [Workshop] bHoldToEnterOverLoot: bHoldToEnter's gate with a container's loot list up too
        float       workshopRotateSpeed = 0;   // [Workshop] fRotateSpeed: degrees a second at full stick; 0 = the game's own, by its triggers
        float       workshopRotateFineSpeed = 15;   // [Workshop] fRotateFineSpeed: the same with bRotateFine on
        bool        workshopRotateFine = false;   // [Workshop] bRotateFine: the fine speed; the quick menu's Workshop section switches it
        bool        workshopStickPushPull = false;   // [Workshop] bStickPushPull: the stick's y sends what's held away and brings it back
        float       workshopPushPullSpeed = 200;   // [Workshop] fPushPullSpeed: units a second at full stick
        bool        workshopPushAlongGround = false;   // [Workshop] bPushAlongGround: a refused push moves what's held along the ground
        bool        workshopStepsAsTasks = false; // [Workshop] bStepsAsTasks: the stick's steps and the nudge run as F4SE tasks, off the camera's update
        bool        workshopGripMoveStick = false;   // [Workshop] bGripMoveStick: the pointing grip gives the moving stick to what's held
        float       workshopSnapRadiusScale = 1;   // [Workshop] fSnapRadiusScale: the game's snap search radius times this, FO4VR's 2.5
        float       workshopPickReach = 0;   // [Workshop] fPickReach: how far, in units, workshop mode picks a thing to move; 0 = the game's 600
        bool        workshopHaptics = false;   // [Workshop] bHaptics: a tick in the pointing hand when what's pointed at changes, on a snap, on placing
        float       workshopHapticSeconds = 0.01f;   // [Workshop] fHapticSeconds
        float       workshopHapticStrength = 0.3f;   // [Workshop] fHapticStrength
        bool        workshopOffGripRaises = false;
        bool        workshopOffHandBack = false;   // [Workshop] bOffHandBack: the off hand's upper face button puts back what's held (a tap) or leaves (a hold)
        bool        lockpickReleaseTurn = true;   // [Lockpick] bReleaseTurn: the game's TurnLock with 0 as bVR's turn stops
        bool        workshopHoldToEnter = false;   // [Workshop] bHoldToEnter: in play near a workshop, holding the off hand's upper button enters it
        float       workshopEnterHoldSeconds = 0.5f;   // [Workshop] fEnterHoldSeconds: how long
        float       workshopLeaveHoldSeconds = 0.5f;   // [Workshop] fLeaveHoldSeconds: how long bOffHandBack's button is held to leave
        bool        workshopPlaceOnPointing = false;   // [Workshop] bPlaceOnPointingTrigger: with bTwoModes, Spawn and Carry place on the pointing hand's trigger
        bool        workshopOffTriggerWires = true;   // [Workshop] bOffTriggerWires: with bTwoModes the off hand's trigger is the pad's Y, Attach Wire
        int         workshopSupplyLineControl = 1;   // [Workshop] sSupplyLineControl: with bTwoModes the control that's the pad's RB, a SupplyControl
        bool        patchesEnabled = true;          // [Patches] bEnabled: what other plugins' compatibility patches give (api/NGVR_API.h) is used
        std::string patchesIgnore;                  // [Patches] sIgnore: patches by name, comma-separated, whose entries and values aren't used
        bool        workshopTwoModes = false;   // [Workshop] bTwoModes: General and Spawn, the off hand's upper button between them (WorkshopLogic.h)
        int         workshopGeneralTapA = 1;    // [Workshop] sGeneralTapA: a tap of the pointing hand's A in General, a PointedAction (1 scrap)
        int         workshopGeneralHoldA = 2;   // [Workshop] sGeneralHoldA: the same held fGeneralHoldSeconds (2 store)
        float       workshopGeneralHoldSeconds = 0.5f;   // [Workshop] fGeneralHoldSeconds
        float       workshopMoveSpeed = 0;
        float       workshopBuildTimescale = 0;   // [Workshop] fBuildTimescale: the game's clock while in workshop mode; 0 = as it is   // [Workshop] fMoveSpeed: the move mode's left stick, units a second at full; 0 = the game's own   // [Workshop] bOffGripRaises: in the game's move mode the other hand's grip is the pad's LB
        float       workshopLogItemSeconds = 0.5f;   // [Workshop] fLogItemSeconds: how often bLog's line on the held item; 0 = every frame
        bool        workshopPlaceInRed = false;   // things go down where the game shows them red, for the reasons below
        std::string workshopPlaceInRedReasons = "Floating,Intersecting,Unsupported,MustSnap,RadiusOverlap";   // sPlaceInRedReasons
        std::uint32_t workshopPlaceInRedMask = 0;   // the same as bits, bit N for placement status N (WorkshopLogic.h)
        bool        workshopNudge = false;   // [Workshop] bNudge: what's held stays where it is, moved and turned only by nudges
        std::string workshopNudgeSteps = "1,5,10,25,50";      // [Workshop] sNudgeSteps: a move's lengths to choose from, in units
        std::string workshopNudgeTurnSteps = "1,5,15,45,90";  // [Workshop] sNudgeTurnSteps: a turn's sizes to choose from, in degrees
        int         workshopNudgeStep = 2;       // [Workshop] iNudgeStep: which of sNudgeSteps a move takes, from 0
        int         workshopNudgeTurnStep = 2;   // [Workshop] iNudgeTurnStep: which of sNudgeTurnSteps a turn takes, from 0
        std::string workshopNudgeFrame = "World";   // [Workshop] sNudgeFrame: which way X, Y and Z point: World, Player or Object
        bool        workshopNudgeStopsSnaps = true;   // [Workshop] bNudgeStopsSnaps: ground, object and grid snap off while nudging
        bool        workshopNudgeOffPlaces = true;    // [Workshop] bNudgeOffPlaces: nudge mode turned off with something held puts it down where it is
        bool        workshopNudgeBLeaves = true;      // [Workshop] bNudgeBLeaves: in nudge mode the on hand's B switches it off, not the game's B
        bool        workshopNudgeOnClosesWheel = true;   // [Workshop] bNudgeOnClosesWheel: switching nudge mode on shuts the quick menu
        bool        workshopNudgeNew = false;         // [Workshop] bNudgeNew: the build menu's new things are nudged too, not only placed ones
        bool        workshopNudgeCarried = true;      // [Workshop] bNudgeCarried: with bTwoModes, anything taken in Carry is nudged, linked or not
        bool        workshopNudgeWheel = true;        // [Workshop] bNudgeWheel: the quick menu opens at its Nudge section as something's taken
        std::string workshopNudgeButtons{ workshop::kNudgeButtonsDefault };   // [Workshop] sNudgeButtons: that section's buttons, in order
        std::string workshopNudgeRingButtons = "frame";   // [Workshop] sNudgeRingButtons: of those, the ones on the middle ring beside the sections
        float       workshopNudgeAxisMetres = 0.5f;   // [Workshop] fNudgeAxisMetres: the X, Y and Z beams' length while nudging; 0, none
        float       workshopNudgeAxisWidthDegrees = 0.3f;   // [Workshop] fNudgeAxisWidthDegrees: their width, as an angle from the eye
        bool        workshopPointerBeam = false;           // [Workshop] bPointerBeam: a beam along the pointing hand's line in workshop mode
        bool        workshopPointerBeamOffInQuick = true;  // [Workshop] bPointerBeamOffInQuick: no beam while the quick menu (the wheel) is open
        bool        workshopNudgeBox = false;              // [Workshop] bNudgeBox: while nudge mode is on, a box by the pointing hand says so
        float       workshopNudgeBoxMount[6]{ 0, 0.14f, 0.0f, -60, 0, 0 };   // [Workshop] sNudgeBoxMount: where on the pointing hand, as sMount
        float       workshopNudgeBoxWidth = 0.12f;         // [Workshop] fNudgeBoxWidth: metres
        float       workshopNudgeBoxHeight = 0.036f;       // [Workshop] fNudgeBoxHeight: metres
        bool        workshopPointerBeamAtHand = false;     // [Workshop] bPointerBeamAtHand: that beam from the hand as it is now
        float       workshopPointerBeamUnits = 2000.0f;    // [Workshop] fPointerBeamUnits: how far it reaches with nothing held
        float       workshopPointerBeamWidth = 0.004f;     // [Workshop] fPointerBeamWidth: in metres
        bool        workshopPointerBeamDepth = false;      // [Workshop] bPointerBeamDepth: hidden behind what's nearer, as the laser sight
        float       workshopPointerBeamDotDegrees = 0.6f;  // [Workshop] fPointerBeamDotDegrees: the dot at its end, as an angle from the eye
        float       workshopPointerBeamColour[4]{ 1.0f, 0.75f, 0.2f, 0.85f };   // [Workshop] sPointerBeamColour: r, g, b, a
        bool        workshopPalette = false;   // [Workshop] bPalette: a column of the switches on the off hand in workshop mode, poked with the other hand
        std::string workshopPaletteButtons{ workshop::kPaletteButtonsDefault };   // [Workshop] sPaletteButtons: its switches, top to bottom
        float       workshopPaletteMount[6]{ 0.1f, -0.01f, 0.03f, -43.0f, 32.0f, 0.0f };   // [Workshop] sPaletteMount: on the off hand, as [HandHud]'s sMount
        float       workshopPaletteWidth = 0.08f;       // [Workshop] fPaletteWidth: metres across
        float       workshopPaletteRowMetres = 0.032f;  // [Workshop] fPaletteRowMetres: each button's height, its share of the gaps included
        bool        workshopPaletteTipFinger = true;    // [Workshop] sPaletteTip=finger: the drawn forefinger's tip pokes
        float       workshopPaletteTip[3]{ 0.0f, -0.02f, -0.07f };   // [Workshop] sPaletteTip: or this, in its controller's axes, metres
        float       workshopPaletteRelease = 0.015f;    // [Workshop] fPaletteReleaseMetres: how far back out a poke goes before it can press again
        float       workshopPaletteTipDot = 0.006f;     // [Workshop] fPaletteTipDotMetres: the fingertip's dot near the palette; 0, none
        float       workshopPaletteHapticSeconds = 0.02f, workshopPaletteHapticStrength = 0.5f;   // [Workshop] fPaletteHapticSeconds and fPaletteHapticStrength
        // [GunPalette]: a column of buttons beside the drawn gun, each a mod's aid item, poked with the other hand (GunPalette.cpp)
        bool        gunPalette = true;                 // [GunPalette] bEnabled
        std::string gunPaletteButtons;   // [GunPalette] sButtons: Label=item[@what the gun needs];...
        float       gunPaletteMount[6]{ -0.08f, 0.03f, -0.02f, -30.0f, -20.0f, 0.0f };   // [GunPalette] sMount: on the gun hand, as [HandHud]'s, given for the right
        float       gunPaletteWidth = 0.06f;           // [GunPalette] fWidth: metres across
        float       gunPaletteRowMetres = 0.028f;      // [GunPalette] fRowMetres: each button's height, its share of the gaps included
        bool        gunPaletteHideOnTwoHands = true;   // [GunPalette] bHideOnTwoHands: not while both hands hold the gun
        float       gunPalettePokeMostSpeed = 1.5f;    // [GunPalette] fPokeMostMetresPerSecond: a fingertip faster through it isn't a press; 0, any
        bool        gunPaletteLog = false;             // [GunPalette] bLog
        bool        gunPaletteStickMenu = true;        // [GunPalette] bStickMenu: a held grip and the stick pick the gun's actions
        float       gunPaletteStickHoldSeconds = 0.6f;    // [GunPalette] fStickMenuHoldSeconds: that long held first; a shorter press reaches the game
        bool        gunPaletteStickLeavesThrow = true; // [GunPalette] bStickMenuLeavesThrow: not a grip that's Melee while the game's held Melee throws
        float       gunPaletteStickMetres = 0.12f;     // [GunPalette] fStickMenuMetres: its width and height
        float       gunPaletteStickMount[6]{ -0.12f, 0.03f, -0.02f, -30.0f, -20.0f, 0.0f };   // [GunPalette] sStickMenuMount: as sMount, its middle
        bool        gunPaletteStickOffHand = false;    // [GunPalette] sStickMenuHand=Off: the off hand's grip and stick, not the gun hand's
        bool        gunPaletteLaser = true;            // [GunPalette] bLaserSwitch: the stick menu's up switches a laser sight or torch with an off mod
        bool        gunPaletteLaserSight = true;       // [GunPalette] bLaserSwitchSight: and NGVR's own [Sight], per kind of gun
        bool        gunPaletteModLaserHidesOwn = true; // [GunPalette] bModLaserHidesOwn: no NGVR beam on a gun with a laser of its own
        std::string gunPaletteBeamNodes = "LaserSightBeam,LaserSightDot,LaserBeam,LaserDot,LaserSpot,=Beam";   // [GunPalette] sLaserBeamNodes
        bool        gunPaletteModLaserAlongGun = true;   // [GunPalette] bModLaserAlongGun: a gun's own beam the game turns to the eye kept on the gun's line
        bool        freshLayers = true;    // clear those layers every frame, so what closed doesn't stay in them
        bool        menuTurns = true;      // [UI] bMenuTurns: the menus' layer kept as each menu's turn ends, laid over each other
        float       hudScale = 0.6f;       // the overlay's width as a fraction of the eye's width
        float       hudOffsetX = 0, hudOffsetY = 0;   // shift, as fractions of the eye
        float       hudDepth = 2.0f;       // metres ahead where the eyes' lines of sight to the overlay meet; 0 = infinitely far
        bool        markersOnOverlay = true;   // the HUD's floating quest markers projected so the overlay shows each over its target
        bool        questMarkersEnabled = true;      // [QuestMarkers] markers in the world, per eye, at their targets
        bool        questMarkersHideGame = true;     // [QuestMarkers] and the HUD's flat floating ones left out
        std::string questMarkerTypes = "1,2,3,6";    // [QuestMarkers] the game's marker types drawn: 1 quest, 2 quest door, 3 your own, 6 locked
        float       questMarkerDegrees = 1.6f;       // [QuestMarkers] across, as the eye sees it
        float       questMarkerMaxMetres = 25.0f;    // [QuestMarkers] hung no further than this, however far the target
        float       questMarkerRaise = 0.0f;         // [QuestMarkers] units above the game's point
        float       questMarkerAlpha = 1.0f;         // [QuestMarkers] how solid
        bool        questMarkerEnemyDiamond = true;  // [QuestMarkers] bEnemyDiamond: types 4, 6 and 10 drawn as a diamond, not the chevron
        float       questMarkerEnemyColour[3]{};     // [QuestMarkers] sEnemyColour: their tint, 0 to 1
        bool        questMarkerEnemyColourSet = false;   // [QuestMarkers] sEnemyColour given; otherwise the HUD's colour, as the rest
        bool        questMarkerPlayer = false;       // [QuestMarkers] bPlayerMarker: the marker you set on the map, from the player, drawn as type 3
        float       questMarkerPlayerStroke = 0.06f; // [QuestMarkers] fPlayerMarkerStroke: its chevron's stroke, a share of its size (the rest 0.14)
        bool        questMarkerPlayerLabel = false;  // [QuestMarkers] bPlayerMarkerLabel: its name and distance under it (Menu.cpp)
        std::string questMarkerPlayerName = "Custom destination";   // [QuestMarkers] sPlayerMarkerName: the label's name
        bool        questMarkerPlayerDistance = true;   // [QuestMarkers] bPlayerMarkerDistance: the label's distance line
        bool        questMarkerUserShapes = false;   // [QuestMarkers] bUserShapes: the markers drawn as markers/*.svg (MarkerShapes.h)
        bool        questMarkerPlayerPlace = false;  // [QuestMarkers] bPlayerMarkerPlace: the label names the nearest map marker's place
        float       questMarkerPlayerPlaceMetres = 50.0f;    // [QuestMarkers] fPlayerMarkerPlaceMetres: that near, or sPlayerMarkerName
        bool        questMarkerPlayerPlaceOnly = true;   // [QuestMarkers] bPlayerMarkerPlaceOnly: no label unless the marker's on a named place
        float       questMarkerLabelDegrees = 1.0f;  // [QuestMarkers] fLabelDegrees: the label's name line, as the eye sees it
        bool        questMarkerQuestLabels = false;  // [QuestMarkers] bQuestLabels: the marker looked at names its target ("Codsworth")
        float       questMarkerQuestLabelDegrees = 10.0f;   // [QuestMarkers] fQuestLabelDegrees: looked at, within this of the view's middle
        std::string questMarkerQuestLabelTypes = "1";       // [QuestMarkers] sQuestLabelTypes: the marker types that name their target
        bool        questMarkerQuestLabelDistance = true;   // [QuestMarkers] bQuestLabelDistance: the distance under that name
        bool        flatOnPanel = true;    // flat frames and menus go on a panel, not stretched over each eye
        float       panelWidth = 2.4f;     // its width, in metres
        float       videoPanelWidth = 0.0f;   // [UI] fVideoPanelWidth: its width while a video plays (PlayBinkMenu); 0 fPanelWidth
        float       panelDepth = 1.5f;     // how far ahead it is, in metres
        float       panelLift = 0.0f;      // how far above eye level, in metres
        float       panelCurve = 0.0f;     // [UI] fPanelCurve: bent round an upright line, 1 round the head, 0 flat
        std::string panelAnchor = "room";  // room: stays where it was put when it opened. head: follows the head.
        bool        dialogueChoicesStay = true;  // [UI] bDialogueChoicesStay: a conversation's choices stay while you look away from the speaker
        bool        menuOnly = true;       // over the world, the panel shows the menu alone rather than a second picture of the world
        int         menuLayer = 18;        // the render target holding the finished UI with its alpha
        int         uiWidth = 2560;        // the width the game works at, so its menus and HUD have more pixels than its window. 0: the window's
        bool        uiMips = true;         // UI textures carry mipmaps, so a UI bigger than it appears doesn't sparkle
        float       uiMipBias = -0.5f;     // below 0 picks the sharper mipmap sooner

        // [Pipboy]
        std::string gameSettings = "bDialogueCameraEnable:Interface=0,bPlayDialogueRotations:Dialogue=0";   // the game's own, set at load
        bool        noScreenBlood = true;   // [Game] bNoScreenBlood: the game's screen blood splatter kept off
        bool        alwaysActive = true;   // [Game] bAlwaysActive: the game keeps running when its window isn't the active one
        bool        quickExit = false;     // [Game] bQuickExit: at the quit, the process ends once the headset's session is closed, before the game's teardown
        bool        fixQuitMusicCrash = true;   // [Game] bFixQuitMusicCrash: the game's own exit no longer crashes in TESObjectCELL::GetMusicType outdoors
        bool        fixEarlyPluginLookup = true;   // [Game] bFixEarlyPluginLookup: a plugin looked up before the game's data exists answers, not crashes
        bool        fixQuitVatsCrash = true;    // [Game] bFixQuitVatsCrash: the game's own exit no longer crashes in VATS::GetUpdateMult where NPCs sit
        bool        fastOccluderFill = true;    // [Game] bFastOccluderFill: the occlusion grid's boxes filled eight cells a step
        int         visQueryJobs = 0;           // [Game] iVisQueryJobs: the culling in this many jobs, the game's four on its threads, the rest on NGVR's; 0 = four
        int         submitThread = 0;           // [Game] iSubmitThread: the immediate context's calls: 0 straight to DXVK, 1 counted, 2 queued and replayed on the render thread, 3 queued for NGVR's thread
        bool        guardFirstPersonCull = true; // [Game] bGuardFirstPersonCull: the first person's root shown again as each frame starts, in first person, if the game last showed it
        bool        occluderFillCheck = false;  // [Debug] bOccluderFillCheck: the game's fill made too and compared, every call
        bool        fastEffectClears = true;    // [Game] bFastEffectClears: the effect shader's light arrays cleared with plain stores
        std::string dxvkCachedResources;        // [Game] sDxvkCachedResources: DXVK's d3d11.cachedDynamicResources letters, added to DXVK_CONFIG at load; empty = DXVK's own
        bool        fixDrawListHang = true;     // [Game] bFixDrawListHang: the ordered draw list checked before each sorted draw (OrderedListLogic.h)
        bool        fixQuitHang = true;         // [Game] bFixQuitHang: what NGVR holds of the game (Forever.h) isn't let go at the DLL's unload
        float       autoAimScreenPercent = 25.0f;   // [Game] fAutoAimScreenPercent: the auto-aim's window (the game's 7, FO4VR's 25); 0 = the game's own
        bool        positionalTracking = true;   // moving the head sideways moves the view
        bool        furnitureKeepPlace = true;   // [Camera] bKeepPlaceInFurniture: the view stays where you stood in any furniture but power armor (Camera.cpp)
        std::string hideInFurniture = "AnimObjects\\pipboyPlugAnimObject.nif";   // [Camera] sHideInFurniture: the game's objects hidden while the view's kept
        bool        seatMovesView = true;        // [Camera] bSeatMovesView: in a seat (sSeatKeywords) the view goes where the body's head does, not kept
        std::string seatKeywords = "FurnitureClassRelaxation,AnimFurnChairSitAnims";   // [Camera] sSeatKeywords: a furniture with any of these is a seat
        bool        seatTurnsView = true;        // [Camera] bSeatTurnsView: seated, the view faces the way the seat does
        bool        fadeIntoSitting = false;     // [Camera] bFadeIntoSitting: fade out, move into the seat (or out of it), fade in
        float       sitFadeSeconds = 0.3f;       // [Camera] fSitFadeSeconds: each fade of bFadeIntoSitting
        float       sitFadeMostSeconds = 6.0f;   // [Camera] fSitFadeMostSeconds: bFadeIntoSitting's black lifts after this whatever
        float       sitTransitionSpeed = 2.5f;   // [Camera] fSitTransitionSpeed: with bFadeIntoSitting, a seat's way this fast while it's in the black
        bool        sitSpeedAnimationOnly = true;   // [Camera] bSitSpeedAnimationOnly: fSitTransitionSpeed speeds the player's animation, not the clock
        float       seatGlideUnitsPerSecond = 70.0f;   // [Camera] fSeatGlideUnitsPerSecond: a jump of the game's in a seat eased out at this speed
        bool        headingFollowsHead = true;   // the player's heading turns with the head
        bool        unwrittenRootKeepsHeading = true;   // [Camera] an update where the game didn't turn the root keeps NGVR's heading
        bool        headingFromPlayer = true;           // [Camera] bHeadingFromPlayer: in first person, the player's heading, not the root's animated one
        float       headingFromPlayerMax = 10.0f;       // [Camera] fHeadingFromPlayerMaxDegrees: only while the root's that close to it
        std::string firstPersonStates;           // [Camera] sFirstPersonStates: camera states held over the player, the body hidden
        std::string followStates;                // [Camera] sFollowStates: camera states where the view goes as the body's head does, the body hidden
        float       powerArmorFadeSeconds = 0;    // [Camera] fPowerArmorFadeSeconds: the eyes fade to black over the way into and out of power armor
        float       deathGreySeconds = 0;         // [Camera] fDeathGreySeconds: the world goes grey over this long once the player's dead; 0 = never
        float       deathGreyAmount = 1.0f;       // [Camera] fDeathGreyAmount: how grey, 0 to 1
        float       deathGreyBrightness = 0.7f;   // [Camera] fDeathGreyBrightness: its brightness at the end
        float       powerArmorFadeHold = 0.15f;   // [Camera] fPowerArmorFadeHoldSeconds: the way out's fade starts this far into Activate's hold; 0 = at its camera
        float       powerArmorTransitionSpeed = 1;   // [Camera] fPowerArmorTransitionSpeed: the way into and out of power armor this many times as fast
        bool        recentreOnLoad = true;       // a game load recentres
        bool        recentreWhenWorn = true;     // bRecentreWhenWorn: a recentre asked for with the headset off waits until it's worn
        bool        noCameraShake = false;       // [Camera] bNoCameraShake: the game's camera shakes taken out of the view (Shake.cpp)
        bool        logCameraShake = false;      // [Camera] bLogShake (dev): each shake the game starts, logged
        float       recentreHoldSeconds = 0.6f;  // both stick clicks held this long recentres. 0 = never.
        float       stickClickWaitSeconds = 0.15f;   // a stick click alone waits this long before the game sees it, for the other to join
        std::string padRegions = "auto";     // [Input] sPadRegions: a pad's click by where the thumb is (PadLogic.h): auto (the Vive's wands), 1, 0
        float       padCentre = 0.5f;        // [Input] fPadCentre: the centre's radius, a fraction of the pad's (FO4VR's 0.5)
        std::string turnPad = "Centre:A,Edge:Push";          // [Input] sTurnPad: the turning stick's pad, region by region
        std::string movePad = "Centre:A,Edge:StickClick";    // [Input] sMovePad: the moving stick's
        bool        turnPadPressOnly = true;  // [Input] bTurnPadPressOnly: the turning pad moves its stick only while pressed
        bool        movePadPressOnly = false; // [Input] bMovePadPressOnly
        std::string moveRelativeTo = "head";     // the left stick's forward: head, left, right
        std::string pipboyLayout = "centred";  // projected: centred on the panel, or game: where the flat game has it
        float       pipboyTop = 0.02f;     // centred: its top, a fraction of the panel's height down
        float       pipboyHeight = 0.84f;  // centred: its height, a fraction of the panel's
        std::string pipboyPassive = "ButtonBarMenu,CursorMenu,FaderMenu,HUDMessagesMenu,VignetteMenu,PromptMenu";   // above it, these don't take it off the screen
        bool        pipboyHideFlyingTape = true;   // [Pipboy] bHideFlyingTape: a holotape the game animates into the deck hidden till it's there
        float       pipboyTapeShowCm = 3.0f;       // [Pipboy] fTapeShowCm: how near the deck it shows
        bool        pipboyTapeInHand = false;      // [Pipboy] bTapeInHand: a holotape in the world taken in the hand by its grip, played at the deck
        float       pipboyTapeReachCm = 15.0f;     // [Pipboy] fTapeReachCm: how near the palm a tape's middle is to be taken
        float       pipboyTapeInsertCm = 20.0f;    // [Pipboy] fTapeInsertCm: how near the deck the held tape's middle goes in
        bool        pipboyTapePlays = true;        // [Pipboy] bTapePlays (dev): the tape put in the deck set as the player's to play, as the game's Play
        bool        pipboyTapeLit = true;          // [Pipboy] bTapeLit (dev): the tape a grip would take lit and dotted as [Grab]'s are
        bool        pipboyTapeHoldsPipboy = true;  // [Pipboy] bTapeHoldsPipboy (dev): the Pip-Boy kept on the forearm through a tape's load
        float       pipboyTapeHoldSeconds = 4.0f;  // [Pipboy] fTapeHoldSeconds (dev): at most this long
        bool        pipboyTapeDeckOpens = false;   // [Pipboy] bTapeDeckOpens: the deck opens as the held tape nears it, the tape slides in, the lid shuts
        float       pipboyTapeDeckOpenCm = 25.0f;  // [Pipboy] fTapeDeckOpenCm (dev): how near the deck the held tape's middle opens it
        float       pipboyTapeDeckSeconds = 0.15f; // [Pipboy] fTapeDeckSeconds (dev): the lid's opening and shutting
        float       pipboyTapeSlideSeconds = 0.25f;// [Pipboy] fTapeSlideSeconds (dev): the tape's slide in
        bool        pipboyTapeDeckWhereSeen = true; // [Pipboy] bTapeDeckWhereSeen: the deck's on the left arm, which wears the model, whatever iHand and bHandSwaps say
        bool        pipboyTapeSnaps = true;        // [Pipboy] bTapeSnaps: with bTapeDeckOpens, the held tape goes from the hand into the deck's mouth
        float       pipboyTapeSnapSeconds = 0.1f;  // [Pipboy] fTapeSnapSeconds (dev): how long it takes
        float       pipboyTapeDeckHoldSeconds = 4.3f; // [Pipboy] fTapeDeckHoldSeconds (dev): held till the game's load is this far on
        bool        pipboyTapeDeckHeldOpen = false; // [Pipboy] bTapeDeckHeldOpen (dev): the deck held open always, to look at it
        float       pipboyTapeDeckScale = 1.0f;   // [Pipboy] fTapeDeckScale (dev): the deck drawn this many times its size while NGVR has it (tests)
        bool        pipboyTapeDeckHideLow = true; // [Pipboy] bTapeDeckHideLowPipboy (dev): the body's low Pip-Boy hidden while NGVR has the deck
        bool        pipboyTapeDeckLowEachBody = true; // [Pipboy] bTapeDeckLowPipboyEachBody (dev): looked for again on a new body
        bool        pipboyTapePull = false;        // [Pipboy] bTapePull: a tape the hand points at taken too, along [Grab]'s pull line
        bool        pipboyTapeLog = false;         // [Pipboy] bTapeLog: each second, the nearest tape from the eyes and the palm
        std::string pipboyMode = "projected";  // projected: its screen on the panel. wrist: on the arm. none: as any menu.
        int         pipboyTarget = 52;     // the render target holding its screen
        int         pipboyHand = 0;        // the arm it's on: 0 left, 1 right
        float       pipboyScreenScale = 2.0f;   // the game draws its screen this many times its prefs' size, 876x700
        bool        pipboyLightFollowsHead = false;   // [Pipboy] bLightFollowsHead: the Pip-Boy light and the armor's headlamp turned to the head's gaze
        bool        pipboyScreenEffects = false; // the game's screen effect: scanlines, flicker and the rest. 0 = bPipboyDisableFX
        bool        pipboyTintScreen = true;     // with the effect off, the panel colours the grey screen with the game's Pip-Boy colour
        bool        pipboyFullBackdrop = false;  // the panel's dark backdrop behind all of it, as for other menus; off = the screen's own black only
        bool        pipboyFrame = true;          // projected: FO4VR's rounded, bowed frame in the Pip-Boy colour, the world dim through the screen
        float       pipboyFrameBulge = 0.05f;    // how far each side bows out at its middle, in the screen's half-height
        float       pipboyFrameCorner = 0.12f;   // the corners' radius, the same
        float       pipboyFrameBorder = 0.012f;  // the outline's width, the same
        float       pipboyScreenBackdrop = 0.8f; // how dark the screen's black is over the world: 1 = opaque
        float       pipboyArmorCrop[4]{ 0, 0, 1, 1 };   // [Pipboy] sPowerArmorCrop: the part of the screen's texture shown in power armor, u0 v0 u1 v1
        float       pipboyWidth = 0.2f;    // on the wrist, in metres
        float       pipboyOffset[3]{ 0, 0.03f, 0.12f };  // from the controller along its x, y, z, in metres
        float       pipboyTurn[3]{ -30, 0, 0 };   // degrees about the controller's x, y, z
        float       pipboyWristGrow = 1.0f;           // [Pipboy] fWristGrow: the wrist's screen this much bigger brought into view; 1 none
        float       pipboyWristGrowNear = 12.0f;      // [Pipboy] fWristGrowNearDegrees: all grown within this of the view and facing it
        float       pipboyWristGrowFar = 35.0f;       // [Pipboy] fWristGrowFarDegrees: not grown past this
        float       pipboyWristGrowToEye = 0.0f;      // [Pipboy] fWristGrowToEye: the share of the way to the eyes it comes, all grown
        float       pipboyWristGrowSeconds = 0.2f;    // [Pipboy] fWristGrowSeconds: how long it takes to grow or shrink

        // [Laser] pointing at the panel
        bool        laserEnabled = true;
        int         laserHand = 1;         // 0 left, 1 right
        bool        laserMouseMode = true; // the game's menus take the mouse only with no gamepad connected, so the pad disconnects while the laser works a panel
        float       laserPitch = 0.0f;     // degrees the beam tilts up from the controller's pointing axis
        float       laserSmoothing = 0.4f; // 0..0.95: how much of the old cursor position stays each frame
        float       laserSnapPixels = 40;  // a jump bigger than this isn't smoothed
        float       laserClickSlop = 12;   // the cursor holds still through a click unless the laser moves further than this, in pixels
        bool        laserPadMenus = true;      // [Laser] bPadAndLaser: menus keep the pad, and the laser points into each menu's movie itself
        float       laserHoverSlop = 8;        // [Laser] fHoverSlopPixels: the menu hears the laser only once it moves further than this; 0 = always
        float       laserHoverSettle = 0.25f;  // [Laser] fHoverSettleSeconds: how long within half that before it counts as still again
        bool        laserFocusToList = true;   // [Laser] bFocusToList: a click that strands the keyboard's focus gives it to the list on show
        std::string laserMouseMenus = "LevelUpMenu";   // [Laser] sMouseMenus: menus that get the mouse mode under bPadAndLaser
        std::string laserHintClickMenus = "BookMenu";   // [Laser] sHintClickMenus: there a click on a button hint presses that hint's button
        std::string laserStickPlayMenus;       // [Laser] sStickPlayMenus: menus where bHandStickSteps doesn't apply, the sticks keep their play roles
        bool        laserStickSteps = false;   // [Laser] bHandStickSteps: in a menu the laser works, its hand's stick steps it, the other's is the right stick
        float       laserPerkChartStickSpeed = 900.0f;   // [Laser] fPerkChartStickSpeed: in the perk chart's mouse mode, the moving stick moves its grid, pixels a second
        bool        laserConsolePick = false;  // [Laser] bConsolePick: with the console up, a pull off its panel picks what the laser points at
        bool        laserPipboyHeld = false;   // [Laser] bPipboyHeld: the Pip-Boy's screen hears the laser as the window's cursor has it, smoothed and held for a click
        bool        laserPipboyHideCursor = false;   // [Laser] bPipboyHideCursor: the game's cursor (CursorMenu) hidden while the Pip-Boy is up in the mouse mode
        bool        laserPipboyArmorLaserOnly = false;   // [Laser] bPipboyArmorLaserOnly: in power armor the Pip-Boy's screen hears only the laser, not the game's cursor and click
        float       laserConsolePickUnits = 7000;   // [Laser] fConsolePickUnits: how far that pick reaches
        bool        laserLog = false;          // [Laser] bLog: what the laser tells which menu, and when the gate holds it
        float       laserBeamWidth = 0.004f;  // metres
        float       laserDotSize = 0.02f;  // metres
        int         laserTapMs = 60;       // how long the left stick holds an arrow key down
        float       laserMissLength = 3.0f;  // how long the beam is when it misses the panel, in metres
        float       laserColor[4]{ 0.2f, 1.0f, 0.4f, 0.8f };
        bool        terminalLaserOnMonitor = false;   // [Terminal] bLaserOnMonitor: a terminal used on its own monitor, the laser on its glass, no panel
        bool        terminalProjectedBlank = true;   // [Terminal] bProjectedBlank: with bProjected, the model's own dark glass in the hidden one's place
        bool        terminalProjected = false;   // [Terminal] bProjected: the terminal's screen on the panel as the projected Pip-Boy's, the monitor's hidden
        bool        terminalSkipHacking = false; // [Terminal] bSkipHacking: a terminal the player can hack opens hacked, with the game's XP
        bool        lockpickSkip = false;        // [Lockpick] bSkip: a lock the player can pick opens at once, with the game's XP and crime
        bool        lockpickVR = true;           // [Lockpick] bVR: the hands work the lock, as FO4VR's (Lockpick.h)
        bool        lockpickPickInGunHand = false;   // [Lockpick] bPickInGunHand: the pick on the gun hand's stick, the lock on the other's
        bool        lockpickGripLeaves = true;   // [Lockpick] bGripLeaves: with bVR, a grip squeezed and let go leaves the lock
        float       lockpickHapticStrength = 1;  // [Lockpick] fHapticStrength: with bVR, the game's rumble in the hands, times this; 0 none
        float       lockpickTurnDeadzone = 0.1f; // [Lockpick] fTurnDeadzone: with bVR, the lock's trigger or stick turns it past this
        bool        lockpickTutorialText = true; // [Lockpick] bTutorialText: with bVR, the lock's tutorial box says how the hands work it
        bool        lockpickWrists = false;      // [Lockpick] bWrists: with bVR, the pick hand's roll points the pick, the lock hand's turns the lock
        float       lockpickWristSeconds = 0.2f; // [Lockpick] fWristSmoothSeconds: the wrists' easing
        float       lockpickPickGain = 1.0f;     // [Lockpick] fPickPerDegree: the pick's degrees for each of the pick hand's roll
        float       lockpickLockFullDegrees = 45.0f;   // [Lockpick] fLockFullDegrees: the lock hand's roll that turns the lock fully, clockwise
        float       lockpickWristAxisPitch = -40.0f;   // [Lockpick] fWristAxisPitch: the roll's axis, degrees up from the controller's forward
        bool        lockpickWristsWaitAfterBreak = true;   // [Lockpick] bWristsWaitAfterBreak: after a pin breaks, the turn's let go before it turns again
        bool        lockpickWristTurnsLock = false;        // [Lockpick] bWristTurnsLock: with bWrists, the lock hand's roll turns the lock too
        bool        lockpickWorld = false;       // [Lockpick] bWorld: the game's lock and pick in the world ahead, as FO4VR's, not on the panel
        float       lockpickWorldAhead = 55, lockpickWorldDown = 2, lockpickWorldScale = 0.7f;   // [Lockpick] fWorldAhead, fWorldDown (units), fWorldScale
        float       lockpickWorldLockDepth = -10;   // [Lockpick] fWorldLockDepth: the lock's root along +y in the menu's scene (FO4VR's fLockPositionY)
        float       lockpickWorldTurn[3]{ 0, 0, 0 };   // [Lockpick] sWorldTurn: pitch, yaw, roll degrees
        float       lockpickWorldClearance = 12, lockpickWorldNearest = 20;   // [Lockpick] fWorldClearance (-1 none), fWorldNearest (units)
        bool        bookWorld = false;           // [Book] bWorld: the book menu's model in the world ahead, the world drawn behind it, as FO4VR's
        float       bookWorldAhead = 41.8f, bookWorldDown = 7, bookWorldScale = 1.4f;   // [Book] fWorldAhead, fWorldDown (units), fWorldScale
        float       bookWorldTurn[3]{ 0, 0, 0 };   // [Book] sWorldTurn: pitch, yaw, roll degrees
        bool        bookNoteOnPanel = true;      // [Book] bNoteOnPanel (dev): with bWorld, a note is left to the game (its text is drawn only on its own)
        bool        bookNoteText = false;        // [Book] bNoteText: with bWorld, a note in the world too, its text laid on its page in each eye
        bool        bookNoteOnUi = false;        // [Book] bNoteOnUi: with bWorld, a note on the panel, its page unlit with its text, the HUD hidden
        bool        lockpickLog = false;         // [Lockpick] bLog (dev): the pick's and the lock's angles as they change
        bool        terminalKeepPlace = false;        // [Terminal] bKeepPlace: the view stays where you stood while a terminal is used, the player put back after
        float       terminalKeepPlaceMostUnits = 300; // [Terminal] fKeepPlaceMostUnits: not put back from further than this
        bool        terminalKeepBeforeWalk = true;    // [Terminal] bKeepBeforeWalk: with bKeepPlace, the view kept from the start of the game's walk to a terminal
        float       terminalWalkMostSeconds = 3.0f;   // [Terminal] fWalkMostSeconds: a walk longer than this isn't a way in: let go
        float       terminalWalkEndSeconds = 1.0f;    // [Terminal] fWalkEndSeconds: let go this long after a walk that ends in no furniture
        bool        terminalTintScreen = false;       // [Terminal] bTintScreen: the monitor's screen in the Pip-Boy colour while it's used there
        float       terminalScreenBrightness = 1;     // [Terminal] fScreenBrightness: that screen's brightness
        // [Laser] bHideWeaponInMenus, bHideWeaponInQuick, bHideWeaponInSettings: the weapon out of the hand while that laser shows
        bool        laserHideWeaponMenus = false, laserHideWeaponQuick = false, laserHideWeaponSettings = false;
        // Keys the other controls send while the laser works a panel, in the order of Laser's kKeyControls.
        std::string laserKeys[6]{ "E", "Tab", "R", "T", "None", "Esc" };   // right A, right B, left A, left B, right menu, left menu
        bool        laserGripReplaces = true;   // the left grip puts the panel where you're looking
        float       menuBackdrop = 0.35f;  // how dark the panel is behind a menu over the world, 0..1
        bool        menuFrame = false;     // [UI] bMenuFrame: that backdrop rounded and outlined in the HUD's colour
        float       menuFrameCorner = 0.1f, menuFrameBorder = 0.01f, menuFrameGap = 0.01f;   // in the panel's half-height
        bool        powerArmorColour = false;   // [UI] bPowerArmorColour: in power armor, the frames and quest markers in its colour

        // [Prompts] the button hints in the game's menus and HUD
        bool        promptsEnabled = true;  // each hint shows the glyph of the VR control that presses it
        bool        logPrompts = false;     // each glyph given, into the log
        std::string promptsController = "auto";   // [Prompts] sController: Touch, Index, Vive, WindowsMR, Frame, or auto: as the headset's runtime names them
        std::string promptsMarks;                 // [Prompts] sMarks: "Control=what, ..." over the controllers' own (PromptsLogic.h ApplyMarks)
        bool        promptsWorkshopExit = true;   // [Prompts] bWorkshopExit: the workshop's EXIT (View) shows the off hand's upper button, held to leave
        bool        promptsFavouriteStickClick = true;   // [Prompts] bFavouriteStickClick: the Pip-Boy's RB (Favorite) hint is the quick menu's stick click
        bool        promptsTrueHints = true;   // [Prompts] bTrueHints: each hint the control that does it here, or hidden
        bool        promptsNvvrGlyphs = false;   // [Prompts] bNvvrGlyphs: the hints' glyphs as NVVR's images (HintImages.cpp)
        bool        promptsFixAfterAdvance = true;   // [Prompts] bFixAfterAdvance: the hints written again as each menu has advanced, and its picture taken again
        float       promptsNvvrGlyphSize = 1.2f;   // [Prompts] fNvvrGlyphSize: those images' height, times the hint's text size
        float       promptsFallUiGlyphSize = 0.9f; // [Prompts] fFallUiGlyphSize: in FallUI's key fields, times the key's text size, and no taller than the field
        float       promptsNewMenuSeconds = 3;      // [Prompts] fNewMenuSeconds: a menu's first seconds, walked for hints every fNewMenuWalkEvery
        float       promptsNewMenuWalkEvery = 0.25f; // [Prompts] fNewMenuWalkEvery
        bool        promptsHoverBox = true;          // [Prompts] bHoverBox: a box round the hint the pointer is over
        float       promptsHoverBoxWidth = 2.0f;     // [Prompts] fHoverBoxWidth: its line, stage pixels
        std::string promptsWatchBars = "ContainerMenu.FilterHolder_mc.Menu_mc.PlayerInventory_mc.BetterButtonBar";   // [Prompts] sWatchBars

        // [Subtitles] the game's subtitles in VR (Subtitles.cpp)
        int         subtitlesDialogue = -1;   // [Subtitles] iDialogue: the game's Dialogue Subtitles set at load, -1 as the game has it
        int         subtitlesGeneral = -1;    // [Subtitles] iGeneral: the game's General Subtitles set at load, -1 as the game has it
        bool        promptsTutorialGlyphs = true;   // [Prompts] bTutorialGlyphs: the HUD tutorial's glyphs, and the level-up notice's, as the controls press them
        bool        promptsFallUiHideBox = true;    // [Prompts] bFallUiHideBox: a hidden FallUI button's brackets and background hidden with it
        bool        promptsFallUiKeys = true;       // [Prompts] bFallUiKeys: FallUI's BetterButton keys fixed as the hints are
        bool        subtitlesLog = false;     // [Subtitles] bLog: a conversation's state and the HUD's line, as each changes
        bool        subtitlesOwn = false;     // [Subtitles] bOwn: NGVR draws the HUD's line itself, on a panel low in front of you, and keeps it off the HUD
        float       subtitlesMount[6]{ 0.0f, -0.34f, -0.46f, -37.0f, 0.0f, 0.0f };   // [Subtitles] sMount: x,y,z metres, pitch,yaw,roll, in the lagging frame at the eyes
        float       subtitlesWidth = 0.55f;   // [Subtitles] fWidth: metres across, at the picture's full width
        bool        subtitlesSpeaker = true;  // [Subtitles] bSpeaker: the speaker's name over the line
        bool        subtitlesSkipPrompt = true;   // [Subtitles] bSkipPrompt: SKIP and the control's glyph under a line it skips
        std::string subtitlesSkipLabel = "$SKIP";   // [Subtitles] sSkipLabel: its word; a $ name from the game's translations
        float       subtitlesBackdrop = 0.45f;   // [Subtitles] fBackdrop: how dark the panel is behind the words, 0..1
        float       subtitlesLagMin = 2.5f, subtitlesLagMax = 45.0f, subtitlesLagAccel = 20.0f, subtitlesLagSpeed = 45.0f;   // [Subtitles] fLag*: FO4VR's
        bool        pipboyYIsPadY = true;   // [Input] bPipboyYIsPadY: in the Pip-Boy the Quest's Y (the left hand's upper button) is the pad's Y
        bool        sitYIsPadY = true;      // [Input] bSitYIsPadY: while you sit (SitWaitMenu) sPadYControl is the pad's Y, the game's Wait
        int         padYSlot = 7;           // [Input] sPadYControl: the control that's the pad's Y with those two, Settings::map's order (7 LeftB), -1 none
        bool        heldIntoMenuLetGo = true;   // [Input] bHeldIntoMenuLetGo: a press held from play into a menu is let go there till released
        std::string worldMenus = "HUDMenu,PowerArmorHUDMenu,CursorMenu,FaderMenu,ButtonBarMenu,ScopeMenu,VignetteMenu,MultiActivateMenu,WorkshopMenu,PromptMenu,GenericMenu,SitWaitMenu,VertibirdMenu";
        std::vector<int> windowSizeDepthTargets{};  // depth targets kept at the window's size
        std::vector<int> windowSizeTargets{ 16, 17, 18, 63 };  // render targets kept at the window's size (the UI's); not 15, the highlight's mask
        // [Menu] NGVR's own menu in the headset, its settings while the game runs
        bool        menuEnabled = false;   // the hold that starts adjusting a grip ([Hands] fAdjustHoldSeconds) opens it instead
        float       menuWidth = 0.9f;      // metres
        float       menuDepth = 0.9f;      // metres ahead of the head as it opens
        float       menuLift = -0.2f;      // metres above eye level
        int         menuPixelsWide = 1100, menuPixelsHigh = 900;   // its picture; read at the start
        float       menuFontSize = 34.0f;  // in the picture's pixels; read at the start
        std::string menuFonts = "segoeui.ttf,tahoma.ttf,arial.ttf";   // tried in turn from the Windows fonts folder; read at the start
        float       menuScrollSpeed = 3.0f;   // mouse-wheel notches (five lines each) a second the right stick scrolls, all the way over
        bool        mcmEnabled = false;            // [Menu] bMcm: an MCM tab with the mods' MCM menus (Mcm.cpp)
        bool        menuPauseEntry = false;        // [Menu] bPauseMenuEntry: an entry in the game's pause menu that opens this menu (PauseEntry.cpp)
        std::string menuPauseEntryText = "NGVR SETTINGS";   // [Menu] sPauseMenuEntry: its text
        std::string mcmFolder = "Data\\MCM";     // [Menu] sMcmFolder: where MCM's Config and Settings folders are, from the game's folder
        std::string mcmLanguage = "en";           // [Menu] sMcmLanguage: the translation files' language
        // [Quick] the quick menu: a wheel ahead of the hand for what you carry (Quick.cpp)
        bool        quickEnabled = false;
        int         quickOpenHand = 1;     // sOpen: whose lone stick click opens and closes it, 1 right, 0 left, -1 none
        float       quickOpenHold = 0.0f;  // fOpenHoldSeconds: how long that click is held before it does
        std::string quickSections = "Weapons,Grenades,Aid,Food,Armor,Ammo,Workshop";
        std::string quickWorkshopSections = "Workshop,Nudge";   // the sections when it opens in workshop mode
        std::string quickAmmoSwitchers = "Items";   // ammo switchers tried in turn for the gun in hand; Items does nothing with no sAmmoItems
        bool        quickAmmoNoneCarried = false;   // [Quick] bAmmoNoneCarried: a patch's kinds of ammo you carry none of shown too
        std::string quickAmmoItems;   // the Items switcher's aid items; NGVR-LoadsOfAmmo.dll gives Loads of Ammo's
        bool        quickLeftAtLaser = true;   // [Quick] bLeftHandedAtLaser: left-handed, it opens ahead of the laser's hand, whichever stick opened it
        int         quickAheadOf = -1;         // the hand it opens ahead of whatever opened it; -1 the one that did (Config.cpp's Placed)
        float       quickDepth = 0.35f;    // metres ahead of that hand, along the head's heading
        float       quickLift = 0.05f;     // metres above that hand
        float       quickWidth = 0.5f;     // metres
        bool        quickCloseOnSelect = false;
        bool        quickFavouriteWheel = false;   // [Quick] bFavouriteWheel: the Pip-Boy's favouriting on the wheel, not its cross
        bool        quickHudStyle = false;         // [Quick] bHudStyle: the game's look, in the HUD's colour on black
        float       quickHudBackground = 0.65f;    // [Quick] fHudStyleBackground: that black's opacity
        bool        quickHudOneGlass = true;       // [Quick] bHudStyleOneGlass: one sheet of that black under the whole wheel or palette, gaps and all
        bool        quickWholeParts = true;        // [Quick] bWholeParts (dev): each of the wheel's parts filled as one shape, with no seams inside
        bool        quickHudGlassPerRing = true;   // [Quick] bHudStyleGlassPerRing: with it, the wheel's sheet one per ring, the gaps between the rings clear
        float       quickSegmentGap = 0.02f;       // [Quick] fSegmentGap: the gap between a ring's parts, a share of the wheel's width; 0 = the old narrow wedge
        std::string quickFont;            // [Quick] sFont: one of the game's UI fonts for the wheel; empty: the menu's. Read at the start
        bool        quickLog = false;
        // [Input]
        bool        inputEnabled = true;   // the motion controllers reach the game as a gamepad
        float       stickDeadzone = 0.15f;
        int         snapTurnDegrees = 45;  // a right-stick flick turns this much (0, with bSmoothTurn off, gives the stick to the game)
        bool        blockAim = true;       // [Input] the game's aim (SecondaryAttack) is kept from it while a gun is drawn
        bool        smoothTurn = false;    // [Input] the right stick turns the player steadily instead of in snaps
        float       smoothTurnSpeed = 120.0f;   // [Input] degrees a second with the stick all the way over
        float       snapTurnThreshold = 0.6f;
        std::string map[12];               // VR control -> gamepad button, see Input.cpp's table; filled by Config.cpp
        // [Input] bMenuLayout: in the game's menus each control is its own pad button (sMenuRightTrigger to sMenuLeftMenu, by the
        // control's place, not the setting it carries left-handed), where a menu's context has that button (RouteLogic.h).
        bool        menuLayout = false;
        bool        splashAnyButton = true;   // [Input] bSplashAnyButton: any press ends the main menu's "Press any button" (Panel.cpp SplashKey)
        bool        keyboard = false;   // [Input] bKeyboard: SteamVR's keyboard for text the game asks for (Keyboard.cpp)
        float       keyboardGripsClose = 1.5f;   // [Input] fKeyboardGripsClose: both grips held this long (s) close it; 0 = never
        float       keyboardDistance = 0.6f;     // [Input] fKeyboardDistance: SteamVR's keyboard this far ahead of the head (m); 0 = SteamVR's place
        float       keyboardDrop = 0.35f;        // [Input] fKeyboardDrop: and this far below it (m)
        bool        keyboardOwn = false;         // [Input] bOwnKeyboard: NGVR's own keyboard instead of SteamVR's (KeyboardLogic.h Layout)
        float       keyboardOwnWidth = 0.75f;    // [Input] fOwnKeyboardWidth: its width (m)
        std::string menuMap[12]{ "rt", "lt", "rb", "lb", "a", "b", "x", "y", "rs", "ls", "back", "start" };
        std::string gripTriggerMenus = "RobotModMenu";   // [Input] sGripTriggerMenus: menus whose grips are the pad's LT and RT
        std::string triggerPadMenus = "PlayBinkMenu:Y,CreditsMenu:B";   // [Input] sTriggerPadMenus: Menu:Button, both triggers that button there
        // [Hands] bLeftHanded and what goes with it (SideLogic.h). Each control's switch, in map's order: with the gun in the left hand,
        // that control is on the other hand. The triggers, the grips, A and X do by default; B and Y, stick clicks and menu buttons don't.
        bool        leftHanded = false;
        bool        controlSwaps[12]{ true, true, true, true, true, false, true, false, false, false, false, false };
        std::string stickRole[2]{ "move", "turn" };   // [Input] sLeftStick, sRightStick: move, turn or none
        bool        sticksSwap = false;    // [Input] bSticksSwap: left-handed, the two sticks' jobs change places
        bool        flickScrollsLoot = false;   // [Input] bFlickScrollsLoot: with the loot list up, a flick steps it (the d-pad) instead
        bool        flickSkipsLine = false;     // [Input] bFlickSkipsLine: in a conversation a flick down skips the line, and A presses nothing
        float       conversationGrace = 0.5f;   // [Input] fConversationGraceSeconds: and for this long after it ends
        std::string turnStickUp = "y", turnStickDown = "rs";   // [Input] the buttons a flick of the turning stick presses in play
        float       flickThreshold = 0.7f; // [Input] how far up or down a flick is
        bool        sendActions = false;   // [Input] in play, send the game its actions as input events instead of pad buttons
        bool        flightActions = true;   // [Input] bFlightActions: with bSendActions, so too while a vertibird flies you, but the flight's own buttons (A lands)
        std::string promptControl;          // [Input] sPromptControl: with bPromptOnPad, the control that answers the game's prompt ("" = the one set to its action)
        bool        promptLamp = true;      // [Input] bPromptLamp: with sPromptControl, the Pip-Boy button's hold still lights the lamp while the prompt waits for it
        bool        promptOnPad = true;    // [Input] with a prompt up, its action goes as the pad's button, which the prompt hears
        bool        promptByEvent = true;  // [Input] bPromptByEvent: the prompt's answer goes to the prompt as an event, not the pad's button
        float       vatsNearHead = 0;   // [Input] fVatsNearHeadMetres: a control mapped to VATS works only for a press begun with its hand this near the head; 0 anywhere
        bool        powerArmorExitOffHand = false;   // [Input] bPowerArmorExitOffHand: in power armor the off hand's lower button is Activate
        float       powerArmorOnHandTap = 0;   // [Input] fPowerArmorOnHandTapSeconds: in power armor the on hand's Activate is cut off after this, so only the off hand's hold exits
        bool        jetpackOnHold = false;   // [Input] bJetpackOnHold: a held Jump is let go and pressed again once off the ground, the jetpack's start
        bool        stepEachReceiver = false;   // [Input] bStepEachReceiver: each receiver of the actions steps each control at its own turn
        bool        pickEitherHand = false;   // [Activate] bEitherHand: either hand's line picks, the one meeting something to activate; its lower button activates it
        bool        pickBothPrompts = false;  // [Activate] bBothPrompts: with bEitherHand, the other hand's line's own find gets a prompt of NGVR's on that hand
        bool        pickBothOwnRay = false;   // [Activate] bBothPromptsOwnRay: that hand's find by NGVR's own ray, not the game's pick
        int         pickBothRayLayer = 0;     // [Activate] iBothPromptsRayLayer: the collision layer that ray goes as
        std::vector<float> pickBothRings{ 0.5f, 1.0f };   // [Activate] sBothPromptsRings: with it, rings of rays round the line at these degrees when the centre misses
        float       pickBothMount[6]{ 0.0f, 0.104f, 0.003f, -70.0f, 0.0f, 0.0f };   // [Activate] sBothMount: as for the right hand, mirrored on the left
        float       pickBothWidth = 0.38f;    // [Activate] fBothWidth: metres across, at the picture's full width
        bool        pickCardBenches = true;   // [Activate] bCardBenches: a workbench's prompt as that card, on the hand, in place of the loot list at the bench
        bool        pickCardPrompt = false;   // [Activate] bCardPrompt: the game's prompt as a card like bBothPrompts', in place of the HUD's rollover
        bool        pickCardWarnColour = true;   // [Activate] bCardWarnColour: that card in the HUD's colour for its name, red where the HUD's is
        float       pickCardWait = 0.1f;      // [Activate] fCardWaitSeconds: the HUD's rollover pieces wait this long as they come up, for a card to take their place
        bool        pickBothSameCard = true;  // [Activate] bBothPromptsSameCard: both hands on the one thing with an X line: the other hand shows the game's card, its X the game's
        bool        pickBothNotInWorkshop = true;   // [Activate] bBothPromptsNotInWorkshop: no card on the other hand in workshop mode, where its button isn't Activate
        float       pickSmoothSeconds = 0;   // [Activate] fSmoothSeconds: the pick's line eased toward the hand's over this, so a hand's shake at an edge doesn't flip it
        bool        pickHandSwaps = true, pipboyHandSwaps = true, laserHandSwaps = true, reloadEjectSwaps = true, reloadLearnGunSwaps = true, handHudSwaps = true;
        // Worked out from those as the settings are read: where each thing is now, 0 left and 1 right.
        int         controlHand[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };
        int         stickRoleAt[2]{ 1, 2 };   // input::StickRole of the left and right sticks
        int         gunHand = 1;
        int         laserHandAt = 1, pipboyHandAt = 0;
        bool        pipboyMirrored = false, handHudMirrored = false;   // put on the other wrist than its offsets were given for
        std::string pickHandAt = "right", reloadEjectAt = "RightA", reloadLearnGunAt = "RightB", moveRelativeToAt = "head";
        // [Window]
        std::string mirror = "right";      // what the game window shows while stereo renders: left, right, or game (its own picture)
        // [Game]
        bool        untieSpeedFromFPS = true;  // remove the engine's 8 ms minimum frame delta (the game runs fast above 125 fps otherwise)
        bool        physicsStepPerFrame = true; // Havok steps once per frame by the frame's length instead of 60 Hz substeps
        bool        physicsStepGameInVats = true;   // [Game] bPhysicsStepGameInVats: the game's 60 Hz substeps while VATS is up
        bool        physicsStepFractional = false;     // Havok's step from the frame's real length, not the game's whole milliseconds
        float       physicsStepFractionalWithin = 0.002f;   // s: the real length is used while it's this near the game's
        // [Debug]
        int         logHistory = 0;        // [Debug] iLogHistory: earlier logs kept, NGVR.1.log the last (read at the start only)
        int         dumpFrame = 0;         // write NGVR-dumps/*.bmp at this world render (counted in play, not at menus; 0 = never)
        int         dumpPresented = 0;     // or at this presented frame (menus and loading screens included; 0 = never)
        float       dumpAfterSeconds = 0;   // the same dump, this many seconds after a game loaded
        bool        dumpTargets = false;   // also dump every large render target after Imagespace at that frame
        bool        dumpDepth = false;     // also each eye's colour before the HUD, its depth and its camera, for tools/warpeye.py
        bool        markBackBuffer = false; // clear the back buffer to magenta after each Present (for the dumps)
        bool        fakeHeadset = false;   // no runtime: a fixed pose, for unattended runs
        float       fakeYawDegrees = 20;   // the fake headset's pose: yaw left positive, pitch up positive
        float       fakePitchDegrees = 0;
        float       fakePredictErrorDegrees = 0;   // [Debug] fFakePredictErrorDegrees: the fake's predicted head turned left of its waited one
        float       fakePaceHz = 0;       // [Debug] fFakePaceHz: the fake headset's wait paced as the real one's (after the GPU's done, a period apart); 0 = off
        float       fakePaceAfterGpuMs = 0.5f; // [Debug] fFakePaceAfterGpuMs: how long after the GPU's done the wait returns
        bool        fakePaceSleep = false;     // [Debug] bFakePaceSleep: that wait slept, not spun
        bool        skipCameraUpdatePass = false;  // don't run the camera root's update pass after turning it (a test setting)
        float       fakeLeftStickX = 0, fakeLeftStickY = 0, fakeRightStickX = 0, fakeRightStickY = 0;  // the fake headset's sticks
        int         fakeLeftButtons = 0, fakeRightButtons = 0;  // VrButton bits held on the fake controllers
        bool        fakeInputFromStart = false;  // sFakeInput's clock starts at the first frame rather than at a load
        std::string fakePlayerMarker;      // [Debug] sFakePlayerMarker: "x,y", a map marker taken to be set there (QuestMarkers.cpp)
        std::string fakeInput;             // timed changes: "6:L32 6.3:L0 8:LY1" (seconds after the game loaded, then L/R buttons or LX/LY/RX/RY sticks)
        bool        logCamera = false;     // log the camera node tree and matrices on a few frames
        bool        logCameraAtKeep = false;   // [Debug] bLogCameraAtKeep: the left eye's camera watched while a terminal or bench keeps the view, and a second after
        bool        logFirstPersonCull = true; // [Debug] bLogFirstPersonCull: who hides the first person's root and shows it again, logged (FirstPersonCull.cpp)
        bool        logConsole = false;    // log what the game's console prints, for tests that run console commands
        bool        logAim = false;        // [Debug] bLogAim: each shot of the player's, where it was aimed, and each hit, where it landed against that
        bool        plantDrawListFault = false;   // [Debug] bPlantDrawListFault: once, the forward stage's ordered list given the freeze's count of 0
        bool        plantDrawListFaultInLoop = false;   // [Debug] bPlantDrawListFaultInLoop: the same, inside the sorted draw's loop, after a pass is taken
        std::string fakeKeyboard;           // [Debug] sFakeKeyboard: the fake headset's keyboard answers so (KeyboardLogic.h ParseFake)
        bool        logTextInput = false;   // [Debug] bLogTextInput: each time the game asks for on-screen text input (BSPCVirtualKeyboardDevice)
        bool        logListener = false;   // [Debug] where the game puts the sound listener, against the player and the camera, about once a second
        bool        logExplosions = false; // [Debug] each explosion's place, its distance from the listener, its sounds and whether they play
        int         soundTest = 0;         // [Debug] with bLogListener: 1 drops the game's output low-pass calls on its XAudio2 voices, 2 mutes those fed PCM (play-test 26)
        bool        logInputEvents = false;   // log the game's own input events as its receivers get them, and who calls them
        bool        skipActionEvents = false; // [Input] bSendActions makes its events but doesn't hand them to the game: the control for a test
        float       dryPressesAfter = 0;      // [Debug] fDryPressesAfterSeconds: from then on what each control would send is logged, and the game gets none of it
        std::string startupCommands;       // console commands, ';' separated, run once the main menu has been up
        int         startupDelayFrames = 120;
        float       quitAfterSeconds = 0;  // quit this long after the startup commands ran (0 = never)
        std::string loadedCommands;        // console commands run this long after a game has loaded (new or saved)
        float       loadedDelaySeconds = 3;
        bool        dumpLights = false;           // [Debug] bDumpLights: the light nodes in the player's models and the camera's at flipbook frames
        bool        dumpFirstPersonTree = false;  // log the first-person skeleton at the first flipbook frame
        std::string logNodes;                     // first-person nodes whose local transforms are logged each frame one moves
        bool        logImagespace = false;   // [Debug] bLogImagespace: the image-space state at each eye's pass, every 600 world renders and as it changes
        bool        logActivate = false;   // the prompt's text and what you carry into the log as they change
        bool        logPickFlips = false;  // [Debug] bLogPickFlips: each change in what the game's pick meets on a hand's line, with the line
        bool        dumpBody = false;      // the player's third- and first-person models into the log at the flipbook's frames
        bool        logGrip = false;       // the game's own hold for the left hand, as [Hands] bTwoHandAnimationGrip reads it, every 120 frames
        bool        logHandDamping = false; // [Hands] bHandDamping: the right controller as read and steadied, and the hand drawn, after it jumps
        bool        dumpHudMovie = false;  // the HUD movie's display tree into the log at each flipbook frame
        bool        dumpFlipUi = false;    // the game's own picture, its menus drawn flat, at each flipbook frame (flipNN-ui.bmp)
        int         dumpInterfaceTarget = -1;      // [Debug] iDumpInterfaceTarget: a game target dumped at each eye's first interface call's start and end
        float       dumpInterfaceTargetAt = 12;    // [Debug] fDumpInterfaceTargetAt: seconds after a load
        bool        dumpFlipLayer = false; // [Debug] bDumpFlipLayer: the menus' layer as the panel takes it and the eyes before it, at each flipbook frame and the 3 presents after
        std::vector<std::string> dumpMenus;   // these menus' display trees into the log at each flipbook frame, while open
        std::vector<std::string> movieSet;    // [Debug] sMovieSet: "Menu|path.member=value" entries set on each frame, while that menu's open
        bool        dumpButtonHints = false;  // every open menu's button hints and their members into the log at each flipbook frame
        std::string glyphTest;              // with dumpButtonHints, each hint's icon shows a row of the alphabet in this font
        std::string watchActor;            // hex reference id, or nearest, logged once a second: where it is and its health
        float       vatsCritChargeTest = -1;   // [Debug] fVatsCritCharge: each time VATS opens, the critical meter set to this; below 0, left
        std::string timedCommands;         // seconds since the game loaded:command, with | between them
        std::string timedSettings;         // seconds since the game loaded:Section.key=value, with | between them, changed as the menu would
        bool        saveTimedSettings = false;   // and then saved into NGVR.ini
        std::string laterCommands;         // a second batch, for what needs the first batch to have taken effect (equipping what was added)
        float       laterDelaySeconds = 6;

        // [WeaponTest] (developers', NGVR-dev.ini): every gun's scopes and magazines built and put in hand by keys, judged OK or NOK.
        bool        weaponTest = false;                         // bEnabled
        std::string weaponTestKeyScope = "Insert";              // sKeyScope: the next scope
        std::string weaponTestKeyMagazine = "Home";             // sKeyMagazine: the next magazine
        std::string weaponTestKeyWeapon = "PageUp";             // sKeyWeapon: the next queued config, else the next gun
        std::string weaponTestKeyOk = "Delete";                 // sKeyOk
        std::string weaponTestKeyNok = "End";                   // sKeyNok: and a window for what's wrong
        std::string weaponTestKeyAmmo = "PageDown";             // sKeyAmmo: iAmmoKey rounds of the held gun's ammo
        int         weaponTestAmmoKey = 100;                    // iAmmoKey
        std::string weaponTestKeyClose = "Pause";               // sKeyClose: the panel put away
        bool        weaponTestDesktop = true;                   // bDesktop: tools/wtdesk's command.json read, status.json written while it's there
        std::string weaponTestNextMarksOk = "shown";            // sNextMarksOk: shown, all or none: what the next-gun key OKs
        bool        weaponTestWrapLines = true;                 // bWrapLines: a line wider than the panel wraps, not shrinks the text
        bool        weaponTestRedraw = true;                    // bRedraw: a gun built with one drawn is put away and drawn again
        bool        weaponTestQueueEndStops = true;             // bQueueEndStops: the next-gun key after the last queued config says so, builds nothing
        bool        weaponTestResume = true;                    // bResume: by name on from the last by name; a session's first after the last verdict by name
        std::string weaponTestFolder = "NGVR-WeaponTest";       // sFolder: under Data\F4SE\Plugins, or a full path
        std::string weaponTestScopeSlot = "ap_gun_Scope";       // sScopeSlot: the attach point's editor ID
        std::string weaponTestMagazineSlot = "ap_gun_Mag";      // sMagazineSlot
        int         weaponTestAmmo = 100;                       // iAmmo: the gun's ammo topped up to this
        float       weaponTestWidth = 0.34f;                    // fWidth: the panel's width, metres
        float       weaponTestMount[6]{ 0.0f, 0.2f, -0.7f, 15.0f, 0.0f, 0.0f };   // sMount: as [Subtitles] sMount, in a lagging frame of its own
    };

    // A file next to the DLL.
    std::filesystem::path PluginFile(const wchar_t* a_name);
    // Loads Data/F4SE/Plugins/NGVR.ini (next to the DLL). Missing file or keys keep the defaults.
    // Logs every value, where it came from, and any line it couldn't read.
    Settings LoadSettings();
    // The settings read again from what's in memory, changes not yet saved kept: for what compatibility patches gave the lists (Api.cpp).
    void RereadSettings();
    // [Debug] iLogHistory, read straight from NGVR.ini before the log is open (main.cpp), 0 to 20. Logs nothing.
    int PeekLogHistory();
    // The settings now. A change makes a new set and the old one stays, so a reference is good for as long as it's held, but holding one
    // through a change keeps the old values: take it again each frame.
    const Settings& GetSettings();
    // Every setting the code reads, with its default, what it's set to and whether it takes effect only at a start. A copy: it changes as
    // the settings do.
    std::vector<config::Record> GetSettingRecords();
    // Changes one setting while the game runs, given as it would be written in NGVR.ini. Every setting is read again with this one
    // changed, and the new set replaces the old at once, so nothing reads half of it. False, and nothing changed, if there's no such
    // setting or the value doesn't read as its type. Not written to the file until SaveSettings.
    bool ApplySetting(std::string_view a_section, std::string_view a_key, std::string_view a_value);
    // Writes the settings changed since NGVR.ini was read into it, each value in place, every comment kept. False if it couldn't, and
    // then the file is as it was.
    bool SaveSettings();
    // Reads NGVR.ini again, dropping the changes not saved.
    void RevertSettings();
    // How many settings have changed since NGVR.ini was read or saved.
    std::size_t ChangedSettings();
    // One setting as it's set now, as NGVR.ini would have it, or nothing if there's no such setting.
    std::optional<std::string> SettingText(std::string_view a_section, std::string_view a_key);
    // The settings changed since NGVR.ini was read or saved, as "Section.key".
    std::vector<std::string> ChangedSettingNames();
    // NGVR.ini, beside the plugin.
    std::filesystem::path SettingsPath();
    // [General] bWatchFile: a thread that looks at NGVR.ini's time twice a second and, once a change has held for a look, reads the file
    // again (ReadFileChanges). From the plugin's load, once.
    void WatchSettingsFile();
    // NGVR.ini changed on disk since NGVR last read or wrote it: each key changed in it applied as ApplySetting applies a change (not left
    // as a change to save), those read only at the start kept for the next one and said. Nothing if the file is as NGVR last knew it.
    // Before NoteGameDataReady, a change is the file's new state but applies nothing: a launcher puts back the file it started the game
    // with (tools/quickload.sh, ~1.5 s after the plugin's load), and that run's settings stay.
    void ReadFileChanges();
    // F4SE's GameDataReady (about when the main menu comes up): from here a change to NGVR.ini applies ([General] bWatchFile).
    void NoteGameDataReady();
}
