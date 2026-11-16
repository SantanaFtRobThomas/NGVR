#pragma once
// ConfigDev.h - developers' settings: read by the code like any other, at the defaults the code gives them, but not in the shipped
// NGVR.ini. They're in NGVR-dev.ini beside it, with their comments, which tools/devini.py merges into a test run's INI, and they're
// off NGVR's settings menu unless [Menu] bShowDevSettings. A player who adds one to NGVR.ini by hand still gets it. Each is "Section.key"
// as NGVR-dev.ini has it; tests/ConfigTests.cpp checks the list against both files. They go from the code at release.

#include "ConfigLogic.h"
#include <cctype>
#include <cstddef>
#include <string_view>

namespace ngvr::config
{
    inline constexpr std::string_view kDevKeys[] = {
        // NGVR-dev.ini's, in its order: tools/devini.py keys
        "Menu.bShowDevSettings",
        "Debug.iDumpFrame",
        "Debug.bFakeHeadset",
        "Debug.sStartupCommands",
        "Debug.fQuitAfterSeconds",
        "Debug.sLoadedCommands",
        "Debug.iDumpPresented",
        "Debug.fDumpAfterSeconds",
        "Debug.bDumpTargets",
        "Debug.bDumpDepth",
        "Debug.bMarkBackBuffer",
        "Debug.bLogCamera",
        "Debug.bLogConsole",
        "Debug.bLogAim",
        "Debug.bLogListener",
        "Debug.bLogExplosions",
        "Debug.bLogInputEvents",
        "Debug.fDumpEverySeconds",
        "Debug.bTraceTaa",
        "Debug.bTraceMotion",
        "Debug.bTraceStages",
        "Debug.bTraceWaits",
        "Debug.bTraceCull",
        "Debug.bTraceD3dCalls",
        "Debug.bTraceDepth",
        "Debug.sPixelTrace",
        "Debug.bLogNonFinite",
        "Debug.bTraceGpu",
        "Debug.bBorrowShowMask",
        "Debug.bTracePasses",
        "Debug.bLogParticleAxes",
        "Debug.bLogRenderers",
        "Debug.bTraceMenuDisplay",
        "Debug.bTraceUiBinds",
        "Debug.bLogHeadLag",
        "Debug.iTraceAfterPause",
        "Debug.bDumpFirstPersonTree",
        "Debug.bDumpLights",
        "Debug.sLogNodes",
        "Debug.bLogActivate",
        "Debug.bLogImagespace",
        "Debug.bDumpBody",
        "Debug.bLogGrip",
        "Debug.bLogHandDamping",
        "Debug.bDumpHudMovie",
        "Debug.sDumpMenus",
        "Debug.bDumpButtonHints",
        "Debug.sGlyphTest",
        "Debug.sWatchActor",
        "Debug.fFakeYawDegrees",
        "Debug.fFakePitchDegrees",
        "Debug.bSkipCameraUpdatePass",
        "Debug.fFakeLeftStickX",
        "Debug.fFakeLeftStickY",
        "Debug.fFakeRightStickX",
        "Debug.fFakeRightStickY",
        "Debug.iFakeLeftButtons",
        "Debug.iFakeRightButtons",
        "Debug.sFakeInput",
        "Debug.bFakeInputFromStart",
        "Debug.iSoundTest",
        "Debug.bSkipActionEvents",
        "Debug.fDynamicResTest",
        "Debug.iDynamicResTestMode",
        "Debug.bNoTAAAlways",
        "Debug.sSkipStage",
        "Debug.sCullNodes",
        "Debug.fMaskRightEye",
        "Debug.bMaskDepthBounds",
        "Debug.bBorrowAlternate",
        "Debug.bBorrowAoKeepFill",
        "Debug.bAoLeftEyeOnly",
        "Debug.iStartupDelayFrames",
        "Debug.fLoadedDelaySeconds",
        "Debug.sMovieSet",
        "Debug.sTestThrow",
        "Debug.sLaterCommands",
        "Debug.fLaterDelaySeconds",
        "Debug.sTimedCommands",
        "Debug.sTimedSettings",
        "Debug.bSaveTimedSettings",
        "DLSS.iLogLevel",
        "DLSS.iMotionTarget",
        "DLSS.iDepthTarget",
        "DLSS.bDepthInverted",
        "Hands.bLogArms",
        "Hands.bLogShots",
        "Laser.bLog",
        "Quick.bLog",
        "Prompts.bLog",
        "Physics.bLog",
        "Physics.iLogForm",
        "Physics.iLayer",
        "Physics.sCollidesWith",
        "Physics.iWeaponLayer",
        "Physics.sWeaponCollidesWith",
        "Physics.iGunRayLayer",
        "Physics.sGunStopsAt",
        "Reload.bLog",
        "Reload.bLogTree",
        "Reload.sHammerTurn",
        "Scope.bLog",
        "Stealth.bLog",
        "VATS.bLog",
        "Throw.bLog",
        "Grab.bLog",
        "Grab.iLogEveryFrames",
        "Melee.bLog",
        "Melee.iRayLayer",
        "HandHud.bLog",
        "Workshop.bLog",
        "Workshop.fLogItemSeconds",
        "General.bHarnessOnly",
        "Camera.iForwardAxis",
        "Camera.iUpAxis",
        "Camera.iRightAxis",
        "Stereo.bEyesBeforeUI",
        "Stereo.bLockImagespace",
        "Stereo.iWorldTarget",
        "Stereo.iBorrowColourTarget",
        "Stereo.iBorrowHighlightTarget",
        "Stereo.sWindowSizeTargets",
        "Stereo.sUiEyeSizeTargets",
        "Stereo.sWindowSizeDepthTargets",
        "UI.sHudLayers",
        "UI.iModelLayer",
        "UI.iInspectLayer",
        "UI.iMenuLayer",
        "Pipboy.iScreenTarget",
        "Sight.iLayer",
    };

    // Case-blind, as NGVR's reader, with no allocation: Publish asks it of every setting.
    inline bool IsDev(std::string_view a_section, std::string_view a_key)
    {
        const auto same = [](std::string_view a, std::string_view b) {
            if (a.size() != b.size()) return false;
            for (std::size_t i = 0; i < a.size(); ++i)
                if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
            return true;
        };
        for (const auto dev : kDevKeys) {
            const auto dot = dev.rfind('.');   // a section may hold dots (HandHud.Health), a key never does
            if (same(dev.substr(0, dot), a_section) && same(dev.substr(dot + 1), a_key)) return true;
        }
        return false;
    }
}
