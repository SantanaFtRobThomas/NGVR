# Comments from src/Config.h

Every comment taken out of `src/Config.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <vector>`:

Config.h - NGVR's settings. Every tunable in the mod lives here with its code default; NGVR.ini overrides.

**Line 17**, before `bool        enabled = true;`:

[General]

**Line 19**, after `bool        harnessOnly = false;`: [General] only the [Debug] test harness: no headset, no other hook or setting

**Line 20**, after `int         logLevel = 1;`: 0 trace, 1 debug, 2 info, 3 warn, 4 error

**Line 21**, after `bool        watchFile = true;`: [General] bWatchFile: NGVR.ini saved while the game runs is read again (WatchSettingsFile)

**Line 22**, before `bool        vrEnabled = true;      // open a headset session at all (0 = plain flat game with the plugin loaded)`:

[VR]

**Line 23**, after `bool        vrEnabled = true;`: open a headset session at all (0 = plain flat game with the plugin loaded)

**Line 24**, after `std::string backend = "openvr";`: openvr | openxr | none

**Line 25**, after `bool        latePoseWait = false;`: [VR] bLatePoseWait: the pose wait made as the world's render starts, not after the present

**Line 26**, after `bool        lateHandoff = false;`: [VR] bLateHandoff: with bLatePoseWait, PostPresentHandoff after the submit (dev)

**Line 27**, after `bool        waitAtGBuffer = false;`: [VR] bWaitAtGBuffer: with bLatePoseWait, poses predicted at the world's render, the wait at the left eye's G-buffer

**Line 28**, after `bool        waitWhenLate = false;`: [VR] bWaitWhenLate: with bWaitAtGBuffer, the wait at the G-buffer only while the frames run late without it (WaitLogic.h)

**Line 29**, after `float       waitLateShare = 0.01f;`: [VR] fWaitLateShare: a window's mean over the period by more than this share is late (dev)

**Line 30**, after `float       waitFirstProbeSeconds = 5.0f;`: [VR] fWaitFirstProbeSeconds: on, this long before it's tried off (dev)

**Line 31**, after `float       waitMaxProbeSeconds = 60.0f;`: [VR] fWaitMaxProbeSeconds: failed tries double the time to the next, to this (dev)

**Line 32**, after `bool        ownHeadPrediction = false;`: [VR] bOwnHeadPrediction: with bWaitAtGBuffer, the head told ahead from its own samples when the runtime gives it no velocity (ALVR snaps it back: shudder)

**Line 33**, after `float       ownHeadGain = 0.75f;`: [VR] fOwnHeadGain: how much of the fitted turn rate is told ahead (dev)

**Line 34**, after `float       ownHeadWindowMs = 40.0f;`: [VR] fOwnHeadWindowMs: the samples the turn rate is fitted over (dev)

**Line 35**, after `bool        submitPredictedPose = true;`: [VR] bSubmitPredictedPose: with bWaitAtGBuffer, the frame submitted with its pose (dev)

**Line 36**, after `bool        markSubmittedPose = false;`: [VR] bMarkSubmittedPose: that pose moved 0.01 mm, so the compositor's report of it is its own (dev)

**Line 37**, after `bool        logHeadPoses = false;`: [VR] bLogHeadPoses: the head's poses at each predict, wait and submit to NGVR-HeadPoses-date-time.csv (dev)

**Line 38**, after `int         waitSite = 0;`: [VR] iWaitSite: with bWaitAtGBuffer, 0 at the left eye's G-buffer, 1 before the left eye (the camera from the wait) (dev)

**Line 39**, after `std::string openxrHandPose = "grip";`: [VR] sOpenXRHandPose: grip or aim, the OpenXR pose that stands for OpenVR's controller

**Line 40**, after `std::string openxrHandOffset = "0,0,0,0,0,0";`: [VR] sOpenXRHandOffset: metres right, up, back, then degrees up, left, rolled right

**Line 41**, after `std::string openxrSpace = "stage";`: [VR] sOpenXRSpace: stage (the floor at 0) or local

**Line 42**, after `bool        requireHeadset = false;`: 1 = refuse to run without a headset; 0 = carry on flat if the runtime fails

**Line 43**, after `bool        shutdownOnQuit = true;`: [VR] bShutdownOnQuit: the headset's session closed as the game starts to quit

**Line 44**, after `bool        holdHeadWhenOff = false;`: [VR] bHoldHeadWhenOff: while the headset's activity level says it's not worn, the head stays where it last was worn

**Line 45**, before `bool        perfMeter = false;          // [PerfMeter] bEnabled: the frame's CPU and GPU time against the headset's period, DLSS, the wait, reprojecti`:

[PerfMeter]: a meter beside the off hand (PerfMeter.h)

**Line 46**, after `bool        perfMeter = false;`: [PerfMeter] bEnabled: the frame's CPU and GPU time against the headset's period, DLSS, the wait, reprojections

**Line 47**, after `float       perfMeterMount[6]{ 0.1f, -0.01f, 0.03f, -43.0f, 32.0f, 0.0f };`: [PerfMeter] sMount: on the off hand, as [HandHud]'s sMount

**Line 48**, after `float       perfMeterWidth = 0.1f;`: [PerfMeter] fWidth: metres across

**Line 49**, after `float       perfMeterUpdateSeconds = 0.25f;`: [PerfMeter] fUpdateSeconds: how often its figures are taken (dev)

**Line 50**, after `bool        perfMeterMenusApart = true;`: [PerfMeter] bMenusApart: reprojections at menus and loads on a line of their own

**Line 51**, after `float       perfMeterMenuSeconds = 1.0f;`: [PerfMeter] fMenuSeconds: how near a menu's opening or closing a frame is at it (dev)

**Line 52**, after `bool        perfMeterLog = false;`: [PerfMeter] bLog: log the reprojected counts as they change (dev)

**Line 53**, before `bool        headTracking = true;`:

[Camera]

**Line 55**, after `bool        treeEditsBetweenRenders = false;`: [Camera] bTreeEditsBetweenRenders: Throw, Grab and Reload's update skips a frame while the world's drawn

**Line 56**, after `bool        heightFromHeadset = true;`: the camera's height is the headset's above the floor (plus fHeightOffset)

**Line 57**, after `float       heightOffset = 0.0f;`: metres added to the headset's height (seated play)

**Line 58**, after `float       sneakDropCm = 0.0f;`: [Camera] how far the view lowers while sneaking; 0 = it doesn't

**Line 59**, after `float       powerArmorHeightOffset = 0.28f;`: and in power armor, whose eyes are higher

**Line 60**, after `bool        powerArmorHeightHeld = false;`: [Camera] bPowerArmorHeightHeld: a held view keeps the armor's height it began with

**Line 61**, after `float       worldScale = 1.0f;`: game metres (70 units) to a real metre, 1.0 = the game's own scale; larger makes the world look smaller

**Line 62**, after `int         cameraForwardAxis = 2;`: which local axis of the camera root node looks forward: 1 x, 2 y, 3 z, negative for the opposite

**Line 63**, after `int         cameraUpAxis = 3;`: (measured in the game: forward +y, up +z, right +x; a wrong-handed triad makes a

**Line 64**, after `int         cameraRightAxis = 1;`:  reflection, which culls the front faces of single-sided meshes such as roads)

**Line 65**, before `bool        eyesBeforeUI = true;   // the headset gets the world before the 2D UI is drawn on it`:

[Stereo]

**Line 66**, after `bool        eyesBeforeUI = true;`: the headset gets the world before the 2D UI is drawn on it

**Line 67**, after `int         blackAfterPresents = 0;`: [Stereo] iBlackAfterPresents: after this many presents in a row with no world render, while a menu needs the panel, the eyes are black with the panel (0 = never)

**Line 68**, after `bool        stereo = true;`: render the world once per eye (0 = the same flat picture in both eyes)

**Line 69**, after `bool        stereoLockImagespace = true;`: take the renderer lock around our extra image-space pass, as the game does

**Line 70**, after `bool        stereoWaitForUiJob = false;`: [Stereo] bWaitForUiJob: our extra image-space passes and the UI's job never run at once; hooked at load

**Line 71**, after `bool        guardUiLists = false;`: [Stereo] bGuardUiLists: the 3D menu renderers' glass-shape lists aren't emptied while a walk reads them (UiLists.h); at load

**Line 72**, after `int         worldTarget = 3;`: the render target holding the tonemapped world after Imagespace (1.11.240: 3)

**Line 73**, after `std::vector<std::string> worldTargetOnlyMenus{ "ContainerMenu", "BarterMenu", "PipboyMenu", "ExamineMenu" };`: [Stereo] sWorldTargetOnlyMenus: while one is open, the eyes take worldTarget, never worldTargetOther

**Line 74**, after `int         worldTargetOther = 4;`: [Stereo] iWorldTargetOther: the other target the image-space pass may end in (1.11.240: 4); -1 = always worldTarget

**Line 75**, after `bool        uprightParticles = false;`: [Stereo] bUprightParticles: particle sprites turned by the view without the head's roll

**Line 76**, after `bool        lateHeadPose = true;`: the camera takes the newest head pose just before the eyes are drawn

**Line 77**, after `bool        logHeadLag = false;`: [Debug] log the head against the camera in the renderer's matrices

**Line 78**, after `bool        logEyeHistory = false;`: [Debug] bLogEyeHistory: each eye's camera entries, this frame's against the last, once the shift is done

**Line 79**, after `float       logSlowWorkMs = 0;`: [Debug] fLogSlowWorkMs: NGVR's per-frame calls longer than this logged (SlowWork.h); 0 = off

**Line 80**, after `float       logHeadLagAfter = 0;`: [Debug] fLogHeadLagAfterSeconds: from this long after a load instead of the 1000th frame; 0 = the 1000th

**Line 81**, after `int         traceAfterPause = 0;`: [Debug] a line for each of this many world renders after the game unpauses (0 = none)

**Line 82**, after `bool        useEyeFrustum = true;`: each eye rendered with the headset's projection (0 = the game's own FOV, for tests)

**Line 83**, after `float       dumpEverySeconds = 0;`: after fDumpAfterSeconds, a flipbook at this interval

**Line 84**, after `float       dynamicResTest = 0;`: [Debug] fDynamicResTest: the left eye at the renderer's dynamic resolution, this ratio a side; 0 = off

**Line 85**, after `int         dynamicResTestMode = 1;`: [Debug] iDynamicResTestMode: 1 = its world render only, 2 = its image-space too, 3 = both eyes into DLSS

**Line 86**, after `bool        dynamicResViewport = true;`: [Debug] bDynamicResViewport: mode 3 sets the renderer's dynamic viewport as the default before each eye

**Line 87**, after `std::string dlssSwitchTest;`: [Debug] sDlssSwitchTest: "SECONDS:PRESET", DLSS's model changed mid-run, the frames around it logged

**Line 88**, after `float       dlssExtentTest = 0;`: [Debug] fDlssExtentTest: every other frame DLSS's input extent this share a side

**Line 89**, after `bool        dlss = false;`: [DLSS] start NVIDIA Streamline, if its DLLs are installed

**Line 90**, after `std::string dlssFolder = "NGVR_Streamline";`: [DLSS] where they are, under Data/F4SE/Plugins

**Line 91**, after `int         dlssLogLevel = 1;`: [DLSS] Streamline's log: 0 off, 1 errors and warnings, 2 everything

**Line 92**, after `std::string dlssMode = "DLAA";`: [DLSS] DLAA, Quality, Balanced, Performance, UltraPerformance

**Line 93**, after `std::string dlssPreset = "Default";`: [DLSS] NVIDIA's model: Default, J, K, L, M

**Line 94**, after `float       dlssRenderFraction = 0;`: [DLSS] how much of each eye's width and height to render, instead of what sMode asks. 0 = what sMode asks. Live, under fRenderFractionMax

**Line 95**, after `float       dlssRenderFractionMax = 0;`: [DLSS] fRenderFractionMax (at load): the share of each side the render targets are made at. 0 = what the start's sMode and fRenderFraction draw

**Line 96**, after `bool        dlssMipBias = true;`: [DLSS] sample textures sharper while DLSS runs, DLAA included

**Line 97**, after `bool        dlssWorkshopDepth = true;`: [DLSS] bWorkshopDepth: in workshop mode DLSS reads each eye's depth copied at the world's end (the game clears it)

**Line 98**, after `float       dlssMipBiasValue = 0;`: [DLSS] the bias itself. 0 = NVIDIA's guide: log2 of the render fraction, minus 1

**Line 99**, after `bool        dlssDynamic = false;`: [DLSS] bDynamic: the world drawn smaller while the GPU can't keep the headset's rate, DLSS upscaling it (DynamicResLogic.h)

**Line 100**, after `float       dlssDynamicModelBelow = 0.667f;`: [DLSS] fDynamicModelBelow: under this share of each side of the eye bDynamic runs sDynamicLowModel; 0 = never

**Line 101**, after `std::string dlssDynamicLowModel = "M";`: [DLSS] sDynamicLowModel

**Line 102**, after `bool        dlssDynamicUltra = true;`: [DLSS] bDynamicUltra: at the floor and still late, UltraPerformance's third

**Line 103**, after `std::string dlssDynamicUltraModel = "Default";`: [DLSS] sDynamicUltraModel: the model there

**Line 104**, after `bool        dlssDynamicRungViewports = true;`: [DLSS] bDynamicRungViewports: each of those its own DLSS, made once, so a switch doesn't make one again

**Line 105**, after `float       dlssDynamicMin = 0.5f;`: [DLSS] fDynamicMin: the least share of each side drawn, never under what the mode's DLSS allows

**Line 106**, after `float       dlssDynamicStep = 0.05f;`: [DLSS] fDynamicStep (dev): a step's share of each side

**Line 107**, after `int         dlssDynamicWindow = 45;`: [DLSS] iDynamicWindow (dev): frames judged together

**Line 108**, after `float       dlssDynamicLateShare = 0.05f;`: [DLSS] fDynamicLateShare (dev): a window's late frames past which it may step down

**Line 109**, after `float       dlssDynamicDownShare = 0.9f;`: [DLSS] fDynamicDownShare (dev): the GPU's span over the period past which it may step down

**Line 110**, after `float       dlssDynamicUpShare = 0.85f;`: [DLSS] fDynamicUpShare (dev): the span expected a step up, over the period, under which it steps up

**Line 111**, after `float       dlssDynamicHoldSeconds = 5;`: [DLSS] fDynamicHoldSeconds (dev): no step down for this long after one is undone

**Line 112**, after `bool        dlssDynamicDrawnFallback = true;`: [DLSS] bDynamicDrawnFallback (dev): a viewport well under the ask taken as the last good size

**Line 113**, after `bool        dlssDynamicKeepRatio = true;`: [DLSS] bDynamicKeepRatio (dev): the game's own ratio step skipped while the eyes draw at bDynamic's

**Line 114**, after `bool        dlssDynamicWholeWithScope = true;`: [DLSS] bDynamicWholeWithScope (dev): the whole size while [Scope] bRender's picture renders

**Line 115**, after `bool        dlssDynamicFreshUvs = false;`: [DLSS] bDynamicFreshUvs (dev): after [Scope] bRender's picture, the eyes upload their own screen texture coordinates

**Line 116**, after `std::vector<std::string> dlssDynamicWholeMenus{ "ContainerMenu", "BarterMenu", "ExamineMenu", "PipboyMenu", "LooksMenu", "PowerArmorModMenu" };`: [DLSS] sDynamicWholeMenus (dev): the whole size while one's open

**Line 117**, after `int         dlssJitterPhases = 32;`: [DLSS] how many steps the camera's jitter takes before it repeats, per eye

**Line 118**, after `int         dlssMotionTarget = 29;`: [DLSS] the render target slot holding the game's motion vectors

**Line 119**, after `int         dlssDepthTarget = 1;`: [DLSS] the depth target, as a logical ID (1 = kMain), not a platform slot

**Line 120**, after `float       dlssMotionScaleX = 1;`: [DLSS] motion vectors to DLSS's units and direction

**Line 122**, after `bool        dlssDepthInverted = false;`: [DLSS] nearer is a higher depth value

**Line 123**, after `float       dlssJitterSignX = 1;`: [DLSS] test: which way DLSS is told the sample moved

**Line 125**, after `bool        dlssSkyCameraMotion = true;`: [DLSS] bSkyCameraMotion: the sky's motion vectors made the camera's move before DLSS reads them

**Line 126**, after `bool        dlssInterfaceNoJitter = true;`: [DLSS] bInterfaceNoJitter: no sample offset in the game's interface calls (a menu's item)

**Line 127**, after `float       dlssResetDistance = 300;`: [DLSS] a camera jump this far in one frame, in game units, starts its history again

**Line 128**, after `bool        zPrePass = false;`: [Stereo] the game's z-prepass; off, the G-buffer writes depth itself

**Line 129**, after `float       normalAwayLimit = 0.95f;`: [Stereo] fNormalAwayLimit: how far a G-buffer normal may lean away from the view's centre line (the game: 0)

**Line 130**, after `bool        ambientOcclusion = true;`: [Stereo] the game's ambient occlusion

**Line 131**, after `bool        aoForRain = true;`: [Stereo] bAoForRain: with AO and SSR both off, wet surfaces get a blank AO picture; without one the game's rain whitens them

**Line 132**, after `bool        aoRunsInWet = false;`: [Stereo] bAoRunsInWet: with bAoForRain, the AO itself runs while surfaces are wet, instead of the blank picture

**Line 133**, after `float       sharpen = 0.5f;`: [Stereo] contrast adaptive sharpening of each eye, 0 to 1; 0 = none

**Line 134**, after `bool        screenSpaceReflections = false;`: [Stereo] the game's SSR, which each eye would trace in its own view

**Line 135**, after `bool        clearZPrepass = true;`: [Stereo] clear the z-prepass list between the eyes, or the right eye redraws the left's

**Line 136**, after `bool        sunShadowsOnce = true;`: [Stereo] the right eye uses the left eye's sun shadow maps

**Line 137**, after `bool        rightEyeLights = false;`: [Stereo] the right eye keeps the left eye's precull light visibility

**Line 138**, after `bool        perEyeTemporal = true;`: [Stereo] each eye's motion vectors compare with its own last frame, not the other eye's

**Line 139**, after `bool        firstPersonHistory = false;`: [Stereo] the first person's previousWorld is where each eye last drew it, not where NGVR's updates left it

**Line 140**, after `bool        borrowRightEye = false;`: [Stereo] the right eye takes from the left eye the pixels the left eye saw, and draws only the rest

**Line 141**, after `bool        borrowAoDepth = false;`: [Stereo] with borrowing, the right eye's AO reads the borrowed depth, not the near plane

**Line 142**, after `bool        aoLeftEyeOnly = false;`: [Debug] bAoLeftEyeOnly: the right eye's AO skipped, the left eye's as the flat game runs it

**Line 143**, after `bool        aoOwnHistory = false;`: [Stereo] bAoOwnHistory: each eye's AO steadied by its own last result, not the other eye's

**Line 144**, after `int         aoFirstPerson = 0;`: [Stereo] iAoFirstPerson: 0 the game's AO sees the arms and weapon; 1 they read as the far plane to it

**Line 145**, after `bool        aoDepthView = false;`: [Stereo] bAoDepthView: the AO reads NGVR's own depth (borrowed filled, first person far), not the game's written and put back

**Line 146**, after `bool        foveatedShading = false;`: [Stereo] bFoveatedShading: the world's outer view shaded coarser, through NGVR's own DXVK build

**Line 147**, after `float       foveatedInner = 0.6f;`: [Stereo] fFoveatedInner: full rate within this of each eye's axis, in half-images

**Line 148**, after `float       foveatedOuter = 2.0f;`: [Stereo] fFoveatedOuter: 2x2 out to this, 4x4 beyond (2: never 4x4)

**Line 149**, after `bool        foveatedForward = false;`: [Stereo] bFoveatedForward: the forward stage (effects, glass, particles) foveated too

**Line 150**, after `int         foveatedStages = 15;`: [Debug] iFoveatedStages: which world stages, bits: 1 G-buffer, 2 lights, 4 composite, 8 forward

**Line 151**, after `bool        borrowAoNormals = false;`: [Stereo] bBorrowAoNormals: and the left eye's normals and motion at borrowed pixels

**Line 152**, after `int         borrowColourTarget = 4;`: [Stereo] the render target slot holding the lit world before image-space (1.11.240: 4)

**Line 153**, after `float       borrowFirstPersonDepth = 0.01f;`: [Stereo] depth under this is the first person, which the right eye always draws for itself

**Line 154**, after `float       borrowFirstPersonNear = 0.1f;`: [Stereo] metres: the nearest the first person comes to the eyes

**Line 155**, after `float       borrowNearMetres = 1.5f;`: [Stereo] with bFirstPersonInWorld, what's nearer than this counts as the first person

**Line 156**, after `int         borrowMargin = 16;`: [Stereo] pixels added round the first person's zone

**Line 157**, after `bool        borrowEdgeZone = false;`: [Stereo] where the left eye's first person leaves by its right edge, the rows below keep the strip past it for the right eye

**Line 158**, after `bool        borrowEdgeParts = false;`: [Stereo] the rows where the right eye's own hands, forearms and what's held reach past the left eye's right edge keep that strip too

**Line 159**, after `bool        borrowMotionFix = true;`: [Stereo] the borrowed pixels' motion vectors corrected from the left eye's to the right eye's

**Line 160**, after `int         borrowCrackWidth = 1;`: [Stereo] gaps this many pixels wide between borrowed pixels on one surface are borrowed too

**Line 161**, after `bool        borrowHighlight = false;`: [Stereo] the right eye's borrowed pixels get the left eye's VATS and workshop highlight mask

**Line 162**, after `bool        borrowBeforeForward = true;`: [Stereo] with borrowRightEye, the left eye kept and the right composed before the forward stage

**Line 163**, after `bool        borrowWaterTarget = true;`: [Stereo] bBorrowWaterTarget: with borrowBeforeForward, render target 24 filled at borrowed pixels for the water

**Line 164**, after `bool        borrowBeforeForwardOwnSky = true;`: [Stereo] with borrowBeforeForward, the sky's pixels not borrowed: the right eye draws its own

**Line 165**, after `int         borrowHighlightTarget = 15;`: [Stereo] that mask's render target, a logical id

**Line 166**, after `float       borrowCrackTolerance = 0.02f;`: [Stereo] how far apart in depth, as a share, a gap's two sides can be and be one surface

**Line 167**, after `bool        borrowShowMask = false;`: [Debug] the right eye's borrowed pixels tinted magenta

**Line 168**, after `int         borrowStencilTest = -1;`: [Debug] iBorrowStencilTest: this stencil value written at the right eye's borrowed pixels by the compose; -1 none

**Line 169**, after `int         borrowFillTarget = -1;`: [Debug] iBorrowFillTarget: this render target (platform slot) filled from the left eye's at borrowed pixels too; -1 none

**Line 170**, after `bool        borrowAlternate = false;`: [Debug] borrow only in odd GPU timer windows, to compare with and without in one run

**Line 171**, after `std::vector<int> uiEyeSizeTargets;`: [Stereo] sUiEyeSizeTargets: stay at the eye's size when DLSS renders the world smaller

**Line 172**, after `bool        uiOwnDepth = true;`: [UI] the UI gets its own depth target when DLSS renders the world smaller than the eye

**Line 173**, after `std::vector<std::string> itemWorldDepthMenus{ "ExamineMenu" };`: [UI] sItemWorldDepthMenus (dev): with one open, the interface's first call keeps the world's depth

**Line 174**, after `bool        traceUiBinds = false;`: [Debug] what the UI binds after the world, once, at iDumpFrame

**Line 175**, after `bool        traceGpu = false;`: [Debug] GPU milliseconds for each stretch of a stereo frame, in the log

**Line 176**, after `bool        traceGpuFlush = false;`: [Debug] bTraceGpuFlush: each stamp sent to the GPU at once, so a stretch with no draws shows its idle

**Line 177**, after `bool        traceGpuPasses = false;`: [Debug] bTraceGpuPasses: with bTraceGpu, the whole frame's GPU time by pass, the costliest in the log

**Line 178**, after `bool        keepLeftLists = false;`: [Debug] bKeepLeftLists: the left eye's scene lists kept through its draw (lever 1's spike)

**Line 179**, after `bool        menuShowDevSettings = false;`: [Menu] bShowDevSettings: the menu lists developers' settings (ConfigDev.h) too

**Line 180**, after `bool        traceMenuDisplay = false;`: [Debug] bTraceMenuDisplay: around HUDMenu's PreDisplay and PostDisplay, the thread, target and draws

**Line 181**, after `bool        logParticleAxes = false;`: [Debug] bLogParticleAxes: the particle builder's view axes, every 600th call

**Line 182**, after `bool        borrowAoKeepFill = false;`: [Debug] bBorrowAoKeepFill: bBorrowAoDepth's filled depth left in after the AO, a test of where its seam comes from

**Line 183**, after `bool        whereOnF10 = false;`: [Debug] bWhereOnF10: F10 logs where the player, head and controllers are, and the harness input for it

**Line 184**, after `bool        wherePipboyModels = true;`: [Debug] bWherePipboyModels (dev): with bWhereOnF10, each Pip-Boy mesh's hidden, fade and alpha too

**Line 185**, after `bool        logMenuSounds = false;`: [Debug] bLogMenuSounds (dev): every UIUtils::PlayMenuSound name, for tests

**Line 186**, after `bool        logRolloverColours = false;`: [Debug] bLogRolloverColours (dev): the HUD rollover's colours as it changes

**Line 187**, after `bool        logGraphEvents = false;`: [Debug] bLogGraphEvents (dev): every animation graph event the player's sink gets, for tests

**Line 188**, after `bool        atomicMenuRef = true;`: [Debug] bAtomicMenuRef: 0 = NGVR takes its references to menus as CommonLibF4 does, unlocked, test only (MenuRef.h)

**Line 189**, after `bool        logStretch = false;`: [Debug] bLogStretch: in VATS, once a second, how far the nearby actors' cloth bones (hair) reach from their heads

**Line 190**, after `bool        logRenderers = false;`: [Debug] bLogRenderers: each named Interface3D renderer's target and modes, as they change

**Line 191**, after `bool        traceUiLists = false;`: [Debug] bTraceUiLists: each emptying of a 3D menu renderer's glass-shape list, its thread, and walks it overlapped (UiLists.h); at load

**Line 192**, after `bool        tracePasses = false;`: [Debug] once, what the right eye's draws have bound, by stage, and its dispatches

**Line 193**, after `bool        maskDepthBounds = false;`: [Debug] test only: with fMaskRightEye, a third window state adds the depth bounds test

**Line 194**, after `float       maskRightEye = 0.0f;`: [Debug] test only: this share of the right eye's width gets no world draws, in every other GPU timer window

**Line 195**, after `bool        traceWaits = false;`: [Debug] what the render thread blocks on, by return address, in the log

**Line 196**, after `bool        traceVisQuery = false;`: [Debug] bTraceVisQuery: the game's culling jobs and the render thread's wait for them, timed

**Line 197**, after `bool        traceCull = false;`: [Debug] the frustum the camera holds and the one the cell cull reads, in the log

**Line 198**, after `bool        traceD3dCalls = false;`: [Debug] D3D calls a frame on the immediate context, by method, and how buffers are mapped, in the log

**Line 199**, after `bool        traceSameDiscards = false;`: [Debug] bTraceSameDiscards: with bTraceD3dCalls, constant buffers rewritten with the bytes they had, counted

**Line 200**, after `std::string findConstantFloats;`: [Debug] sFindConstantFloats: with bTraceSameDiscards, "lo:hi,..." ranges of floats looked for in those buffers

**Line 201**, after `int         sampleRenderThread = 0;`: [Debug] iSampleRenderThread: samples a second of the render thread's instruction pointer, logged by place

**Line 202**, after `int         sampleBlocks = 80;`: [Debug] iSampleBlocks: how many of the busiest 64-byte blocks it logs

**Line 203**, after `int         sampleOtherThreads = 0;`: [Debug] iSampleOtherThreads: with it, the busiest this many other threads sampled too

**Line 204**, after `std::string pixelTrace;`: [Debug] eye,x,y,wait[,through]: one pixel's history through one eye (2 both) after that many frames or at the first dump frame, in the log

**Line 205**, after `bool        logNonFinite = false;`: [Debug] at the dump frame, each eye's scene colour's infinite and not-a-number texels counted, before image-space

**Line 206**, after `std::string findShapes;`: [Debug] sFindShapes: shapes named with these words, anywhere in the scene, logged at the flipbook's frames

**Line 207**, after `std::string cullNodes;`: [Debug] names of nodes, under the weapon in the hand or a flame's of the player's, to leave undrawn, ',' separated

**Line 208**, after `std::string skipStage;`: [Debug] a stage named by bTraceStages to leave undrawn, to find what paints what; needs bTraceStages

**Line 209**, after `bool        traceDepth = false;`: [Debug] the depth states each stage's draws use, in the log; needs bTraceStages

**Line 210**, after `bool        traceStages = false;`: [Debug] main thread time and draw calls for each stage of each eye's world render, in the log

**Line 211**, after `bool        shaderCensus = false;`: [Debug] bShaderCensus: with bTraceStages, the vertex shaders the left eye's G-buffer draws most

**Line 212**, after `std::string shaderReplace;`: [Debug] sShaderReplace: checksum=file pairs, vertex shaders of the game's made from other bytecode

**Line 213**, after `bool        logFrameConstants = false;`: [Debug] bLogFrameConstants: with bTraceStages, one frame's per-frame and per-object constants, the eyes compared

**Line 214**, after `std::string singlePassShader;`: [Debug] sSinglePassShader: checksum=file, the doubled vertex shader for one of the game's (iSinglePassTest)

**Line 215**, after `int         singlePassTest = 0;`: [Debug] iSinglePassTest: 1 that shader's G-buffer draws doubled into a side-by-side target and compared, 2 the control, 3 by viewport index

**Line 216**, after `int         singlePassReplay = 0;`: [Debug] iSinglePassReplay: 1 each left-eye G-buffer draw drawn again with the right eye's block, 2 the binds alone (timing)

**Line 217**, after `bool        singlePass = false;`: [Stereo] bSinglePass: the world's G-buffer drawn once for both eyes (OnePass.h)

**Line 218**, after `int         singlePassCheck = 0;`: [Debug] iSinglePassCheck: 1 every 600 frames the right eye's G-buffer drawn after and compared, 2 the control (buffer 12 not written)

**Line 219**, after `int         singlePassStencilBits = 0x81;`: [Debug] iSinglePassStencilBits: the stencil bits the copies carry

**Line 220**, after `int         singlePassCopy = 0;`: [Debug] iSinglePassCopy: 1 the left eye's G-buffer copied into a side half, cleared and copied back; 2 the control, not back

**Line 221**, after `int         rightCameraBlock = 0;`: [Debug] iRightCameraBlock: 1 the right eye's G-buffer uploads of buffer 12 made from the left eye's, 2 the same with the offset change doubled (the control), 3 compared only

**Line 222**, after `bool        traceMotion = false;`: [Debug] the game's motion vectors beside what the camera matrices predict, in the log, with DLSS on

**Line 223**, after `bool        traceTaa = false;`: [Debug] what the game's TAA pass has bound when it draws: the inputs DLSS needs

**Line 224**, after `bool        noTaaAlways = false;`: [Debug] TAA off in flat frames too, to compare one eye with stereo fairly

**Line 225**, after `bool        disableTAA = true;`: turn the game's temporal AA off while rendering stereo (its history smears between eyes)

**Line 226**, after `bool        edgeAntialias = false;`: [Stereo] bEdgeAntialias: NGVR's own edge smoothing on each eye while DLSS isn't running

**Line 227**, after `bool        bokehDepthOfField = true;`: [Stereo] 0 = the game's bokeh depth of field answers inactive while stereo renders (workshop mode's right eye)

**Line 228**, after `bool        depthOfField = false;`: the game's, which blurs what's close

**Line 229**, after `bool        motionBlur = false;`: the game's

**Line 230**, after `bool        radialBlur = false;`: the game's, an explosion's or a hit's: a blur round the screen's middle, which in a headset turns with the head

**Line 231**, after `bool        godRays = false;`: the game's volumetric lighting: hard-edged sheets of haze across the sky at the eyes' view

**Line 232**, after `int         precull = 0;`: precomputed visibility while stereo renders: 0 as the game, 1 off, 2 the second eye reuses the first's

**Line 233**, after `float       eyeOffsetScale = 1.0f;`: scales the eye-to-head offset (0 = both eyes from the head, a test setting)

**Line 234**, after `bool        beginSecondEye = false;`: run DrawWorld::Begin again before the second eye's world render (a test setting)

**Line 235**, after `bool        skyOnEye = true;`: the sky's dome is centred on each eye, so it's infinitely far away (0 = on the head, as the game leaves it)

**Line 236**, after `bool        cullPerEye = true;`: give the culling processes each eye's frustum (0 = the head's, set once a frame)

**Line 237**, after `bool        cullWholeView = true;`: between renders the camera's frustum, which the game culls the cells from, holds what both eyes see (0 = the game's narrower view)

**Line 238**, after `float       cullMargin = 1.15f;`: and this much more than the eyes' tangents, for a head still turning when it's drawn

**Line 239**, before `bool        handsEnabled = true;    // the first-person arms and weapon on the controllers`:

[Hands]

**Line 240**, after `bool        handsEnabled = true;`: the first-person arms and weapon on the controllers

**Line 241**, after `float       gripPitch = -40, gripYaw = 0, gripRoll = 0;`: the gun against the controller, degrees; negative pitch tips the barrel down

**Line 242**, after `float       gripX = 0, gripY = 0, gripZ = 0;`: and its place, metres: the controller's right, up and back

**Line 243**, after `float       armScale = 1;`: the arm's bones against the skeleton's, for where the elbow goes

**Line 244**, after `float       powerArmorForearmScale = 1;`: [Hands] fPowerArmorForearmScale: in power armor, the forearms drawn this many times as thick, their length kept

**Line 245**, after `float       elbowOut = 0.5f, elbowBack = 0.2f, elbowDown = 1;`: the way the elbows stick out, against the body

**Line 246**, after `float       forearmTwist = 0.67f;`: how much of the wrist's roll the forearm takes up

**Line 247**, after `bool        frikArms = false;`: FRIK's arm solve: the shoulder reaches after the hand and the elbow follows the wrist (ArmLogic.h)

**Line 248**, after `bool        logArms = false;`: each arm's wrist bend and roll and its elbow against the shoulder, twice a second

**Line 249**, after `bool        handParentFromSkeleton = true;`: an arm whose hand hangs off ForeArm1 (the power armor body's) laid as it is, its forearm that one bone

**Line 250**, after `bool        wristAwareElbow = true;`: the solved elbow turned round the shoulder-to-hand line for a wrist that can be made (WristLogic.h)

**Line 252**, after `arm::Settings frikArm;`: and its tunables

**Line 253**, after `bool        handDamping = false;`: FRIK's hand damping: the controllers' poses eased each frame, against shake (ArmLogic.h's Damp)

**Line 254**, after `bool        untrackedAtSide = true;`: bUntrackedAtSide: a hand whose controller lost tracking hangs at the side

**Line 255**, after `float       untrackedHoldSeconds = 0.5f, untrackedDropSeconds = 0.4f;`: fUntrackedHoldSeconds, fUntrackedDropSeconds

**Line 256**, after `float       untrackedSide = 0.4f, untrackedDown = 0.72f, untrackedForward = 0.0f;`: fUntrackedSide, fUntrackedDown, fUntrackedForward (m)

**Line 257**, after `float       handDampingRotation = 0.6f, handDampingTranslation = 0.6f;`: how much of last frame's turn and place each keeps, at 90 Hz

**Line 258**, after `float       meleePitch = -40, meleeYaw = 0, meleeRoll = 0, meleeX = 0, meleeY = 0, meleeZ = 0;`: the hand on the controller with something swung

**Line 259**, after `bool        strayWeaponInHand = true;`: [Hands] bStrayWeaponInHand: a weapon model the game hung on the first-person root goes on the weapon bone

**Line 260**, after `float       swungTurnPitch = 0, swungTurnYaw = 0, swungTurnRoll = 0;`: [Hands] fSwungTurn{Pitch,Yaw,Roll}Degrees: every melee weapon turned in the hand

**Line 261**, after `float       adjustHoldSeconds = 2.0f;`: holding both sticks in this long starts and stops adjusting; 0: never

**Line 263**, after `bool        fingers = true;`: the fingers follow the controller

**Line 264**, after `float       fingerSeconds = 0.08f;`: a finger takes this long to close from open

**Line 265**, after `float       fingerRestCurl = 0;`: how closed a finger stays with nothing on it, 0 to 1

**Line 266**, after `float       fingerTouchCurl = 0.35f;`: how closed a finger is resting on its control

**Line 267**, after `float       thumbCurlA = 0.7f;`: how closed the thumb is on A or X, on B or Y, and on the stick

**Line 270**, after `bool        bodyEnabled = true;`: the third-person model as your own body

**Line 271**, after `bool        bodyPowerArmor = true;`: a body in power armor too

**Line 272**, after `bool        bodyHeadFollowsGaze = true;`: a head you can see looks where you look

**Line 273**, after `bool        bodyHideHead = true;`: not the head, which the camera is inside

**Line 274**, after `bool        bodyHideWeapon = true;`: not its weapon in the hand, since the first-person one is there

**Line 275**, after `bool        bodyArms = true;`: its arms on the controllers too

**Line 276**, after `bool        bodyHideLowPipboy = true;`: bHideLowPipboy: with bArms, its own low Pip-Boy hidden in first person (the first person's is on that wrist)

**Line 277**, after `bool        bodyHideHands = true;`: its hands shrunk away, since the first-person ones are there

**Line 278**, after `bool        bodyFirstPersonArmFollows = true;`: the first-person forearm lies along the body's, from its elbow, so one arm shows

**Line 279**, after `bool        bodyFirstPersonForearmKeepsLength = true;`: and along a longer one (the power armor body's), its elbow slides towards the hand to keep its own length

**Line 280**, after `bool        bodyLogFace = false;`: [Body] bLogFace (dev): what's under the face node, as it changes

**Line 281**, after `bool        bodyFoldFirstPersonArm = true;`: the first-person arm's mesh ends at the elbow, and the body's arm goes on from there

**Line 282**, after `float       bodyKneeOut = 0.2f;`: knees go this far out for each unit forward as they bend

**Line 283**, after `float       bodyCrouchMost = 45;`: the hips drop this far at most, for a head lower than the model's eyes

**Line 284**, after `bool        frikPosture = false;`: FRIK's posture: the torso pitches forward and the hips go back as the head comes down (PostureLogic.h)

**Line 285**, after `posture::Settings posture;`: and its tunables

**Line 286**, after `float       nearUnits = 3;`: the world's near plane; 0 leaves the game's 15

**Line 287**, after `body::WalkSettings bodyWalk;`: how the feet step

**Line 288**, after `bool        bodyFeetOnGround = true;`: feet on what's under them, not level with the body

**Line 289**, after `float       bodyFootRayUp = 40;`: a foot looks for the ground from this far above the body's feet, in units

**Line 290**, after `float       bodyFootRayDown = 60;`: to this far below

**Line 291**, after `float       bodyFootMost = 40;`: ground further off than this is a ledge or a gap, and the foot ignores it

**Line 292**, after `float       bodyHipDropMost = 25;`: the hips drop this far at most for a foot below the body

**Line 294**, after `std::vector<std::string> bodyArmorHideShapes;`: [Body] sPowerArmorHideShapes: in power armor, in first person, its pieces named these too

**Line 295**, after `std::vector<std::string> bodyHideShapes{ "Helm", "Head", "Hair", "Hood", "Mask", "Cowl", "Visor", "Goggles", "Glasses", "Eyes", "Beard", "Mouth", "Wig`: and shapes named these

**Line 296**, after `float       bodyEyeAhead = 13;`: your eyes this far ahead of the neck and

**Line 297**, after `float       bodyEyeAbove = 8;`: this far above it, in the model's units

**Line 298**, after `float       bodyLeanUnits = 18;`: lean this far before the hips and feet come along

**Line 299**, after `float       bodyLeanMostDegrees = 50;`: the torso leans this far at most; 0 keeps it upright

**Line 300**, after `float       bodyUp = 0;`: and this many above the floor

**Line 301**, after `float       bodyScale = 0;`: the model's size; 0 measures it from your head at each recentre

**Line 302**, after `float       bodyScaleLeast = 0.8f;`: measured, no smaller than this: a body seated lower than this has to crouch

**Line 304**, after `float       bodyYawDeadzoneDegrees = 20;`: the head turns this far before the body follows

**Line 306**, after `float       bodySelfieMetres = 0;`: above 0: the body stands this far ahead, facing you

**Line 307**, after `bool        looksThirdPerson = false;`: [Looks] bThirdPerson: third person while LooksMenu is up, the eyes ahead facing the player

**Line 308**, after `bool        looksDoneOnRightGrip = true;`: [Looks] bDoneOnRightGrip: LooksMenu's Done on the right grip (RouteLogic.h Why::LooksDone)

**Line 309**, after `bool        looksNoFaceScreen = true;`: [Looks] bNoFaceScreen: LooksMenu's FACE (sculpt, type, colour) switched off (Prompts.cpp FixLooks)

**Line 310**, after `bool        looksNextOnLeftGrip = true;`: [Looks] bNextOnLeftGrip: LooksMenu's next preset (the pad's RT) on the left grip (RouteLogic.h Why::LooksNext)

**Line 311**, after `bool        looksGripsMenus = true;`: [Looks] bGripsAreTheMenus: those grips' presses start none of NGVR's own uses (input::PlayButtons)

**Line 312**, after `float       looksAheadUnits = 48.0f;`: [Looks] fAheadUnits: that far ahead

**Line 313**, after `float       looksSettleSeconds = 0.3f;`: [Looks] fSettleSeconds: the view follows the player into the menu's place till still this long

**Line 314**, after `std::string pickHand = "right";`: what you activate is what this hand points at: right, left, or head for the game's own

**Line 315**, after `bool        viewRecoil = false;`: the game's kick to the view; off, the kick is the gun's alone

**Line 316**, after `bool        skipEquipAnimation = true;`: [Hands] bSkipEquipAnimation: each draw's equip animation skipped (g_weapForceEquipInstant)

**Line 317**, after `float       equipAnimationSpeed = 4.0f;`: [Hands] fEquipAnimationSpeed: the player's animation this much faster through a draw (1 = as ever)

**Line 318**, after `bool        viewRecoilEquipped = false;`: with viewRecoil off: zeroed in the equipped gun's own copy, mods and all, not in every form at load

**Line 319**, after `bool        physicsEnabled = true;`: [Physics] anything of ours in the physics world

**Line 320**, after `bool        physicsHands = true;`: a capsule on each hand

**Line 321**, after `bool        handsAtView = false;`: [Physics] bHandsAtView: the hands' places from the headset's camera root, not the game's

**Line 323**, after `std::vector<int> physicsCollidesWith{ 1, 2, 4, 5, 9, 10, 13, 17, 19, 20, 29 };`: the layers it touches

**Line 324**, after `bool        physicsWeapon = true;`: and one along what's in the right hand

**Line 327**, after `float       physicsWeaponRadius = 2.5f;`: units

**Line 328**, after `float       physicsGunBehind = 8;`: how far a gun's capsule reaches back behind the grip, in units

**Line 329**, after `float       weaponLineMost = 50;`: [Physics] fWeaponLineMostUnits: something swung is measured only with the animation's hold this near the hand; 0 = anywhere

**Line 330**, after `float       weaponLineStillSeconds = 0.15f;`: [Physics] fWeaponLineStillSeconds: and only once that hold has stayed within half a unit this long; 0 = moving or not

**Line 331**, after `float       weaponLineMove = 3;`: [Physics] fWeaponLineMoveUnits: measured again once that hold settles this far from the measured one; 0 = never

**Line 332**, after `bool        weaponLineFromMeshes = true;`: [Physics] bWeaponLineFromMeshes: something swung's far end where its drawn meshes reach, effect-shader meshes left out

**Line 333**, after `bool        physicsWeaponShape = false;`: the weapon's own shape: a hull round each of its parts, not one capsule

**Line 334**, after `int         physicsWeaponShapeMost = 12;`: parts at most, the longest first

**Line 335**, after `float       physicsWeaponShapeLeast = 3;`: units: a part shorter than this every way has none

**Line 336**, after `float       physicsWeaponShapeRadius = 0.5f;`: units: the hulls' rounding, which is part of their size

**Line 337**, after `int         physicsWeaponPartsPerFrame = 1;`: [Physics] iWeaponPartsPerFrame: hulls built a frame; 0 = all on the first

**Line 338**, after `int         physicsWeaponHullDirections = 256;`: [Physics] iWeaponHullDirections: a part's points thinned to the furthest along this many; 0 = all

**Line 339**, after `float       physicsHandLength = 12;`: the capsule along the hand, in units

**Line 340**, after `float       physicsHandRadius = 3.5f;`: and its radius

**Line 341**, after `float       physicsMostSpeed = 1400;`: units a second, at most: 20 metres a second

**Line 342**, after `float       physicsSnap = 300;`: a hand further than this from its body is there at once, in units

**Line 343**, after `bool        gunStopsAtWalls = true;`: [Physics] a gun comes back from what it'd go through

**Line 344**, after `bool        meleeStopsAtWalls = false;`: [Physics] bMeleeStopsAtWalls: and so does something swung, to its line's far end

**Line 345**, after `int         gunRayLayer = 42;`: what its rays go as: 42 is the one pathing uses

**Line 346**, after `std::vector<int> gunStopLayers{ 1, 2, 9, 10, 13, 17 };`: what stops it

**Line 347**, after `float       gunWallMargin = 2;`: units kept clear of the wall

**Line 348**, after `float       gunPushSeconds = 0.12f;`: how long it takes to come out again

**Line 349**, after `bool        bipod = false;`: [Physics] bBipod: a gun resting on something solid latches there at the gun hand's stick click

**Line 350**, after `float       bipodReach = 3;`: units: how far below the barrel's underside a surface still holds it up

**Line 351**, after `float       bipodBreak = 20;`: units: the palm this far from where the rested gun has it lets go

**Line 352**, after `float       bipodReturnSeconds = 0.2f;`: how long it takes to come back to the hand

**Line 353**, after `float       bipodRecoil = 0.1f;`: the share of the kick while it rests

**Line 354**, after `bool        meleeEnabled = true;`: [Melee] a swing lands where it touches

**Line 355**, after `bool        meleeNoNativeHit = true;`: the game's own hit frame does nothing for the player

**Line 356**, after `bool        meleeTrigger = false;`: the attack button still swings a melee weapon in the game

**Line 357**, after `std::string meleeTriggerWeapons = "fallout4.esm|0fa2f6";`: [Melee] sTriggerWeapons: melee weapons whose trigger still goes to the game (the Ripper's rev)

**Line 358**, after `bool        meleeTriggerPowerAttack = false;`: [Melee] bTriggerPowerAttack: a blow with its hand's trigger held is a power attack

**Line 359**, after `float       meleePowerAttackTrigger = 0.5f;`: [Melee] fPowerAttackTrigger: how far the trigger is pulled for it, 0 to 1

**Line 360**, after `std::string meleePowerAttackEvent = "meleeattackPowerStart";`: [Melee] sPowerAttackEvent (dev): which of the race's power attacks

**Line 361**, after `bool        meleeGunGripBash = false;`: [Melee] bGunGripBash: with a gun out, the bash button still bashes in the game

**Line 362**, after `bool        meleeAwayGripBash = false;`: [Melee] bAwayGripBash: with no weapon out, the bash button still reaches the game (and draws it)

**Line 363**, after `bool        meleeBash = true;`: [Melee] bBashSwings: the bash button still bashes, and punches, in the game

**Line 364**, after `bool        meleeLogBlock = false;`: [Melee] bLogBlock: log the action the game's aim and block step asks for, and its answer

**Line 365**, after `bool        meleeBlocks = true;`: [Melee] bBlocks: the aim button still blocks in the game with fists or a melee weapon out

**Line 366**, before `bool        raiseToBlock = false;`:

[Melee] bRaiseToBlock and its fBlock settings: a melee weapon held across in front of the face is a block (BlockLogic.h).

**Line 368**, after `float       blockYawMin = -135, blockYawMax = -40;`: fBlockYawMin/Max: the blade's way, degrees right of where the head faces

**Line 369**, after `float       blockPitchMin = -20, blockPitchMax = 20;`: fBlockPitchMin/Max: degrees up from level

**Line 370**, after `float       blockForwardMinCm = 0, blockForwardMaxCm = 60;`: fBlockForwardMinCm/MaxCm: the blade's middle in front of the eyes

**Line 371**, after `float       blockBelowCm = 40, blockAboveCm = 25, blockSideCm = 40;`: fBlockBelowCm, fBlockAboveCm, fBlockSideCm: and below, above, to the side

**Line 372**, after `float       blockMargin = 10;`: fBlockMargin: degrees and cm wider to stay raised than to raise

**Line 373**, after `float       blockHoldSeconds = 0.1f;`: fBlockHoldSeconds: held this long first

**Line 374**, after `float       blockMaxSpeed = 1.5f;`: fBlockMaxSpeed: metres a second; faster is a swing going through

**Line 375**, after `float       blockCooldownSeconds = 2;`: fBlockCooldownSeconds: no block this long after a hit that does damage (FO4VR's fBlockCooldown)

**Line 376**, after `float       blockHapticStrength = 0.6f;`: fBlockHapticStrength: a pulse in the weapon's hand as a block starts and a hit is blocked (fHapticSeconds long); 0 none

**Line 377**, after `bool        meleeFists = true;`: bare hands strike

**Line 378**, after `bool        meleeGunBash = true;`: and a gun, swung

**Line 380**, after `float       meleeSlowestMetres = 1.5f;`: metres a second at the far end, to count as a swing

**Line 381**, after `float       meleeGunBashSlowestMetres = 3;`: fGunBashSlowestMetresPerSecond: a gun's, at its muzzle

**Line 382**, after `float       meleeFastestMetres = 6;`: and for the most damage

**Line 383**, after `float       meleeDamageAtSlowest = 0.5f;`: of the game's damage

**Line 385**, after `float       meleeCooldownSeconds = 0.4f;`: before the same target can be struck again

**Line 386**, after `bool        meleeShove = false;`: [Melee] bShove: a bare hand fast into someone, no weapon drawn, staggers them (PLANCK)

**Line 388**, after `float       meleeShoveMagnitude = 0.35f;`: the game's staggerMagnitude, with iShoveStagger 0

**Line 389**, after `bool        meleePainGrunts = false;`: bPainGrunts: a shove, a hold's take and aggression's bump make the one handled grunt

**Line 390**, after `float       meleePainGruntCooldownSeconds = 2;`: fPainGruntCooldownSeconds

**Line 391**, after `std::string meleePainTopics = "219CC,SuperMutantRace:6DFC5,FeralGhoulRace:A02C4,FeralGhoulGlowingRace:A02C4";`: sPainTopics

**Line 392**, after `bool        meleeShoveStaggerMirrored = true;`: bShoveStaggerMirrored: the way's sides swapped, as the game's stagger reads it

**Line 393**, after `int         meleeShoveStagger = 2;`: iShoveStagger: the game's own stagger at this level, 1 small to 4 extra large; 0 = PLANCK's

**Line 395**, after `float       meleeShoveActionPoints = 0;`: [Melee] fShoveActionPoints: what a shove costs (PLANCK's stamina 40); 0 none

**Line 397**, after `bool        meleeImpactAtContact = true;`: tell the game where and which way it landed

**Line 398**, after `bool        meleeLimbAtContact = false;`: [Melee] bLimbAtContact: the game picks the limb along the swing, through the contact

**Line 399**, before `bool        stab = false;`:

[Melee] bStab and its settings: a thrust with a blade on sStabWeapons sticks in and holds until it's pulled out (StabLogic.h).

**Line 402**, after `"fallout4.esm|0fa2fb,dlcnukaworld.esm|01aabc";`: sStabWeapons: weapons, or keywords they carry, as plugin|id

**Line 403**, after `float       stabConeDegrees = 35;`: fStabConeDegrees: a thrust is the tip moving within this of the blade's way

**Line 404**, after `bool        stabByHilt = true;`: [Melee] bStabByHilt: or the hilt moving within it

**Line 405**, after `bool        stabLogThrusts = true;`: [Melee] bLogThrusts: each blade hit's thrust gates, and touches too slow to hit, in NGVR.log

**Line 406**, after `float       stabHiltLeastSpeed = 0.75f;`: [Melee] fStabHiltLeastMetresPerSecond: bStabByHilt judges the hilt's move only at this speed or faster

**Line 407**, after `float       stabHiltConeDegrees = 75;`: [Melee] fStabHiltConeDegrees: bStabByHilt's push is the hilt moving within this of the blade's way

**Line 408**, after `float       stabHiltMostTurn = 1.0f;`: [Melee] fStabHiltMostTurn: and the tip turning about it at most this times as fast (stab::TurnShare)

**Line 409**, after `float       stabDepth = 0.5f;`: fStabDepth: how deep it goes at most, a share of the blade's length

**Line 410**, after `float       stabDamageDepth = 0.5f;`: fStabDamageDepth: the stab's blow lands once the blade's this share of fStabDepth in; 0 at contact

**Line 411**, after `float       stabBreakUnits = 20;`: fStabBreakUnits: the hand this far from the stuck hilt pulls the blade out

**Line 412**, after `float       stabPullUnits = 0;`: fStabPullUnits: the blade holds as deep as it got until the hand's tip is this far back; 0 slides out

**Line 413**, after `bool        stabPush = false;`: bStabPush: a stab gives bSoftBody's push as a blow does

**Line 414**, after `float       stabReturnSeconds = 0.1f;`: fStabReturnSeconds: the blade back in the hand, once out, over this

**Line 415**, after `float       stabOutHapticStrength = 0.4f;`: fStabOutHapticStrength: the pulse as it comes out (fHapticSeconds long); 0 none

**Line 416**, before `bool        softBody = false;`:

[Melee] bSoftBody and its f settings: the body part a blow lands on gives and is pulled back to its animation (SoftBody.cpp, DRS's defaults).

**Line 418**, after `float       softBodySeconds = 1.5f;`: fSoftBodySeconds: how long a reaction lasts

**Line 419**, after `float       softBodySoftness = 0.1f;`: fSoftBodySoftness: how stiff the body is at the blow, 1 as animated

**Line 421**, after `float       softBodyRecoverSeconds = 0.8f;`: back to fSoftBodyMostStiffness over this

**Line 422**, after `float       softBodyMostStiffness = 0.6f;`: fSoftBodyMostStiffness: the stiffness it recovers to; DRS's 1 shook here (sbe1)

**Line 423**, after `float       softBodyBlendOut = 0.3f;`: and the controls fade out over the reaction's last this

**Line 424**, after `float       softBodyHitPush = 8.0f;`: the struck body's push, Havok units a second (one is 70 game units)

**Line 425**, after `float       softBodyNearPush = 5.5f;`: the next body's, halved for each joint after, three joints at most

**Line 426**, after `float       softBodyDamageRef = 25.0f;`: a blow of this much damage pushes as set

**Line 429**, after `float       softBodyCatchUp = 7.0f;`: how fast the bodies may catch up with the animation, Havok units a second

**Line 430**, after `float       softBodyDamping = 0.75f;`: [Melee] fSoftBodyDamping: the share of the velocity gain kept as the body softens

**Line 431**, after `float       softBodySizeWithin = 0.1f;`: only skeletons sized within this of 1 react: a ragdoll's joints are a grown-up's

**Line 432**, after `bool        softBodyFitJoints = false;`: bSoftBodyFitJoints: a sized skeleton's ragdoll joints are sized to it

**Line 433**, after `bool        touch = false;`: [Melee] bTouch: a body near a hand or the weapon is solid to them (PLANCK's active ragdoll)

**Line 434**, after `float       touchReachUnits = 30.0f;`: fTouchReachUnits: that near one of its ragdoll's bodies

**Line 435**, after `float       touchSeconds = 1.0f;`: fTouchSeconds: and solid this long after

**Line 436**, after `float       touchStiffness = 0.6f;`: fTouchStiffness: how hard it's pulled back to its animation meanwhile, 1 as animated

**Line 437**, after `bool        getUpOnGround = true;`: [Melee] bGetUpOnGround

**Line 440**, after `float       physicsPlayerRadius = 0;`: [Physics] fPlayerRadiusUnits: the player's controller's reach, 0 = the game's

**Line 441**, after `float       physicsPlayerRadiusPowerArmor = 0;`: fPlayerRadiusUnitsPowerArmor: in power armor

**Line 442**, after `std::uint32_t physicsLogForm = 0;`: log where things of this base form are, for a test

**Line 443**, after `bool        physicsHandsTraps = false;`: a hand in a trap's trigger sets it off, as you would (HIGGS's)

**Line 445**, after `float       physicsTrapReach = 2;`: units: a hand this near a trap's model bounds is in it

**Line 446**, after `bool        sightEnabled = true;`: [Sight] a laser sight on a gun

**Line 447**, after `bool        sightDrawnOnly = true;`: [Sight] bDrawnOnly: only with the weapon state drawn, not as it's drawn or put away

**Line 448**, after `bool        sightBeam = true;`: the beam as well as the dot

**Line 449**, after `float       sightRange = 3500;`: units it reaches

**Line 451**, after `float       sightBeamWidth = 0.002f;`: metres

**Line 452**, after `float       sightDotDegrees = 0.5f;`: the dot, across, as the eye sees it; with bGlow, the most it's drawn

**Line 453**, after `bool        sightGlow = true;`: the beam and the dot as light, as NVVR draws them

**Line 454**, after `bool        sightDepthTest = true;`: with bGlow: hidden behind the gun, the hands and the world, as a real one is

**Line 455**, after `bool        sightWorldEndDepth = false;`: [Sight] bWorldEndDepth: that test against the eye's depth as its world left it

**Line 456**, after `bool        sightWorldEndDepthArmorOnly = true;`: [Sight] bWorldEndDepthOnlyInArmor: that copy only in power armor

**Line 457**, after `float       sightBeamDegrees = 0.1f;`: with bGlow: the beam's bright core, across, as the eye sees it

**Line 458**, after `float       sightHaloWidth = 6.0f;`: with bGlow: the soft halo round it, as many times as wide

**Line 459**, after `float       sightDotCentimetres = 1.5f;`: with bGlow: the dot's size where it lands, so it shrinks with distance

**Line 460**, after `float       sightDotMinDegrees = 0.3f;`: with bGlow: the least it's drawn, so it doesn't vanish far off

**Line 463**, after `bool        reloadEnabled = true;`: [Reload] magazines and slides by hand

**Line 464**, after `std::string reloadWeapons = "*";`: which guns, as form ids in hex, or * for any with the parts

**Line 465**, after `std::string reloadSkipWeapons = "E5881,ccbgsfo4116-heavyflamer.esl|000809,fallout4.esm|0fd11b";`: left to the game's reload whatever else says

**Line 466**, after `std::string reloadEject = "RightA";`: the button that drops the magazine, with nothing to activate

**Line 467**, after `bool        reloadKeepCount = true;`: a gun comes back as it was put away

**Line 468**, after `bool        reloadQueuedModsWait = true;`: [Reload] bQueuedModsWait: a patch's queued change (Loads of Ammo's ammo kind) waits for the gun's load

**Line 469**, after `bool        reloadExtraRound = true;`: a chambered round takes no place in the magazine

**Line 470**, after `std::string reloadNoExtraRoundAmmo = "fallout4.esm|0c1897,fallout4.esm|01dbb7,fallout4.esm|18abdf,fallout4.esm|1025aa,fallout4.esm|0df279,fallout4.esm`: sNoExtraRoundAmmo: plugin|id, guns firing these get no extra round in the chamber (energy weapons)

**Line 471**, after `bool        reloadDryFire = true;`: the trigger on an empty gun clicks

**Line 472**, after `float       reloadTapSeconds = 0.4f;`: how long the button can be held and still eject

**Line 473**, after `bool        reloadPullOut = false;`: the eject button held frees the magazine for the other hand to pull out; let go, it drops

**Line 474**, after `bool        reloadEjectKeepsPress = true;`: bEjectKeepsPress: a press of the eject button that ejects doesn't reach the game too

**Line 475**, after `bool        reloadEjectAtEnemies = true;`: [Reload] bEjectAtEnemies: a living enemy on the game's pick isn't something to activate

**Line 476**, after `float       reloadPullReachCm = 15;`: with bPullOut: how near the loose magazine the hand takes it

**Line 477**, after `bool        reloadLoseDropped = false;`: a magazine's rounds leave the inventory with it, so a dropped one's are lost

**Line 478**, after `bool        reloadMagazineOnPlug = false;`: P-Mag is the magazine moved when WeaponMagazine holds nothing to see and P-Mag isn't under it

**Line 479**, after `bool        reloadBoltByShapeName = true;`: [Reload] bBoltByShapeName: WeaponBolt empty, the node holding only shapes named as a bolt's is the bolt

**Line 480**, after `bool        reloadMeasureAfterDraw = true;`: [Reload] bMeasureAfterDraw: a gun's parts not measured inside a draw (BeginWeaponDraw till initiateStart)

**Line 481**, after `float       reloadSlideOffShapes = 4.0f;`: [Reload] fSlideOffShapesUnits: a slide's origin this far off its shapes: reached for at their middle; 0 = its origin

**Line 482**, after `int         reloadBoltCompanions = 2;`: [Reload] iBoltCompanions: WeaponExtra parts holding only bolt shapes move with the bolt: 0 never, 1 worked by hand, 2 on the lock too

**Line 483**, after `std::string reloadBoltCompanionShapes = "bolt,charginghandle,-release,-catch,-stop";`: [Reload] sBoltCompanionShapes: shape-name words that make one; -word rules one out

**Line 484**, after `std::string reloadBoltHandleShapes = "charginghandle";`: [Reload] sBoltHandleShapes: of those, the charging handles, which stay forward on the lock

**Line 485**, after `std::string reloadMagazineWithoutPlug;`: sMagazineWithoutPlug: plugin|id, comma-separated: WeaponMagazine is a magazine to take out though the gun has no P-Mag

**Line 486**, after `std::string reloadCellWeapons = "fallout4.esm|09983b:LaserRifleMicrofusionCell:x,fallout4.esm|100ae9:PlasmaCellMagazine,fallout4.esm|05a665:LaserRifle`: plugin|id:shape[:way], comma-separated: a cell, core or drum under WeaponMagazine is the magazine, with no chamber (the user's 16, 30b Q5)

**Line 487**, after `std::string reloadGraphEvents = "dlcnukaworld.esm|007bc6:weaponFireEffect";`: sGraphEvents: plugin|id:event/event..., told to the gun's own graph after a seat by hand

**Line 488**, after `std::string reloadLogGunNode;`: [Reload] sLogGunNode: a node of the gun whose place is logged as it moves, with bLog

**Line 489**, after `std::string reloadGateShifts = "fallout4.esm|0fd11b:0/-12/9,dlccoast.esm|010b81:-6.3/-14.1/5";`: sGateShifts: plugin|id:x/y/z, where a round goes in, moved from its gate on the gun

**Line 490**, after `std::string reloadGateNearGun = "fallout4.esm|0fd11b,dlccoast.esm|010b81,fallout4.esm|0ddb7c,ccbgsfo4046-tescan.esl|000f99";`: sGateNearGun: plugin|id, a round in within fGateCm of anywhere on the gun

**Line 491**, after `std::string reloadMagazineWays = "fallout4.esm|00463f:-x,fallout4.esm|0d1eb0:z";`: sMagazineWays: plugin|id:way, comma-separated: WeaponMagazine goes in that way, not up -z

**Line 492**, after `std::string reloadGameCountWeapons;`: plugin|id, comma-separated: cell guns whose seat is counted by the game's own reload (fusion cores)

**Line 493**, before `std::string reloadAmmoModelWeapons = "fallout4.esm|14d09e,fallout4.esm|0bd56f:WeaponMagazineChild2:gun,fallout4.esm|03f6f8:WeaponMagazineChild1,fallou`:

plugin|id[:gate], comma-separated: loaded a round at a time with the ammo's own model (bSingleRounds). The user's list, made NGVR's
default on 2026-12-01 with the Prototype Railway Rifle's entry, 221235 (playtest 30c Q2).

**Line 496**, after `bool        reloadHandReloadAll = true;`: [Reload] bHandReloadAll: a gun on no list, short of a hand reload's parts, loaded as sAmmoModelWeapons' "all"

**Line 497**, after `std::string reloadHandReloadAllGates = "WeaponMagazine,WeaponMagazineChild1,WeaponMagazineChild2,WeaponExtra1";`: sHandReloadAllGates: its gate, the first it has

**Line 498**, after `bool        reloadShowGunRound = false;`: [Reload] bShowGunRound: a round in by hand shows those guns' gate again, which the game hides as it fires

**Line 499**, after `bool        reloadHideEmptyGate = true;`: [Reload] bHideEmptyGate: a sAmmoModelWeapons gun's gate hidden while it's empty

**Line 500**, after `bool        reloadQuietRounds = false;`: rounds the reload takes from or gives back to the inventory put nothing on the HUD

**Line 501**, after `float       reloadEjectSpeed = 1.5f;`: m/s: a magazine let go of the gun slides out along the well, then falls; 0 = straight down

**Line 502**, after `bool        reloadSingleRounds = false;`: sSingleWeapons are loaded a round at a time through their gate, and chambered with the lever

**Line 504**, after `std::string reloadGateNode = "WeaponExtra2";`: the loading gate: the lever-action's door

**Line 505**, after `std::string reloadLeverNode = "WeaponExtra3";`: the lever, which turns about its origin: the lever-action's guard

**Line 506**, after `std::string reloadRoundNode = "WeaponMagazineChild1";`: the round shown in the hand: the lever-action's cartridge

**Line 508**, after `std::string reloadBoltFedGateNode = "WeaponMagazine";`: where their rounds go in: the round in the chamber

**Line 509**, after `float       reloadGateCm = 6;`: how near the gate a held round goes in

**Line 510**, after `bool        reloadBreeches = false;`: sBreechWeapons open with the eject button, take a load from over the shoulder and close with a flick (NVVR's way)

**Line 511**, after `std::string reloadBreechWeapons = "fallout4.esm|0ce97d:y:100,dlcnukaworld.esm|0415b3:y:100,fallout4.esm|14831b:y:100,fallout4.esm|092217:x:55,fallout4`: plugin|id:axis:degrees

**Line 512**, after `std::string reloadBreechOpenerNode = "WeaponMagazine";`: what turns to open them: the revolvers' crane, the double-barrel's barrels

**Line 513**, after `std::string reloadBreechLoadShapes = "MoonClip,BulletCase,Bullets,SpeedLoader,ShotgunShell,FlaregunShell";`: the shapes that are the load, by parts of their names

**Line 514**, after `float       reloadBreechOpenSeconds = 0.2f;`: how long the opener takes to swing open or shut

**Line 515**, after `float       reloadBreechCm = 6;`: how near its place in the open gun a held load goes in

**Line 516**, after `float       reloadBreechHeldUnits = 4;`: a held load's middle this far ahead of the palm along its rounds, so it's in the fingers, not the fist

**Line 517**, after `bool        reloadBreechKeepsRounds = true;`: live rounds thrown out as it opens go back into the inventory; 0 = lost

**Line 518**, after `float       reloadFlickDegrees = 25;`: the gun's muzzle raised this far within fFlickSeconds closes an open breech; 0 = only the eject button closes it

**Line 520**, after `std::string reloadBreechBulletShapes = "Bullets";`: the load's live rounds' shapes, hidden when all it holds is spent; '!' rules a name out

**Line 521**, after `float       reloadBreechChamberGap = 0.3f;`: the load's shapes this near each other, in units, are one chamber; apart, separate chambers

**Line 522**, after `bool        reloadBreechChambers = false;`: separate chambers, as many as the gun holds, are loaded one a push, and only the spent come out

**Line 523**, after `float       reloadBreechEjectorSeconds = 0.3f;`: a learned ejector pushes out and back this long as the load's thrown out; 0 = not drawn

**Line 524**, after `bool        reloadWatchAmmoGate = true;`: bWatchAmmoGate: a gun on sAmmoModelWeapons is measured once its gate node is still too

**Line 525**, after `bool        reloadHammers = false;`: a single-action revolver's hammer falls with each shot and is cocked by hand before the next (with bBreeches)

**Line 526**, after `float       reloadNearEnoughCm = 20;`: [Reload] fNearEnoughCm: how near for those, fInsertCm if that's further

**Line 527**, after `std::string reloadNearEnoughWeapons = "ccbgsfo4116-heavyflamer.esl|000809,fallout4.esm|01f669,ccsbjfo4003-grenade.esl|00004b";`: [Reload] sNearEnoughWeapons: plugin|id: seated within fInsertCm from any side, bCollide or not

**Line 528**, after `std::string reloadHammerWeapons = "dlcnukaworld.esm|0415b3,fallout4.esm|0ce97d,fallout4.esm|14831b,dlcnukaworld.esm|05221e";`: plugin|id: the guns cocked by hand (the Western, the .44, the Pipe Revolver, Nuka-World's .44)

**Line 529**, after `std::string reloadHammerNode = "WeaponExtra1";`: the node the hammer turns on; a gun without it, the node holding a shape named with "Hammer"

**Line 530**, after `std::string reloadHammerTurn = "1 0 0 45";`: its fall from cocked, as sBreech's turn reads (axis, degrees), until the game's own fire animation has shown it

**Line 531**, after `float       reloadHammerReachCm = 12;`: the left grip this near the hammer's pivot takes it

**Line 532**, after `float       reloadHammerPullCm = 2;`: drawn this far back or down, it's cocked

**Line 533**, after `std::string reloadHammerSound;`: played as it's cocked, a sound form; blank = the gun's bolt home sound (sSounds, sGunSounds)

**Line 534**, after `bool        reloadHammerFlick = false;`: the gun hand's grip held and its stick flicked back thumbs a down hammer back too

**Line 535**, after `bool        reloadHammerFlickMoveStick = true;`: bHammerFlickMoveStick: that with the moving stick on the gun hand too, as left-handed

**Line 536**, after `std::string reloadCrankWeapons;`: plugin|id:node[:axis], comma-separated: guns charged by turning a crank, a turn a shot

**Line 537**, after `std::string reloadCovers = "fallout4.esm|0ff995:WeaponExtra1:80:-z,dlcnukaworld.esm|01a5be:WeaponExtra1:80:-z,fallout4.esm|0fe268:RailwayRifleLid:0:10`: sCovers: plugin|id:node:degrees:way, a cover opened while the magazine's out

**Line 538**, after `float       reloadCoverSeconds = 0.15f;`: fCoverSeconds: how long the cover takes to open or shut

**Line 539**, after `bool        reloadCoverFlickShuts = true;`: bCoverFlickShuts: and an open one shuts with a flick of the muzzle up, as a breech

**Line 540**, after `bool        reloadCoverOnEject = true;`: bCoverOnEject: a one-round gun's cover opened and shut by the eject button, its round in only while open

**Line 541**, before `std::string reloadLatches = "fallout4.esm|0e27bc:WeaponExtra2:50:-y,ccsbjfo4003-grenade.esl|000152:WeaponExtra2:50:-y";`:

sLatches: a cover the off hand turns open before the magazine comes out or goes in ("key:node:degrees:way", as sCovers)

**Line 543**, after `float       reloadLatchReachCm = 8;`: fLatchReachCm: the off grip this near the latch's hinge takes it

**Line 544**, after `bool        reloadLatchHandle = true;`: bLatchHandle: near its handle, from the hinge out, not the hinge alone

**Line 545**, after `float       reloadLatchOpenShare = 0.7f;`: fLatchOpenShare: turned this share of its way, it's open

**Line 546**, after `float       reloadCrankReachCm = 10;`: the left grip this near the crank's pivot takes it

**Line 547**, after `float       reloadCrankRadiusCm = 1.5f;`: the hand nearer the crank's axis than this doesn't turn it

**Line 548**, after `std::string reloadCrankSound;`: played for each charge, a sound form; blank = the gun's magazine in sound (sSounds, sGunSounds)

**Line 549**, after `bool        reloadCrankTellsGraph = true;`: bCrankTellsGraph: the gun's own graph told its charge (iWeaponCharge) and ReloadComplete with each charge

**Line 550**, after `bool        reloadLearnBreeches = false;`: a gun the game reloads, without a magazine or a breech known, is watched through its reload: what turns, what comes out and goes back, saved as its sBreech in NGVR-Weapons.ini

**Line 551**, after `float       reloadLearnSeconds = 6;`: how long it's watched from the reload's start

**Line 552**, after `bool        reloadWatchGameReload = false;`: dev [Reload] bWatchGameReload: the game's reload watched and its moving nodes logged, nothing learned

**Line 553**, after `float       reloadLearnTurnDegrees = 20;`: the least an opener turns

**Line 554**, after `float       reloadLearnSlideUnits = 2;`: the most an opener's origin drifts as it turns

**Line 555**, after `float       reloadLearnTravelUnits = 5;`: the least the load travels out of the gun and back

**Line 556**, after `float       reloadLeverDegrees = 45;`: how far the lever swings down

**Line 557**, after `bool        reloadWorkLever = false;`: the lever worked by the gun hand's wrist after every shot, both hands on the gun (NVVR's way)

**Line 558**, after `bool        reloadEmptyTubeCounts = true;`: bEmptyTubeCounts: with bWorkLever or bWorkBolt, a round fed into an empty gun counts at once

**Line 559**, after `float       reloadLeverWristDegrees = 50;`: the wrist's turn down for the lever's whole swing

**Line 560**, after `bool        reloadHandOnLever = false;`: the gun hand drawn going with the wrist as it works the lever, not left on the grip

**Line 561**, after `bool        reloadHandOnBolt = false;`: the left hand drawn carried with the bolt it holds, not where its controller is

**Line 562**, after `bool        reloadBoltGrabAtHandle = false;`: the grip takes a bolt at its handle's knob, measured from its shapes, not at its origin

**Line 563**, after `bool        reloadHammerThumbStill = false;`: bHammers: the gun hand's thumb held as it was before the shot while the hammer's down

**Line 564**, after `bool        reloadHammerFallsOnFire = false;`: [Reload] bHammerFallsOnFire: the gun's own shot lets the hammer fall when the count missed it

**Line 565**, after `float       reloadHammerThumbStillSeconds = 2;`: fHammerThumbStillSeconds: and this long after each shot the game's graph says

**Line 566**, after `bool        reloadHammerThumbStroke = true;`: bHammerThumbStroke: with bHammerFlick, the gun hand's thumb drawn reaching the hammer's spur and drawing it back

**Line 567**, after `float       reloadThumbReachSeconds = 0.08f, reloadThumbPullSeconds = 0.12f, reloadThumbBackSeconds = 0.15f;`: (dev) its three parts

**Line 568**, after `bool        reloadHammerHoldStill = false;`: bHammers: the gun hand's hold on the gun as before the shot, for a while after it

**Line 570**, after `bool        reloadWorkBolt = false;`: a bolt action's bolt worked by the left hand after every shot (NVVR's way)

**Line 571**, after `float       reloadBoltReachCm = 10;`: how near the bolt the left grip takes it

**Line 572**, after `bool        reloadOffTriggerWorks = false;`: the off hand's trigger takes slides and bolts, not its grip

**Line 573**, after `bool        reloadTakeWithBoltOpen = false;`: sBoltFedWeapons: a round is taken from the shoulder only with the bolt back

**Line 574**, after `float       reloadBoltLiftDegrees = 90;`: how far a bolt turns up, until the game's own animation has shown this gun's

**Line 575**, after `float       reloadBoltTravelCm = 8.9f;`: how far it comes back, likewise

**Line 576**, after `float       reloadBoltLearnSeconds = 2;`: the game's bolt writes learned only this long after a shot; 0 = any time, as before

**Line 577**, after `float       reloadBoltDropShare = 0;`: let go home, turned up no more than this share of its lift, it drops shut; 0 = it stays

**Line 578**, after `bool        reloadBoltShutCue = true;`: [Reload] bBoltShutCue: a shoulder take refused for a shut bolt is felt (a long pulse) and logged

**Line 579**, after `float       reloadBoltShutCueSeconds = 0.3f;`: [Reload] fBoltShutCueSeconds: that pulse's length

**Line 580**, after `bool        reloadMagazineInCue = true;`: [Reload] bMagazineInCue: a shoulder take refused for a magazine still in the gun, felt and logged

**Line 581**, after `bool        reloadBoltHoldsShot = true;`: bWorkBolt: the game's bolt cycle after a shot keeps its sounds and casing for the hand

**Line 582**, after `float       reloadBoltHeldSeconds = 4;`: how long after the shot that cycle is held

**Line 583**, after `std::string reloadBoltHeldSounds = "Reload,Bolt";`: parts of the names of its SoundPlay events held

**Line 584**, before `bool        reloadWorkPump = true;`:

[Reload] bWorkPump: the guns on sPumpWeapons are loaded a round at a time at their gate (sPumpGateNode, the round sPumpRoundNode)
and worked after every shot by the off hand drawing the forend (the gun's bolt node, which carries it) back fPumpTravelCm along
the barrel and pushing it home, both hands on the gun. The game's own pump after a shot (its sounds holding sPumpHeldSounds) waits
for the hand.

**Line 589**, after `std::string reloadPumpWeapons;`: plugin|id; the game has no pump gun, so mods' come from NGVR-WeaponMods

**Line 590**, after `std::string reloadPumpGateNode = "WeaponExtra1";`: where a round goes in: the SPAS-12's feed, the China Lake's latch

**Line 591**, after `std::string reloadPumpRoundNode = "WeaponMagazine";`: the round its own reload shows, all its shapes: a shell, a grenade, a cell

**Line 592**, after `float       reloadPumpTravelCm = 8;`: how far the forend comes back, the hand with it

**Line 593**, after `std::string reloadPumpHeldSounds = "Pump";`: parts of the names of the after-shot SoundPlay events held, and played as the hand pumps

**Line 594**, after `float       reloadInsertCm = 11;`: how near the well a magazine seats

**Line 595**, after `float       reloadPalm = 6;`: units along the hand from the wrist

**Line 596**, after `float       reloadHeldLiftCm = 0;`: the magazine above the palm

**Line 597**, after `bool        reloadHeldInGrip = true;`: held upright in the hand's grip, the fingers round it; 0 = the old way, on the palm

**Line 598**, after `float       reloadHeldAtMiddle = 5.0f;`: dev: a magazine whose origin is this far outside its measured box taken by the box's middle; 0 = off

**Line 599**, after `float       reloadHeldDown = 2.0f;`: with bHeldInGrip: its origin this many units below where the gun's frame would be

**Line 600**, after `float       reloadHeldForward = 0.0f;`: and this many forward

**Line 601**, after `float       reloadHeldCurl = 0.8f;`: with bHeldInGrip: the left hand's fingers at least this closed while it holds one

**Line 602**, after `bool        reloadLearnedHolds = true;`: with bHeldInGrip: a hold saved for the weapon by the adjust mode moves it from there

**Line 603**, after `bool        reloadHeldFingers = false;`: with bLearnedHolds: the holding hand's fingers take magpose's saved curls (sMagazineFingers...)

**Line 604**, after `bool        reloadLearnByHand = false;`: the adjust mode with a magazine: placed by hand, the gun hidden or tried in it, the sticks to save

**Line 605**, after `std::string reloadLearnGun = "RightB";`: bLearnByHand: the button that hides and shows the gun

**Line 606**, after `std::string reloadLearnReset = "RightA,LeftA";`: bLearnByHand: the buttons pressed together that put the hold back to none

**Line 607**, after `float       reloadLearnGrabCm = 20.0f;`: bLearnByHand: the gun's hand takes the magazine with its grip within this of it

**Line 608**, after `bool        reloadCollide = true;`: a held magazine can't go through the gun, and goes in only by the well (WellLogic.h)

**Line 609**, after `float       reloadGunRadius = 1.5f;`: with bCollide, in units: round the slide and barrel's line

**Line 610**, after `float       reloadGripRadius = 1.5f;`: round the line a seated magazine fills

**Line 611**, after `float       reloadMagazineRadius = 0.5f;`: round the held magazine's own line

**Line 612**, after `float       reloadWellCatch = 2.0f;`: how near the well's line its top is taken in, from the mouth; twice that keeps it there

**Line 613**, after `float       reloadWellAlignDegrees = 20;`: how far from the well's line it may be turned and go in; twice that once in

**Line 614**, after `float       reloadCellCatch = 0;`: sCellWeapons: the catch off the well's line in place of reloadWellCatch; 0 = that

**Line 615**, after `bool        reloadSeatClearsParts = false;`: bMeasureShapes: on a cell's gun, the parts the seated cell overlaps are left out

**Line 616**, after `bool        reloadWellMouthAtParts = false;`: bMeasureShapes: the magazine's taken in from where the parts round its seat end

**Line 617**, after `bool        reloadCellEitherEnd = false;`: sCellWeapons: a cell goes in either end first

**Line 618**, after `bool        reloadCellAnyRoll = true;`: bCellAnyRoll: a round cell is taken at the well's roll about its length

**Line 619**, after `bool        reloadWellStraightensRoll = true;`: bWellStraightensRoll: a box magazine in the well is rolled to its seat as it goes in

**Line 620**, after `bool        reloadHideMagazineCopies = true;`: bHideMagazineCopies: a copy of the magazine where it sits is hidden while it's out

**Line 621**, after `bool        reloadCellGoesInStraight = true;`: bCellGoesInStraight: a cell taken in is drawn as it sits seated at once

**Line 622**, after `bool        reloadCellFromAnySide = true;`: bCellFromAnySide: a cell near its well's line is taken in wherever it came from

**Line 623**, after `float       reloadCellAlignDegrees = 60;`: fCellAlignDegrees: a cell's reloadWellAlignDegrees; 0 = that

**Line 624**, after `std::string reloadWellMouths = "fallout4.esm|0e5881:3,ccbgsfo4116-heavyflamer.esl|000809:3,dlcnukaworld.esm|007bc6:2,ccsbjfo4003-grenade.esl|000152:3"`: sWellMouths: plugin|id:units, a gun's well taken in from that far down its line

**Line 625**, after `std::string reloadCapacities = "fallout4.esm|1025ac:1";`: sCapacities: plugin|id:n, how many a gun holds in place of the game's

**Line 626**, after `std::string reloadGateCmWeapons;`: sGateCmWeapons: plugin|id:cm, a gun's fGateCm

**Line 627**, after `float       reloadCellRoundShare = 0.1f;`: fCellRoundShare: a cell's box is round about an axis when its other widths are this share apart

**Line 628**, after `float       reloadSeatCm = 2;`: with bCollide: up the well, it seats this near home, in place of fInsertCm

**Line 629**, after `float       reloadMagazineLength = 0;`: units, its top to its bottom; 0: from its bound

**Line 630**, after `bool        reloadMeasureShapes = true;`: with bCollide: the gun's parts and the magazine as boxes from their meshes, not the capsules

**Line 631**, after `float       reloadMagazineShapeReach = 50.0f;`: [Reload] fMagazineShapeReachUnits: a shape under the magazine wholly further from its node is left out

**Line 632**, after `float       reloadCollideGap = 0.1f;`: with bMeasureShapes, units kept between the magazine and the gun's parts

**Line 633**, after `float       reloadLetGoCm = 20;`: a hand this far from where the gun holds the magazine back takes it at once

**Line 634**, after `float       reloadSlideReachCm = 20;`: how near the slide the palm takes it

**Line 635**, after `float       reloadSlideGraceSeconds = 0.4f;`: how long before reaching it the grip can have been pressed

**Line 636**, after `float       reloadSlideTravelCm = 4;`: how far the slide moves

**Line 637**, after `float       reloadRackShare = 0.9f;`: how much of that counts as right back

**Line 638**, after `float       reloadDropSeconds = 3;`: how long a dropped magazine stays

**Line 639**, after `bool        reloadDropLands = false;`: [Reload] bDropLands: a dropped magazine stops on what's under it, by a ray, and tips onto its flattest side

**Line 640**, after `float       reloadDropSettleSeconds = 0.25f;`: [Reload] fDropSettleSeconds: how long that tip takes

**Line 641**, after `float       reloadGuideCm = 50;`: ticks in the hand from this far out of the well

**Line 642**, after `float       reloadShoulderForwardCm = 10;`: where a fresh magazine is: no further forward than this from the head

**Line 643**, after `float       reloadShoulderBelowCm = 35;`: no further below

**Line 644**, after `float       reloadShoulderSideCm = 60;`: and no further to either side

**Line 645**, after `std::string reloadSounds = "C7D61,C7D62,C7D63,C7D64";`: magazine out, in, slide back, home

**Line 646**, after `std::string reloadSoundTake = "347DF";`: taking a magazine

**Line 647**, after `std::string reloadGunSounds = "463F:C7D65,C7D66,C7D67,C7D68|DF42E:C7D65,C7D66,C7D67,C7D68|14831C:B811A,B8119,B8117,B8118|DC8E7:E1F60,DDB83,,DDB84|D1EB`: each gun's own: gun:out,in,back,home|..., the gun in hex or as plugin|id

**Line 652**, after `bool        reloadLogTree = false;`: each gun's model tree into the log as it's measured

**Line 653**, after `bool        scopeLog = false;`: [Scope] bLog: a scoped gun's scope logged once as it's drawn

**Line 654**, after `std::string scopeNode = "P-Scope,P-MarksmanScope,P-Scope2";`: [Scope] sScopeNode: where the scope hangs on the gun, the first of these names the model has

**Line 655**, after `float       scopeLensWindowAspect = 1.3f;`: [Scope] fLensWindowAspect: a lens shape this much wider than tall (or taller) is a window

**Line 656**, after `float       scopeReflexReticleUnits = 40.0f;`: [Scope] fReflexReticleUnits: its own reticle further in front than this: a reflex sight, no picture

**Line 657**, after `std::string scopeLensShapes = "Glass,Lens";`: [Scope] sLensShapes: parts of a lens shape's name

**Line 658**, after `std::string scopeScreenShapes = "Screen,!Warp";`: [Scope] sScreenShapes: parts of a recon scope's screen's name, ! for a part ruled out; the picture fills it

**Line 659**, after `float       scopeScreenEyeCm = 20.0f;`: [Scope] fScreenEyeCm: an eye this far behind the screen sees the scope's magnification

**Line 660**, after `float       scopeScreenViewDegrees = 75.0f;`: [Scope] fScreenViewDegrees: the screen's picture for an eye within this of its axis

**Line 661**, after `bool        scopeScreenDepth = true;`: [Scope] bScreenDepth: the screen hidden where the eye's depth has something nearer

**Line 662**, after `float       scopeScreenDepthMargin = 0.05f;`: [Scope] fScreenDepthMargin: by more than this, in units

**Line 663**, after `bool        scopeEyepieceDepth = true;`: [Scope] bEyepieceDepth: a round eyepiece's picture hidden as bScreenDepth's screen

**Line 664**, after `float       scopeEyepieceDepthMargin = 1.5f;`: [Scope] fEyepieceDepthMargin: by more than this, in units

**Line 665**, after `float       scopeWindowDepthMargin = 0.05f;`: [Scope] fWindowDepthMargin: a window's (sEyepieces' five numbers), by more than this

**Line 666**, after `bool        scopeLensRearFace = true;`: [Scope] bLensRearFace: a lens shape's picture on its back, not its middle

**Line 667**, after `bool        targetingLock = false;`: [Scope] bTargetingLock: a targeting computer locks on while the eye looks down the gun

**Line 668**, after `float       targetingEnterDegrees = 30;`: fTargetingEnterDegrees: the muzzle this near the view's middle to start

**Line 669**, after `float       targetingLeaveDegrees = 35;`: fTargetingLeaveDegrees: and past this to stop

**Line 670**, after `float       targetingAwayDegrees = 80;`: fTargetingAwayDegrees: the barrel this near the line from the eye to the muzzle to start

**Line 671**, after `float       targetingAwayLeaveDegrees = 85;`: fTargetingAwayLeaveDegrees: and past this to stop

**Line 672**, after `bool        targetingLog = false;`: bTargetingLog: the eye down the gun and off it, and the lock's changes

**Line 673**, after `float       targetingSwitchSeconds = 0.5f;`: fTargetingSwitchSeconds: a new auto-aim actor takes the lock once it has been it this long

**Line 674**, after `std::string scopeHideNodes;`: [Scope] sHideNodes: plugin|id:name/name, a scope mod's nodes not drawn

**Line 675**, after `std::string scopeEyepieces = "dlccoast.esm|037cf3:-1.73/-13.78/5.78/1.1";`: [Scope] sEyepieces: plugin|id:x/y/z/r, a scope mod's eyepiece on its node; x/y/z/w/h a window

**Line 676**, after `std::string scopeReticleShapes = "TritiumDot,Reticle,Dot:0";`: [Scope] sReticleShapes: parts of the name of a scope's own reticle shape, drawn in the picture

**Line 677**, after `float       scopeReticleSpreadPixels = 0.5f;`: [Scope] fReticleSpreadPixels: each pixel takes the strongest of that reticle within this many

**Line 678**, after `bool        scopeGameReticle = true;`: [Scope] bGameReticle: a scope with kHasScope takes its reticle from the game's scope overlay

**Line 679**, after `int         scopeGameReticleFrame = -1;`: [Scope] iGameReticleFrame: that overlay's frame for every such scope, -1 the zoom data's

**Line 680**, after `float       scopeGameReticleAperture = 1.0f;`: [Scope] fGameReticleAperture: the share of half the overlay's height on the picture's edge

**Line 681**, after `bool        dumpGameReticles = false;`: [Debug] bDumpGameReticles: the overlay steps through its frames, each kept as a bmp

**Line 682**, after `bool        scopeRender = false;`: [Scope] bRender: a third render from a scoped gun's eyepiece, into a picture of its own

**Line 683**, after `float       scopeRenderScale = 0.3f;`: [Scope] fRenderScale: that picture's size a side, as a share of the eye's render

**Line 684**, after `float       scopeFieldDegrees = 20.0f;`: [Scope] fFieldDegrees: the angle the eyepiece is taken to fill at the eye

**Line 685**, after `float       scopeMinMagnification = 2.0f;`: [Scope] fMinMagnification: less than this, no picture (reflex and iron sights)

**Line 686**, after `bool        scopeDraw = false;`: [Scope] bDraw: the picture on the eyepiece in each eye

**Line 687**, after `bool        scopeSightedForScripts = false;`: [Scope] bSightedForScripts: Papyrus IsInIronSights true for the player while an eye looks through

**Line 688**, after `bool        stealthSolidWeapon = false;`: [Stealth] bSolidWeapon: the held weapon drawn without the game's stealth refraction

**Line 689**, after `bool        stealthSolidArms = false;`: [Stealth] bSolidArms: everything in first person drawn without it

**Line 690**, after `bool        stealthLog = false;`: [Stealth] bLog: the game turning its refraction on and off

**Line 691**, after `bool        vatsFire = false;`: [VATS] bFire: the trigger fires in VATS, as in FO4VR, rather than queueing an attack

**Line 692**, after `bool        vatsWalk = false;`: [VATS] bWalk: the stick walks while VATS's targets are picked, not while its shots play

**Line 693**, after `float       vatsWalkAPPerMetre = 3.0f;`: [VATS] fWalkAPPerMetre: with bWalk, the AP a metre walked costs; 0 = free

**Line 694**, after `bool        vatsFireCrit = true;`: [VATS] bFireCrit: with bFire, the game's critical button in VATS makes the next shot there a critical

**Line 695**, after `bool        vatsCritPrompt = true;`: [VATS] bCritPrompt: with bFireCrit and the meter full in VATS, the meter's label shows the buttons

**Line 696**, after `int         vatsCritHands = 2;`: [VATS] sCritHand: whose lower button arms the critical, 1 the on hand's, 2 the off hand's, 3 both

**Line 697**, after `bool        vatsFireFillsCrit = true;`: [VATS] bFireFillsCrit: with bFire, each shot landed on someone in VATS fills the critical meter as a VATS hit does

**Line 698**, after `bool        vatsShowHands = false;`: [VATS] bShowHands: the hands and the gun stay drawn in VATS, as in FO4VR

**Line 699**, after `bool        vatsEndAtNoAP = false;`: [VATS] bEndAtNoAP: with bFire, VATS ends when AP is 0 or below, as in FO4VR

**Line 700**, after `bool        vatsKeepUpdating = false;`: [VATS] bKeepUpdating: grab, throw, reload by hand go on in VATS, where the camera's update stops

**Line 701**, after `float       vatsShotAPMult = 0.0f;`: [VATS] fShotAPMult: AP each shot in VATS takes, times its cost; 0 = none (FO4VR's 0.75)

**Line 702**, after `bool        vatsGunPick = false;`: [VATS] bGunPick: VATS's target is the one the gun points at, as in FO4VR

**Line 703**, after `float       vatsGunPickDegrees = 5.0f;`: [VATS] fGunPickDegrees: how far outside a target's bound the gun may point and still pick it

**Line 704**, after `float       vatsGunPickRadius = 64.0f;`: [VATS] fGunPickRadius: a target's bound at most this round its middle, in units

**Line 705**, after `float       vatsGunPickEvery = 0.1f;`: [VATS] fGunPickEverySeconds: how often it looks (FO4VR's fVATSTargetUpdateSec 0.1)

**Line 706**, after `bool        vatsGunPart = false;`: [VATS] bGunPart: with bGunPick, the selected target's part is the one the gun points at

**Line 707**, after `float       vatsGunPartDelay = 0.1f;`: [VATS] fGunPartChangeSeconds: on another part this long to change

**Line 708**, after `float       vatsGunPartKeep = 0.0f;`: [VATS] fGunPartKeepDegrees: another part must be this much nearer the gun's line to take over

**Line 709**, after `float       vatsGunPartKeepShare = 0.2f;`: [VATS] fGunPartKeepShare: and nearer by this share of the selected part's angle off the line

**Line 710**, after `float       vatsGunPickDelay = 0.25f;`: [VATS] fGunPickChangeSeconds: on another this long to change (FO4VR's fVATSTargetChangeDelay 0.25)

**Line 711**, after `bool        vatsLeaveView = false;`: [VATS] bLeaveView: VATS's own camera doesn't turn or zoom the view toward the target

**Line 712**, after `bool        vatsKeepHeading = true;`: [VATS] bKeepHeading: the turn VATS gives the player toward its target is undone as it closes, so the view stays

**Line 713**, after `bool        vatsPartsOnOverlay = false;`: [VATS] bPartsOnOverlay: VATS's part boxes projected so the overlay shows them over their parts

**Line 714**, after `bool        vatsFloatChance = false;`: [VATS] bFloatChance: the selected part's box, its hit chance, hangs above the target, as FO4VR's panel

**Line 715**, after `bool        vatsFloatHideOthers = true;`: [VATS] bFloatHideOtherParts: with bFloatChance, the other parts' boxes hidden, as FO4VR has none

**Line 716**, after `float       vatsFloatUp = 45.0f;`: [VATS] fFloatUpUnits: above the target's head (FO4VR's fVATSZ:VRUI)

**Line 717**, after `float       vatsFloatScale = 0.6f;`: [VATS] fFloatScale: its size, times the piece's own (FO4VR's fVATSScale:VRUI)

**Line 718**, after `float       vatsFloatScaleFrom = 40.0f;`: [VATS] fFloatScaleFromUnits: it grows from this far (FO4VR's fDynamicScaleMinDist:VRUI)

**Line 719**, after `float       vatsFloatScalePerUnit = 0.003f;`: [VATS] fFloatScalePerUnit: by this a unit further (FO4VR's fDynamicScaleFactor:VRUI); 0 = no growth

**Line 720**, after `float       vatsFloatPartsSpread = 0.003f;`: [VATS] fFloatPartsSpread: the parts' still layout on the stage, its fraction a unit off the target's chest

**Line 721**, after `bool        vatsLog = false;`: [VATS] bLog: what NGVR changes in VATS, as it changes it

**Line 722**, after `bool        throwEnabled = false;`: [Throw] bEnabled: the equipped throwable by hand: behind the back, the pin, the swing

**Line 723**, after `float       throwStrength = 1.0f;`: [Throw] fStrength: the hand's speed times this

**Line 724**, after `float       throwMinSpeed = 0.5f, throwFullSpeed = 3.0f, throwMaxSpeed = 40.0f;`: [Throw] fMinSpeed, fFullSpeed, fMaxSpeed: metres a second

**Line 725**, after `bool        throwFromPlayer = true;`: [Throw] bFromPlayer: fStrength on the hand's speed beside the player's, the run added back as it is

**Line 726**, after `float       throwPinReachCm = 12.0f;`: [Throw] fPinReachCm: the off-hand's grab takes the pin this near the throwable

**Line 727**, after `float       throwPinPullCm = 6.0f;`: [Throw] fPinPullCm: and pulls it out this much further off

**Line 728**, after `std::string throwPinModel;`: [Throw] sPinModel: a model in the off hand once the pin's out (under meshes\), or model|box: its parts in the box; empty, none

**Line 729**, after `float       throwPinHold[6]{ 3, 0, 0, 0, 0, 0 };`: [Throw] sPinHold: its place from the off hand's palm, as sHold

**Line 730**, after `std::string throwPinSound;`: [Throw] sPinSound: plugin|id of a sound as the pin comes out; empty, none

**Line 731**, after `float       throwPinScale = 1.0f;`: [Throw] fPinScale: sPinModel's size, times its own

**Line 732**, after `std::string throwLighterModel;`: [Throw] sLighterModel: with sLitModels, a lighter in the off hand while one is held; empty, none

**Line 733**, after `float       throwLighterHold[6]{ 4, -4, -3, 0, 0, 0 };`: [Throw] sLighterHold: its place from the off hand's palm, as sHold

**Line 734**, after `float       throwLighterScale = 1.0f;`: [Throw] fLighterScale: its size, times its own

**Line 735**, after `bool        throwLighterFlameUp = true;`: [Throw] bLighterFlameUp: the lighter's flame stands up in the world, whichever way it's held

**Line 736**, after `float       throwLightReachCm = 12.0f;`: [Throw] fLightReachCm: the lighter's flame this near the rag lights it, no grab; 0 = only by the grab

**Line 737**, after `bool        throwLightAlongFlame = true;`: [Throw] bLightAlongFlame (dev): measured from anywhere along the flame, not its tip alone

**Line 738**, after `float       throwLighterFlameAt[3]{ 0, 1.5f, 7.0f };`: [Throw] sLighterFlameAt: the flame's lighting point on the lighter's model

**Line 739**, after `std::string throwPinParts = "Weapons\\Grenade\\GrenadeFrag.nif|-3,1.9,-1,-0.6,4.7,0.9;DLC04\\Weapons\\RaiderGrenades\\MIRVGrenadeFrag.nif|-3,1.9,-1,-0`: [Throw] sPinParts: model|box;...: the throwable's own pin, its parts in the box taken off it at the pull

**Line 740**, after `bool        throwPinInFingers = true;`: [Throw] bPinInFingers: a throwable's own pin goes on the middle finger's knuckle, not where it was beside the hand

**Line 741**, after `bool        throwCook = true;`: [Throw] bCook: the fuse burns from the pin, not the throw

**Line 742**, after `float       throwMinCookSeconds = 0.0f;`: [Throw] fMinCookSeconds: a shorter fuse burns this long in the hand

**Line 743**, after `float       throwCookFrom = 2;`: [Throw] fCookFrom: a fuse shorter than this starts at the throw, not at the pin

**Line 744**, after `bool        throwMinesWithoutPin = true;`: [Throw] bMinesWithoutPin: a mine comes into the hand armed, no pin; its fuse starts at the throw

**Line 745**, after `bool        throwThrownWithoutPin = true;`: [Throw] bThrownWeaponsWithoutPin: so does a knife or dart (an arrow with no timed fuse)

**Line 746**, after `float       throwKnifeHoldFromBack = 0.25f;`: [Throw] fKnifeHoldFromBack: a knife held this share of its length from its back; 0, its middle

**Line 747**, after `std::string throwKnifeHold = "-3,1,0,-90,180,0";`: [Throw] sKnifeHold: a knife's hold in place of sHold: blade up out of the fist; empty, sHold

**Line 748**, after `bool        throwArrowsAsThrown = true;`: [Throw] bArrowsFlyAsThrown: a knife, dart or stick grenade at the throw's speed, the world's gravity

**Line 749**, after `bool        throwAsObjects = true;`: [Throw] bThrownAsObjects: those three leave the hand as physics objects, as a grabbed thing does

**Line 750**, after `float       throwObjectHitSpeed = 2;`: [Throw] fObjectHitMetresPerSecond: slower than this, one that touches somebody only bounces off

**Line 751**, after `float       throwPastHandsSeconds = 0.3f;`: [Throw] fPastHandsSeconds: NGVR's hand and weapon bodies touch nothing this long from a throw

**Line 752**, after `bool        throwModelFromProjectile = true;`: [Throw] bModelFromProjectile: one whose own model draws nothing is held as its projectile's

**Line 753**, after `float       throwBack[4]{ -8, -30, 25, 40 };`: [Throw] sBack: over the shoulder: forward, below from, below to, side; cm from the headset

**Line 754**, after `bool        throwBackLevel = true;`: [Throw] bBackLevel: sBack from the head held level, not along its own axes

**Line 755**, after `bool        throwBeforeHolsters = true;`: [Throw] bBeforeHolsters: at sBack with one to take, the grip is the throw's, not [Holsters]'

**Line 756**, after `float       throwHold[6]{ 0, 0, 0, 0, 0, 0 };`: [Throw] sHold: the throwable on the hand bone: x y z units, pitch yaw roll degrees

**Line 757**, after `std::string throwHoldModels;`: [Throw] sHoldModels: model|sHold;...: a throwable's own hold in place of sHold; empty, none

**Line 758**, after `bool        throwSavedHolds = false;`: [Throw] bSavedHolds: a throwable's sThrowHold in NGVR-Weapons.ini before sHoldModels and sHold

**Line 759**, after `bool        throwSavedFingers = false;`: [Throw] bSavedFingers: a throwable's sThrowFingers in NGVR-Weapons.ini pose the holding hand

**Line 760**, after `std::string throwPinAt;`: [Throw] sPinAt: model|x,y,z;...: where on its own model the off hand takes the pin; empty, its middle

**Line 761**, after `std::string throwLitModels;`: [Throw] sLitModels: models;...: lit at the pull, its projectile's flames on it, no pin; empty, none

**Line 762**, after `bool        throwHideWeapon = true;`: [Throw] bHideWeapon: the gun hidden while the throwable's in the hand

**Line 763**, after `bool        throwFingersClose = true;`: [Throw] bFingersClose: the hand's fingers closed on the throwable it holds

**Line 764**, after `bool        throwFingersFitModel = true;`: [Throw] bFingersFitModel: they close on its own shapes' box, turned as it's held, not on its sphere

**Line 765**, after `bool        throwSetVelocity = true;`: [Throw] bSetVelocity: it leaves at the swing's speed, not the game's throw

**Line 766**, after `bool        throwKeepSpeed = true;`: [Throw] bKeepSpeed: no air drag on it till it first hits something

**Line 767**, after `bool        throwHaptics = true;`: [Throw] bHaptics

**Line 768**, after `bool        throwInVats = true;`: [Throw] bInVats: 0 = no throwable from behind the back while VATS is up

**Line 769**, after `float       throwHapticSeconds = 0.03f, throwHapticStrength = 0.6f;`: [Throw] fHapticSeconds, fHapticStrength

**Line 770**, after `bool        throwLog = false;`: [Throw] bLog

**Line 771**, after `bool        holstersEnabled = false;`: [Holsters] bEnabled: weapons put away on the body and drawn from it by hand

**Line 772**, after `bool        holstersTwo = true;`: [Holsters] sLayout=Two: the side slot (the game's holstering) and the chest (a pistol's); Body: sRightHip...

**Line 773**, after `std::string holstersSideSlot = "22, -10, -45, 18, -90, 0, 0";`: [Holsters] sSideSlot: from the eyes with the head level, the gun hand's side

**Line 774**, after `std::string holstersChestSlot = "-12, 5, -24, 11, 0, -60, 90";`: [Holsters] sChestSlot: the same, the chest across from it

**Line 775**, after `float       holstersNeckBackCm = 8.0f;`: [Holsters] fNeckBackCm: sLayout=Two's slots hang from this far behind the eyes

**Line 776**, after `bool        holstersZones = true;`: [Holsters] bZones: sLayout=Two's slots as large zones, the drawn gun pointing down, a square at each

**Line 777**, after `float       holstersZoneSideCm = 12.0f, holstersZoneTopCm = -10.0f;`: [Holsters] fZoneSideCm, fZoneTopCm (HolstersLogic.h Zones)

**Line 778**, after `float       holstersZoneChestAcrossCm = 35.0f, holstersZoneChestBottomCm = -55.0f, holstersZoneChestBackCm = -5.0f;`: fZoneChestAcrossCm, ...

**Line 779**, after `float       holstersZoneFrontCm = 20.0f;`: [Holsters] fZoneFrontCm: both zones end this far ahead of the eyes

**Line 780**, after `bool        holstersZoneDrawAtSlot = true;`: [Holsters] bZoneDrawAtSlot: with bZones, an empty hand draws only within its slot's radius

**Line 781**, after `float       holstersDownDegrees = 30.0f;`: [Holsters] fDownDegrees: with bZones, the drawn gun this far below level to go in

**Line 782**, after `float       holstersSquareCm = 3.0f;`: [Holsters] fSquareCm: with bZones, iShowSlots' square at a slot, this wide

**Line 783**, after `bool        holstersChestPistolsOnly = true;`: [Holsters] bChestPistolsOnly: only a pistol (WeaponTypePistol) goes in the chest

**Line 784**, after `bool        holstersLog = false;`: [Holsters] bLog

**Line 785**, after `std::string holstersButton = "Grip";`: [Holsters] sButton: the gun hand's button that holsters and draws: Grip, A, B or Trigger

**Line 786**, after `float       holstersRadiusCm = 12.0f;`: [Holsters] fRadiusCm: a slot's size, unless its own key gives one

**Line 787**, after `float       holstersMarginCm = 3.0f;`: [Holsters] fMarginCm: a hand in a slot stays in until this much further out

**Line 788**, after `float       holstersHapticSeconds = 0.05f;`: [Holsters] fHapticSeconds, fHapticStrength: the pulse coming into a slot that acts

**Line 790**, after `bool        holstersDrawOnEquip = true;`: [Holsters] bDrawOnEquip: a weapon taken from a slot comes out drawn

**Line 791**, after `float       holstersSideRetrySeconds = 2.0f;`: [Holsters] fSideRetrySeconds: the side's holster asked again till the game puts it away

**Line 792**, after `bool        holstersSheathe = true;`: [Holsters] bSheatheAfterHolster: the fists the unequip leaves up are put away

**Line 793**, after `bool        holstersShow = true;`: [Holsters] bShow: a holstered weapon is drawn on the body, in its slot

**Line 794**, after `int         holstersShowSlots = 0;`: [Holsters] iShowSlots: 0 none, 1 the slot the hand's in, 2 slots it's near, 3 every slot

**Line 795**, after `float       holstersShowNearCm = 20.0f;`: [Holsters] fShowNearCm: with 2, this far from a slot's edge

**Line 796**, after `float       holstersShowColor[4]{ 1.0f, 1.0f, 1.0f, 0.5f };`: [Holsters] fShowRed ... fShowAlpha: a slot's ring; its inside a quarter as strong

**Line 797**, after `float       holstersShowActColor[4]{ 0.3f, 1.0f, 0.4f, 0.9f };`: [Holsters] fShowActRed ...: the slot a press would act on

**Line 798**, after `bool        holstersShowDepthTest = true;`: [Holsters] bShowDepthTest: the hand, the gun, the body or the world in front of a slot hides it

**Line 799**, after `float       holstersCopyMostScale = 4;`: [Holsters] fCopyMostScale: a copy's size past this (or under its inverse) from its nodes' own

**Line 800**, after `bool        holstersCopyWithoutControllers = true;`: [Holsters] bCopyWithoutControllers: the shown copy made without the model's controllers (the Tesla Cannon crash)

**Line 801**, after `bool        holstersSideShowWhenAway = true;`: [Holsters] bSideShowWhenAway (dev): the side's copy shown once the game has the weapon away

**Line 802**, after `bool        holstersSideHideAtPress = true;`: [Holsters] bSideHideAtPress: the gun out of the hand, and at the side, at the press

**Line 803**, after `std::array<std::string, 5> holstersSlots{ "RLeg_Thigh, 8, 19, 11, 0, -90, 0, 0", "LLeg_Thigh, -8, 19, 11, 0, 90, 0, 180", "Chest, -10, 20, 0, 0, 0, -6`: [Holsters] sRightHip ... sLeftShoulder

**Line 804**, after `float       testThrow[4]{ 0, 0, 0, 0 };`: [Debug] sTestThrow: seconds after load, metres a second, degrees up, seconds cooked

**Line 805**, after `float       scopeReticleWidth = 0.006f;`: [Scope] fReticleWidth: the crosshair's thin line, a share of the picture's width

**Line 806**, after `float       scopeReticleColor[4]{ 0.0f, 0.0f, 0.0f, 0.9f };`: [Scope] fReticleRed, Green, Blue, Alpha

**Line 807**, after `float       scopeRimShare = 0.12f;`: [Scope] fRimShare: the darkened ring, a share of the picture's radius

**Line 808**, after `float       scopeRimDarkness = 0.85f;`: [Scope] fRimDarkness: how dark its edge gets

**Line 809**, after `float       scopeEyeRelief = 0.0f;`: [Scope] fEyeRelief: the exit pupil's distance behind the eyepiece, units; 0 = from its radius

**Line 810**, after `float       scopeExitPupil = 1.0f;`: [Scope] fExitPupil: its radius, units

**Line 811**, after `float       scopePupilEdge = 0.75f;`: [Scope] fPupilEdge: how far across its edge fades, units

**Line 812**, after `bool        scopeKeepAdaptation = true;`: [Scope] bKeepEyeAdaptation: the scope's render doesn't move the eyes' exposure

**Line 813**, after `bool        scopeFitTube = true;`: [Scope] bFitTube: a scope whose back isn't round gets the tube's ring there as its eyepiece

**Line 814**, after `bool        scopeMeasureWhenStill = true;`: [Scope] bMeasureWhenStill: a new gun model's scope measured once it's held still on the gun a few frames

**Line 815**, after `bool        scopeSkipHiddenGun = true;`: [Scope] bSkipHiddenGun: no scope or its picture while the gun's node is culled

**Line 816**, after `bool        scopeHideFirstPersonBySwitch = true;`: [Scope] bHideFirstPersonBySwitch: the game's draw-the-first-person switch off for the scope's render, no node's flags written

**Line 817**, after `float       scopeUnstickFirstPersonSeconds = 1.0f;`: [Scope] fUnstickFirstPersonSeconds: the first person's root culled this long in play with a weapon drawn is shown again; 0 = never

**Line 818**, after `float       scopeCullWindowMs = 0;`: [Debug] fScopeCullWindowMs: a test's wait inside the scope's render, with whatever it hides hidden

**Line 819**, after `bool        scopeHideFirstPersonParts = true;`: [Scope] bHideFirstPersonParts: the scope's render hides the first person's children, which the game's own pass doesn't show again

**Line 820**, after `bool        scopeHideBody = false;`: [Scope] bHideBody: the scope's render leaves out the player's body as well as the first-person gun and hands

**Line 821**, after `bool        scopeNightVision = false;`: [Scope] bNightVision: a night-vision scope's picture gets the look below in its own image-space pass

**Line 822**, after `std::string scopeNightVisionModifiers = "zd_ScopeNightVision";`: [Scope] sNightVisionModifiers: the zoom data's image-space modifiers (editor IDs) that mean night vision

**Line 823**, after `float       scopeNightVisionLook[7]{ 0.0f, 2.5f, 1.1f, 0.8f, 0.3f, 1.0f, 0.3f };`: [Scope] sNightVisionLook: saturation, brightness, contrast, tint amount, tint red, green, blue

**Line 824**, after `bool        grabEnabled = true;`: [Grab] grip picks up a loose thing near the hand

**Line 825**, after `bool        grabHeldHits = false;`: [Grab] bHeldHits: a held thing swung into someone lands a [Melee] blow

**Line 826**, after `bool        grabHeldHitsAsPunch = true;`: [Grab] bHeldHitsAsPunch: that blow made as a punch, whatever weapon's equipped

**Line 827**, after `float       grabReach = 14;`: units from the palm to the thing's surface, as near as a sphere says

**Line 828**, after `float       grabPalm = 6;`: units along the hand from the wrist

**Line 829**, after `float       grabSearchMargin = 150;`: and how much further to look for a thing's reference, since a big thing's origin is far from its surface

**Line 830**, after `float       grabMostKg = 40;`: heavier stays where it is

**Line 831**, after `float       grabMostSpeed = 1000;`: units a second, at most

**Line 832**, after `float       grabLightKg = 10;`: heavier than this follows the hand slower, in proportion

**Line 833**, after `float       grabHeavyLeast = 0.25f;`: but never slower than this share of the top speed

**Line 834**, after `bool        grabKeepUp = false;`: [Grab] bKeepUpWithPlayer: the top speed counts from the player's own movement

**Line 835**, after `bool        grabCarry = false;`: [Grab] bCarryContents: what rests on or in a held thing gets its change of speed

**Line 836**, after `float       grabCarryAbove = 12;`: units above the held thing's bounds that still count as resting on it

**Line 837**, after `float       grabCarryMostChange = 2000;`: units a second passed on in one frame, at most

**Line 838**, after `float       grabPlayerSpeedSeconds = 0;`: the player's speed is its average over this long; 0, the last frame

**Line 839**, after `bool        grabLead = false;`: [Grab] bLeadWithPlayer: the player's own velocity on top of the drive's

**Line 840**, after `float       grabLeadSpeedSeconds = 0.1f;`: [Grab] fLeadSpeedSeconds: that velocity's average over this long

**Line 841**, after `bool        grabHeavySlows = false;`: what's held slows the player, HIGGS's way

**Line 842**, after `float       grabSlowPerKg = 0.675f;`: percent of the player's speed for each kg

**Line 843**, after `float       grabSlowExponent = 1;`: the kg raised to this first

**Line 844**, after `float       grabSlowMost = 75;`: percent, at most

**Line 845**, after `float       grabSlowFade = 5;`: seconds it fades over once nothing's held

**Line 846**, after `float       grabThrowSeconds = 0.1f;`: the throw is the average velocity over this long

**Line 848**, after `bool        grabThrowLikeGrenades = true;`: bThrowLikeGrenades: a throw's scale is [Throw] fStrength, not fThrowScale

**Line 849**, after `bool        grabThrowEased = true;`: bThrowEased: and less of it below [Throw] fFullSpeed, as a grenade's

**Line 850**, after `bool        grabThrowFromPlayer = true;`: bThrowFromPlayer: on the hand's speed beside the player's, not the run's

**Line 852**, after `float       grabThrowSpinScale = 1;`: the share of its spin a thrown thing keeps (HIGGS's 0.6)

**Line 853**, after `float       grabThrowSpinMost = 0;`: m/s: its centre of mass goes round the palm no faster than this; 0, no limit (HIGGS's 5)

**Line 854**, after `float       grabBreak = 70;`: stuck further than this from the hand, in units

**Line 855**, after `bool        grabBodies = false;`: a dead body's part held by a constraint, HIGGS's way

**Line 856**, after `float       grabKnockedPullUnitsPerSecond = 120;`: [Grab] fKnockedPullUnitsPerSecond: a live ragdoll's part brought to the palm this fast; 0 = at once

**Line 857**, after `bool        grabKnockedDown = false;`: [Grab] bKnockedDown: with bBodies, a live one's too while it's knocked down

**Line 858**, after `bool        grabKnockedStaysDown = true;`: [Grab] bKnockedStaysDown: with bKnockedDown, one held doesn't get up (PLANCK)

**Line 859**, after `bool        grabStanding = false;`: [Grab] bStanding: with bBodies, a part of a living one on its feet whose body is solid ([Melee] bTouch)

**Line 860**, after `bool        grabOutOfFurniture = true;`: [Grab] bOutOfFurniture: a press on someone in furniture lets them out, the held grip takes them

**Line 861**, after `float       grabOutOfFurnitureSeconds = 1.5f;`: [Grab] fOutOfFurnitureSeconds: how long the held grip waits for them to come free

**Line 862**, after `float       grabOutOfFurnitureSettleSeconds = 0.75f;`: [Grab] fOutOfFurnitureSettleSeconds: the stretch measured from where they are till then

**Line 863**, after `bool        grabYank = false;`: [Grab] bYank: a standing one let go by a fast hand is knocked down along the pull (PLANCK)

**Line 864**, after `float       grabYankMetresPerSecond = 4;`: the hand's speed in the room past which a let-go is a yank

**Line 865**, after `float       grabYankSpeedSeconds = 0.06f;`: the hand's speed is its movement over this long

**Line 866**, after `bool        grabYankUndamped = true;`: bYankUndamped: the yank's speed from the controllers as they are, not as bHandDamping steadies them

**Line 867**, after `float       grabYankLookBackSeconds = 0.25f;`: fYankLookBackSeconds: the fastest of this long before the let-go counts

**Line 868**, after `float       grabYankAcross = 0.45f;`: the share of the hand's velocity a body takes across, up and down

**Line 871**, after `float       grabYankJointFade = 0.9f;`: times this for each joint from the part held

**Line 872**, after `int         grabYankJoints = 8;`: bodies further than this many joints take none

**Line 873**, after `float       grabYankKnock = 0;`: KnockExplosion's own push, from the player

**Line 874**, before `bool        grabFootTrip = false;`:

[Grab] bFootTrip: PLANCK's foot yank. A standing one held by one of sFootTripBones, its held point pulled more than
fFootTripUnits from where its animation has it, is knocked down, once each fFootTripCooldownSeconds, for fFootTripActionPoints.

**Line 881**, before `bool        grabStretchLetGo = true;`:

[Grab] bStretchLetGo: with bStanding, a part held (any, a foot or calf too without bFootTrip) pulled more than fStretchUnits
from where its animation has it lets go; with the hand at fStretchYankMetresPerSecond or faster (0 never) it's a yank.

**Line 886**, after `float       grabStretchWalkingUnits = 600;`: [Grab] fStretchWalkingUnits: bStretchLetGo's, while the held walk walks them

**Line 887**, after `float       grabLivingActionPoints = 0;`: [Grab] fLivingActionPoints: a second, holding a living one (PLANCK's stamina 3); 0 none

**Line 888**, after `float       grabLivingHostileActionPoints = 0;`: [Grab] fLivingHostileActionPoints: a hostile one (PLANCK's 10)

**Line 889**, before `bool        grabAggression = false;`:

[Grab] bAggression: PLANCK's aggression without lines. Seconds held add up (a shove fAggressionShoveSeconds, a knock-down
fAggressionKnockSeconds); past Low a bump now and then, past High bumps in furniture too, past Assault the game's assault alarm.

**Line 892**, after `float       grabAggressionLowSeconds = 0.5f;`: PLANCK's aggressionRequiredGrabTimeLow

**Line 893**, after `float       grabAggressionHighSeconds = 4.5f;`: aggressionRequiredGrabTimeHigh

**Line 894**, after `float       grabAggressionAssaultSeconds = 9;`: aggressionRequiredGrabTimeAssault

**Line 895**, after `float       grabAggressionMostSeconds = 20;`: aggressionMaxAccumulatedGrabTime

**Line 896**, after `float       grabAggressionForgetAfterSeconds = 10;`: aggressionStopDelay: then down a second a second

**Line 897**, after `float       grabAggressionShoveSeconds = 2.5f;`: shoveAggressionImpact

**Line 898**, after `float       grabAggressionKnockSeconds = 10;`: ragdollAggressionImpact

**Line 899**, after `bool        grabAggressionBump = true;`: PLANCK's enableBump: the game's ActionBumpedInto

**Line 900**, after `float       grabAggressionBumpEverySeconds = 2;`: aggressionBumpCooldownTime

**Line 901**, after `float       grabAggressionForgiveUnits = 1600;`: aggressionStopCombatAlarmDistance; 0 never

**Line 902**, before `bool        grabHeldWalks = false;`:

[Grab] bHeldWalks: PLANCK's grabbed-actor movement, by the game's movement planner. Its units and numbers are PLANCK's.

**Line 904**, after `float       grabHeldWalkStartUnits = 3;`: grabbedActorMovementStartThreshold

**Line 905**, after `float       grabHeldWalkStopUnits = 2;`: grabbedActorMovementStopThreshold

**Line 906**, after `float       grabHeldWalkStartUnitsTwoHanded = 6.5f;`: ...TwoHanded

**Line 908**, after `float       grabHeldWalkInfluence = 8;`: grabbedActorMovementRagdollOffsetInfluence: a second

**Line 909**, after `float       grabHeldWalkLeastUnitsPerSecond = 45;`: grabbedActorMovementZeroSpeedThreshold

**Line 910**, after `float       grabHeldWalkMostUnitsPerSecond = 300;`: NGVR's

**Line 911**, after `bool        grabHeldWalkMotionDriven = true;`: bHeldWalkMotionDriven: switched to motion-driven, as PLANCK does

**Line 912**, after `bool        grabHeldWalkNormalised = true;`: bHeldWalkNormalised: the planner's speed against the NPC's walk, run, sprint

**Line 913**, after `float       grabHeldWalkSpeedScale = 1;`: what the planner's given for a unit a second

**Line 914**, after `bool        grabHeldWalkThroughClips = true;`: bHeldWalkThroughClips: the game's start and turn clips don't take it over

**Line 915**, after `bool        grabHeldWalkTurns = true;`: bHeldWalkTurns: pulled to one side, it turns to face the pull before it walks

**Line 916**, after `float       grabHeldWalkTurnStartDegrees = 45.0f;`: fHeldWalkTurnStartDegrees: the pull this far off its facing

**Line 917**, after `float       grabHeldWalkTurnStartUnits = 12.0f;`: fHeldWalkTurnStartUnits: and this long

**Line 918**, after `float       grabHeldWalkTurnStopDegrees = 15.0f;`: fHeldWalkTurnStopDegrees: it walks again once it faces the pull this near

**Line 919**, after `float       grabHeldWalkTurnDegreesPerSecond = 180.0f;`: fHeldWalkTurnDegreesPerSecond

**Line 920**, after `float       grabBodyBreak = 40;`: and let go once the held point's further than this from the palm, for grabBreakSeconds

**Line 921**, after `float       grabBreakSeconds = 0.4f;`: for this long, and it's dropped

**Line 922**, after `float       grabLeaveSeconds = 0.3f;`: a thing let go passes through you for this long

**Line 923**, after `float       grabLeaveClearUnits = 20.0f;`: [Grab] fLeaveClearUnits: unless it's this far clear of your middle, across the floor; 0 = always

**Line 924**, after `bool        grabLeaveOverHeld = true;`: [Grab] bLeaveOverHeld: or over what a hand still holds

**Line 925**, after `bool        grabPull = true;`: a thing pointed at comes to the hand

**Line 926**, after `float       grabPullReach = 420;`: units

**Line 927**, after `float       grabPullDegrees = 6;`: how far off the line it can be

**Line 928**, after `float       grabPullRadius = 0;`: fPullRadiusUnits: or this near the line, in units, the nearest the line taken

**Line 929**, after `float       grabPullLeeway = 0;`: fPullLeewaySeconds: what was pointed at stays the one a press takes this long after

**Line 930**, after `bool        grabPullFromPalm = false;`: sPullFrom=palm: the line comes out of the palm, not along the controller

**Line 931**, after `float       grabPullPalmTilt = 0;`: fPullPalmTiltDegrees: with sPullFrom=palm, the line turned from the palm's facing toward the fingertips

**Line 932**, after `float       grabPullMostSpeed = 500;`: units a second

**Line 933**, after `float       grabPullSeconds = 2;`: and it's let go if it hasn't arrived by then

**Line 934**, after `float       grabPullArrive = 8;`: units from the palm counts as there

**Line 935**, after `bool        grabPullTimeByDistance = false;`: HIGGS's pull time from the distance (HiggsLogic.h PullSeconds), not a top speed

**Line 936**, after `float       grabPullTimeA = 0.715619f, grabPullTimeB = -0.415619f, grabPullTimeC = 0.656256f;`: its A + B e^(-C metres)

**Line 937**, after `int         grabPullMode = 1;`: 1: the pointed thing comes at the press; 2: the press locks it and a flick toward you pulls it; 3: the flick sends it flying, a press near it catches it

**Line 938**, after `float       grabFlickSpeed = 1.2f;`: metres a second toward the head, for mode 2

**Line 939**, after `float       grabFlickSeconds = 0.1f;`: over this long

**Line 940**, after `float       grabPullArc = 0.25f;`: mode 2's arc: its height as a share of the distance; 0 is the straight line

**Line 941**, after `bool        grabFlickUp = false;`: bFlickUp: a flick upward counts too, the faster of up and toward the head taken

**Line 942**, after `bool        grabFlickAway = false;`: bFlickAway: the hand's speed away from the locked thing counts too, HIGGS's direction

**Line 943**, after `bool        grabFlickUndamped = true;`: bFlickUndamped: the flick reads the controllers as they are, not as bHandDamping steadies them

**Line 944**, after `float       grabPullCatch = 63;`: fPullCatchUnits: mode 3, a press with the palm this near a flicked thing catches it

**Line 945**, after `float       grabPullCatchLeeway = 0.3f;`: fPullCatchLeewaySeconds: or a press this long before it got there

**Line 946**, after `float       grabPullCatchAfter = 1;`: fPullCatchAfterSeconds: it's left alone this long after it would have reached the hand

**Line 947**, after `float       grabPullAimSeconds = 0.2f;`: fPullAimSeconds: mode 3's velocity set each frame for this long after the flick

**Line 948**, after `float       grabPullAimTrack = 0.1f;`: fPullAimTrackSeconds: aimed at the palm as it moves for this long

**Line 949**, after `float       grabPullAimAbove = 0.7f;`: fPullAimAboveUnits: this far above the palm

**Line 950**, after `bool        grabPullCatchHeld = false;`: bPullCatchHeld: the flicking hand's grip held from the flick catches it

**Line 951**, after `float       grabPullCatchSeconds = 0.1f;`: fPullCatchSeconds: a caught thing comes the rest of the way into the hand in this long

**Line 952**, after `bool        grabPullLetKeeps = true;`: bPullLetKeepsSpeed: let go on its way, a pulled thing keeps its speed

**Line 953**, after `bool        grabPullForgetsSpeed = true;`: bPullForgetsSpeed: let go just after a pull arrives, it drops

**Line 954**, after `bool        grabGroupWholeModel = true;`: bGroupWholeModel: a taken or flicked thing's other bodies leave the player's way with it

**Line 955**, after `bool        grabPullCatchLetDrops = true;`: bPullCatchLetDrops: let go in a catch's last stretch, it drops beside the player

**Line 956**, after `bool        grabPullKeepsUp = true;`: bPullKeepsUp: a pull that isn't an arc goes at its speed beside the player

**Line 957**, after `bool        grabPullPresents = false;`: a long thing pulled turns on the way to lie along the hand's grip line

**Line 958**, after `float       grabPresentRatio = 2.0f;`: long: its longest side this many times the next

**Line 959**, after `float       grabPresentTilt = 0.0f;`: degrees the grip line leans from through the fist toward the fingers

**Line 960**, after `bool        grabSavedHolds = false;`: a thing picked up takes the hold the adjust mode saved for it (NGVR-Holds.ini)

**Line 961**, after `float       grabHoldEaseSeconds = 0.15f;`: a thing taken in reach goes over to its saved hold in this time

**Line 962**, after `bool        grabTriggerEquips = false;`: a weapon or armour held, that hand's trigger takes it and equips it

**Line 963**, after `bool        grabMouthUse = false;`: food, drink or a chem held to the mouth is used

**Line 964**, after `float       grabMouthForward = 7.0f;`: units in front of the headset, along its forward

**Line 965**, after `float       grabMouthBelow = 7.0f;`: units below it, along its up

**Line 966**, after `float       grabMouthRadius = 5.5f;`: units from there to the held thing's bounds

**Line 967**, after `float       grabMouthSeconds = 0.08f;`: held there this long

**Line 968**, after `float       grabMouthMostSpeed = 120.0f;`: units a second, and no faster, against the mouth

**Line 969**, after `bool        grabAidInjects = false;`: an injector held against the body a moment is used, and isn't drunk at the mouth

**Line 970**, after `float       grabAidSeconds = 0.5f;`: against it this long

**Line 971**, after `float       grabAidPointDegrees = 60.0f;`: its long side within this of pointing into the body part

**Line 972**, after `float       grabAidTorsoTopCm = 20.0f;`: the torso, a capsule from this far below the headset

**Line 973**, after `float       grabAidTorsoBottomCm = 100.0f;`: to this far

**Line 974**, after `float       grabAidTorsoBackCm = 14.0f;`: its line this far behind the eyes

**Line 976**, after `float       grabAidArmCm = 25.0f;`: the other forearm, a capsule this long back from its hand

**Line 978**, after `bool        grabPullSeats = false;`: a thing pulled, with no saved hold, sits in front of the palm instead of through it

**Line 979**, after `float       grabSeatUnits = 1.5f;`: how far in front of the hand's bone its near side sits, the way the palm faces

**Line 980**, after `bool        grabSeatByMesh = true;`: bSeatByMesh: that seat measured on the model's points, not its bounds' corners

**Line 981**, after `float       grabSeatSlabUnits = 4;`: fSeatSlabUnits: those points within this of the palm along the grip line; 0 = all of them

**Line 982**, after `bool        grabTakeDrawsIn = true;`: bTakeDrawsIn: a thing taken in reach comes to the palm, its nearest point fSeatUnits in front

**Line 983**, after `float       grabTakeDrawInLeast = 0.5f, grabTakeDrawInMost = 60.0f;`: fTakeDrawInLeastUnits, fTakeDrawInMostUnits: moves it's given

**Line 984**, after `bool        grabFingersClose = false;`: the holding hand's fingers close till they meet the held thing's bounds, whatever the controller says

**Line 985**, after `float       grabFingerRadius = 0.6f;`: units: how thick a finger is taken to be, half across

**Line 986**, after `float       grabFingerTip = 2.0f;`: units: how far a fingertip is past its last joint

**Line 987**, after `float       grabFingersRoundWithin = 0.2f;`: a thing whose two short sides are within this share of each other is round: a capsule, not its box

**Line 988**, after `bool        grabFingerHint = false;`: the fingers curl a little on what a press would take, with the hand slow, and just after letting go

**Line 990**, after `float       grabFingerHintMostSpeed = 0.9f;`: m/s: the hand faster than this, no hint

**Line 991**, after `float       grabFingerHintSpeedSeconds = 0.06f;`: the hand's speed is its movement over this long

**Line 992**, after `float       grabFingerHintAfterLet = 0.3f;`: seconds the hint stays after the hand lets go of what it held

**Line 993**, after `bool        grabThrownNoise = false;`: a thing let go makes a noise NPCs about can hear when it lands, as loud as it's heavy (HIGGS's)

**Line 994**, after `float       grabNoiseLeastSpeed = 3;`: m/s against what it lands on: slower is no noise

**Line 995**, after `float       grabNoiseSilentKg = 5;`: lighter lands silently

**Line 996**, after `float       grabNoiseNormalKg = 10;`: lighter is the game's normal, 50

**Line 997**, after `float       grabNoiseLoudKg = 50;`: lighter is loud, 100; this or more is very loud, 200

**Line 998**, after `float       grabLandChange = 1;`: m/s: its velocity changed this much in a frame is a landing

**Line 999**, after `float       grabLandWatchSeconds = 10;`: a thing let go is watched for landings this long

**Line 1000**, after `float       grabLandPartingSeconds = 0.05f;`: a change of way this soon after the let-go with nothing under the ray is the hand parting

**Line 1001**, after `float       grabLandEverySeconds = 0.25f;`: one landing a thing in this long at most: a box tumbling hits several frames running

**Line 1002**, after `bool        grabThrownBreaks = false;`: a thing let go that lands fast enough damages itself, and what it lands on if it's no lighter (HIGGS's)

**Line 1003**, after `float       grabBreakLeastSpeed = 5;`: m/s against what it lands on

**Line 1004**, after `float       grabBreakDamage = 1;`: to what it lands on

**Line 1005**, after `float       grabBreakSelfDamage = 1;`: to itself

**Line 1006**, before `bool        grabSmashGlass = true;`:

[Grab] bSmashGlass: a thing let go whose model is glass by name smashes as it lands fast: a sound, pieces, and it's gone.

**Line 1008**, after `bool        grabSmashPersistent = false;`: [Grab] bSmashPersistent: a master's persistent reference smashes too

**Line 1009**, after `float       grabSmashLeastSpeed = 5;`: m/s against what it lands on

**Line 1012**, after `std::string grabSmashSound = "Fallout4.esm|03285A";`: FXBulletImpactGlass

**Line 1013**, after `std::string grabSmashPieces = "Fallout4.esm|1C3598";`: VertibirdGlassExplosion: no damage

**Line 1014**, after `float       grabSmashPiecesScale = 0.2f;`: [Grab] fSmashPiecesScale: the pieces' size, of the explosion's own

**Line 1015**, after `bool        grabThrownHurts = true;`: a thing let go landing on someone hurts them where the game's own physics damage wouldn't (PLANCK's)

**Line 1016**, after `float       grabHurtLeastSpeed = 8.0f;`: m/s against them; PLANCK's 400 units a second is 5.7, raised for casual tosses (play test 6 December)

**Line 1017**, after `float       grabHurtLeastKg = 0.1f;`: Havok's kilograms: PLANCK's

**Line 1018**, after `bool        grabThrownByWeight = true;`: [Grab] bThrownByWeight: thrown damage by the game's weight and Strength, the throw costing action points

**Line 1019**, after `float       grabThrownDamagePerWeight = 2.5f;`: damage a pound at Strength 5, times Strength / 5

**Line 1020**, after `float       grabThrownPointsPerWeight = 2;`: [Grab] fThrownActionPointsPerWeight: action points a pound at Strength 5, times 5 / Strength

**Line 1021**, after `float       grabThrownWeightPerKg = 1;`: a thing the game gives no weight: its physics mass, this many pounds a kilogram

**Line 1022**, after `bool        grabThrownPushes = false;`: a thing let go landing on someone pushes the part it met, as a blow does with [Melee] bSoftBody

**Line 1023**, after `float       grabPushMomentum = 10;`: kg m/s that push as a blow of [Melee] fSoftBodyDamageRef; less, less

**Line 1024**, after `bool        grabTwoHands = false;`: a press in reach of what the other hand holds puts both hands on it, instead of changing hands

**Line 1025**, after `float       grabTwoHandsBreak = 20;`: units: the second hand that far off its place on the thing, for fBreakSeconds, comes off it

**Line 1026**, after `int         grabScanFrames = 6;`: how often to look for something in reach

**Line 1027**, after `bool        grabMarker = true;`: a dot on what a press would take

**Line 1028**, after `float       grabMarkerDegrees = 0.6f;`: across, as the eye sees it

**Line 1030**, after `bool        grabHighlight = false;`: what a press would take is lit with the game's VATS highlight

**Line 1033**, after `bool        grabStash = true;`: let go behind the shoulder and it goes into the inventory

**Line 1034**, after `float       grabStashForwardCm = -5, grabStashBelowCm = 30, grabStashSideCm = 45;`: where, from the headset

**Line 1037**, after `bool        grabHapticByMass = false;`: the pick-up pulse from the mass, HIGGS's way

**Line 1040**, after `int         grabLogEvery = 30;`: [Grab] iLogEveryFrames: the held thing's line every this many frames

**Line 1041**, after `bool        twoHand = true;`: the left grip near the barrel holds a gun with both hands

**Line 1042**, after `bool        twoHandMelee = false;`: and something swung, by its handle

**Line 1043**, after `bool        handsArmorHideOnReload = true;`: [Hands] bPowerArmorHideOnReload: those plates hidden too while the off hand holds a magazine or round

**Line 1044**, after `std::vector<std::string> handsArmorTwoHandHide{ "LArm", "RArm" };`: [Hands] sPowerArmorTwoHandHide: in power armor, the first-person shapes named these hidden while both hands hold the gun

**Line 1045**, after `bool        swungHolds = false;`: [Hands] bSwungHolds: something swung held where its sSwungHold in NGVR-Weapons.ini says

**Line 1046**, after `std::string swungHoldTwoHanded = "4.944,-2.220,4.891,90.981,-6.040,-179.070";`: [Hands] sSwungHoldTwoHanded: a two-handed one's hold, none saved

**Line 1047**, after `bool        mirrorByShape = true;`: [Hands] bMirrorByShape: left-handed, what's swung or thrown is in the hand as its right-hand hold looks in a mirror (MirrorLogic.h)

**Line 1048**, after `bool        mirrorGunFingers = true;`: [Hands] bMirrorGunFingers: left-handed, each hand's fingers on a gun are the other's right-handed, from the game's animation, mirrored

**Line 1049**, after `bool        twoHandReachBox = true;`: [Hands] bTwoHandReachBox: the grip takes hold in reach of the box round the gun too, not only of its barrel's line

**Line 1050**, after `float       twoHandMeleeLeast = 5;`: [Hands] fTwoHandMeleeLeastUnits: the off hand takes hold no nearer the main hand than this

**Line 1051**, after `hands::TwoHandSettings twoHandSettings;`: the distances in units, from the INI's metres

**Line 1052**, after `float       twoHandPalm = 6;`: the palm, ahead of the hand bone, in units

**Line 1053**, after `bool        turnsAtWrist = true;`: [Hands] bTurnsAtWrist: a drawn gun's animation hand put on its controller, and a kick and two hands on a melee weapon turn it about that wrist

**Line 1054**, after `bool        wristMoveAlongBarrel = true;`: [Hands] bWristMoveAlongBarrel: that move only along the gun's barrel

**Line 1055**, after `bool        twoHandTurnsAtGrip = true;`: [Hands] bTwoHandTurnsAtGrip: two hands turn a gun about where the fGrip keys put it on the controller

**Line 1056**, after `bool        twoHandAnimationGrip = false;`: two hands on a gun: the left hand sits where the game's animation holds the gun, with its fingers

**Line 1057**, after `bool        offHandCarries = false;`: two hands on a gun: the gun hand's grip lets go, the other hand carries it, the gun hand's free

**Line 1058**, after `float       carryRetakeReach = 10.0f;`: the gun hand takes it back within this of the gun's grip along the gun's x, either side, in units

**Line 1059**, after `float       carryRetakeRadius = 3.0f;`: and within this of that line, in units

**Line 1060**, after `float       twoHandAnimationGripMost = 15;`: and only if the animation's left hand is this near the barrel's line, in units

**Line 1061**, after `float       twoHandAnimationTurn = 0.5f;`: [Hands] fTwoHandAnimationTurn: the share of the animation's turn the hand takes there

**Line 1062**, after `float       twoHandSlide = 21.0f;`: [Hands] fTwoHandSlideMetres: that hold slides back along the barrel to the hand by up to this, in units

**Line 1063**, after `float       twoHandSlideNearest = 7.0f;`: [Hands] fTwoHandSlideNearestMetres: never nearer the gun hand's grip than this, in units

**Line 1064**, after `bool        twoHandSlideFollows = false;`: [Hands] bTwoHandSlideFollows: that slide follows the hand while held; 0 = taken once, where the hand took the barrel

**Line 1065**, after `bool        twoHandMeleeHandStays = true;`: [Hands] bTwoHandMeleeHandStays: two hands on something swung, the off hand kept where it took it

**Line 1066**, after `float       twoHandWristBackMost = 180.0f;`: [Hands] fTwoHandWristBackMostDegrees: the off hand there bent back no further from its forearm

**Line 1067**, after `float       twoHandWristInMost = 180.0f;`: [Hands] fTwoHandWristInMostDegrees: nor in, towards the palm

**Line 1068**, after `float       twoHandWristSideMost = 180.0f;`: [Hands] fTwoHandWristSideMostDegrees: nor to either side (180 = no limit, each)

**Line 1069**, after `std::string twoHandGrips = "fallout4.esm|01f669:-9.9 -6.0 6.5 -9.9 -1.0 5.0";`: [Hands] sTwoHandGrips: plugin|id:x y z[ x y z], a weapon's own place (or stretch) for the off hand, on its node

**Line 1070**, after `bool        leftHandedSwapsPlaces = true;`: [Hands] bLeftHandedSwapsPlaces: left-handed, a gun on both lists is held by the left hand at sTwoHandGrips' place, the right at sGunHandPlaces'

**Line 1071**, after `std::string gunHandPlaces;`: [Hands] sGunHandPlaces: plugin|id:x y z, where a gun's own hand holds it on its node, in place of its origin

**Line 1072**, after `bool        twoHandGripKeptInReload = true;`: [Hands] bTwoHandGripKeptInReload: and not taken while the game reloads: the hold before it's kept

**Line 1073**, after `float       twoHandHoldAfterShotSeconds = 2.5f;`: [Hands] fTwoHandHoldAfterShotSeconds: nor after a shot till the animation's hand is back (0 = off)

**Line 1074**, after `float       gunHoldMost = 0;`: [Hands] fGunHoldMostUnits: the animation's hold of the gun farther from the hand than this is passed over for the last near one; 0 off

**Line 1075**, after `float       gunHoldEaseSeconds = 0.2f;`: [Hands] fGunHoldEaseSeconds: the hand goes back over to the animation's hold in this time once it's near again

**Line 1076**, after `float       recoilPitchDegrees = 4.0f, recoilBack = 1.0f, recoilReturnSeconds = 0.07f;`: the gun's kick for a weapon of the reference size

**Line 1078**, after `float       recoilReference = 1.5f;`: the game's degrees of kick a shot that makes the gun's kick its full size

**Line 1079**, after `bool        recoilProfiles = false;`: [Hands] bRecoilProfiles: the kick scaled for the kind of gun and the hold

**Line 1082**, after `bool        aimFromMuzzle = true;`: shots leave the muzzle along the barrel (0 = the game's: from the camera at the crosshair)

**Line 1083**, after `float       muzzleAwayDegrees = 45;`: [Hands] fMuzzleAwayDegrees: a projectile node turned more than this from the gun's forward: the gun's forward for shots and the laser

**Line 1084**, after `bool        casingsPassShots = true;`: [Hands] bCasingsPassShots: spent cases on the projectile layer near the player moved to the shell casing layer after a shot

**Line 1085**, after `std::string casingNames = "casing";`: [Hands] sCasingNames: name parts, any case, that make a loose body a spent case for bCasingsPassShots

**Line 1086**, after `float       spreadScale = 1.0f;`: [Hands] fSpreadScale: the player's shots spread this share of the gun's hip-fire cone (1 the game's, 0 none)

**Line 1087**, after `bool        spreadAtSights = false;`: [Hands] bSpreadAtSights: the share is each gun's own at its sights, as the game's aimed shots have it

**Line 1088**, after `bool        placeMuzzleFlash = true;`: a shot's flash and smoke go on the gun in the hand (0 = the game's: where its animation holds the gun)

**Line 1089**, after `bool        placeBeams = false;`: the player's beams (the Gatling Laser's, the Cryolator's) start at the gun in the hand, not where its animation holds it

**Line 1090**, after `bool        turnBeams = true;`: [Hands] bTurnBeams: with placeBeams, each beam also turned onto its own line from the drawn muzzle

**Line 1091**, after `bool        placeFlames = false;`: the player's flames (the Cryolator's stream) moved, in their own update, as far and turned as the gun is from where its animation holds it

**Line 1092**, after `bool        aimFlames = true;`: [Hands] bAimFlames: a flame's own per-frame aim from the drawn muzzle, as its shot's

**Line 1093**, after `bool        weaponLightsFollow = true;`: [Hands] bWeaponLightsFollow: the held weapon's lights (the Minigun's overheat glow) shine from the drawn weapon

**Line 1094**, after `std::string weaponParticlesLocal = "fallout4.esm|0fa2f6,fallout4.esm|0e942b,fallout4.esm|0fe268,fallout4.esm|221235";`: [Hands] sWeaponParticlesLocal: these weapons' particle systems move with them, not the world

**Line 1095**, after `bool        logShots = false;`: a line for every shot, not just the first few

**Line 1097**, after `bool        firstPersonPerEye = true;`: the arms and the weapon get the eye offset too (0 = both eyes at the head: they look infinitely far)

**Line 1098**, after `bool        firstPersonInWorld = false;`: [Stereo] the arms and the weapon drawn with the world's depth, so what's in front hides them

**Line 1099**, after `bool        firstPersonOwnFrustum = true;`: [Stereo] bFirstPersonOwnFrustum: the first-person camera given each render's frustum before its cull

**Line 1100**, after `std::string keepScreenMenus;`: [Stereo] sKeepScreenMenus: while one's up, the screen target ([Pipboy] iScreenTarget) kept through the left eye's interface call

**Line 1101**, after `std::string interfaceOnceMenus;`: [Stereo] sInterfaceOnceMenus: while one's up, the interface's 3D pieces drawn in the right eye's image-space pass only

**Line 1102**, after `bool interfaceLayersOnce = false;`: [Stereo] bInterfaceLayersOnce: the interface's second call in the right eye's image-space pass only

**Line 1103**, after `std::vector<std::string> interfaceDrawLast{ "FlatScreenModel" };`: [Stereo] sInterfaceDrawLast: renderers drawn after the others of their depth in each interface call

**Line 1104**, after `bool imageSpaceTailOnce = false;`: [Stereo] bImageSpaceTailOnce: image-space effects 15 to 21 in the right eye's pass only

**Line 1105**, after `bool imageSpaceTailUnbind = true;`: [Stereo] bImageSpaceTailUnbind (dev): with it, the render targets' textures taken off as those passes would

**Line 1106**, after `bool        eyeSizedTargets = true;`: the engine's screen-sized render targets are made at the eye size, not the window's

**Line 1107**, after `int         eyeWidth = 0, eyeHeight = 0;`: that size; 0 = what the headset recommends

**Line 1108**, after `float       renderScale = 1.0f;`: multiplies the eye size (0.7 for performance, 1.3 for supersampling)

**Line 1109**, after `bool        windowVsync = false;`: keep the window's vsync while a headset is active (0 = the headset paces frames)

**Line 1110**, before `bool        handHudEnabled = true;`:

[UI]
[HandHud]: pieces of the HUD on the hands and around the head.

**Line 1113**, after `float       handHudRefresh = 0.25f;`: seconds between readings of where the HUD movie has the pieces

**Line 1114**, after `float       handHudPad = 6.0f;`: stage units added round each piece, for the glow

**Line 1115**, after `bool        handHudLeaveOutOthers = true;`: [HandHud] bLeaveOutOthers: a piece is drawn without the other pieces' elements its box takes in

**Line 1116**, after `bool        handHudFindDisplayedChild = true;`: [HandHud] bFindDisplayedChild (dev): a sizeless member gives way to the display list's child

**Line 1117**, after `bool        handHudReadOnShownChildren = true;`: [HandHud] bReadOnShownChildren: a bShownChildrenOnly piece read again as its shown children change

**Line 1118**, after `bool        handHudSkipStageCovers = true;`: [HandHud] bSkipStageCovers: an element's bounds without a part that covers the whole stage

**Line 1119**, after `bool        handHudRestLeavesOthers = true;`: [HandHud] bRestLeavesOthers (dev): sElements=*'s parts leave out the other pieces' elements

**Line 1120**, after `float       handHudUnit = 0.0005f;`: metres per stage unit, for a piece with no width of its own

**Line 1121**, after `bool        handHudFillHealth = true;`: HP's bar filled from the player's health until the game first does it

**Line 1122**, after `bool        handHudPowerArmorNormal = false;`: [HandHud] bPowerArmorAsNormal: in power armor the HUD as outside it

**Line 1123**, after `std::vector<std::string> handHudPowerArmorShow;`: [HandHud] sPowerArmorShow: the HUD's elements kept showing in power armor

**Line 1124**, after `bool        handHudPowerArmorShowInPipboy = true;`: [HandHud] bPowerArmorShowInPipboy: and while the Pip-Boy is up (0 = left to the game then)

**Line 1125**, after `bool        handHudFusionCore = false;`: [HandHud] bFusionCoreMeter: with bPowerArmorAsNormal, a fusion core meter and count in power armor

**Line 1126**, after `bool        handHudFusionCoreInPipboy = true;`: [HandHud] bFusionCoreInPipboy: that meter kept while the Pip-Boy is up

**Line 1127**, after `std::string handHudFusionCoreLabel = "FC";`: [HandHud] sFusionCoreLabel: its label, before the count

**Line 1128**, after `float       handHudFusionCoreOffset[2]{ -150, -46 };`: [HandHud] sFusionCoreOffset: its place from the AP meter's, stage units

**Line 1129**, after `bool        handHudGlance = false;`: pieces on a hand show only while it's turned towards the eyes

**Line 1130**, after `bool        handHudFaceEyes = true;`: [HandHud] bFaceEyes: sOn=body and lag pieces turned to face the eyes

**Line 1135**, after `std::vector<std::string> elements;`: display objects under the movie's root

**Line 1136**, after `std::string menu = "HUDMenu";`: the menu whose movie has them

**Line 1137**, after `std::string withMenu;`: a menu that must be open too, or the piece cuts nothing; empty: none

**Line 1138**, after `std::string on = "left";`: left, right, head, target (beside what you'd activate), hide, or overlay (stays with the rest)

**Line 1139**, after `std::string shownBy;`: an element whose showing the piece follows: only while it shows, or with ! first only while it doesn't

**Line 1140**, after `std::vector<std::string> alwaysOn;`: of these elements, the ones kept showing when the game would fade them out

**Line 1141**, after `float mount[6]{};`: x y z metres, pitch yaw roll degrees

**Line 1142**, after `float width = 0;`: metres across; 0 goes by metres per unit

**Line 1143**, after `float metresPerUnit = 0;`: 0: [HandHud] fMetresPerUnit

**Line 1145**, after `float pad = -1;`: stage units; below 0: [HandHud] fPadUnits

**Line 1146**, after `float region[4]{};`: fractions of the screen, when no element is found

**Line 1147**, after `bool  inGeneralMode = true;`: [Workshop] bTwoModes: drawn in General (and Carry) too; 0: in Spawn only

**Line 1148**, after `std::vector<std::string> hideWith;`: sHideWith: while one of these menus is open, the piece's elements are faded out (the HUD's pieces)

**Line 1149**, after `bool  shownChildrenOnly = false;`: bShownChildrenOnly: an element measured by its children that show, not its hidden ones

**Line 1150**, after `bool  cutsWhenCovered = false;`: bCutsWhenCovered: a HUD piece that cuts under sCoveringMenus too, only what of it shows

**Line 1151**, after `bool  rest = false;`: sElements=*: every element of its menu no other piece names, each that shows where it sits

**Line 1152**, after `std::vector<std::string> leaveOnOverlay;`: sLeaveOnOverlay: with sElements=*, elements it leaves on the overlay

**Line 1153**, after `float stageMove[2]{};`: sStageMove: stage units its elements are moved by in their movie, out of another piece's box

**Line 1154**, after `std::vector<std::string> stageHide;`: sStageHide: elements hidden while those are moved (FallUI's shadow of the prompt, which stays put)

**Line 1157**, after `std::string handHudEnemyName{ "TopCenterGroup_mc.EnemyHealthMeter_mc.DisplayText_tf" };`: [HandHud] sEnemyNameElement: the text field with the enemy's name

**Line 1158**, after `float       handHudEnemyUp = 45.0f;`: [HandHud] fEnemyUpUnits: sOn=enemy pieces this far above its head (FO4VR's fEnemyHealthZ:VRUI)

**Line 1159**, after `float       handHudEnemyScale = 0.6f;`: [HandHud] fEnemyScale: their size, times the piece's own (FO4VR's fEnemyHealthScale:VRUI)

**Line 1160**, after `float       handHudEnemyScaleFrom = 40.0f;`: [HandHud] fEnemyScaleFromUnits (FO4VR's fDynamicScaleMinDist:VRUI)

**Line 1161**, after `float       handHudEnemyScalePerUnit = 0.003f;`: [HandHud] fEnemyScalePerUnit (FO4VR's fDynamicScaleFactor:VRUI); 0 = no growth

**Line 1162**, after `bool        handHudLog = false;`: [HandHud] bLog: the enemy bar's place once a second, each piece's parts and elements as they change

**Line 1163**, after `bool        handHudEnemyGameChoice = false;`: [HandHud] bEnemyGameChoice: the bar's actor is the game's own choice (VATS, auto-aim, pick), as FO4VR; 0 = by gaze

**Line 1164**, after `float       handHudEnemyAboveVats = 0.3f;`: [HandHud] fEnemyAboveVatsMetres: in VATS, raised this much more (times its size), over VATS's box

**Line 1165**, after `float       handHudTargetMove = 0.75f;`: [HandHud] metres the pick moves from a target piece's place before the piece follows it

**Line 1166**, after `bool        handHudTargetTilt = true;`: [HandHud] a target piece leans to face the eyes, not only turns

**Line 1167**, after `std::vector<std::string> handHudHideWithMenus;`: [HandHud] sHideWithMenus: while one of these is open, the HUD's pieces' elements are faded out

**Line 1168**, after `std::vector<std::string> handHudCovering{ "WorkshopMenu" };`: [HandHud] menus drawn over the HUD's places: while one's open, the HUD's pieces cut nothing

**Line 1169**, after `float       handHudTargetNearest = 0.5f;`: [HandHud] metres from the eyes a target piece comes no nearer than

**Line 1170**, after `float       handHudTargetMinDegrees = 16.0f;`: [HandHud] fTargetMinDegrees: a target piece far off grows to this many degrees across; 0 off

**Line 1171**, after `bool        handHudOneBodyYaw = true;`: [HandHud] bOneBodyYaw: sOn=body pieces share one body heading, kept whether or not one shows

**Line 1172**, after `float       handHudTargetSettle = 0.2f;`: [HandHud] fTargetSettleSeconds: a target piece moves once the pick has stayed by its new point this long

**Line 1173**, after `bool        handHudTargetMovesWithRef = true;`: [HandHud] bTargetMovesWithRef: a target piece leaves at once when the game's pick is on another reference

**Line 1174**, after `float       handHudTargetNewList = 0.25f;`: [HandHud] fTargetNewListSeconds: then the longest wait for the game's list to close

**Line 1175**, after `bool        handHudTargetOnlyWhilePicked = true;`: [HandHud] bTargetOnlyWhilePicked: a target piece moves only while the pick's on something, within reach

**Line 1176**, after `bool        pickFromHeadsetRoot = true;`: [Activate] bPickFromHeadsetRoot: the pick's line from the root as the headset placed it

**Line 1177**, after `float       pickSmoothSnap = 50.0f;`: [Activate] fSmoothSnapUnits: a pick start that jumps further than this isn't eased; 0 always eased

**Line 1178**, after `bool        handHudTargetOnPickLine = true;`: [HandHud] bTargetOnPickLine: a target piece's ray along the game's pick's eased line

**Line 1179**, after `float       handHudTargetReach = -1;`: [HandHud] fTargetReachUnits: that reach; -1 the game's fActivatePickLength

**Line 1180**, after `int         handHudTargetLayer = -1;`: [HandHud] iTargetLayer: the collision layer the target piece's ray goes as; -1 the game's pick's group word, as before

**Line 1181**, after `bool        hudInEyes = true;`: the game's HUD layers composited onto each eye as a fixed overlay

**Line 1183**, after `std::vector<std::string> modelLayerMenus;`: [UI] while one of these menus is open, modelLayer goes over the first HUD layer's copy

**Line 1184**, after `int         modelLayer = 25;`: [UI] the render target the game draws menus' 3D models into, for the flat screen only

**Line 1186**, after `std::vector<std::string> inspectLayerMenus;`: [UI] sInspectLayerMenus: while one is open, inspectLayer goes over the menus' layer the panel shows, where it isn't black

**Line 1187**, after `std::vector<int> inspectLayerOf;`: [UI] sInspectLayerMenus' "Menu:target": that menu's own target, -1 for inspectLayer; one per name above

**Line 1188**, after `bool        inspectUnderMenus = true;`: [UI] bInspectUnderMenus: the inspected item goes under the menus, not over them

**Line 1189**, after `int         inspectLayer = 25;`: [UI] iInspectLayer: the render target the game draws an inspected item into, for the flat screen only

**Line 1190**, after `bool        inspectLayerOtherDrawn = true;`: [UI] bInspectLayerOtherDrawn (dev): with bInspectLayerWhenDrawn, another listed target drawn this frame

**Line 1191**, after `bool        inspectOtherOver = true;`: [UI] bInspectOtherOver (dev): the item from that other target over the menus' layer, whatever bInspectUnderMenus

**Line 1192**, after `bool        inspectNoGameCopy = true;`: [UI] bInspectNoGameCopy: the game's copy of that item into the menus' layer skipped, the item under it

**Line 1193**, after `bool        inspectLayerWhenDrawn = false;`: [UI] bInspectLayerWhenDrawn: only on frames the game drew into that target

**Line 1194**, after `bool        consoleFromScreen = false;`: [UI] bConsoleFromScreen: the console's part of the flat screen goes over the menus' layer

**Line 1195**, after `float       consoleRegion[4]{ 0.0f, 0.58f, 1.0f, 0.42f };`: [UI] sConsoleRegion: x y w h fractions of both   // [UI] x y w h fractions of both: the part of modelLayer that goes over

**Line 1196**, after `bool        consoleNoWorld = false;`: [UI] bConsoleNoWorld: of that part, only what differs from the world before the UI (the lines, the HUD) goes over

**Line 1197**, after `float       consoleShade = 0.5f;`: [UI] fConsoleShade: with it, the share of the world the console's backdrop leaves (measured 0.5 on 1.11.240)

**Line 1198**, after `bool        consoleAnyShade = false;`: [UI] bConsoleAnyShade: any even darkening from fConsoleShade to none is the backdrop's (its soft top edge)

**Line 1199**, after `bool        consoleSmallPanel = false;`: [UI] bConsoleSmallPanel: with only the console up, the panel is its part alone, the world round it

**Line 1200**, after `std::string smallPanelMenus;`: [UI] sSmallPanelMenus: "Menu:x,y,w,h;...", a menu alone on the panel shows that part alone

**Line 1201**, after `bool        smallPanelFits = true;`: [UI] bSmallPanelFits: a MessageBoxMenu's part grows to hold what of it shows

**Line 1202**, after `float       smallPanelFitMargin = 0.01f;`: [UI] fSmallPanelFitMargin: round that, a fraction of the screen

**Line 1203**, after `std::vector<std::string> ownImageMenus{ "MessageBoxMenu" };`: [UI] sOwnImageMenus: on the small panel, a menu's own turn of the menus' layer, alone

**Line 1204**, after `int ownImageHoldFrames = 2;`: [UI] iOwnImageHoldFrames: frames in a row a menu's own picture is kept over a draw cut short

**Line 1205**, after `bool        panelOnlyForInput = false;`: [UI] bPanelOnlyForInput: an unlisted menu that takes no input stays on the overlay

**Line 1206**, after `std::string inputMenus;`: [UI] sInputMenus: menus counted as taking input whatever their flags

**Line 1207**, after `std::string hiddenHints;`: [Prompts] sHiddenHints: button hints hidden, by menu and path

**Line 1208**, after `std::string noBackdropMenus = "DialogueMenu";`: menus that keep the world behind them clear of the panel's backdrop

**Line 1209**, after `std::string closeMenus;`: [UI] sCloseMenus: game menus closed as they open

**Line 1210**, after `std::string wholePictureMenus = "LevelUpMenu,PlayBinkMenu";`: [UI] sWholePictureMenus: drawn into the game's picture, not iMenuLayer

**Line 1211**, after `bool        noMenuBlur = true;`: the world stays sharp behind menus

**Line 1212**, after `bool        benchQuickExit = true;`: [UI] bBenchQuickExit: a bench left while the game still sits you at it closes at once (BenchExit.cpp)

**Line 1213**, after `bool        benchQuickStand = true;`: [UI] bBenchQuickStand: a bench's way out ended as its menu closes (Camera.cpp QuickStand)

**Line 1214**, after `bool        benchKeepPlace = true;`: [UI] bBenchKeepPlace: the view stays where you stood at a workbench, the player put back after (Camera.cpp)

**Line 1215**, after `bool        noTestCard = true;`: [UI] bNoTestCard: no loading screen's grid over the world while the Pause menu is open (Panel.cpp)

**Line 1216**, after `bool        hideCrosshair = true;`: the game's crosshair off (its own bCrosshairEnabled): the gun and the laser are the aim

**Line 1217**, after `bool        hideCrosshairElement = true;`: bHideCrosshairElement: with bHideCrosshair, the crosshair's picture (CrosshairBase_mc) faded out too

**Line 1218**, after `std::vector<std::string> hideHudElements{ "RightMeters_mc.FlashLightWidget_mc" };`: sHideHudElements: the HUD movie's elements faded out

**Line 1219**, after `std::string weaponKeywords = "fallout4.esm|05a665+fallout4.esm|0b2bee,dlcnukaworld.esm|01a5be-dlcnukaworld.esm|042c62,dlcnukaworld.esm|01a5be+fallout4`: [Game] sWeaponKeywords: weapon+keyword (given) or weapon-keyword (taken), plugin|id, as the data loads

**Line 1220**, after `bool        skipFeaturedItems = false;`: [UI] bSkipFeaturedItems: no paused inspect screen when a legendary item is first picked up

**Line 1221**, after `std::string featuredKeep = "BOOK,MISC";`: [UI] sFeaturedKeep: with the skip, base forms of these types that carry the keyword keep their screen

**Line 1222**, after `bool        workshopNoObjectLimit = true;`: settlements have no object limit: the budget always reads empty

**Line 1223**, after `bool        workshopLog = false;`: log workshop mode, what's placed and the budget meter, for tests

**Line 1224**, after `bool        workshopGridSnap = false;`: the game's bWorkshopEnableGridBasedSnapping:Workshop

**Line 1225**, after `bool        workshopOutlines = true;`: the game's bWorkshopShaderOutlineByDefault:Workshop

**Line 1226**, after `bool        workshopObjectSnap = true;`: things snap to each other's snap points, as the game does

**Line 1227**, after `bool        workshopGroundSnap = true;`: things drop to the ground under where they're held, as the game does

**Line 1228**, after `bool        workshopStickBrowses = false;`: [Workshop] bStickBrowses: in workshop mode the turning stick is the menu's d-pad

**Line 1229**, after `bool        workshopStickRotates = false;`: the turning stick's x rotates what's held, as the game's triggers do, instead of turning

**Line 1230**, after `bool        workshopStickRotatesReversed = false;`: stick right works the left trigger's rotate instead: clockwise seen from above

**Line 1231**, after `int         workshopPointer = -1;`: sPointer: what workshop mode points with, 1 right, 0 left, -1 the head (the game's own)

**Line 1232**, after `bool        workshopPointerSwaps = true;`: bPointerSwaps: left-handed, the other hand

**Line 1233**, after `int         workshopPointerHand = -1;`: the hand it is then (Config.cpp's Placed)

**Line 1234**, after `bool        workshopFacingPointer = true;`: [Workshop] sFacing=pointer: with sPointer a hand, what's held faces by its line's heading, not the head's

**Line 1235**, after `float       workshopSmoothSeconds = 0;`: [Workshop] fSmoothSeconds: the hand's pointing line averaged over this long; 0 = not

**Line 1236**, after `float       workshopSmoothResetUnits = 6;`: [Workshop] fSmoothResetUnits: a held point moved further than this in a frame starts it again

**Line 1237**, after `bool        workshopTriggerAccepts = false;`: [Workshop] bTriggerAccepts: the pointing hand's trigger is the pad's A in workshop mode

**Line 1238**, after `bool        workshopLaserTriggerClicks = true;`: [Workshop] bLaserTriggerClicks: not while its laser is on a menu's panel

**Line 1239**, after `bool        workshopLeaveHoldKeepsButton = true;`: [Workshop] bLeaveHoldKeepsButton: a press begun in workshop mode stays its own till let go

**Line 1240**, after `bool        workshopHoldToEnterOverLoot = true;`: [Workshop] bHoldToEnterOverLoot: bHoldToEnter's gate with a container's loot list up too

**Line 1241**, after `float       workshopRotateSpeed = 0;`: [Workshop] fRotateSpeed: degrees a second at full stick; 0 = the game's own, by its triggers

**Line 1242**, after `float       workshopRotateFineSpeed = 15;`: [Workshop] fRotateFineSpeed: the same with bRotateFine on

**Line 1243**, after `bool        workshopRotateFine = false;`: [Workshop] bRotateFine: the fine speed; the quick menu's Workshop section switches it

**Line 1244**, after `bool        workshopStickPushPull = false;`: [Workshop] bStickPushPull: the stick's y sends what's held away and brings it back

**Line 1245**, after `float       workshopPushPullSpeed = 200;`: [Workshop] fPushPullSpeed: units a second at full stick

**Line 1246**, after `bool        workshopPushAlongGround = false;`: [Workshop] bPushAlongGround: a refused push moves what's held along the ground

**Line 1247**, after `bool        workshopStepsAsTasks = false;`: [Workshop] bStepsAsTasks: the stick's steps and the nudge run as F4SE tasks, off the camera's update

**Line 1248**, after `bool        workshopGripMoveStick = false;`: [Workshop] bGripMoveStick: the pointing grip gives the moving stick to what's held

**Line 1249**, after `float       workshopSnapRadiusScale = 1;`: [Workshop] fSnapRadiusScale: the game's snap search radius times this, FO4VR's 2.5

**Line 1250**, after `float       workshopPickReach = 0;`: [Workshop] fPickReach: how far, in units, workshop mode picks a thing to move; 0 = the game's 600

**Line 1251**, after `bool        workshopHaptics = false;`: [Workshop] bHaptics: a tick in the pointing hand when what's pointed at changes, on a snap, on placing

**Line 1252**, after `float       workshopHapticSeconds = 0.01f;`: [Workshop] fHapticSeconds

**Line 1253**, after `float       workshopHapticStrength = 0.3f;`: [Workshop] fHapticStrength

**Line 1255**, after `bool        workshopOffHandBack = false;`: [Workshop] bOffHandBack: the off hand's upper face button puts back what's held (a tap) or leaves (a hold)

**Line 1256**, after `bool        lockpickReleaseTurn = true;`: [Lockpick] bReleaseTurn: the game's TurnLock with 0 as bVR's turn stops

**Line 1257**, after `bool        workshopHoldToEnter = false;`: [Workshop] bHoldToEnter: in play near a workshop, holding the off hand's upper button enters it

**Line 1258**, after `float       workshopEnterHoldSeconds = 0.5f;`: [Workshop] fEnterHoldSeconds: how long

**Line 1259**, after `float       workshopLeaveHoldSeconds = 0.5f;`: [Workshop] fLeaveHoldSeconds: how long bOffHandBack's button is held to leave

**Line 1260**, after `bool        workshopPlaceOnPointing = false;`: [Workshop] bPlaceOnPointingTrigger: with bTwoModes, Spawn and Carry place on the pointing hand's trigger

**Line 1261**, after `bool        workshopOffTriggerWires = true;`: [Workshop] bOffTriggerWires: with bTwoModes the off hand's trigger is the pad's Y, Attach Wire

**Line 1262**, after `int         workshopSupplyLineControl = 1;`: [Workshop] sSupplyLineControl: with bTwoModes the control that's the pad's RB, a SupplyControl

**Line 1263**, after `bool        patchesEnabled = true;`: [Patches] bEnabled: what other plugins' compatibility patches give (api/NGVR_API.h) is used

**Line 1264**, after `std::string patchesIgnore;`: [Patches] sIgnore: patches by name, comma-separated, whose entries and values aren't used

**Line 1265**, after `bool        workshopTwoModes = false;`: [Workshop] bTwoModes: General and Spawn, the off hand's upper button between them (WorkshopLogic.h)

**Line 1266**, after `int         workshopGeneralTapA = 1;`: [Workshop] sGeneralTapA: a tap of the pointing hand's A in General, a PointedAction (1 scrap)

**Line 1267**, after `int         workshopGeneralHoldA = 2;`: [Workshop] sGeneralHoldA: the same held fGeneralHoldSeconds (2 store)

**Line 1268**, after `float       workshopGeneralHoldSeconds = 0.5f;`: [Workshop] fGeneralHoldSeconds

**Line 1270**, after `float       workshopBuildTimescale = 0;`: [Workshop] fBuildTimescale: the game's clock while in workshop mode; 0 = as it is   // [Workshop] fMoveSpeed: the move mode's left stick, units a second at full; 0 = the game's own   // [Workshop] bOffGripRaises: in the game's move mode the other hand's grip is the pad's LB

**Line 1271**, after `float       workshopLogItemSeconds = 0.5f;`: [Workshop] fLogItemSeconds: how often bLog's line on the held item; 0 = every frame

**Line 1272**, after `bool        workshopPlaceInRed = false;`: things go down where the game shows them red, for the reasons below

**Line 1273**, after `std::string workshopPlaceInRedReasons = "Floating,Intersecting,Unsupported,MustSnap,RadiusOverlap";`: sPlaceInRedReasons

**Line 1274**, after `std::uint32_t workshopPlaceInRedMask = 0;`: the same as bits, bit N for placement status N (WorkshopLogic.h)

**Line 1275**, after `bool        workshopNudge = false;`: [Workshop] bNudge: what's held stays where it is, moved and turned only by nudges

**Line 1276**, after `std::string workshopNudgeSteps = "1,5,10,25,50";`: [Workshop] sNudgeSteps: a move's lengths to choose from, in units

**Line 1277**, after `std::string workshopNudgeTurnSteps = "1,5,15,45,90";`: [Workshop] sNudgeTurnSteps: a turn's sizes to choose from, in degrees

**Line 1278**, after `int         workshopNudgeStep = 2;`: [Workshop] iNudgeStep: which of sNudgeSteps a move takes, from 0

**Line 1279**, after `int         workshopNudgeTurnStep = 2;`: [Workshop] iNudgeTurnStep: which of sNudgeTurnSteps a turn takes, from 0

**Line 1280**, after `std::string workshopNudgeFrame = "World";`: [Workshop] sNudgeFrame: which way X, Y and Z point: World, Player or Object

**Line 1281**, after `bool        workshopNudgeStopsSnaps = true;`: [Workshop] bNudgeStopsSnaps: ground, object and grid snap off while nudging

**Line 1282**, after `bool        workshopNudgeOffPlaces = true;`: [Workshop] bNudgeOffPlaces: nudge mode turned off with something held puts it down where it is

**Line 1283**, after `bool        workshopNudgeBLeaves = true;`: [Workshop] bNudgeBLeaves: in nudge mode the on hand's B switches it off, not the game's B

**Line 1284**, after `bool        workshopNudgeOnClosesWheel = true;`: [Workshop] bNudgeOnClosesWheel: switching nudge mode on shuts the quick menu

**Line 1285**, after `bool        workshopNudgeNew = false;`: [Workshop] bNudgeNew: the build menu's new things are nudged too, not only placed ones

**Line 1286**, after `bool        workshopNudgeCarried = true;`: [Workshop] bNudgeCarried: with bTwoModes, anything taken in Carry is nudged, linked or not

**Line 1287**, after `bool        workshopNudgeWheel = true;`: [Workshop] bNudgeWheel: the quick menu opens at its Nudge section as something's taken

**Line 1288**, after `std::string workshopNudgeButtons{ workshop::kNudgeButtonsDefault };`: [Workshop] sNudgeButtons: that section's buttons, in order

**Line 1289**, after `std::string workshopNudgeRingButtons = "frame";`: [Workshop] sNudgeRingButtons: of those, the ones on the middle ring beside the sections

**Line 1290**, after `float       workshopNudgeAxisMetres = 0.5f;`: [Workshop] fNudgeAxisMetres: the X, Y and Z beams' length while nudging; 0, none

**Line 1291**, after `float       workshopNudgeAxisWidthDegrees = 0.3f;`: [Workshop] fNudgeAxisWidthDegrees: their width, as an angle from the eye

**Line 1292**, after `bool        workshopPointerBeam = false;`: [Workshop] bPointerBeam: a beam along the pointing hand's line in workshop mode

**Line 1293**, after `bool        workshopPointerBeamOffInQuick = true;`: [Workshop] bPointerBeamOffInQuick: no beam while the quick menu (the wheel) is open

**Line 1294**, after `bool        workshopNudgeBox = false;`: [Workshop] bNudgeBox: while nudge mode is on, a box by the pointing hand says so

**Line 1295**, after `float       workshopNudgeBoxMount[6]{ 0, 0.14f, 0.0f, -60, 0, 0 };`: [Workshop] sNudgeBoxMount: where on the pointing hand, as sMount

**Line 1296**, after `float       workshopNudgeBoxWidth = 0.12f;`: [Workshop] fNudgeBoxWidth: metres

**Line 1297**, after `float       workshopNudgeBoxHeight = 0.036f;`: [Workshop] fNudgeBoxHeight: metres

**Line 1298**, after `bool        workshopPointerBeamAtHand = false;`: [Workshop] bPointerBeamAtHand: that beam from the hand as it is now

**Line 1299**, after `float       workshopPointerBeamUnits = 2000.0f;`: [Workshop] fPointerBeamUnits: how far it reaches with nothing held

**Line 1300**, after `float       workshopPointerBeamWidth = 0.004f;`: [Workshop] fPointerBeamWidth: in metres

**Line 1301**, after `bool        workshopPointerBeamDepth = false;`: [Workshop] bPointerBeamDepth: hidden behind what's nearer, as the laser sight

**Line 1302**, after `float       workshopPointerBeamDotDegrees = 0.6f;`: [Workshop] fPointerBeamDotDegrees: the dot at its end, as an angle from the eye

**Line 1303**, after `float       workshopPointerBeamColour[4]{ 1.0f, 0.75f, 0.2f, 0.85f };`: [Workshop] sPointerBeamColour: r, g, b, a

**Line 1304**, after `bool        workshopPalette = false;`: [Workshop] bPalette: a column of the switches on the off hand in workshop mode, poked with the other hand

**Line 1305**, after `std::string workshopPaletteButtons{ workshop::kPaletteButtonsDefault };`: [Workshop] sPaletteButtons: its switches, top to bottom

**Line 1306**, after `float       workshopPaletteMount[6]{ 0.1f, -0.01f, 0.03f, -43.0f, 32.0f, 0.0f };`: [Workshop] sPaletteMount: on the off hand, as [HandHud]'s sMount

**Line 1307**, after `float       workshopPaletteWidth = 0.08f;`: [Workshop] fPaletteWidth: metres across

**Line 1308**, after `float       workshopPaletteRowMetres = 0.032f;`: [Workshop] fPaletteRowMetres: each button's height, its share of the gaps included

**Line 1309**, after `bool        workshopPaletteTipFinger = true;`: [Workshop] sPaletteTip=finger: the drawn forefinger's tip pokes

**Line 1310**, after `float       workshopPaletteTip[3]{ 0.0f, -0.02f, -0.07f };`: [Workshop] sPaletteTip: or this, in its controller's axes, metres

**Line 1311**, after `float       workshopPaletteRelease = 0.015f;`: [Workshop] fPaletteReleaseMetres: how far back out a poke goes before it can press again

**Line 1312**, after `float       workshopPaletteTipDot = 0.006f;`: [Workshop] fPaletteTipDotMetres: the fingertip's dot near the palette; 0, none

**Line 1313**, after `float       workshopPaletteHapticSeconds = 0.02f, workshopPaletteHapticStrength = 0.5f;`: [Workshop] fPaletteHapticSeconds and fPaletteHapticStrength

**Line 1314**, before `bool        gunPalette = true;                 // [GunPalette] bEnabled`:

[GunPalette]: a column of buttons beside the drawn gun, each a mod's aid item, poked with the other hand (GunPalette.cpp)

**Line 1315**, after `bool        gunPalette = true;`: [GunPalette] bEnabled

**Line 1316**, after `std::string gunPaletteButtons;`: [GunPalette] sButtons: Label=item[@what the gun needs];...

**Line 1317**, after `float       gunPaletteMount[6]{ -0.08f, 0.03f, -0.02f, -30.0f, -20.0f, 0.0f };`: [GunPalette] sMount: on the gun hand, as [HandHud]'s, given for the right

**Line 1318**, after `float       gunPaletteWidth = 0.06f;`: [GunPalette] fWidth: metres across

**Line 1319**, after `float       gunPaletteRowMetres = 0.028f;`: [GunPalette] fRowMetres: each button's height, its share of the gaps included

**Line 1320**, after `bool        gunPaletteHideOnTwoHands = true;`: [GunPalette] bHideOnTwoHands: not while both hands hold the gun

**Line 1321**, after `float       gunPalettePokeMostSpeed = 1.5f;`: [GunPalette] fPokeMostMetresPerSecond: a fingertip faster through it isn't a press; 0, any

**Line 1322**, after `bool        gunPaletteLog = false;`: [GunPalette] bLog

**Line 1323**, after `bool        gunPaletteStickMenu = true;`: [GunPalette] bStickMenu: a held grip and the stick pick the gun's actions

**Line 1324**, after `float       gunPaletteStickHoldSeconds = 0.6f;`: [GunPalette] fStickMenuHoldSeconds: that long held first; a shorter press reaches the game

**Line 1325**, after `bool        gunPaletteStickLeavesThrow = true;`: [GunPalette] bStickMenuLeavesThrow: not a grip that's Melee while the game's held Melee throws

**Line 1326**, after `float       gunPaletteStickMetres = 0.12f;`: [GunPalette] fStickMenuMetres: its width and height

**Line 1327**, after `float       gunPaletteStickMount[6]{ -0.12f, 0.03f, -0.02f, -30.0f, -20.0f, 0.0f };`: [GunPalette] sStickMenuMount: as sMount, its middle

**Line 1328**, after `bool        gunPaletteStickOffHand = false;`: [GunPalette] sStickMenuHand=Off: the off hand's grip and stick, not the gun hand's

**Line 1329**, after `bool        gunPaletteLaser = true;`: [GunPalette] bLaserSwitch: the stick menu's up switches a laser sight or torch with an off mod

**Line 1330**, after `bool        gunPaletteLaserSight = true;`: [GunPalette] bLaserSwitchSight: and NGVR's own [Sight], per kind of gun

**Line 1331**, after `bool        gunPaletteModLaserHidesOwn = true;`: [GunPalette] bModLaserHidesOwn: no NGVR beam on a gun with a laser of its own

**Line 1332**, after `std::string gunPaletteBeamNodes = "LaserSightBeam,LaserSightDot,LaserBeam,LaserDot,LaserSpot,=Beam";`: [GunPalette] sLaserBeamNodes

**Line 1333**, after `bool        gunPaletteModLaserAlongGun = true;`: [GunPalette] bModLaserAlongGun: a gun's own beam the game turns to the eye kept on the gun's line

**Line 1334**, after `bool        freshLayers = true;`: clear those layers every frame, so what closed doesn't stay in them

**Line 1335**, after `bool        menuTurns = true;`: [UI] bMenuTurns: the menus' layer kept as each menu's turn ends, laid over each other

**Line 1336**, after `float       hudScale = 0.6f;`: the overlay's width as a fraction of the eye's width

**Line 1337**, after `float       hudOffsetX = 0, hudOffsetY = 0;`: shift, as fractions of the eye

**Line 1338**, after `float       hudDepth = 2.0f;`: metres ahead where the eyes' lines of sight to the overlay meet; 0 = infinitely far

**Line 1339**, after `bool        markersOnOverlay = true;`: the HUD's floating quest markers projected so the overlay shows each over its target

**Line 1340**, after `bool        questMarkersEnabled = true;`: [QuestMarkers] markers in the world, per eye, at their targets

**Line 1341**, after `bool        questMarkersHideGame = true;`: [QuestMarkers] and the HUD's flat floating ones left out

**Line 1342**, after `std::string questMarkerTypes = "1,2,3,6";`: [QuestMarkers] the game's marker types drawn: 1 quest, 2 quest door, 3 your own, 6 locked

**Line 1343**, after `float       questMarkerDegrees = 1.6f;`: [QuestMarkers] across, as the eye sees it

**Line 1344**, after `float       questMarkerMaxMetres = 25.0f;`: [QuestMarkers] hung no further than this, however far the target

**Line 1345**, after `float       questMarkerRaise = 0.0f;`: [QuestMarkers] units above the game's point

**Line 1346**, after `float       questMarkerAlpha = 1.0f;`: [QuestMarkers] how solid

**Line 1347**, after `bool        questMarkerEnemyDiamond = true;`: [QuestMarkers] bEnemyDiamond: types 4, 6 and 10 drawn as a diamond, not the chevron

**Line 1348**, after `float       questMarkerEnemyColour[3]{};`: [QuestMarkers] sEnemyColour: their tint, 0 to 1

**Line 1349**, after `bool        questMarkerEnemyColourSet = false;`: [QuestMarkers] sEnemyColour given; otherwise the HUD's colour, as the rest

**Line 1350**, after `bool        questMarkerPlayer = false;`: [QuestMarkers] bPlayerMarker: the marker you set on the map, from the player, drawn as type 3

**Line 1351**, after `float       questMarkerPlayerStroke = 0.06f;`: [QuestMarkers] fPlayerMarkerStroke: its chevron's stroke, a share of its size (the rest 0.14)

**Line 1352**, after `bool        questMarkerPlayerLabel = false;`: [QuestMarkers] bPlayerMarkerLabel: its name and distance under it (Menu.cpp)

**Line 1353**, after `std::string questMarkerPlayerName = "Custom destination";`: [QuestMarkers] sPlayerMarkerName: the label's name

**Line 1354**, after `bool        questMarkerPlayerDistance = true;`: [QuestMarkers] bPlayerMarkerDistance: the label's distance line

**Line 1355**, after `bool        questMarkerUserShapes = false;`: [QuestMarkers] bUserShapes: the markers drawn as markers/*.svg (MarkerShapes.h)

**Line 1356**, after `bool        questMarkerPlayerPlace = false;`: [QuestMarkers] bPlayerMarkerPlace: the label names the nearest map marker's place

**Line 1357**, after `float       questMarkerPlayerPlaceMetres = 50.0f;`: [QuestMarkers] fPlayerMarkerPlaceMetres: that near, or sPlayerMarkerName

**Line 1358**, after `bool        questMarkerPlayerPlaceOnly = true;`: [QuestMarkers] bPlayerMarkerPlaceOnly: no label unless the marker's on a named place

**Line 1359**, after `float       questMarkerLabelDegrees = 1.0f;`: [QuestMarkers] fLabelDegrees: the label's name line, as the eye sees it

**Line 1360**, after `bool        questMarkerQuestLabels = false;`: [QuestMarkers] bQuestLabels: the marker looked at names its target ("Codsworth")

**Line 1361**, after `float       questMarkerQuestLabelDegrees = 10.0f;`: [QuestMarkers] fQuestLabelDegrees: looked at, within this of the view's middle

**Line 1362**, after `std::string questMarkerQuestLabelTypes = "1";`: [QuestMarkers] sQuestLabelTypes: the marker types that name their target

**Line 1363**, after `bool        questMarkerQuestLabelDistance = true;`: [QuestMarkers] bQuestLabelDistance: the distance under that name

**Line 1364**, after `bool        flatOnPanel = true;`: flat frames and menus go on a panel, not stretched over each eye

**Line 1365**, after `float       panelWidth = 2.4f;`: its width, in metres

**Line 1366**, after `float       videoPanelWidth = 0.0f;`: [UI] fVideoPanelWidth: its width while a video plays (PlayBinkMenu); 0 fPanelWidth

**Line 1367**, after `float       panelDepth = 1.5f;`: how far ahead it is, in metres

**Line 1368**, after `float       panelLift = 0.0f;`: how far above eye level, in metres

**Line 1369**, after `float       panelCurve = 0.0f;`: [UI] fPanelCurve: bent round an upright line, 1 round the head, 0 flat

**Line 1370**, after `std::string panelAnchor = "room";`: room: stays where it was put when it opened. head: follows the head.

**Line 1371**, after `bool        dialogueChoicesStay = true;`: [UI] bDialogueChoicesStay: a conversation's choices stay while you look away from the speaker

**Line 1372**, after `bool        menuOnly = true;`: over the world, the panel shows the menu alone rather than a second picture of the world

**Line 1373**, after `int         menuLayer = 18;`: the render target holding the finished UI with its alpha

**Line 1374**, after `int         uiWidth = 2560;`: the width the game works at, so its menus and HUD have more pixels than its window. 0: the window's

**Line 1375**, after `bool        uiMips = true;`: UI textures carry mipmaps, so a UI bigger than it appears doesn't sparkle

**Line 1376**, after `float       uiMipBias = -0.5f;`: below 0 picks the sharper mipmap sooner

**Line 1378**, before `std::string gameSettings = "bDialogueCameraEnable:Interface=0,bPlayDialogueRotations:Dialogue=0";   // the game's own, set at load`:

[Pipboy]

**Line 1379**, after `std::string gameSettings = "bDialogueCameraEnable:Interface=0,bPlayDialogueRotations:Dialogue=0";`: the game's own, set at load

**Line 1380**, after `bool        noScreenBlood = true;`: [Game] bNoScreenBlood: the game's screen blood splatter kept off

**Line 1381**, after `bool        alwaysActive = true;`: [Game] bAlwaysActive: the game keeps running when its window isn't the active one

**Line 1382**, after `bool        quickExit = false;`: [Game] bQuickExit: at the quit, the process ends once the headset's session is closed, before the game's teardown

**Line 1383**, after `bool        fixQuitMusicCrash = true;`: [Game] bFixQuitMusicCrash: the game's own exit no longer crashes in TESObjectCELL::GetMusicType outdoors

**Line 1384**, after `bool        fixEarlyPluginLookup = true;`: [Game] bFixEarlyPluginLookup: a plugin looked up before the game's data exists answers, not crashes

**Line 1385**, after `bool        fixQuitVatsCrash = true;`: [Game] bFixQuitVatsCrash: the game's own exit no longer crashes in VATS::GetUpdateMult where NPCs sit

**Line 1386**, after `bool        fastOccluderFill = true;`: [Game] bFastOccluderFill: the occlusion grid's boxes filled eight cells a step

**Line 1387**, after `int         visQueryJobs = 0;`: [Game] iVisQueryJobs: the culling in this many jobs, the game's four on its threads, the rest on NGVR's; 0 = four

**Line 1388**, after `int         submitThread = 0;`: [Game] iSubmitThread: the immediate context's calls: 0 straight to DXVK, 1 counted, 2 queued and replayed on the render thread, 3 queued for NGVR's thread

**Line 1389**, after `bool        guardFirstPersonCull = true;`: [Game] bGuardFirstPersonCull: the first person's root shown again as each frame starts, in first person, if the game last showed it

**Line 1390**, after `bool        occluderFillCheck = false;`: [Debug] bOccluderFillCheck: the game's fill made too and compared, every call

**Line 1391**, after `bool        fastEffectClears = true;`: [Game] bFastEffectClears: the effect shader's light arrays cleared with plain stores

**Line 1392**, after `std::string dxvkCachedResources;`: [Game] sDxvkCachedResources: DXVK's d3d11.cachedDynamicResources letters, added to DXVK_CONFIG at load; empty = DXVK's own

**Line 1393**, after `bool        fixDrawListHang = true;`: [Game] bFixDrawListHang: the ordered draw list checked before each sorted draw (OrderedListLogic.h)

**Line 1394**, after `bool        fixQuitHang = true;`: [Game] bFixQuitHang: what NGVR holds of the game (Forever.h) isn't let go at the DLL's unload

**Line 1395**, after `float       autoAimScreenPercent = 25.0f;`: [Game] fAutoAimScreenPercent: the auto-aim's window (the game's 7, FO4VR's 25); 0 = the game's own

**Line 1396**, after `bool        positionalTracking = true;`: moving the head sideways moves the view

**Line 1397**, after `bool        furnitureKeepPlace = true;`: [Camera] bKeepPlaceInFurniture: the view stays where you stood in any furniture but power armor (Camera.cpp)

**Line 1398**, after `std::string hideInFurniture = "AnimObjects\\pipboyPlugAnimObject.nif";`: [Camera] sHideInFurniture: the game's objects hidden while the view's kept

**Line 1399**, after `bool        seatMovesView = true;`: [Camera] bSeatMovesView: in a seat (sSeatKeywords) the view goes where the body's head does, not kept

**Line 1400**, after `std::string seatKeywords = "FurnitureClassRelaxation,AnimFurnChairSitAnims";`: [Camera] sSeatKeywords: a furniture with any of these is a seat

**Line 1401**, after `bool        seatTurnsView = true;`: [Camera] bSeatTurnsView: seated, the view faces the way the seat does

**Line 1402**, after `bool        fadeIntoSitting = false;`: [Camera] bFadeIntoSitting: fade out, move into the seat (or out of it), fade in

**Line 1403**, after `float       sitFadeSeconds = 0.3f;`: [Camera] fSitFadeSeconds: each fade of bFadeIntoSitting

**Line 1404**, after `float       sitFadeMostSeconds = 6.0f;`: [Camera] fSitFadeMostSeconds: bFadeIntoSitting's black lifts after this whatever

**Line 1405**, after `float       sitTransitionSpeed = 2.5f;`: [Camera] fSitTransitionSpeed: with bFadeIntoSitting, a seat's way this fast while it's in the black

**Line 1406**, after `bool        sitSpeedAnimationOnly = true;`: [Camera] bSitSpeedAnimationOnly: fSitTransitionSpeed speeds the player's animation, not the clock

**Line 1407**, after `float       seatGlideUnitsPerSecond = 70.0f;`: [Camera] fSeatGlideUnitsPerSecond: a jump of the game's in a seat eased out at this speed

**Line 1408**, after `bool        headingFollowsHead = true;`: the player's heading turns with the head

**Line 1409**, after `bool        unwrittenRootKeepsHeading = true;`: [Camera] an update where the game didn't turn the root keeps NGVR's heading

**Line 1410**, after `bool        headingFromPlayer = true;`: [Camera] bHeadingFromPlayer: in first person, the player's heading, not the root's animated one

**Line 1411**, after `float       headingFromPlayerMax = 10.0f;`: [Camera] fHeadingFromPlayerMaxDegrees: only while the root's that close to it

**Line 1412**, after `std::string firstPersonStates;`: [Camera] sFirstPersonStates: camera states held over the player, the body hidden

**Line 1413**, after `std::string followStates;`: [Camera] sFollowStates: camera states where the view goes as the body's head does, the body hidden

**Line 1414**, after `float       powerArmorFadeSeconds = 0;`: [Camera] fPowerArmorFadeSeconds: the eyes fade to black over the way into and out of power armor

**Line 1415**, after `float       deathGreySeconds = 0;`: [Camera] fDeathGreySeconds: the world goes grey over this long once the player's dead; 0 = never

**Line 1416**, after `float       deathGreyAmount = 1.0f;`: [Camera] fDeathGreyAmount: how grey, 0 to 1

**Line 1417**, after `float       deathGreyBrightness = 0.7f;`: [Camera] fDeathGreyBrightness: its brightness at the end

**Line 1418**, after `float       powerArmorFadeHold = 0.15f;`: [Camera] fPowerArmorFadeHoldSeconds: the way out's fade starts this far into Activate's hold; 0 = at its camera

**Line 1419**, after `float       powerArmorTransitionSpeed = 1;`: [Camera] fPowerArmorTransitionSpeed: the way into and out of power armor this many times as fast

**Line 1420**, after `bool        recentreOnLoad = true;`: a game load recentres

**Line 1421**, after `bool        recentreWhenWorn = true;`: bRecentreWhenWorn: a recentre asked for with the headset off waits until it's worn

**Line 1422**, after `bool        noCameraShake = false;`: [Camera] bNoCameraShake: the game's camera shakes taken out of the view (Shake.cpp)

**Line 1423**, after `bool        logCameraShake = false;`: [Camera] bLogShake (dev): each shake the game starts, logged

**Line 1424**, after `float       recentreHoldSeconds = 0.6f;`: both stick clicks held this long recentres. 0 = never.

**Line 1425**, after `float       stickClickWaitSeconds = 0.15f;`: a stick click alone waits this long before the game sees it, for the other to join

**Line 1426**, after `std::string padRegions = "auto";`: [Input] sPadRegions: a pad's click by where the thumb is (PadLogic.h): auto (the Vive's wands), 1, 0

**Line 1427**, after `float       padCentre = 0.5f;`: [Input] fPadCentre: the centre's radius, a fraction of the pad's (FO4VR's 0.5)

**Line 1428**, after `std::string turnPad = "Centre:A,Edge:Push";`: [Input] sTurnPad: the turning stick's pad, region by region

**Line 1429**, after `std::string movePad = "Centre:A,Edge:StickClick";`: [Input] sMovePad: the moving stick's

**Line 1430**, after `bool        turnPadPressOnly = true;`: [Input] bTurnPadPressOnly: the turning pad moves its stick only while pressed

**Line 1431**, after `bool        movePadPressOnly = false;`: [Input] bMovePadPressOnly

**Line 1432**, after `std::string moveRelativeTo = "head";`: the left stick's forward: head, left, right

**Line 1433**, after `std::string pipboyLayout = "centred";`: projected: centred on the panel, or game: where the flat game has it

**Line 1434**, after `float       pipboyTop = 0.02f;`: centred: its top, a fraction of the panel's height down

**Line 1435**, after `float       pipboyHeight = 0.84f;`: centred: its height, a fraction of the panel's

**Line 1436**, after `std::string pipboyPassive = "ButtonBarMenu,CursorMenu,FaderMenu,HUDMessagesMenu,VignetteMenu,PromptMenu";`: above it, these don't take it off the screen

**Line 1437**, after `bool        pipboyHideFlyingTape = true;`: [Pipboy] bHideFlyingTape: a holotape the game animates into the deck hidden till it's there

**Line 1438**, after `float       pipboyTapeShowCm = 3.0f;`: [Pipboy] fTapeShowCm: how near the deck it shows

**Line 1439**, after `bool        pipboyTapeInHand = false;`: [Pipboy] bTapeInHand: a holotape in the world taken in the hand by its grip, played at the deck

**Line 1440**, after `float       pipboyTapeReachCm = 15.0f;`: [Pipboy] fTapeReachCm: how near the palm a tape's middle is to be taken

**Line 1441**, after `float       pipboyTapeInsertCm = 20.0f;`: [Pipboy] fTapeInsertCm: how near the deck the held tape's middle goes in

**Line 1442**, after `bool        pipboyTapePlays = true;`: [Pipboy] bTapePlays (dev): the tape put in the deck set as the player's to play, as the game's Play

**Line 1443**, after `bool        pipboyTapeLit = true;`: [Pipboy] bTapeLit (dev): the tape a grip would take lit and dotted as [Grab]'s are

**Line 1444**, after `bool        pipboyTapeHoldsPipboy = true;`: [Pipboy] bTapeHoldsPipboy (dev): the Pip-Boy kept on the forearm through a tape's load

**Line 1445**, after `float       pipboyTapeHoldSeconds = 4.0f;`: [Pipboy] fTapeHoldSeconds (dev): at most this long

**Line 1446**, after `bool        pipboyTapeDeckOpens = false;`: [Pipboy] bTapeDeckOpens: the deck opens as the held tape nears it, the tape slides in, the lid shuts

**Line 1447**, after `float       pipboyTapeDeckOpenCm = 25.0f;`: [Pipboy] fTapeDeckOpenCm (dev): how near the deck the held tape's middle opens it

**Line 1448**, after `float       pipboyTapeDeckSeconds = 0.15f;`: [Pipboy] fTapeDeckSeconds (dev): the lid's opening and shutting

**Line 1449**, after `float       pipboyTapeSlideSeconds = 0.25f;`: [Pipboy] fTapeSlideSeconds (dev): the tape's slide in

**Line 1450**, after `bool        pipboyTapeDeckWhereSeen = true;`: [Pipboy] bTapeDeckWhereSeen: the deck's on the left arm, which wears the model, whatever iHand and bHandSwaps say

**Line 1451**, after `bool        pipboyTapeSnaps = true;`: [Pipboy] bTapeSnaps: with bTapeDeckOpens, the held tape goes from the hand into the deck's mouth

**Line 1452**, after `float       pipboyTapeSnapSeconds = 0.1f;`: [Pipboy] fTapeSnapSeconds (dev): how long it takes

**Line 1453**, after `float       pipboyTapeDeckHoldSeconds = 4.3f;`: [Pipboy] fTapeDeckHoldSeconds (dev): held till the game's load is this far on

**Line 1454**, after `bool        pipboyTapeDeckHeldOpen = false;`: [Pipboy] bTapeDeckHeldOpen (dev): the deck held open always, to look at it

**Line 1455**, after `float       pipboyTapeDeckScale = 1.0f;`: [Pipboy] fTapeDeckScale (dev): the deck drawn this many times its size while NGVR has it (tests)

**Line 1456**, after `bool        pipboyTapeDeckHideLow = true;`: [Pipboy] bTapeDeckHideLowPipboy (dev): the body's low Pip-Boy hidden while NGVR has the deck

**Line 1457**, after `bool        pipboyTapeDeckLowEachBody = true;`: [Pipboy] bTapeDeckLowPipboyEachBody (dev): looked for again on a new body

**Line 1458**, after `bool        pipboyTapePull = false;`: [Pipboy] bTapePull: a tape the hand points at taken too, along [Grab]'s pull line

**Line 1459**, after `bool        pipboyTapeLog = false;`: [Pipboy] bTapeLog: each second, the nearest tape from the eyes and the palm

**Line 1460**, after `std::string pipboyMode = "projected";`: projected: its screen on the panel. wrist: on the arm. none: as any menu.

**Line 1461**, after `int         pipboyTarget = 52;`: the render target holding its screen

**Line 1462**, after `int         pipboyHand = 0;`: the arm it's on: 0 left, 1 right

**Line 1463**, after `float       pipboyScreenScale = 2.0f;`: the game draws its screen this many times its prefs' size, 876x700

**Line 1464**, after `bool        pipboyLightFollowsHead = false;`: [Pipboy] bLightFollowsHead: the Pip-Boy light and the armor's headlamp turned to the head's gaze

**Line 1465**, after `bool        pipboyScreenEffects = false;`: the game's screen effect: scanlines, flicker and the rest. 0 = bPipboyDisableFX

**Line 1466**, after `bool        pipboyTintScreen = true;`: with the effect off, the panel colours the grey screen with the game's Pip-Boy colour

**Line 1467**, after `bool        pipboyFullBackdrop = false;`: the panel's dark backdrop behind all of it, as for other menus; off = the screen's own black only

**Line 1468**, after `bool        pipboyFrame = true;`: projected: FO4VR's rounded, bowed frame in the Pip-Boy colour, the world dim through the screen

**Line 1469**, after `float       pipboyFrameBulge = 0.05f;`: how far each side bows out at its middle, in the screen's half-height

**Line 1470**, after `float       pipboyFrameCorner = 0.12f;`: the corners' radius, the same

**Line 1471**, after `float       pipboyFrameBorder = 0.012f;`: the outline's width, the same

**Line 1472**, after `float       pipboyScreenBackdrop = 0.8f;`: how dark the screen's black is over the world: 1 = opaque

**Line 1473**, after `float       pipboyArmorCrop[4]{ 0, 0, 1, 1 };`: [Pipboy] sPowerArmorCrop: the part of the screen's texture shown in power armor, u0 v0 u1 v1

**Line 1474**, after `float       pipboyWidth = 0.2f;`: on the wrist, in metres

**Line 1475**, after `float       pipboyOffset[3]{ 0, 0.03f, 0.12f };`: from the controller along its x, y, z, in metres

**Line 1476**, after `float       pipboyTurn[3]{ -30, 0, 0 };`: degrees about the controller's x, y, z

**Line 1477**, after `float       pipboyWristGrow = 1.0f;`: [Pipboy] fWristGrow: the wrist's screen this much bigger brought into view; 1 none

**Line 1478**, after `float       pipboyWristGrowNear = 12.0f;`: [Pipboy] fWristGrowNearDegrees: all grown within this of the view and facing it

**Line 1479**, after `float       pipboyWristGrowFar = 35.0f;`: [Pipboy] fWristGrowFarDegrees: not grown past this

**Line 1480**, after `float       pipboyWristGrowToEye = 0.0f;`: [Pipboy] fWristGrowToEye: the share of the way to the eyes it comes, all grown

**Line 1481**, after `float       pipboyWristGrowSeconds = 0.2f;`: [Pipboy] fWristGrowSeconds: how long it takes to grow or shrink

**Line 1483**, before `bool        laserEnabled = true;`:

[Laser] pointing at the panel

**Line 1485**, after `int         laserHand = 1;`: 0 left, 1 right

**Line 1486**, after `bool        laserMouseMode = true;`: the game's menus take the mouse only with no gamepad connected, so the pad disconnects while the laser works a panel

**Line 1487**, after `float       laserPitch = 0.0f;`: degrees the beam tilts up from the controller's pointing axis

**Line 1488**, after `float       laserSmoothing = 0.4f;`: 0..0.95: how much of the old cursor position stays each frame

**Line 1489**, after `float       laserSnapPixels = 40;`: a jump bigger than this isn't smoothed

**Line 1490**, after `float       laserClickSlop = 12;`: the cursor holds still through a click unless the laser moves further than this, in pixels

**Line 1491**, after `bool        laserPadMenus = true;`: [Laser] bPadAndLaser: menus keep the pad, and the laser points into each menu's movie itself

**Line 1492**, after `float       laserHoverSlop = 8;`: [Laser] fHoverSlopPixels: the menu hears the laser only once it moves further than this; 0 = always

**Line 1493**, after `float       laserHoverSettle = 0.25f;`: [Laser] fHoverSettleSeconds: how long within half that before it counts as still again

**Line 1494**, after `bool        laserFocusToList = true;`: [Laser] bFocusToList: a click that strands the keyboard's focus gives it to the list on show

**Line 1495**, after `std::string laserMouseMenus = "LevelUpMenu";`: [Laser] sMouseMenus: menus that get the mouse mode under bPadAndLaser

**Line 1496**, after `std::string laserHintClickMenus = "BookMenu";`: [Laser] sHintClickMenus: there a click on a button hint presses that hint's button

**Line 1497**, after `std::string laserStickPlayMenus;`: [Laser] sStickPlayMenus: menus where bHandStickSteps doesn't apply, the sticks keep their play roles

**Line 1498**, after `bool        laserStickSteps = false;`: [Laser] bHandStickSteps: in a menu the laser works, its hand's stick steps it, the other's is the right stick

**Line 1499**, after `float       laserPerkChartStickSpeed = 900.0f;`: [Laser] fPerkChartStickSpeed: in the perk chart's mouse mode, the moving stick moves its grid, pixels a second

**Line 1500**, after `bool        laserConsolePick = false;`: [Laser] bConsolePick: with the console up, a pull off its panel picks what the laser points at

**Line 1501**, after `bool        laserPipboyHeld = false;`: [Laser] bPipboyHeld: the Pip-Boy's screen hears the laser as the window's cursor has it, smoothed and held for a click

**Line 1502**, after `bool        laserPipboyHideCursor = false;`: [Laser] bPipboyHideCursor: the game's cursor (CursorMenu) hidden while the Pip-Boy is up in the mouse mode

**Line 1503**, after `bool        laserPipboyArmorLaserOnly = false;`: [Laser] bPipboyArmorLaserOnly: in power armor the Pip-Boy's screen hears only the laser, not the game's cursor and click

**Line 1504**, after `float       laserConsolePickUnits = 7000;`: [Laser] fConsolePickUnits: how far that pick reaches

**Line 1505**, after `bool        laserLog = false;`: [Laser] bLog: what the laser tells which menu, and when the gate holds it

**Line 1506**, after `float       laserBeamWidth = 0.004f;`: metres

**Line 1507**, after `float       laserDotSize = 0.02f;`: metres

**Line 1508**, after `int         laserTapMs = 60;`: how long the left stick holds an arrow key down

**Line 1509**, after `float       laserMissLength = 3.0f;`: how long the beam is when it misses the panel, in metres

**Line 1511**, after `bool        terminalLaserOnMonitor = false;`: [Terminal] bLaserOnMonitor: a terminal used on its own monitor, the laser on its glass, no panel

**Line 1512**, after `bool        terminalProjectedBlank = true;`: [Terminal] bProjectedBlank: with bProjected, the model's own dark glass in the hidden one's place

**Line 1513**, after `bool        terminalProjected = false;`: [Terminal] bProjected: the terminal's screen on the panel as the projected Pip-Boy's, the monitor's hidden

**Line 1514**, after `bool        terminalSkipHacking = false;`: [Terminal] bSkipHacking: a terminal the player can hack opens hacked, with the game's XP

**Line 1515**, after `bool        lockpickSkip = false;`: [Lockpick] bSkip: a lock the player can pick opens at once, with the game's XP and crime

**Line 1516**, after `bool        lockpickVR = true;`: [Lockpick] bVR: the hands work the lock, as FO4VR's (Lockpick.h)

**Line 1517**, after `bool        lockpickPickInGunHand = false;`: [Lockpick] bPickInGunHand: the pick on the gun hand's stick, the lock on the other's

**Line 1518**, after `bool        lockpickGripLeaves = true;`: [Lockpick] bGripLeaves: with bVR, a grip squeezed and let go leaves the lock

**Line 1519**, after `float       lockpickHapticStrength = 1;`: [Lockpick] fHapticStrength: with bVR, the game's rumble in the hands, times this; 0 none

**Line 1520**, after `float       lockpickTurnDeadzone = 0.1f;`: [Lockpick] fTurnDeadzone: with bVR, the lock's trigger or stick turns it past this

**Line 1521**, after `bool        lockpickTutorialText = true;`: [Lockpick] bTutorialText: with bVR, the lock's tutorial box says how the hands work it

**Line 1522**, after `bool        lockpickWrists = false;`: [Lockpick] bWrists: with bVR, the pick hand's roll points the pick, the lock hand's turns the lock

**Line 1523**, after `float       lockpickWristSeconds = 0.2f;`: [Lockpick] fWristSmoothSeconds: the wrists' easing

**Line 1524**, after `float       lockpickPickGain = 1.0f;`: [Lockpick] fPickPerDegree: the pick's degrees for each of the pick hand's roll

**Line 1525**, after `float       lockpickLockFullDegrees = 45.0f;`: [Lockpick] fLockFullDegrees: the lock hand's roll that turns the lock fully, clockwise

**Line 1526**, after `float       lockpickWristAxisPitch = -40.0f;`: [Lockpick] fWristAxisPitch: the roll's axis, degrees up from the controller's forward

**Line 1527**, after `bool        lockpickWristsWaitAfterBreak = true;`: [Lockpick] bWristsWaitAfterBreak: after a pin breaks, the turn's let go before it turns again

**Line 1528**, after `bool        lockpickWristTurnsLock = false;`: [Lockpick] bWristTurnsLock: with bWrists, the lock hand's roll turns the lock too

**Line 1529**, after `bool        lockpickWorld = false;`: [Lockpick] bWorld: the game's lock and pick in the world ahead, as FO4VR's, not on the panel

**Line 1530**, after `float       lockpickWorldAhead = 55, lockpickWorldDown = 2, lockpickWorldScale = 0.7f;`: [Lockpick] fWorldAhead, fWorldDown (units), fWorldScale

**Line 1531**, after `float       lockpickWorldLockDepth = -10;`: [Lockpick] fWorldLockDepth: the lock's root along +y in the menu's scene (FO4VR's fLockPositionY)

**Line 1532**, after `float       lockpickWorldTurn[3]{ 0, 0, 0 };`: [Lockpick] sWorldTurn: pitch, yaw, roll degrees

**Line 1533**, after `float       lockpickWorldClearance = 12, lockpickWorldNearest = 20;`: [Lockpick] fWorldClearance (-1 none), fWorldNearest (units)

**Line 1534**, after `bool        bookWorld = false;`: [Book] bWorld: the book menu's model in the world ahead, the world drawn behind it, as FO4VR's

**Line 1535**, after `float       bookWorldAhead = 41.8f, bookWorldDown = 7, bookWorldScale = 1.4f;`: [Book] fWorldAhead, fWorldDown (units), fWorldScale

**Line 1536**, after `float       bookWorldTurn[3]{ 0, 0, 0 };`: [Book] sWorldTurn: pitch, yaw, roll degrees

**Line 1537**, after `bool        bookNoteOnPanel = true;`: [Book] bNoteOnPanel (dev): with bWorld, a note is left to the game (its text is drawn only on its own)

**Line 1538**, after `bool        bookNoteText = false;`: [Book] bNoteText: with bWorld, a note in the world too, its text laid on its page in each eye

**Line 1539**, after `bool        bookNoteOnUi = false;`: [Book] bNoteOnUi: with bWorld, a note on the panel, its page unlit with its text, the HUD hidden

**Line 1540**, after `bool        lockpickLog = false;`: [Lockpick] bLog (dev): the pick's and the lock's angles as they change

**Line 1541**, after `bool        terminalKeepPlace = false;`: [Terminal] bKeepPlace: the view stays where you stood while a terminal is used, the player put back after

**Line 1542**, after `float       terminalKeepPlaceMostUnits = 300;`: [Terminal] fKeepPlaceMostUnits: not put back from further than this

**Line 1543**, after `bool        terminalKeepBeforeWalk = true;`: [Terminal] bKeepBeforeWalk: with bKeepPlace, the view kept from the start of the game's walk to a terminal

**Line 1544**, after `float       terminalWalkMostSeconds = 3.0f;`: [Terminal] fWalkMostSeconds: a walk longer than this isn't a way in: let go

**Line 1545**, after `float       terminalWalkEndSeconds = 1.0f;`: [Terminal] fWalkEndSeconds: let go this long after a walk that ends in no furniture

**Line 1546**, after `bool        terminalTintScreen = false;`: [Terminal] bTintScreen: the monitor's screen in the Pip-Boy colour while it's used there

**Line 1547**, after `float       terminalScreenBrightness = 1;`: [Terminal] fScreenBrightness: that screen's brightness

**Line 1548**, before `bool        laserHideWeaponMenus = false, laserHideWeaponQuick = false, laserHideWeaponSettings = false;`:

[Laser] bHideWeaponInMenus, bHideWeaponInQuick, bHideWeaponInSettings: the weapon out of the hand while that laser shows

**Line 1550**, before `std::string laserKeys[6]{ "E", "Tab", "R", "T", "None", "Esc" };   // right A, right B, left A, left B, right menu, left menu`:

Keys the other controls send while the laser works a panel, in the order of Laser's kKeyControls.

**Line 1552**, after `bool        laserGripReplaces = true;`: the left grip puts the panel where you're looking

**Line 1553**, after `float       menuBackdrop = 0.35f;`: how dark the panel is behind a menu over the world, 0..1

**Line 1554**, after `bool        menuFrame = false;`: [UI] bMenuFrame: that backdrop rounded and outlined in the HUD's colour

**Line 1555**, after `float       menuFrameCorner = 0.1f, menuFrameBorder = 0.01f, menuFrameGap = 0.01f;`: in the panel's half-height

**Line 1556**, after `bool        powerArmorColour = false;`: [UI] bPowerArmorColour: in power armor, the frames and quest markers in its colour

**Line 1558**, before `bool        promptsEnabled = true;  // each hint shows the glyph of the VR control that presses it`:

[Prompts] the button hints in the game's menus and HUD

**Line 1559**, after `bool        promptsEnabled = true;`: each hint shows the glyph of the VR control that presses it

**Line 1560**, after `bool        logPrompts = false;`: each glyph given, into the log

**Line 1561**, after `std::string promptsController = "auto";`: [Prompts] sController: Touch, Index, Vive, WindowsMR, Frame, or auto: as the headset's runtime names them

**Line 1562**, after `std::string promptsMarks;`: [Prompts] sMarks: "Control=what, ..." over the controllers' own (PromptsLogic.h ApplyMarks)

**Line 1563**, after `bool        promptsWorkshopExit = true;`: [Prompts] bWorkshopExit: the workshop's EXIT (View) shows the off hand's upper button, held to leave

**Line 1564**, after `bool        promptsFavouriteStickClick = true;`: [Prompts] bFavouriteStickClick: the Pip-Boy's RB (Favorite) hint is the quick menu's stick click

**Line 1565**, after `bool        promptsTrueHints = true;`: [Prompts] bTrueHints: each hint the control that does it here, or hidden

**Line 1566**, after `bool        promptsNvvrGlyphs = false;`: [Prompts] bNvvrGlyphs: the hints' glyphs as NVVR's images (HintImages.cpp)

**Line 1567**, after `bool        promptsFixAfterAdvance = true;`: [Prompts] bFixAfterAdvance: the hints written again as each menu has advanced, and its picture taken again

**Line 1568**, after `float       promptsNvvrGlyphSize = 1.2f;`: [Prompts] fNvvrGlyphSize: those images' height, times the hint's text size

**Line 1569**, after `float       promptsFallUiGlyphSize = 0.9f;`: [Prompts] fFallUiGlyphSize: in FallUI's key fields, times the key's text size, and no taller than the field

**Line 1570**, after `float       promptsNewMenuSeconds = 3;`: [Prompts] fNewMenuSeconds: a menu's first seconds, walked for hints every fNewMenuWalkEvery

**Line 1571**, after `float       promptsNewMenuWalkEvery = 0.25f;`: [Prompts] fNewMenuWalkEvery

**Line 1572**, after `bool        promptsHoverBox = true;`: [Prompts] bHoverBox: a box round the hint the pointer is over

**Line 1573**, after `float       promptsHoverBoxWidth = 2.0f;`: [Prompts] fHoverBoxWidth: its line, stage pixels

**Line 1574**, after `std::string promptsWatchBars = "ContainerMenu.FilterHolder_mc.Menu_mc.PlayerInventory_mc.BetterButtonBar";`: [Prompts] sWatchBars

**Line 1576**, before `int         subtitlesDialogue = -1;   // [Subtitles] iDialogue: the game's Dialogue Subtitles set at load, -1 as the game has it`:

[Subtitles] the game's subtitles in VR (Subtitles.cpp)

**Line 1577**, after `int         subtitlesDialogue = -1;`: [Subtitles] iDialogue: the game's Dialogue Subtitles set at load, -1 as the game has it

**Line 1578**, after `int         subtitlesGeneral = -1;`: [Subtitles] iGeneral: the game's General Subtitles set at load, -1 as the game has it

**Line 1579**, after `bool        promptsTutorialGlyphs = true;`: [Prompts] bTutorialGlyphs: the HUD tutorial's glyphs, and the level-up notice's, as the controls press them

**Line 1580**, after `bool        promptsFallUiHideBox = true;`: [Prompts] bFallUiHideBox: a hidden FallUI button's brackets and background hidden with it

**Line 1581**, after `bool        promptsFallUiKeys = true;`: [Prompts] bFallUiKeys: FallUI's BetterButton keys fixed as the hints are

**Line 1582**, after `bool        subtitlesLog = false;`: [Subtitles] bLog: a conversation's state and the HUD's line, as each changes

**Line 1583**, after `bool        subtitlesOwn = false;`: [Subtitles] bOwn: NGVR draws the HUD's line itself, on a panel low in front of you, and keeps it off the HUD

**Line 1584**, after `float       subtitlesMount[6]{ 0.0f, -0.34f, -0.46f, -37.0f, 0.0f, 0.0f };`: [Subtitles] sMount: x,y,z metres, pitch,yaw,roll, in the lagging frame at the eyes

**Line 1585**, after `float       subtitlesWidth = 0.55f;`: [Subtitles] fWidth: metres across, at the picture's full width

**Line 1586**, after `bool        subtitlesSpeaker = true;`: [Subtitles] bSpeaker: the speaker's name over the line

**Line 1587**, after `bool        subtitlesSkipPrompt = true;`: [Subtitles] bSkipPrompt: SKIP and the control's glyph under a line it skips

**Line 1588**, after `std::string subtitlesSkipLabel = "$SKIP";`: [Subtitles] sSkipLabel: its word; a $ name from the game's translations

**Line 1589**, after `float       subtitlesBackdrop = 0.45f;`: [Subtitles] fBackdrop: how dark the panel is behind the words, 0..1

**Line 1590**, after `float       subtitlesLagMin = 2.5f, subtitlesLagMax = 45.0f, subtitlesLagAccel = 20.0f, subtitlesLagSpeed = 45.0f;`: [Subtitles] fLag*: FO4VR's

**Line 1591**, after `bool        pipboyYIsPadY = true;`: [Input] bPipboyYIsPadY: in the Pip-Boy the Quest's Y (the left hand's upper button) is the pad's Y

**Line 1592**, after `bool        sitYIsPadY = true;`: [Input] bSitYIsPadY: while you sit (SitWaitMenu) sPadYControl is the pad's Y, the game's Wait

**Line 1593**, after `int         padYSlot = 7;`: [Input] sPadYControl: the control that's the pad's Y with those two, Settings::map's order (7 LeftB), -1 none

**Line 1594**, after `bool        heldIntoMenuLetGo = true;`: [Input] bHeldIntoMenuLetGo: a press held from play into a menu is let go there till released

**Line 1596**, after `std::vector<int> windowSizeDepthTargets{};`: depth targets kept at the window's size

**Line 1597**, after `std::vector<int> windowSizeTargets{ 16, 17, 18, 63 };`: render targets kept at the window's size (the UI's); not 15, the highlight's mask

**Line 1598**, before `bool        menuEnabled = false;   // the hold that starts adjusting a grip ([Hands] fAdjustHoldSeconds) opens it instead`:

[Menu] NGVR's own menu in the headset, its settings while the game runs

**Line 1599**, after `bool        menuEnabled = false;`: the hold that starts adjusting a grip ([Hands] fAdjustHoldSeconds) opens it instead

**Line 1600**, after `float       menuWidth = 0.9f;`: metres

**Line 1601**, after `float       menuDepth = 0.9f;`: metres ahead of the head as it opens

**Line 1602**, after `float       menuLift = -0.2f;`: metres above eye level

**Line 1603**, after `int         menuPixelsWide = 1100, menuPixelsHigh = 900;`: its picture; read at the start

**Line 1604**, after `float       menuFontSize = 34.0f;`: in the picture's pixels; read at the start

**Line 1605**, after `std::string menuFonts = "segoeui.ttf,tahoma.ttf,arial.ttf";`: tried in turn from the Windows fonts folder; read at the start

**Line 1606**, after `float       menuScrollSpeed = 3.0f;`: mouse-wheel notches (five lines each) a second the right stick scrolls, all the way over

**Line 1607**, after `bool        mcmEnabled = false;`: [Menu] bMcm: an MCM tab with the mods' MCM menus (Mcm.cpp)

**Line 1608**, after `bool        menuPauseEntry = false;`: [Menu] bPauseMenuEntry: an entry in the game's pause menu that opens this menu (PauseEntry.cpp)

**Line 1609**, after `std::string menuPauseEntryText = "NGVR SETTINGS";`: [Menu] sPauseMenuEntry: its text

**Line 1610**, after `std::string mcmFolder = "Data\\MCM";`: [Menu] sMcmFolder: where MCM's Config and Settings folders are, from the game's folder

**Line 1611**, after `std::string mcmLanguage = "en";`: [Menu] sMcmLanguage: the translation files' language

**Line 1612**, before `bool        quickEnabled = false;`:

[Quick] the quick menu: a wheel ahead of the hand for what you carry (Quick.cpp)

**Line 1614**, after `int         quickOpenHand = 1;`: sOpen: whose lone stick click opens and closes it, 1 right, 0 left, -1 none

**Line 1615**, after `float       quickOpenHold = 0.0f;`: fOpenHoldSeconds: how long that click is held before it does

**Line 1617**, after `std::string quickWorkshopSections = "Workshop,Nudge";`: the sections when it opens in workshop mode

**Line 1618**, after `std::string quickAmmoSwitchers = "Items";`: ammo switchers tried in turn for the gun in hand; Items does nothing with no sAmmoItems

**Line 1619**, after `bool        quickAmmoNoneCarried = false;`: [Quick] bAmmoNoneCarried: a patch's kinds of ammo you carry none of shown too

**Line 1620**, after `std::string quickAmmoItems;`: the Items switcher's aid items; NGVR-LoadsOfAmmo.dll gives Loads of Ammo's

**Line 1621**, after `bool        quickLeftAtLaser = true;`: [Quick] bLeftHandedAtLaser: left-handed, it opens ahead of the laser's hand, whichever stick opened it

**Line 1622**, after `int         quickAheadOf = -1;`: the hand it opens ahead of whatever opened it; -1 the one that did (Config.cpp's Placed)

**Line 1623**, after `float       quickDepth = 0.35f;`: metres ahead of that hand, along the head's heading

**Line 1624**, after `float       quickLift = 0.05f;`: metres above that hand

**Line 1625**, after `float       quickWidth = 0.5f;`: metres

**Line 1627**, after `bool        quickFavouriteWheel = false;`: [Quick] bFavouriteWheel: the Pip-Boy's favouriting on the wheel, not its cross

**Line 1628**, after `bool        quickHudStyle = false;`: [Quick] bHudStyle: the game's look, in the HUD's colour on black

**Line 1629**, after `float       quickHudBackground = 0.65f;`: [Quick] fHudStyleBackground: that black's opacity

**Line 1630**, after `bool        quickHudOneGlass = true;`: [Quick] bHudStyleOneGlass: one sheet of that black under the whole wheel or palette, gaps and all

**Line 1631**, after `bool        quickWholeParts = true;`: [Quick] bWholeParts (dev): each of the wheel's parts filled as one shape, with no seams inside

**Line 1632**, after `bool        quickHudGlassPerRing = true;`: [Quick] bHudStyleGlassPerRing: with it, the wheel's sheet one per ring, the gaps between the rings clear

**Line 1633**, after `float       quickSegmentGap = 0.02f;`: [Quick] fSegmentGap: the gap between a ring's parts, a share of the wheel's width; 0 = the old narrow wedge

**Line 1634**, after `std::string quickFont;`: [Quick] sFont: one of the game's UI fonts for the wheel; empty: the menu's. Read at the start

**Line 1636**, before `bool        inputEnabled = true;   // the motion controllers reach the game as a gamepad`:

[Input]

**Line 1637**, after `bool        inputEnabled = true;`: the motion controllers reach the game as a gamepad

**Line 1639**, after `int         snapTurnDegrees = 45;`: a right-stick flick turns this much (0, with bSmoothTurn off, gives the stick to the game)

**Line 1640**, after `bool        blockAim = true;`: [Input] the game's aim (SecondaryAttack) is kept from it while a gun is drawn

**Line 1641**, after `bool        smoothTurn = false;`: [Input] the right stick turns the player steadily instead of in snaps

**Line 1642**, after `float       smoothTurnSpeed = 120.0f;`: [Input] degrees a second with the stick all the way over

**Line 1644**, after `std::string map[12];`: VR control -> gamepad button, see Input.cpp's table; filled by Config.cpp

**Line 1645**, before `bool        menuLayout = false;`:

[Input] bMenuLayout: in the game's menus each control is its own pad button (sMenuRightTrigger to sMenuLeftMenu, by the
control's place, not the setting it carries left-handed), where a menu's context has that button (RouteLogic.h).

**Line 1648**, after `bool        splashAnyButton = true;`: [Input] bSplashAnyButton: any press ends the main menu's "Press any button" (Panel.cpp SplashKey)

**Line 1649**, after `bool        keyboard = false;`: [Input] bKeyboard: SteamVR's keyboard for text the game asks for (Keyboard.cpp)

**Line 1650**, after `float       keyboardGripsClose = 1.5f;`: [Input] fKeyboardGripsClose: both grips held this long (s) close it; 0 = never

**Line 1651**, after `float       keyboardDistance = 0.6f;`: [Input] fKeyboardDistance: SteamVR's keyboard this far ahead of the head (m); 0 = SteamVR's place

**Line 1652**, after `float       keyboardDrop = 0.35f;`: [Input] fKeyboardDrop: and this far below it (m)

**Line 1653**, after `bool        keyboardOwn = false;`: [Input] bOwnKeyboard: NGVR's own keyboard instead of SteamVR's (KeyboardLogic.h Layout)

**Line 1654**, after `float       keyboardOwnWidth = 0.75f;`: [Input] fOwnKeyboardWidth: its width (m)

**Line 1656**, after `std::string gripTriggerMenus = "RobotModMenu";`: [Input] sGripTriggerMenus: menus whose grips are the pad's LT and RT

**Line 1657**, after `std::string triggerPadMenus = "PlayBinkMenu:Y,CreditsMenu:B";`: [Input] sTriggerPadMenus: Menu:Button, both triggers that button there

**Line 1658**, before `bool        leftHanded = false;`:

[Hands] bLeftHanded and what goes with it (SideLogic.h). Each control's switch, in map's order: with the gun in the left hand,
that control is on the other hand. The triggers, the grips, A and X do by default; B and Y, stick clicks and menu buttons don't.

**Line 1662**, after `std::string stickRole[2]{ "move", "turn" };`: [Input] sLeftStick, sRightStick: move, turn or none

**Line 1663**, after `bool        sticksSwap = false;`: [Input] bSticksSwap: left-handed, the two sticks' jobs change places

**Line 1664**, after `bool        flickScrollsLoot = false;`: [Input] bFlickScrollsLoot: with the loot list up, a flick steps it (the d-pad) instead

**Line 1665**, after `bool        flickSkipsLine = false;`: [Input] bFlickSkipsLine: in a conversation a flick down skips the line, and A presses nothing

**Line 1666**, after `float       conversationGrace = 0.5f;`: [Input] fConversationGraceSeconds: and for this long after it ends

**Line 1667**, after `std::string turnStickUp = "y", turnStickDown = "rs";`: [Input] the buttons a flick of the turning stick presses in play

**Line 1668**, after `float       flickThreshold = 0.7f;`: [Input] how far up or down a flick is

**Line 1669**, after `bool        sendActions = false;`: [Input] in play, send the game its actions as input events instead of pad buttons

**Line 1670**, after `bool        flightActions = true;`: [Input] bFlightActions: with bSendActions, so too while a vertibird flies you, but the flight's own buttons (A lands)

**Line 1671**, after `std::string promptControl;`: [Input] sPromptControl: with bPromptOnPad, the control that answers the game's prompt ("" = the one set to its action)

**Line 1672**, after `bool        promptLamp = true;`: [Input] bPromptLamp: with sPromptControl, the Pip-Boy button's hold still lights the lamp while the prompt waits for it

**Line 1673**, after `bool        promptOnPad = true;`: [Input] with a prompt up, its action goes as the pad's button, which the prompt hears

**Line 1674**, after `bool        promptByEvent = true;`: [Input] bPromptByEvent: the prompt's answer goes to the prompt as an event, not the pad's button

**Line 1675**, after `float       vatsNearHead = 0;`: [Input] fVatsNearHeadMetres: a control mapped to VATS works only for a press begun with its hand this near the head; 0 anywhere

**Line 1676**, after `bool        powerArmorExitOffHand = false;`: [Input] bPowerArmorExitOffHand: in power armor the off hand's lower button is Activate

**Line 1677**, after `float       powerArmorOnHandTap = 0;`: [Input] fPowerArmorOnHandTapSeconds: in power armor the on hand's Activate is cut off after this, so only the off hand's hold exits

**Line 1678**, after `bool        jetpackOnHold = false;`: [Input] bJetpackOnHold: a held Jump is let go and pressed again once off the ground, the jetpack's start

**Line 1679**, after `bool        stepEachReceiver = false;`: [Input] bStepEachReceiver: each receiver of the actions steps each control at its own turn

**Line 1680**, after `bool        pickEitherHand = false;`: [Activate] bEitherHand: either hand's line picks, the one meeting something to activate; its lower button activates it

**Line 1681**, after `bool        pickBothPrompts = false;`: [Activate] bBothPrompts: with bEitherHand, the other hand's line's own find gets a prompt of NGVR's on that hand

**Line 1682**, after `bool        pickBothOwnRay = false;`: [Activate] bBothPromptsOwnRay: that hand's find by NGVR's own ray, not the game's pick

**Line 1683**, after `int         pickBothRayLayer = 0;`: [Activate] iBothPromptsRayLayer: the collision layer that ray goes as

**Line 1684**, after `std::vector<float> pickBothRings{ 0.5f, 1.0f };`: [Activate] sBothPromptsRings: with it, rings of rays round the line at these degrees when the centre misses

**Line 1685**, after `float       pickBothMount[6]{ 0.0f, 0.104f, 0.003f, -70.0f, 0.0f, 0.0f };`: [Activate] sBothMount: as for the right hand, mirrored on the left

**Line 1686**, after `float       pickBothWidth = 0.38f;`: [Activate] fBothWidth: metres across, at the picture's full width

**Line 1687**, after `bool        pickCardBenches = true;`: [Activate] bCardBenches: a workbench's prompt as that card, on the hand, in place of the loot list at the bench

**Line 1688**, after `bool        pickCardPrompt = false;`: [Activate] bCardPrompt: the game's prompt as a card like bBothPrompts', in place of the HUD's rollover

**Line 1689**, after `bool        pickCardWarnColour = true;`: [Activate] bCardWarnColour: that card in the HUD's colour for its name, red where the HUD's is

**Line 1690**, after `float       pickCardWait = 0.1f;`: [Activate] fCardWaitSeconds: the HUD's rollover pieces wait this long as they come up, for a card to take their place

**Line 1691**, after `bool        pickBothSameCard = true;`: [Activate] bBothPromptsSameCard: both hands on the one thing with an X line: the other hand shows the game's card, its X the game's

**Line 1692**, after `bool        pickBothNotInWorkshop = true;`: [Activate] bBothPromptsNotInWorkshop: no card on the other hand in workshop mode, where its button isn't Activate

**Line 1693**, after `float       pickSmoothSeconds = 0;`: [Activate] fSmoothSeconds: the pick's line eased toward the hand's over this, so a hand's shake at an edge doesn't flip it

**Line 1695**, before `int         controlHand[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };`:

Worked out from those as the settings are read: where each thing is now, 0 left and 1 right.

**Line 1700**, after `bool        pipboyMirrored = false, handHudMirrored = false;`: put on the other wrist than its offsets were given for

**Line 1702**, before `std::string mirror = "right";      // what the game window shows while stereo renders: left, right, or game (its own picture)`:

[Window]

**Line 1703**, after `std::string mirror = "right";`: what the game window shows while stereo renders: left, right, or game (its own picture)

**Line 1704**, before `bool        untieSpeedFromFPS = true;  // remove the engine's 8 ms minimum frame delta (the game runs fast above 125 fps otherwise)`:

[Game]

**Line 1706**, after `bool        physicsStepPerFrame = true;`: Havok steps once per frame by the frame's length instead of 60 Hz substeps

**Line 1707**, after `bool        physicsStepGameInVats = true;`: [Game] bPhysicsStepGameInVats: the game's 60 Hz substeps while VATS is up

**Line 1708**, after `bool        physicsStepFractional = false;`: Havok's step from the frame's real length, not the game's whole milliseconds

**Line 1709**, after `float       physicsStepFractionalWithin = 0.002f;`: s: the real length is used while it's this near the game's

**Line 1710**, before `int         logHistory = 0;        // [Debug] iLogHistory: earlier logs kept, NGVR.1.log the last (read at the start only)`:

[Debug]

**Line 1711**, after `int         logHistory = 0;`: [Debug] iLogHistory: earlier logs kept, NGVR.1.log the last (read at the start only)

**Line 1712**, after `int         dumpFrame = 0;`: write NGVR-dumps/*.bmp at this world render (counted in play, not at menus; 0 = never)

**Line 1713**, after `int         dumpPresented = 0;`: or at this presented frame (menus and loading screens included; 0 = never)

**Line 1714**, after `float       dumpAfterSeconds = 0;`: the same dump, this many seconds after a game loaded

**Line 1715**, after `bool        dumpTargets = false;`: also dump every large render target after Imagespace at that frame

**Line 1716**, after `bool        dumpDepth = false;`: also each eye's colour before the HUD, its depth and its camera, for tools/warpeye.py

**Line 1717**, after `bool        markBackBuffer = false;`: clear the back buffer to magenta after each Present (for the dumps)

**Line 1718**, after `bool        fakeHeadset = false;`: no runtime: a fixed pose, for unattended runs

**Line 1719**, after `float       fakeYawDegrees = 20;`: the fake headset's pose: yaw left positive, pitch up positive

**Line 1721**, after `float       fakePredictErrorDegrees = 0;`: [Debug] fFakePredictErrorDegrees: the fake's predicted head turned left of its waited one

**Line 1722**, after `float       fakePaceHz = 0;`: [Debug] fFakePaceHz: the fake headset's wait paced as the real one's (after the GPU's done, a period apart); 0 = off

**Line 1723**, after `float       fakePaceAfterGpuMs = 0.5f;`: [Debug] fFakePaceAfterGpuMs: how long after the GPU's done the wait returns

**Line 1724**, after `bool        fakePaceSleep = false;`: [Debug] bFakePaceSleep: that wait slept, not spun

**Line 1725**, after `bool        skipCameraUpdatePass = false;`: don't run the camera root's update pass after turning it (a test setting)

**Line 1726**, after `float       fakeLeftStickX = 0, fakeLeftStickY = 0, fakeRightStickX = 0, fakeRightStickY = 0;`: the fake headset's sticks

**Line 1727**, after `int         fakeLeftButtons = 0, fakeRightButtons = 0;`: VrButton bits held on the fake controllers

**Line 1728**, after `bool        fakeInputFromStart = false;`: sFakeInput's clock starts at the first frame rather than at a load

**Line 1729**, after `std::string fakePlayerMarker;`: [Debug] sFakePlayerMarker: "x,y", a map marker taken to be set there (QuestMarkers.cpp)

**Line 1730**, after `std::string fakeInput;`: timed changes: "6:L32 6.3:L0 8:LY1" (seconds after the game loaded, then L/R buttons or LX/LY/RX/RY sticks)

**Line 1731**, after `bool        logCamera = false;`: log the camera node tree and matrices on a few frames

**Line 1732**, after `bool        logCameraAtKeep = false;`: [Debug] bLogCameraAtKeep: the left eye's camera watched while a terminal or bench keeps the view, and a second after

**Line 1733**, after `bool        logFirstPersonCull = true;`: [Debug] bLogFirstPersonCull: who hides the first person's root and shows it again, logged (FirstPersonCull.cpp)

**Line 1734**, after `bool        logConsole = false;`: log what the game's console prints, for tests that run console commands

**Line 1735**, after `bool        logAim = false;`: [Debug] bLogAim: each shot of the player's, where it was aimed, and each hit, where it landed against that

**Line 1736**, after `bool        plantDrawListFault = false;`: [Debug] bPlantDrawListFault: once, the forward stage's ordered list given the freeze's count of 0

**Line 1737**, after `bool        plantDrawListFaultInLoop = false;`: [Debug] bPlantDrawListFaultInLoop: the same, inside the sorted draw's loop, after a pass is taken

**Line 1738**, after `std::string fakeKeyboard;`: [Debug] sFakeKeyboard: the fake headset's keyboard answers so (KeyboardLogic.h ParseFake)

**Line 1739**, after `bool        logTextInput = false;`: [Debug] bLogTextInput: each time the game asks for on-screen text input (BSPCVirtualKeyboardDevice)

**Line 1740**, after `bool        logListener = false;`: [Debug] where the game puts the sound listener, against the player and the camera, about once a second

**Line 1741**, after `bool        logExplosions = false;`: [Debug] each explosion's place, its distance from the listener, its sounds and whether they play

**Line 1742**, after `int         soundTest = 0;`: [Debug] with bLogListener: 1 drops the game's output low-pass calls on its XAudio2 voices, 2 mutes those fed PCM (play-test 26)

**Line 1743**, after `bool        logInputEvents = false;`: log the game's own input events as its receivers get them, and who calls them

**Line 1744**, after `bool        skipActionEvents = false;`: [Input] bSendActions makes its events but doesn't hand them to the game: the control for a test

**Line 1745**, after `float       dryPressesAfter = 0;`: [Debug] fDryPressesAfterSeconds: from then on what each control would send is logged, and the game gets none of it

**Line 1746**, after `std::string startupCommands;`: console commands, ';' separated, run once the main menu has been up

**Line 1748**, after `float       quitAfterSeconds = 0;`: quit this long after the startup commands ran (0 = never)

**Line 1749**, after `std::string loadedCommands;`: console commands run this long after a game has loaded (new or saved)

**Line 1751**, after `bool        dumpLights = false;`: [Debug] bDumpLights: the light nodes in the player's models and the camera's at flipbook frames

**Line 1752**, after `bool        dumpFirstPersonTree = false;`: log the first-person skeleton at the first flipbook frame

**Line 1753**, after `std::string logNodes;`: first-person nodes whose local transforms are logged each frame one moves

**Line 1754**, after `bool        logImagespace = false;`: [Debug] bLogImagespace: the image-space state at each eye's pass, every 600 world renders and as it changes

**Line 1755**, after `bool        logActivate = false;`: the prompt's text and what you carry into the log as they change

**Line 1756**, after `bool        logPickFlips = false;`: [Debug] bLogPickFlips: each change in what the game's pick meets on a hand's line, with the line

**Line 1757**, after `bool        dumpBody = false;`: the player's third- and first-person models into the log at the flipbook's frames

**Line 1758**, after `bool        logGrip = false;`: the game's own hold for the left hand, as [Hands] bTwoHandAnimationGrip reads it, every 120 frames

**Line 1759**, after `bool        logHandDamping = false;`: [Hands] bHandDamping: the right controller as read and steadied, and the hand drawn, after it jumps

**Line 1760**, after `bool        dumpHudMovie = false;`: the HUD movie's display tree into the log at each flipbook frame

**Line 1761**, after `bool        dumpFlipUi = false;`: the game's own picture, its menus drawn flat, at each flipbook frame (flipNN-ui.bmp)

**Line 1762**, after `int         dumpInterfaceTarget = -1;`: [Debug] iDumpInterfaceTarget: a game target dumped at each eye's first interface call's start and end

**Line 1763**, after `float       dumpInterfaceTargetAt = 12;`: [Debug] fDumpInterfaceTargetAt: seconds after a load

**Line 1764**, after `bool        dumpFlipLayer = false;`: [Debug] bDumpFlipLayer: the menus' layer as the panel takes it and the eyes before it, at each flipbook frame and the 3 presents after

**Line 1765**, after `std::vector<std::string> dumpMenus;`: these menus' display trees into the log at each flipbook frame, while open

**Line 1766**, after `std::vector<std::string> movieSet;`: [Debug] sMovieSet: "Menu|path.member=value" entries set on each frame, while that menu's open

**Line 1767**, after `bool        dumpButtonHints = false;`: every open menu's button hints and their members into the log at each flipbook frame

**Line 1768**, after `std::string glyphTest;`: with dumpButtonHints, each hint's icon shows a row of the alphabet in this font

**Line 1769**, after `std::string watchActor;`: hex reference id, or nearest, logged once a second: where it is and its health

**Line 1770**, after `float       vatsCritChargeTest = -1;`: [Debug] fVatsCritCharge: each time VATS opens, the critical meter set to this; below 0, left

**Line 1771**, after `std::string timedCommands;`: seconds since the game loaded:command, with | between them

**Line 1772**, after `std::string timedSettings;`: seconds since the game loaded:Section.key=value, with | between them, changed as the menu would

**Line 1773**, after `bool        saveTimedSettings = false;`: and then saved into NGVR.ini

**Line 1774**, after `std::string laterCommands;`: a second batch, for what needs the first batch to have taken effect (equipping what was added)

**Line 1777**, before `bool        weaponTest = false;                         // bEnabled`:

[WeaponTest] (developers', NGVR-dev.ini): every gun's scopes and magazines built and put in hand by keys, judged OK or NOK.

**Line 1778**, after `bool        weaponTest = false;`: bEnabled

**Line 1779**, after `std::string weaponTestKeyScope = "Insert";`: sKeyScope: the next scope

**Line 1780**, after `std::string weaponTestKeyMagazine = "Home";`: sKeyMagazine: the next magazine

**Line 1781**, after `std::string weaponTestKeyWeapon = "PageUp";`: sKeyWeapon: the next queued config, else the next gun

**Line 1782**, after `std::string weaponTestKeyOk = "Delete";`: sKeyOk

**Line 1783**, after `std::string weaponTestKeyNok = "End";`: sKeyNok: and a window for what's wrong

**Line 1784**, after `std::string weaponTestKeyAmmo = "PageDown";`: sKeyAmmo: iAmmoKey rounds of the held gun's ammo

**Line 1785**, after `int         weaponTestAmmoKey = 100;`: iAmmoKey

**Line 1786**, after `std::string weaponTestKeyClose = "Pause";`: sKeyClose: the panel put away

**Line 1787**, after `bool        weaponTestDesktop = true;`: bDesktop: tools/wtdesk's command.json read, status.json written while it's there

**Line 1788**, after `std::string weaponTestNextMarksOk = "shown";`: sNextMarksOk: shown, all or none: what the next-gun key OKs

**Line 1789**, after `bool        weaponTestWrapLines = true;`: bWrapLines: a line wider than the panel wraps, not shrinks the text

**Line 1790**, after `bool        weaponTestRedraw = true;`: bRedraw: a gun built with one drawn is put away and drawn again

**Line 1791**, after `bool        weaponTestQueueEndStops = true;`: bQueueEndStops: the next-gun key after the last queued config says so, builds nothing

**Line 1792**, after `bool        weaponTestResume = true;`: bResume: by name on from the last by name; a session's first after the last verdict by name

**Line 1793**, after `std::string weaponTestFolder = "NGVR-WeaponTest";`: sFolder: under Data\F4SE\Plugins, or a full path

**Line 1794**, after `std::string weaponTestScopeSlot = "ap_gun_Scope";`: sScopeSlot: the attach point's editor ID

**Line 1795**, after `std::string weaponTestMagazineSlot = "ap_gun_Mag";`: sMagazineSlot

**Line 1796**, after `int         weaponTestAmmo = 100;`: iAmmo: the gun's ammo topped up to this

**Line 1797**, after `float       weaponTestWidth = 0.34f;`: fWidth: the panel's width, metres

**Line 1798**, after `float       weaponTestMount[6]{ 0.0f, 0.2f, -0.7f, 15.0f, 0.0f, 0.0f };`: sMount: as [Subtitles] sMount, in a lagging frame of its own

**Line 1801**, before `std::filesystem::path PluginFile(const wchar_t* a_name);`:

A file next to the DLL.

**Line 1803**, before `Settings LoadSettings();`:

Loads Data/F4SE/Plugins/NGVR.ini (next to the DLL). Missing file or keys keep the defaults.
Logs every value, where it came from, and any line it couldn't read.

**Line 1806**, before `void RereadSettings();`:

The settings read again from what's in memory, changes not yet saved kept: for what compatibility patches gave the lists (Api.cpp).

**Line 1808**, before `int PeekLogHistory();`:

[Debug] iLogHistory, read straight from NGVR.ini before the log is open (main.cpp), 0 to 20. Logs nothing.

**Line 1810**, before `const Settings& GetSettings();`:

The settings now. A change makes a new set and the old one stays, so a reference is good for as long as it's held, but holding one
through a change keeps the old values: take it again each frame.

**Line 1813**, before `std::vector<config::Record> GetSettingRecords();`:

Every setting the code reads, with its default, what it's set to and whether it takes effect only at a start. A copy: it changes as
the settings do.

**Line 1816**, before `bool ApplySetting(std::string_view a_section, std::string_view a_key, std::string_view a_value);`:

Changes one setting while the game runs, given as it would be written in NGVR.ini. Every setting is read again with this one
changed, and the new set replaces the old at once, so nothing reads half of it. False, and nothing changed, if there's no such
setting or the value doesn't read as its type. Not written to the file until SaveSettings.

**Line 1820**, before `bool SaveSettings();`:

Writes the settings changed since NGVR.ini was read into it, each value in place, every comment kept. False if it couldn't, and
then the file is as it was.

**Line 1823**, before `void RevertSettings();`:

Reads NGVR.ini again, dropping the changes not saved.

**Line 1825**, before `std::size_t ChangedSettings();`:

How many settings have changed since NGVR.ini was read or saved.

**Line 1827**, before `std::optional<std::string> SettingText(std::string_view a_section, std::string_view a_key);`:

One setting as it's set now, as NGVR.ini would have it, or nothing if there's no such setting.

**Line 1829**, before `std::vector<std::string> ChangedSettingNames();`:

The settings changed since NGVR.ini was read or saved, as "Section.key".

**Line 1831**, before `std::filesystem::path SettingsPath();`:

NGVR.ini, beside the plugin.

**Line 1833**, before `void WatchSettingsFile();`:

[General] bWatchFile: a thread that looks at NGVR.ini's time twice a second and, once a change has held for a look, reads the file
again (ReadFileChanges). From the plugin's load, once.

**Line 1836**, before `void ReadFileChanges();`:

NGVR.ini changed on disk since NGVR last read or wrote it: each key changed in it applied as ApplySetting applies a change (not left
as a change to save), those read only at the start kept for the next one and said. Nothing if the file is as NGVR last knew it.
Before NoteGameDataReady, a change is the file's new state but applies nothing: a launcher puts back the file it started the game
with (tools/quickload.sh, ~1.5 s after the plugin's load), and that run's settings stay.

**Line 1841**, before `void NoteGameDataReady();`:

F4SE's GameDataReady (about when the main menu comes up): from here a change to NGVR.ini applies ([General] bWatchFile).
