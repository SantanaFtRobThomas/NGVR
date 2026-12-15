# Comments from src/Config.h

The comments taken out of `src/Config.h` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <vector>`:

Config.h - NGVR's settings. Every tunable in the mod lives here with its code default; NGVR.ini overrides.

**Line 24**, after `std::string backend = "openvr";`: openvr | openxr | none

**Line 32**, after `bool        ownHeadPrediction = false;`: [VR] bOwnHeadPrediction: with bWaitAtGBuffer, the head told ahead from its own samples when the runtime gives it no velocity (ALVR snaps it back: shudder)

**Line 38**, after `int         waitSite = 0;`: [VR] iWaitSite: with bWaitAtGBuffer, 0 at the left eye's G-buffer, 1 before the left eye (the camera from the wait) (dev)

**Line 45**, before `bool        perfMeter = false;          // [PerfMeter] bEnabled: the frame's CPU and GPU time against the headset's period, DLSS, the wait, reprojecti`:

[PerfMeter]: a meter beside the off hand (PerfMeter.h)

**Line 67**, after `int         blackAfterPresents = 0;`: [Stereo] iBlackAfterPresents: after this many presents in a row with no world render, while a menu needs the panel, the eyes are black with the panel (0 = never)

**Line 73**, after `std::vector<std::string> worldTargetOnlyMenus{ "ContainerMenu", "BarterMenu", "PipboyMenu", "ExamineMenu" };`: [Stereo] sWorldTargetOnlyMenus: while one is open, the eyes take worldTarget, never worldTargetOther

**Line 94**, after `float       dlssRenderFraction = 0;`: [DLSS] how much of each eye's width and height to render, instead of what sMode asks. 0 = what sMode asks. Live, under fRenderFractionMax

**Line 95**, after `float       dlssRenderFractionMax = 0;`: [DLSS] fRenderFractionMax (at load): the share of each side the render targets are made at. 0 = what the start's sMode and fRenderFraction draw

**Line 116**, after `std::vector<std::string> dlssDynamicWholeMenus{ "ContainerMenu", "BarterMenu", "ExamineMenu", "PipboyMenu", "LooksMenu", "PowerArmorModMenu" };`: [DLSS] sDynamicWholeMenus (dev): the whole size while one's open

**Line 131**, after `bool        aoForRain = true;`: [Stereo] bAoForRain: with AO and SSR both off, wet surfaces get a blank AO picture; without one the game's rain whitens them

**Line 157**, after `bool        borrowEdgeZone = false;`: [Stereo] where the left eye's first person leaves by its right edge, the rows below keep the strip past it for the right eye

**Line 158**, after `bool        borrowEdgeParts = false;`: [Stereo] the rows where the right eye's own hands, forearms and what's held reach past the left eye's right edge keep that strip too

**Line 191**, after `bool        traceUiLists = false;`: [Debug] bTraceUiLists: each emptying of a 3D menu renderer's glass-shape list, its thread, and walks it overlapped (UiLists.h); at load

**Line 204**, after `std::string pixelTrace;`: [Debug] eye,x,y,wait[,through]: one pixel's history through one eye (2 both) after that many frames or at the first dump frame, in the log

**Line 207**, after `std::string cullNodes;`: [Debug] names of nodes, under the weapon in the hand or a flame's of the player's, to leave undrawn, ',' separated

**Line 215**, after `int         singlePassTest = 0;`: [Debug] iSinglePassTest: 1 that shader's G-buffer draws doubled into a side-by-side target and compared, 2 the control, 3 by viewport index

**Line 218**, after `int         singlePassCheck = 0;`: [Debug] iSinglePassCheck: 1 every 600 frames the right eye's G-buffer drawn after and compared, 2 the control (buffer 12 not written)

**Line 220**, after `int         singlePassCopy = 0;`: [Debug] iSinglePassCopy: 1 the left eye's G-buffer copied into a side half, cleared and copied back; 2 the control, not back

**Line 221**, after `int         rightCameraBlock = 0;`: [Debug] iRightCameraBlock: 1 the right eye's G-buffer uploads of buffer 12 made from the left eye's, 2 the same with the offset change doubled (the control), 3 compared only

**Line 230**, after `bool        radialBlur = false;`: the game's, an explosion's or a hit's: a blur round the screen's middle, which in a headset turns with the head

**Line 235**, after `bool        skyOnEye = true;`: the sky's dome is centred on each eye, so it's infinitely far away (0 = on the head, as the game leaves it)

**Line 237**, after `bool        cullWholeView = true;`: between renders the camera's frustum, which the game culls the cells from, holds what both eyes see (0 = the game's narrower view)

**Line 247**, after `bool        frikArms = false;`: FRIK's arm solve: the shoulder reaches after the hand and the elbow follows the wrist (ArmLogic.h)

**Line 253**, after `bool        handDamping = false;`: FRIK's hand damping: the controllers' poses eased each frame, against shake (ArmLogic.h's Damp)

**Line 284**, after `bool        frikPosture = false;`: FRIK's posture: the torso pitches forward and the hips go back as the head comes down (PostureLogic.h)

**Line 295**, after `std::vector<std::string> bodyHideShapes{ "Helm", "Head", "Hair", "Hood", "Mask", "Cowl", "Visor", "Goggles", "Glasses", "Eyes", "Beard", "Mouth", "Wig`: and shapes named these

**Line 366**, before `bool        raiseToBlock = false;`:

[Melee] bRaiseToBlock and its fBlock settings: a melee weapon held across in front of the face is a block (BlockLogic.h).

**Line 399**, before `bool        stab = false;`:

[Melee] bStab and its settings: a thrust with a blade on sStabWeapons sticks in and holds until it's pulled out (StabLogic.h).

**Line 416**, before `bool        softBody = false;`:

[Melee] bSoftBody and its f settings: the body part a blow lands on gives and is pulled back to its animation (SoftBody.cpp, DRS's defaults).

**Line 470**, after `std::string reloadNoExtraRoundAmmo = "fallout4.esm|0c1897,fallout4.esm|01dbb7,fallout4.esm|18abdf,fallout4.esm|1025aa,fallout4.esm|0df279,fallout4.esm`: sNoExtraRoundAmmo: plugin|id, guns firing these get no extra round in the chamber (energy weapons)

**Line 478**, after `bool        reloadMagazineOnPlug = false;`: P-Mag is the magazine moved when WeaponMagazine holds nothing to see and P-Mag isn't under it

**Line 482**, after `int         reloadBoltCompanions = 2;`: [Reload] iBoltCompanions: WeaponExtra parts holding only bolt shapes move with the bolt: 0 never, 1 worked by hand, 2 on the lock too

**Line 486**, after `std::string reloadCellWeapons = "fallout4.esm|09983b:LaserRifleMicrofusionCell:x,fallout4.esm|100ae9:PlasmaCellMagazine,fallout4.esm|05a665:LaserRifle`: plugin|id:shape[:way], comma-separated: a cell, core or drum under WeaponMagazine is the magazine, with no chamber (the user's 16, 30b Q5)

**Line 489**, after `std::string reloadGateShifts = "fallout4.esm|0fd11b:0/-12/9,dlccoast.esm|010b81:-6.3/-14.1/5";`: sGateShifts: plugin|id:x/y/z, where a round goes in, moved from its gate on the gun

**Line 490**, after `std::string reloadGateNearGun = "fallout4.esm|0fd11b,dlccoast.esm|010b81,fallout4.esm|0ddb7c,ccbgsfo4046-tescan.esl|000f99";`: sGateNearGun: plugin|id, a round in within fGateCm of anywhere on the gun

**Line 491**, after `std::string reloadMagazineWays = "fallout4.esm|00463f:-x,fallout4.esm|0d1eb0:z";`: sMagazineWays: plugin|id:way, comma-separated: WeaponMagazine goes in that way, not up -z

**Line 493**, before `std::string reloadAmmoModelWeapons = "fallout4.esm|14d09e,fallout4.esm|0bd56f:WeaponMagazineChild2:gun,fallout4.esm|03f6f8:WeaponMagazineChild1,fallou`:

plugin|id[:gate], comma-separated: loaded a round at a time with the ammo's own model (bSingleRounds). The user's list, made NGVR's
default on 2026-12-01 with the Prototype Railway Rifle's entry, 221235 (playtest 30c Q2).

**Line 511**, after `std::string reloadBreechWeapons = "fallout4.esm|0ce97d:y:100,dlcnukaworld.esm|0415b3:y:100,fallout4.esm|14831b:y:100,fallout4.esm|092217:x:55,fallout4`: plugin|id:axis:degrees

**Line 516**, after `float       reloadBreechHeldUnits = 4;`: a held load's middle this far ahead of the palm along its rounds, so it's in the fingers, not the fist

**Line 527**, after `std::string reloadNearEnoughWeapons = "ccbgsfo4116-heavyflamer.esl|000809,fallout4.esm|01f669,ccsbjfo4003-grenade.esl|00004b";`: [Reload] sNearEnoughWeapons: plugin|id: seated within fInsertCm from any side, bCollide or not

**Line 528**, after `std::string reloadHammerWeapons = "dlcnukaworld.esm|0415b3,fallout4.esm|0ce97d,fallout4.esm|14831b,dlcnukaworld.esm|05221e";`: plugin|id: the guns cocked by hand (the Western, the .44, the Pipe Revolver, Nuka-World's .44)

**Line 537**, after `std::string reloadCovers = "fallout4.esm|0ff995:WeaponExtra1:80:-z,dlcnukaworld.esm|01a5be:WeaponExtra1:80:-z,fallout4.esm|0fe268:RailwayRifleLid:0:10`: sCovers: plugin|id:node:degrees:way, a cover opened while the magazine's out

**Line 550**, after `bool        reloadLearnBreeches = false;`: a gun the game reloads, without a magazine or a breech known, is watched through its reload: what turns, what comes out and goes back, saved as its sBreech in NGVR-Weapons.ini

**Line 584**, before `bool        reloadWorkPump = true;`:

[Reload] bWorkPump: the guns on sPumpWeapons are loaded a round at a time at their gate (sPumpGateNode, the round sPumpRoundNode)
and worked after every shot by the off hand drawing the forend (the gun's bolt node, which carries it) back fPumpTravelCm along
the barrel and pushing it home, both hands on the gun. The game's own pump after a shot (its sounds holding sPumpHeldSounds) waits
for the hand.

**Line 624**, after `std::string reloadWellMouths = "fallout4.esm|0e5881:3,ccbgsfo4116-heavyflamer.esl|000809:3,dlcnukaworld.esm|007bc6:2,ccsbjfo4003-grenade.esl|000152:3"`: sWellMouths: plugin|id:units, a gun's well taken in from that far down its line

**Line 647**, after `std::string reloadGunSounds = "463F:C7D65,C7D66,C7D67,C7D68|DF42E:C7D65,C7D66,C7D67,C7D68|14831C:B811A,B8119,B8117,B8118|DC8E7:E1F60,DDB83,,DDB84|D1EB`: each gun's own: gun:out,in,back,home|..., the gun in hex or as plugin|id

**Line 654**, after `std::string scopeNode = "P-Scope,P-MarksmanScope,P-Scope2";`: [Scope] sScopeNode: where the scope hangs on the gun, the first of these names the model has

**Line 728**, after `std::string throwPinModel;`: [Throw] sPinModel: a model in the off hand once the pin's out (under meshes\), or model|box: its parts in the box; empty, none

**Line 739**, after `std::string throwPinParts = "Weapons\\Grenade\\GrenadeFrag.nif|-3,1.9,-1,-0.6,4.7,0.9;DLC04\\Weapons\\RaiderGrenades\\MIRVGrenadeFrag.nif|-3,1.9,-1,-0`: [Throw] sPinParts: model|box;...: the throwable's own pin, its parts in the box taken off it at the pull

**Line 772**, after `bool        holstersTwo = true;`: [Holsters] sLayout=Two: the side slot (the game's holstering) and the chest (a pistol's); Body: sRightHip...

**Line 778**, after `float       holstersZoneChestAcrossCm = 35.0f, holstersZoneChestBottomCm = -55.0f, holstersZoneChestBackCm = -5.0f;`: fZoneChestAcrossCm, ...

**Line 803**, after `std::array<std::string, 5> holstersSlots{ "RLeg_Thigh, 8, 19, 11, 0, -90, 0, 0", "LLeg_Thigh, -8, 19, 11, 0, 90, 0, 180", "Chest, -10, 20, 0, 0, 0, -6`: [Holsters] sRightHip ... sLeftShoulder

**Line 816**, after `bool        scopeHideFirstPersonBySwitch = true;`: [Scope] bHideFirstPersonBySwitch: the game's draw-the-first-person switch off for the scope's render, no node's flags written

**Line 817**, after `float       scopeUnstickFirstPersonSeconds = 1.0f;`: [Scope] fUnstickFirstPersonSeconds: the first person's root culled this long in play with a weapon drawn is shown again; 0 = never

**Line 819**, after `bool        scopeHideFirstPersonParts = true;`: [Scope] bHideFirstPersonParts: the scope's render hides the first person's children, which the game's own pass doesn't show again

**Line 823**, after `float       scopeNightVisionLook[7]{ 0.0f, 2.5f, 1.1f, 0.8f, 0.3f, 1.0f, 0.3f };`: [Scope] sNightVisionLook: saturation, brightness, contrast, tint amount, tint red, green, blue

**Line 873**, after `float       grabYankKnock = 0;`: KnockExplosion's own push, from the player

**Line 874**, before `bool        grabFootTrip = false;`:

[Grab] bFootTrip: PLANCK's foot yank. A standing one held by one of sFootTripBones, its held point pulled more than
fFootTripUnits from where its animation has it, is knocked down, once each fFootTripCooldownSeconds, for fFootTripActionPoints.

**Line 881**, before `bool        grabStretchLetGo = true;`:

[Grab] bStretchLetGo: with bStanding, a part held (any, a foot or calf too without bFootTrip) pulled more than fStretchUnits
from where its animation has it lets go; with the hand at fStretchYankMetresPerSecond or faster (0 never) it's a yank.

**Line 889**, before `bool        grabAggression = false;`:

[Grab] bAggression: PLANCK's aggression without lines. Seconds held add up (a shove fAggressionShoveSeconds, a knock-down
fAggressionKnockSeconds); past Low a bump now and then, past High bumps in furniture too, past Assault the game's assault alarm.

**Line 892**, after `float       grabAggressionLowSeconds = 0.5f;`: PLANCK's aggressionRequiredGrabTimeLow

**Line 899**, after `bool        grabAggressionBump = true;`: PLANCK's enableBump: the game's ActionBumpedInto

**Line 902**, before `bool        grabHeldWalks = false;`:

[Grab] bHeldWalks: PLANCK's grabbed-actor movement, by the game's movement planner. Its units and numbers are PLANCK's.

**Line 910**, after `float       grabHeldWalkMostUnitsPerSecond = 300;`: NGVR's

**Line 935**, after `bool        grabPullTimeByDistance = false;`: HIGGS's pull time from the distance (HiggsLogic.h PullSeconds), not a top speed

**Line 937**, after `int         grabPullMode = 1;`: 1: the pointed thing comes at the press; 2: the press locks it and a flick toward you pulls it; 3: the flick sends it flying, a press near it catches it

**Line 1006**, before `bool        grabSmashGlass = true;`:

[Grab] bSmashGlass: a thing let go whose model is glass by name smashes as it lands fast: a sound, pieces, and it's gone.

**Line 1012**, after `std::string grabSmashSound = "Fallout4.esm|03285A";`: FXBulletImpactGlass

**Line 1013**, after `std::string grabSmashPieces = "Fallout4.esm|1C3598";`: VertibirdGlassExplosion: no damage

**Line 1017**, after `float       grabHurtLeastKg = 0.1f;`: Havok's kilograms: PLANCK's

**Line 1044**, after `std::vector<std::string> handsArmorTwoHandHide{ "LArm", "RArm" };`: [Hands] sPowerArmorTwoHandHide: in power armor, the first-person shapes named these hidden while both hands hold the gun

**Line 1047**, after `bool        mirrorByShape = true;`: [Hands] bMirrorByShape: left-handed, what's swung or thrown is in the hand as its right-hand hold looks in a mirror (MirrorLogic.h)

**Line 1048**, after `bool        mirrorGunFingers = true;`: [Hands] bMirrorGunFingers: left-handed, each hand's fingers on a gun are the other's right-handed, from the game's animation, mirrored

**Line 1049**, after `bool        twoHandReachBox = true;`: [Hands] bTwoHandReachBox: the grip takes hold in reach of the box round the gun too, not only of its barrel's line

**Line 1053**, after `bool        turnsAtWrist = true;`: [Hands] bTurnsAtWrist: a drawn gun's animation hand put on its controller, and a kick and two hands on a melee weapon turn it about that wrist

**Line 1069**, after `std::string twoHandGrips = "fallout4.esm|01f669:-9.9 -6.0 6.5 -9.9 -1.0 5.0";`: [Hands] sTwoHandGrips: plugin|id:x y z[ x y z], a weapon's own place (or stretch) for the off hand, on its node

**Line 1070**, after `bool        leftHandedSwapsPlaces = true;`: [Hands] bLeftHandedSwapsPlaces: left-handed, a gun on both lists is held by the left hand at sTwoHandGrips' place, the right at sGunHandPlaces'

**Line 1074**, after `float       gunHoldMost = 0;`: [Hands] fGunHoldMostUnits: the animation's hold of the gun farther from the hand than this is passed over for the last near one; 0 off

**Line 1083**, after `float       muzzleAwayDegrees = 45;`: [Hands] fMuzzleAwayDegrees: a projectile node turned more than this from the gun's forward: the gun's forward for shots and the laser

**Line 1088**, after `bool        placeMuzzleFlash = true;`: a shot's flash and smoke go on the gun in the hand (0 = the game's: where its animation holds the gun)

**Line 1089**, after `bool        placeBeams = false;`: the player's beams (the Gatling Laser's, the Cryolator's) start at the gun in the hand, not where its animation holds it

**Line 1091**, after `bool        placeFlames = false;`: the player's flames (the Cryolator's stream) moved, in their own update, as far and turned as the gun is from where its animation holds it

**Line 1094**, after `std::string weaponParticlesLocal = "fallout4.esm|0fa2f6,fallout4.esm|0e942b,fallout4.esm|0fe268,fallout4.esm|221235";`: [Hands] sWeaponParticlesLocal: these weapons' particle systems move with them, not the world

**Line 1097**, after `bool        firstPersonPerEye = true;`: the arms and the weapon get the eye offset too (0 = both eyes at the head: they look infinitely far)

**Line 1110**, before `bool        handHudEnabled = true;`:

[UI]
[HandHud]: pieces of the HUD on the hands and around the head.

**Line 1121**, after `bool        handHudFillHealth = true;`: HP's bar filled from the player's health until the game first does it

**Line 1138**, after `std::string on = "left";`: left, right, head, target (beside what you'd activate), hide, or overlay (stays with the rest)

**Line 1195**, after `float       consoleRegion[4]{ 0.0f, 0.58f, 1.0f, 0.42f };`: [UI] sConsoleRegion: x y w h fractions of both   // [UI] x y w h fractions of both: the part of modelLayer that goes over

**Line 1219**, after `std::string weaponKeywords = "fallout4.esm|05a665+fallout4.esm|0b2bee,dlcnukaworld.esm|01a5be-dlcnukaworld.esm|042c62,dlcnukaworld.esm|01a5be+fallout4`: [Game] sWeaponKeywords: weapon+keyword (given) or weapon-keyword (taken), plugin|id, as the data loads

**Line 1270**, after `float       workshopBuildTimescale = 0;`: [Workshop] fBuildTimescale: the game's clock while in workshop mode; 0 = as it is   // [Workshop] fMoveSpeed: the move mode's left stick, units a second at full; 0 = the game's own   // [Workshop] bOffGripRaises: in the game's move mode the other hand's grip is the pad's LB

**Line 1314**, before `bool        gunPalette = true;                 // [GunPalette] bEnabled`:

[GunPalette]: a column of buttons beside the drawn gun, each a mod's aid item, poked with the other hand (GunPalette.cpp)

**Line 1316**, after `std::string gunPaletteButtons;`: [GunPalette] sButtons: Label=item[@what the gun needs];...

**Line 1370**, after `std::string panelAnchor = "room";`: room: stays where it was put when it opened. head: follows the head.

**Line 1375**, after `bool        uiMips = true;`: UI textures carry mipmaps, so a UI bigger than it appears doesn't sparkle

**Line 1387**, after `int         visQueryJobs = 0;`: [Game] iVisQueryJobs: the culling in this many jobs, the game's four on its threads, the rest on NGVR's; 0 = four

**Line 1388**, after `int         submitThread = 0;`: [Game] iSubmitThread: the immediate context's calls: 0 straight to DXVK, 1 counted, 2 queued and replayed on the render thread, 3 queued for NGVR's thread

**Line 1389**, after `bool        guardFirstPersonCull = true;`: [Game] bGuardFirstPersonCull: the first person's root shown again as each frame starts, in first person, if the game last showed it

**Line 1424**, after `float       recentreHoldSeconds = 0.6f;`: both stick clicks held this long recentres. 0 = never.

**Line 1460**, after `std::string pipboyMode = "projected";`: projected: its screen on the panel. wrist: on the arm. none: as any menu.

**Line 1486**, after `bool        laserMouseMode = true;`: the game's menus take the mouse only with no gamepad connected, so the pad disconnects while the laser works a panel

**Line 1550**, before `std::string laserKeys[6]{ "E", "Tab", "R", "T", "None", "Esc" };   // right A, right B, left A, left B, right menu, left menu`:

Keys the other controls send while the laser works a panel, in the order of Laser's kKeyControls.

**Line 1576**, before `int         subtitlesDialogue = -1;   // [Subtitles] iDialogue: the game's Dialogue Subtitles set at load, -1 as the game has it`:

[Subtitles] the game's subtitles in VR (Subtitles.cpp)

**Line 1583**, after `bool        subtitlesOwn = false;`: [Subtitles] bOwn: NGVR draws the HUD's line itself, on a panel low in front of you, and keeps it off the HUD

**Line 1644**, after `std::string map[12];`: VR control -> gamepad button, see Input.cpp's table; filled by Config.cpp

**Line 1645**, before `bool        menuLayout = false;`:

[Input] bMenuLayout: in the game's menus each control is its own pad button (sMenuRightTrigger to sMenuLeftMenu, by the
control's place, not the setting it carries left-handed), where a menu's context has that button (RouteLogic.h).

**Line 1658**, before `bool        leftHanded = false;`:

[Hands] bLeftHanded and what goes with it (SideLogic.h). Each control's switch, in map's order: with the gun in the left hand,
that control is on the other hand. The triggers, the grips, A and X do by default; B and Y, stick clicks and menu buttons don't.

**Line 1675**, after `float       vatsNearHead = 0;`: [Input] fVatsNearHeadMetres: a control mapped to VATS works only for a press begun with its hand this near the head; 0 anywhere

**Line 1677**, after `float       powerArmorOnHandTap = 0;`: [Input] fPowerArmorOnHandTapSeconds: in power armor the on hand's Activate is cut off after this, so only the off hand's hold exits

**Line 1691**, after `bool        pickBothSameCard = true;`: [Activate] bBothPromptsSameCard: both hands on the one thing with an X line: the other hand shows the game's card, its X the game's

**Line 1693**, after `float       pickSmoothSeconds = 0;`: [Activate] fSmoothSeconds: the pick's line eased toward the hand's over this, so a hand's shake at an edge doesn't flip it

**Line 1695**, before `int         controlHand[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };`:

Worked out from those as the settings are read: where each thing is now, 0 left and 1 right.

**Line 1706**, after `bool        physicsStepPerFrame = true;`: Havok steps once per frame by the frame's length instead of 60 Hz substeps

**Line 1708**, after `bool        physicsStepFractional = false;`: Havok's step from the frame's real length, not the game's whole milliseconds

**Line 1710**, before `int         logHistory = 0;        // [Debug] iLogHistory: earlier logs kept, NGVR.1.log the last (read at the start only)`:

[Debug]

**Line 1722**, after `float       fakePaceHz = 0;`: [Debug] fFakePaceHz: the fake headset's wait paced as the real one's (after the GPU's done, a period apart); 0 = off

**Line 1727**, after `int         fakeLeftButtons = 0, fakeRightButtons = 0;`: VrButton bits held on the fake controllers

**Line 1742**, after `int         soundTest = 0;`: [Debug] with bLogListener: 1 drops the game's output low-pass calls on its XAudio2 voices, 2 mutes those fed PCM (play-test 26)

**Line 1764**, after `bool        dumpFlipLayer = false;`: [Debug] bDumpFlipLayer: the menus' layer as the panel takes it and the eyes before it, at each flipbook frame and the 3 presents after

**Line 1777**, before `bool        weaponTest = false;                         // bEnabled`:

[WeaponTest] (developers', NGVR-dev.ini): every gun's scopes and magazines built and put in hand by keys, judged OK or NOK.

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
