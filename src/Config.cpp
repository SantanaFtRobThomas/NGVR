#include "Config.h"
#include "Api.h"
#include "ApiLogic.h"
#include "ConfigDev.h"
#include "InputLogic.h"
#include "RouteLogic.h"
#include "SideLogic.h"
#include "WorkshopLogic.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <thread>
#include <tuple>

namespace ngvr
{
    namespace
    {
        // Every set of settings published, kept for the life of the process: a reader takes the newest and may hold it through a frame
        // while a newer one comes in. Each is a few kilobytes, and a new one comes only when a setting is changed.
        std::mutex                                   g_settingsMutex;   // held by whoever makes a new set: a load, a change, a save
        const Settings                               g_defaults{};
        std::vector<std::unique_ptr<const Settings>> g_published;
        std::atomic<const Settings*>                 g_current{ &g_defaults };
        config::Values                               g_values;          // the file as read, with the changes since
        std::vector<config::Record>                  g_records;
        std::vector<std::string>                     g_changed;         // "Section.key" as the code spells it, changed since the file was read
        config::Values                               g_fileValues;      // [General] bWatchFile: the file as NGVR last read or wrote it
        std::filesystem::file_time_type              g_fileTime{};      // and its time then
        std::atomic<bool>                            g_gameDataReady{ false };   // NoteGameDataReady: before it, a change applies nothing

        // Settings read only as the game starts: hooks put in or not, render targets made at their size, game settings set once. A change to
        // one is kept and saved, but takes a restart. From where each is read (Install*, Init, OnGameData, the render targets' creation).
        constexpr std::string_view kAtLoad[] = {
            "Activate.sHand", "Camera.bRecentreOnLoad", "Camera.fNearUnits", "DLSS.bEnable", "DLSS.bMipBias", "DLSS.fMipBias", "DLSS.fRenderFractionMax",
            "DLSS.iLogLevel", "DLSS.sFolder", "Debug.bBorrowAlternate", "Debug.bFakeHeadset", "Debug.bLogConsole", "Debug.bLogExplosions", "Debug.bLogInputEvents", "Debug.bLogListener", "Debug.bLogTextInput", "Debug.bMaskDepthBounds", "Debug.bPlantDrawListFault",
            "Debug.bShaderCensus", "Debug.bTraceCull", "Debug.bTraceD3dCalls", "Debug.bTraceDepth", "Debug.iSampleRenderThread", "Debug.bTraceGpu", "Debug.bTracePasses", "Debug.bTraceStages",
            "Debug.bTraceTaa", "Debug.bTraceUiBinds", "Debug.bTraceWaits", "Debug.fMaskRightEye", "Debug.iDumpFrame", "Debug.iLogHistory", "Debug.sPixelTrace",
            "Debug.sShaderReplace", "Debug.sSinglePassShader", "Debug.sSkipStage", "Game.bAlwaysActive", "Game.fAutoAimScreenPercent", "Game.bFixQuitMusicCrash", "Game.bFixQuitVatsCrash", "Game.bFixQuitHang", "Game.bFixDrawListHang", "Game.bPhysicsStepPerFrame", "Game.bPhysicsStepGameInVats", "Game.bUntieSpeedFromFPS", "Game.sGameSettings", "Game.iVisQueryJobs", "Game.iSubmitThread", "Game.sDxvkCachedResources", "General.bEnabled", "General.iLogLevel", "Grab.bKnockedDown", "Grab.bKnockedStaysDown",
            "Hands.bEnabled", "Hands.bPlaceFlames", "Hands.bViewRecoil", "Hands.bViewRecoilEquipped", "Input.bEnabled", "Input.bKeyboard", "Input.bSendActions", "Laser.bEnabled", "Lockpick.bSkip", "Lockpick.bVR", "Melee.bSoftBody", "Melee.bTouch", "Menu.fFontSize", "Menu.iPixelsHigh", "Menu.iPixelsWide", "Menu.sFonts", "Pipboy.bScreenEffects", "Pipboy.fScreenScale",
            "Quick.sFont", "Reload.bEnabled", "Scope.bSightedForScripts", "Stereo.bAmbientOcclusion", "Stereo.bAoForRain", "Stereo.bAoDepthView", "Stereo.bFoveatedShading", "Stereo.fFoveatedInner", "Stereo.fFoveatedOuter", "Debug.iFoveatedStages", "Stereo.iAoFirstPerson", "Stereo.bBorrowRightEye", "Stereo.bCullWholeView", "Stereo.bDepthOfField",
            "Stereo.bEyeSizedTargets", "Stereo.bGodRays", "Stereo.bMotionBlur", "Stereo.bScreenSpaceReflections", "Stereo.bSinglePass", "Stereo.bWaitForUiJob", "Prompts.bFixAfterAdvance", "Subtitles.iDialogue", "Subtitles.iGeneral", "Stereo.bGuardUiLists", "Debug.bTraceUiLists", "Stereo.bZPrePass",
            "Stereo.fRenderScale", "Stereo.iEyeHeight", "Stereo.iEyeWidth", "Stereo.iWorldTargetOther", "Terminal.bSkipHacking", "UI.bBenchQuickExit", "UI.bHideCrosshair", "UI.bMarkersOnOverlay", "UI.bNoMenuBlur", "UI.bNoTestCard", "UI.bSkipFeaturedItems", "UI.bUiOwnDepth", "UI.fUiMipBias", "UI.iUiWidth",
            "VATS.bFireCrit", "VATS.bFloatChance", "VATS.bGunPart", "VATS.bGunPick", "VATS.bLeaveView", "VATS.bPartsOnOverlay", "VATS.fShotAPMult", "VR.bEnabled", "VR.bRequireHeadset", "VR.sBackend", "VR.sOpenXRHandOffset", "VR.sOpenXRHandPose", "VR.sOpenXRSpace", "Workshop.bLog", "Workshop.bNoObjectLimit",
        };

        bool Named(const config::Record& a_rec, std::string_view a_section, std::string_view a_key)
        {
            return config::lower(a_rec.section) == config::lower(a_section) && config::lower(a_rec.key) == config::lower(a_key);
        }

        // Under g_settingsMutex.
        void Publish(Settings a_settings, std::vector<config::Record> a_records)
        {
            for (auto& rec : a_records) {
                for (const auto name : kAtLoad)
                    if (const auto dot = name.find('.'); Named(rec, name.substr(0, dot), name.substr(dot + 1))) rec.atLoad = true;
                rec.dev = config::IsDev(rec.section, rec.key);
            }
            g_records = std::move(a_records);
            g_published.push_back(std::make_unique<const Settings>(std::move(a_settings)));
            g_current.store(g_published.back().get(), std::memory_order_release);
        }

        std::filesystem::path IniPath()
        {
            wchar_t buf[REX::W32::MAX_PATH];
            REX::W32::GetModuleFileNameW(REX::W32::GetCurrentModule(), buf, REX::W32::MAX_PATH);
            return std::filesystem::path(buf).replace_extension(L".ini");
        }

        // "right" for "left" and back, keeping the case of the first letter; anything else as it is.
        std::string OtherSide(const std::string& a_text)
        {
            const std::string lower = config::lower(a_text);
            const auto swapped = [&](std::string_view a_from, std::string_view a_to) {
                std::string out(a_to);
                if (!a_text.empty() && a_text[0] >= 'A' && a_text[0] <= 'Z') out[0] = static_cast<char>(out[0] - 'a' + 'A');
                return out + a_text.substr(a_from.size());
            };
            if (lower.starts_with("right")) return swapped("right", "left");
            if (lower.starts_with("left")) return swapped("left", "right");
            return a_text;
        }

        // Where each thing is with [Hands] bLeftHanded and each one's switch (SideLogic.h).
        void Placed(Settings& s)
        {
            const bool lh = s.leftHanded;
            for (int i = 0; i < 12; ++i) s.controlHand[i] = hands::OnHand(hands::kControlHand[i], s.controlSwaps[i], lh);
            int roles[2]{ static_cast<int>(input::StickRoleOf(s.stickRole[0])), static_cast<int>(input::StickRoleOf(s.stickRole[1])) };
            if (s.sticksSwap && lh) std::swap(roles[0], roles[1]);
            s.stickRoleAt[0] = roles[0];
            s.stickRoleAt[1] = roles[1];
            s.gunHand = hands::Physical(1, lh);
            s.laserHandAt = hands::OnHand(s.laserHand == 0 ? 0 : 1, s.laserHandSwaps, lh);
            s.quickAheadOf = s.quickLeftAtLaser && lh ? s.laserHandAt : -1;
            s.workshopPointerHand = s.workshopPointer < 0 ? -1 : hands::OnHand(s.workshopPointer, s.workshopPointerSwaps, lh);
            const int wrist = s.pipboyHand == 1 ? 1 : 0;
            s.pipboyHandAt = hands::OnHand(wrist, s.pipboyHandSwaps, lh);
            s.pipboyMirrored = s.pipboyHandAt != wrist;
            s.handHudMirrored = s.handHudSwaps && lh;
            s.pickHandAt = s.pickHandSwaps && lh ? OtherSide(s.pickHand) : s.pickHand;
            s.reloadEjectAt = s.reloadEjectSwaps && lh ? OtherSide(s.reloadEject) : s.reloadEject;
            s.reloadLearnGunAt = s.reloadLearnGunSwaps && lh ? OtherSide(s.reloadLearnGun) : s.reloadLearnGun;
            s.moveRelativeToAt = s.sticksSwap && lh ? OtherSide(s.moveRelativeTo) : s.moveRelativeTo;
        }

        Settings Read(config::Reader& r)
        {
            Settings s;
            // [Patches] first: the lists of guns read below take what compatibility patches gave them (Api.cpp), before the INI's own.
            s.patchesEnabled = r.getBool("Patches", "bEnabled", s.patchesEnabled);
            s.patchesIgnore = r.getString("Patches", "sIgnore", s.patchesIgnore);
            r.listWith = [enabled = s.patchesEnabled, ignored = api::IgnoredOf(s.patchesIgnore)](std::string_view a_section, std::string_view a_key, std::string_view a_value) {
                if (!api::FindListKey(a_section, a_key)) return std::string(a_value);
        api::NotePlayerList(a_section, a_key, a_value);
                const auto added = api::ListAdditions(a_section, a_key, enabled, ignored);
                return added.empty() ? std::string(a_value) : api::Joined(api::SettingName(a_section, a_key), added, a_value);
            };
            s.enabled = r.getBool("General", "bEnabled", s.enabled);
            s.harnessOnly = r.getBool("General", "bHarnessOnly", s.harnessOnly);
            s.logLevel = r.getInt("General", "iLogLevel", s.logLevel);
            s.watchFile = r.getBool("General", "bWatchFile", s.watchFile);
            s.vrEnabled = r.getBool("VR", "bEnabled", s.vrEnabled);
            s.backend = r.getString("VR", "sBackend", s.backend);
            s.latePoseWait = r.getBool("VR", "bLatePoseWait", s.latePoseWait);
            s.lateHandoff = r.getBool("VR", "bLateHandoff", s.lateHandoff);
            s.waitAtGBuffer = r.getBool("VR", "bWaitAtGBuffer", s.waitAtGBuffer);
            s.waitWhenLate = r.getBool("VR", "bWaitWhenLate", s.waitWhenLate);
            s.waitLateShare = std::clamp(r.getFloat("VR", "fWaitLateShare", s.waitLateShare), 0.0f, 0.5f);
            s.waitFirstProbeSeconds = std::clamp(r.getFloat("VR", "fWaitFirstProbeSeconds", s.waitFirstProbeSeconds), 0.5f, 600.0f);
            s.waitMaxProbeSeconds = std::clamp(r.getFloat("VR", "fWaitMaxProbeSeconds", s.waitMaxProbeSeconds), s.waitFirstProbeSeconds, 3600.0f);
            s.ownHeadPrediction = r.getBool("VR", "bOwnHeadPrediction", s.ownHeadPrediction);
            s.ownHeadGain = std::clamp(r.getFloat("VR", "fOwnHeadGain", s.ownHeadGain), 0.0f, 2.0f);
            s.ownHeadWindowMs = std::clamp(r.getFloat("VR", "fOwnHeadWindowMs", s.ownHeadWindowMs), 5.0f, 200.0f);
            s.submitPredictedPose = r.getBool("VR", "bSubmitPredictedPose", s.submitPredictedPose);
            s.markSubmittedPose = r.getBool("VR", "bMarkSubmittedPose", s.markSubmittedPose);
            s.waitSite = std::clamp(r.getInt("VR", "iWaitSite", s.waitSite), 0, 1);
            s.logHeadPoses = r.getBool("VR", "bLogHeadPoses", s.logHeadPoses);
            s.openxrHandPose = config::lower(r.getString("VR", "sOpenXRHandPose", s.openxrHandPose));
            s.openxrHandOffset = r.getString("VR", "sOpenXRHandOffset", s.openxrHandOffset);
            s.openxrSpace = config::lower(r.getString("VR", "sOpenXRSpace", s.openxrSpace));
            s.requireHeadset = r.getBool("VR", "bRequireHeadset", s.requireHeadset);
            s.shutdownOnQuit = r.getBool("VR", "bShutdownOnQuit", s.shutdownOnQuit);
            s.holdHeadWhenOff = r.getBool("VR", "bHoldHeadWhenOff", s.holdHeadWhenOff);
            s.headTracking = r.getBool("Camera", "bHeadTracking", s.headTracking);
            s.treeEditsBetweenRenders = r.getBool("Camera", "bTreeEditsBetweenRenders", s.treeEditsBetweenRenders);
            s.heightFromHeadset = r.getBool("Camera", "bHeightFromHeadset", s.heightFromHeadset);
            s.heightOffset = r.getFloat("Camera", "fHeightOffset", s.heightOffset);
            s.sneakDropCm = std::clamp(r.getFloat("Camera", "fSneakDropCm", s.sneakDropCm), 0.0f, 100.0f);
            s.powerArmorHeightOffset = r.getFloat("Camera", "fPowerArmorHeightOffset", s.powerArmorHeightOffset);
            s.powerArmorHeightHeld = r.getBool("Camera", "bPowerArmorHeightHeld", s.powerArmorHeightHeld);
            s.worldScale = r.getFloat("Camera", "fWorldScale", s.worldScale);
            s.cameraForwardAxis = r.getInt("Camera", "iForwardAxis", s.cameraForwardAxis);
            s.cameraUpAxis = r.getInt("Camera", "iUpAxis", s.cameraUpAxis);
            s.cameraRightAxis = r.getInt("Camera", "iRightAxis", s.cameraRightAxis);
            s.eyesBeforeUI = r.getBool("Stereo", "bEyesBeforeUI", s.eyesBeforeUI);
            s.blackAfterPresents = std::max(0, static_cast<int>(r.getInt("Stereo", "iBlackAfterPresents", s.blackAfterPresents)));
            s.stereo = r.getBool("Stereo", "bStereo", s.stereo);
            s.stereoLockImagespace = r.getBool("Stereo", "bLockImagespace", s.stereoLockImagespace);
            s.stereoWaitForUiJob = r.getBool("Stereo", "bWaitForUiJob", s.stereoWaitForUiJob);
            s.guardUiLists = r.getBool("Stereo", "bGuardUiLists", s.guardUiLists);
            s.worldTarget = r.getInt("Stereo", "iWorldTarget", s.worldTarget);
            s.worldTargetOther = std::clamp(static_cast<int>(r.getInt("Stereo", "iWorldTargetOther", s.worldTargetOther)), -1, 100);
            s.uprightParticles = r.getBool("Stereo", "bUprightParticles", s.uprightParticles);
            s.lateHeadPose = r.getBool("Stereo", "bLateHeadPose", s.lateHeadPose);
            s.logHeadLag = r.getBool("Debug", "bLogHeadLag", s.logHeadLag);
            s.logEyeHistory = r.getBool("Debug", "bLogEyeHistory", s.logEyeHistory);
            s.logHeadLagAfter = std::max(0.0f, r.getFloat("Debug", "fLogHeadLagAfterSeconds", s.logHeadLagAfter));
            s.logSlowWorkMs = std::max(0.0f, r.getFloat("Debug", "fLogSlowWorkMs", s.logSlowWorkMs));
            s.traceAfterPause = std::clamp(r.getInt("Debug", "iTraceAfterPause", s.traceAfterPause), 0, 600);
            s.useEyeFrustum = r.getBool("Stereo", "bUseEyeFrustum", s.useEyeFrustum);
            s.disableTAA = r.getBool("Stereo", "bDisableTAA", s.disableTAA);
            s.edgeAntialias = r.getBool("Stereo", "bEdgeAntialias", s.edgeAntialias);
            s.bokehDepthOfField = r.getBool("Stereo", "bBokehDepthOfField", s.bokehDepthOfField);
            s.depthOfField = r.getBool("Stereo", "bDepthOfField", s.depthOfField);
            s.motionBlur = r.getBool("Stereo", "bMotionBlur", s.motionBlur);
            s.radialBlur = r.getBool("Stereo", "bRadialBlur", s.radialBlur);
            s.godRays = r.getBool("Stereo", "bGodRays", s.godRays);
            s.precull = r.getInt("Stereo", "iPrecull", s.precull);
            s.eyeOffsetScale = r.getFloat("Stereo", "fEyeOffsetScale", s.eyeOffsetScale);
            s.beginSecondEye = r.getBool("Stereo", "bBeginSecondEye", s.beginSecondEye);
            s.clearZPrepass = r.getBool("Stereo", "bClearZPrepass", s.clearZPrepass);
            s.zPrePass = r.getBool("Stereo", "bZPrePass", s.zPrePass);
            s.normalAwayLimit = std::clamp(r.getFloat("Stereo", "fNormalAwayLimit", s.normalAwayLimit), 0.0f, 0.99f);
            s.screenSpaceReflections = r.getBool("Stereo", "bScreenSpaceReflections", s.screenSpaceReflections);
            s.ambientOcclusion = r.getBool("Stereo", "bAmbientOcclusion", s.ambientOcclusion);
            s.aoForRain = r.getBool("Stereo", "bAoForRain", s.aoForRain);
            s.aoRunsInWet = r.getBool("Stereo", "bAoRunsInWet", s.aoRunsInWet);
            s.sharpen = std::clamp(r.getFloat("Stereo", "fSharpen", s.sharpen), 0.0f, 1.0f);
            s.sunShadowsOnce = r.getBool("Stereo", "bSunShadowsOnce", s.sunShadowsOnce);
            s.rightEyeLights = r.getBool("Stereo", "bRightEyeLights", s.rightEyeLights);
            s.borrowRightEye = r.getBool("Stereo", "bBorrowRightEye", s.borrowRightEye);
            s.borrowAoDepth = r.getBool("Stereo", "bBorrowAoDepth", s.borrowAoDepth);
            s.borrowAoNormals = r.getBool("Stereo", "bBorrowAoNormals", s.borrowAoNormals);
            s.aoOwnHistory = r.getBool("Stereo", "bAoOwnHistory", s.aoOwnHistory);
            s.aoFirstPerson = std::clamp(r.getInt("Stereo", "iAoFirstPerson", s.aoFirstPerson), 0, 1);
            s.aoDepthView = r.getBool("Stereo", "bAoDepthView", s.aoDepthView);
            s.aoLeftEyeOnly = r.getBool("Debug", "bAoLeftEyeOnly", s.aoLeftEyeOnly);
            s.singlePass = r.getBool("Stereo", "bSinglePass", s.singlePass);
            s.foveatedShading = r.getBool("Stereo", "bFoveatedShading", s.foveatedShading);
            s.foveatedInner = std::max(0.0f, r.getFloat("Stereo", "fFoveatedInner", s.foveatedInner));
            s.foveatedOuter = std::max(s.foveatedInner, r.getFloat("Stereo", "fFoveatedOuter", s.foveatedOuter));
            s.foveatedStages = r.getInt("Debug", "iFoveatedStages", s.foveatedStages);
            s.foveatedForward = r.getBool("Stereo", "bFoveatedForward", s.foveatedForward);
            s.borrowColourTarget = r.getInt("Stereo", "iBorrowColourTarget", s.borrowColourTarget);
            s.borrowFirstPersonDepth = std::clamp(r.getFloat("Stereo", "fBorrowFirstPersonDepth", s.borrowFirstPersonDepth), 0.0f, 0.5f);
            s.borrowFirstPersonNear = std::clamp(r.getFloat("Stereo", "fBorrowFirstPersonNear", s.borrowFirstPersonNear), 0.02f, 10.0f);
            s.borrowNearMetres = std::clamp(r.getFloat("Stereo", "fBorrowNearMetres", s.borrowNearMetres), 0.1f, 100.0f);
            s.borrowMargin = std::clamp(r.getInt("Stereo", "iBorrowMargin", s.borrowMargin), 0, 512);
            s.borrowEdgeZone = r.getBool("Stereo", "bBorrowEdgeZone", s.borrowEdgeZone);
            s.borrowEdgeParts = r.getBool("Stereo", "bBorrowEdgeParts", s.borrowEdgeParts);
            s.borrowCrackWidth = std::clamp(r.getInt("Stereo", "iBorrowCrackWidth", s.borrowCrackWidth), 0, 4);
            s.borrowHighlight = r.getBool("Stereo", "bBorrowHighlight", s.borrowHighlight);
            s.borrowBeforeForward = r.getBool("Stereo", "bBorrowBeforeForward", s.borrowBeforeForward);
            s.borrowBeforeForwardOwnSky = r.getBool("Stereo", "bBorrowBeforeForwardOwnSky", s.borrowBeforeForwardOwnSky);
            s.borrowWaterTarget = r.getBool("Stereo", "bBorrowWaterTarget", s.borrowWaterTarget);
            s.borrowHighlightTarget = std::clamp(r.getInt("Stereo", "iBorrowHighlightTarget", s.borrowHighlightTarget), -1, 100);
            s.borrowMotionFix = r.getBool("Stereo", "bBorrowMotionFix", s.borrowMotionFix);
            s.borrowCrackTolerance = std::clamp(r.getFloat("Stereo", "fBorrowCrackTolerance", s.borrowCrackTolerance), 0.0f, 1.0f);
            s.skyOnEye = r.getBool("Stereo", "bSkyOnEye", s.skyOnEye);
            s.cullPerEye = r.getBool("Stereo", "bCullPerEye", s.cullPerEye);
            s.cullWholeView = r.getBool("Stereo", "bCullWholeView", s.cullWholeView);
            s.cullMargin = r.getFloat("Stereo", "fCullMargin", s.cullMargin);
            s.firstPersonPerEye = r.getBool("Stereo", "bFirstPersonPerEye", s.firstPersonPerEye);
            s.firstPersonInWorld = r.getBool("Stereo", "bFirstPersonInWorld", s.firstPersonInWorld);
            s.firstPersonOwnFrustum = r.getBool("Stereo", "bFirstPersonOwnFrustum", s.firstPersonOwnFrustum);
            s.imageSpaceTailUnbind = r.getBool("Stereo", "bImageSpaceTailUnbind", s.imageSpaceTailUnbind);
            s.keepScreenMenus = r.getString("Stereo", "sKeepScreenMenus", s.keepScreenMenus);
            s.interfaceOnceMenus = r.getString("Stereo", "sInterfaceOnceMenus", s.interfaceOnceMenus);
            s.interfaceLayersOnce = r.getBool("Stereo", "bInterfaceLayersOnce", s.interfaceLayersOnce);
            s.imageSpaceTailOnce = r.getBool("Stereo", "bImageSpaceTailOnce", s.imageSpaceTailOnce);
            s.handsEnabled = r.getBool("Hands", "bEnabled", s.handsEnabled);
            s.gripPitch = r.getFloat("Hands", "fGripPitchDegrees", s.gripPitch);
            s.gripYaw = r.getFloat("Hands", "fGripYawDegrees", s.gripYaw);
            s.gripRoll = r.getFloat("Hands", "fGripRollDegrees", s.gripRoll);
            s.gripX = r.getFloat("Hands", "fGripRight", s.gripX);
            s.gripY = r.getFloat("Hands", "fGripUp", s.gripY);
            s.gripZ = r.getFloat("Hands", "fGripBack", s.gripZ);
            s.armScale = r.getFloat("Hands", "fArmScale", s.armScale);
            s.powerArmorForearmScale = std::clamp(r.getFloat("Hands", "fPowerArmorForearmScale", s.powerArmorForearmScale), 0.1f, 2.0f);
            s.elbowOut = r.getFloat("Hands", "fElbowOut", s.elbowOut);
            s.elbowBack = r.getFloat("Hands", "fElbowBack", s.elbowBack);
            s.elbowDown = r.getFloat("Hands", "fElbowDown", s.elbowDown);
            s.forearmTwist = r.getFloat("Hands", "fForearmTwist", s.forearmTwist);
            s.handParentFromSkeleton = r.getBool("Hands", "bHandParentFromSkeleton", s.handParentFromSkeleton);
            s.frikArms = r.getBool("Hands", "bFrikArms", s.frikArms);
            s.logArms = r.getBool("Hands", "bLogArms", s.logArms);
            s.wristAwareElbow = r.getBool("Hands", "bWristAwareElbow", s.wristAwareElbow);
            s.leftHanded = r.getBool("Hands", "bLeftHanded", s.leftHanded);
            s.wrist.bendFreeDegrees = std::clamp(r.getFloat("Hands", "fWristBendFreeDegrees", s.wrist.bendFreeDegrees), 0.0f, 90.0f);
            s.wrist.rollFreeDegrees = std::clamp(r.getFloat("Hands", "fWristRollFreeDegrees", s.wrist.rollFreeDegrees), 0.0f, 180.0f);
            s.wrist.rollWeight = std::clamp(r.getFloat("Hands", "fWristRollWeight", s.wrist.rollWeight), 0.0f, 10.0f);
            s.wrist.stayWeight = std::clamp(r.getFloat("Hands", "fWristStayWeight", s.wrist.stayWeight), 0.0f, 10.0f);
            s.wrist.retention = std::clamp(r.getFloat("Hands", "fWristTurnRetention", s.wrist.retention), 0.0f, 0.99f);
            s.wrist.elbowInMostDegrees = std::clamp(r.getFloat("Hands", "fElbowInMostDegrees", s.wrist.elbowInMostDegrees), 0.0f, 180.0f);
            s.wrist.elbowOutMostDegrees = std::clamp(r.getFloat("Hands", "fElbowOutMostDegrees", s.wrist.elbowOutMostDegrees), 0.0f, 180.0f);
            s.wrist.elbowPastWeight = std::clamp(r.getFloat("Hands", "fElbowPastWeight", s.wrist.elbowPastWeight), 0.0f, 100.0f);
            s.frikArm.shoulderReach = std::clamp(r.getFloat("Hands", "fArmShoulderReach", s.frikArm.shoulderReach), 0.0f, 0.5f);
            s.frikArm.shoulderDownwardDamp = std::clamp(r.getFloat("Hands", "fArmShoulderDownwardDamp", s.frikArm.shoulderDownwardDamp), 0.0f, 1.0f);
            s.frikArm.minFlexionDegrees = std::clamp(r.getFloat("Hands", "fArmElbowMinFlexionDegrees", s.frikArm.minFlexionDegrees), 0.0f, 60.0f);
            s.frikArm.maxFlexionDegrees = std::clamp(r.getFloat("Hands", "fArmElbowMaxFlexionDegrees", s.frikArm.maxFlexionDegrees), 0.0f, 175.0f);
            s.frikArm.twistWindowMinDegrees = std::clamp(r.getFloat("Hands", "fArmTwistWindowMinDegrees", s.frikArm.twistWindowMinDegrees), 0.0f, 140.0f);
            s.frikArm.smoothBlends = r.getBool("Hands", "bArmSmoothBlends", s.frikArm.smoothBlends);
            s.frikArm.twistRetention = std::clamp(r.getFloat("Hands", "fArmTwistRetention", s.frikArm.twistRetention), 0.0f, 0.99f);
            s.frikArm.zoneScale = std::clamp(r.getFloat("Hands", "fArmZoneScale", s.frikArm.zoneScale), 0.25f, 4.0f);
            s.handDamping = r.getBool("Hands", "bHandDamping", s.handDamping);
            s.untrackedAtSide = r.getBool("Hands", "bUntrackedAtSide", s.untrackedAtSide);
            s.untrackedHoldSeconds = std::clamp(r.getFloat("Hands", "fUntrackedHoldSeconds", s.untrackedHoldSeconds), 0.0f, 10.0f);
            s.untrackedDropSeconds = std::clamp(r.getFloat("Hands", "fUntrackedDropSeconds", s.untrackedDropSeconds), 0.0f, 10.0f);
            s.untrackedSide = std::clamp(r.getFloat("Hands", "fUntrackedSide", s.untrackedSide), -1.0f, 1.0f);
            s.untrackedDown = std::clamp(r.getFloat("Hands", "fUntrackedDown", s.untrackedDown), -1.0f, 2.0f);
            s.untrackedForward = std::clamp(r.getFloat("Hands", "fUntrackedForward", s.untrackedForward), -1.0f, 1.0f);
            s.handDampingRotation = std::clamp(r.getFloat("Hands", "fHandDampingRotation", s.handDampingRotation), 0.0f, 0.95f);
            s.handDampingTranslation = std::clamp(r.getFloat("Hands", "fHandDampingTranslation", s.handDampingTranslation), 0.0f, 0.95f);
            s.meleePitch = r.getFloat("Hands", "fMeleeGripPitchDegrees", s.meleePitch);
            s.meleeYaw = r.getFloat("Hands", "fMeleeGripYawDegrees", s.meleeYaw);
            s.meleeRoll = r.getFloat("Hands", "fMeleeGripRollDegrees", s.meleeRoll);
            s.meleeX = r.getFloat("Hands", "fMeleeGripRight", s.meleeX);
            s.meleeY = r.getFloat("Hands", "fMeleeGripUp", s.meleeY);
            s.meleeZ = r.getFloat("Hands", "fMeleeGripBack", s.meleeZ);
            s.swungTurnPitch = std::clamp(r.getFloat("Hands", "fSwungTurnPitchDegrees", s.swungTurnPitch), -180.0f, 180.0f);
            s.swungTurnYaw = std::clamp(r.getFloat("Hands", "fSwungTurnYawDegrees", s.swungTurnYaw), -180.0f, 180.0f);
            s.swungTurnRoll = std::clamp(r.getFloat("Hands", "fSwungTurnRollDegrees", s.swungTurnRoll), -180.0f, 180.0f);
            s.strayWeaponInHand = r.getBool("Hands", "bStrayWeaponInHand", s.strayWeaponInHand);
            s.adjustHoldSeconds = r.getFloat("Hands", "fAdjustHoldSeconds", s.adjustHoldSeconds);
            s.adjustDegreesPerSecond = r.getFloat("Hands", "fAdjustDegreesPerSecond", s.adjustDegreesPerSecond);
            s.adjustMetresPerSecond = r.getFloat("Hands", "fAdjustMetresPerSecond", s.adjustMetresPerSecond);
            s.fingers = r.getBool("Hands", "bFingers", s.fingers);
            s.fingerSeconds = r.getFloat("Hands", "fFingerSeconds", s.fingerSeconds);
            s.fingerRestCurl = r.getFloat("Hands", "fFingerRestCurl", s.fingerRestCurl);
            s.fingerTouchCurl = r.getFloat("Hands", "fFingerTouchCurl", s.fingerTouchCurl);
            s.thumbCurlA = r.getFloat("Hands", "fThumbCurlA", s.thumbCurlA);
            s.thumbCurlB = r.getFloat("Hands", "fThumbCurlB", s.thumbCurlB);
            s.thumbCurlStick = r.getFloat("Hands", "fThumbCurlStick", s.thumbCurlStick);
            s.bodyEnabled = r.getBool("Body", "bEnabled", s.bodyEnabled);
            s.bodyPowerArmor = r.getBool("Body", "bPowerArmor", s.bodyPowerArmor);
            s.bodyHeadFollowsGaze = r.getBool("Body", "bHeadFollowsGaze", s.bodyHeadFollowsGaze);
            s.bodyHideHead = r.getBool("Body", "bHideHead", s.bodyHideHead);
            s.bodyHideWeapon = r.getBool("Body", "bHideWeapon", s.bodyHideWeapon);
            s.bodyArms = r.getBool("Body", "bArms", s.bodyArms);
            s.bodyHideLowPipboy = r.getBool("Body", "bHideLowPipboy", s.bodyHideLowPipboy);
            s.bodyHideHands = r.getBool("Body", "bHideHands", s.bodyHideHands);
            s.bodyFoldFirstPersonArm = r.getBool("Body", "bFoldFirstPersonArm", s.bodyFoldFirstPersonArm);
            s.bodyFirstPersonArmFollows = r.getBool("Body", "bFirstPersonArmFollows", s.bodyFirstPersonArmFollows);
            s.bodyFirstPersonForearmKeepsLength = r.getBool("Body", "bFirstPersonForearmKeepsLength", s.bodyFirstPersonForearmKeepsLength);
            s.bodyLogFace = r.getBool("Body", "bLogFace", s.bodyLogFace);
            s.bodyKneeOut = r.getFloat("Body", "fKneeOut", s.bodyKneeOut);
            s.bodyWalk.threshold = r.getFloat("Body", "fStepWhenUnits", s.bodyWalk.threshold);
            s.bodyWalk.stride = r.getFloat("Body", "fStrideUnits", s.bodyWalk.stride);
            s.bodyWalk.leastSeconds = r.getFloat("Body", "fStepLeastSeconds", s.bodyWalk.leastSeconds);
            s.bodyWalk.mostSeconds = r.getFloat("Body", "fStepMostSeconds", s.bodyWalk.mostSeconds);
            s.bodyWalk.height = r.getFloat("Body", "fStepHeightUnits", s.bodyWalk.height);
            s.bodyWalk.snap = r.getFloat("Body", "fStepSnapUnits", s.bodyWalk.snap);
            s.bodyFeetOnGround = r.getBool("Body", "bFeetOnGround", s.bodyFeetOnGround);
            s.bodyFootRayUp = r.getFloat("Body", "fFootRayUpUnits", s.bodyFootRayUp);
            s.bodyFootRayDown = r.getFloat("Body", "fFootRayDownUnits", s.bodyFootRayDown);
            s.bodyFootMost = r.getFloat("Body", "fFootMostUnits", s.bodyFootMost);
            s.bodyHipDropMost = r.getFloat("Body", "fHipDropMostUnits", s.bodyHipDropMost);
            s.bodyCrouchMost = r.getFloat("Body", "fCrouchMostUnits", s.bodyCrouchMost);
            s.frikPosture = r.getBool("Body", "bFrikPosture", s.frikPosture);
            s.posture.degrees = std::clamp(r.getFloat("Body", "fPostureDegrees", s.posture.degrees), 0.0f, 180.0f);
            s.posture.lookDownShare = std::clamp(r.getFloat("Body", "fPostureLookDownShare", s.posture.lookDownShare), 0.0f, 1.0f);
            s.posture.outsidePowerArmor = std::clamp(r.getFloat("Body", "fPostureOutsidePowerArmor", s.posture.outsidePowerArmor), 0.5f, 4.0f);
            s.nearUnits = r.getFloat("Camera", "fNearUnits", s.nearUnits);
            {
                const std::string slots = r.getString("Body", "sHideSlots", "30,31,32,46,47,48,49,52");
                std::string_view rest = slots;
                s.bodyHideSlots.clear();
                while (!rest.empty()) {
                    const auto comma = rest.find(',');
                    int slot = 0;
                    if (config::parseInt(config::trim(rest.substr(0, comma)), slot)) s.bodyHideSlots.push_back(slot);
                    rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
                }
            }
            for (auto [key, list] : { std::pair{ "sHideShapes", &s.bodyHideShapes }, std::pair{ "sPowerArmorHideShapes", &s.bodyArmorHideShapes } })
            if (const std::string shapes = r.getString("Body", key, "?"); shapes != "?") {   // left empty, nothing's hidden by name
                list->clear();
                std::string_view rest = shapes;
                while (!rest.empty()) {
                    const auto comma = rest.find(',');
                    if (const auto name = config::trim(rest.substr(0, comma)); !name.empty()) list->emplace_back(name);
                    if (comma == std::string_view::npos) break;
                    rest.remove_prefix(comma + 1);
                }
            }
            s.bodyEyeAhead = r.getFloat("Body", "fEyeAheadUnits", s.bodyEyeAhead);
            s.bodyEyeAbove = r.getFloat("Body", "fEyeAboveUnits", s.bodyEyeAbove);
            s.bodyLeanUnits = r.getFloat("Body", "fLeanUnits", s.bodyLeanUnits);
            s.bodyLeanMostDegrees = r.getFloat("Body", "fLeanMostDegrees", s.bodyLeanMostDegrees);
            s.bodyUp = r.getFloat("Body", "fUpUnits", s.bodyUp);
            s.bodyScale = r.getFloat("Body", "fScale", s.bodyScale);
            s.bodyScaleLeast = r.getFloat("Body", "fScaleLeast", s.bodyScaleLeast);
            s.bodyScaleMost = r.getFloat("Body", "fScaleMost", s.bodyScaleMost);
            s.bodyYawDeadzoneDegrees = r.getFloat("Body", "fYawDeadzoneDegrees", s.bodyYawDeadzoneDegrees);
            s.bodyYawDegreesPerSecond = r.getFloat("Body", "fYawDegreesPerSecond", s.bodyYawDegreesPerSecond);
            s.bodySelfieMetres = r.getFloat("Body", "fSelfieMetres", s.bodySelfieMetres);
            s.looksThirdPerson = r.getBool("Looks", "bThirdPerson", s.looksThirdPerson);
            s.looksDoneOnRightGrip = r.getBool("Looks", "bDoneOnRightGrip", s.looksDoneOnRightGrip);
            s.looksNextOnLeftGrip = r.getBool("Looks", "bNextOnLeftGrip", s.looksNextOnLeftGrip);
            s.looksGripsMenus = r.getBool("Looks", "bGripsAreTheMenus", s.looksGripsMenus);
            s.looksNoFaceScreen = r.getBool("Looks", "bNoFaceScreen", s.looksNoFaceScreen);
            s.looksAheadUnits = std::clamp(r.getFloat("Looks", "fAheadUnits", s.looksAheadUnits), 0.0f, 500.0f);
            s.looksSettleSeconds = std::clamp(r.getFloat("Looks", "fSettleSeconds", s.looksSettleSeconds), 0.0f, 5.0f);
            s.pickHand = r.getString("Activate", "sHand", s.pickHand);
            s.viewRecoil = r.getBool("Hands", "bViewRecoil", s.viewRecoil);
            s.viewRecoilEquipped = r.getBool("Hands", "bViewRecoilEquipped", s.viewRecoilEquipped);
            s.skipEquipAnimation = r.getBool("Hands", "bSkipEquipAnimation", s.skipEquipAnimation);
            s.equipAnimationSpeed = std::clamp(r.getFloat("Hands", "fEquipAnimationSpeed", s.equipAnimationSpeed), 1.0f, 10.0f);
            s.recoilPitchDegrees = r.getFloat("Hands", "fRecoilPitchDegrees", s.recoilPitchDegrees);
            s.recoilBack = r.getFloat("Hands", "fRecoilBack", s.recoilBack);
            s.recoilReturnSeconds = r.getFloat("Hands", "fRecoilReturnSeconds", s.recoilReturnSeconds);
            s.physicsEnabled = r.getBool("Physics", "bEnabled", s.physicsEnabled);
            s.physicsHands = r.getBool("Physics", "bHands", s.physicsHands);
            s.handsAtView = r.getBool("Physics", "bHandsAtView", s.handsAtView);
            s.physicsLayer = std::clamp(r.getInt("Physics", "iLayer", s.physicsLayer), 0, 63);
            // A list of layers, or what it was if the setting isn't there.
            const auto layers = [&](const char* a_key, std::vector<int>& a_out) {
                std::string fallback;
                for (const int layer : a_out) fallback += (fallback.empty() ? "" : ",") + std::to_string(layer);
                std::string rest = r.getString("Physics", a_key, fallback);
                a_out.clear();
                while (!rest.empty()) {
                    const auto comma = rest.find(',');
                    int layer = 0;
                    if (config::parseInt(config::trim(rest.substr(0, comma)), layer)) a_out.push_back(layer);
                    if (comma == std::string::npos) break;
                    rest.erase(0, comma + 1);
                }
            };
            layers("sCollidesWith", s.physicsCollidesWith);
            s.physicsWeapon = r.getBool("Physics", "bWeapon", s.physicsWeapon);
            s.physicsWeaponLayer = std::clamp(r.getInt("Physics", "iWeaponLayer", s.physicsWeaponLayer), 0, 63);
            layers("sWeaponCollidesWith", s.physicsWeaponCollidesWith);
            s.physicsWeaponRadius = r.getFloat("Physics", "fWeaponRadiusUnits", s.physicsWeaponRadius);
            s.physicsGunBehind = r.getFloat("Physics", "fGunBehindUnits", s.physicsGunBehind);
            s.weaponLineMost = std::max(r.getFloat("Physics", "fWeaponLineMostUnits", s.weaponLineMost), 0.0f);
            s.weaponLineStillSeconds = std::clamp(r.getFloat("Physics", "fWeaponLineStillSeconds", s.weaponLineStillSeconds), 0.0f, 10.0f);
            s.weaponLineMove = std::max(r.getFloat("Physics", "fWeaponLineMoveUnits", s.weaponLineMove), 0.0f);
            s.weaponLineFromMeshes = r.getBool("Physics", "bWeaponLineFromMeshes", s.weaponLineFromMeshes);
            s.physicsWeaponShape = r.getBool("Physics", "bWeaponShape", s.physicsWeaponShape);
            s.physicsWeaponShapeMost = std::clamp(r.getInt("Physics", "iWeaponShapeMostParts", s.physicsWeaponShapeMost), 1, 32);
            s.physicsWeaponShapeLeast = std::clamp(r.getFloat("Physics", "fWeaponShapeLeastUnits", s.physicsWeaponShapeLeast), 0.0f, 100.0f);
            s.physicsWeaponShapeRadius = std::clamp(r.getFloat("Physics", "fWeaponShapeRadiusUnits", s.physicsWeaponShapeRadius), 0.0f, 5.0f);
            s.physicsWeaponPartsPerFrame = std::clamp(r.getInt("Physics", "iWeaponPartsPerFrame", s.physicsWeaponPartsPerFrame), 0, 32);
            s.physicsWeaponHullDirections = std::clamp(r.getInt("Physics", "iWeaponHullDirections", s.physicsWeaponHullDirections), 0, 4096);
            s.gunStopsAtWalls = r.getBool("Physics", "bGunStopsAtWalls", s.gunStopsAtWalls);
            s.meleeStopsAtWalls = r.getBool("Physics", "bMeleeStopsAtWalls", s.meleeStopsAtWalls);
            s.gunRayLayer = std::clamp(r.getInt("Physics", "iGunRayLayer", s.gunRayLayer), 0, 63);
            layers("sGunStopsAt", s.gunStopLayers);
            s.gunWallMargin = r.getFloat("Physics", "fGunWallMarginUnits", s.gunWallMargin);
            s.gunPushSeconds = r.getFloat("Physics", "fGunPushSeconds", s.gunPushSeconds);
            s.bipod = r.getBool("Physics", "bBipod", s.bipod);
            s.bipodReach = std::clamp(r.getFloat("Physics", "fBipodReachUnits", s.bipodReach), 0.0f, 50.0f);
            s.bipodBreak = std::clamp(r.getFloat("Physics", "fBipodBreakUnits", s.bipodBreak), 1.0f, 500.0f);
            s.bipodReturnSeconds = std::clamp(r.getFloat("Physics", "fBipodReturnSeconds", s.bipodReturnSeconds), 0.0f, 5.0f);
            s.bipodRecoil = std::clamp(r.getFloat("Physics", "fBipodRecoil", s.bipodRecoil), 0.0f, 3.0f);
            s.meleeEnabled = r.getBool("Melee", "bEnabled", s.meleeEnabled);
            s.meleeNoNativeHit = r.getBool("Melee", "bNoNativeHit", s.meleeNoNativeHit);
            s.meleeTrigger = r.getBool("Melee", "bTriggerSwings", s.meleeTrigger);
            s.meleeTriggerWeapons = r.getString("Melee", "sTriggerWeapons", s.meleeTriggerWeapons);
            s.meleeTriggerPowerAttack = r.getBool("Melee", "bTriggerPowerAttack", s.meleeTriggerPowerAttack);
            s.meleePowerAttackTrigger = std::clamp(r.getFloat("Melee", "fPowerAttackTrigger", s.meleePowerAttackTrigger), 0.05f, 1.0f);
            s.meleePowerAttackEvent = r.getString("Melee", "sPowerAttackEvent", s.meleePowerAttackEvent);
            s.meleeBash = r.getBool("Melee", "bBashSwings", s.meleeBash);
            s.meleeGunGripBash = r.getBool("Melee", "bGunGripBash", s.meleeGunGripBash);
            s.meleeAwayGripBash = r.getBool("Melee", "bAwayGripBash", s.meleeAwayGripBash);
            s.meleeBlocks = r.getBool("Melee", "bBlocks", s.meleeBlocks);
            s.meleeLogBlock = r.getBool("Melee", "bLogBlock", s.meleeLogBlock);
            s.raiseToBlock = r.getBool("Melee", "bRaiseToBlock", s.raiseToBlock);
            s.blockYawMin = r.getFloat("Melee", "fBlockYawMin", s.blockYawMin);
            s.blockYawMax = r.getFloat("Melee", "fBlockYawMax", s.blockYawMax);
            s.blockPitchMin = r.getFloat("Melee", "fBlockPitchMin", s.blockPitchMin);
            s.blockPitchMax = r.getFloat("Melee", "fBlockPitchMax", s.blockPitchMax);
            s.blockForwardMinCm = r.getFloat("Melee", "fBlockForwardMinCm", s.blockForwardMinCm);
            s.blockForwardMaxCm = r.getFloat("Melee", "fBlockForwardMaxCm", s.blockForwardMaxCm);
            s.blockBelowCm = std::max(r.getFloat("Melee", "fBlockBelowCm", s.blockBelowCm), 0.0f);
            s.blockAboveCm = std::max(r.getFloat("Melee", "fBlockAboveCm", s.blockAboveCm), 0.0f);
            s.blockSideCm = std::max(r.getFloat("Melee", "fBlockSideCm", s.blockSideCm), 0.0f);
            s.blockMargin = std::max(r.getFloat("Melee", "fBlockMargin", s.blockMargin), 0.0f);
            s.blockHoldSeconds = std::max(r.getFloat("Melee", "fBlockHoldSeconds", s.blockHoldSeconds), 0.0f);
            s.blockMaxSpeed = std::max(r.getFloat("Melee", "fBlockMaxSpeed", s.blockMaxSpeed), 0.0f);
            s.blockCooldownSeconds = std::max(r.getFloat("Melee", "fBlockCooldownSeconds", s.blockCooldownSeconds), 0.0f);
            s.blockHapticStrength = std::clamp(r.getFloat("Melee", "fBlockHapticStrength", s.blockHapticStrength), 0.0f, 1.0f);
            s.meleeFists = r.getBool("Melee", "bFists", s.meleeFists);
            s.meleeGunBash = r.getBool("Melee", "bGunBash", s.meleeGunBash);
            s.meleeRayLayer = std::clamp(r.getInt("Melee", "iRayLayer", s.meleeRayLayer), 0, 63);
            s.meleeSlowestMetres = r.getFloat("Melee", "fSlowestMetresPerSecond", s.meleeSlowestMetres);
            s.meleeGunBashSlowestMetres = std::max(r.getFloat("Melee", "fGunBashSlowestMetresPerSecond", s.meleeGunBashSlowestMetres), 0.0f);
            s.meleeFastestMetres = r.getFloat("Melee", "fFastestMetresPerSecond", s.meleeFastestMetres);
            s.meleeDamageAtSlowest = r.getFloat("Melee", "fDamageAtSlowest", s.meleeDamageAtSlowest);
            s.meleeDamageAtFastest = r.getFloat("Melee", "fDamageAtFastest", s.meleeDamageAtFastest);
            s.meleeCooldownSeconds = r.getFloat("Melee", "fCooldownSeconds", s.meleeCooldownSeconds);
            s.meleeShove = r.getBool("Melee", "bShove", s.meleeShove);
            s.meleeShoveMetresPerSecond = std::clamp(r.getFloat("Melee", "fShoveMetresPerSecond", s.meleeShoveMetresPerSecond), 0.5f, 20.0f);
            s.meleeShoveMagnitude = std::clamp(r.getFloat("Melee", "fShoveMagnitude", s.meleeShoveMagnitude), 0.0f, 1.0f);
            s.meleeShoveStagger = std::clamp(r.getInt("Melee", "iShoveStagger", s.meleeShoveStagger), 0, 4);
            s.meleeShoveStaggerMirrored = r.getBool("Melee", "bShoveStaggerMirrored", s.meleeShoveStaggerMirrored);
            s.meleePainGrunts = r.getBool("Melee", "bPainGrunts", s.meleePainGrunts);
            s.meleePainGruntCooldownSeconds = std::clamp(r.getFloat("Melee", "fPainGruntCooldownSeconds", s.meleePainGruntCooldownSeconds), 0.0f, 600.0f);
            s.meleePainTopics = r.getString("Melee", "sPainTopics", s.meleePainTopics);
            s.meleeShoveCooldownSeconds = std::clamp(r.getFloat("Melee", "fShoveCooldownSeconds", s.meleeShoveCooldownSeconds), 0.0f, 60.0f);
            s.meleeShoveActionPoints = std::clamp(r.getFloat("Melee", "fShoveActionPoints", s.meleeShoveActionPoints), 0.0f, 200.0f);
            s.meleeHapticSeconds = r.getFloat("Melee", "fHapticSeconds", s.meleeHapticSeconds);
            s.meleeHapticStrength = r.getFloat("Melee", "fHapticStrength", s.meleeHapticStrength);
            s.meleeImpactAtContact = r.getBool("Melee", "bImpactAtContact", s.meleeImpactAtContact);
            s.meleeLimbAtContact = r.getBool("Melee", "bLimbAtContact", s.meleeLimbAtContact);
            s.stab = r.getBool("Melee", "bStab", s.stab);
            s.stabWeapons = r.getString("Melee", "sStabWeapons", s.stabWeapons);
            s.stabConeDegrees = std::clamp(r.getFloat("Melee", "fStabConeDegrees", s.stabConeDegrees), 0.0f, 90.0f);
            s.stabByHilt = r.getBool("Melee", "bStabByHilt", s.stabByHilt);
            s.stabLogThrusts = r.getBool("Melee", "bLogThrusts", s.stabLogThrusts);
            s.stabHiltLeastSpeed = std::clamp(r.getFloat("Melee", "fStabHiltLeastMetresPerSecond", s.stabHiltLeastSpeed), 0.0f, 20.0f);
            s.stabHiltConeDegrees = std::clamp(r.getFloat("Melee", "fStabHiltConeDegrees", s.stabHiltConeDegrees), 0.0f, 90.0f);
            s.stabHiltMostTurn = std::clamp(r.getFloat("Melee", "fStabHiltMostTurn", s.stabHiltMostTurn), 0.0f, 100.0f);
            s.stabDepth = std::clamp(r.getFloat("Melee", "fStabDepth", s.stabDepth), 0.0f, 1.0f);
            s.stabDamageDepth = std::clamp(r.getFloat("Melee", "fStabDamageDepth", s.stabDamageDepth), 0.0f, 1.0f);
            s.stabBreakUnits = std::max(0.0f, r.getFloat("Melee", "fStabBreakUnits", s.stabBreakUnits));
            s.stabPullUnits = std::max(0.0f, r.getFloat("Melee", "fStabPullUnits", s.stabPullUnits));
            s.stabPush = r.getBool("Melee", "bStabPush", s.stabPush);
            s.stabReturnSeconds = std::max(0.0f, r.getFloat("Melee", "fStabReturnSeconds", s.stabReturnSeconds));
            s.stabOutHapticStrength = std::clamp(r.getFloat("Melee", "fStabOutHapticStrength", s.stabOutHapticStrength), 0.0f, 1.0f);
            s.softBody = r.getBool("Melee", "bSoftBody", s.softBody);
            s.softBodySeconds = r.getFloat("Melee", "fSoftBodySeconds", s.softBodySeconds);
            s.softBodySoftness = r.getFloat("Melee", "fSoftBodySoftness", s.softBodySoftness);
            s.softBodyPowerArmorSoftness = r.getFloat("Melee", "fSoftBodyPowerArmorSoftness", s.softBodyPowerArmorSoftness);
            s.softBodyRecoverSeconds = r.getFloat("Melee", "fSoftBodyRecoverSeconds", s.softBodyRecoverSeconds);
            s.softBodyMostStiffness = std::clamp(r.getFloat("Melee", "fSoftBodyMostStiffness", s.softBodyMostStiffness), 0.01f, 1.0f);
            s.softBodyBlendOut = r.getFloat("Melee", "fSoftBodyBlendOut", s.softBodyBlendOut);
            s.softBodyHitPush = r.getFloat("Melee", "fSoftBodyHitPush", s.softBodyHitPush);
            s.softBodyNearPush = r.getFloat("Melee", "fSoftBodyNearPush", s.softBodyNearPush);
            s.softBodyDamageRef = r.getFloat("Melee", "fSoftBodyDamageRef", s.softBodyDamageRef);
            s.softBodyLeastScale = r.getFloat("Melee", "fSoftBodyLeastScale", s.softBodyLeastScale);
            s.softBodyMostScale = r.getFloat("Melee", "fSoftBodyMostScale", s.softBodyMostScale);
            s.softBodyCatchUp = r.getFloat("Melee", "fSoftBodyCatchUp", s.softBodyCatchUp);
            s.softBodyDamping = std::clamp(r.getFloat("Melee", "fSoftBodyDamping", s.softBodyDamping), 0.0f, 1.0f);
            s.softBodySizeWithin = r.getFloat("Melee", "fSoftBodySizeWithin", s.softBodySizeWithin);
            s.softBodyFitJoints = r.getBool("Melee", "bSoftBodyFitJoints", s.softBodyFitJoints);
            s.touch = r.getBool("Melee", "bTouch", s.touch);
            s.touchReachUnits = std::clamp(r.getFloat("Melee", "fTouchReachUnits", s.touchReachUnits), 0.0f, 500.0f);
            s.touchSeconds = std::clamp(r.getFloat("Melee", "fTouchSeconds", s.touchSeconds), 0.0f, 60.0f);
            s.touchStiffness = std::clamp(r.getFloat("Melee", "fTouchStiffness", s.touchStiffness), 0.01f, 1.0f);
            s.getUpOnGround = r.getBool("Melee", "bGetUpOnGround", s.getUpOnGround);
            s.meleeLog = r.getBool("Melee", "bLog", s.meleeLog);
            s.physicsHandLength = r.getFloat("Physics", "fHandLengthUnits", s.physicsHandLength);
            s.physicsHandRadius = r.getFloat("Physics", "fHandRadiusUnits", s.physicsHandRadius);
            s.physicsMostSpeed = r.getFloat("Physics", "fMostUnitsPerSecond", s.physicsMostSpeed);
            s.physicsSnap = r.getFloat("Physics", "fSnapUnits", s.physicsSnap);
            s.physicsLog = r.getBool("Physics", "bLog", s.physicsLog);
            s.physicsPlayerRadius = std::clamp(r.getFloat("Physics", "fPlayerRadiusUnits", s.physicsPlayerRadius), 0.0f, 200.0f);
            s.physicsPlayerRadiusPowerArmor = std::clamp(r.getFloat("Physics", "fPlayerRadiusUnitsPowerArmor", s.physicsPlayerRadiusPowerArmor), 0.0f, 200.0f);
            s.physicsHandsTraps = r.getBool("Physics", "bHandsSetOffTraps", s.physicsHandsTraps);
            {
                const std::string list = r.getString("Physics", "sTrapTriggers", "?");   // left empty, no trap is set off
                if (list != "?") {
                    s.physicsTrapTriggers.clear();
                    for (std::size_t at = 0; at <= list.size();) {
                        const std::size_t comma = std::min(list.find(',', at), list.size());
                        const std::string item = list.substr(at, comma - at);
                        if (!item.empty()) s.physicsTrapTriggers.push_back(static_cast<std::uint32_t>(std::strtoul(item.c_str(), nullptr, 16)));
                        at = comma + 1;
                    }
                }
            }
            s.physicsTrapReach = std::clamp(r.getFloat("Physics", "fTrapReachUnits", s.physicsTrapReach), 0.0f, 50.0f);
            s.sightEnabled = r.getBool("Sight", "bEnabled", s.sightEnabled);
            s.sightDrawnOnly = r.getBool("Sight", "bDrawnOnly", s.sightDrawnOnly);
            s.sightBeam = r.getBool("Sight", "bBeam", s.sightBeam);
            s.sightRange = r.getFloat("Sight", "fRangeUnits", s.sightRange);
            s.sightLayer = r.getInt("Sight", "iLayer", s.sightLayer);
            s.sightBeamWidth = r.getFloat("Sight", "fBeamWidth", s.sightBeamWidth);
            s.sightDotDegrees = r.getFloat("Sight", "fDotDegrees", s.sightDotDegrees);
            s.sightGlow = r.getBool("Sight", "bGlow", s.sightGlow);
            s.sightDepthTest = r.getBool("Sight", "bDepthTest", s.sightDepthTest);
            s.sightWorldEndDepth = r.getBool("Sight", "bWorldEndDepth", s.sightWorldEndDepth);
            s.sightWorldEndDepthArmorOnly = r.getBool("Sight", "bWorldEndDepthOnlyInArmor", s.sightWorldEndDepthArmorOnly);
            s.sightBeamDegrees = std::clamp(r.getFloat("Sight", "fBeamDegrees", s.sightBeamDegrees), 0.01f, 2.0f);
            s.sightHaloWidth = std::clamp(r.getFloat("Sight", "fHaloWidth", s.sightHaloWidth), 1.0f, 20.0f);
            s.sightDotCentimetres = std::clamp(r.getFloat("Sight", "fDotCentimetres", s.sightDotCentimetres), 0.1f, 20.0f);
            s.sightDotMinDegrees = std::clamp(r.getFloat("Sight", "fDotMinDegrees", s.sightDotMinDegrees), 0.01f, 2.0f);
            {
                static const char* const kRgba[]{ "Red", "Green", "Blue", "Alpha" };
                for (int i = 0; i < 4; ++i) {
                    s.sightBeamColor[i] = r.getFloat("Sight", std::string("fBeam").append(kRgba[i]), s.sightBeamColor[i]);
                    s.sightDotColor[i] = r.getFloat("Sight", std::string("fDot").append(kRgba[i]), s.sightDotColor[i]);
                }
            }
            s.reloadEnabled = r.getBool("Reload", "bEnabled", s.reloadEnabled);
            s.reloadWeapons = r.getString("Reload", "sWeapons", s.reloadWeapons);
            s.reloadSkipWeapons = r.getString("Reload", "sSkipWeapons", s.reloadSkipWeapons);
            s.reloadEject = r.getString("Reload", "sEject", s.reloadEject);
            s.reloadKeepCount = r.getBool("Reload", "bKeepCount", s.reloadKeepCount);
            s.reloadQueuedModsWait = r.getBool("Reload", "bQueuedModsWait", s.reloadQueuedModsWait);
            s.reloadExtraRound = r.getBool("Reload", "bExtraRoundInChamber", s.reloadExtraRound);
            s.reloadNoExtraRoundAmmo = r.getString("Reload", "sNoExtraRoundAmmo", s.reloadNoExtraRoundAmmo);
            s.reloadDryFire = r.getBool("Reload", "bDryFire", s.reloadDryFire);
            s.reloadTapSeconds = r.getFloat("Reload", "fTapSeconds", s.reloadTapSeconds);
            s.reloadPullOut = r.getBool("Reload", "bPullOut", s.reloadPullOut);
            s.reloadEjectKeepsPress = r.getBool("Reload", "bEjectKeepsPress", s.reloadEjectKeepsPress);
            s.reloadEjectAtEnemies = r.getBool("Reload", "bEjectAtEnemies", s.reloadEjectAtEnemies);
            s.reloadPullReachCm = std::max(0.0f, r.getFloat("Reload", "fPullReachCm", s.reloadPullReachCm));
            s.reloadLoseDropped = r.getBool("Reload", "bLoseDropped", s.reloadLoseDropped);
            s.reloadQuietRounds = r.getBool("Reload", "bQuietRounds", s.reloadQuietRounds);
            s.reloadMagazineOnPlug = r.getBool("Reload", "bMagazineOnPlug", s.reloadMagazineOnPlug);
            s.reloadBoltByShapeName = r.getBool("Reload", "bBoltByShapeName", s.reloadBoltByShapeName);
            s.reloadMeasureAfterDraw = r.getBool("Reload", "bMeasureAfterDraw", s.reloadMeasureAfterDraw);
            s.reloadSlideOffShapes = std::max(0.0f, r.getFloat("Reload", "fSlideOffShapesUnits", s.reloadSlideOffShapes));
            s.reloadBoltCompanions = std::clamp(r.getInt("Reload", "iBoltCompanions", s.reloadBoltCompanions), 0, 2);
            s.reloadBoltCompanionShapes = r.getString("Reload", "sBoltCompanionShapes", s.reloadBoltCompanionShapes);
            s.reloadBoltHandleShapes = r.getString("Reload", "sBoltHandleShapes", s.reloadBoltHandleShapes);
            s.reloadMagazineWithoutPlug = r.getString("Reload", "sMagazineWithoutPlug", s.reloadMagazineWithoutPlug);
            s.reloadCellWeapons = r.getString("Reload", "sCellWeapons", s.reloadCellWeapons);
            s.reloadMagazineWays = r.getString("Reload", "sMagazineWays", s.reloadMagazineWays);
            s.reloadGraphEvents = r.getString("Reload", "sGraphEvents", s.reloadGraphEvents);
            s.reloadLogGunNode = r.getString("Reload", "sLogGunNode", s.reloadLogGunNode);
            s.reloadGateShifts = r.getString("Reload", "sGateShifts", s.reloadGateShifts);
            s.reloadGateNearGun = r.getString("Reload", "sGateNearGun", s.reloadGateNearGun);
            s.reloadGameCountWeapons = r.getString("Reload", "sGameCountWeapons", s.reloadGameCountWeapons);
            s.reloadAmmoModelWeapons = r.getString("Reload", "sAmmoModelWeapons", s.reloadAmmoModelWeapons);
            s.reloadHandReloadAll = r.getBool("Reload", "bHandReloadAll", s.reloadHandReloadAll);
            s.reloadHandReloadAllGates = r.getString("Reload", "sHandReloadAllGates", s.reloadHandReloadAllGates);
            s.reloadShowGunRound = r.getBool("Reload", "bShowGunRound", s.reloadShowGunRound);
            s.reloadHideEmptyGate = r.getBool("Reload", "bHideEmptyGate", s.reloadHideEmptyGate);
            s.reloadEjectSpeed = std::clamp(r.getFloat("Reload", "fEjectSpeed", s.reloadEjectSpeed), 0.0f, 20.0f);
            s.reloadSingleRounds = r.getBool("Reload", "bSingleRounds", s.reloadSingleRounds);
            s.reloadSingleWeapons = r.getString("Reload", "sSingleWeapons", s.reloadSingleWeapons);
            s.reloadGateNode = r.getString("Reload", "sGateNode", s.reloadGateNode);
            s.reloadLeverNode = r.getString("Reload", "sLeverNode", s.reloadLeverNode);
            s.reloadRoundNode = r.getString("Reload", "sRoundNode", s.reloadRoundNode);
            s.reloadBoltFedWeapons = r.getString("Reload", "sBoltFedWeapons", s.reloadBoltFedWeapons);
            s.reloadBoltFedGateNode = r.getString("Reload", "sBoltFedGateNode", s.reloadBoltFedGateNode);
            s.reloadGateCm = std::max(0.0f, r.getFloat("Reload", "fGateCm", s.reloadGateCm));
            s.reloadBreeches = r.getBool("Reload", "bBreeches", s.reloadBreeches);
            s.reloadBreechWeapons = r.getString("Reload", "sBreechWeapons", s.reloadBreechWeapons);
            s.reloadBreechOpenerNode = r.getString("Reload", "sBreechOpenerNode", s.reloadBreechOpenerNode);
            s.reloadBreechLoadShapes = r.getString("Reload", "sBreechLoadShapes", s.reloadBreechLoadShapes);
            s.reloadBreechOpenSeconds = std::clamp(r.getFloat("Reload", "fBreechOpenSeconds", s.reloadBreechOpenSeconds), 0.0f, 2.0f);
            s.reloadBreechCm = std::max(0.0f, r.getFloat("Reload", "fBreechCm", s.reloadBreechCm));
            s.reloadBreechHeldUnits = std::clamp(r.getFloat("Reload", "fBreechHeldUnits", s.reloadBreechHeldUnits), -20.0f, 20.0f);
            s.reloadBreechKeepsRounds = r.getBool("Reload", "bBreechKeepsRounds", s.reloadBreechKeepsRounds);
            s.reloadFlickDegrees = std::clamp(r.getFloat("Reload", "fFlickDegrees", s.reloadFlickDegrees), 0.0f, 90.0f);
            s.reloadFlickSeconds = std::clamp(r.getFloat("Reload", "fFlickSeconds", s.reloadFlickSeconds), 0.02f, 1.0f);
            s.reloadBreechBulletShapes = r.getString("Reload", "sBreechBulletShapes", s.reloadBreechBulletShapes);
            s.reloadBreechChamberGap = std::clamp(r.getFloat("Reload", "fBreechChamberGap", s.reloadBreechChamberGap), 0.0f, 10.0f);
            s.reloadBreechChambers = r.getBool("Reload", "bBreechChambers", s.reloadBreechChambers);
            s.reloadBreechEjectorSeconds = std::clamp(r.getFloat("Reload", "fBreechEjectorSeconds", s.reloadBreechEjectorSeconds), 0.0f, 5.0f);
            s.reloadWatchAmmoGate = r.getBool("Reload", "bWatchAmmoGate", s.reloadWatchAmmoGate);
            s.reloadHammers = r.getBool("Reload", "bHammers", s.reloadHammers);
            s.reloadHammerWeapons = r.getString("Reload", "sHammerWeapons", s.reloadHammerWeapons);
            s.reloadNearEnoughWeapons = r.getString("Reload", "sNearEnoughWeapons", s.reloadNearEnoughWeapons);
            s.reloadNearEnoughCm = std::clamp(r.getFloat("Reload", "fNearEnoughCm", s.reloadNearEnoughCm), 0.0f, 100.0f);
            s.reloadHammerNode = r.getString("Reload", "sHammerNode", s.reloadHammerNode);
            s.reloadHammerTurn = r.getString("Reload", "sHammerTurn", s.reloadHammerTurn);
            s.reloadHammerReachCm = std::clamp(r.getFloat("Reload", "fHammerReachCm", s.reloadHammerReachCm), 1.0f, 50.0f);
            s.reloadHammerPullCm = std::clamp(r.getFloat("Reload", "fHammerPullCm", s.reloadHammerPullCm), 0.5f, 20.0f);
            s.reloadHammerSound = r.getString("Reload", "sHammerSound", s.reloadHammerSound);
            s.reloadHammerFlick = r.getBool("Reload", "bHammerFlick", s.reloadHammerFlick);
            s.reloadHammerFlickMoveStick = r.getBool("Reload", "bHammerFlickMoveStick", s.reloadHammerFlickMoveStick);
            s.reloadCrankWeapons = r.getString("Reload", "sCrankWeapons", s.reloadCrankWeapons);
            s.reloadCovers = r.getString("Reload", "sCovers", s.reloadCovers);
            s.reloadCoverSeconds = std::clamp(r.getFloat("Reload", "fCoverSeconds", s.reloadCoverSeconds), 0.0f, 5.0f);
            s.reloadCoverOnEject = r.getBool("Reload", "bCoverOnEject", s.reloadCoverOnEject);
            s.reloadCoverFlickShuts = r.getBool("Reload", "bCoverFlickShuts", s.reloadCoverFlickShuts);
            s.reloadLatches = r.getString("Reload", "sLatches", s.reloadLatches);
            s.reloadLatchReachCm = std::clamp(r.getFloat("Reload", "fLatchReachCm", s.reloadLatchReachCm), 1.0f, 50.0f);
            s.reloadLatchHandle = r.getBool("Reload", "bLatchHandle", s.reloadLatchHandle);
            s.reloadLatchOpenShare = std::clamp(r.getFloat("Reload", "fLatchOpenShare", s.reloadLatchOpenShare), 0.1f, 1.0f);
            s.reloadCrankReachCm = std::clamp(r.getFloat("Reload", "fCrankReachCm", s.reloadCrankReachCm), 1.0f, 50.0f);
            s.reloadCrankRadiusCm = std::clamp(r.getFloat("Reload", "fCrankRadiusCm", s.reloadCrankRadiusCm), 0.1f, 20.0f);
            s.reloadCrankSound = r.getString("Reload", "sCrankSound", s.reloadCrankSound);
            s.reloadCrankTellsGraph = r.getBool("Reload", "bCrankTellsGraph", s.reloadCrankTellsGraph);
            s.reloadLearnBreeches = r.getBool("Reload", "bLearnBreeches", s.reloadLearnBreeches);
            s.reloadWatchGameReload = r.getBool("Reload", "bWatchGameReload", s.reloadWatchGameReload);
            s.reloadLearnSeconds = std::clamp(r.getFloat("Reload", "fLearnSeconds", s.reloadLearnSeconds), 1.0f, 30.0f);
            s.reloadLearnTurnDegrees = std::clamp(r.getFloat("Reload", "fLearnTurnDegrees", s.reloadLearnTurnDegrees), 5.0f, 170.0f);
            s.reloadLearnSlideUnits = std::clamp(r.getFloat("Reload", "fLearnSlideUnits", s.reloadLearnSlideUnits), 0.0f, 20.0f);
            s.reloadLearnTravelUnits = std::clamp(r.getFloat("Reload", "fLearnTravelUnits", s.reloadLearnTravelUnits), 0.5f, 100.0f);
            s.reloadLeverDegrees = std::clamp(r.getFloat("Reload", "fLeverDegrees", s.reloadLeverDegrees), 5.0f, 90.0f);
            s.reloadWorkLever = r.getBool("Reload", "bWorkLever", s.reloadWorkLever);
            s.reloadEmptyTubeCounts = r.getBool("Reload", "bEmptyTubeCounts", s.reloadEmptyTubeCounts);
            s.reloadLeverWristDegrees = std::clamp(r.getFloat("Reload", "fLeverWristDegrees", s.reloadLeverWristDegrees), 10.0f, 120.0f);
            s.reloadHandOnLever = r.getBool("Reload", "bHandOnLever", s.reloadHandOnLever);
            s.reloadHandOnBolt = r.getBool("Reload", "bHandOnBolt", s.reloadHandOnBolt);
            s.reloadBoltGrabAtHandle = r.getBool("Reload", "bBoltGrabAtHandle", s.reloadBoltGrabAtHandle);
            s.reloadHammerThumbStill = r.getBool("Reload", "bHammerThumbStill", s.reloadHammerThumbStill);
            s.reloadHammerFallsOnFire = r.getBool("Reload", "bHammerFallsOnFire", s.reloadHammerFallsOnFire);
            s.reloadHammerThumbStillSeconds = std::clamp(r.getFloat("Reload", "fHammerThumbStillSeconds", s.reloadHammerThumbStillSeconds), 0.0f, 10.0f);
            s.reloadHammerThumbStroke = r.getBool("Reload", "bHammerThumbStroke", s.reloadHammerThumbStroke);
            s.reloadThumbReachSeconds = std::clamp(r.getFloat("Reload", "fThumbReachSeconds", s.reloadThumbReachSeconds), 0.0f, 2.0f);
            s.reloadThumbPullSeconds = std::clamp(r.getFloat("Reload", "fThumbPullSeconds", s.reloadThumbPullSeconds), 0.0f, 2.0f);
            s.reloadThumbBackSeconds = std::clamp(r.getFloat("Reload", "fThumbBackSeconds", s.reloadThumbBackSeconds), 0.0f, 2.0f);
            s.reloadHammerHoldStill = r.getBool("Reload", "bHammerHoldStill", s.reloadHammerHoldStill);
            s.reloadHammerHoldStillSeconds = std::clamp(r.getFloat("Reload", "fHammerHoldStillSeconds", s.reloadHammerHoldStillSeconds), 0.0f, 10.0f);
            s.reloadWorkBolt = r.getBool("Reload", "bWorkBolt", s.reloadWorkBolt);
            s.reloadBoltReachCm = std::max(0.0f, r.getFloat("Reload", "fBoltReachCm", s.reloadBoltReachCm));
            s.reloadOffTriggerWorks = r.getBool("Reload", "bOffTriggerWorks", s.reloadOffTriggerWorks);
            s.reloadTakeWithBoltOpen = r.getBool("Reload", "bTakeWithBoltOpen", s.reloadTakeWithBoltOpen);
            s.reloadBoltLiftDegrees = std::clamp(r.getFloat("Reload", "fBoltLiftDegrees", s.reloadBoltLiftDegrees), 10.0f, 180.0f);
            s.reloadBoltTravelCm = std::clamp(r.getFloat("Reload", "fBoltTravelCm", s.reloadBoltTravelCm), 1.0f, 30.0f);
            s.reloadBoltLearnSeconds = std::clamp(r.getFloat("Reload", "fBoltLearnSeconds", s.reloadBoltLearnSeconds), 0.0f, 10.0f);
            s.reloadBoltDropShare = std::clamp(r.getFloat("Reload", "fBoltDropShare", s.reloadBoltDropShare), 0.0f, 1.0f);
            s.reloadBoltShutCue = r.getBool("Reload", "bBoltShutCue", s.reloadBoltShutCue);
            s.reloadBoltShutCueSeconds = std::clamp(r.getFloat("Reload", "fBoltShutCueSeconds", s.reloadBoltShutCueSeconds), 0.05f, 2.0f);
            s.reloadMagazineInCue = r.getBool("Reload", "bMagazineInCue", s.reloadMagazineInCue);
            s.reloadBoltHoldsShot = r.getBool("Reload", "bBoltHoldsShot", s.reloadBoltHoldsShot);
            s.reloadBoltHeldSeconds = std::clamp(r.getFloat("Reload", "fBoltHeldSeconds", s.reloadBoltHeldSeconds), 0.5f, 10.0f);
            s.reloadBoltHeldSounds = r.getString("Reload", "sBoltHeldSounds", s.reloadBoltHeldSounds);
            s.reloadWorkPump = r.getBool("Reload", "bWorkPump", s.reloadWorkPump);
            s.reloadPumpWeapons = r.getString("Reload", "sPumpWeapons", s.reloadPumpWeapons);
            s.reloadPumpGateNode = r.getString("Reload", "sPumpGateNode", s.reloadPumpGateNode);
            s.reloadPumpRoundNode = r.getString("Reload", "sPumpRoundNode", s.reloadPumpRoundNode);
            s.reloadPumpTravelCm = std::clamp(r.getFloat("Reload", "fPumpTravelCm", s.reloadPumpTravelCm), 2.0f, 30.0f);
            s.reloadPumpHeldSounds = r.getString("Reload", "sPumpHeldSounds", s.reloadPumpHeldSounds);
            s.reloadInsertCm = r.getFloat("Reload", "fInsertCm", s.reloadInsertCm);
            s.reloadPalm = r.getFloat("Reload", "fPalmUnits", s.reloadPalm);
            s.reloadHeldLiftCm = r.getFloat("Reload", "fHeldLiftCm", s.reloadHeldLiftCm);
            s.reloadHeldInGrip = r.getBool("Reload", "bHeldInGrip", s.reloadHeldInGrip);
            s.reloadHeldAtMiddle = r.getFloat("Reload", "fHeldAtMiddleUnits", s.reloadHeldAtMiddle);
            s.reloadHeldDown = r.getFloat("Reload", "fHeldDownUnits", s.reloadHeldDown);
            s.reloadHeldForward = r.getFloat("Reload", "fHeldForwardUnits", s.reloadHeldForward);
            s.reloadHeldCurl = std::clamp(r.getFloat("Reload", "fHeldCurl", s.reloadHeldCurl), 0.0f, 1.0f);
            s.reloadLearnedHolds = r.getBool("Reload", "bLearnedHolds", s.reloadLearnedHolds);
            s.reloadHeldFingers = r.getBool("Reload", "bHeldFingers", s.reloadHeldFingers);
            s.reloadLearnByHand = r.getBool("Reload", "bLearnByHand", s.reloadLearnByHand);
            s.reloadLearnGun = r.getString("Reload", "sLearnGun", s.reloadLearnGun);
            s.reloadLearnReset = r.getString("Reload", "sLearnReset", s.reloadLearnReset);
            s.reloadLearnGrabCm = std::clamp(r.getFloat("Reload", "fLearnGrabCm", s.reloadLearnGrabCm), 1.0f, 100.0f);
            s.reloadCollide = r.getBool("Reload", "bCollide", s.reloadCollide);
            s.reloadGunRadius = std::max(0.0f, r.getFloat("Reload", "fGunRadiusUnits", s.reloadGunRadius));
            s.reloadGripRadius = std::max(0.0f, r.getFloat("Reload", "fGripRadiusUnits", s.reloadGripRadius));
            s.reloadMagazineRadius = std::max(0.0f, r.getFloat("Reload", "fMagazineRadiusUnits", s.reloadMagazineRadius));
            s.reloadWellCatch = std::max(0.0f, r.getFloat("Reload", "fWellCatchUnits", s.reloadWellCatch));
            s.reloadWellAlignDegrees = std::clamp(r.getFloat("Reload", "fWellAlignDegrees", s.reloadWellAlignDegrees), 0.0f, 85.0f);
            s.reloadCellCatch = std::max(0.0f, r.getFloat("Reload", "fCellCatchUnits", s.reloadCellCatch));
            s.reloadCellEitherEnd = r.getBool("Reload", "bCellEitherEnd", s.reloadCellEitherEnd);
            s.reloadCellAnyRoll = r.getBool("Reload", "bCellAnyRoll", s.reloadCellAnyRoll);
            s.reloadWellStraightensRoll = r.getBool("Reload", "bWellStraightensRoll", s.reloadWellStraightensRoll);
            s.reloadHideMagazineCopies = r.getBool("Reload", "bHideMagazineCopies", s.reloadHideMagazineCopies);
            s.reloadCellGoesInStraight = r.getBool("Reload", "bCellGoesInStraight", s.reloadCellGoesInStraight);
            s.reloadCellFromAnySide = r.getBool("Reload", "bCellFromAnySide", s.reloadCellFromAnySide);
            s.reloadCellAlignDegrees = std::clamp(r.getFloat("Reload", "fCellAlignDegrees", s.reloadCellAlignDegrees), 0.0f, 85.0f);
            s.reloadWellMouths = r.getString("Reload", "sWellMouths", s.reloadWellMouths);
            s.reloadCapacities = r.getString("Reload", "sCapacities", s.reloadCapacities);
            s.reloadGateCmWeapons = r.getString("Reload", "sGateCmWeapons", s.reloadGateCmWeapons);
            s.reloadCellRoundShare = std::clamp(r.getFloat("Reload", "fCellRoundShare", s.reloadCellRoundShare), 0.0f, 0.5f);
            s.reloadSeatClearsParts = r.getBool("Reload", "bSeatClearsParts", s.reloadSeatClearsParts);
            s.reloadWellMouthAtParts = r.getBool("Reload", "bWellMouthAtParts", s.reloadWellMouthAtParts);
            s.reloadSeatCm = std::max(0.0f, r.getFloat("Reload", "fSeatCm", s.reloadSeatCm));
            s.reloadMagazineLength = std::max(0.0f, r.getFloat("Reload", "fMagazineLengthUnits", s.reloadMagazineLength));
            s.reloadMeasureShapes = r.getBool("Reload", "bMeasureShapes", s.reloadMeasureShapes);
            s.reloadMagazineShapeReach = std::max(r.getFloat("Reload", "fMagazineShapeReachUnits", s.reloadMagazineShapeReach), 0.0f);
            s.reloadCollideGap = std::clamp(r.getFloat("Reload", "fGapUnits", s.reloadCollideGap), 0.0f, 2.0f);
            s.reloadLetGoCm = std::clamp(r.getFloat("Reload", "fLetGoCm", s.reloadLetGoCm), 2.0f, 200.0f);
            s.reloadSlideReachCm = r.getFloat("Reload", "fSlideReachCm", s.reloadSlideReachCm);
            s.reloadSlideGraceSeconds = r.getFloat("Reload", "fSlideGraceSeconds", s.reloadSlideGraceSeconds);
            s.reloadSlideTravelCm = r.getFloat("Reload", "fSlideTravelCm", s.reloadSlideTravelCm);
            s.reloadRackShare = r.getFloat("Reload", "fRackShare", s.reloadRackShare);
            s.reloadDropSeconds = r.getFloat("Reload", "fDropSeconds", s.reloadDropSeconds);
            s.reloadDropLands = r.getBool("Reload", "bDropLands", s.reloadDropLands);
            s.reloadDropSettleSeconds = std::max(r.getFloat("Reload", "fDropSettleSeconds", s.reloadDropSettleSeconds), 0.0f);
            s.reloadGuideCm = r.getFloat("Reload", "fWellGuideCm", s.reloadGuideCm);
            s.reloadShoulderForwardCm = r.getFloat("Reload", "fShoulderForwardCm", s.reloadShoulderForwardCm);
            s.reloadShoulderBelowCm = r.getFloat("Reload", "fShoulderBelowCm", s.reloadShoulderBelowCm);
            s.reloadShoulderSideCm = r.getFloat("Reload", "fShoulderSideCm", s.reloadShoulderSideCm);
            s.reloadSounds = r.getString("Reload", "sSounds", s.reloadSounds);
            s.reloadSoundTake = r.getString("Reload", "sSoundTake", s.reloadSoundTake);
            s.reloadGunSounds = r.getString("Reload", "sGunSounds", s.reloadGunSounds);
            s.reloadHaptics = r.getBool("Reload", "bHaptics", s.reloadHaptics);
            s.reloadHapticSeconds = r.getFloat("Reload", "fHapticSeconds", s.reloadHapticSeconds);
            s.reloadHapticStrength = r.getFloat("Reload", "fHapticStrength", s.reloadHapticStrength);
            s.reloadLog = r.getBool("Reload", "bLog", s.reloadLog);
            s.reloadLogTree = r.getBool("Reload", "bLogTree", s.reloadLogTree);
            s.scopeLog = r.getBool("Scope", "bLog", s.scopeLog);
            s.scopeNode = r.getString("Scope", "sScopeNode", s.scopeNode);
            s.scopeLensWindowAspect = std::clamp(r.getFloat("Scope", "fLensWindowAspect", s.scopeLensWindowAspect), 0.0f, 100.0f);
            s.scopeReflexReticleUnits = std::clamp(r.getFloat("Scope", "fReflexReticleUnits", s.scopeReflexReticleUnits), 0.0f, 10000.0f);
            s.scopeLensShapes = r.getString("Scope", "sLensShapes", s.scopeLensShapes);
            s.scopeScreenShapes = r.getString("Scope", "sScreenShapes", s.scopeScreenShapes);
            s.scopeScreenEyeCm = r.getFloat("Scope", "fScreenEyeCm", s.scopeScreenEyeCm);
            s.scopeScreenViewDegrees = r.getFloat("Scope", "fScreenViewDegrees", s.scopeScreenViewDegrees);
            s.scopeScreenDepth = r.getBool("Scope", "bScreenDepth", s.scopeScreenDepth);
            s.scopeScreenDepthMargin = r.getFloat("Scope", "fScreenDepthMargin", s.scopeScreenDepthMargin);
            s.scopeEyepieceDepth = r.getBool("Scope", "bEyepieceDepth", s.scopeEyepieceDepth);
            s.scopeEyepieceDepthMargin = std::clamp(r.getFloat("Scope", "fEyepieceDepthMargin", s.scopeEyepieceDepthMargin), 0.0f, 10.0f);
            s.scopeWindowDepthMargin = std::clamp(r.getFloat("Scope", "fWindowDepthMargin", s.scopeWindowDepthMargin), 0.0f, 10.0f);
            s.scopeLensRearFace = r.getBool("Scope", "bLensRearFace", s.scopeLensRearFace);
            s.targetingLock = r.getBool("Scope", "bTargetingLock", s.targetingLock);
            s.targetingEnterDegrees = std::clamp(r.getFloat("Scope", "fTargetingEnterDegrees", s.targetingEnterDegrees), 1.0f, 90.0f);
            s.targetingLeaveDegrees = std::clamp(r.getFloat("Scope", "fTargetingLeaveDegrees", s.targetingLeaveDegrees), s.targetingEnterDegrees, 90.0f);
            s.targetingAwayDegrees = std::clamp(r.getFloat("Scope", "fTargetingAwayDegrees", s.targetingAwayDegrees), 1.0f, 180.0f);
            s.targetingAwayLeaveDegrees = std::clamp(r.getFloat("Scope", "fTargetingAwayLeaveDegrees", s.targetingAwayLeaveDegrees), s.targetingAwayDegrees, 180.0f);
            s.targetingLog = r.getBool("Scope", "bTargetingLog", s.targetingLog);
            s.targetingSwitchSeconds = std::clamp(r.getFloat("Scope", "fTargetingSwitchSeconds", s.targetingSwitchSeconds), 0.0f, 5.0f);
            s.scopeEyepieces = r.getString("Scope", "sEyepieces", s.scopeEyepieces);
            s.scopeHideNodes = r.getString("Scope", "sHideNodes", s.scopeHideNodes);
            s.scopeReticleShapes = r.getString("Scope", "sReticleShapes", s.scopeReticleShapes);
            s.scopeReticleSpreadPixels = std::clamp(r.getFloat("Scope", "fReticleSpreadPixels", s.scopeReticleSpreadPixels), 0.0f, 4.0f);
            s.scopeGameReticle = r.getBool("Scope", "bGameReticle", s.scopeGameReticle);
            s.scopeGameReticleFrame = std::clamp(r.getInt("Scope", "iGameReticleFrame", s.scopeGameReticleFrame), -1, 20);
            s.scopeGameReticleAperture = std::clamp(r.getFloat("Scope", "fGameReticleAperture", s.scopeGameReticleAperture), 0.1f, 4.0f);
            s.dumpGameReticles = r.getBool("Debug", "bDumpGameReticles", s.dumpGameReticles);
            s.scopeRender = r.getBool("Scope", "bRender", s.scopeRender);
            s.scopeRenderScale = std::clamp(r.getFloat("Scope", "fRenderScale", s.scopeRenderScale), 0.1f, 1.0f);
            s.scopeFieldDegrees = std::clamp(r.getFloat("Scope", "fFieldDegrees", s.scopeFieldDegrees), 1.0f, 90.0f);
            s.scopeMinMagnification = std::clamp(r.getFloat("Scope", "fMinMagnification", s.scopeMinMagnification), 1.0f, 100.0f);
            s.scopeDraw = r.getBool("Scope", "bDraw", s.scopeDraw);
            s.scopeSightedForScripts = r.getBool("Scope", "bSightedForScripts", s.scopeSightedForScripts);
            s.stealthSolidWeapon = r.getBool("Stealth", "bSolidWeapon", s.stealthSolidWeapon);
            s.stealthSolidArms = r.getBool("Stealth", "bSolidArms", s.stealthSolidArms);
            s.stealthLog = r.getBool("Stealth", "bLog", s.stealthLog);
            s.vatsFire = r.getBool("VATS", "bFire", s.vatsFire);
            s.vatsFireFillsCrit = r.getBool("VATS", "bFireFillsCrit", s.vatsFireFillsCrit);
            s.vatsFireCrit = r.getBool("VATS", "bFireCrit", s.vatsFireCrit);
            s.vatsCritPrompt = r.getBool("VATS", "bCritPrompt", s.vatsCritPrompt);
            {
                const std::string hand = config::lower(r.getString("VATS", "sCritHand", "off"));
                s.vatsCritHands = hand == "on" ? 1 : hand == "both" ? 3 : 2;
                if (hand != "on" && hand != "off" && hand != "both") REX::WARN("config: [VATS] sCritHand '{}' isn't on, off or both: off", hand);
            }
            s.vatsWalk = r.getBool("VATS", "bWalk", s.vatsWalk);
            s.vatsWalkAPPerMetre = std::clamp(r.getFloat("VATS", "fWalkAPPerMetre", s.vatsWalkAPPerMetre), 0.0f, 100.0f);
            s.vatsShowHands = r.getBool("VATS", "bShowHands", s.vatsShowHands);
            s.vatsEndAtNoAP = r.getBool("VATS", "bEndAtNoAP", s.vatsEndAtNoAP);
            s.vatsKeepUpdating = r.getBool("VATS", "bKeepUpdating", s.vatsKeepUpdating);
            s.vatsShotAPMult = std::clamp(r.getFloat("VATS", "fShotAPMult", s.vatsShotAPMult), 0.0f, 10.0f);
            s.vatsGunPick = r.getBool("VATS", "bGunPick", s.vatsGunPick);
            s.vatsGunPickDegrees = std::clamp(r.getFloat("VATS", "fGunPickDegrees", s.vatsGunPickDegrees), 0.0f, 45.0f);
            s.vatsGunPickRadius = std::clamp(r.getFloat("VATS", "fGunPickRadius", s.vatsGunPickRadius), 1.0f, 1000.0f);
            s.vatsGunPickEvery = std::clamp(r.getFloat("VATS", "fGunPickEverySeconds", s.vatsGunPickEvery), 0.0f, 2.0f);
            s.vatsGunPickDelay = std::clamp(r.getFloat("VATS", "fGunPickChangeSeconds", s.vatsGunPickDelay), 0.0f, 5.0f);
            s.vatsGunPart = r.getBool("VATS", "bGunPart", s.vatsGunPart);
            s.vatsGunPartDelay = std::clamp(r.getFloat("VATS", "fGunPartChangeSeconds", s.vatsGunPartDelay), 0.0f, 5.0f);
            s.vatsGunPartKeep = std::clamp(r.getFloat("VATS", "fGunPartKeepDegrees", s.vatsGunPartKeep), 0.0f, 45.0f);
            s.vatsGunPartKeepShare = std::clamp(r.getFloat("VATS", "fGunPartKeepShare", s.vatsGunPartKeepShare), 0.0f, 0.9f);
            s.vatsLeaveView = r.getBool("VATS", "bLeaveView", s.vatsLeaveView);
            s.vatsKeepHeading = r.getBool("VATS", "bKeepHeading", s.vatsKeepHeading);
            s.vatsPartsOnOverlay = r.getBool("VATS", "bPartsOnOverlay", s.vatsPartsOnOverlay);
            s.vatsFloatChance = r.getBool("VATS", "bFloatChance", s.vatsFloatChance);
            s.vatsFloatHideOthers = r.getBool("VATS", "bFloatHideOtherParts", s.vatsFloatHideOthers);
            s.vatsFloatUp = std::clamp(r.getFloat("VATS", "fFloatUpUnits", s.vatsFloatUp), -500.0f, 500.0f);
            s.vatsFloatScale = std::clamp(r.getFloat("VATS", "fFloatScale", s.vatsFloatScale), 0.01f, 20.0f);
            s.vatsFloatScaleFrom = std::clamp(r.getFloat("VATS", "fFloatScaleFromUnits", s.vatsFloatScaleFrom), 0.0f, 100000.0f);
            s.vatsFloatScalePerUnit = std::clamp(r.getFloat("VATS", "fFloatScalePerUnit", s.vatsFloatScalePerUnit), 0.0f, 1.0f);
            s.vatsFloatPartsSpread = std::clamp(r.getFloat("VATS", "fFloatPartsSpread", s.vatsFloatPartsSpread), 0.0005f, 0.02f);
            s.vatsLog = r.getBool("VATS", "bLog", s.vatsLog);
            s.scopeReticleWidth = std::clamp(r.getFloat("Scope", "fReticleWidth", s.scopeReticleWidth), 0.0f, 0.1f);
            {
                static const char* const kRgba[]{ "Red", "Green", "Blue", "Alpha" };
                for (int i = 0; i < 4; ++i) s.scopeReticleColor[i] = std::clamp(r.getFloat("Scope", std::string("fReticle").append(kRgba[i]), s.scopeReticleColor[i]), 0.0f, 1.0f);
            }
            s.scopeRimShare = std::clamp(r.getFloat("Scope", "fRimShare", s.scopeRimShare), 0.0f, 1.0f);
            s.scopeRimDarkness = std::clamp(r.getFloat("Scope", "fRimDarkness", s.scopeRimDarkness), 0.0f, 1.0f);
            s.scopeEyeRelief = std::clamp(r.getFloat("Scope", "fEyeRelief", s.scopeEyeRelief), 0.0f, 100.0f);
            s.scopeExitPupil = std::clamp(r.getFloat("Scope", "fExitPupil", s.scopeExitPupil), 0.05f, 10000.0f);
            s.scopePupilEdge = std::clamp(r.getFloat("Scope", "fPupilEdge", s.scopePupilEdge), 0.01f, 100.0f);
            s.scopeKeepAdaptation = r.getBool("Scope", "bKeepEyeAdaptation", s.scopeKeepAdaptation);
            s.scopeHideFirstPersonParts = r.getBool("Scope", "bHideFirstPersonParts", s.scopeHideFirstPersonParts);
            s.scopeHideFirstPersonBySwitch = r.getBool("Scope", "bHideFirstPersonBySwitch", s.scopeHideFirstPersonBySwitch);
            s.scopeUnstickFirstPersonSeconds = std::clamp(r.getFloat("Scope", "fUnstickFirstPersonSeconds", s.scopeUnstickFirstPersonSeconds), 0.0f, 60.0f);
            s.scopeSkipHiddenGun = r.getBool("Scope", "bSkipHiddenGun", s.scopeSkipHiddenGun);
            s.scopeCullWindowMs = std::clamp(r.getFloat("Debug", "fScopeCullWindowMs", s.scopeCullWindowMs), 0.0f, 20.0f);
            s.scopeFitTube = r.getBool("Scope", "bFitTube", s.scopeFitTube);
            s.scopeMeasureWhenStill = r.getBool("Scope", "bMeasureWhenStill", s.scopeMeasureWhenStill);
            s.scopeHideBody = r.getBool("Scope", "bHideBody", s.scopeHideBody);
            s.scopeNightVision = r.getBool("Scope", "bNightVision", s.scopeNightVision);
            s.scopeNightVisionModifiers = r.getString("Scope", "sNightVisionModifiers", s.scopeNightVisionModifiers);
            s.grabEnabled = r.getBool("Grab", "bEnabled", s.grabEnabled);
            s.grabHeldHits = r.getBool("Grab", "bHeldHits", s.grabHeldHits);
            s.grabHeldHitsAsPunch = r.getBool("Grab", "bHeldHitsAsPunch", s.grabHeldHitsAsPunch);
            s.grabReach = r.getFloat("Grab", "fReachUnits", s.grabReach);
            s.grabPalm = r.getFloat("Grab", "fPalmUnits", s.grabPalm);
            s.grabSearchMargin = r.getFloat("Grab", "fSearchMarginUnits", s.grabSearchMargin);
            s.grabMostKg = r.getFloat("Grab", "fMostKg", s.grabMostKg);
            s.grabMostSpeed = r.getFloat("Grab", "fMostUnitsPerSecond", s.grabMostSpeed);
            s.grabLightKg = r.getFloat("Grab", "fLightKg", s.grabLightKg);
            s.grabHeavyLeast = r.getFloat("Grab", "fHeavyLeast", s.grabHeavyLeast);
            s.grabKeepUp = r.getBool("Grab", "bKeepUpWithPlayer", s.grabKeepUp);
            s.grabCarry = r.getBool("Grab", "bCarryContents", s.grabCarry);
            s.grabCarryAbove = std::clamp(r.getFloat("Grab", "fCarryAboveUnits", s.grabCarryAbove), 0.0f, 100.0f);
            s.grabCarryMostChange = std::max(r.getFloat("Grab", "fCarryMostChange", s.grabCarryMostChange), 0.0f);
            s.grabPlayerSpeedSeconds = std::clamp(r.getFloat("Grab", "fPlayerSpeedSeconds", s.grabPlayerSpeedSeconds), 0.0f, 0.3f);
            s.grabLead = r.getBool("Grab", "bLeadWithPlayer", s.grabLead);
            s.grabLeadSpeedSeconds = std::clamp(r.getFloat("Grab", "fLeadSpeedSeconds", s.grabLeadSpeedSeconds), 0.0f, 0.3f);
            s.grabHeavySlows = r.getBool("Grab", "bHeavySlows", s.grabHeavySlows);
            s.grabSlowPerKg = std::max(r.getFloat("Grab", "fHeavySlowPercentPerKg", s.grabSlowPerKg), 0.0f);
            s.grabSlowExponent = std::clamp(r.getFloat("Grab", "fHeavySlowExponent", s.grabSlowExponent), 0.0f, 4.0f);
            s.grabSlowMost = std::clamp(r.getFloat("Grab", "fHeavySlowMostPercent", s.grabSlowMost), 0.0f, 95.0f);
            s.grabSlowFade = std::max(r.getFloat("Grab", "fHeavySlowFadeSeconds", s.grabSlowFade), 0.0f);
            s.grabThrowSeconds = r.getFloat("Grab", "fThrowSeconds", s.grabThrowSeconds);
            s.grabThrowScale = r.getFloat("Grab", "fThrowScale", s.grabThrowScale);
            s.grabThrowLikeGrenades = r.getBool("Grab", "bThrowLikeGrenades", s.grabThrowLikeGrenades);
            s.grabThrowEased = r.getBool("Grab", "bThrowEased", s.grabThrowEased);
            s.grabThrowFromPlayer = r.getBool("Grab", "bThrowFromPlayer", s.grabThrowFromPlayer);
            s.grabThrowMost = r.getFloat("Grab", "fThrowMostUnitsPerSecond", s.grabThrowMost);
            s.grabThrowSpinScale = std::clamp(r.getFloat("Grab", "fThrowSpinScale", s.grabThrowSpinScale), 0.0f, 5.0f);
            s.grabThrowSpinMost = std::clamp(r.getFloat("Grab", "fThrowSpinMostMetresPerSecond", s.grabThrowSpinMost), 0.0f, 100.0f);
            s.grabBreak = r.getFloat("Grab", "fBreakUnits", s.grabBreak);
            s.grabBodies = r.getBool("Grab", "bBodies", s.grabBodies);
            s.grabKnockedDown = r.getBool("Grab", "bKnockedDown", s.grabKnockedDown);
            s.grabKnockedStaysDown = r.getBool("Grab", "bKnockedStaysDown", s.grabKnockedStaysDown);
            s.grabStanding = r.getBool("Grab", "bStanding", s.grabStanding);
            s.grabOutOfFurniture = r.getBool("Grab", "bOutOfFurniture", s.grabOutOfFurniture);
            s.grabOutOfFurnitureSeconds = std::clamp(r.getFloat("Grab", "fOutOfFurnitureSeconds", s.grabOutOfFurnitureSeconds), 0.1f, 10.0f);
            s.grabOutOfFurnitureSettleSeconds = std::clamp(r.getFloat("Grab", "fOutOfFurnitureSettleSeconds", s.grabOutOfFurnitureSettleSeconds), 0.0f, 5.0f);
            s.grabYank = r.getBool("Grab", "bYank", s.grabYank);
            s.grabYankMetresPerSecond = std::clamp(r.getFloat("Grab", "fYankMetresPerSecond", s.grabYankMetresPerSecond), 0.5f, 50.0f);
            s.grabYankSpeedSeconds = std::clamp(r.getFloat("Grab", "fYankSpeedSeconds", s.grabYankSpeedSeconds), 0.01f, 0.5f);
            s.grabYankLookBackSeconds = std::clamp(r.getFloat("Grab", "fYankLookBackSeconds", s.grabYankLookBackSeconds), 0.0f, 1.0f);
            s.grabYankUndamped = r.getBool("Grab", "bYankUndamped", s.grabYankUndamped);
            s.grabYankAcross = std::clamp(r.getFloat("Grab", "fYankAcross", s.grabYankAcross), 0.0f, 5.0f);
            s.grabYankUp = std::clamp(r.getFloat("Grab", "fYankUp", s.grabYankUp), 0.0f, 5.0f);
            s.grabYankDown = std::clamp(r.getFloat("Grab", "fYankDown", s.grabYankDown), 0.0f, 5.0f);
            s.grabYankJointFade = std::clamp(r.getFloat("Grab", "fYankJointFade", s.grabYankJointFade), 0.0f, 1.0f);
            s.grabYankJoints = std::clamp(r.getInt("Grab", "iYankJoints", s.grabYankJoints), 0, 32);
            s.grabYankKnock = std::clamp(r.getFloat("Grab", "fYankKnock", s.grabYankKnock), 0.0f, 100.0f);
            s.grabFootTrip = r.getBool("Grab", "bFootTrip", s.grabFootTrip);
            s.grabFootTripUnits = std::clamp(r.getFloat("Grab", "fFootTripUnits", s.grabFootTripUnits), 1.0f, 500.0f);
            s.grabFootTripCooldownSeconds = std::clamp(r.getFloat("Grab", "fFootTripCooldownSeconds", s.grabFootTripCooldownSeconds), 0.0f, 60.0f);
            s.grabFootTripActionPoints = std::clamp(r.getFloat("Grab", "fFootTripActionPoints", s.grabFootTripActionPoints), 0.0f, 1000.0f);
            s.grabFootTripBones = r.getString("Grab", "sFootTripBones", s.grabFootTripBones);
            s.grabStretchLetGo = r.getBool("Grab", "bStretchLetGo", s.grabStretchLetGo);
            s.grabStretchUnits = std::clamp(r.getFloat("Grab", "fStretchUnits", s.grabStretchUnits), 1.0f, 500.0f);
            s.grabStretchYankMetresPerSecond = std::clamp(r.getFloat("Grab", "fStretchYankMetresPerSecond", s.grabStretchYankMetresPerSecond), 0.0f, 20.0f);
            s.grabStretchWalkingUnits = std::clamp(r.getFloat("Grab", "fStretchWalkingUnits", s.grabStretchWalkingUnits), 1.0f, 5000.0f);
            s.grabLivingActionPoints = std::clamp(r.getFloat("Grab", "fLivingActionPoints", s.grabLivingActionPoints), 0.0f, 100.0f);
            s.grabLivingHostileActionPoints = std::clamp(r.getFloat("Grab", "fLivingHostileActionPoints", s.grabLivingHostileActionPoints), 0.0f, 100.0f);
            s.grabAggression = r.getBool("Grab", "bAggression", s.grabAggression);
            s.grabAggressionLowSeconds = std::clamp(r.getFloat("Grab", "fAggressionLowSeconds", s.grabAggressionLowSeconds), 0.0f, 1000.0f);
            s.grabAggressionHighSeconds = std::clamp(r.getFloat("Grab", "fAggressionHighSeconds", s.grabAggressionHighSeconds), 0.0f, 1000.0f);
            s.grabAggressionAssaultSeconds = std::clamp(r.getFloat("Grab", "fAggressionAssaultSeconds", s.grabAggressionAssaultSeconds), 0.0f, 1000.0f);
            s.grabAggressionMostSeconds = std::clamp(r.getFloat("Grab", "fAggressionMostSeconds", s.grabAggressionMostSeconds), 0.0f, 1000.0f);
            s.grabAggressionForgetAfterSeconds = std::clamp(r.getFloat("Grab", "fAggressionForgetAfterSeconds", s.grabAggressionForgetAfterSeconds), 0.0f, 1000.0f);
            s.grabAggressionShoveSeconds = std::clamp(r.getFloat("Grab", "fAggressionShoveSeconds", s.grabAggressionShoveSeconds), 0.0f, 1000.0f);
            s.grabAggressionKnockSeconds = std::clamp(r.getFloat("Grab", "fAggressionKnockSeconds", s.grabAggressionKnockSeconds), 0.0f, 1000.0f);
            s.grabAggressionBump = r.getBool("Grab", "bAggressionBump", s.grabAggressionBump);
            s.grabAggressionBumpEverySeconds = std::clamp(r.getFloat("Grab", "fAggressionBumpEverySeconds", s.grabAggressionBumpEverySeconds), 0.0f, 1000.0f);
            s.grabAggressionForgiveUnits = std::clamp(r.getFloat("Grab", "fAggressionForgiveUnits", s.grabAggressionForgiveUnits), 0.0f, 100000.0f);
            s.grabHeldWalks = r.getBool("Grab", "bHeldWalks", s.grabHeldWalks);
            s.grabHeldWalkStartUnits = std::clamp(r.getFloat("Grab", "fHeldWalkStartUnits", s.grabHeldWalkStartUnits), 0.0f, 1000.0f);
            s.grabHeldWalkStopUnits = std::clamp(r.getFloat("Grab", "fHeldWalkStopUnits", s.grabHeldWalkStopUnits), 0.0f, 1000.0f);
            s.grabHeldWalkStartUnitsTwoHanded = std::clamp(r.getFloat("Grab", "fHeldWalkStartUnitsTwoHanded", s.grabHeldWalkStartUnitsTwoHanded), 0.0f, 1000.0f);
            s.grabHeldWalkStopUnitsTwoHanded = std::clamp(r.getFloat("Grab", "fHeldWalkStopUnitsTwoHanded", s.grabHeldWalkStopUnitsTwoHanded), 0.0f, 1000.0f);
            s.grabHeldWalkInfluence = std::clamp(r.getFloat("Grab", "fHeldWalkInfluence", s.grabHeldWalkInfluence), 0.0f, 1000.0f);
            s.grabHeldWalkLeastUnitsPerSecond = std::clamp(r.getFloat("Grab", "fHeldWalkLeastUnitsPerSecond", s.grabHeldWalkLeastUnitsPerSecond), 0.0f, 10000.0f);
            s.grabHeldWalkMostUnitsPerSecond = std::clamp(r.getFloat("Grab", "fHeldWalkMostUnitsPerSecond", s.grabHeldWalkMostUnitsPerSecond), 0.0f, 10000.0f);
            s.grabHeldWalkSpeedScale = std::clamp(r.getFloat("Grab", "fHeldWalkSpeedScale", s.grabHeldWalkSpeedScale), 0.0f, 100.0f);
            s.grabHeldWalkThroughClips = r.getBool("Grab", "bHeldWalkThroughClips", s.grabHeldWalkThroughClips);
            s.grabHeldWalkTurns = r.getBool("Grab", "bHeldWalkTurns", s.grabHeldWalkTurns);
            s.grabHeldWalkTurnStartDegrees = std::clamp(r.getFloat("Grab", "fHeldWalkTurnStartDegrees", s.grabHeldWalkTurnStartDegrees), 5.0f, 89.0f);
            s.grabHeldWalkTurnStartUnits = std::clamp(r.getFloat("Grab", "fHeldWalkTurnStartUnits", s.grabHeldWalkTurnStartUnits), 0.0f, 100.0f);
            s.grabHeldWalkTurnStopDegrees = std::clamp(r.getFloat("Grab", "fHeldWalkTurnStopDegrees", s.grabHeldWalkTurnStopDegrees), 1.0f, 89.0f);
            s.grabHeldWalkTurnDegreesPerSecond = std::clamp(r.getFloat("Grab", "fHeldWalkTurnDegreesPerSecond", s.grabHeldWalkTurnDegreesPerSecond), 10.0f, 1080.0f);
            s.grabHeldWalkMotionDriven = r.getBool("Grab", "bHeldWalkMotionDriven", s.grabHeldWalkMotionDriven);
            s.grabHeldWalkNormalised = r.getBool("Grab", "bHeldWalkNormalised", s.grabHeldWalkNormalised);
            s.grabKnockedPullUnitsPerSecond = std::clamp(r.getFloat("Grab", "fKnockedPullUnitsPerSecond", s.grabKnockedPullUnitsPerSecond), 0.0f, 5000.0f);
            s.grabBodyBreak = std::max(r.getFloat("Grab", "fBodyBreakUnits", s.grabBodyBreak), 1.0f);
            s.grabBreakSeconds = r.getFloat("Grab", "fBreakSeconds", s.grabBreakSeconds);
            s.grabLeaveSeconds = r.getFloat("Grab", "fLeaveSeconds", s.grabLeaveSeconds);
            s.grabLeaveClearUnits = std::max(0.0f, r.getFloat("Grab", "fLeaveClearUnits", s.grabLeaveClearUnits));
            s.grabLeaveOverHeld = r.getBool("Grab", "bLeaveOverHeld", s.grabLeaveOverHeld);
            s.grabPull = r.getBool("Grab", "bPull", s.grabPull);
            s.grabPullReach = r.getFloat("Grab", "fPullReachUnits", s.grabPullReach);
            s.grabPullDegrees = r.getFloat("Grab", "fPullDegrees", s.grabPullDegrees);
            s.grabPullRadius = std::clamp(r.getFloat("Grab", "fPullRadiusUnits", s.grabPullRadius), 0.0f, 140.0f);
            s.grabPullLeeway = std::clamp(r.getFloat("Grab", "fPullLeewaySeconds", s.grabPullLeeway), 0.0f, 2.0f);
            {
                std::string from = r.getString("Grab", "sPullFrom", s.grabPullFromPalm ? "palm" : "pointer");
                std::transform(from.begin(), from.end(), from.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (from != "palm" && from != "pointer") REX::WARN("config: [Grab] sPullFrom={} isn't palm or pointer: pointer", from);
                s.grabPullFromPalm = from == "palm";
            }
            s.grabPullPalmTilt = std::clamp(r.getFloat("Grab", "fPullPalmTiltDegrees", s.grabPullPalmTilt), -90.0f, 90.0f);
            s.grabPullMostSpeed = r.getFloat("Grab", "fPullMostUnitsPerSecond", s.grabPullMostSpeed);
            s.grabPullSeconds = r.getFloat("Grab", "fPullSeconds", s.grabPullSeconds);
            s.grabPullArrive = r.getFloat("Grab", "fPullArriveUnits", s.grabPullArrive);
            s.grabPullTimeByDistance = r.getBool("Grab", "bPullTimeByDistance", s.grabPullTimeByDistance);
            s.grabPullTimeA = r.getFloat("Grab", "fPullTimeA", s.grabPullTimeA);
            s.grabPullTimeB = r.getFloat("Grab", "fPullTimeB", s.grabPullTimeB);
            s.grabPullTimeC = std::max(r.getFloat("Grab", "fPullTimeC", s.grabPullTimeC), 0.0f);
            s.grabPullMode = std::clamp(r.getInt("Grab", "iPullMode", s.grabPullMode), 1, 3);
            s.grabFlickSpeed = std::max(r.getFloat("Grab", "fFlickMetresPerSecond", s.grabFlickSpeed), 0.0f);
            s.grabFlickSeconds = std::clamp(r.getFloat("Grab", "fFlickSeconds", s.grabFlickSeconds), 0.02f, 0.3f);
            s.grabPullArc = std::clamp(r.getFloat("Grab", "fPullArcShare", s.grabPullArc), 0.0f, 1.0f);
            s.grabFlickUp = r.getBool("Grab", "bFlickUp", s.grabFlickUp);
            s.grabFlickAway = r.getBool("Grab", "bFlickAway", s.grabFlickAway);
            s.grabFlickUndamped = r.getBool("Grab", "bFlickUndamped", s.grabFlickUndamped);
            s.grabPullCatch = std::clamp(r.getFloat("Grab", "fPullCatchUnits", s.grabPullCatch), 0.0f, 210.0f);
            s.grabPullCatchLeeway = std::clamp(r.getFloat("Grab", "fPullCatchLeewaySeconds", s.grabPullCatchLeeway), 0.0f, 2.0f);
            s.grabPullCatchAfter = std::clamp(r.getFloat("Grab", "fPullCatchAfterSeconds", s.grabPullCatchAfter), 0.0f, 10.0f);
            s.grabPullAimSeconds = std::clamp(r.getFloat("Grab", "fPullAimSeconds", s.grabPullAimSeconds), 0.0f, 2.0f);
            s.grabPullAimTrack = std::clamp(r.getFloat("Grab", "fPullAimTrackSeconds", s.grabPullAimTrack), 0.0f, 2.0f);
            s.grabPullAimAbove = std::clamp(r.getFloat("Grab", "fPullAimAboveUnits", s.grabPullAimAbove), -30.0f, 30.0f);
            s.grabPullCatchHeld = r.getBool("Grab", "bPullCatchHeld", s.grabPullCatchHeld);
            s.grabPullCatchSeconds = std::clamp(r.getFloat("Grab", "fPullCatchSeconds", s.grabPullCatchSeconds), 0.02f, 2.0f);
            s.grabPullLetKeeps = r.getBool("Grab", "bPullLetKeepsSpeed", s.grabPullLetKeeps);
            s.grabPullCatchLetDrops = r.getBool("Grab", "bPullCatchLetDrops", s.grabPullCatchLetDrops);
            s.grabGroupWholeModel = r.getBool("Grab", "bGroupWholeModel", s.grabGroupWholeModel);
            s.grabPullForgetsSpeed = r.getBool("Grab", "bPullForgetsSpeed", s.grabPullForgetsSpeed);
            s.grabPullKeepsUp = r.getBool("Grab", "bPullKeepsUp", s.grabPullKeepsUp);
            s.grabPullPresents = r.getBool("Grab", "bPullPresents", s.grabPullPresents);
            s.grabPresentRatio = std::max(r.getFloat("Grab", "fPresentLongRatio", s.grabPresentRatio), 1.0f);
            s.grabPresentTilt = std::clamp(r.getFloat("Grab", "fPresentTiltDegrees", s.grabPresentTilt), -90.0f, 90.0f);
            s.grabSavedHolds = r.getBool("Grab", "bSavedHolds", s.grabSavedHolds);
            s.grabHoldEaseSeconds = std::clamp(r.getFloat("Grab", "fHoldEaseSeconds", s.grabHoldEaseSeconds), 0.0f, 2.0f);
            s.grabTriggerEquips = r.getBool("Grab", "bTriggerEquips", s.grabTriggerEquips);
            s.grabMouthUse = r.getBool("Grab", "bMouthUse", s.grabMouthUse);
            s.grabMouthForward = std::clamp(r.getFloat("Grab", "fMouthForwardUnits", s.grabMouthForward), -30.0f, 30.0f);
            s.grabMouthBelow = std::clamp(r.getFloat("Grab", "fMouthBelowUnits", s.grabMouthBelow), -30.0f, 30.0f);
            s.grabMouthRadius = std::clamp(r.getFloat("Grab", "fMouthRadiusUnits", s.grabMouthRadius), 0.0f, 30.0f);
            s.grabMouthSeconds = std::clamp(r.getFloat("Grab", "fMouthSeconds", s.grabMouthSeconds), 0.0f, 5.0f);
            s.grabMouthMostSpeed = std::clamp(r.getFloat("Grab", "fMouthMostSpeed", s.grabMouthMostSpeed), 0.0f, 10000.0f);
            s.grabAidInjects = r.getBool("Grab", "bAidInjects", s.grabAidInjects);
            s.grabAidSeconds = std::clamp(r.getFloat("Grab", "fAidSeconds", s.grabAidSeconds), 0.0f, 5.0f);
            s.grabAidPointDegrees = std::clamp(r.getFloat("Grab", "fAidPointDegrees", s.grabAidPointDegrees), 0.0f, 90.0f);
            s.grabAidTorsoTopCm = std::clamp(r.getFloat("Grab", "fAidTorsoTopCm", s.grabAidTorsoTopCm), 0.0f, 200.0f);
            s.grabAidTorsoBottomCm = std::clamp(r.getFloat("Grab", "fAidTorsoBottomCm", s.grabAidTorsoBottomCm), 0.0f, 200.0f);
            s.grabAidTorsoBackCm = std::clamp(r.getFloat("Grab", "fAidTorsoBackCm", s.grabAidTorsoBackCm), -50.0f, 50.0f);
            s.grabAidTorsoRadiusCm = std::clamp(r.getFloat("Grab", "fAidTorsoRadiusCm", s.grabAidTorsoRadiusCm), 0.0f, 60.0f);
            s.grabAidArmCm = std::clamp(r.getFloat("Grab", "fAidArmCm", s.grabAidArmCm), 0.0f, 60.0f);
            s.grabAidArmRadiusCm = std::clamp(r.getFloat("Grab", "fAidArmRadiusCm", s.grabAidArmRadiusCm), 0.0f, 30.0f);
            s.grabPullSeats = r.getBool("Grab", "bPullSeats", s.grabPullSeats);
            s.grabSeatUnits = std::clamp(r.getFloat("Grab", "fSeatUnits", s.grabSeatUnits), 0.0f, 10.0f);
            s.grabSeatByMesh = r.getBool("Grab", "bSeatByMesh", s.grabSeatByMesh);
            s.grabSeatSlabUnits = std::clamp(r.getFloat("Grab", "fSeatSlabUnits", s.grabSeatSlabUnits), 0.0f, 50.0f);
            s.grabTakeDrawsIn = r.getBool("Grab", "bTakeDrawsIn", s.grabTakeDrawsIn);
            s.grabTakeDrawInLeast = std::clamp(r.getFloat("Grab", "fTakeDrawInLeastUnits", s.grabTakeDrawInLeast), 0.0f, 100.0f);
            s.grabTakeDrawInMost = std::clamp(r.getFloat("Grab", "fTakeDrawInMostUnits", s.grabTakeDrawInMost), 0.0f, 500.0f);
            s.grabFingersClose = r.getBool("Grab", "bFingersClose", s.grabFingersClose);
            s.grabFingerRadius = std::clamp(r.getFloat("Grab", "fFingerRadiusUnits", s.grabFingerRadius), 0.0f, 5.0f);
            s.grabFingerTip = std::clamp(r.getFloat("Grab", "fFingerTipUnits", s.grabFingerTip), 0.0f, 10.0f);
            s.grabFingersRoundWithin = std::clamp(r.getFloat("Grab", "fFingersRoundWithin", s.grabFingersRoundWithin), 0.0f, 10.0f);
            s.grabFingerHint = r.getBool("Grab", "bFingerHint", s.grabFingerHint);
            s.grabFingerHintCurl = std::clamp(r.getFloat("Grab", "fFingerHintCurl", s.grabFingerHintCurl), 0.0f, 1.0f);
            s.grabFingerHintMostSpeed = std::clamp(r.getFloat("Grab", "fFingerHintMostSpeed", s.grabFingerHintMostSpeed), 0.0f, 20.0f);
            s.grabFingerHintSpeedSeconds = std::clamp(r.getFloat("Grab", "fFingerHintSpeedSeconds", s.grabFingerHintSpeedSeconds), 0.01f, 0.5f);
            s.grabFingerHintAfterLet = std::clamp(r.getFloat("Grab", "fFingerHintAfterLetSeconds", s.grabFingerHintAfterLet), 0.0f, 5.0f);
            s.grabThrownNoise = r.getBool("Grab", "bThrownNoise", s.grabThrownNoise);
            s.grabNoiseLeastSpeed = std::clamp(r.getFloat("Grab", "fNoiseLeastSpeed", s.grabNoiseLeastSpeed), 0.0f, 100.0f);
            s.grabNoiseSilentKg = std::max(r.getFloat("Grab", "fNoiseSilentKg", s.grabNoiseSilentKg), 0.0f);
            s.grabNoiseNormalKg = std::max(r.getFloat("Grab", "fNoiseNormalKg", s.grabNoiseNormalKg), 0.0f);
            s.grabNoiseLoudKg = std::max(r.getFloat("Grab", "fNoiseLoudKg", s.grabNoiseLoudKg), 0.0f);
            s.grabLandChange = std::clamp(r.getFloat("Grab", "fLandChange", s.grabLandChange), 0.1f, 100.0f);
            s.grabLandWatchSeconds = std::clamp(r.getFloat("Grab", "fLandWatchSeconds", s.grabLandWatchSeconds), 0.0f, 120.0f);
            s.grabLandEverySeconds = std::clamp(r.getFloat("Grab", "fLandEverySeconds", s.grabLandEverySeconds), 0.0f, 10.0f);
            s.grabLandPartingSeconds = std::clamp(r.getFloat("Grab", "fLandPartingSeconds", s.grabLandPartingSeconds), 0.0f, 1.0f);
            s.grabThrownBreaks = r.getBool("Grab", "bThrownBreaks", s.grabThrownBreaks);
            s.grabBreakLeastSpeed = std::clamp(r.getFloat("Grab", "fBreakLeastSpeed", s.grabBreakLeastSpeed), 0.0f, 100.0f);
            s.grabBreakDamage = std::clamp(r.getFloat("Grab", "fBreakDamage", s.grabBreakDamage), 0.0f, 10000.0f);
            s.grabBreakSelfDamage = std::clamp(r.getFloat("Grab", "fBreakSelfDamage", s.grabBreakSelfDamage), 0.0f, 10000.0f);
            s.grabSmashGlass = r.getBool("Grab", "bSmashGlass", s.grabSmashGlass);
            s.grabSmashPersistent = r.getBool("Grab", "bSmashPersistent", s.grabSmashPersistent);
            s.grabSmashLeastSpeed = std::clamp(r.getFloat("Grab", "fSmashLeastSpeed", s.grabSmashLeastSpeed), 0.0f, 100.0f);
            s.grabSmashModels = r.getString("Grab", "sSmashModels", s.grabSmashModels);
            s.grabSmashNotModels = r.getString("Grab", "sSmashNotModels", s.grabSmashNotModels);
            s.grabSmashSound = r.getString("Grab", "sSmashSound", s.grabSmashSound);
            s.grabSmashPieces = r.getString("Grab", "sSmashPieces", s.grabSmashPieces);
            s.grabSmashPiecesScale = std::clamp(r.getFloat("Grab", "fSmashPiecesScale", s.grabSmashPiecesScale), 0.01f, 5.0f);
            s.grabThrownHurts = r.getBool("Grab", "bThrownHurts", s.grabThrownHurts);
            s.grabHurtLeastSpeed = std::clamp(r.getFloat("Grab", "fHurtLeastSpeed", s.grabHurtLeastSpeed), 0.0f, 100.0f);
            s.grabHurtLeastKg = std::clamp(r.getFloat("Grab", "fHurtLeastKg", s.grabHurtLeastKg), 0.0f, 10000.0f);
            s.grabThrownByWeight = r.getBool("Grab", "bThrownByWeight", s.grabThrownByWeight);
            s.grabThrownDamagePerWeight = std::clamp(r.getFloat("Grab", "fThrownDamagePerWeight", s.grabThrownDamagePerWeight), 0.0f, 1000.0f);
            s.grabThrownPointsPerWeight = std::clamp(r.getFloat("Grab", "fThrownActionPointsPerWeight", s.grabThrownPointsPerWeight), 0.0f, 1000.0f);
            s.grabThrownWeightPerKg = std::clamp(r.getFloat("Grab", "fThrownWeightPerKg", s.grabThrownWeightPerKg), 0.0f, 100.0f);
            s.grabThrownPushes = r.getBool("Grab", "bThrownPushes", s.grabThrownPushes);
            s.grabPushMomentum = std::clamp(r.getFloat("Grab", "fPushMomentum", s.grabPushMomentum), 0.0f, 100000.0f);
            s.grabTwoHands = r.getBool("Grab", "bTwoHands", s.grabTwoHands);
            s.grabTwoHandsBreak = std::clamp(r.getFloat("Grab", "fTwoHandsBreakUnits", s.grabTwoHandsBreak), 1.0f, 200.0f);
            s.grabScanFrames = std::max(r.getInt("Grab", "iScanFrames", s.grabScanFrames), 1);
            s.grabMarker = r.getBool("Grab", "bMarker", s.grabMarker);
            s.grabMarkerDegrees = r.getFloat("Grab", "fMarkerDegrees", s.grabMarkerDegrees);
            {
                static const char* const kRgba[]{ "Red", "Green", "Blue", "Alpha" };
                for (int i = 0; i < 4; ++i) s.grabMarkerColor[i] = r.getFloat("Grab", std::string("fMarker").append(kRgba[i]), s.grabMarkerColor[i]);
            }
            s.grabHighlight = r.getBool("Grab", "bHighlight", s.grabHighlight);
            {
                static const char* const kRgb[]{ "Red", "Green", "Blue" };
                for (int i = 0; i < 3; ++i) s.grabHighlightColor[i] = std::clamp(r.getFloat("Grab", std::string("fHighlight").append(kRgb[i]), s.grabHighlightColor[i]), 0.0f, 1.0f);
            }
            s.grabHighlightIntensity = std::clamp(r.getFloat("Grab", "fHighlightIntensity", s.grabHighlightIntensity), 0.0f, 1.0f);
            s.grabStash = r.getBool("Grab", "bStash", s.grabStash);
            s.grabStashForwardCm = r.getFloat("Grab", "fStashForwardCm", s.grabStashForwardCm);
            s.grabStashBelowCm = r.getFloat("Grab", "fStashBelowCm", s.grabStashBelowCm);
            s.grabStashSideCm = r.getFloat("Grab", "fStashSideCm", s.grabStashSideCm);
            s.grabHaptics = r.getBool("Grab", "bHaptics", s.grabHaptics);
            s.grabHapticSeconds = r.getFloat("Grab", "fHapticSeconds", s.grabHapticSeconds);
            s.grabHapticStrength = r.getFloat("Grab", "fHapticStrength", s.grabHapticStrength);
            s.grabHapticByMass = r.getBool("Grab", "bHapticByMass", s.grabHapticByMass);
            s.grabHapticBase = std::clamp(r.getFloat("Grab", "fHapticBase", s.grabHapticBase), 0.0f, 1.0f);
            s.grabHapticPerKg = std::max(r.getFloat("Grab", "fHapticPerKg", s.grabHapticPerKg), 0.0f);
            s.grabHapticExponent = std::clamp(r.getFloat("Grab", "fHapticMassExponent", s.grabHapticExponent), 0.0f, 4.0f);
            s.grabLog = r.getBool("Grab", "bLog", s.grabLog);
            s.grabLogEvery = std::clamp(r.getInt("Grab", "iLogEveryFrames", s.grabLogEvery), 1, 1000);
            s.physicsLogForm = static_cast<std::uint32_t>(r.getInt("Physics", "iLogForm", static_cast<int>(s.physicsLogForm)));
            s.twoHand = r.getBool("Hands", "bTwoHand", s.twoHand);
            s.twoHandMelee = r.getBool("Hands", "bTwoHandMelee", s.twoHandMelee);
            s.handsArmorHideOnReload = r.getBool("Hands", "bPowerArmorHideOnReload", s.handsArmorHideOnReload);
            if (const std::string shapes = r.getString("Hands", "sPowerArmorTwoHandHide", "?"); shapes != "?") {   // left empty, none
                s.handsArmorTwoHandHide.clear();
                std::string_view rest = shapes;
                while (!rest.empty()) {
                    const auto comma = rest.find(',');
                    if (const auto name = config::trim(rest.substr(0, comma)); !name.empty()) s.handsArmorTwoHandHide.emplace_back(name);
                    if (comma == std::string_view::npos) break;
                    rest.remove_prefix(comma + 1);
                }
            }
            s.swungHolds = r.getBool("Hands", "bSwungHolds", s.swungHolds);
            s.swungHoldTwoHanded = r.getString("Hands", "sSwungHoldTwoHanded", s.swungHoldTwoHanded);
            s.mirrorByShape = r.getBool("Hands", "bMirrorByShape", s.mirrorByShape);
            s.mirrorGunFingers = r.getBool("Hands", "bMirrorGunFingers", s.mirrorGunFingers);
            s.twoHandMeleeLeast = std::clamp(r.getFloat("Hands", "fTwoHandMeleeLeastUnits", s.twoHandMeleeLeast), 0.0f, 60.0f);
            s.twoHandSettings.toggle = r.getBool("Hands", "bTwoHandToggle", s.twoHandSettings.toggle);
            s.twoHandReachBox = r.getBool("Hands", "bTwoHandReachBox", s.twoHandReachBox);
            s.twoHandSettings.boxLeast = std::clamp(r.getFloat("Hands", "fTwoHandBoxLeastUnits", s.twoHandSettings.boxLeast), 0.0f, 60.0f);
            s.twoHandSettings.reach = r.getFloat("Hands", "fTwoHandReachMetres", s.twoHandSettings.reach / 70.0f) * 70.0f;
            s.twoHandSettings.letGo = r.getFloat("Hands", "fTwoHandLetGoMetres", s.twoHandSettings.letGo / 70.0f) * 70.0f;
            s.twoHandSettings.seconds = r.getFloat("Hands", "fTwoHandSeconds", s.twoHandSettings.seconds);
            s.twoHandPalm = r.getFloat("Hands", "fTwoHandPalmUnits", s.twoHandPalm);
            s.turnsAtWrist = r.getBool("Hands", "bTurnsAtWrist", s.turnsAtWrist);
            s.wristMoveAlongBarrel = r.getBool("Hands", "bWristMoveAlongBarrel", s.wristMoveAlongBarrel);
            s.twoHandTurnsAtGrip = r.getBool("Hands", "bTwoHandTurnsAtGrip", s.twoHandTurnsAtGrip);
            s.twoHandAnimationGrip = r.getBool("Hands", "bTwoHandAnimationGrip", s.twoHandAnimationGrip);
            s.offHandCarries = r.getBool("Hands", "bOffHandCarries", s.offHandCarries);
            s.carryRetakeReach = std::max(0.0f, r.getFloat("Hands", "fCarryRetakeMetres", s.carryRetakeReach / 70.0f) * 70.0f);
            s.carryRetakeRadius = std::max(0.0f, r.getFloat("Hands", "fCarryRetakeRadiusMetres", s.carryRetakeRadius / 70.0f) * 70.0f);
            s.gunHoldMost = r.getFloat("Hands", "fGunHoldMostUnits", s.gunHoldMost);
            s.gunHoldEaseSeconds = r.getFloat("Hands", "fGunHoldEaseSeconds", s.gunHoldEaseSeconds);
            s.twoHandAnimationGripMost = std::clamp(r.getFloat("Hands", "fTwoHandAnimationGripMostUnits", s.twoHandAnimationGripMost), 0.0f, 100.0f);
            s.twoHandAnimationTurn = std::clamp(r.getFloat("Hands", "fTwoHandAnimationTurn", s.twoHandAnimationTurn), 0.0f, 1.0f);
            s.twoHandSlide = std::clamp(r.getFloat("Hands", "fTwoHandSlideMetres", s.twoHandSlide / 70.0f), 0.0f, 2.0f) * 70.0f;
            s.twoHandSlideNearest = std::clamp(r.getFloat("Hands", "fTwoHandSlideNearestMetres", s.twoHandSlideNearest / 70.0f), 0.0f, 2.0f) * 70.0f;
            s.twoHandSlideFollows = r.getBool("Hands", "bTwoHandSlideFollows", s.twoHandSlideFollows);
            s.twoHandMeleeHandStays = r.getBool("Hands", "bTwoHandMeleeHandStays", s.twoHandMeleeHandStays);
            s.twoHandWristBackMost = std::clamp(r.getFloat("Hands", "fTwoHandWristBackMostDegrees", s.twoHandWristBackMost), 0.0f, 180.0f);
            s.twoHandWristInMost = std::clamp(r.getFloat("Hands", "fTwoHandWristInMostDegrees", s.twoHandWristInMost), 0.0f, 180.0f);
            s.twoHandWristSideMost = std::clamp(r.getFloat("Hands", "fTwoHandWristSideMostDegrees", s.twoHandWristSideMost), 0.0f, 180.0f);
            s.twoHandGrips = r.getString("Hands", "sTwoHandGrips", s.twoHandGrips);
            s.gunHandPlaces = r.getString("Hands", "sGunHandPlaces", s.gunHandPlaces);
            s.leftHandedSwapsPlaces = r.getBool("Hands", "bLeftHandedSwapsPlaces", s.leftHandedSwapsPlaces);
            s.twoHandGripKeptInReload = r.getBool("Hands", "bTwoHandGripKeptInReload", s.twoHandGripKeptInReload);
            s.twoHandHoldAfterShotSeconds = std::clamp(r.getFloat("Hands", "fTwoHandHoldAfterShotSeconds", s.twoHandHoldAfterShotSeconds), 0.0f, 10.0f);
            s.recoilByWeapon = r.getBool("Hands", "bRecoilByWeapon", s.recoilByWeapon);
            s.recoilReference = r.getFloat("Hands", "fRecoilReferenceDegrees", s.recoilReference);
            s.recoilProfiles = r.getBool("Hands", "bRecoilProfiles", s.recoilProfiles);
            {
                static constexpr const char* kFamily[]{ "Other", "Pistol", "Rifle", "Shotgun", "Heavy" };
                for (std::size_t i = 0; i < std::size(kFamily); ++i) {
                    auto& one = s.recoilProfile.oneHand[i];
                    auto& two = s.recoilProfile.twoHands[i];
                    one = std::clamp(r.getFloat("Hands", (std::string("fRecoil") + kFamily[i] + "OneHand").c_str(), one), 0.0f, 3.0f);
                    two = std::clamp(r.getFloat("Hands", (std::string("fRecoil") + kFamily[i] + "TwoHands").c_str(), two), 0.0f, 3.0f);
                }
                s.recoilProfile.laser = std::clamp(r.getFloat("Hands", "fRecoilLaser", s.recoilProfile.laser), 0.0f, 3.0f);
                s.recoilProfile.powerArmor = std::clamp(r.getFloat("Hands", "fRecoilPowerArmor", s.recoilProfile.powerArmor), 0.0f, 3.0f);
            }
            s.hapticSeconds = r.getFloat("Hands", "fHapticSeconds", s.hapticSeconds);
            s.hapticStrength = r.getFloat("Hands", "fHapticStrength", s.hapticStrength);
            s.aimFromMuzzle = r.getBool("Hands", "bAimFromMuzzle", s.aimFromMuzzle);
            s.muzzleAwayDegrees = r.getFloat("Hands", "fMuzzleAwayDegrees", s.muzzleAwayDegrees);
            s.casingsPassShots = r.getBool("Hands", "bCasingsPassShots", s.casingsPassShots);
            s.casingNames = r.getString("Hands", "sCasingNames", s.casingNames);
            s.spreadScale = std::max(0.0f, r.getFloat("Hands", "fSpreadScale", s.spreadScale));
            s.spreadAtSights = r.getBool("Hands", "bSpreadAtSights", s.spreadAtSights);
            s.placeMuzzleFlash = r.getBool("Hands", "bPlaceMuzzleFlash", s.placeMuzzleFlash);
            s.placeBeams = r.getBool("Hands", "bPlaceBeams", s.placeBeams);
            s.turnBeams = r.getBool("Hands", "bTurnBeams", s.turnBeams);
            s.placeFlames = r.getBool("Hands", "bPlaceFlames", s.placeFlames);
            s.aimFlames = r.getBool("Hands", "bAimFlames", s.aimFlames);
            s.weaponParticlesLocal = r.getString("Hands", "sWeaponParticlesLocal", s.weaponParticlesLocal);
            s.weaponLightsFollow = r.getBool("Hands", "bWeaponLightsFollow", s.weaponLightsFollow);
            s.logShots = r.getBool("Hands", "bLogShots", s.logShots);
            s.eyeSizedTargets = r.getBool("Stereo", "bEyeSizedTargets", s.eyeSizedTargets);
            s.eyeWidth = r.getInt("Stereo", "iEyeWidth", s.eyeWidth);
            s.eyeHeight = r.getInt("Stereo", "iEyeHeight", s.eyeHeight);
            s.renderScale = r.getFloat("Stereo", "fRenderScale", s.renderScale);
            s.windowVsync = r.getBool("Stereo", "bWindowVsync", s.windowVsync);
            auto intList = [](const std::string& text) {
                std::vector<int> out; std::string_view rest = text;
                while (!rest.empty()) {
                    const auto c = rest.find(','); auto part = config::trim(rest.substr(0, c)); rest.remove_prefix(c == std::string_view::npos ? rest.size() : c + 1);
                    int v; if (config::parseInt(part, v)) out.push_back(v);
                }
                return out;
            };
            auto stringList = [](const std::string& text) {
                std::vector<std::string> out; std::string_view rest = text;
                while (!rest.empty()) {
                    const auto c = rest.find(','); auto part = config::trim(rest.substr(0, c)); rest.remove_prefix(c == std::string_view::npos ? rest.size() : c + 1);
                    if (!part.empty()) out.emplace_back(part);
                }
                return out;
            };
            s.interfaceDrawLast = stringList(r.getString("Stereo", "sInterfaceDrawLast", "FlatScreenModel"));
            auto floatsInto = [](const std::string& text, float* a_out, int a_count) {
                std::string_view rest = text;
                for (int i = 0; i < a_count && !rest.empty(); ++i) {
                    const auto c = rest.find(','); auto part = config::trim(rest.substr(0, c)); rest.remove_prefix(c == std::string_view::npos ? rest.size() : c + 1);
                    float v = 0; if (config::parseFloat(part, v)) a_out[i] = v;
                }
            };
            s.handHudEnabled = r.getBool("HandHud", "bEnabled", s.handHudEnabled);
            s.handHudRefresh = r.getFloat("HandHud", "fRefreshSeconds", s.handHudRefresh);
            s.handHudPad = r.getFloat("HandHud", "fPadUnits", s.handHudPad);
            s.handHudUnit = r.getFloat("HandHud", "fMetresPerUnit", s.handHudUnit);
            s.handHudFillHealth = r.getBool("HandHud", "bFillHealthBar", s.handHudFillHealth);
            s.handHudSkipStageCovers = r.getBool("HandHud", "bSkipStageCovers", s.handHudSkipStageCovers);
            s.handHudRestLeavesOthers = r.getBool("HandHud", "bRestLeavesOthers", s.handHudRestLeavesOthers);
            s.handHudLeaveOutOthers = r.getBool("HandHud", "bLeaveOutOthers", s.handHudLeaveOutOthers);
            s.handHudReadOnShownChildren = r.getBool("HandHud", "bReadOnShownChildren", s.handHudReadOnShownChildren);
            s.handHudFindDisplayedChild = r.getBool("HandHud", "bFindDisplayedChild", s.handHudFindDisplayedChild);
            s.handHudPowerArmorNormal = r.getBool("HandHud", "bPowerArmorAsNormal", s.handHudPowerArmorNormal);
            s.handHudPowerArmorShowInPipboy = r.getBool("HandHud", "bPowerArmorShowInPipboy", s.handHudPowerArmorShowInPipboy);
            s.handHudPowerArmorShow = stringList(r.getString("HandHud", "sPowerArmorShow",
                "LeftMeters_mc.HPMeter_mc,RightMeters_mc.ActionPointMeter_mc,RightMeters_mc.AmmoCount_mc,BottomCenterGroup_mc.CompassWidget_mc"));
            s.handHudFusionCore = r.getBool("HandHud", "bFusionCoreMeter", s.handHudFusionCore);
            s.handHudFusionCoreInPipboy = r.getBool("HandHud", "bFusionCoreInPipboy", s.handHudFusionCoreInPipboy);
            s.handHudFusionCoreLabel = r.getString("HandHud", "sFusionCoreLabel", s.handHudFusionCoreLabel);
            floatsInto(r.getString("HandHud", "sFusionCoreOffset", "-150,-46"), s.handHudFusionCoreOffset, 2);
            s.handHudGlance = r.getBool("HandHud", "bGlance", s.handHudGlance);
            s.handHudFaceEyes = r.getBool("HandHud", "bFaceEyes", s.handHudFaceEyes);
            s.handHudGlanceEnter = r.getFloat("HandHud", "fGlanceEnterDegrees", s.handHudGlanceEnter);
            s.handHudGlanceLeave = r.getFloat("HandHud", "fGlanceLeaveDegrees", s.handHudGlanceLeave);
            s.handHudLook = r.getFloat("HandHud", "fLookDegrees", s.handHudLook);
            s.handHudFade = r.getFloat("HandHud", "fFadeSeconds", s.handHudFade);
            // Each piece's defaults; [HandHud.<name>] overrides them, and a name of your own in sPieces starts from nothing.
            s.handHudTargetMove = r.getFloat("HandHud", "fTargetMoveMetres", s.handHudTargetMove);
            s.handHudTargetTilt = r.getBool("HandHud", "bTargetFacesEyes", s.handHudTargetTilt);
            s.handHudCovering = stringList(r.getString("HandHud", "sCoveringMenus", "WorkshopMenu"));
            s.handHudHideWithMenus = stringList(r.getString("HandHud", "sHideWithMenus", ""));
            s.handHudTargetNearest = r.getFloat("HandHud", "fTargetNearestMetres", s.handHudTargetNearest);
            s.handHudTargetMinDegrees = std::clamp(r.getFloat("HandHud", "fTargetMinDegrees", s.handHudTargetMinDegrees), 0.0f, 90.0f);
            s.handHudTargetSettle = std::clamp(r.getFloat("HandHud", "fTargetSettleSeconds", s.handHudTargetSettle), 0.0f, 2.0f);
            s.handHudOneBodyYaw = r.getBool("HandHud", "bOneBodyYaw", s.handHudOneBodyYaw);
            s.handHudTargetMovesWithRef = r.getBool("HandHud", "bTargetMovesWithRef", s.handHudTargetMovesWithRef);
            s.handHudTargetNewList = std::clamp(r.getFloat("HandHud", "fTargetNewListSeconds", s.handHudTargetNewList), 0.0f, 3.0f);
            s.handHudTargetLayer = r.getInt("HandHud", "iTargetLayer", s.handHudTargetLayer);
            s.handHudTargetOnlyWhilePicked = r.getBool("HandHud", "bTargetOnlyWhilePicked", s.handHudTargetOnlyWhilePicked);
            s.handHudTargetReach = r.getFloat("HandHud", "fTargetReachUnits", s.handHudTargetReach);
            s.handHudTargetOnPickLine = r.getBool("HandHud", "bTargetOnPickLine", s.handHudTargetOnPickLine);
            struct PieceDefault { const char* name; const char* elements; const char* on; const char* mount; float unit; const char* shownBy; float width; const char* menu = "HUDMenu"; const char* withMenu = ""; };
            // The workshop's parts, cut from its own movie, and its hints from the button bar's while the workshop is open. Not in sPieces by
            // default. Left: the settlement's figures and the item row with its path, as FO4VR's left wand. Right: the item and what it needs,
            // and the hints, as its right. The units halve the HUD's, as the workshop's parts are wide. Mounts untried on a headset.
            static constexpr const char* kWorkshopStats = "WorkshopBase_mc.HappyBarBackground1_mc,WorkshopBase_mc.HappyBarBackground2_mc,WorkshopBase_mc.HappyBarBackground3_mc,"
                "WorkshopBase_mc.HappyBarBackground4_mc,WorkshopBase_mc.HappyBarBackground5_mc,WorkshopBase_mc.HappyBarBackground6_mc,WorkshopBase_mc.HappyBarBackground7_mc,"
                "WorkshopBase_mc.HappyBarBackground8_mc,WorkshopBase_mc.HappinessPeopleBase_mc,WorkshopBase_mc.HappinessFoodBase_mc,WorkshopBase_mc.HappinessWaterBase_mc,"
                "WorkshopBase_mc.HappinessPowerBase_mc,WorkshopBase_mc.HappinessSafetyBase_mc,WorkshopBase_mc.HappinessBedsBase_mc,WorkshopBase_mc.HappinessHappyBase_mc,"
                "WorkshopBase_mc.HappinessSizeBase_mc";
            static constexpr PieceDefault kPieces[]{
                { "Health", "LeftMeters_mc.HPMeter_mc,LeftMeters_mc.RadsMeter_mc", "left", "0,0.08,0.07,-70,0,0", 0, "", 0 },
                { "Compass", "BottomCenterGroup_mc.CompassWidget_mc", "left", "0,0.068,0.103,-70,0,0", 0.00035f, "", 0 },
                { "ActionPoints", "RightMeters_mc.ActionPointMeter_mc", "right", "0,0.08,0.07,-70,0,0", 0, "", 0 },
                { "Ammo", "RightMeters_mc.AmmoCount_mc", "right", "0,0.091,0.039,-70,0,0", 0, "", 0 },
                { "Loot", "CenterGroup_mc.QuickContainerWidget_mc,CenterGroup_mc.RolloverWidget_mc", "target", "0.25,0.1,0.5,0,0,0", 0, "CenterGroup_mc.QuickContainerWidget_mc", 0.4f },
                { "Info", "CenterGroup_mc.RolloverWidget_mc", "right", "0,0.104,-0.06,-70,0,0", 0, "!CenterGroup_mc.QuickContainerWidget_mc", 0 },
                // The hit marks round the crosshair (HitIndicator_mc) go with it, hidden: on the overlay they were marks fixed to the headset
                // (the user, 2026-12-01, playtest 30c Q1: "It should be completely suppressed").
                { "Crosshair", "CenterGroup_mc.HUDCrosshair_mc,CenterGroup_mc.HitIndicator_mc", "hide", "0,0,0,0,0,0", 0, "", 0 },
                { "FusionCore", "RightMeters_mc.NGVRFusionCore_mc", "right", "0,0.08,0.095,-70,0,0", 0, "RightMeters_mc.NGVRFusionCore_mc", 0 },
                { "WorkshopStats", kWorkshopStats, "left", "0,0.089,0.047,-70,0,0", 0.00025f, "", 0, "WorkshopMenu" },
                { "WorkshopRow", "WorkshopBase_mc.DisplayPathBase_mc,WorkshopBase_mc.RowBrackets_mc,WorkshopBase_mc.SelectionBracket_mc,WorkshopBase_mc.BuiltItemCountText_mc",
                    "left", "0,0.08,0.07,-70,0,0", 0.00025f, "", 0, "WorkshopMenu" },
                { "WorkshopItem", "WorkshopBase_mc.ItemNameBase_mc,WorkshopBase_mc.RequirementsBase_mc,WorkshopBase_mc.IconCardBase_mc,WorkshopBase_mc.PerkPanel0_mc,WorkshopBase_mc.PerkPanel1_mc",
                    "right", "0,0.08,0.07,-70,0,0", 0.00025f, "", 0, "WorkshopMenu" },
                // The game's hints only while its bar shows: FallUI hides it and keeps its own in the workshop's movie, the next piece. Before,
                // the empty bar's box framed a slice of FallUI's, ") EX" on the wrist (the user's play test, 2026-11-19, item 8; wfu3, wfu2).
                { "WorkshopHints", "ButtonBarHolder_mc", "right", "0,0.059,0.129,-70,0,0", 0.00025f, "ButtonBarHolder_mc.ButtonHintBar_mc", 0, "ButtonBarMenu", "WorkshopMenu" },
                { "WorkshopHintsFallUI", "WorkshopBase_mc.BetterButtonBar", "right", "0,0.059,0.129,-70,0,0", 0.00025f, "WorkshopBase_mc.BetterButtonBar", 0, "WorkshopMenu" },
                // The hint while you sit (WAIT), with SitWaitMenu among [UI] sWorldMenus (the user's play test of 3 December, F10 12:31:57). Twice
                // the workshop hints' size: the bar is 94 units across, 2.4 cm at theirs, "too small" (the user's play test of 4 December), 4.7
                // cm now (sitw0); 0.0005 is the user's own choice for [HandHud.WorkshopHints].
                { "SitWaitHints", "ButtonBarHolder_mc", "right", "0,0.059,0.129,-70,0,0", 0.0005f, "ButtonBarHolder_mc.ButtonHintBar_mc", 0, "ButtonBarMenu", "SitWaitMenu" },
                // LAND, while a vertibird flies you, in the same place: FO4VR has it on the gun hand too, on its touchpad.
                { "VertibirdHints", "ButtonBarHolder_mc", "right", "0,0.059,0.129,-70,0,0", 0.0005f, "ButtonBarHolder_mc.ButtonHintBar_mc", 0, "ButtonBarMenu", "VertibirdMenu" },
                // [VATS] bFloatChance's: the part box VATS has selected, hung above the target. Added to sPieces by that setting.
                { "VatsChance", "MenuInstance.PartInfos[GraphicInstance.TintedContainer.AnimationInstance.Name]", "vats", "0,0,0,0,0,0", 0.004f, "", 0, "VATSMenu" },
                // The enemy's name and health bar, hung above that enemy (sOn=enemy), as FO4VR's world_enemyBar. Not in sPieces by default.
                { "EnemyBar", "TopCenterGroup_mc.EnemyHealthMeter_mc", "enemy", "0,0,0,0,0,0", 0.004f, "TopCenterGroup_mc.EnemyHealthMeter_mc", 0 },
                // The level-up notice ("You've reached level 2. Hold (B) to open Perk chart"), PromptMenu's panel, whole ahead of the body. Left
                // on the overlay, the HUD's pieces whose boxes it crossed took parts of it away: it showed in three bits (the user's F10 of
                // 2026-11-22 23:30:01, lvx1). Not in sPieces by default.
                { "Prompt", "PromptMenuPanel_mc", "body", "0,0.2,-2,0,0,0", 0.002f, "", 0, "PromptMenu" },
                // Everything else of the HUD (sElements=*), ahead of the body: each element that shows where the overlay had it, 2 m ahead
                // at the overlay's size (fHudScale 0.6 on a Quest 2, 0.002 m a unit), turning with the body. Not in sPieces by default.
                { "Rest", "*", "body", "0,0,-2,0,0,0", 0.002f, "", 0 },
            };
            s.handHudEnemyName = r.getString("HandHud", "sEnemyNameElement", s.handHudEnemyName.c_str());
            s.handHudEnemyUp = r.getFloat("HandHud", "fEnemyUpUnits", s.handHudEnemyUp);
            s.handHudEnemyScale = std::clamp(r.getFloat("HandHud", "fEnemyScale", s.handHudEnemyScale), 0.05f, 20.0f);
            s.handHudEnemyScaleFrom = r.getFloat("HandHud", "fEnemyScaleFromUnits", s.handHudEnemyScaleFrom);
            s.handHudEnemyScalePerUnit = std::clamp(r.getFloat("HandHud", "fEnemyScalePerUnit", s.handHudEnemyScalePerUnit), 0.0f, 0.1f);
            s.handHudEnemyAboveVats = r.getFloat("HandHud", "fEnemyAboveVatsMetres", s.handHudEnemyAboveVats);
            s.handHudLog = r.getBool("HandHud", "bLog", s.handHudLog);
            s.handHudEnemyGameChoice = r.getBool("HandHud", "bEnemyGameChoice", s.handHudEnemyGameChoice);
            s.hudPieces.clear();
            auto pieceNames = stringList(r.getString("HandHud", "sPieces", "Health,Compass,ActionPoints,Ammo,Loot,Info,Crosshair,FusionCore,VertibirdHints"));
            if (s.vatsFloatChance && std::ranges::find(pieceNames, std::string("VatsChance")) == pieceNames.end()) pieceNames.emplace_back("VatsChance");
            for (const auto& name : pieceNames) {
                const PieceDefault* def = nullptr;
                for (const auto& d : kPieces) { if (name == d.name) def = &d; }
                const std::string section = "HandHud." + name;
                Settings::HudPiece piece;
                piece.name = name;
                piece.elements = stringList(r.getString(section, "sElements", def ? def->elements : ""));
                piece.menu = r.getString(section, "sMenu", def ? def->menu : "HUDMenu");
                piece.withMenu = r.getString(section, "sWithMenu", def ? def->withMenu : "");
                piece.on = r.getString(section, "sOn", def ? def->on : "overlay");
                piece.shownBy = r.getString(section, "sShownBy", def ? def->shownBy : "");
                floatsInto(r.getString(section, "sMount", def ? def->mount : "0,0,0,0,0,0"), piece.mount, 6);
                piece.width = r.getFloat(section, "fWidth", def ? def->width : 0.0f);
                piece.metresPerUnit = r.getFloat(section, "fMetresPerUnit", def ? def->unit : 0.0f);
                piece.alpha = r.getFloat(section, "fAlpha", 1.0f);
                for (const auto& name2 : stringList(r.getString(section, "sAlwaysOn", def && (name == "Health" || name == "ActionPoints") ? (name == "Health" ? "LeftMeters_mc.HPMeter_mc" : "RightMeters_mc.ActionPointMeter_mc") : ""))) piece.alwaysOn.push_back(name2);
                piece.pad = r.getFloat(section, "fPadUnits", -1.0f);
                floatsInto(r.getString(section, "sRegion", "0,0,0,0"), piece.region, 4);
                piece.inGeneralMode = r.getBool(section, "bInGeneralMode", !(name == "WorkshopRow" || name == "WorkshopItem"));
                piece.hideWith = stringList(r.getString(section, "sHideWith", ""));
                piece.shownChildrenOnly = r.getBool(section, "bShownChildrenOnly", name == "WorkshopHintsFallUI");
                piece.rest = piece.elements.size() == 1 && piece.elements[0] == "*";
                // The HUD's floating quest markers and grenade warnings are placed over their targets as the overlay shows them, and the
                // damage and hit marks round its middle: those stay on the overlay. The Crosshair piece takes the hit marks (hidden) by
                // default; an INI whose Crosshair names only the crosshair leaves them here, on the overlay as before, not on the body.
                piece.leaveOnOverlay = stringList(r.getString(section, "sLeaveOnOverlay", piece.rest ?
                    "FloatingQuestMarkerBase,CenterGroup_mc.ExplosiveIndicatorBase_mc,CenterGroup_mc.DirectionalHitIndicatorBase_mc,CenterGroup_mc.HitIndicator_mc" : ""));
                piece.cutsWhenCovered = r.getBool(section, "bCutsWhenCovered", name == "Notifications" || piece.rest);
                // The level-up prompt's panel sits inside the notifications' box: a long notice ran under it, its end cut with the prompt
                // (the user's play test of 26 November, item 1; lvR1). Moved down the stage, below that box and above the subtitles.
                // The feed's first line sits at the top of the stage, under the workshop's stats bar (0 to 73): its piece and the bar's
                // each left the other's boxes out, and a line in workshop mode came out as a strip of letters (the user's play test of 29
                // November, F10 15:14:28; wsx1: the feed's box (69 36 442 53)). 48 units down clears the bar.
                floatsInto(r.getString(section, "sStageMove", name == "Prompt" ? "0,400" : name == "Notifications" ? "0,48" : "0,0"), piece.stageMove, 2);
                // FallUI draws the prompt's text a second time, as its shadow, in a sprite of its own beside the panel. It stayed where
                // the panel had been when sStageMove moved it, on the overlay, fixed to the headset (the play test of 27 November; lvG1);
                // moved with the panel, its sprite went but what it draws didn't (lvG2). So it's hidden while the panel's moved.
                piece.stageHide = stringList(r.getString(section, "sStageHide", name == "Prompt" ? "FallUIShadow_textField" : ""));
                s.hudPieces.push_back(std::move(piece));
            }
            s.hudInEyes = r.getBool("UI", "bHudInEyes", s.hudInEyes);
            s.hudLayers = intList(r.getString("UI", "sHudLayers", "18"));
            s.modelLayerMenus = stringList(r.getString("UI", "sModelLayerMenus", ""));
            s.worldTargetOnlyMenus = stringList(r.getString("Stereo", "sWorldTargetOnlyMenus", "ContainerMenu,BarterMenu,PipboyMenu,ExamineMenu"));
            s.modelLayer = r.getInt("UI", "iModelLayer", s.modelLayer);
            floatsInto(r.getString("UI", "sModelLayerRegion", "0.167,0.765,0.665,0.101"), s.modelLayerRegion, 4);
            // "Menu:target" gives that menu a render target of its own; a bare name uses iInspectLayer.
            s.inspectLayerMenus.clear();
            s.inspectLayerOf.clear();
            for (auto& entry : stringList(r.getString("UI", "sInspectLayerMenus", ""))) {
                const auto colon = entry.find(':');
                int target = -1;
                if (colon != std::string::npos) {
                    if (!config::parseInt(config::trim(std::string_view(entry).substr(colon + 1)), target) || target < 0 || target > 100) target = -1;
                    entry = std::string(config::trim(std::string_view(entry).substr(0, colon)));
                }
                if (entry.empty()) continue;
                s.inspectLayerMenus.push_back(entry);
                s.inspectLayerOf.push_back(target);
            }
            s.inspectLayer = r.getInt("UI", "iInspectLayer", s.inspectLayer);
            s.inspectUnderMenus = r.getBool("UI", "bInspectUnderMenus", s.inspectUnderMenus);
            s.inspectLayerWhenDrawn = r.getBool("UI", "bInspectLayerWhenDrawn", s.inspectLayerWhenDrawn);
            s.inspectLayerOtherDrawn = r.getBool("UI", "bInspectLayerOtherDrawn", s.inspectLayerOtherDrawn);
            s.inspectOtherOver = r.getBool("UI", "bInspectOtherOver", s.inspectOtherOver);
            s.inspectNoGameCopy = r.getBool("UI", "bInspectNoGameCopy", s.inspectNoGameCopy);
            s.consoleFromScreen = r.getBool("UI", "bConsoleFromScreen", s.consoleFromScreen);
            floatsInto(r.getString("UI", "sConsoleRegion", "0,0.58,1,0.42"), s.consoleRegion, 4);
            s.consoleNoWorld = r.getBool("UI", "bConsoleNoWorld", s.consoleNoWorld);
            s.consoleShade = std::clamp(static_cast<float>(r.getFloat("UI", "fConsoleShade", s.consoleShade)), 0.0f, 1.0f);
            s.consoleAnyShade = r.getBool("UI", "bConsoleAnyShade", s.consoleAnyShade);
            s.consoleSmallPanel = r.getBool("UI", "bConsoleSmallPanel", s.consoleSmallPanel);
            s.smallPanelMenus = r.getString("UI", "sSmallPanelMenus", s.smallPanelMenus);
            s.smallPanelFits = r.getBool("UI", "bSmallPanelFits", s.smallPanelFits);
            s.smallPanelFitMargin = std::clamp(r.getFloat("UI", "fSmallPanelFitMargin", s.smallPanelFitMargin), 0.0f, 0.2f);
            s.ownImageMenus = stringList(r.getString("UI", "sOwnImageMenus", "MessageBoxMenu"));
            s.ownImageHoldFrames = std::clamp(r.getInt("UI", "iOwnImageHoldFrames", s.ownImageHoldFrames), 0, 30);
            floatsInto(r.getString("Scope", "sNightVisionLook", "0,2.5,1.1,0.8,0.3,1,0.3"), s.scopeNightVisionLook, 7);
            s.freshLayers = r.getBool("UI", "bFreshLayers", s.freshLayers);
            s.menuTurns = r.getBool("UI", "bMenuTurns", s.menuTurns);
            s.throwEnabled = r.getBool("Throw", "bEnabled", s.throwEnabled);
            s.throwStrength = std::clamp(r.getFloat("Throw", "fStrength", s.throwStrength), 0.0f, 5.0f);
            s.throwMinSpeed = std::clamp(r.getFloat("Throw", "fMinSpeed", s.throwMinSpeed), 0.0f, 10.0f);
            s.throwFullSpeed = std::clamp(r.getFloat("Throw", "fFullSpeed", s.throwFullSpeed), 0.1f, 40.0f);
            s.throwMaxSpeed = std::clamp(r.getFloat("Throw", "fMaxSpeed", s.throwMaxSpeed), 1.0f, 200.0f);
            s.throwFromPlayer = r.getBool("Throw", "bFromPlayer", s.throwFromPlayer);
            s.throwPinReachCm = std::clamp(r.getFloat("Throw", "fPinReachCm", s.throwPinReachCm), 1.0f, 60.0f);
            s.throwPinPullCm = std::clamp(r.getFloat("Throw", "fPinPullCm", s.throwPinPullCm), 0.0f, 60.0f);
            s.throwPinModel = r.getString("Throw", "sPinModel", s.throwPinModel);
            floatsInto(r.getString("Throw", "sPinHold", "3,0,0,0,0,0"), s.throwPinHold, 6);
            s.throwPinSound = r.getString("Throw", "sPinSound", s.throwPinSound);
            s.throwPinScale = std::clamp(r.getFloat("Throw", "fPinScale", s.throwPinScale), 0.1f, 10.0f);
            s.throwLighterModel = r.getString("Throw", "sLighterModel", s.throwLighterModel);
            floatsInto(r.getString("Throw", "sLighterHold", "4,-4,-3,0,0,0"), s.throwLighterHold, 6);
            s.throwLighterScale = std::clamp(r.getFloat("Throw", "fLighterScale", s.throwLighterScale), 0.1f, 10.0f);
            s.throwLightReachCm = std::max(0.0f, r.getFloat("Throw", "fLightReachCm", s.throwLightReachCm));
            s.throwLightAlongFlame = r.getBool("Throw", "bLightAlongFlame", s.throwLightAlongFlame);
            s.throwLighterFlameUp = r.getBool("Throw", "bLighterFlameUp", s.throwLighterFlameUp);
            floatsInto(r.getString("Throw", "sLighterFlameAt", "0,1.5,7"), s.throwLighterFlameAt, 3);
            s.throwPinParts = r.getString("Throw", "sPinParts", s.throwPinParts);
            s.throwPinInFingers = r.getBool("Throw", "bPinInFingers", s.throwPinInFingers);
            s.throwCook = r.getBool("Throw", "bCook", s.throwCook);
            s.throwCookFrom = std::clamp(r.getFloat("Throw", "fCookFrom", s.throwCookFrom), 0.0f, 60.0f);
            s.throwMinCookSeconds = std::clamp(r.getFloat("Throw", "fMinCookSeconds", s.throwMinCookSeconds), 0.0f, 30.0f);
            s.throwMinesWithoutPin = r.getBool("Throw", "bMinesWithoutPin", s.throwMinesWithoutPin);
            s.throwThrownWithoutPin = r.getBool("Throw", "bThrownWeaponsWithoutPin", s.throwThrownWithoutPin);
            s.throwKnifeHoldFromBack = std::clamp(r.getFloat("Throw", "fKnifeHoldFromBack", s.throwKnifeHoldFromBack), 0.0f, 1.0f);
            s.throwKnifeHold = r.getString("Throw", "sKnifeHold", s.throwKnifeHold);
            s.throwArrowsAsThrown = r.getBool("Throw", "bArrowsFlyAsThrown", s.throwArrowsAsThrown);
            s.throwAsObjects = r.getBool("Throw", "bThrownAsObjects", s.throwAsObjects);
            s.throwObjectHitSpeed = std::clamp(r.getFloat("Throw", "fObjectHitMetresPerSecond", s.throwObjectHitSpeed), 0.0f, 40.0f);
            s.throwPastHandsSeconds = std::clamp(r.getFloat("Throw", "fPastHandsSeconds", s.throwPastHandsSeconds), 0.0f, 5.0f);
            s.throwModelFromProjectile = r.getBool("Throw", "bModelFromProjectile", s.throwModelFromProjectile);
            floatsInto(r.getString("Throw", "sBack", "-8,-30,25,40"), s.throwBack, 4);
            s.throwBackLevel = r.getBool("Throw", "bBackLevel", s.throwBackLevel);
            s.throwBeforeHolsters = r.getBool("Throw", "bBeforeHolsters", s.throwBeforeHolsters);
            floatsInto(r.getString("Throw", "sHold", "0,0,0,0,0,0"), s.throwHold, 6);
            s.throwHoldModels = r.getString("Throw", "sHoldModels", s.throwHoldModels);
            s.throwSavedHolds = r.getBool("Throw", "bSavedHolds", s.throwSavedHolds);
            s.throwSavedFingers = r.getBool("Throw", "bSavedFingers", s.throwSavedFingers);
            s.throwPinAt = r.getString("Throw", "sPinAt", s.throwPinAt);
            s.throwLitModels = r.getString("Throw", "sLitModels", s.throwLitModels);
            s.throwHideWeapon = r.getBool("Throw", "bHideWeapon", s.throwHideWeapon);
            s.throwFingersClose = r.getBool("Throw", "bFingersClose", s.throwFingersClose);
            s.throwFingersFitModel = r.getBool("Throw", "bFingersFitModel", s.throwFingersFitModel);
            s.throwSetVelocity = r.getBool("Throw", "bSetVelocity", s.throwSetVelocity);
            s.throwKeepSpeed = r.getBool("Throw", "bKeepSpeed", s.throwKeepSpeed);
            s.throwHaptics = r.getBool("Throw", "bHaptics", s.throwHaptics);
            s.throwInVats = r.getBool("Throw", "bInVats", s.throwInVats);
            s.throwHapticSeconds = std::clamp(r.getFloat("Throw", "fHapticSeconds", s.throwHapticSeconds), 0.0f, 1.0f);
            s.throwHapticStrength = std::clamp(r.getFloat("Throw", "fHapticStrength", s.throwHapticStrength), 0.0f, 1.0f);
            s.throwLog = r.getBool("Throw", "bLog", s.throwLog);
            s.holstersEnabled = r.getBool("Holsters", "bEnabled", s.holstersEnabled);
            s.holstersTwo = config::lower(std::string(config::trim(r.getString("Holsters", "sLayout", s.holstersTwo ? "Two" : "Body")))) != "body";
            s.holstersSideSlot = r.getString("Holsters", "sSideSlot", s.holstersSideSlot);
            s.holstersChestSlot = r.getString("Holsters", "sChestSlot", s.holstersChestSlot);
            s.holstersNeckBackCm = std::clamp(r.getFloat("Holsters", "fNeckBackCm", s.holstersNeckBackCm), 0.0f, 30.0f);
            s.holstersZones = r.getBool("Holsters", "bZones", s.holstersZones);
            s.holstersZoneSideCm = std::clamp(r.getFloat("Holsters", "fZoneSideCm", s.holstersZoneSideCm), -50.0f, 100.0f);
            s.holstersZoneTopCm = std::clamp(r.getFloat("Holsters", "fZoneTopCm", s.holstersZoneTopCm), -150.0f, 50.0f);
            s.holstersZoneChestAcrossCm = std::clamp(r.getFloat("Holsters", "fZoneChestAcrossCm", s.holstersZoneChestAcrossCm), -50.0f, 100.0f);
            s.holstersZoneChestBottomCm = std::clamp(r.getFloat("Holsters", "fZoneChestBottomCm", s.holstersZoneChestBottomCm), -200.0f, 50.0f);
            s.holstersZoneChestBackCm = std::clamp(r.getFloat("Holsters", "fZoneChestBackCm", s.holstersZoneChestBackCm), -100.0f, 100.0f);
            s.holstersZoneFrontCm = std::clamp(r.getFloat("Holsters", "fZoneFrontCm", s.holstersZoneFrontCm), -100.0f, 200.0f);
            s.holstersZoneDrawAtSlot = r.getBool("Holsters", "bZoneDrawAtSlot", s.holstersZoneDrawAtSlot);
            s.holstersDownDegrees = std::clamp(r.getFloat("Holsters", "fDownDegrees", s.holstersDownDegrees), -90.0f, 90.0f);
            s.holstersSquareCm = std::clamp(r.getFloat("Holsters", "fSquareCm", s.holstersSquareCm), 0.5f, 50.0f);
            s.holstersChestPistolsOnly = r.getBool("Holsters", "bChestPistolsOnly", s.holstersChestPistolsOnly);
            s.holstersLog = r.getBool("Holsters", "bLog", s.holstersLog);
            s.holstersButton = r.getString("Holsters", "sButton", s.holstersButton);
            s.holstersRadiusCm = std::clamp(r.getFloat("Holsters", "fRadiusCm", s.holstersRadiusCm), 1.0f, 100.0f);
            s.holstersMarginCm = std::clamp(r.getFloat("Holsters", "fMarginCm", s.holstersMarginCm), 0.0f, 50.0f);
            s.holstersHapticSeconds = std::clamp(r.getFloat("Holsters", "fHapticSeconds", s.holstersHapticSeconds), 0.0f, 1.0f);
            s.holstersHapticStrength = std::clamp(r.getFloat("Holsters", "fHapticStrength", s.holstersHapticStrength), 0.0f, 1.0f);
            s.holstersDrawOnEquip = r.getBool("Holsters", "bDrawOnEquip", s.holstersDrawOnEquip);
            s.holstersSideRetrySeconds = std::clamp(r.getFloat("Holsters", "fSideRetrySeconds", s.holstersSideRetrySeconds), 0.0f, 5.0f);
            s.holstersSheathe = r.getBool("Holsters", "bSheatheAfterHolster", s.holstersSheathe);
            s.holstersShow = r.getBool("Holsters", "bShow", s.holstersShow);
            s.holstersShowSlots = std::clamp(r.getInt("Holsters", "iShowSlots", s.holstersShowSlots), 0, 3);
            s.holstersShowNearCm = std::clamp(r.getFloat("Holsters", "fShowNearCm", s.holstersShowNearCm), 0.0f, 200.0f);
            s.holstersShowDepthTest = r.getBool("Holsters", "bShowDepthTest", s.holstersShowDepthTest);
            s.holstersCopyWithoutControllers = r.getBool("Holsters", "bCopyWithoutControllers", s.holstersCopyWithoutControllers);
            s.holstersCopyMostScale = std::clamp(r.getFloat("Holsters", "fCopyMostScale", s.holstersCopyMostScale), 0.0f, 100.0f);
            s.holstersSideShowWhenAway = r.getBool("Holsters", "bSideShowWhenAway", s.holstersSideShowWhenAway);
            s.holstersSideHideAtPress = r.getBool("Holsters", "bSideHideAtPress", s.holstersSideHideAtPress);
            {
                static const char* const kRgba[]{ "Red", "Green", "Blue", "Alpha" };
                for (int i = 0; i < 4; ++i) {
                    s.holstersShowColor[i] = std::clamp(r.getFloat("Holsters", std::string("fShow").append(kRgba[i]), s.holstersShowColor[i]), 0.0f, 1.0f);
                    s.holstersShowActColor[i] = std::clamp(r.getFloat("Holsters", std::string("fShowAct").append(kRgba[i]), s.holstersShowActColor[i]), 0.0f, 1.0f);
                }
            }
            {
                constexpr const char* kSlotKeys[5]{ "sRightHip", "sLeftHip", "sChest", "sRightShoulder", "sLeftShoulder" };
                for (int i = 0; i < 5; ++i) s.holstersSlots[i] = r.getString("Holsters", kSlotKeys[i], s.holstersSlots[i]);
            }
            floatsInto(r.getString("Debug", "sTestThrow", "0,0,0,0"), s.testThrow, 4);
            s.noMenuBlur = r.getBool("UI", "bNoMenuBlur", s.noMenuBlur);
            s.noTestCard = r.getBool("UI", "bNoTestCard", s.noTestCard);
            s.benchQuickExit = r.getBool("UI", "bBenchQuickExit", s.benchQuickExit);
            s.benchKeepPlace = r.getBool("UI", "bBenchKeepPlace", s.benchKeepPlace);
            s.benchQuickStand = r.getBool("UI", "bBenchQuickStand", s.benchQuickStand);
            s.hideCrosshair = r.getBool("UI", "bHideCrosshair", s.hideCrosshair);
            s.hideCrosshairElement = r.getBool("UI", "bHideCrosshairElement", s.hideCrosshairElement);
            s.hideHudElements = stringList(r.getString("UI", "sHideHudElements", "RightMeters_mc.FlashLightWidget_mc"));
            s.skipFeaturedItems = r.getBool("UI", "bSkipFeaturedItems", s.skipFeaturedItems);
            s.featuredKeep = r.getString("UI", "sFeaturedKeep", s.featuredKeep);
            s.weaponKeywords = r.getString("Game", "sWeaponKeywords", s.weaponKeywords);
            s.workshopNoObjectLimit = r.getBool("Workshop", "bNoObjectLimit", s.workshopNoObjectLimit);
            s.workshopLog = r.getBool("Workshop", "bLog", s.workshopLog);
            s.workshopGridSnap = r.getBool("Workshop", "bGridSnap", s.workshopGridSnap);
            s.workshopOutlines = r.getBool("Workshop", "bOutlines", s.workshopOutlines);
            s.workshopObjectSnap = r.getBool("Workshop", "bObjectSnap", s.workshopObjectSnap);
            s.workshopGroundSnap = r.getBool("Workshop", "bGroundSnap", s.workshopGroundSnap);
            s.workshopStickRotates = r.getBool("Workshop", "bStickRotates", s.workshopStickRotates);
            s.workshopStickBrowses = r.getBool("Workshop", "bStickBrowses", s.workshopStickBrowses);
            s.workshopStickRotatesReversed = r.getBool("Workshop", "bStickRotatesReversed", s.workshopStickRotatesReversed);
            {
                const auto pointer = config::lower(r.getString("Workshop", "sPointer", "head"));
                s.workshopPointer = pointer == "right" ? 1 : pointer == "left" ? 0 : -1;
                s.workshopPointerSwaps = r.getBool("Workshop", "bPointerSwaps", s.workshopPointerSwaps);
                if (s.workshopPointer < 0 && pointer != "head") REX::WARN("config: [Workshop] sPointer={} isn't right, left or head: head", pointer);
            }
            {
                const auto facing = config::lower(r.getString("Workshop", "sFacing", s.workshopFacingPointer ? "pointer" : "head"));
                if (facing != "pointer" && facing != "head") REX::WARN("config: [Workshop] sFacing={} isn't pointer or head: pointer", facing);
                s.workshopFacingPointer = facing != "head";
            }
            s.workshopSmoothSeconds = std::clamp(r.getFloat("Workshop", "fSmoothSeconds", s.workshopSmoothSeconds), 0.0f, 1.0f);
            s.workshopSmoothResetUnits = std::max(r.getFloat("Workshop", "fSmoothResetUnits", s.workshopSmoothResetUnits), 0.0f);
            s.workshopTriggerAccepts = r.getBool("Workshop", "bTriggerAccepts", s.workshopTriggerAccepts);
            s.workshopLaserTriggerClicks = r.getBool("Workshop", "bLaserTriggerClicks", s.workshopLaserTriggerClicks);
            s.workshopLeaveHoldKeepsButton = r.getBool("Workshop", "bLeaveHoldKeepsButton", s.workshopLeaveHoldKeepsButton);
            s.workshopHoldToEnterOverLoot = r.getBool("Workshop", "bHoldToEnterOverLoot", s.workshopHoldToEnterOverLoot);
            s.workshopRotateSpeed = std::clamp(r.getFloat("Workshop", "fRotateSpeed", s.workshopRotateSpeed), 0.0f, 3600.0f);
            s.workshopRotateFineSpeed = std::clamp(r.getFloat("Workshop", "fRotateFineSpeed", s.workshopRotateFineSpeed), 0.0f, 3600.0f);
            s.workshopRotateFine = r.getBool("Workshop", "bRotateFine", s.workshopRotateFine);
            s.workshopStickPushPull = r.getBool("Workshop", "bStickPushPull", s.workshopStickPushPull);
            s.workshopPushPullSpeed = std::clamp(r.getFloat("Workshop", "fPushPullSpeed", s.workshopPushPullSpeed), 0.0f, 10000.0f);
            s.workshopPushAlongGround = r.getBool("Workshop", "bPushAlongGround", s.workshopPushAlongGround);
            s.workshopStepsAsTasks = r.getBool("Workshop", "bStepsAsTasks", s.workshopStepsAsTasks);
            s.workshopGripMoveStick = r.getBool("Workshop", "bGripMoveStick", s.workshopGripMoveStick);
            s.workshopSnapRadiusScale = std::clamp(r.getFloat("Workshop", "fSnapRadiusScale", s.workshopSnapRadiusScale), 0.1f, 10.0f);
            s.workshopPickReach = std::clamp(r.getFloat("Workshop", "fPickReach", s.workshopPickReach), 0.0f, 5000.0f);
            s.workshopHaptics = r.getBool("Workshop", "bHaptics", s.workshopHaptics);
            s.workshopHapticSeconds = std::clamp(r.getFloat("Workshop", "fHapticSeconds", s.workshopHapticSeconds), 0.0f, 0.5f);
            s.workshopHapticStrength = std::clamp(r.getFloat("Workshop", "fHapticStrength", s.workshopHapticStrength), 0.0f, 1.0f);
            s.workshopOffGripRaises = r.getBool("Workshop", "bOffGripRaises", s.workshopOffGripRaises);
            s.workshopOffHandBack = r.getBool("Workshop", "bOffHandBack", s.workshopOffHandBack);
            s.workshopLeaveHoldSeconds = std::clamp(r.getFloat("Workshop", "fLeaveHoldSeconds", s.workshopLeaveHoldSeconds), 0.1f, 5.0f);
            s.workshopHoldToEnter = r.getBool("Workshop", "bHoldToEnter", s.workshopHoldToEnter);
            s.workshopEnterHoldSeconds = std::clamp(r.getFloat("Workshop", "fEnterHoldSeconds", s.workshopEnterHoldSeconds), 0.1f, 5.0f);
            s.workshopTwoModes = r.getBool("Workshop", "bTwoModes", s.workshopTwoModes);
            s.workshopPlaceOnPointing = r.getBool("Workshop", "bPlaceOnPointingTrigger", s.workshopPlaceOnPointing);
            s.workshopOffTriggerWires = r.getBool("Workshop", "bOffTriggerWires", s.workshopOffTriggerWires);
            {
                const auto name = r.getString("Workshop", "sSupplyLineControl", "lower");
                const auto control = workshop::SupplyControlOf(name);
                if (!control) REX::WARN("config: [Workshop] sSupplyLineControl={} isn't lower, click or none: lower", name);
                s.workshopSupplyLineControl = static_cast<int>(control.value_or(workshop::SupplyControl::Lower));
            }
            for (auto [key, out, fallback] : { std::tuple{ "sGeneralTapA", &s.workshopGeneralTapA, "scrap" }, std::tuple{ "sGeneralHoldA", &s.workshopGeneralHoldA, "store" } }) {
                const auto name = r.getString("Workshop", key, fallback);
                const auto action = workshop::PointedActionOf(name);
                if (!action) REX::WARN("config: [Workshop] {}={} isn't scrap, store or none: {}", key, name, fallback);
                *out = static_cast<int>(action.value_or(*workshop::PointedActionOf(fallback)));
            }
            s.workshopGeneralHoldSeconds = std::clamp(r.getFloat("Workshop", "fGeneralHoldSeconds", s.workshopGeneralHoldSeconds), 0.1f, 5.0f);
            s.workshopBuildTimescale = std::clamp(r.getFloat("Workshop", "fBuildTimescale", s.workshopBuildTimescale), 0.0f, 1000.0f);
            s.workshopMoveSpeed = std::clamp(r.getFloat("Workshop", "fMoveSpeed", s.workshopMoveSpeed), 0.0f, 10000.0f);
            s.workshopLogItemSeconds = std::max(r.getFloat("Workshop", "fLogItemSeconds", s.workshopLogItemSeconds), 0.0f);
            s.workshopPlaceInRed = r.getBool("Workshop", "bPlaceInRed", s.workshopPlaceInRed);
            s.workshopPlaceInRedReasons = r.getString("Workshop", "sPlaceInRedReasons", s.workshopPlaceInRedReasons);
            {
                std::vector<std::string> ignored;
                s.workshopPlaceInRedMask = workshop::ReasonsOf(s.workshopPlaceInRedReasons, &ignored);
                for (const auto& name : ignored)
                    REX::WARN("config: [Workshop] sPlaceInRedReasons: {} isn't a placement status place in red can let through; left out", name);
            }
            s.workshopNudge = r.getBool("Workshop", "bNudge", s.workshopNudge);
            s.workshopNudgeOffPlaces = r.getBool("Workshop", "bNudgeOffPlaces", s.workshopNudgeOffPlaces);
            s.workshopNudgeBLeaves = r.getBool("Workshop", "bNudgeBLeaves", s.workshopNudgeBLeaves);
            s.workshopNudgeOnClosesWheel = r.getBool("Workshop", "bNudgeOnClosesWheel", s.workshopNudgeOnClosesWheel);
            s.workshopNudgeSteps = r.getString("Workshop", "sNudgeSteps", s.workshopNudgeSteps);
            s.workshopNudgeTurnSteps = r.getString("Workshop", "sNudgeTurnSteps", s.workshopNudgeTurnSteps);
            s.workshopNudgeStep = std::clamp(r.getInt("Workshop", "iNudgeStep", s.workshopNudgeStep), 0, 63);
            s.workshopNudgeTurnStep = std::clamp(r.getInt("Workshop", "iNudgeTurnStep", s.workshopNudgeTurnStep), 0, 63);
            {
                const auto name = r.getString("Workshop", "sNudgeFrame", s.workshopNudgeFrame);
                const auto frame = workshop::NudgeFrameOf(name);
                if (!frame) REX::WARN("config: [Workshop] sNudgeFrame={} isn't World, Player or Object: World", name);
                s.workshopNudgeFrame = std::string(workshop::NudgeFrameName(frame.value_or(workshop::NudgeFrame::World)));
            }
            s.workshopNudgeStopsSnaps = r.getBool("Workshop", "bNudgeStopsSnaps", s.workshopNudgeStopsSnaps);
            s.workshopNudgeNew = r.getBool("Workshop", "bNudgeNew", s.workshopNudgeNew);
            s.workshopNudgeCarried = r.getBool("Workshop", "bNudgeCarried", s.workshopNudgeCarried);
            s.workshopNudgeWheel = r.getBool("Workshop", "bNudgeWheel", s.workshopNudgeWheel);
            s.workshopNudgeButtons = r.getString("Workshop", "sNudgeButtons", s.workshopNudgeButtons);
            s.workshopNudgeRingButtons = r.getString("Workshop", "sNudgeRingButtons", s.workshopNudgeRingButtons);
            {
                std::vector<std::string> ignored;
                workshop::NudgeButtons(s.workshopNudgeButtons, &ignored);
                for (const auto& name : ignored) REX::WARN("config: [Workshop] sNudgeButtons: {} isn't a nudge or place; left out", name);
            }
            s.workshopNudgeAxisMetres = std::clamp(r.getFloat("Workshop", "fNudgeAxisMetres", s.workshopNudgeAxisMetres), 0.0f, 5.0f);
            s.workshopNudgeAxisWidthDegrees = std::clamp(r.getFloat("Workshop", "fNudgeAxisWidthDegrees", s.workshopNudgeAxisWidthDegrees), 0.05f, 3.0f);
            s.workshopPointerBeam = r.getBool("Workshop", "bPointerBeam", s.workshopPointerBeam);
            s.workshopPointerBeamOffInQuick = r.getBool("Workshop", "bPointerBeamOffInQuick", s.workshopPointerBeamOffInQuick);
            s.workshopNudgeBox = r.getBool("Workshop", "bNudgeBox", s.workshopNudgeBox);
            floatsInto(r.getString("Workshop", "sNudgeBoxMount", "0,0.14,0,-60,0,0"), s.workshopNudgeBoxMount, 6);
            s.workshopNudgeBoxWidth = std::clamp(r.getFloat("Workshop", "fNudgeBoxWidth", s.workshopNudgeBoxWidth), 0.02f, 0.5f);
            s.workshopNudgeBoxHeight = std::clamp(r.getFloat("Workshop", "fNudgeBoxHeight", s.workshopNudgeBoxHeight), 0.01f, 0.3f);
            s.workshopPointerBeamAtHand = r.getBool("Workshop", "bPointerBeamAtHand", s.workshopPointerBeamAtHand);
            s.workshopPointerBeamDepth = r.getBool("Workshop", "bPointerBeamDepth", s.workshopPointerBeamDepth);
            s.workshopPointerBeamUnits = std::clamp(r.getFloat("Workshop", "fPointerBeamUnits", s.workshopPointerBeamUnits), 10.0f, 20000.0f);
            s.workshopPointerBeamWidth = std::clamp(r.getFloat("Workshop", "fPointerBeamWidth", s.workshopPointerBeamWidth), 0.0005f, 0.05f);
            s.workshopPointerBeamDotDegrees = std::clamp(r.getFloat("Workshop", "fPointerBeamDotDegrees", s.workshopPointerBeamDotDegrees), 0.0f, 5.0f);
            floatsInto(r.getString("Workshop", "sPointerBeamColour", "1,0.75,0.2,0.85"), s.workshopPointerBeamColour, 4);
            s.workshopPalette = r.getBool("Workshop", "bPalette", s.workshopPalette);
            s.workshopPaletteButtons = r.getString("Workshop", "sPaletteButtons", s.workshopPaletteButtons);
            {
                std::vector<std::string> ignored;
                workshop::PaletteButtons(s.workshopPaletteButtons, &ignored);
                for (const auto& name : ignored) REX::WARN("config: [Workshop] sPaletteButtons: {} isn't a [Workshop] switch, or is past the eighth; left out", name);
            }
            floatsInto(r.getString("Workshop", "sPaletteMount", "0.1,-0.01,0.03,-43,32,0"), s.workshopPaletteMount, 6);
            s.workshopPaletteWidth = std::clamp(r.getFloat("Workshop", "fPaletteWidth", s.workshopPaletteWidth), 0.02f, 0.5f);
            s.perfMeter = r.getBool("PerfMeter", "bEnabled", s.perfMeter);
            floatsInto(r.getString("PerfMeter", "sMount", "0.1,-0.01,0.03,-43,32,0"), s.perfMeterMount, 6);
            s.perfMeterWidth = std::clamp(r.getFloat("PerfMeter", "fWidth", s.perfMeterWidth), 0.03f, 0.5f);
            s.perfMeterUpdateSeconds = std::clamp(r.getFloat("PerfMeter", "fUpdateSeconds", s.perfMeterUpdateSeconds), 0.05f, 5.0f);
            s.perfMeterMenusApart = r.getBool("PerfMeter", "bMenusApart", s.perfMeterMenusApart);
            s.perfMeterMenuSeconds = std::clamp(r.getFloat("PerfMeter", "fMenuSeconds", s.perfMeterMenuSeconds), 0.0f, 10.0f);
            s.perfMeterLog = r.getBool("PerfMeter", "bLog", s.perfMeterLog);
            s.workshopPaletteRowMetres = std::clamp(r.getFloat("Workshop", "fPaletteRowMetres", s.workshopPaletteRowMetres), 0.01f, 0.2f);
            {
                const auto tip = r.getString("Workshop", "sPaletteTip", "finger");
                s.workshopPaletteTipFinger = config::lower(config::trim(tip)) == "finger";
                if (!s.workshopPaletteTipFinger) floatsInto(tip, s.workshopPaletteTip, 3);
            }
            s.workshopPaletteRelease = std::clamp(r.getFloat("Workshop", "fPaletteReleaseMetres", s.workshopPaletteRelease), 0.0f, 0.1f);
            s.workshopPaletteTipDot = std::clamp(r.getFloat("Workshop", "fPaletteTipDotMetres", s.workshopPaletteTipDot), 0.0f, 0.05f);
            s.workshopPaletteHapticSeconds = std::clamp(r.getFloat("Workshop", "fPaletteHapticSeconds", s.workshopPaletteHapticSeconds), 0.0f, 0.5f);
            s.workshopPaletteHapticStrength = std::clamp(r.getFloat("Workshop", "fPaletteHapticStrength", s.workshopPaletteHapticStrength), 0.0f, 1.0f);
            s.gunPalette = r.getBool("GunPalette", "bEnabled", s.gunPalette);
            s.gunPaletteButtons = r.getString("GunPalette", "sButtons", s.gunPaletteButtons);
            floatsInto(r.getString("GunPalette", "sMount", "-0.08,0.03,-0.02,-30,-20,0"), s.gunPaletteMount, 6);
            s.gunPaletteWidth = std::clamp(r.getFloat("GunPalette", "fWidth", s.gunPaletteWidth), 0.02f, 0.5f);
            s.gunPaletteRowMetres = std::clamp(r.getFloat("GunPalette", "fRowMetres", s.gunPaletteRowMetres), 0.01f, 0.2f);
            s.gunPaletteHideOnTwoHands = r.getBool("GunPalette", "bHideOnTwoHands", s.gunPaletteHideOnTwoHands);
            s.gunPalettePokeMostSpeed = std::clamp(r.getFloat("GunPalette", "fPokeMostMetresPerSecond", s.gunPalettePokeMostSpeed), 0.0f, 20.0f);
            s.gunPaletteLog = r.getBool("GunPalette", "bLog", s.gunPaletteLog);
            s.gunPaletteStickMenu = r.getBool("GunPalette", "bStickMenu", s.gunPaletteStickMenu);
            s.gunPaletteStickHoldSeconds = std::clamp(r.getFloat("GunPalette", "fStickMenuHoldSeconds", s.gunPaletteStickHoldSeconds), 0.05f, 3.0f);
            s.gunPaletteStickLeavesThrow = r.getBool("GunPalette", "bStickMenuLeavesThrow", s.gunPaletteStickLeavesThrow);
            s.gunPaletteStickMetres = std::clamp(r.getFloat("GunPalette", "fStickMenuMetres", s.gunPaletteStickMetres), 0.03f, 0.5f);
            floatsInto(r.getString("GunPalette", "sStickMenuMount", "-0.12,0.03,-0.02,-30,-20,0"), s.gunPaletteStickMount, 6);
            s.gunPaletteStickOffHand = config::lower(r.getString("GunPalette", "sStickMenuHand", s.gunPaletteStickOffHand ? "Off" : "Gun")) == "off";
            s.gunPaletteLaser = r.getBool("GunPalette", "bLaserSwitch", s.gunPaletteLaser);
            s.gunPaletteLaserSight = r.getBool("GunPalette", "bLaserSwitchSight", s.gunPaletteLaserSight);
            s.gunPaletteModLaserHidesOwn = r.getBool("GunPalette", "bModLaserHidesOwn", s.gunPaletteModLaserHidesOwn);
            s.gunPaletteBeamNodes = r.getString("GunPalette", "sLaserBeamNodes", s.gunPaletteBeamNodes);
            s.gunPaletteModLaserAlongGun = r.getBool("GunPalette", "bModLaserAlongGun", s.gunPaletteModLaserAlongGun);
            s.noBackdropMenus = r.getString("UI", "sNoBackdropMenus", s.noBackdropMenus);
            s.closeMenus = r.getString("UI", "sCloseMenus", s.closeMenus);
            s.panelOnlyForInput = r.getBool("UI", "bPanelOnlyForInput", s.panelOnlyForInput);
            s.inputMenus = r.getString("UI", "sInputMenus", s.inputMenus);
            s.hiddenHints = r.getString("Prompts", "sHiddenHints", s.hiddenHints);
            s.wholePictureMenus = r.getString("UI", "sWholePictureMenus", s.wholePictureMenus);
            s.gameSettings = r.getString("Game", "sGameSettings", s.gameSettings);
            s.noScreenBlood = r.getBool("Game", "bNoScreenBlood", s.noScreenBlood);
            s.alwaysActive = r.getBool("Game", "bAlwaysActive", s.alwaysActive);
            s.quickExit = r.getBool("Game", "bQuickExit", s.quickExit);
            s.fixQuitMusicCrash = r.getBool("Game", "bFixQuitMusicCrash", s.fixQuitMusicCrash);
            s.fixQuitVatsCrash = r.getBool("Game", "bFixQuitVatsCrash", s.fixQuitVatsCrash);
            s.fixEarlyPluginLookup = r.getBool("Game", "bFixEarlyPluginLookup", s.fixEarlyPluginLookup);
            s.fixQuitHang = r.getBool("Game", "bFixQuitHang", s.fixQuitHang);
            s.fixDrawListHang = r.getBool("Game", "bFixDrawListHang", s.fixDrawListHang);
            s.fastOccluderFill = r.getBool("Game", "bFastOccluderFill", s.fastOccluderFill);
            s.visQueryJobs = std::clamp(r.getInt("Game", "iVisQueryJobs", s.visQueryJobs), 0, 16);
            s.submitThread = std::clamp(r.getInt("Game", "iSubmitThread", s.submitThread), 0, 3);
            s.guardFirstPersonCull = r.getBool("Game", "bGuardFirstPersonCull", s.guardFirstPersonCull);
            s.occluderFillCheck = r.getBool("Debug", "bOccluderFillCheck", s.occluderFillCheck);
            s.fastEffectClears = r.getBool("Game", "bFastEffectClears", s.fastEffectClears);
            s.dxvkCachedResources = config::lower(r.getString("Game", "sDxvkCachedResources", s.dxvkCachedResources));
            s.autoAimScreenPercent = r.getFloat("Game", "fAutoAimScreenPercent", s.autoAimScreenPercent);
            s.positionalTracking = r.getBool("Camera", "bPositionalTracking", s.positionalTracking);
            s.furnitureKeepPlace = r.getBool("Camera", "bKeepPlaceInFurniture", s.furnitureKeepPlace);
            s.hideInFurniture = r.getString("Camera", "sHideInFurniture", s.hideInFurniture);
            s.seatMovesView = r.getBool("Camera", "bSeatMovesView", s.seatMovesView);
            s.seatKeywords = r.getString("Camera", "sSeatKeywords", s.seatKeywords);
            s.seatTurnsView = r.getBool("Camera", "bSeatTurnsView", s.seatTurnsView);
            s.fadeIntoSitting = r.getBool("Camera", "bFadeIntoSitting", s.fadeIntoSitting);
            s.sitFadeSeconds = std::clamp(r.getFloat("Camera", "fSitFadeSeconds", s.sitFadeSeconds), 0.05f, 2.0f);
            s.sitFadeMostSeconds = std::clamp(r.getFloat("Camera", "fSitFadeMostSeconds", s.sitFadeMostSeconds), 1.0f, 60.0f);
            s.sitTransitionSpeed = std::clamp(r.getFloat("Camera", "fSitTransitionSpeed", s.sitTransitionSpeed), 1.0f, 8.0f);
            s.sitSpeedAnimationOnly = r.getBool("Camera", "bSitSpeedAnimationOnly", s.sitSpeedAnimationOnly);
            s.seatGlideUnitsPerSecond = std::max(1.0f, r.getFloat("Camera", "fSeatGlideUnitsPerSecond", s.seatGlideUnitsPerSecond));
            s.headingFollowsHead = r.getBool("Camera", "bHeadingFollowsHead", s.headingFollowsHead);
            s.unwrittenRootKeepsHeading = r.getBool("Camera", "bUnwrittenRootKeepsHeading", s.unwrittenRootKeepsHeading);
            s.headingFromPlayer = r.getBool("Camera", "bHeadingFromPlayer", s.headingFromPlayer);
            s.headingFromPlayerMax = std::clamp(r.getFloat("Camera", "fHeadingFromPlayerMaxDegrees", s.headingFromPlayerMax), 0.0f, 180.0f);
            s.firstPersonStates = r.getString("Camera", "sFirstPersonStates", s.firstPersonStates);
            s.followStates = r.getString("Camera", "sFollowStates", s.followStates);
            s.powerArmorFadeSeconds = std::clamp(r.getFloat("Camera", "fPowerArmorFadeSeconds", s.powerArmorFadeSeconds), 0.0f, 2.0f);
            s.deathGreySeconds = std::clamp(r.getFloat("Camera", "fDeathGreySeconds", s.deathGreySeconds), 0.0f, 10.0f);
            s.deathGreyAmount = std::clamp(r.getFloat("Camera", "fDeathGreyAmount", s.deathGreyAmount), 0.0f, 1.0f);
            s.deathGreyBrightness = std::clamp(r.getFloat("Camera", "fDeathGreyBrightness", s.deathGreyBrightness), 0.0f, 1.0f);
            s.powerArmorFadeHold = std::clamp(r.getFloat("Camera", "fPowerArmorFadeHoldSeconds", s.powerArmorFadeHold), 0.0f, 2.0f);
            s.powerArmorTransitionSpeed = std::clamp(r.getFloat("Camera", "fPowerArmorTransitionSpeed", s.powerArmorTransitionSpeed), 1.0f, 20.0f);
            s.recentreOnLoad = r.getBool("Camera", "bRecentreOnLoad", s.recentreOnLoad);
            s.recentreWhenWorn = r.getBool("Camera", "bRecentreWhenWorn", s.recentreWhenWorn);
            s.noCameraShake = r.getBool("Camera", "bNoCameraShake", s.noCameraShake);
            s.logCameraShake = r.getBool("Camera", "bLogShake", s.logCameraShake);
            s.blockAim = r.getBool("Input", "bBlockAim", s.blockAim);
            s.recentreHoldSeconds = r.getFloat("Input", "fRecentreHoldSeconds", s.recentreHoldSeconds);
            s.stickClickWaitSeconds = r.getFloat("Input", "fStickClickWaitSeconds", s.stickClickWaitSeconds);
            s.padRegions = r.getString("Input", "sPadRegions", s.padRegions);
            s.padCentre = std::clamp(r.getFloat("Input", "fPadCentre", s.padCentre), 0.0f, 1.0f);
            s.turnPad = r.getString("Input", "sTurnPad", s.turnPad);
            s.movePad = r.getString("Input", "sMovePad", s.movePad);
            s.turnPadPressOnly = r.getBool("Input", "bTurnPadPressOnly", s.turnPadPressOnly);
            s.movePadPressOnly = r.getBool("Input", "bMovePadPressOnly", s.movePadPressOnly);
            s.moveRelativeTo = r.getString("Input", "sMoveRelativeTo", s.moveRelativeTo);
            s.hudScale = r.getFloat("UI", "fHudScale", s.hudScale);
            s.hudOffsetX = r.getFloat("UI", "fHudOffsetX", s.hudOffsetX);
            s.hudOffsetY = r.getFloat("UI", "fHudOffsetY", s.hudOffsetY);
            s.hudDepth = r.getFloat("UI", "fHudDepth", s.hudDepth);
            s.markersOnOverlay = r.getBool("UI", "bMarkersOnOverlay", s.markersOnOverlay);
            s.questMarkersEnabled = r.getBool("QuestMarkers", "bEnabled", s.questMarkersEnabled);
            s.questMarkersHideGame = r.getBool("QuestMarkers", "bHideHudMarkers", s.questMarkersHideGame);
            s.questMarkerTypes = r.getString("QuestMarkers", "sTypes", s.questMarkerTypes);
            s.questMarkerDegrees = std::clamp(r.getFloat("QuestMarkers", "fDegrees", s.questMarkerDegrees), 0.2f, 20.0f);
            s.questMarkerMaxMetres = std::clamp(r.getFloat("QuestMarkers", "fMaxMetres", s.questMarkerMaxMetres), 1.0f, 500.0f);
            s.questMarkerRaise = std::clamp(r.getFloat("QuestMarkers", "fRaiseUnits", s.questMarkerRaise), -500.0f, 500.0f);
            s.questMarkerAlpha = std::clamp(r.getFloat("QuestMarkers", "fAlpha", s.questMarkerAlpha), 0.0f, 1.0f);
            s.questMarkerPlayer = r.getBool("QuestMarkers", "bPlayerMarker", s.questMarkerPlayer);
            s.questMarkerPlayerStroke = std::clamp(r.getFloat("QuestMarkers", "fPlayerMarkerStroke", s.questMarkerPlayerStroke), 0.02f, 0.5f);
            s.questMarkerPlayerLabel = r.getBool("QuestMarkers", "bPlayerMarkerLabel", s.questMarkerPlayerLabel);
            s.questMarkerPlayerName = r.getString("QuestMarkers", "sPlayerMarkerName", s.questMarkerPlayerName);
            s.questMarkerPlayerDistance = r.getBool("QuestMarkers", "bPlayerMarkerDistance", s.questMarkerPlayerDistance);
            s.questMarkerUserShapes = r.getBool("QuestMarkers", "bUserShapes", s.questMarkerUserShapes);
            s.questMarkerPlayerPlace = r.getBool("QuestMarkers", "bPlayerMarkerPlace", s.questMarkerPlayerPlace);
            s.questMarkerPlayerPlaceMetres = std::clamp(r.getFloat("QuestMarkers", "fPlayerMarkerPlaceMetres", s.questMarkerPlayerPlaceMetres), 0.0f, 5000.0f);
            s.questMarkerLabelDegrees = std::clamp(r.getFloat("QuestMarkers", "fLabelDegrees", s.questMarkerLabelDegrees), 0.2f, 5.0f);
            s.questMarkerPlayerPlaceOnly = r.getBool("QuestMarkers", "bPlayerMarkerPlaceOnly", s.questMarkerPlayerPlaceOnly);
            s.questMarkerQuestLabels = r.getBool("QuestMarkers", "bQuestLabels", s.questMarkerQuestLabels);
            s.questMarkerQuestLabelDegrees = std::clamp(r.getFloat("QuestMarkers", "fQuestLabelDegrees", s.questMarkerQuestLabelDegrees), 0.5f, 90.0f);
            s.questMarkerQuestLabelTypes = r.getString("QuestMarkers", "sQuestLabelTypes", s.questMarkerQuestLabelTypes);
            s.questMarkerQuestLabelDistance = r.getBool("QuestMarkers", "bQuestLabelDistance", s.questMarkerQuestLabelDistance);
            s.questMarkerEnemyDiamond = r.getBool("QuestMarkers", "bEnemyDiamond", s.questMarkerEnemyDiamond);
            {
                const std::string colour{ config::trim(r.getString("QuestMarkers", "sEnemyColour", "")) };
                float c[3]{ -1, -1, -1 };
                floatsInto(colour, c, 3);
                s.questMarkerEnemyColourSet = c[0] >= 0 && c[1] >= 0 && c[2] >= 0;
                for (int i = 0; i < 3; ++i) s.questMarkerEnemyColour[i] = s.questMarkerEnemyColourSet ? std::clamp(c[i], 0.0f, 1.0f) : 0.0f;
            }
            s.flatOnPanel = r.getBool("UI", "bFlatOnPanel", s.flatOnPanel);
            s.panelWidth = r.getFloat("UI", "fPanelWidth", s.panelWidth);
            s.videoPanelWidth = std::max(0.0f, r.getFloat("UI", "fVideoPanelWidth", s.videoPanelWidth));
            s.panelDepth = r.getFloat("UI", "fPanelDepth", s.panelDepth);
            s.panelLift = r.getFloat("UI", "fPanelLift", s.panelLift);
            s.panelCurve = std::max(0.0f, r.getFloat("UI", "fPanelCurve", s.panelCurve));
            s.panelAnchor = r.getString("UI", "sPanelAnchor", s.panelAnchor);
            s.dialogueChoicesStay = r.getBool("UI", "bDialogueChoicesStay", s.dialogueChoicesStay);
            s.menuOnly = r.getBool("UI", "bMenuOnly", s.menuOnly);
            s.menuLayer = r.getInt("UI", "iMenuLayer", s.menuLayer);
            s.uiWidth = r.getInt("UI", "iUiWidth", s.uiWidth);
            s.uiMips = r.getBool("UI", "bUiMips", s.uiMips);
            s.uiMipBias = r.getFloat("UI", "fUiMipBias", s.uiMipBias);
            s.pipboyMode = config::lower(r.getString("Pipboy", "sMode", s.pipboyMode));   // as the menu's list compares it
            s.pipboyLayout = r.getString("Pipboy", "sProjectedLayout", s.pipboyLayout);
            s.pipboyTop = r.getFloat("Pipboy", "fProjectedTop", s.pipboyTop);
            s.pipboyHeight = r.getFloat("Pipboy", "fProjectedHeight", s.pipboyHeight);
            s.pipboyPassive = r.getString("Pipboy", "sPassiveMenus", s.pipboyPassive);
            s.pipboyHideFlyingTape = r.getBool("Pipboy", "bHideFlyingTape", s.pipboyHideFlyingTape);
            s.pipboyTapeShowCm = std::clamp(r.getFloat("Pipboy", "fTapeShowCm", s.pipboyTapeShowCm), 0.0f, 100.0f);
            s.pipboyTapeInHand = r.getBool("Pipboy", "bTapeInHand", s.pipboyTapeInHand);
            s.pipboyTapeReachCm = std::clamp(r.getFloat("Pipboy", "fTapeReachCm", s.pipboyTapeReachCm), 1.0f, 100.0f);
            s.pipboyTapeInsertCm = std::clamp(r.getFloat("Pipboy", "fTapeInsertCm", s.pipboyTapeInsertCm), 1.0f, 100.0f);
            s.pipboyTapePull = r.getBool("Pipboy", "bTapePull", s.pipboyTapePull);
            s.pipboyTapeDeckOpens = r.getBool("Pipboy", "bTapeDeckOpens", s.pipboyTapeDeckOpens);
            s.pipboyTapeDeckOpenCm = std::clamp(r.getFloat("Pipboy", "fTapeDeckOpenCm", s.pipboyTapeDeckOpenCm), 0.0f, 100.0f);
            s.pipboyTapeDeckSeconds = std::clamp(r.getFloat("Pipboy", "fTapeDeckSeconds", s.pipboyTapeDeckSeconds), 0.0f, 2.0f);
            s.pipboyTapeSlideSeconds = std::clamp(r.getFloat("Pipboy", "fTapeSlideSeconds", s.pipboyTapeSlideSeconds), 0.0f, 2.0f);
            s.pipboyTapeSnaps = r.getBool("Pipboy", "bTapeSnaps", s.pipboyTapeSnaps);
            s.pipboyTapeDeckWhereSeen = r.getBool("Pipboy", "bTapeDeckWhereSeen", s.pipboyTapeDeckWhereSeen);
            s.pipboyTapeSnapSeconds = std::clamp(r.getFloat("Pipboy", "fTapeSnapSeconds", s.pipboyTapeSnapSeconds), 0.0f, 1.0f);
            s.pipboyTapeDeckHoldSeconds = std::clamp(r.getFloat("Pipboy", "fTapeDeckHoldSeconds", s.pipboyTapeDeckHoldSeconds), 0.0f, 10.0f);
            s.pipboyTapeDeckHeldOpen = r.getBool("Pipboy", "bTapeDeckHeldOpen", s.pipboyTapeDeckHeldOpen);
            s.pipboyTapeDeckScale = std::clamp(r.getFloat("Pipboy", "fTapeDeckScale", s.pipboyTapeDeckScale), 0.1f, 10.0f);
            s.pipboyTapeDeckHideLow = r.getBool("Pipboy", "bTapeDeckHideLowPipboy", s.pipboyTapeDeckHideLow);
            s.pipboyTapeDeckLowEachBody = r.getBool("Pipboy", "bTapeDeckLowPipboyEachBody", s.pipboyTapeDeckLowEachBody);
            s.pipboyTapeLog = r.getBool("Pipboy", "bTapeLog", s.pipboyTapeLog);
            s.pipboyTapePlays = r.getBool("Pipboy", "bTapePlays", s.pipboyTapePlays);
            s.pipboyTapeLit = r.getBool("Pipboy", "bTapeLit", s.pipboyTapeLit);
            s.pipboyTapeHoldsPipboy = r.getBool("Pipboy", "bTapeHoldsPipboy", s.pipboyTapeHoldsPipboy);
            s.pipboyTapeHoldSeconds = r.getFloat("Pipboy", "fTapeHoldSeconds", s.pipboyTapeHoldSeconds);
            s.pipboyTarget = r.getInt("Pipboy", "iScreenTarget", s.pipboyTarget);
            s.pipboyHand = r.getInt("Pipboy", "iHand", s.pipboyHand);
            s.pipboyScreenScale = std::clamp(r.getFloat("Pipboy", "fScreenScale", s.pipboyScreenScale), 0.5f, 4.0f);
            s.pipboyScreenEffects = r.getBool("Pipboy", "bScreenEffects", s.pipboyScreenEffects);
            s.pipboyLightFollowsHead = r.getBool("Pipboy", "bLightFollowsHead", s.pipboyLightFollowsHead);
            s.pipboyTintScreen = r.getBool("Pipboy", "bTintScreen", s.pipboyTintScreen);
            s.pipboyFullBackdrop = r.getBool("Pipboy", "bFullBackdrop", s.pipboyFullBackdrop);
            s.pipboyFrame = r.getBool("Pipboy", "bFrame", s.pipboyFrame);
            s.pipboyFrameBulge = std::clamp(r.getFloat("Pipboy", "fFrameBulge", s.pipboyFrameBulge), 0.0f, 0.3f);
            s.pipboyFrameCorner = std::clamp(r.getFloat("Pipboy", "fFrameCorner", s.pipboyFrameCorner), 0.0f, 0.5f);
            s.pipboyFrameBorder = std::clamp(r.getFloat("Pipboy", "fFrameBorder", s.pipboyFrameBorder), 0.0f, 0.1f);
            s.pipboyScreenBackdrop = std::clamp(r.getFloat("Pipboy", "fScreenBackdrop", s.pipboyScreenBackdrop), 0.0f, 1.0f);
            {   // [Pipboy] sPowerArmorCrop: four fractions, u0 v0 u1 v1, each pair in order; anything else, the whole texture
                float c[4]{ 0, 0, 1, 1 };
                const std::string text = r.getString("Pipboy", "sPowerArmorCrop", "");
                const bool read = !text.empty() && std::sscanf(text.c_str(), " %f , %f , %f , %f", &c[0], &c[1], &c[2], &c[3]) == 4;
                const bool sane = read && c[0] >= 0 && c[1] >= 0 && c[2] <= 1 && c[3] <= 1 && c[2] - c[0] > 0.05f && c[3] - c[1] > 0.05f;
                if (!text.empty() && !sane) REX::WARN("config: [Pipboy] sPowerArmorCrop '{}' isn't four fractions u0,v0,u1,v1: the whole screen", text);
                if (!sane) { c[0] = 0; c[1] = 0; c[2] = 1; c[3] = 1; }
                std::copy_n(c, 4, s.pipboyArmorCrop);
            }
            s.pipboyWidth = r.getFloat("Pipboy", "fWristWidth", s.pipboyWidth);
            s.pipboyOffset[0] = r.getFloat("Pipboy", "fWristX", s.pipboyOffset[0]);
            s.pipboyOffset[1] = r.getFloat("Pipboy", "fWristY", s.pipboyOffset[1]);
            s.pipboyOffset[2] = r.getFloat("Pipboy", "fWristZ", s.pipboyOffset[2]);
            s.pipboyTurn[0] = r.getFloat("Pipboy", "fWristPitch", s.pipboyTurn[0]);
            s.pipboyTurn[1] = r.getFloat("Pipboy", "fWristYaw", s.pipboyTurn[1]);
            s.pipboyTurn[2] = r.getFloat("Pipboy", "fWristRoll", s.pipboyTurn[2]);
            s.pipboyWristGrow = std::max(0.1f, r.getFloat("Pipboy", "fWristGrow", s.pipboyWristGrow));
            s.pipboyWristGrowNear = r.getFloat("Pipboy", "fWristGrowNearDegrees", s.pipboyWristGrowNear);
            s.pipboyWristGrowFar = std::max(s.pipboyWristGrowNear + 0.1f, r.getFloat("Pipboy", "fWristGrowFarDegrees", s.pipboyWristGrowFar));
            s.pipboyWristGrowToEye = std::clamp(r.getFloat("Pipboy", "fWristGrowToEye", s.pipboyWristGrowToEye), 0.0f, 0.9f);
            s.pipboyWristGrowSeconds = std::max(0.0f, r.getFloat("Pipboy", "fWristGrowSeconds", s.pipboyWristGrowSeconds));
            s.laserEnabled = r.getBool("Laser", "bEnabled", s.laserEnabled);
            s.laserHand = r.getInt("Laser", "iHand", s.laserHand);
            s.laserMouseMode = r.getBool("Laser", "bMouseMode", s.laserMouseMode);
            s.laserPitch = r.getFloat("Laser", "fPitchDegrees", s.laserPitch);
            s.laserSmoothing = r.getFloat("Laser", "fSmoothing", s.laserSmoothing);
            s.laserSnapPixels = r.getFloat("Laser", "fSnapPixels", s.laserSnapPixels);
            s.laserClickSlop = r.getFloat("Laser", "fClickSlopPixels", s.laserClickSlop);
            s.laserPadMenus = r.getBool("Laser", "bPadAndLaser", s.laserPadMenus);
            s.laserHoverSlop = r.getFloat("Laser", "fHoverSlopPixels", s.laserHoverSlop);
            s.laserHoverSettle = r.getFloat("Laser", "fHoverSettleSeconds", s.laserHoverSettle);
            s.laserFocusToList = r.getBool("Laser", "bFocusToList", s.laserFocusToList);
            s.laserMouseMenus = r.getString("Laser", "sMouseMenus", s.laserMouseMenus);
            s.laserHintClickMenus = r.getString("Laser", "sHintClickMenus", s.laserHintClickMenus);
            s.laserStickSteps = r.getBool("Laser", "bHandStickSteps", s.laserStickSteps);
            s.laserPerkChartStickSpeed = std::max(0.0f, r.getFloat("Laser", "fPerkChartStickSpeed", s.laserPerkChartStickSpeed));
            s.laserStickPlayMenus = r.getString("Laser", "sStickPlayMenus", s.laserStickPlayMenus);
            s.laserConsolePick = r.getBool("Laser", "bConsolePick", s.laserConsolePick);
            s.laserPipboyHeld = r.getBool("Laser", "bPipboyHeld", s.laserPipboyHeld);
            s.laserPipboyHideCursor = r.getBool("Laser", "bPipboyHideCursor", s.laserPipboyHideCursor);
            s.laserPipboyArmorLaserOnly = r.getBool("Laser", "bPipboyArmorLaserOnly", s.laserPipboyArmorLaserOnly);
            s.laserConsolePickUnits = std::clamp(r.getFloat("Laser", "fConsolePickUnits", s.laserConsolePickUnits), 0.0f, 100000.0f);
            s.laserLog = r.getBool("Laser", "bLog", s.laserLog);
            s.laserBeamWidth = r.getFloat("Laser", "fBeamWidth", s.laserBeamWidth);
            s.laserDotSize = r.getFloat("Laser", "fDotSize", s.laserDotSize);
            s.laserMissLength = r.getFloat("Laser", "fMissLength", s.laserMissLength);
            s.laserTapMs = r.getInt("Laser", "iStickTapMs", s.laserTapMs);
            s.laserHideWeaponMenus = r.getBool("Laser", "bHideWeaponInMenus", s.laserHideWeaponMenus);
            s.laserHideWeaponQuick = r.getBool("Laser", "bHideWeaponInQuick", s.laserHideWeaponQuick);
            s.laserHideWeaponSettings = r.getBool("Laser", "bHideWeaponInSettings", s.laserHideWeaponSettings);
            s.laserKeys[0] = r.getString("Laser", "sRightA", s.laserKeys[0]);
            s.laserKeys[1] = r.getString("Laser", "sRightB", s.laserKeys[1]);
            s.laserKeys[2] = r.getString("Laser", "sLeftA", s.laserKeys[2]);
            s.laserKeys[3] = r.getString("Laser", "sLeftB", s.laserKeys[3]);
            s.laserKeys[4] = r.getString("Laser", "sRightMenu", s.laserKeys[4]);
            s.laserKeys[5] = r.getString("Laser", "sLeftMenu", s.laserKeys[5]);
            s.laserGripReplaces = r.getBool("Laser", "bLeftGripReplacesPanel", s.laserGripReplaces);
            s.menuBackdrop = r.getFloat("UI", "fMenuBackdrop", s.menuBackdrop);
            s.menuFrame = r.getBool("UI", "bMenuFrame", s.menuFrame);
            s.menuFrameCorner = std::clamp(r.getFloat("UI", "fMenuFrameCorner", s.menuFrameCorner), 0.0f, 1.0f);
            s.menuFrameBorder = std::clamp(r.getFloat("UI", "fMenuFrameBorder", s.menuFrameBorder), 0.0f, 0.2f);
            s.menuFrameGap = std::clamp(r.getFloat("UI", "fMenuFrameGap", s.menuFrameGap), 0.0f, 0.2f);
            s.powerArmorColour = r.getBool("UI", "bPowerArmorColour", s.powerArmorColour);
            s.promptsEnabled = r.getBool("Prompts", "bEnabled", s.promptsEnabled);
            s.logPrompts = r.getBool("Prompts", "bLog", s.logPrompts);
            s.promptsFavouriteStickClick = r.getBool("Prompts", "bFavouriteStickClick", s.promptsFavouriteStickClick);
            s.promptsWorkshopExit = r.getBool("Prompts", "bWorkshopExit", s.promptsWorkshopExit);
            s.promptsTrueHints = r.getBool("Prompts", "bTrueHints", s.promptsTrueHints);
            s.promptsNvvrGlyphs = r.getBool("Prompts", "bNvvrGlyphs", s.promptsNvvrGlyphs);
            s.promptsFixAfterAdvance = r.getBool("Prompts", "bFixAfterAdvance", s.promptsFixAfterAdvance);
            s.promptsTutorialGlyphs = r.getBool("Prompts", "bTutorialGlyphs", s.promptsTutorialGlyphs);
            s.promptsFallUiKeys = r.getBool("Prompts", "bFallUiKeys", s.promptsFallUiKeys);
            s.promptsFallUiHideBox = r.getBool("Prompts", "bFallUiHideBox", s.promptsFallUiHideBox);
            s.promptsNvvrGlyphSize = std::clamp(r.getFloat("Prompts", "fNvvrGlyphSize", s.promptsNvvrGlyphSize), 0.3f, 4.0f);
            s.promptsFallUiGlyphSize = std::clamp(r.getFloat("Prompts", "fFallUiGlyphSize", s.promptsFallUiGlyphSize), 0.3f, 4.0f);
            s.promptsNewMenuSeconds = std::clamp(r.getFloat("Prompts", "fNewMenuSeconds", s.promptsNewMenuSeconds), 0.0f, 60.0f);
            s.promptsNewMenuWalkEvery = std::clamp(r.getFloat("Prompts", "fNewMenuWalkEvery", s.promptsNewMenuWalkEvery), 0.0f, 5.0f);
            s.promptsHoverBox = r.getBool("Prompts", "bHoverBox", s.promptsHoverBox);
            s.promptsHoverBoxWidth = std::clamp(r.getFloat("Prompts", "fHoverBoxWidth", s.promptsHoverBoxWidth), 0.5f, 10.0f);
            s.promptsWatchBars = r.getString("Prompts", "sWatchBars", s.promptsWatchBars);
            s.subtitlesDialogue = std::clamp(r.getInt("Subtitles", "iDialogue", s.subtitlesDialogue), -1, 1);
            s.subtitlesGeneral = std::clamp(r.getInt("Subtitles", "iGeneral", s.subtitlesGeneral), -1, 1);
            s.subtitlesLog = r.getBool("Subtitles", "bLog", s.subtitlesLog);
            s.subtitlesOwn = r.getBool("Subtitles", "bOwn", s.subtitlesOwn);
            {
                const std::string mount = r.getString("Subtitles", "sMount", "0,-0.34,-0.46,-37,0,0");
                std::string_view rest = mount;
                for (int i = 0; i < 6 && !rest.empty(); ++i) {
                    const auto c = rest.find(',');
                    float v = 0;
                    if (config::parseFloat(config::trim(rest.substr(0, c)), v)) s.subtitlesMount[i] = v;
                    rest.remove_prefix(c == std::string_view::npos ? rest.size() : c + 1);
                }
            }
            s.subtitlesWidth = std::clamp(r.getFloat("Subtitles", "fWidth", s.subtitlesWidth), 0.05f, 5.0f);
            s.subtitlesSpeaker = r.getBool("Subtitles", "bSpeaker", s.subtitlesSpeaker);
            s.subtitlesSkipPrompt = r.getBool("Subtitles", "bSkipPrompt", s.subtitlesSkipPrompt);
            s.subtitlesSkipLabel = r.getString("Subtitles", "sSkipLabel", s.subtitlesSkipLabel);
            s.subtitlesBackdrop = std::clamp(r.getFloat("Subtitles", "fBackdrop", s.subtitlesBackdrop), 0.0f, 1.0f);
            s.subtitlesLagMin = std::max(r.getFloat("Subtitles", "fLagMinDegrees", s.subtitlesLagMin), 0.0f);
            s.subtitlesLagMax = std::max(r.getFloat("Subtitles", "fLagMaxDegrees", s.subtitlesLagMax), 0.0f);
            s.subtitlesLagAccel = std::max(r.getFloat("Subtitles", "fLagAcceleration", s.subtitlesLagAccel), 0.0f);
            s.subtitlesLagSpeed = std::max(r.getFloat("Subtitles", "fLagMaxSpeed", s.subtitlesLagSpeed), 0.0f);
            s.promptsController = r.getString("Prompts", "sController", s.promptsController);
            s.promptsMarks = r.getString("Prompts", "sMarks", s.promptsMarks);
            s.pipboyYIsPadY = r.getBool("Input", "bPipboyYIsPadY", s.pipboyYIsPadY);
            s.sitYIsPadY = r.getBool("Input", "bSitYIsPadY", s.sitYIsPadY);
            {
                const std::string name = r.getString("Input", "sPadYControl", "LeftB");
                const auto same = [](std::string_view a_a, std::string_view a_b) {
                    return a_a.size() == a_b.size() && std::equal(a_a.begin(), a_a.end(), a_b.begin(),
                        [](char a_x, char a_y) { return std::tolower(static_cast<unsigned char>(a_x)) == std::tolower(static_cast<unsigned char>(a_y)); });
                };
                int slot = -1;
                for (int i = 0; i < 12; ++i)
                    if (same(name, route::kSlotNames[i])) slot = i;
                if (slot < 0 && !name.empty() && !same(name, "none")) {
                    REX::WARN("config: [Input] sPadYControl={} isn't a control (RightTrigger ... LeftMenu) or none: LeftB", name);
                    slot = 7;
                }
                s.padYSlot = slot;
            }
            s.heldIntoMenuLetGo = r.getBool("Input", "bHeldIntoMenuLetGo", s.heldIntoMenuLetGo);
            s.laserColor[0] = r.getFloat("Laser", "fRed", s.laserColor[0]);
            s.laserColor[1] = r.getFloat("Laser", "fGreen", s.laserColor[1]);
            s.laserColor[2] = r.getFloat("Laser", "fBlue", s.laserColor[2]);
            s.laserColor[3] = r.getFloat("Laser", "fAlpha", s.laserColor[3]);
            s.terminalLaserOnMonitor = r.getBool("Terminal", "bLaserOnMonitor", s.terminalLaserOnMonitor);
            s.terminalKeepPlace = r.getBool("Terminal", "bKeepPlace", s.terminalKeepPlace);
            s.terminalProjected = r.getBool("Terminal", "bProjected", s.terminalProjected);
            s.terminalProjectedBlank = r.getBool("Terminal", "bProjectedBlank", s.terminalProjectedBlank);
            s.terminalSkipHacking = r.getBool("Terminal", "bSkipHacking", s.terminalSkipHacking);
            s.lockpickSkip = r.getBool("Lockpick", "bSkip", s.lockpickSkip);
            s.lockpickVR = r.getBool("Lockpick", "bVR", s.lockpickVR);
            s.lockpickPickInGunHand = r.getBool("Lockpick", "bPickInGunHand", s.lockpickPickInGunHand);
            s.lockpickGripLeaves = r.getBool("Lockpick", "bGripLeaves", s.lockpickGripLeaves);
            s.lockpickHapticStrength = std::clamp(r.getFloat("Lockpick", "fHapticStrength", s.lockpickHapticStrength), 0.0f, 4.0f);
            s.lockpickTurnDeadzone = std::clamp(r.getFloat("Lockpick", "fTurnDeadzone", s.lockpickTurnDeadzone), 0.0f, 0.9f);
            s.lockpickTutorialText = r.getBool("Lockpick", "bTutorialText", s.lockpickTutorialText);
            s.lockpickWrists = r.getBool("Lockpick", "bWrists", s.lockpickWrists);
            s.lockpickWristSeconds = std::clamp(r.getFloat("Lockpick", "fWristSmoothSeconds", s.lockpickWristSeconds), 0.0f, 2.0f);
            s.lockpickPickGain = std::clamp(r.getFloat("Lockpick", "fPickPerDegree", s.lockpickPickGain), 0.1f, 5.0f);
            s.lockpickLockFullDegrees = std::clamp(r.getFloat("Lockpick", "fLockFullDegrees", s.lockpickLockFullDegrees), -180.0f, 180.0f);
            s.lockpickWristAxisPitch = std::clamp(r.getFloat("Lockpick", "fWristAxisPitch", s.lockpickWristAxisPitch), -90.0f, 90.0f);
            s.lockpickWristsWaitAfterBreak = r.getBool("Lockpick", "bWristsWaitAfterBreak", s.lockpickWristsWaitAfterBreak);
            s.lockpickWristTurnsLock = r.getBool("Lockpick", "bWristTurnsLock", s.lockpickWristTurnsLock);
            s.lockpickLog = r.getBool("Lockpick", "bLog", s.lockpickLog);
            s.lockpickReleaseTurn = r.getBool("Lockpick", "bReleaseTurn", s.lockpickReleaseTurn);
            s.lockpickWorld = r.getBool("Lockpick", "bWorld", s.lockpickWorld);
            s.lockpickWorldAhead = std::clamp(r.getFloat("Lockpick", "fWorldAhead", s.lockpickWorldAhead), 0.0f, 500.0f);
            s.lockpickWorldDown = std::clamp(r.getFloat("Lockpick", "fWorldDown", s.lockpickWorldDown), -200.0f, 200.0f);
            s.lockpickWorldScale = std::clamp(r.getFloat("Lockpick", "fWorldScale", s.lockpickWorldScale), 0.01f, 20.0f);
            s.lockpickWorldLockDepth = std::clamp(r.getFloat("Lockpick", "fWorldLockDepth", s.lockpickWorldLockDepth), -200.0f, 200.0f);
            s.lockpickWorldClearance = std::clamp(r.getFloat("Lockpick", "fWorldClearance", s.lockpickWorldClearance), -1.0f, 200.0f);
            s.lockpickWorldNearest = std::clamp(r.getFloat("Lockpick", "fWorldNearest", s.lockpickWorldNearest), 0.0f, 500.0f);
            {
                const std::string turn = r.getString("Lockpick", "sWorldTurn", "0,0,0");
                std::string_view rest = turn;
                for (int i = 0; i < 3 && !rest.empty(); ++i) {
                    const auto c = rest.find(',');
                    float v = 0;
                    if (config::parseFloat(config::trim(rest.substr(0, c)), v)) s.lockpickWorldTurn[i] = v;
                    rest.remove_prefix(c == std::string_view::npos ? rest.size() : c + 1);
                }
            }
            s.bookWorld = r.getBool("Book", "bWorld", s.bookWorld);
            s.bookNoteOnPanel = r.getBool("Book", "bNoteOnPanel", s.bookNoteOnPanel);
            s.bookNoteText = r.getBool("Book", "bNoteText", s.bookNoteText);
            s.bookNoteOnUi = r.getBool("Book", "bNoteOnUi", s.bookNoteOnUi);
            s.bookWorldAhead = std::clamp(r.getFloat("Book", "fWorldAhead", s.bookWorldAhead), 0.0f, 500.0f);
            s.bookWorldDown = std::clamp(r.getFloat("Book", "fWorldDown", s.bookWorldDown), -200.0f, 200.0f);
            s.bookWorldScale = std::clamp(r.getFloat("Book", "fWorldScale", s.bookWorldScale), 0.01f, 20.0f);
            {
                const std::string turn = r.getString("Book", "sWorldTurn", "0,0,0");
                std::string_view rest = turn;
                for (int i = 0; i < 3 && !rest.empty(); ++i) {
                    const auto c = rest.find(',');
                    float v = 0;
                    if (config::parseFloat(config::trim(rest.substr(0, c)), v)) s.bookWorldTurn[i] = v;
                    rest.remove_prefix(c == std::string_view::npos ? rest.size() : c + 1);
                }
            }
            s.terminalKeepPlaceMostUnits = std::max(r.getFloat("Terminal", "fKeepPlaceMostUnits", s.terminalKeepPlaceMostUnits), 0.0f);
            s.terminalKeepBeforeWalk = r.getBool("Terminal", "bKeepBeforeWalk", s.terminalKeepBeforeWalk);
            s.terminalWalkMostSeconds = std::clamp(r.getFloat("Terminal", "fWalkMostSeconds", s.terminalWalkMostSeconds), 0.2f, 30.0f);
            s.terminalWalkEndSeconds = std::clamp(r.getFloat("Terminal", "fWalkEndSeconds", s.terminalWalkEndSeconds), 0.0f, 10.0f);
            s.terminalTintScreen = r.getBool("Terminal", "bTintScreen", s.terminalTintScreen);
            s.terminalScreenBrightness = std::clamp(r.getFloat("Terminal", "fScreenBrightness", s.terminalScreenBrightness), 0.05f, 1.0f);
            s.menuEnabled = r.getBool("Menu", "bEnabled", s.menuEnabled);
            s.menuWidth = std::max(r.getFloat("Menu", "fWidth", s.menuWidth), 0.1f);
            s.menuDepth = std::max(r.getFloat("Menu", "fDepth", s.menuDepth), 0.2f);
            s.menuLift = r.getFloat("Menu", "fLift", s.menuLift);
            s.menuPixelsWide = std::clamp(r.getInt("Menu", "iPixelsWide", s.menuPixelsWide), 256, 4096);
            s.menuPixelsHigh = std::clamp(r.getInt("Menu", "iPixelsHigh", s.menuPixelsHigh), 256, 4096);
            s.menuFontSize = std::clamp(r.getFloat("Menu", "fFontSize", s.menuFontSize), 8.0f, 128.0f);
            s.menuFonts = r.getString("Menu", "sFonts", s.menuFonts);
            s.menuScrollSpeed = r.getFloat("Menu", "fScrollSpeed", s.menuScrollSpeed);
            s.mcmEnabled = r.getBool("Menu", "bMcm", s.mcmEnabled);
            s.menuPauseEntry = r.getBool("Menu", "bPauseMenuEntry", s.menuPauseEntry);
            s.menuPauseEntryText = r.getString("Menu", "sPauseMenuEntry", s.menuPauseEntryText);
            if (s.menuPauseEntryText.empty()) s.menuPauseEntryText = "NGVR SETTINGS";
            s.menuShowDevSettings = r.getBool("Menu", "bShowDevSettings", s.menuShowDevSettings);
            s.mcmFolder = r.getString("Menu", "sMcmFolder", s.mcmFolder);
            s.mcmLanguage = r.getString("Menu", "sMcmLanguage", s.mcmLanguage);
            s.quickEnabled = r.getBool("Quick", "bEnabled", s.quickEnabled);
            s.quickOpenHold = std::clamp(r.getFloat("Quick", "fOpenHoldSeconds", s.quickOpenHold), 0.0f, 3.0f);
            {
                const auto open = config::lower(r.getString("Quick", "sOpen", "RightStickClick"));
                s.quickOpenHand = open == "rightstickclick" ? 1 : open == "leftstickclick" ? 0 : -1;
                if (s.quickOpenHand < 0 && open != "none") REX::WARN("config: [Quick] sOpen={} isn't RightStickClick, LeftStickClick or None: none", open);
            }
            s.quickSections = r.getString("Quick", "sSections", s.quickSections);
            s.quickWorkshopSections = r.getString("Quick", "sWorkshopSections", s.quickWorkshopSections);
            s.quickAmmoSwitchers = r.getString("Quick", "sAmmoSwitchers", s.quickAmmoSwitchers);
            s.quickAmmoNoneCarried = r.getBool("Quick", "bAmmoNoneCarried", s.quickAmmoNoneCarried);
            s.quickAmmoItems = r.getString("Quick", "sAmmoItems", s.quickAmmoItems);
            s.quickLeftAtLaser = r.getBool("Quick", "bLeftHandedAtLaser", s.quickLeftAtLaser);
            s.quickDepth = std::clamp(r.getFloat("Quick", "fDepth", s.quickDepth), 0.0f, 2.0f);
            s.quickLift = std::clamp(r.getFloat("Quick", "fLift", s.quickLift), -1.0f, 1.0f);
            s.quickWidth = std::clamp(r.getFloat("Quick", "fWidth", s.quickWidth), 0.1f, 2.0f);
            s.quickCloseOnSelect = r.getBool("Quick", "bCloseOnSelect", s.quickCloseOnSelect);
            s.quickFavouriteWheel = r.getBool("Quick", "bFavouriteWheel", s.quickFavouriteWheel);
            s.quickHudStyle = r.getBool("Quick", "bHudStyle", s.quickHudStyle);
            s.quickHudBackground = std::clamp(r.getFloat("Quick", "fHudStyleBackground", s.quickHudBackground), 0.0f, 1.0f);
            s.quickHudOneGlass = r.getBool("Quick", "bHudStyleOneGlass", s.quickHudOneGlass);
            s.quickHudGlassPerRing = r.getBool("Quick", "bHudStyleGlassPerRing", s.quickHudGlassPerRing);
            s.quickWholeParts = r.getBool("Quick", "bWholeParts", s.quickWholeParts);
            s.quickSegmentGap = std::clamp(r.getFloat("Quick", "fSegmentGap", s.quickSegmentGap), 0.0f, 0.1f);
            s.quickLog = r.getBool("Quick", "bLog", s.quickLog);
            s.quickFont = r.getString("Quick", "sFont", s.quickFont);
            s.worldMenus = r.getString("UI", "sWorldMenus", s.worldMenus);
            s.windowSizeTargets = intList(r.getString("Stereo", "sWindowSizeTargets", "16,17,18,63"));
            s.uiEyeSizeTargets = intList(r.getString("Stereo", "sUiEyeSizeTargets", "62"));
            s.windowSizeDepthTargets = intList(r.getString("Stereo", "sWindowSizeDepthTargets", ""));
            s.inputEnabled = r.getBool("Input", "bEnabled", s.inputEnabled);
            s.stickDeadzone = r.getFloat("Input", "fStickDeadzone", s.stickDeadzone);
            s.snapTurnDegrees = r.getInt("Input", "iSnapTurnDegrees", s.snapTurnDegrees);
            s.snapTurnThreshold = r.getFloat("Input", "fSnapTurnThreshold", s.snapTurnThreshold);
            s.smoothTurn = r.getBool("Input", "bSmoothTurn", s.smoothTurn);
            s.smoothTurnSpeed = std::clamp(r.getFloat("Input", "fSmoothTurnSpeed", s.smoothTurnSpeed), 1.0f, 720.0f);
            // VR control -> gamepad button. The order matches Input.cpp's kControls.
            static const char* controls[12]{ "sRightTrigger", "sLeftTrigger", "sRightGrip", "sLeftGrip", "sRightA", "sRightB", "sLeftA", "sLeftB", "sRightStickClick", "sLeftStickClick", "sRightMenu", "sLeftMenu" };
            static const char* defaults[12]{ "RT", "LT", "RB", "None", "A", "B", "X", "Y", "RS", "LS", "None", "Start" };
            for (int i = 0; i < 12; ++i) s.map[i] = config::lower(r.getString("Input", controls[i], defaults[i]));
            s.menuLayout = r.getBool("Input", "bMenuLayout", s.menuLayout);
            s.keyboard = r.getBool("Input", "bKeyboard", s.keyboard);
            s.keyboardGripsClose = std::max(r.getFloat("Input", "fKeyboardGripsClose", s.keyboardGripsClose), 0.0f);
            s.keyboardDistance = std::clamp(r.getFloat("Input", "fKeyboardDistance", s.keyboardDistance), 0.0f, 5.0f);
            s.keyboardDrop = std::clamp(r.getFloat("Input", "fKeyboardDrop", s.keyboardDrop), -2.0f, 2.0f);
            s.keyboardOwn = r.getBool("Input", "bOwnKeyboard", s.keyboardOwn);
            s.keyboardOwnWidth = std::clamp(r.getFloat("Input", "fOwnKeyboardWidth", s.keyboardOwnWidth), 0.2f, 3.0f);
            s.splashAnyButton = r.getBool("Input", "bSplashAnyButton", s.splashAnyButton);
            static const char* menuControls[12]{ "sMenuRightTrigger", "sMenuLeftTrigger", "sMenuRightGrip", "sMenuLeftGrip", "sMenuRightA", "sMenuRightB", "sMenuLeftA",
                "sMenuLeftB", "sMenuRightStickClick", "sMenuLeftStickClick", "sMenuRightMenu", "sMenuLeftMenu" };
            for (int i = 0; i < 12; ++i) s.menuMap[i] = config::lower(r.getString("Input", menuControls[i], s.menuMap[i]));
            s.gripTriggerMenus = r.getString("Input", "sGripTriggerMenus", s.gripTriggerMenus);
            s.triggerPadMenus = r.getString("Input", "sTriggerPadMenus", s.triggerPadMenus);
            static const char* swaps[12]{ "bRightTriggerSwaps", "bLeftTriggerSwaps", "bRightGripSwaps", "bLeftGripSwaps", "bRightASwaps", "bRightBSwaps", "bLeftASwaps",
                "bLeftBSwaps", "bRightStickClickSwaps", "bLeftStickClickSwaps", "bRightMenuSwaps", "bLeftMenuSwaps" };
            for (int i = 0; i < 12; ++i) s.controlSwaps[i] = r.getBool("Input", swaps[i], s.controlSwaps[i]);
            s.stickRole[0] = config::lower(r.getString("Input", "sLeftStick", s.stickRole[0]));
            s.stickRole[1] = config::lower(r.getString("Input", "sRightStick", s.stickRole[1]));
            s.sticksSwap = r.getBool("Input", "bSticksSwap", s.sticksSwap);
            s.turnStickUp = config::lower(r.getString("Input", "sTurnStickUp", s.turnStickUp));
            s.turnStickDown = config::lower(r.getString("Input", "sTurnStickDown", s.turnStickDown));
            s.flickScrollsLoot = r.getBool("Input", "bFlickScrollsLoot", s.flickScrollsLoot);
            s.flickSkipsLine = r.getBool("Input", "bFlickSkipsLine", s.flickSkipsLine);
            s.conversationGrace = std::clamp(r.getFloat("Input", "fConversationGraceSeconds", s.conversationGrace), 0.0f, 5.0f);
            s.flickThreshold = std::clamp(r.getFloat("Input", "fFlickThreshold", s.flickThreshold), 0.2f, 1.0f);
            s.sendActions = r.getBool("Input", "bSendActions", s.sendActions);
            s.flightActions = r.getBool("Input", "bFlightActions", s.flightActions);
            s.promptOnPad = r.getBool("Input", "bPromptOnPad", s.promptOnPad);
            s.promptByEvent = r.getBool("Input", "bPromptByEvent", s.promptByEvent);
            s.promptControl = config::lower(config::trim(r.getString("Input", "sPromptControl", s.promptControl.c_str())));
            s.promptLamp = r.getBool("Input", "bPromptLamp", s.promptLamp);
            s.vatsNearHead = std::clamp(r.getFloat("Input", "fVatsNearHeadMetres", s.vatsNearHead), 0.0f, 2.0f);
            s.powerArmorExitOffHand = r.getBool("Input", "bPowerArmorExitOffHand", s.powerArmorExitOffHand);
            s.powerArmorOnHandTap = std::clamp(r.getFloat("Input", "fPowerArmorOnHandTapSeconds", s.powerArmorOnHandTap), 0.0f, 5.0f);
            s.jetpackOnHold = r.getBool("Input", "bJetpackOnHold", s.jetpackOnHold);
            s.stepEachReceiver = r.getBool("Input", "bStepEachReceiver", s.stepEachReceiver);
            s.pickHandSwaps = r.getBool("Activate", "bHandSwaps", s.pickHandSwaps);
            s.pickEitherHand = r.getBool("Activate", "bEitherHand", s.pickEitherHand);
            s.pickBothPrompts = r.getBool("Activate", "bBothPrompts", s.pickBothPrompts);
            s.pickBothOwnRay = r.getBool("Activate", "bBothPromptsOwnRay", s.pickBothOwnRay);
            s.pickBothRayLayer = r.getInt("Activate", "iBothPromptsRayLayer", s.pickBothRayLayer);
            {
                const std::string rings = r.getString("Activate", "sBothPromptsRings", "0.5,1");
                std::vector<float> out;
                std::string_view rest = rings;
                while (!rest.empty()) {
                    const auto end = rest.find(',');
                    const std::string item(rest.substr(0, end));
                    rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
                    char* stop = nullptr;
                    const float v = std::strtof(item.c_str(), &stop);
                    if (stop != item.c_str() && v > 0 && v <= 4) out.push_back(v);
                }
                s.pickBothRings = std::move(out);
            }
            {
                const std::string mount = r.getString("Activate", "sBothMount", "0,0.104,0.003,-70,0,0");
                std::string_view rest = mount;
                for (int i = 0; i < 6 && !rest.empty(); ++i) {
                    const auto c = rest.find(',');
                    float v = 0;
                    if (config::parseFloat(config::trim(rest.substr(0, c)), v)) s.pickBothMount[i] = v;
                    rest.remove_prefix(c == std::string_view::npos ? rest.size() : c + 1);
                }
            }
            s.pickBothWidth = std::clamp(r.getFloat("Activate", "fBothWidth", s.pickBothWidth), 0.02f, 3.0f);
            s.pickCardPrompt = r.getBool("Activate", "bCardPrompt", s.pickCardPrompt);
            s.pickCardBenches = r.getBool("Activate", "bCardBenches", s.pickCardBenches);
            s.pickCardWarnColour = r.getBool("Activate", "bCardWarnColour", s.pickCardWarnColour);
            s.pickCardWait = std::clamp(r.getFloat("Activate", "fCardWaitSeconds", s.pickCardWait), 0.0f, 1.0f);
            s.pickBothSameCard = r.getBool("Activate", "bBothPromptsSameCard", s.pickBothSameCard);
            s.pickBothNotInWorkshop = r.getBool("Activate", "bBothPromptsNotInWorkshop", s.pickBothNotInWorkshop);
            s.pickSmoothSeconds = std::clamp(r.getFloat("Activate", "fSmoothSeconds", s.pickSmoothSeconds), 0.0f, 1.0f);
            s.pickSmoothSnap = std::max(r.getFloat("Activate", "fSmoothSnapUnits", s.pickSmoothSnap), 0.0f);
            s.pickFromHeadsetRoot = r.getBool("Activate", "bPickFromHeadsetRoot", s.pickFromHeadsetRoot);
            s.pipboyHandSwaps = r.getBool("Pipboy", "bHandSwaps", s.pipboyHandSwaps);
            s.laserHandSwaps = r.getBool("Laser", "bHandSwaps", s.laserHandSwaps);
            s.reloadEjectSwaps = r.getBool("Reload", "bEjectSwaps", s.reloadEjectSwaps);
            s.reloadLearnGunSwaps = r.getBool("Reload", "bLearnGunSwaps", s.reloadLearnGunSwaps);
            s.handHudSwaps = r.getBool("HandHud", "bHandsSwap", s.handHudSwaps);
            s.mirror = config::lower(r.getString("Window", "sMirror", s.mirror));
            s.untieSpeedFromFPS = r.getBool("Game", "bUntieSpeedFromFPS", s.untieSpeedFromFPS);
            s.physicsStepPerFrame = r.getBool("Game", "bPhysicsStepPerFrame", s.physicsStepPerFrame);
            s.physicsStepFractional = r.getBool("Game", "bPhysicsStepFractional", s.physicsStepFractional);
            s.physicsStepGameInVats = r.getBool("Game", "bPhysicsStepGameInVats", s.physicsStepGameInVats);
            s.physicsStepFractionalWithin = std::clamp(r.getFloat("Game", "fPhysicsStepFractionalWithinMs", s.physicsStepFractionalWithin * 1000.0f), 0.0f, 50.0f) / 1000.0f;
            s.logHistory = std::clamp(r.getInt("Debug", "iLogHistory", s.logHistory), 0, 20);
            s.dumpFrame = r.getInt("Debug", "iDumpFrame", s.dumpFrame);
            s.dumpPresented = r.getInt("Debug", "iDumpPresented", s.dumpPresented);
            s.dumpAfterSeconds = r.getFloat("Debug", "fDumpAfterSeconds", s.dumpAfterSeconds);
            s.dumpTargets = r.getBool("Debug", "bDumpTargets", s.dumpTargets);
            s.dumpDepth = r.getBool("Debug", "bDumpDepth", s.dumpDepth);
            s.markBackBuffer = r.getBool("Debug", "bMarkBackBuffer", s.markBackBuffer);
            s.fakeHeadset = r.getBool("Debug", "bFakeHeadset", s.fakeHeadset);
            s.fakeYawDegrees = r.getFloat("Debug", "fFakeYawDegrees", s.fakeYawDegrees);
            s.fakePaceHz = std::clamp(r.getFloat("Debug", "fFakePaceHz", s.fakePaceHz), 0.0f, 240.0f);
            s.fakePaceAfterGpuMs = std::clamp(r.getFloat("Debug", "fFakePaceAfterGpuMs", s.fakePaceAfterGpuMs), 0.0f, 20.0f);
            s.fakePaceSleep = r.getBool("Debug", "bFakePaceSleep", s.fakePaceSleep);
            s.fakePitchDegrees = r.getFloat("Debug", "fFakePitchDegrees", s.fakePitchDegrees);
            s.fakePredictErrorDegrees = r.getFloat("Debug", "fFakePredictErrorDegrees", s.fakePredictErrorDegrees);
            s.skipCameraUpdatePass = r.getBool("Debug", "bSkipCameraUpdatePass", s.skipCameraUpdatePass);
            s.fakeLeftStickX = r.getFloat("Debug", "fFakeLeftStickX", s.fakeLeftStickX);
            s.fakeLeftStickY = r.getFloat("Debug", "fFakeLeftStickY", s.fakeLeftStickY);
            s.fakeRightStickX = r.getFloat("Debug", "fFakeRightStickX", s.fakeRightStickX);
            s.fakeRightStickY = r.getFloat("Debug", "fFakeRightStickY", s.fakeRightStickY);
            s.fakeLeftButtons = r.getInt("Debug", "iFakeLeftButtons", s.fakeLeftButtons);
            s.fakeRightButtons = r.getInt("Debug", "iFakeRightButtons", s.fakeRightButtons);
            s.fakeInput = r.getString("Debug", "sFakeInput", s.fakeInput);
            s.fakeInputFromStart = r.getBool("Debug", "bFakeInputFromStart", s.fakeInputFromStart);
            s.fakePlayerMarker = r.getString("Debug", "sFakePlayerMarker", s.fakePlayerMarker);
            s.logCamera = r.getBool("Debug", "bLogCamera", s.logCamera);
            s.logCameraAtKeep = r.getBool("Debug", "bLogCameraAtKeep", s.logCameraAtKeep);
            s.logFirstPersonCull = r.getBool("Debug", "bLogFirstPersonCull", s.logFirstPersonCull);
            s.logConsole = r.getBool("Debug", "bLogConsole", s.logConsole);
            s.logAim = r.getBool("Debug", "bLogAim", s.logAim);
            s.logListener = r.getBool("Debug", "bLogListener", s.logListener);
            s.logTextInput = r.getBool("Debug", "bLogTextInput", s.logTextInput);
            s.fakeKeyboard = r.getString("Debug", "sFakeKeyboard", s.fakeKeyboard);
            s.plantDrawListFault = r.getBool("Debug", "bPlantDrawListFault", s.plantDrawListFault);
            s.plantDrawListFaultInLoop = r.getBool("Debug", "bPlantDrawListFaultInLoop", s.plantDrawListFaultInLoop);
            s.logExplosions = r.getBool("Debug", "bLogExplosions", s.logExplosions);
            s.soundTest = r.getInt("Debug", "iSoundTest", s.soundTest);
            s.logInputEvents = r.getBool("Debug", "bLogInputEvents", s.logInputEvents);
            s.skipActionEvents = r.getBool("Debug", "bSkipActionEvents", s.skipActionEvents);
            s.dryPressesAfter = r.getFloat("Debug", "fDryPressesAfterSeconds", s.dryPressesAfter);
            s.dumpEverySeconds = r.getFloat("Debug", "fDumpEverySeconds", s.dumpEverySeconds);
            s.dynamicResTest = std::clamp(r.getFloat("Debug", "fDynamicResTest", s.dynamicResTest), 0.0f, 1.0f);
            s.dynamicResTestMode = std::clamp(r.getInt("Debug", "iDynamicResTestMode", s.dynamicResTestMode), 1, 3);
            s.dynamicResViewport = r.getBool("Debug", "bDynamicResViewport", s.dynamicResViewport);
            s.dlssSwitchTest = r.getString("Debug", "sDlssSwitchTest", s.dlssSwitchTest);
            s.dlssExtentTest = std::clamp(r.getFloat("Debug", "fDlssExtentTest", s.dlssExtentTest), 0.0f, 1.0f);
            s.noTaaAlways = r.getBool("Debug", "bNoTAAAlways", s.noTaaAlways);
            s.traceTaa = r.getBool("Debug", "bTraceTaa", s.traceTaa);
            s.traceMotion = r.getBool("Debug", "bTraceMotion", s.traceMotion);
            s.traceStages = r.getBool("Debug", "bTraceStages", s.traceStages);
            s.shaderCensus = r.getBool("Debug", "bShaderCensus", s.shaderCensus);
            s.shaderReplace = r.getString("Debug", "sShaderReplace", s.shaderReplace);
            s.logFrameConstants = r.getBool("Debug", "bLogFrameConstants", s.logFrameConstants);
            s.rightCameraBlock = r.getInt("Debug", "iRightCameraBlock", s.rightCameraBlock);
            s.singlePassShader = r.getString("Debug", "sSinglePassShader", s.singlePassShader);
            s.singlePassTest = r.getInt("Debug", "iSinglePassTest", s.singlePassTest);
            s.singlePassReplay = r.getInt("Debug", "iSinglePassReplay", s.singlePassReplay);
            s.singlePassCopy = r.getInt("Debug", "iSinglePassCopy", s.singlePassCopy);
            s.singlePassCheck = std::clamp(r.getInt("Debug", "iSinglePassCheck", s.singlePassCheck), 0, 2);
            s.singlePassStencilBits = r.getInt("Debug", "iSinglePassStencilBits", s.singlePassStencilBits) & 0xFF;
            s.traceWaits = r.getBool("Debug", "bTraceWaits", s.traceWaits);
            s.traceVisQuery = r.getBool("Debug", "bTraceVisQuery", s.traceVisQuery);
            s.traceCull = r.getBool("Debug", "bTraceCull", s.traceCull);
            s.traceD3dCalls = r.getBool("Debug", "bTraceD3dCalls", s.traceD3dCalls);
            s.traceSameDiscards = r.getBool("Debug", "bTraceSameDiscards", s.traceSameDiscards);
            s.findConstantFloats = r.getString("Debug", "sFindConstantFloats", s.findConstantFloats);
            s.sampleRenderThread = std::clamp(r.getInt("Debug", "iSampleRenderThread", s.sampleRenderThread), 0, 4000);
            s.sampleBlocks = std::clamp(r.getInt("Debug", "iSampleBlocks", s.sampleBlocks), 1, 5000);
            s.sampleOtherThreads = std::clamp(r.getInt("Debug", "iSampleOtherThreads", s.sampleOtherThreads), 0, 16);
            s.traceDepth = r.getBool("Debug", "bTraceDepth", s.traceDepth);
            s.skipStage = r.getString("Debug", "sSkipStage", s.skipStage);
            s.pixelTrace = r.getString("Debug", "sPixelTrace", s.pixelTrace);
            s.cullNodes = r.getString("Debug", "sCullNodes", s.cullNodes);
            s.findShapes = r.getString("Debug", "sFindShapes", s.findShapes);
            s.logNonFinite = r.getBool("Debug", "bLogNonFinite", s.logNonFinite);
            s.traceGpu = r.getBool("Debug", "bTraceGpu", s.traceGpu);
            s.traceGpuFlush = r.getBool("Debug", "bTraceGpuFlush", s.traceGpuFlush);
            s.traceGpuPasses = r.getBool("Debug", "bTraceGpuPasses", s.traceGpuPasses);
            s.keepLeftLists = r.getBool("Debug", "bKeepLeftLists", s.keepLeftLists);
            s.maskRightEye = r.getFloat("Debug", "fMaskRightEye", s.maskRightEye);
            s.tracePasses = r.getBool("Debug", "bTracePasses", s.tracePasses);
            s.logParticleAxes = r.getBool("Debug", "bLogParticleAxes", s.logParticleAxes);
            s.whereOnF10 = r.getBool("Debug", "bWhereOnF10", s.whereOnF10);
            s.wherePipboyModels = r.getBool("Debug", "bWherePipboyModels", s.wherePipboyModels);
            s.logMenuSounds = r.getBool("Debug", "bLogMenuSounds", s.logMenuSounds);
            s.logRolloverColours = r.getBool("Debug", "bLogRolloverColours", s.logRolloverColours);
            s.logGraphEvents = r.getBool("Debug", "bLogGraphEvents", s.logGraphEvents);
            s.borrowAoKeepFill = r.getBool("Debug", "bBorrowAoKeepFill", s.borrowAoKeepFill);
            s.logRenderers = r.getBool("Debug", "bLogRenderers", s.logRenderers);
            s.traceUiLists = r.getBool("Debug", "bTraceUiLists", s.traceUiLists);
            s.logStretch = r.getBool("Debug", "bLogStretch", s.logStretch);
            s.atomicMenuRef = r.getBool("Debug", "bAtomicMenuRef", s.atomicMenuRef);
            s.traceMenuDisplay = r.getBool("Debug", "bTraceMenuDisplay", s.traceMenuDisplay);
            s.maskDepthBounds = r.getBool("Debug", "bMaskDepthBounds", s.maskDepthBounds);
            s.borrowShowMask = r.getBool("Debug", "bBorrowShowMask", s.borrowShowMask);
            s.borrowStencilTest = std::clamp(r.getInt("Debug", "iBorrowStencilTest", s.borrowStencilTest), -1, 255);
            s.borrowFillTarget = std::clamp(r.getInt("Debug", "iBorrowFillTarget", s.borrowFillTarget), -1, 100);
            s.borrowAlternate = r.getBool("Debug", "bBorrowAlternate", s.borrowAlternate);
            s.traceUiBinds = r.getBool("Debug", "bTraceUiBinds", s.traceUiBinds);
            s.uiOwnDepth = r.getBool("UI", "bUiOwnDepth", s.uiOwnDepth);
            s.itemWorldDepthMenus = stringList(r.getString("UI", "sItemWorldDepthMenus", "ExamineMenu"));
            s.dlss = r.getBool("DLSS", "bEnable", s.dlss);
            s.dlssFolder = r.getString("DLSS", "sFolder", s.dlssFolder);
            s.dlssLogLevel = r.getInt("DLSS", "iLogLevel", s.dlssLogLevel);
            s.dlssMode = r.getString("DLSS", "sMode", s.dlssMode);
            s.dlssPreset = r.getString("DLSS", "sPreset", s.dlssPreset);
            s.dlssRenderFraction = r.getFloat("DLSS", "fRenderFraction", s.dlssRenderFraction);
            s.dlssRenderFractionMax = std::clamp(r.getFloat("DLSS", "fRenderFractionMax", s.dlssRenderFractionMax), 0.0f, 1.0f);
            s.dlssMipBias = r.getBool("DLSS", "bMipBias", s.dlssMipBias);
            s.dlssMipBiasValue = r.getFloat("DLSS", "fMipBias", s.dlssMipBiasValue);
            s.dlssWorkshopDepth = r.getBool("DLSS", "bWorkshopDepth", s.dlssWorkshopDepth);
            s.dlssDynamic = r.getBool("DLSS", "bDynamic", s.dlssDynamic);
            s.dlssDynamicModelBelow = std::clamp(r.getFloat("DLSS", "fDynamicModelBelow", s.dlssDynamicModelBelow), 0.0f, 1.0f);
            s.dlssDynamicLowModel = r.getString("DLSS", "sDynamicLowModel", s.dlssDynamicLowModel);
            s.dlssDynamicUltra = r.getBool("DLSS", "bDynamicUltra", s.dlssDynamicUltra);
            s.dlssDynamicUltraModel = r.getString("DLSS", "sDynamicUltraModel", s.dlssDynamicUltraModel);
            s.dlssDynamicRungViewports = r.getBool("DLSS", "bDynamicRungViewports", s.dlssDynamicRungViewports);
            s.dlssDynamicMin = std::clamp(r.getFloat("DLSS", "fDynamicMin", s.dlssDynamicMin), 0.1f, 1.0f);
            s.dlssDynamicStep = std::clamp(r.getFloat("DLSS", "fDynamicStep", s.dlssDynamicStep), 0.01f, 0.5f);
            s.dlssDynamicWindow = std::clamp(r.getInt("DLSS", "iDynamicWindow", s.dlssDynamicWindow), 5, 1000);
            s.dlssDynamicLateShare = std::clamp(r.getFloat("DLSS", "fDynamicLateShare", s.dlssDynamicLateShare), 0.0f, 1.0f);
            s.dlssDynamicDownShare = std::clamp(r.getFloat("DLSS", "fDynamicDownShare", s.dlssDynamicDownShare), 0.1f, 2.0f);
            s.dlssDynamicUpShare = std::clamp(r.getFloat("DLSS", "fDynamicUpShare", s.dlssDynamicUpShare), 0.1f, 2.0f);
            s.dlssDynamicHoldSeconds = std::clamp(r.getFloat("DLSS", "fDynamicHoldSeconds", s.dlssDynamicHoldSeconds), 0.0f, 600.0f);
            s.dlssDynamicDrawnFallback = r.getBool("DLSS", "bDynamicDrawnFallback", s.dlssDynamicDrawnFallback);
            s.dlssDynamicKeepRatio = r.getBool("DLSS", "bDynamicKeepRatio", s.dlssDynamicKeepRatio);
            s.dlssDynamicWholeWithScope = r.getBool("DLSS", "bDynamicWholeWithScope", s.dlssDynamicWholeWithScope);
            s.dlssDynamicFreshUvs = r.getBool("DLSS", "bDynamicFreshUvs", s.dlssDynamicFreshUvs);
            s.dlssDynamicWholeMenus = stringList(r.getString("DLSS", "sDynamicWholeMenus", "ContainerMenu,BarterMenu,ExamineMenu,PipboyMenu,LooksMenu,PowerArmorModMenu"));
            s.dlssJitterPhases = r.getInt("DLSS", "iJitterPhases", s.dlssJitterPhases);
            s.dlssMotionTarget = r.getInt("DLSS", "iMotionTarget", s.dlssMotionTarget);
            s.dlssDepthTarget = r.getInt("DLSS", "iDepthTarget", s.dlssDepthTarget);
            s.dlssMotionScaleX = r.getFloat("DLSS", "fMotionScaleX", s.dlssMotionScaleX);
            s.dlssMotionScaleY = r.getFloat("DLSS", "fMotionScaleY", s.dlssMotionScaleY);
            s.dlssDepthInverted = r.getBool("DLSS", "bDepthInverted", s.dlssDepthInverted);
            s.dlssJitterSignX = r.getFloat("DLSS", "fJitterSignX", s.dlssJitterSignX);
            s.dlssJitterSignY = r.getFloat("DLSS", "fJitterSignY", s.dlssJitterSignY);
            s.dlssSkyCameraMotion = r.getBool("DLSS", "bSkyCameraMotion", s.dlssSkyCameraMotion);
            s.dlssInterfaceNoJitter = r.getBool("DLSS", "bInterfaceNoJitter", s.dlssInterfaceNoJitter);
            s.dlssResetDistance = r.getFloat("DLSS", "fResetDistance", s.dlssResetDistance);
            s.perEyeTemporal = r.getBool("Stereo", "bPerEyeTemporal", s.perEyeTemporal);
            s.firstPersonHistory = r.getBool("Stereo", "bFirstPersonHistory", s.firstPersonHistory);
            s.startupCommands = r.getString("Debug", "sStartupCommands", s.startupCommands);
            s.startupDelayFrames = r.getInt("Debug", "iStartupDelayFrames", s.startupDelayFrames);
            s.quitAfterSeconds = r.getFloat("Debug", "fQuitAfterSeconds", s.quitAfterSeconds);
            s.loadedCommands = r.getString("Debug", "sLoadedCommands", s.loadedCommands);
            s.loadedDelaySeconds = r.getFloat("Debug", "fLoadedDelaySeconds", s.loadedDelaySeconds);
            s.dumpFirstPersonTree = r.getBool("Debug", "bDumpFirstPersonTree", s.dumpFirstPersonTree);
            s.dumpLights = r.getBool("Debug", "bDumpLights", s.dumpLights);
            s.logNodes = r.getString("Debug", "sLogNodes", s.logNodes);
            s.logActivate = r.getBool("Debug", "bLogActivate", s.logActivate);
            s.logPickFlips = r.getBool("Debug", "bLogPickFlips", s.logPickFlips);
            s.logImagespace = r.getBool("Debug", "bLogImagespace", s.logImagespace);
            s.dumpBody = r.getBool("Debug", "bDumpBody", s.dumpBody);
            s.logGrip = r.getBool("Debug", "bLogGrip", s.logGrip);
            s.logHandDamping = r.getBool("Debug", "bLogHandDamping", s.logHandDamping);
            s.dumpHudMovie = r.getBool("Debug", "bDumpHudMovie", s.dumpHudMovie);
            s.dumpFlipUi = r.getBool("Debug", "bDumpFlipUi", s.dumpFlipUi);
            s.dumpFlipLayer = r.getBool("Debug", "bDumpFlipLayer", s.dumpFlipLayer);
            s.dumpInterfaceTarget = std::clamp(r.getInt("Debug", "iDumpInterfaceTarget", s.dumpInterfaceTarget), -1, 200);
            s.dumpInterfaceTargetAt = r.getFloat("Debug", "fDumpInterfaceTargetAt", s.dumpInterfaceTargetAt);
            s.dumpMenus = stringList(r.getString("Debug", "sDumpMenus", ""));
            s.movieSet.clear();
            {
                const std::string text = r.getString("Debug", "sMovieSet", "");
                std::size_t at = 0;
                while (at <= text.size()) {
                    const auto end = std::min(text.find(';', at), text.size());
                    if (auto e = std::string(config::trim(std::string_view(text).substr(at, end - at))); !e.empty()) s.movieSet.push_back(std::move(e));
                    at = end + 1;
                }
            }
            s.dumpButtonHints = r.getBool("Debug", "bDumpButtonHints", s.dumpButtonHints);
            s.glyphTest = r.getString("Debug", "sGlyphTest", s.glyphTest);
            s.watchActor = r.getString("Debug", "sWatchActor", s.watchActor);
            s.vatsCritChargeTest = r.getFloat("Debug", "fVatsCritCharge", s.vatsCritChargeTest);
            s.laterCommands = r.getString("Debug", "sLaterCommands", s.laterCommands);
            s.timedCommands = r.getString("Debug", "sTimedCommands", s.timedCommands);
            s.timedSettings = r.getString("Debug", "sTimedSettings", s.timedSettings);
            s.saveTimedSettings = r.getBool("Debug", "bSaveTimedSettings", s.saveTimedSettings);
            s.laterDelaySeconds = r.getFloat("Debug", "fLaterDelaySeconds", s.laterDelaySeconds);
            s.weaponTest = r.getBool("WeaponTest", "bEnabled", s.weaponTest);
            s.weaponTestKeyScope = r.getString("WeaponTest", "sKeyScope", s.weaponTestKeyScope);
            s.weaponTestKeyMagazine = r.getString("WeaponTest", "sKeyMagazine", s.weaponTestKeyMagazine);
            s.weaponTestKeyWeapon = r.getString("WeaponTest", "sKeyWeapon", s.weaponTestKeyWeapon);
            s.weaponTestKeyOk = r.getString("WeaponTest", "sKeyOk", s.weaponTestKeyOk);
            s.weaponTestKeyNok = r.getString("WeaponTest", "sKeyNok", s.weaponTestKeyNok);
            s.weaponTestKeyAmmo = r.getString("WeaponTest", "sKeyAmmo", s.weaponTestKeyAmmo);
            s.weaponTestAmmoKey = std::clamp(r.getInt("WeaponTest", "iAmmoKey", s.weaponTestAmmoKey), 1, 10000);
            s.weaponTestKeyClose = r.getString("WeaponTest", "sKeyClose", s.weaponTestKeyClose);
            s.weaponTestDesktop = r.getBool("WeaponTest", "bDesktop", s.weaponTestDesktop);
            s.weaponTestNextMarksOk = config::lower(r.getString("WeaponTest", "sNextMarksOk", s.weaponTestNextMarksOk));
            s.weaponTestWrapLines = r.getBool("WeaponTest", "bWrapLines", s.weaponTestWrapLines);
            s.weaponTestRedraw = r.getBool("WeaponTest", "bRedraw", s.weaponTestRedraw);
            s.weaponTestQueueEndStops = r.getBool("WeaponTest", "bQueueEndStops", s.weaponTestQueueEndStops);
            s.weaponTestResume = r.getBool("WeaponTest", "bResume", s.weaponTestResume);
            s.weaponTestFolder = r.getString("WeaponTest", "sFolder", s.weaponTestFolder);
            s.weaponTestScopeSlot = r.getString("WeaponTest", "sScopeSlot", s.weaponTestScopeSlot);
            s.weaponTestMagazineSlot = r.getString("WeaponTest", "sMagazineSlot", s.weaponTestMagazineSlot);
            s.weaponTestAmmo = std::clamp(r.getInt("WeaponTest", "iAmmo", s.weaponTestAmmo), 0, 10000);
            s.weaponTestWidth = std::clamp(r.getFloat("WeaponTest", "fWidth", s.weaponTestWidth), 0.1f, 2.0f);
            {
                const std::string mount = r.getString("WeaponTest", "sMount", "0,0.2,-0.7,15,0,0");
                std::string_view rest = mount;
                for (int i = 0; i < 6 && !rest.empty(); ++i) {
                    const auto c = rest.find(',');
                    float v = 0;
                    if (config::parseFloat(config::trim(rest.substr(0, c)), v)) s.weaponTestMount[i] = v;
                    rest.remove_prefix(c == std::string_view::npos ? rest.size() : c + 1);
                }
            }
            if (s.singlePass) {
                // One pass draws the right eye's G-buffer from the left eye's, with no G-buffer stage of its own: what works in that stage
                // can't run with it.
                if (s.zPrePass) { REX::WARN("config: [Stereo] bSinglePass needs bZPrePass=0 (the G-buffer writing depth): off"); s.singlePass = false; }
                else {
                    if (s.borrowRightEye) { REX::WARN("config: [Stereo] bSinglePass: bBorrowRightEye is off with it (the borrowing marks the right eye's depth as its G-buffer starts)"); s.borrowRightEye = false; }
                    if (s.aoFirstPerson == 1) { REX::WARN("config: [Stereo] bSinglePass: iAoFirstPerson 1 is off with it (it keeps each eye's depth partway through its G-buffer)"); s.aoFirstPerson = 0; }
                }
            }
            Placed(s);
            return s;
        }
    }

    std::filesystem::path PluginFile(const wchar_t* a_name)
    {
        return IniPath().replace_filename(a_name);
    }

    int PeekLogHistory()
    {
        config::Values values;
        if (std::ifstream in(IniPath(), std::ios::binary); in) {
            std::string text((std::istreambuf_iterator<char>(in)), {});
            values.parse(text);
        }
        config::Reader reader(values);
        return std::clamp(reader.getInt("Debug", "iLogHistory", Settings{}.logHistory), 0, 20);
    }

    Settings LoadSettings()
    {
        std::scoped_lock l(g_settingsMutex);
        config::Values values;
        const auto path = IniPath();
        if (std::ifstream in(path, std::ios::binary); in) {
            std::string text((std::istreambuf_iterator<char>(in)), {});
            values.parse(text);
            REX::INFO("config: read {} ({} entries)", path.string(), values.entries.size());
            std::error_code ec;
            g_fileTime = std::filesystem::last_write_time(path, ec);
        } else {
            REX::INFO("config: no {} , using defaults", path.string());
        }
        for (const auto& p : values.problems) REX::WARN("config: {}", p);

        config::Reader reader(values);
        Settings settings = Read(reader);
        auto records = reader.records();
        for (const auto& rec : records) {
            if (rec.parseError)
                REX::WARN("config: [{}] {} = '{}' is not a {}; using {}", rec.section, rec.key, rec.badText, rec.type, rec.defaultText);
            else
                REX::INFO("config: [{}] {} = {}{}", rec.section, rec.key, rec.valueText, rec.fromFile ? "" : " (default)");
        }
        for (const auto name : kAtLoad) {
            const auto dot = name.find('.');
            if (std::none_of(records.begin(), records.end(), [&](const config::Record& r) { return Named(r, name.substr(0, dot), name.substr(dot + 1)); }))
                REX::WARN("config: {} is listed as read at load, but there's no such setting", name);
        }
        // A key under the wrong section, or misspelt, is read by nothing: said, with where it belongs if it's anywhere.
        for (const auto& u : config::UnreadKeys(values, records)) {
            const auto dot = u.name.rfind('.');
            if (u.elsewhere.empty()) REX::WARN("config: [{}] {} in the file isn't a setting: nothing reads it", u.name.substr(0, dot), u.name.substr(dot + 1));
            else REX::WARN("config: [{}] {} in the file isn't a setting there, so nothing reads it; {} is the one", u.name.substr(0, dot), u.name.substr(dot + 1), u.elsewhere);
        }
        for (const auto name : config::kDevKeys) {
            const auto dot = name.rfind('.');   // a section may hold dots (HandHud.Health), a key never does
            if (std::none_of(records.begin(), records.end(), [&](const config::Record& r) { return Named(r, name.substr(0, dot), name.substr(dot + 1)); }))
                REX::WARN("config: {} is listed as a developer's setting, but there's no such setting", name);
        }
        g_fileValues = values;
        g_values = std::move(values);
        g_changed.clear();
        Publish(settings, std::move(records));
        return settings;
    }

    void RereadSettings()
    {
        std::scoped_lock l(g_settingsMutex);
        config::Reader reader(g_values);
        Settings settings = Read(reader);
        Publish(std::move(settings), reader.records());
        REX::INFO("config: read again with what compatibility patches gave ([Patches])");
    }

    const Settings& GetSettings() { return *g_current.load(std::memory_order_acquire); }

    std::vector<config::Record> GetSettingRecords()
    {
        std::scoped_lock l(g_settingsMutex);
        return g_records;
    }

    bool ApplySetting(std::string_view a_section, std::string_view a_key, std::string_view a_value)
    {
        std::scoped_lock l(g_settingsMutex);
        const auto known = std::find_if(g_records.begin(), g_records.end(), [&](const config::Record& r) { return Named(r, a_section, a_key); });
        if (known == g_records.end()) {
            REX::WARN("config: no [{}] {} to change", a_section, a_key);
            return false;
        }
        const std::string was = known->valueText;
        config::Values values = g_values;
        values.set(a_section, a_key, std::string(config::trim(a_value)));
        config::Reader reader(values);
        Settings settings = Read(reader);
        auto records = reader.records();
        const auto rec = std::find_if(records.begin(), records.end(), [&](const config::Record& r) { return Named(r, a_section, a_key); });
        if (rec == records.end() || rec->parseError) {
            REX::WARN("config: [{}] {} = '{}' isn't a {}; left at {}", known->section, known->key, a_value, known->type, was);
            return false;
        }
        // Copied out: Publish replaces g_records, which known points into.
        const std::string section = rec->section, key = rec->key, now = rec->valueText;
        const std::string name = section + "." + key;
        if (std::find(g_changed.begin(), g_changed.end(), name) == g_changed.end()) g_changed.push_back(name);
        g_values = std::move(values);
        Publish(std::move(settings), std::move(records));
        const bool atLoad = std::any_of(g_records.begin(), g_records.end(), [&](const config::Record& r) { return Named(r, section, key) && r.atLoad; });
        REX::INFO("config: [{}] {} = {}, was {}{}", section, key, now, was, atLoad ? "; takes effect at the next start" : "");
        return true;
    }

    bool SaveSettings()
    {
        std::scoped_lock l(g_settingsMutex);
        if (g_changed.empty()) return true;
        const auto path = IniPath();
        std::string text;
        if (std::ifstream in(path, std::ios::binary); in) text.assign(std::istreambuf_iterator<char>(in), {});
        for (const auto& name : g_changed) {
            const auto dot = name.find('.');
            const std::string_view section = std::string_view(name).substr(0, dot), key = std::string_view(name).substr(dot + 1);
            const auto* value = g_values.find(section, key);
            auto next = config::WithValue(text, section, key, value ? *value : std::string{});
            if (!next) {
                REX::WARN("config: couldn't write [{}] {} = '{}' into {}; nothing saved", section, key, value ? *value : std::string{}, path.string());
                return false;
            }
            text = std::move(*next);
        }
        auto temp = path;
        temp += L".new";
        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            out.write(text.data(), static_cast<std::streamsize>(text.size()));
            if (!out) {
                REX::WARN("config: couldn't write {}; nothing saved", temp.string());
                return false;
            }
        }
        std::error_code ec;
        std::filesystem::rename(temp, path, ec);
        if (ec) {
            REX::WARN("config: couldn't replace {}: {}; nothing saved", path.string(), ec.message());
            return false;
        }
        REX::INFO("config: saved {} changed setting(s) into {}", g_changed.size(), path.string());
        g_changed.clear();
        config::Values written;   // [General] bWatchFile: NGVR's own write isn't a change to read back
        written.parse(text);
        g_fileValues = std::move(written);
        g_fileTime = std::filesystem::last_write_time(path, ec);
        return true;
    }

    void ReadFileChanges()
    {
        std::scoped_lock l(g_settingsMutex);
        const auto path = IniPath();
        std::error_code ec;
        const auto time = std::filesystem::last_write_time(path, ec);
        if (ec || time == g_fileTime) return;
        std::string text;
        if (std::ifstream in(path, std::ios::binary); in) text.assign(std::istreambuf_iterator<char>(in), {});
        else return;
        config::Values now;
        now.parse(text);
        g_fileTime = time;
        const auto changed = config::ChangedEntries(g_fileValues, now);
        if (changed.empty()) { g_fileValues = std::move(now); return; }
        // A launcher's file put back as the game starts (quickload.sh, ~1.5 s after the load: on 3 Dec its run's start and settings were
        // undone 5 s in, 254 of them): the file's state from here, so a later save applies only what was changed in it.
        if (!g_gameDataReady.load(std::memory_order_acquire)) {
            REX::INFO("config: NGVR.ini changed in {} entries before the game's data was ready: taken as the file as it is now, nothing applied, so this "
                "run keeps the settings it started with (a launcher putting its file back) ([General] bWatchFile)", changed.size());
            g_fileValues = std::move(now);
            return;
        }
        config::Values values = g_values;
        struct Change { std::string section, key, was; };
        std::vector<Change> applied;
        int atStart = 0, unknown = 0;
        for (const auto& name : changed) {
            const auto dot = name.rfind('.');   // a section may hold dots (HandHud.Health), a key never does
            const std::string section = name.substr(0, dot), key = name.substr(dot + 1);
            const auto rec = std::find_if(g_records.begin(), g_records.end(), [&](const config::Record& r) { return Named(r, section, key); });
            const auto* value = now.find(section, key);
            if (rec == g_records.end()) { ++unknown; continue; }
            if (rec->atLoad) {
                ++atStart;
                REX::INFO("config: [{}] {} changed in the file to '{}': read at the start, so it takes effect at the next one ([General] bWatchFile)",
                    rec->section, rec->key, value ? *value : std::string("(taken out)"));
                continue;
            }
            if (value) values.set(section, key, *value);
            else values.entries.erase(name);
            applied.push_back({ rec->section, rec->key, rec->valueText });
        }
        g_fileValues = std::move(now);
        if (applied.empty()) {
            if (unknown) REX::INFO("config: the file changed in {} line(s) that aren't settings; nothing applied ([General] bWatchFile)", unknown);
            return;
        }
        config::Reader reader(values);
        Settings settings = Read(reader);
        auto records = reader.records();
        // A value that doesn't read as its type keeps the one before, as ApplySetting refuses it.
        bool refused = false;
        for (const auto& c : applied) {
            const auto rec = std::find_if(records.begin(), records.end(), [&](const config::Record& r) { return Named(r, c.section, c.key); });
            if (rec == records.end() || !rec->parseError) continue;
            REX::WARN("config: [{}] {} = '{}' in the file isn't a {}; left at {} ([General] bWatchFile)", c.section, c.key, rec->badText, rec->type, c.was);
            if (const auto* old = g_values.find(c.section, c.key)) values.set(c.section, c.key, *old);
            else values.entries.erase(config::lower(c.section) + "." + config::lower(c.key));
            refused = true;
        }
        if (refused) {
            config::Reader again(values);
            settings = Read(again);
            records = again.records();
        }
        for (const auto& c : applied) {
            const auto rec = std::find_if(records.begin(), records.end(), [&](const config::Record& r) { return Named(r, c.section, c.key); });
            if (rec != records.end() && !rec->parseError && rec->valueText != c.was)
                REX::INFO("config: [{}] {} = {}, was {}: changed in the file ([General] bWatchFile)", c.section, c.key, rec->valueText, c.was);
        }
        g_values = std::move(values);
        Publish(std::move(settings), std::move(records));
        if (atStart || unknown) REX::INFO("config: the file's change read: {} applied, {} at the next start, {} not settings ([General] bWatchFile)", applied.size(), atStart, unknown);
    }

    void NoteGameDataReady() { g_gameDataReady.store(true, std::memory_order_release); }

    void WatchSettingsFile()
    {
        static std::atomic<bool> s_started{ false };
        if (s_started.exchange(true)) return;
        std::thread([] {
            std::filesystem::file_time_type seen{};
            for (;;) {
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                if (!GetSettings().watchFile) continue;
                std::error_code ec;
                const auto time = std::filesystem::last_write_time(IniPath(), ec);
                if (ec) continue;
                if (time != seen) { seen = time; continue; }   // just written, or still being written: read once it has held for a look
                ReadFileChanges();
            }
        }).detach();
    }

    void RevertSettings()
    {
        REX::INFO("config: reading NGVR.ini again; changes not saved are dropped");
        LoadSettings();
    }

    std::size_t ChangedSettings()
    {
        std::scoped_lock l(g_settingsMutex);
        return g_changed.size();
    }

    std::vector<std::string> ChangedSettingNames()
    {
        std::scoped_lock l(g_settingsMutex);
        return g_changed;
    }

    std::filesystem::path SettingsPath() { return IniPath(); }

    std::optional<std::string> SettingText(std::string_view a_section, std::string_view a_key)
    {
        std::scoped_lock l(g_settingsMutex);
        const auto rec = std::find_if(g_records.begin(), g_records.end(), [&](const config::Record& r) { return Named(r, a_section, a_key); });
        if (rec == g_records.end()) return std::nullopt;
        return rec->valueText;
    }
}
