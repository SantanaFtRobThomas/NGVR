// main.cpp - NGVR plugin entry: version data for F4SE, initialisation, and the F4SE message listener.
#include "Camera.h"
#include "Config.h"
#include "ShaderPatch.h"
#include "Dlss.h"
#include "ConfigLogic.h"
#include "Debug.h"
#include "GameState.h"
#include "GameSpeed.h"
#include "Headset.h"
#include "Input.h"
#include "Actions.h"
#include "AimBlock.h"
#include "Panel.h"
#include "Hands.h"
#include "RenderTargets.h"
#include "UiSize.h"
#include "Stereo.h"
#include "Melee.h"
#include "SoftBody.h"
#include "Grab.h"
#include "Reload.h"
#include "Physics.h"
#include "Workshop.h"
#include "Markers.h"
#include "QuestMarkers.h"

F4SE_PLUGIN_VERSION = []() noexcept {
    F4SE::PluginVersionData v{};
    v.PluginVersion({ NGVR_VERSION_MAJOR, NGVR_VERSION_MINOR, NGVR_VERSION_PATCH, 0 });
    v.PluginName("NGVR");
    v.AuthorName("NGVR contributors");
    v.UsesAddressLibrary(true);
    v.UsesAddressLibraryNG(true);
    v.IsLayoutDependent(true);
    v.IsLayoutDependentNG(true);
    v.CompatibleVersions({ F4SE::RUNTIME_LATEST });
    return v;
}();

namespace
{
    // [Game] sGameSettings: the game's own INI settings, as name:Section=value separated by commas. Its first letter says its type.
    void ApplyGameSettings()
    {
        std::string_view rest = ngvr::GetSettings().gameSettings;
        while (!rest.empty()) {
            const auto comma = rest.find(',');
            const auto item = ngvr::config::trim(rest.substr(0, comma));
            rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
            const auto eq = item.rfind('=');
            if (item.empty() || eq == std::string_view::npos) continue;
            const auto name = ngvr::config::trim(item.substr(0, eq));
            const auto value = ngvr::config::trim(item.substr(eq + 1));
            auto* setting = RE::GetINISetting(name);
            if (!setting) { REX::WARN("game setting {}: the game has no such setting", name); continue; }
            ngvr::hands::KeepOutOfPrefs(setting);
            float f = 0;
            int i = 0;
            bool ok = false;
            if (name[0] == 'b' && ngvr::config::parseInt(value, i)) { setting->SetBinary(i != 0); ok = true; }
            else if (name[0] == 'f' && ngvr::config::parseFloat(value, f)) { setting->SetFloat(f); ok = true; }
            else if (name[0] == 'i' && ngvr::config::parseInt(value, i)) { setting->SetInt(i); ok = true; }
            else if (name[0] == 'u' && ngvr::config::parseInt(value, i)) { setting->SetUInt(static_cast<std::uint32_t>(i)); ok = true; }
            if (ok) REX::INFO("game setting {} = {}", name, value);
            else REX::WARN("game setting {}: can't set it to '{}'", name, value);
        }
    }

    // [Pipboy] bScreenEffects. bPipboyDisableFX:Pipboy is read as the screen is drawn (re/text.asm 0x140a3dab8): set, the game renders
    // image-space effect 72 instead of 66, EFFECT_PIPBOY_SCREEN (ImageSpaceManager::RenderEffect, 2316595). What 72 draws is unidentified.
    void ApplyPipboyEffects()
    {
        if (ngvr::GetSettings().pipboyScreenEffects) return;
        auto* setting = RE::GetINISetting("bPipboyDisableFX:Pipboy");
        if (!setting) { REX::WARN("pipboy: bPipboyDisableFX:Pipboy not found; [Pipboy] bScreenEffects=0 is ignored"); return; }
        ngvr::hands::KeepOutOfPrefs(setting);
        setting->SetBinary(true);
        REX::INFO("pipboy: its screen effect is off ([Pipboy] bScreenEffects=0)");
    }

    // [UI] bHideCrosshair. The game's own switch, the Display menu's Crosshair: a pref named plain "bCrosshairEnabled", with no section
    // (found by listing INIPrefSettingCollection at load). Off, the HUD draws no crosshair and still shows the loot list and prompts.
    // Cutting the crosshair's rectangle from the overlay ([HandHud]) missed it whenever it moved out of the rectangle read last.
    void ApplyCrosshair()
    {
        if (!ngvr::GetSettings().hideCrosshair) return;
        auto* setting = RE::GetINISetting("bCrosshairEnabled");
        if (!setting) { REX::WARN("crosshair: bCrosshairEnabled not found; [UI] bHideCrosshair is ignored"); return; }
        ngvr::hands::KeepOutOfPrefs(setting);
        setting->SetBinary(false);
        REX::INFO("crosshair: off ([UI] bHideCrosshair)");
    }

    void OnMessage(F4SE::MessagingInterface::Message* a_msg)
    {
        switch (a_msg->type) {
        case F4SE::MessagingInterface::kPostLoad:
            REX::INFO("message: PostLoad (all plugins loaded)");
            break;
        case F4SE::MessagingInterface::kGameDataReady: {
            // First use of Address Library IDs: proves the database loaded and the singletons resolve.
            const auto* main = RE::Main::GetSingleton();
            const auto* cam = RE::PlayerCamera::GetSingleton();
            const auto* rd = RE::BSGraphics::GetRendererData();
            REX::INFO("message: GameDataReady; Main {:p} hwnd {:p}, PlayerCamera {:p}, RendererData {:p} device {:p} swapchain {:p}",
                static_cast<const void*>(main), main ? static_cast<void*>(main->hwnd) : nullptr, static_cast<const void*>(cam),
                static_cast<const void*>(rd), rd ? static_cast<void*>(rd->device) : nullptr, rd ? static_cast<void*>(rd->renderWindow[0].swapChain) : nullptr);
            if (rd) ngvr::dlss::OnDevice(reinterpret_cast<ID3D11Device*>(rd->device), reinterpret_cast<void**>(const_cast<decltype(rd->renderWindow[0].swapChain)*>(&rd->renderWindow[0].swapChain)));
            ApplyGameSettings();
            ApplyPipboyEffects();
            ApplyCrosshair();
            ngvr::hands::OnGameData();
            ngvr::melee::InstallHooks();
            ngvr::softbody::InstallHooks();
            ngvr::physics::InstallHooks();
            ngvr::workshop::OnGameData();
            if (ngvr::GetHeadset()) {
                ngvr::InstallPresentHook();
                ngvr::InstallCameraHook();
                ngvr::markers::Install();
                ngvr::questmarkers::Install();
            }
            break;
        }
        case F4SE::MessagingInterface::kPreSaveGame:
            REX::INFO("message: PreSaveGame");
            ngvr::workshop::OnSaving(true);
            ngvr::grab::OnSaving(true);
            break;
        case F4SE::MessagingInterface::kPostSaveGame:
            REX::INFO("message: PostSaveGame");
            ngvr::workshop::OnSaving(false);
            ngvr::grab::OnSaving(false);
            break;
        case F4SE::MessagingInterface::kPreLoadGame:
            REX::INFO("message: PreLoadGame");
            ngvr::workshop::OnLoadStarting();
            ngvr::g_gameLoading = true;
            ngvr::physics::OnLoadStarting();
            ngvr::grab::OnLoadStarting();
            ngvr::reload::OnLoadStarting();
            ngvr::softbody::OnLoadStarting();
            break;
        case F4SE::MessagingInterface::kPostLoadGame:
            REX::INFO("message: PostLoadGame");
            ngvr::g_gameLoading = false;
            ngvr::physics::OnLoadDone();
            ngvr::grab::OnLoadDone();
            ngvr::reload::OnLoadDone();
            ngvr::DebugGameLoaded();
            if (ngvr::GetSettings().recentreOnLoad) ngvr::RequestRecentre();
            break;
        case F4SE::MessagingInterface::kNewGame:
            REX::INFO("message: NewGame");
            ngvr::g_gameLoading = false;
            ngvr::grab::OnNewGame();
            ngvr::physics::OnLoadDone();
            ngvr::grab::OnLoadDone();
            ngvr::reload::OnLoadDone();
            ngvr::DebugGameLoaded();
            if (ngvr::GetSettings().recentreOnLoad) ngvr::RequestRecentre();
            break;
        default:
            break;
        }
    }
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* a_f4se)
{
    F4SE::Init(a_f4se, { .logName = "NGVR", .trampoline = true, .trampolineSize = 8192 });  // call-site hooks need trampoline space; 14 bytes each, ~80 of them
    REX::INFO("NGVR {} loading; game {} runtime index {}", NGVR_VERSION_STRING,
        REX::FModule::GetExecutingModule().GetFileVersion(), static_cast<int>(REX::FModule::GetRuntimeIndex()));

    const auto& s = ngvr::LoadSettings();
    if (!s.enabled) {
        REX::INFO("[General] bEnabled=0: NGVR does nothing this run");
        return true;
    }
    if (s.harnessOnly) {
        REX::INFO("[General] bHarnessOnly=1: only the test harness this run");
        F4SE::GetMessagingInterface()->RegisterListener([](F4SE::MessagingInterface::Message* a_msg) {
            if (a_msg->type == F4SE::MessagingInterface::kGameDataReady) ngvr::InstallHarnessPresentHook();
        });
        return true;
    }
    F4SE::GetMessagingInterface()->RegisterListener(OnMessage);
    // The headset is opened now, before the renderer exists, so its eye size is known when the render targets are made.
    ngvr::InitHeadset();
    ngvr::dlss::Init();   // Streamline asks to start before the game's D3D calls
    ngvr::shaderpatch::Install();
    ngvr::hands::InstallPrefsGuard();   // before anything changes a game setting
    ngvr::uisize::Install();
    ngvr::InstallRenderTargetHooks();
    ngvr::InstallInputHooks();
    ngvr::aimblock::Install();
    ngvr::actions::Install();
    ngvr::panel::InstallHooks();
    ngvr::hands::InstallHooks();
    ngvr::reload::InstallHooks();
    ngvr::panel::InstallMenuBlurPatch();
    ngvr::InstallGameSpeedPatches();
    ngvr::InstallPhysicsStepPatches();
    ngvr::InstallFractionalStep();
    ngvr::workshop::InstallPatches();
    ngvr::InstallConsoleLog();
    ngvr::InstallListenerLog();
    REX::INFO("NGVR loaded");
    return true;
}
