#include "Config.h"

namespace ngvr
{
    namespace
    {
        Settings                    g_settings;
        std::vector<config::Record> g_records;

        std::filesystem::path IniPath()
        {
            wchar_t buf[REX::W32::MAX_PATH];
            REX::W32::GetModuleFileNameW(REX::W32::GetCurrentModule(), buf, REX::W32::MAX_PATH);
            return std::filesystem::path(buf).replace_extension(L".ini");
        }

        Settings Read(config::Reader& r)
        {
            Settings s;
            s.enabled = r.getBool("General", "bEnabled", s.enabled);
            s.logLevel = r.getInt("General", "iLogLevel", s.logLevel);
            s.vrEnabled = r.getBool("VR", "bEnabled", s.vrEnabled);
            s.backend = r.getString("VR", "sBackend", s.backend);
            s.requireHeadset = r.getBool("VR", "bRequireHeadset", s.requireHeadset);
            s.headTracking = r.getBool("Camera", "bHeadTracking", s.headTracking);
            s.heightFromHeadset = r.getBool("Camera", "bHeightFromHeadset", s.heightFromHeadset);
            s.heightOffset = r.getFloat("Camera", "fHeightOffset", s.heightOffset);
            s.worldScale = r.getFloat("Camera", "fWorldScale", s.worldScale);
            s.cameraForwardAxis = r.getInt("Camera", "iForwardAxis", s.cameraForwardAxis);
            s.cameraUpAxis = r.getInt("Camera", "iUpAxis", s.cameraUpAxis);
            s.cameraRightAxis = r.getInt("Camera", "iRightAxis", s.cameraRightAxis);
            s.eyesBeforeUI = r.getBool("Stereo", "bEyesBeforeUI", s.eyesBeforeUI);
            s.stereo = r.getBool("Stereo", "bStereo", s.stereo);
            s.stereoLockImagespace = r.getBool("Stereo", "bLockImagespace", s.stereoLockImagespace);
            s.worldTarget = r.getInt("Stereo", "iWorldTarget", s.worldTarget);
            s.useEyeFrustum = r.getBool("Stereo", "bUseEyeFrustum", s.useEyeFrustum);
            s.disableTAA = r.getBool("Stereo", "bDisableTAA", s.disableTAA);
            s.precull = r.getInt("Stereo", "iPrecull", s.precull);
            s.eyeOffsetScale = r.getFloat("Stereo", "fEyeOffsetScale", s.eyeOffsetScale);
            s.beginSecondEye = r.getBool("Stereo", "bBeginSecondEye", s.beginSecondEye);
            s.cullPerEye = r.getBool("Stereo", "bCullPerEye", s.cullPerEye);
            s.firstPersonPerEye = r.getBool("Stereo", "bFirstPersonPerEye", s.firstPersonPerEye);
            s.handsEnabled = r.getBool("Hands", "bEnabled", s.handsEnabled);
            s.gripPitch = r.getFloat("Hands", "fGripPitchDegrees", s.gripPitch);
            s.gripYaw = r.getFloat("Hands", "fGripYawDegrees", s.gripYaw);
            s.gripRoll = r.getFloat("Hands", "fGripRollDegrees", s.gripRoll);
            s.gripX = r.getFloat("Hands", "fGripRight", s.gripX);
            s.gripY = r.getFloat("Hands", "fGripUp", s.gripY);
            s.gripZ = r.getFloat("Hands", "fGripBack", s.gripZ);
            s.armScale = r.getFloat("Hands", "fArmScale", s.armScale);
            s.elbowOut = r.getFloat("Hands", "fElbowOut", s.elbowOut);
            s.elbowBack = r.getFloat("Hands", "fElbowBack", s.elbowBack);
            s.elbowDown = r.getFloat("Hands", "fElbowDown", s.elbowDown);
            s.forearmTwist = r.getFloat("Hands", "fForearmTwist", s.forearmTwist);
            s.aimFromMuzzle = r.getBool("Hands", "bAimFromMuzzle", s.aimFromMuzzle);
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
            s.hudInEyes = r.getBool("UI", "bHudInEyes", s.hudInEyes);
            s.hudLayers = intList(r.getString("UI", "sHudLayers", "18"));
            s.freshLayers = r.getBool("UI", "bFreshLayers", s.freshLayers);
            s.noMenuBlur = r.getBool("UI", "bNoMenuBlur", s.noMenuBlur);
            s.noBackdropMenus = r.getString("UI", "sNoBackdropMenus", s.noBackdropMenus);
            s.gameSettings = r.getString("Game", "sGameSettings", s.gameSettings);
            s.positionalTracking = r.getBool("Camera", "bPositionalTracking", s.positionalTracking);
            s.headingFollowsHead = r.getBool("Camera", "bHeadingFollowsHead", s.headingFollowsHead);
            s.recentreOnLoad = r.getBool("Camera", "bRecentreOnLoad", s.recentreOnLoad);
            s.recentreHoldSeconds = r.getFloat("Input", "fRecentreHoldSeconds", s.recentreHoldSeconds);
            s.moveRelativeTo = r.getString("Input", "sMoveRelativeTo", s.moveRelativeTo);
            s.hudScale = r.getFloat("UI", "fHudScale", s.hudScale);
            s.hudOffsetX = r.getFloat("UI", "fHudOffsetX", s.hudOffsetX);
            s.hudOffsetY = r.getFloat("UI", "fHudOffsetY", s.hudOffsetY);
            s.hudDepth = r.getFloat("UI", "fHudDepth", s.hudDepth);
            s.flatOnPanel = r.getBool("UI", "bFlatOnPanel", s.flatOnPanel);
            s.panelWidth = r.getFloat("UI", "fPanelWidth", s.panelWidth);
            s.panelDepth = r.getFloat("UI", "fPanelDepth", s.panelDepth);
            s.panelLift = r.getFloat("UI", "fPanelLift", s.panelLift);
            s.panelAnchor = r.getString("UI", "sPanelAnchor", s.panelAnchor);
            s.menuOnly = r.getBool("UI", "bMenuOnly", s.menuOnly);
            s.menuLayer = r.getInt("UI", "iMenuLayer", s.menuLayer);
            s.pipboyMode = r.getString("Pipboy", "sMode", s.pipboyMode);
            s.pipboyLayout = r.getString("Pipboy", "sProjectedLayout", s.pipboyLayout);
            s.pipboyTop = r.getFloat("Pipboy", "fProjectedTop", s.pipboyTop);
            s.pipboyHeight = r.getFloat("Pipboy", "fProjectedHeight", s.pipboyHeight);
            s.pipboyPassive = r.getString("Pipboy", "sPassiveMenus", s.pipboyPassive);
            s.pipboyTarget = r.getInt("Pipboy", "iScreenTarget", s.pipboyTarget);
            s.pipboyHand = r.getInt("Pipboy", "iHand", s.pipboyHand);
            s.pipboyWidth = r.getFloat("Pipboy", "fWristWidth", s.pipboyWidth);
            s.pipboyOffset[0] = r.getFloat("Pipboy", "fWristX", s.pipboyOffset[0]);
            s.pipboyOffset[1] = r.getFloat("Pipboy", "fWristY", s.pipboyOffset[1]);
            s.pipboyOffset[2] = r.getFloat("Pipboy", "fWristZ", s.pipboyOffset[2]);
            s.pipboyTurn[0] = r.getFloat("Pipboy", "fWristPitch", s.pipboyTurn[0]);
            s.pipboyTurn[1] = r.getFloat("Pipboy", "fWristYaw", s.pipboyTurn[1]);
            s.pipboyTurn[2] = r.getFloat("Pipboy", "fWristRoll", s.pipboyTurn[2]);
            s.laserEnabled = r.getBool("Laser", "bEnabled", s.laserEnabled);
            s.laserHand = r.getInt("Laser", "iHand", s.laserHand);
            s.laserMouseMode = r.getBool("Laser", "bMouseMode", s.laserMouseMode);
            s.laserPitch = r.getFloat("Laser", "fPitchDegrees", s.laserPitch);
            s.laserSmoothing = r.getFloat("Laser", "fSmoothing", s.laserSmoothing);
            s.laserSnapPixels = r.getFloat("Laser", "fSnapPixels", s.laserSnapPixels);
            s.laserClickSlop = r.getFloat("Laser", "fClickSlopPixels", s.laserClickSlop);
            s.laserBeamWidth = r.getFloat("Laser", "fBeamWidth", s.laserBeamWidth);
            s.laserDotSize = r.getFloat("Laser", "fDotSize", s.laserDotSize);
            s.laserMissLength = r.getFloat("Laser", "fMissLength", s.laserMissLength);
            s.laserTapMs = r.getInt("Laser", "iStickTapMs", s.laserTapMs);
            s.laserKeys[0] = r.getString("Laser", "sRightA", s.laserKeys[0]);
            s.laserKeys[1] = r.getString("Laser", "sRightB", s.laserKeys[1]);
            s.laserKeys[2] = r.getString("Laser", "sLeftA", s.laserKeys[2]);
            s.laserKeys[3] = r.getString("Laser", "sLeftB", s.laserKeys[3]);
            s.laserKeys[4] = r.getString("Laser", "sRightMenu", s.laserKeys[4]);
            s.laserKeys[5] = r.getString("Laser", "sLeftMenu", s.laserKeys[5]);
            s.laserGripReplaces = r.getBool("Laser", "bLeftGripReplacesPanel", s.laserGripReplaces);
            s.menuBackdrop = r.getFloat("UI", "fMenuBackdrop", s.menuBackdrop);
            s.laserColor[0] = r.getFloat("Laser", "fRed", s.laserColor[0]);
            s.laserColor[1] = r.getFloat("Laser", "fGreen", s.laserColor[1]);
            s.laserColor[2] = r.getFloat("Laser", "fBlue", s.laserColor[2]);
            s.laserColor[3] = r.getFloat("Laser", "fAlpha", s.laserColor[3]);
            s.worldMenus = r.getString("UI", "sWorldMenus", s.worldMenus);
            s.windowSizeTargets = intList(r.getString("Stereo", "sWindowSizeTargets", "15,16,17,18,63"));
            s.windowSizeDepthTargets = intList(r.getString("Stereo", "sWindowSizeDepthTargets", ""));
            s.inputEnabled = r.getBool("Input", "bEnabled", s.inputEnabled);
            s.stickDeadzone = r.getFloat("Input", "fStickDeadzone", s.stickDeadzone);
            s.snapTurnDegrees = r.getInt("Input", "iSnapTurnDegrees", s.snapTurnDegrees);
            s.snapTurnThreshold = r.getFloat("Input", "fSnapTurnThreshold", s.snapTurnThreshold);
            // VR control -> gamepad button. The order matches Input.cpp's kControls.
            static const char* controls[12]{ "sRightTrigger", "sLeftTrigger", "sRightGrip", "sLeftGrip", "sRightA", "sRightB", "sLeftA", "sLeftB", "sRightStickClick", "sLeftStickClick", "sRightMenu", "sLeftMenu" };
            static const char* defaults[12]{ "RT", "LT", "RB", "LB", "A", "B", "X", "Y", "RS", "LS", "None", "Start" };
            for (int i = 0; i < 12; ++i) s.map[i] = config::lower(r.getString("Input", controls[i], defaults[i]));
            s.mirror = config::lower(r.getString("Window", "sMirror", s.mirror));
            s.untieSpeedFromFPS = r.getBool("Game", "bUntieSpeedFromFPS", s.untieSpeedFromFPS);
            s.physicsStepPerFrame = r.getBool("Game", "bPhysicsStepPerFrame", s.physicsStepPerFrame);
            s.dumpFrame = r.getInt("Debug", "iDumpFrame", s.dumpFrame);
            s.dumpPresented = r.getInt("Debug", "iDumpPresented", s.dumpPresented);
            s.dumpAfterSeconds = r.getFloat("Debug", "fDumpAfterSeconds", s.dumpAfterSeconds);
            s.dumpTargets = r.getBool("Debug", "bDumpTargets", s.dumpTargets);
            s.markBackBuffer = r.getBool("Debug", "bMarkBackBuffer", s.markBackBuffer);
            s.fakeHeadset = r.getBool("Debug", "bFakeHeadset", s.fakeHeadset);
            s.fakeYawDegrees = r.getFloat("Debug", "fFakeYawDegrees", s.fakeYawDegrees);
            s.fakePitchDegrees = r.getFloat("Debug", "fFakePitchDegrees", s.fakePitchDegrees);
            s.skipCameraUpdatePass = r.getBool("Debug", "bSkipCameraUpdatePass", s.skipCameraUpdatePass);
            s.fakeLeftStickX = r.getFloat("Debug", "fFakeLeftStickX", s.fakeLeftStickX);
            s.fakeLeftStickY = r.getFloat("Debug", "fFakeLeftStickY", s.fakeLeftStickY);
            s.fakeRightStickX = r.getFloat("Debug", "fFakeRightStickX", s.fakeRightStickX);
            s.fakeRightStickY = r.getFloat("Debug", "fFakeRightStickY", s.fakeRightStickY);
            s.fakeLeftButtons = r.getInt("Debug", "iFakeLeftButtons", s.fakeLeftButtons);
            s.fakeRightButtons = r.getInt("Debug", "iFakeRightButtons", s.fakeRightButtons);
            s.fakeInput = r.getString("Debug", "sFakeInput", s.fakeInput);
            s.fakeInputFromStart = r.getBool("Debug", "bFakeInputFromStart", s.fakeInputFromStart);
            s.logCamera = r.getBool("Debug", "bLogCamera", s.logCamera);
            s.dumpEverySeconds = r.getFloat("Debug", "fDumpEverySeconds", s.dumpEverySeconds);
            s.noTaaAlways = r.getBool("Debug", "bNoTAAAlways", s.noTaaAlways);
            s.startupCommands = r.getString("Debug", "sStartupCommands", s.startupCommands);
            s.startupDelayFrames = r.getInt("Debug", "iStartupDelayFrames", s.startupDelayFrames);
            s.quitAfterSeconds = r.getFloat("Debug", "fQuitAfterSeconds", s.quitAfterSeconds);
            s.loadedCommands = r.getString("Debug", "sLoadedCommands", s.loadedCommands);
            s.loadedDelaySeconds = r.getFloat("Debug", "fLoadedDelaySeconds", s.loadedDelaySeconds);
            s.dumpFirstPersonTree = r.getBool("Debug", "bDumpFirstPersonTree", s.dumpFirstPersonTree);
            s.dumpHudMovie = r.getBool("Debug", "bDumpHudMovie", s.dumpHudMovie);
            s.watchActor = r.getString("Debug", "sWatchActor", s.watchActor);
            s.laterCommands = r.getString("Debug", "sLaterCommands", s.laterCommands);
            s.laterDelaySeconds = r.getFloat("Debug", "fLaterDelaySeconds", s.laterDelaySeconds);
            return s;
        }
    }

    Settings LoadSettings()
    {
        config::Values values;
        const auto path = IniPath();
        if (std::ifstream in(path, std::ios::binary); in) {
            std::string text((std::istreambuf_iterator<char>(in)), {});
            values.parse(text);
            REX::INFO("config: read {} ({} entries)", path.string(), values.entries.size());
        } else {
            REX::INFO("config: no {} , using defaults", path.string());
        }
        for (const auto& p : values.problems) REX::WARN("config: {}", p);

        config::Reader reader(values);
        g_settings = Read(reader);
        g_records = reader.records();
        for (const auto& rec : g_records) {
            if (rec.parseError)
                REX::WARN("config: [{}] {} = '{}' is not a {}; using {}", rec.section, rec.key, rec.valueText, rec.type, rec.defaultText);
            else
                REX::INFO("config: [{}] {} = {}{}", rec.section, rec.key, rec.valueText, rec.fromFile ? "" : " (default)");
        }
        return g_settings;
    }

    const Settings& GetSettings() { return g_settings; }
    const std::vector<config::Record>& GetSettingRecords() { return g_records; }
}
