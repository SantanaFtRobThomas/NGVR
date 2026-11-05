// Loading Streamline by hand with manual hooking follows CSAH-VR's src/Features/dlaa/StreamlineBackend.cpp
// (https://github.com/brunocatani/CSAH-VR, GPL-3.0).
#include "Dlss.h"
#include "Config.h"

#include <d3d11.h>
#include <dxgi.h>
#undef ERROR

#include <sl.h>
#include <sl_dlss.h>
#include <sl_helpers.h>

namespace ngvr::dlss
{
    namespace
    {
        // This mod's own identity for NGX, which asks for one when there's no id from NVIDIA.
        constexpr char kProjectId[] = "a193ff8c-9f86-4479-801d-a2669e4ca551";
        constexpr sl::Feature kFeatures[]{ sl::kFeatureDLSS };

        HMODULE g_interposer = nullptr;
        bool g_ready = false;
        PFun_slInit* g_init = nullptr;
        PFun_slSetD3DDevice* g_setDevice = nullptr;
        PFun_slIsFeatureLoaded* g_isLoaded = nullptr;
        PFun_slIsFeatureSupported* g_isSupported = nullptr;
        PFun_slGetFeatureRequirements* g_requirements = nullptr;
        PFun_slGetFeatureFunction* g_getFunction = nullptr;

        void OnStreamlineLog(sl::LogType a_type, const char* a_message)
        {
            if (!a_message) return;
            std::string_view m{ a_message };
            while (!m.empty() && (m.back() == '\n' || m.back() == '\r')) m.remove_suffix(1);
            if (a_type == sl::LogType::eError) REX::ERROR("streamline: {}", m);
            else if (a_type == sl::LogType::eWarn) REX::WARN("streamline: {}", m);
            else REX::INFO("streamline: {}", m);
        }

        std::filesystem::path Folder()
        {
            wchar_t path[MAX_PATH]{};
            HMODULE self = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&OnStreamlineLog), &self);
            GetModuleFileNameW(self, path, MAX_PATH);
            return std::filesystem::path{ path }.parent_path() / GetSettings().dlssFolder;
        }

        template <class Fn>
        bool Resolve(const char* a_name, Fn*& a_out)
        {
            a_out = reinterpret_cast<Fn*>(GetProcAddress(g_interposer, a_name));
            if (!a_out) REX::ERROR("dlss: sl.interposer.dll has no {}", a_name);
            return a_out != nullptr;
        }

        const char* Name(sl::Result a_r) { return sl::getResultAsStr(a_r); }
    }

    void Init()
    {
        const auto& s = GetSettings();
        if (!s.dlss) return;
        const auto folder = Folder();
        std::error_code ec;
        for (const auto* f : { L"sl.interposer.dll", L"sl.common.dll", L"sl.dlss.dll", L"nvngx_dlss.dll" }) {
            if (!std::filesystem::is_regular_file(folder / f, ec)) {
                REX::WARN("dlss: no {} in {}: DLSS stays off (tools/get_streamline.sh installs them)", std::filesystem::path{ f }.string(), folder.string());
                return;
            }
        }
        g_interposer = LoadLibraryExW((folder / L"sl.interposer.dll").c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!g_interposer) { REX::ERROR("dlss: can't load sl.interposer.dll: error {}", GetLastError()); return; }
        if (!Resolve("slInit", g_init) || !Resolve("slSetD3DDevice", g_setDevice) || !Resolve("slIsFeatureLoaded", g_isLoaded)
            || !Resolve("slIsFeatureSupported", g_isSupported) || !Resolve("slGetFeatureRequirements", g_requirements) || !Resolve("slGetFeatureFunction", g_getFunction)) return;

        static const std::wstring pluginPath = folder.wstring();
        static const wchar_t* pluginPaths[]{ pluginPath.c_str() };
        sl::Preferences p{};
        p.pathsToPlugins = pluginPaths;
        p.numPathsToPlugins = 1;
        p.pathToLogsAndData = pluginPath.c_str();
        // Manual hooking: Streamline stays out of every D3D call but those we hand it. No update downloads: what's installed is what runs.
        p.flags = sl::PreferenceFlags::eUseManualHooking | sl::PreferenceFlags::eUseFrameBasedResourceTagging | sl::PreferenceFlags::eDisableCLStateTracking;
        p.featuresToLoad = kFeatures;
        p.numFeaturesToLoad = static_cast<std::uint32_t>(std::size(kFeatures));
        p.logLevel = s.dlssLogLevel >= 2 ? sl::LogLevel::eVerbose : s.dlssLogLevel == 1 ? sl::LogLevel::eDefault : sl::LogLevel::eOff;
        p.logMessageCallback = OnStreamlineLog;
        p.engine = sl::EngineType::eCustom;
        p.engineVersion = "NGVR-0";
        p.projectId = kProjectId;
        p.renderAPI = sl::RenderAPI::eD3D11;
        const auto r = g_init(p, sl::kSDKVersion);
        REX::INFO("dlss: slInit result {} ({})", static_cast<int>(r), Name(r));
        g_ready = r == sl::Result::eOk;
    }

    void OnDevice(ID3D11Device* a_device)
    {
        if (!g_ready || !a_device) return;
        const auto rd = g_setDevice(a_device);
        REX::INFO("dlss: slSetD3DDevice result {} ({})", static_cast<int>(rd), Name(rd));
        if (rd != sl::Result::eOk) return;

        bool loaded = false;
        const auto rl = g_isLoaded(sl::kFeatureDLSS, loaded);
        REX::INFO("dlss: slIsFeatureLoaded result {} ({}), loaded {}", static_cast<int>(rl), Name(rl), loaded);

        IDXGIDevice* dxgi = nullptr;
        IDXGIAdapter* adapter = nullptr;
        DXGI_ADAPTER_DESC desc{};
        if (SUCCEEDED(a_device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi))) && SUCCEEDED(dxgi->GetAdapter(&adapter))) adapter->GetDesc(&desc);
        if (adapter) adapter->Release();
        if (dxgi) dxgi->Release();
        REX::INFO("dlss: adapter vendor {:#x} device {:#x}", desc.VendorId, desc.DeviceId);
        sl::AdapterInfo info{};
        info.deviceLUID = reinterpret_cast<std::uint8_t*>(&desc.AdapterLuid);
        info.deviceLUIDSizeInBytes = sizeof(desc.AdapterLuid);
        const auto rs = g_isSupported(sl::kFeatureDLSS, info);
        REX::INFO("dlss: slIsFeatureSupported result {} ({})", static_cast<int>(rs), Name(rs));

        sl::FeatureRequirements req{};
        const auto rq = g_requirements(sl::kFeatureDLSS, req);
        REX::INFO("dlss: requirements result {} ({}), flags {:#x}, driver detected {}.{} wanted {}.{}", static_cast<int>(rq), Name(rq), static_cast<std::uint32_t>(req.flags),
            req.driverVersionDetected.major, req.driverVersionDetected.minor, req.driverVersionRequired.major, req.driverVersionRequired.minor);
        if (rs != sl::Result::eOk) return;

        void* fn = nullptr;
        const auto rf = g_getFunction(sl::kFeatureDLSS, "slDLSSGetOptimalSettings", fn);
        REX::INFO("dlss: slDLSSGetOptimalSettings lookup result {} ({})", static_cast<int>(rf), Name(rf));
        if (rf != sl::Result::eOk || !fn) return;
        auto* optimal = reinterpret_cast<PFun_slDLSSGetOptimalSettings*>(fn);
        for (const auto& [mode, name] : { std::pair{ sl::DLSSMode::eDLAA, "DLAA" }, std::pair{ sl::DLSSMode::eMaxQuality, "Quality" }, std::pair{ sl::DLSSMode::eBalanced, "Balanced" }, std::pair{ sl::DLSSMode::eMaxPerformance, "Performance" } }) {
            sl::DLSSOptions o{};
            o.mode = mode;
            o.outputWidth = 2144;
            o.outputHeight = 2337;
            sl::DLSSOptimalSettings out{};
            const auto ro = optimal(o, out);
            REX::INFO("dlss: {} for a 2144x2337 eye: result {} ({}), render {}x{}", name, static_cast<int>(ro), Name(ro), out.optimalRenderWidth, out.optimalRenderHeight);
        }
    }
}
