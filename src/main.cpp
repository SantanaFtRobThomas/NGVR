// main.cpp - NGVR plugin entry: version data for F4SE, initialisation, and the F4SE message listener.
#include "Camera.h"
#include "Config.h"
#include "Debug.h"
#include "GameSpeed.h"
#include "Headset.h"
#include "Input.h"
#include "Panel.h"
#include "RenderTargets.h"
#include "Stereo.h"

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
            if (ngvr::GetHeadset()) {
                ngvr::InstallPresentHook();
                ngvr::InstallCameraHook();
            }
            break;
        }
        case F4SE::MessagingInterface::kPostLoadGame:
            REX::INFO("message: PostLoadGame");
            ngvr::DebugGameLoaded();
            break;
        case F4SE::MessagingInterface::kNewGame:
            REX::INFO("message: NewGame");
            ngvr::DebugGameLoaded();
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
    F4SE::GetMessagingInterface()->RegisterListener(OnMessage);
    // The headset is opened now, before the renderer exists, so its eye size is known when the render targets are made.
    ngvr::InitHeadset();
    ngvr::InstallRenderTargetHooks();
    ngvr::InstallInputHooks();
    ngvr::panel::InstallHooks();
    ngvr::panel::InstallMenuBlurPatch();
    ngvr::InstallGameSpeedPatches();
    ngvr::InstallPhysicsStepPatches();
    REX::INFO("NGVR loaded");
    return true;
}
