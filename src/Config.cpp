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
            s.hudLayers = intList(r.getString("UI", "sHudLayers", "17,18"));
            s.hudScale = r.getFloat("UI", "fHudScale", s.hudScale);
            s.hudOffsetX = r.getFloat("UI", "fHudOffsetX", s.hudOffsetX);
            s.hudOffsetY = r.getFloat("UI", "fHudOffsetY", s.hudOffsetY);
            s.hudDepth = r.getFloat("UI", "fHudDepth", s.hudDepth);
            s.flatOnPanel = r.getBool("UI", "bFlatOnPanel", s.flatOnPanel);
            s.panelWidth = r.getFloat("UI", "fPanelWidth", s.panelWidth);
            s.panelDepth = r.getFloat("UI", "fPanelDepth", s.panelDepth);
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
            s.noTaaAlways = r.getBool("Debug", "bNoTAAAlways", s.noTaaAlways);
            s.startupCommands = r.getString("Debug", "sStartupCommands", s.startupCommands);
            s.startupDelayFrames = r.getInt("Debug", "iStartupDelayFrames", s.startupDelayFrames);
            s.quitAfterSeconds = r.getFloat("Debug", "fQuitAfterSeconds", s.quitAfterSeconds);
            s.loadedCommands = r.getString("Debug", "sLoadedCommands", s.loadedCommands);
            s.loadedDelaySeconds = r.getFloat("Debug", "fLoadedDelaySeconds", s.loadedDelaySeconds);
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
