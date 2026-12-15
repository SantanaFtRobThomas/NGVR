// Loading Streamline by hand with manual hooking follows CSAH-VR's src/Features/dlaa/StreamlineBackend.cpp
// (https://github.com/brunocatani/CSAH-VR, GPL-3.0).
#include "Dlss.h"
#include "Config.h"
#include "DlssLogic.h"
#include "ShapeLogic.h"
#include "SubmitQueue.h"
#include "Debug.h"
#include "SkyMotion.h"
#include <chrono>
#include <format>
#include <unordered_map>
#include <vector>

#include <d3d11.h>
#include <dxgi1_4.h>
#undef ERROR

#include <sl.h>
#include <sl_dlss.h>
#include <sl_helpers.h>
#include <sl_matrix_helpers.h>

namespace ngvr::dlss
{
    namespace
    {
        // This mod's own identity for NGX, which asks for one when there's no id from NVIDIA.
        constexpr char kProjectId[] = "a193ff8c-9f86-4479-801d-a2669e4ca551";
        constexpr sl::Feature kFeatures[]{ sl::kFeatureDLSS };

        const char* Name(sl::Result a_r) { return sl::getResultAsStr(a_r); }
        HMODULE g_interposer = nullptr;
        bool g_ready = false;
        bool g_nvidia = false;
        PFun_slInit* g_init = nullptr;
        PFun_slSetD3DDevice* g_setDevice = nullptr;
        PFun_slIsFeatureLoaded* g_isLoaded = nullptr;
        PFun_slIsFeatureSupported* g_isSupported = nullptr;
        PFun_slGetFeatureRequirements* g_requirements = nullptr;
        PFun_slGetFeatureFunction* g_getFunction = nullptr;
        PFun_slUpgradeInterface* g_upgrade = nullptr;
        PFun_slGetNewFrameToken* g_newToken = nullptr;
        PFun_slSetConstants* g_setConstants = nullptr;
        PFun_slSetTagForFrame* g_setTags = nullptr;
        PFun_slEvaluateFeature* g_evaluate = nullptr;
        PFun_slDLSSSetOptions* g_setOptions = nullptr;
        PFun_slDLSSGetOptimalSettings* g_optimal = nullptr;
        float g_minShare[2]{};   // MinDrawnShare: each eye's at rung 0, 0 until its options are set
        // [DLSS] bDynamic: the bias follows the share of each side drawn (FollowRatio), so it's log2 of what's drawn over the output, less
        // 1, at every ratio. A set of the table's biased samplers is made for each twentieth met, and kept.
        struct BiasedEntry { std::size_t index; D3D11_SAMPLER_DESC desc; };   // the table's index and the game's own desc
        std::vector<BiasedEntry> g_biased;
        std::unordered_map<int, std::vector<ID3D11SamplerState*>> g_biasSets;   // by the ratio in twentieths: one for each of g_biased
        int g_biasKey = 20;
        float g_baseBias = 0;
        ID3D11Device* g_biasDevice = nullptr;
        constexpr int kBiasSteps = 20;
        // [Debug] bTraceMotion: the game's motion vectors at five points, each beside what the frame's two camera matrices say that
        // point's move on screen should be, for a far point. prev = cur + mv in texture space is what Streamline wants, so a fit of
        // read against predicted gives the scale [DLSS] fMotionScale needs: 1 is right, -1 is a flipped sign, 0.5 means clip units.
        // a_drawnW, a_drawnH: the top left corner the eye drew ([DLSS] bDynamic, [Debug] iDynamicResTestMode 3), 0 = the whole. The points
        // are the drawn part's, and the prediction is in its UV, as DLSS reads the vectors against its input extent.
        void TraceMotion(ID3D11DeviceContext* a_context, ID3D11Device* a_device, int a_eye, std::uint64_t a_frame, ID3D11Texture2D* a_motion, const sl::float4x4& a_clipToPrev,
            std::uint32_t a_drawnW, std::uint32_t a_drawnH)
        {
            static ID3D11Texture2D* s_staging = nullptr;
            D3D11_TEXTURE2D_DESC d{};
            a_motion->GetDesc(&d);
            if (d.Format != DXGI_FORMAT_R16G16_FLOAT) { REX::WARN("dlss: motion trace: format {} isn't R16G16_FLOAT", static_cast<int>(d.Format)); return; }
            if (!s_staging) {
                auto c = d;
                c.BindFlags = 0; c.MiscFlags = 0; c.Usage = D3D11_USAGE_STAGING; c.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                if (FAILED(a_device->CreateTexture2D(&c, nullptr, &s_staging))) return;
            }
            a_context->CopyResource(s_staging, a_motion);
            D3D11_MAPPED_SUBRESOURCE m{};
            if (FAILED(a_context->Map(s_staging, 0, D3D11_MAP_READ, 0, &m))) return;
            static constexpr float kPoints[][2]{ { 0.5f, 0.5f }, { 0.2f, 0.25f }, { 0.8f, 0.25f }, { 0.2f, 0.45f }, { 0.8f, 0.45f } };
            const float* row = reinterpret_cast<const float*>(a_clipToPrev.row);
            const std::uint32_t w = a_drawnW && a_drawnW <= d.Width ? a_drawnW : d.Width, h = a_drawnH && a_drawnH <= d.Height ? a_drawnH : d.Height;
            for (const auto& p : kPoints) {
                const auto x = static_cast<std::uint32_t>(p[0] * w), y = static_cast<std::uint32_t>(p[1] * h);
                const auto* texel = reinterpret_cast<const std::uint16_t*>(static_cast<const std::uint8_t*>(m.pData) + y * m.RowPitch + x * 4);
                const float readX = shape::HalfToFloat(texel[0]), readY = shape::HalfToFloat(texel[1]);
                const float cx = 2.0f * p[0] - 1.0f, cy = 1.0f - 2.0f * p[1];
                const float px = cx * row[0] + cy * row[4] + row[8] + row[12];
                const float py = cx * row[1] + cy * row[5] + row[9] + row[13];
                const float pw = cx * row[3] + cy * row[7] + row[11] + row[15];
                const float predictX = (px / pw + 1.0f) * 0.5f - p[0], predictY = (1.0f - py / pw) * 0.5f - p[1];
                REX::INFO("dlss: motion e{} f{} at {:.2f},{:.2f} of {}x{} read {:.6f} {:.6f} predict {:.6f} {:.6f}", a_eye, a_frame, p[0], p[1], w, h, readX, readY, predictX, predictY);
            }
            a_context->Unmap(s_staging, 0);
        }

        ID3D11Device* g_device = nullptr;
        bool g_supported = false;
        ID3D11Texture2D* g_output[2]{};
        sl::FrameToken* g_token = nullptr;
        std::uint64_t g_tokenFrame = ~0ull;
        int g_failures = 0;

        sl::DLSSMode ModeFrom(const std::string& a_name)
        {
            if (a_name == "Quality") return sl::DLSSMode::eMaxQuality;
            if (a_name == "Balanced") return sl::DLSSMode::eBalanced;
            if (a_name == "Performance") return sl::DLSSMode::eMaxPerformance;
            if (a_name == "UltraPerformance") return sl::DLSSMode::eUltraPerformance;
            if (a_name != "DLAA") REX::WARN("dlss: [DLSS] sMode={} isn't one I know: using DLAA", a_name);
            return sl::DLSSMode::eDLAA;
        }
        sl::DLSSPreset PresetFrom(const std::string& a_name)
        {
            if (a_name == "E") return sl::DLSSPreset::ePresetE;   // the older, cheaper models: the SDK calls them deprecated, and they cost about half
            if (a_name == "F") return sl::DLSSPreset::ePresetF;
            if (a_name == "J") return sl::DLSSPreset::ePresetJ;
            if (a_name == "K") return sl::DLSSPreset::ePresetK;
            if (a_name == "L") return sl::DLSSPreset::ePresetL;
            if (a_name == "M") return sl::DLSSPreset::ePresetM;
            if (a_name != "Default") REX::WARN("dlss: [DLSS] sPreset={} isn't one I know: using NVIDIA's default", a_name);
            return sl::DLSSPreset::eDefault;
        }
        sl::float4x4 Matrix(const float* a_m)
        {
            sl::float4x4 r{};
            std::memcpy(&r, a_m, sizeof(r));
            return r;
        }

        std::string g_presetNow;   // [Debug] sDlssSwitchTest: the model switched to mid-run; empty = [DLSS] sPreset
        // [DLSS] bDynamic's ladder: rung 0 sMode and sPreset, 1 sDynamicLowModel under fDynamicModelBelow, 2 UltraPerformance's third
        // (bDynamicUltra), 3 Quality at the targets' whole size for a whole-size guard's frames when sMode can't take that size (a live
        // UltraPerformance on larger targets, WholeRung). With bDynamicRungViewports rung 0's eyes are Streamline viewports 0 and 1 and
        // the other rungs' 2 and 3, each its own DLSS, so a switch between rung 0 and another doesn't make one again; between two others
        // it does (their options differ). Streamline allows 4 DLSS viewports: a viewport per rung and eye (6 with the ultra rung) had it
        // warn "Exceeded max number (4) of allowed viewports for DLSS" every frame from the ultra rung's first use, and M's picture came
        // back streaked after it (lad11, batch-1982).
        constexpr int kViewports = 4;
        int         g_rung = 0;
        bool        g_resetNext[2]{};   // the eye's next evaluate on a rung whose history is old
        bool        g_madeOnce[kViewports]{};
        std::uint32_t g_minRender[kViewports][2]{};   // each viewport's least input at its output, as DLSS reports it
        std::uint32_t g_maxRender[kViewports][2]{};   // and the largest
        bool        g_forceOptions[2]{};
        float       g_targetShare = 1.0f;   // TargetShare: set at Init, for the session
        // LatchFrame: what the settings said when last looked at, and what the frames run.
        struct Seen { bool valid = false; std::string mode, preset; float fraction = 0; } g_seen;
        struct Live { std::string mode = "DLAA", preset = "Default"; float share = 1.0f; } g_live;
        int g_sayDrawn = 0;   // evaluates still to log the size drawn, after a change
        int g_watch = 0;      // frames still to log the evaluate's time and the frame's ([Debug] sDlssSwitchTest, a rung switch)

        // The names as fixed strings, for the meter, which keeps them past this frame.
        std::string_view Fixed(std::string_view a_name)
        {
            static constexpr std::string_view kNames[]{ "DLAA", "Quality", "Balanced", "Performance", "UltraPerformance", "Default", "E", "F", "J", "K", "L", "M" };
            for (const auto n : kNames) if (n == a_name) return n;
            return "?";
        }
        // The rung's mode and model ([Debug] sDlssSwitchTest's model over rung 0's).
        std::string_view RungMode()
        {
            if (g_rung == 2) return "UltraPerformance";
            return g_rung == 3 ? std::string_view{ "Quality" } : std::string_view{ g_live.mode };
        }
        std::string_view RungModel()
        {
            const auto& s = GetSettings();
            if (g_rung == 2) return s.dlssDynamicUltraModel;
            if (g_rung == 1) return s.dlssDynamicLowModel;
            return g_presetNow.empty() ? std::string_view{ g_live.preset } : std::string_view{ g_presetNow };
        }
        int Viewport(int a_eye) { return a_eye + (GetSettings().dlssDynamicRungViewports && g_rung > 0 ? 2 : 0); }

        // Asking for the options again each frame is cheap, but Streamline treats a change as a new feature, so ask only on one: a new
        // output size, mode or model on the viewport.
        bool SetOptions(int a_eye, std::uint32_t a_w, std::uint32_t a_h)
        {
            static std::uint32_t s_w[kViewports]{}, s_h[kViewports]{};
            static std::string s_key[kViewports];
            const int vp = Viewport(a_eye);
            const std::string mode{ RungMode() }, presetName{ RungModel() };
            const std::string key = mode + "/" + presetName;
            const bool forced = std::exchange(g_forceOptions[a_eye], false);
            if (s_w[vp] == a_w && s_h[vp] == a_h && s_key[vp] == key && !forced) return true;
            sl::DLSSOptions o{};
            o.mode = ModeFrom(mode);
            o.outputWidth = a_w;
            o.outputHeight = a_h;
            o.colorBuffersHDR = sl::Boolean::eFalse;   // the game's picture is past its tonemap by here
            o.useAutoExposure = sl::Boolean::eFalse;
            o.alphaUpscalingEnabled = sl::Boolean::eFalse;
            const auto preset = PresetFrom(presetName);
            o.dlaaPreset = o.qualityPreset = o.balancedPreset = o.performancePreset = o.ultraPerformancePreset = o.ultraQualityPreset = preset;
            const auto r = g_setOptions(sl::ViewportHandle(static_cast<std::uint32_t>(vp)), o);
            REX::INFO("dlss: options for eye {} (viewport {}, rung {}): {} preset {}, {}x{}: result {} ({})", a_eye, vp, g_rung, mode, presetName, a_w, a_h, static_cast<int>(r), Name(r));
            if (r != sl::Result::eOk) return false;
            s_w[vp] = a_w; s_h[vp] = a_h; s_key[vp] = key;
            // [DLSS] bDynamic: the least input this mode takes at this output, for the controller's floor (MinDrawnShare)
            if (g_optimal) {
                sl::DLSSOptimalSettings out{};
                if (g_optimal(o, out) == sl::Result::eOk && out.renderWidthMin && out.renderHeightMin) {
                    g_minRender[vp][0] = out.renderWidthMin;
                    g_minRender[vp][1] = out.renderHeightMin;
                    g_maxRender[vp][0] = out.renderWidthMax;
                    g_maxRender[vp][1] = out.renderHeightMax;
                    REX::INFO("dlss: viewport {}'s input may run from {}x{} to {}x{} at this output", vp, out.renderWidthMin, out.renderHeightMin, out.renderWidthMax, out.renderHeightMax);
                }
            }
            return true;
        }

        // The GPU's memory in use, MB, for the log as a DLSS is made: 0 when the adapter can't say.
        std::uint64_t VramUsedMb()
        {
            std::uint64_t mb = 0;
            IDXGIDevice* dxgi = nullptr;
            IDXGIAdapter* adapter = nullptr;
            IDXGIAdapter3* adapter3 = nullptr;
            if (g_device && SUCCEEDED(g_device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi))) && SUCCEEDED(dxgi->GetAdapter(&adapter))
                && SUCCEEDED(adapter->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&adapter3)))) {
                DXGI_QUERY_VIDEO_MEMORY_INFO info{};
                if (SUCCEEDED(adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info))) mb = info.CurrentUsage >> 20;
            }
            if (adapter3) adapter3->Release();
            if (adapter) adapter->Release();
            if (dxgi) dxgi->Release();
            return mb;
        }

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
            || !Resolve("slIsFeatureSupported", g_isSupported) || !Resolve("slGetFeatureRequirements", g_requirements) || !Resolve("slGetFeatureFunction", g_getFunction)
            || !Resolve("slUpgradeInterface", g_upgrade) || !Resolve("slGetNewFrameToken", g_newToken) || !Resolve("slSetConstants", g_setConstants)
            || !Resolve("slSetTagForFrame", g_setTags) || !Resolve("slEvaluateFeature", g_evaluate)) return;

        static const std::wstring pluginPath = folder.wstring();
        static const wchar_t* pluginPaths[]{ pluginPath.c_str() };
        sl::Preferences p{};
        p.pathsToPlugins = pluginPaths;
        p.numPathsToPlugins = 1;
        p.pathToLogsAndData = pluginPath.c_str();
        // Manual hooking: Streamline stays out of every D3D call but those we hand it. No update downloads: what's installed is what runs.
        p.flags = sl::PreferenceFlags::eUseManualHooking | sl::PreferenceFlags::eUseFrameBasedResourceTagging;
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
        if (!g_ready) return;
        // The render targets are made before the game hands over its device, and their size depends on whether DLSS will run: so ask now, of the cards there are.
        IDXGIFactory1* factory = nullptr;
        if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory)))) {
            IDXGIAdapter1* adapter = nullptr;
            for (UINT i = 0; factory->EnumAdapters1(i, &adapter) == S_OK; ++i) {
                DXGI_ADAPTER_DESC1 desc{};
                adapter->GetDesc1(&desc);
                adapter->Release();
                if (desc.VendorId == 0x10de) g_nvidia = true;
            }
            factory->Release();
        }
        REX::INFO("dlss: an NVIDIA card is {}", g_nvidia ? "here" : "not here: no upscaling");
        g_ready = g_nvidia;
        if (!g_ready) return;
        g_targetShare = dlss::TargetShare(s.dlssMode, s.dlssRenderFraction, s.dlssRenderFractionMax);
        LatchFrame();
        REX::INFO("dlss: the render targets at {:.3f} of each side of the eye ([DLSS] fRenderFractionMax {:.2f}); sMode, sPreset and fRenderFraction "
                  "change live under that, and the eyes draw a corner of the targets when less", g_targetShare, s.dlssRenderFractionMax);
    }

    float TargetShare() { return g_ready ? g_targetShare : 1.0f; }

    void LatchFrame()
    {
        if (!g_ready) return;
        const auto& s = GetSettings();
        if (g_seen.valid && g_seen.mode == s.dlssMode && g_seen.preset == s.dlssPreset && g_seen.fraction == s.dlssRenderFraction) return;
        const bool first = !g_seen.valid;
        g_seen = { true, s.dlssMode, s.dlssPreset, s.dlssRenderFraction };
        std::string mode = s.dlssMode;
        float share = dlss::FrameShare(mode, s.dlssRenderFraction, g_targetShare);
        if (share <= 0 && !first) {
            REX::WARN("dlss: [DLSS] sMode={} can't run on render targets made at {:.3f} of each side of the eye (it takes from {:.3f}): {} stays; "
                      "a restart with it, or a larger [DLSS] fRenderFractionMax, runs it", mode, g_targetShare, SharesOf(mode).lo, g_live.mode);
            mode = g_live.mode;
            share = dlss::FrameShare(mode, s.dlssRenderFraction, g_targetShare);
        }
        if (share <= 0) share = g_targetShare;
        const float asked = dlss::RenderFraction(mode, s.dlssRenderFraction);
        if (s.dlssRenderFraction > 0 && std::fabs(asked - s.dlssRenderFraction) > 1e-4f)
            REX::WARN("dlss: [DLSS] fRenderFraction {:.3f} is outside what sMode={} takes, so {:.3f}", s.dlssRenderFraction, mode, asked);
        if (asked > share + 1e-4f)
            REX::WARN("dlss: {:.3f} of each side is more than the render targets were made at ({:.3f}): {:.3f}; a restart with it, or [DLSS] "
                      "fRenderFractionMax, makes them larger", asked, g_targetShare, share);
        const bool options = !first && (mode != g_live.mode || s.dlssPreset != g_live.preset);
        g_live = { mode, s.dlssPreset, share };
        if (options) g_forceOptions[0] = g_forceOptions[1] = true;
        g_sayDrawn = 2;
        REX::INFO("dlss: {}sMode={}, model {}, {:.3f} of each side drawn, on render targets made at {:.3f}{}", first ? "" : "now ", mode, s.dlssPreset, share,
            g_targetShare, options ? "; DLSS made again with them (a frame's hitch)" : "");
    }

    float FrameShare() { return g_ready ? g_live.share : 1.0f; }
    std::string_view ModeNow() { return Fixed(RungMode()); }
    std::string_view ModelNow() { return Fixed(RungModel()); }
    std::string_view LiveMode() { return Fixed(g_live.mode); }

    void SetRung(int a_rung)
    {
        a_rung = std::clamp(a_rung, 0, 3);
        if (a_rung == g_rung) return;
        const int was = std::exchange(g_rung, a_rung);
        g_resetNext[0] = g_resetNext[1] = true;
        g_sayDrawn = 2;
        g_watch = 6;   // the switch's frames: a DLSS made, or not
        static int s_said = 0;
        if (s_said++ < 200 || s_said % 50 == 0)
            REX::INFO("dlss: rung {} now, was {}: {} model {}{}", a_rung, was, RungMode(), RungModel(),
                !GetSettings().dlssDynamicRungViewports ? std::string(", DLSS made again")
                : std::format(", viewports {} and {}{}", Viewport(0), Viewport(1), was > 0 && a_rung > 0 ? ", DLSS made again for it" : ""));
    }

    // Not once Evaluate has given up (more than 3 failures): the eyes then go as without DLSS ([Stereo] bDisableTAA), not jittered with nothing
    // to resolve it.
    bool Ready() { return g_supported && g_setOptions && g_failures <= 3; }

    int WholeRung() { return dlss::WholeRung(g_live.mode, g_targetShare); }

    float MinDrawnShare() { return std::max(g_minShare[0], g_minShare[1]); }

    void FollowRatio(float a_ratio)
    {
        if (g_biased.empty() || !g_biasDevice) return;
        const int key = std::clamp(static_cast<int>(std::lround(a_ratio * kBiasSteps)), 1, kBiasSteps);
        if (key == g_biasKey) return;
        auto& set = g_biasSets[key];
        if (set.empty()) {
            const float bias = g_baseBias + std::log2(static_cast<float>(key) / kBiasSteps);
            set.reserve(g_biased.size());
            int failed = 0;
            for (const auto& e : g_biased) {
                auto d = e.desc;
                d.MipLODBias += bias;
                ID3D11SamplerState* now = nullptr;
                if (FAILED(g_biasDevice->CreateSamplerState(&d, &now))) { now = nullptr; ++failed; }
                set.push_back(now);
            }
            REX::INFO("dlss: mip bias {:.2f} made for {:.2f} of each side drawn ({} samplers{})", bias, static_cast<float>(key) / kBiasSteps, set.size(),
                failed ? std::format(", {} failed", failed) : std::string{});
        }
        auto* const flat = &RE::BSGraphics::GetSamplerStateTable()[0][0][0];
        for (std::size_t i = 0; i < g_biased.size(); ++i)
            if (set[i]) flat[g_biased[i].index] = reinterpret_cast<std::remove_reference_t<decltype(flat[0])>>(set[i]);
        g_biasKey = key;
    }

    std::string BoundBias(ID3D11DeviceContext* a_context)
    {
        if (g_biased.empty() || !a_context) return "no biased samplers";
        ID3D11SamplerState* bound[D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT]{};
        a_context->PSGetSamplers(0, D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT, bound);
        int now = 0, other = 0, none = 0, empty = 0;
        const auto& current = g_biasSets[g_biasKey];
        for (auto* b : bound) {
            if (!b) { ++empty; continue; }
            bool inNow = std::find(current.begin(), current.end(), b) != current.end(), inOther = false;
            if (!inNow)
                for (const auto& [k, set] : g_biasSets)
                    if (k != g_biasKey && std::find(set.begin(), set.end(), b) != set.end()) { inOther = true; break; }
            (inNow ? now : inOther ? other : none) += 1;
            b->Release();
        }
        return std::format("the pixel stage's samplers bound: {} at this ratio's bias ({:.2f}), {} at another ratio's, {} not biased, {} slots empty",
            now, g_baseBias + std::log2(static_cast<float>(g_biasKey) / kBiasSteps), other, none, empty);
    }

    namespace
    {
        // DLSS adds up jittered frames into more detail than one frame holds, so textures are sampled a level sharper than the render size
        // alone would pick, DLAA included (dlss::MipBias). The game's samplers live in one table (BSGraphics.h, by address mode, filter and
        // minimum level), so they're remade with the bias.
        void ApplyMipBias(ID3D11Device* a_device)
        {
            const auto& s = GetSettings();
            if (!s.dlssMipBias) return;
            const float bias = dlss::MipBias(TargetShare(), s.dlssMipBiasValue);   // FollowRatio adds the drawn corner's log2
            if (bias == 0) return;
            auto& table = RE::BSGraphics::GetSamplerStateTable();
            auto* const flat = &table[0][0][0];
            int remade = 0, skipped = 0;
            std::vector<ID3D11SamplerState*> whole;
            for (std::size_t i = 0; i < sizeof(table) / sizeof(table[0][0][0]); ++i) {
                auto& entry = flat[i];
                auto* const old = reinterpret_cast<ID3D11SamplerState*>(entry);
                if (!old) continue;
                D3D11_SAMPLER_DESC d{};
                old->GetDesc(&d);
                if (d.Filter == D3D11_FILTER_MIN_MAG_MIP_POINT || d.MaxLOD <= d.MinLOD) { ++skipped; continue; }
                const auto game = d;
                d.MipLODBias += bias;
                ID3D11SamplerState* now = nullptr;
                if (FAILED(a_device->CreateSamplerState(&d, &now)) || !now) { ++skipped; continue; }
                entry = reinterpret_cast<std::remove_reference_t<decltype(entry)>>(now);
                old->Release();
                g_biased.push_back({ i, game });
                whole.push_back(now);
                ++remade;
            }
            g_biasSets[kBiasSteps] = std::move(whole);
            g_baseBias = bias;
            g_biasDevice = a_device;
            REX::INFO("dlss: mip bias {:.2f} on {} samplers, {} left alone", bias, remade, skipped);
        }
    }

    void OnDevice(ID3D11Device* a_device, void** a_swapChain)
    {
        if (!g_ready || !a_device) return;
        g_device = a_device;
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
        g_optimal = optimal;
        g_supported = true;
        void* setOptions = nullptr;
        const auto rso = g_getFunction(sl::kFeatureDLSS, "slDLSSSetOptions", setOptions);
        if (rso == sl::Result::eOk) g_setOptions = reinterpret_cast<PFun_slDLSSSetOptions*>(setOptions);
        // Manual hooking asks for the swap chain to go through Streamline, so that its per-frame work runs at Present.
        if (a_swapChain && *a_swapChain) {
            void* proxy = *a_swapChain;
            const auto ru = g_upgrade(&proxy);
            REX::INFO("dlss: slUpgradeInterface result {} ({}), swap chain {:p} -> {:p}", static_cast<int>(ru), Name(ru), *a_swapChain, proxy);
            if (ru == sl::Result::eOk && proxy) *a_swapChain = proxy;
            else g_supported = false;
        }
        if (g_supported) ApplyMipBias(a_device);
        for (const auto& [mode, name] : { std::pair{ sl::DLSSMode::eDLAA, "DLAA" }, std::pair{ sl::DLSSMode::eMaxQuality, "Quality" }, std::pair{ sl::DLSSMode::eBalanced, "Balanced" }, std::pair{ sl::DLSSMode::eMaxPerformance, "Performance" } }) {
            sl::DLSSOptions o{};
            o.mode = mode;
            o.outputWidth = 2144;
            o.outputHeight = 2337;
            sl::DLSSOptimalSettings out{};
            const auto ro = optimal(o, out);
            REX::INFO("dlss: {} for a 2144x2337 eye: result {} ({}), render {}x{} (a changing render size may run from {}x{} to {}x{})", name, static_cast<int>(ro), Name(ro),
                out.optimalRenderWidth, out.optimalRenderHeight, out.renderWidthMin, out.renderHeightMin, out.renderWidthMax, out.renderHeightMax);
        }
    }

    ID3D11Texture2D* Evaluate(ID3D11DeviceContext* a_context, int a_eye, const EyeFrame& a_f)
    {
        if (!Ready() || a_eye < 0 || a_eye > 1 || !a_f.colour || !a_f.depth || !a_f.motion || !a_f.proj || !a_f.current || !a_f.previous) return nullptr;
        submitq::Direct direct("dlss");   // [Game] iSubmitThread: Streamline reaches DXVK past the context's calls
        D3D11_TEXTURE2D_DESC in{};
        a_f.colour->GetDesc(&in);
        std::uint32_t drawnW = a_f.inputWidth && a_f.inputWidth <= in.Width ? a_f.inputWidth : in.Width;
        std::uint32_t drawnH = a_f.inputHeight && a_f.inputHeight <= in.Height ? a_f.inputHeight : in.Height;
        const auto outW = a_f.outputWidth ? a_f.outputWidth : in.Width, outH = a_f.outputHeight ? a_f.outputHeight : in.Height;
        auto*& out = g_output[a_eye];
        if (out) {
            D3D11_TEXTURE2D_DESC have{};
            out->GetDesc(&have);
            if (have.Width != outW || have.Height != outH || have.Format != in.Format) { out->Release(); out = nullptr; }
        }
        if (!out) {
            D3D11_TEXTURE2D_DESC d = in;
            d.Width = outW; d.Height = outH;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            d.MiscFlags = 0; d.CPUAccessFlags = 0; d.Usage = D3D11_USAGE_DEFAULT; d.SampleDesc = { 1, 0 }; d.MipLevels = 1; d.ArraySize = 1;
            if (FAILED(g_device->CreateTexture2D(&d, nullptr, &out))) { REX::ERROR("dlss: can't make eye {}'s output", a_eye); return nullptr; }
        }
        auto fail = [&](const char* a_what, sl::Result a_r) -> ID3D11Texture2D* {
            if (g_failures++ < 8) REX::ERROR("dlss: {} on eye {}: result {} ({})", a_what, a_eye, static_cast<int>(a_r), Name(a_r));
            if (g_failures == 4) REX::ERROR("dlss: given up after 4 failures; for the rest of the session the eyes are as without DLSS ([Stereo] bDisableTAA: TAA or none), not jittered");
            return nullptr;
        };
        // [Debug] sDlssSwitchTest and fDlssExtentTest: what a model change, or a changing input size, costs the frames around it
        const auto& ts = GetSettings();
        int& s_watch = g_watch;
        static std::size_t s_switchNext = 0;   // the next "SECONDS:PRESET" of the list
        static std::chrono::steady_clock::time_point s_lastEye0{};
        static std::uint64_t s_testFrames = 0;
        static double s_extentMs[2]{}; static int s_extentN[2]{};
        const auto tf0 = std::chrono::steady_clock::now();
        double gapMs = 0;
        if (a_eye == 0) {
            if (s_lastEye0.time_since_epoch().count()) gapMs = std::chrono::duration<double, std::milli>(tf0 - s_lastEye0).count();
            s_lastEye0 = tf0;
            ++s_testFrames;
            if (s_switchNext < ts.dlssSwitchTest.size()) {
                const auto end = std::min(ts.dlssSwitchTest.find(',', s_switchNext), ts.dlssSwitchTest.size());
                const std::string entry = ts.dlssSwitchTest.substr(s_switchNext, end - s_switchNext);
                const auto colon = entry.find(':');
                const float at = colon == std::string::npos ? 0.0f : std::strtof(entry.c_str(), nullptr);
                const float since = DebugSecondsSinceLoad();
                if (colon == std::string::npos) s_switchNext = end + 1;
                else if (since >= at) {
                    s_switchNext = end + 1;
                    g_presetNow = entry.substr(colon + 1);
                    g_forceOptions[0] = g_forceOptions[1] = true;
                    s_watch = 12;
                    REX::INFO("dlss: [Debug] sDlssSwitchTest: the model to {} now, {:.1f} s after the load", g_presetNow, since);
                } else if (since >= at - 0.2f && since > 0.0f && s_watch == 0) s_watch = 14;   // the frames before it
            }
        }
        const bool extentFrame = ts.dlssExtentTest > 0.0f && (s_testFrames & 1);
        const auto to0 = std::chrono::steady_clock::now();
        if (!SetOptions(a_eye, outW, outH)) return fail("options", sl::Result::eErrorInvalidParameter);
        const int vp = Viewport(a_eye);
        if (g_rung < 2 && g_minRender[vp][0] && outW && outH)   // the floor is sMode's, not the ultra rung's or the guard's Quality
            g_minShare[a_eye] = std::max(static_cast<float>(g_minRender[vp][0]) / static_cast<float>(outW), static_cast<float>(g_minRender[vp][1]) / static_cast<float>(outH));
        // An input outside the mode's range fails the evaluate, and four failures end DLSS for the session: a corner a pixel off what the
        // mode takes (UltraPerformance takes one size) is told DLSS as the nearest it takes, within the drawn target.
        if (g_minRender[vp][0] && g_maxRender[vp][0]) {
            const auto keep = [&](std::uint32_t a_v, int a_i, std::uint32_t a_cap) {
                return std::min(std::clamp(a_v, g_minRender[vp][a_i], std::max(g_minRender[vp][a_i], g_maxRender[vp][a_i])), a_cap); };
            const std::uint32_t w = keep(drawnW, 0, in.Width), h = keep(drawnH, 1, in.Height);
            if ((w != drawnW || h != drawnH)) {
                static int s_said = 0;
                if (s_said++ < 6) REX::INFO("dlss: eye {} drew {}x{}, told DLSS {}x{}: {} takes {}x{} to {}x{}", a_eye, drawnW, drawnH, w, h, RungMode(),
                    g_minRender[vp][0], g_minRender[vp][1], g_maxRender[vp][0], g_maxRender[vp][1]);
                drawnW = w; drawnH = h;
            }
        }
        const double optionsMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - to0).count();
        if (g_tokenFrame != a_f.frame || !g_token) {
            const auto index = static_cast<std::uint32_t>(a_f.frame);
            const auto r = g_newToken(g_token, &index);
            if (r != sl::Result::eOk || !g_token) return fail("slGetNewFrameToken", r);
            g_tokenFrame = a_f.frame;
        }
        const sl::ViewportHandle view(static_cast<std::uint32_t>(vp));

        sl::Constants c{};
        c.cameraViewToClip = Matrix(a_f.proj);
        sl::matrixFullInvert(c.clipToCameraView, c.cameraViewToClip);
        const auto current = Matrix(a_f.current);
        const auto previous = Matrix(a_f.previous);
        sl::float4x4 clipToWorld{};
        sl::matrixFullInvert(clipToWorld, current);
        sl::matrixMul(c.clipToPrevClip, clipToWorld, previous);
        sl::matrixFullInvert(c.prevClipToClip, c.clipToPrevClip);
        // [DLSS] bSkyCameraMotion: the sky's pixels given the camera's move before DLSS reads them (SkyMotion.h). Before the trace, so it shows what DLSS gets.
        if (GetSettings().dlssSkyCameraMotion)
            skymotion::Apply(g_device, a_context, a_f.motion, a_f.depth, reinterpret_cast<const float*>(c.clipToPrevClip.row), a_f.inputWidth, a_f.inputHeight, GetSettings().dlssDepthInverted);
        if (GetSettings().traceMotion) TraceMotion(a_context, g_device, a_eye, a_f.frame, a_f.motion, c.clipToPrevClip, a_f.inputWidth, a_f.inputHeight);
        c.jitterOffset = { a_f.jitterX, a_f.jitterY };
        const auto& s = GetSettings();
        c.mvecScale = { s.dlssMotionScaleX, s.dlssMotionScaleY };
        c.cameraPinholeOffset = { 0.0f, 0.0f };
        c.cameraRight = { a_f.camRight[0], a_f.camRight[1], a_f.camRight[2] };
        c.cameraUp = { a_f.camUp[0], a_f.camUp[1], a_f.camUp[2] };
        c.cameraFwd = { a_f.camForward[0], a_f.camForward[1], a_f.camForward[2] };
        c.cameraPos = { a_f.camPos[0], a_f.camPos[1], a_f.camPos[2] };
        c.cameraNear = a_f.nearZ;
        c.cameraFar = a_f.farZ;
        c.cameraFOV = 2.0f * std::atan(1.0f / std::max(a_f.proj[5], 0.001f));
        c.cameraAspectRatio = static_cast<float>(in.Width) / static_cast<float>(in.Height);   // the projection's: a drawn corner's sides aren't scaled alike (0.750 by 0.756)
        c.depthInverted = s.dlssDepthInverted ? sl::Boolean::eTrue : sl::Boolean::eFalse;
        c.cameraMotionIncluded = sl::Boolean::eTrue;   // the game's motion vectors already hold the camera's move
        c.motionVectors3D = sl::Boolean::eFalse;
        c.reset = a_f.reset || std::exchange(g_resetNext[a_eye], false) ? sl::Boolean::eTrue : sl::Boolean::eFalse;   // a rung's history is from when it last ran
        c.orthographicProjection = sl::Boolean::eFalse;
        c.motionVectorsDilated = sl::Boolean::eFalse;
        c.motionVectorsJittered = sl::Boolean::eFalse;
        if (const auto r = g_setConstants(c, *g_token, view); r != sl::Result::eOk) return fail("slSetConstants", r);

        sl::Resource colour(sl::ResourceType::eTex2d, a_f.colour);
        sl::Resource output(sl::ResourceType::eTex2d, out);
        sl::Resource depth(sl::ResourceType::eTex2d, a_f.depth);
        sl::Resource motion(sl::ResourceType::eTex2d, a_f.motion);
        const std::uint32_t inW = extentFrame ? std::max(1u, static_cast<std::uint32_t>(drawnW * ts.dlssExtentTest + 0.5f)) : drawnW;
        const std::uint32_t inH = extentFrame ? std::max(1u, static_cast<std::uint32_t>(drawnH * ts.dlssExtentTest + 0.5f)) : drawnH;
        const sl::Extent extent{ 0, 0, inW, inH };
        if (g_sayDrawn > 0) {
            --g_sayDrawn;
            REX::INFO("dlss: eye {} drew {}x{} of its {}x{} targets, {:.3f} a side of its {}x{} output ({}, model {}, rung {})", a_eye, inW, inH, in.Width, in.Height,
                static_cast<float>(inW) / static_cast<float>(outW), outW, outH, RungMode(), RungModel(), g_rung);
        }
        const sl::Extent outExtent{ 0, 0, outW, outH };
        const sl::ResourceTag tags[]{
            sl::ResourceTag(&colour, sl::kBufferTypeScalingInputColor, sl::ResourceLifecycle::eValidUntilEvaluate, &extent),
            sl::ResourceTag(&output, sl::kBufferTypeScalingOutputColor, sl::ResourceLifecycle::eValidUntilEvaluate, &outExtent),
            sl::ResourceTag(&depth, sl::kBufferTypeDepth, sl::ResourceLifecycle::eValidUntilEvaluate, &extent),
            sl::ResourceTag(&motion, sl::kBufferTypeMotionVectors, sl::ResourceLifecycle::eValidUntilEvaluate, &extent),
        };
        if (const auto r = g_setTags(*g_token, view, tags, static_cast<std::uint32_t>(std::size(tags)), a_context); r != sl::Result::eOk) return fail("slSetTagForFrame", r);

        const sl::BaseStructure* inputs[]{ &view };
        const bool firstUse = !std::exchange(g_madeOnce[vp], true);
        const std::uint64_t vramWas = firstUse ? VramUsedMb() : 0;
        const auto te0 = std::chrono::steady_clock::now();
        const auto r = g_evaluate(sl::kFeatureDLSS, *g_token, inputs, static_cast<std::uint32_t>(std::size(inputs)), a_context);
        const double evalMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - te0).count();
        if (firstUse) REX::INFO("dlss: viewport {}'s first evaluate ({}, model {}): {:.1f} ms; the GPU's memory in use {} MB, was {} MB", vp, RungMode(), RungModel(), evalMs,
            VramUsedMb(), vramWas);
        if (s_watch > 0) {
            REX::INFO("dlss: test frame {} eye {}: options {:.3f} ms, evaluate {:.3f} ms{}", s_testFrames, a_eye, optionsMs, evalMs,
                a_eye == 0 ? std::format(", {:.2f} ms since the last frame's", gapMs) : std::string());
            if (a_eye == 1) --s_watch;
        }
        if (ts.dlssExtentTest > 0.0f) {
            s_extentMs[extentFrame ? 1 : 0] += evalMs; ++s_extentN[extentFrame ? 1 : 0];
            if (a_eye == 1 && s_testFrames % 600 == 0)
                REX::INFO("dlss: [Debug] fDlssExtentTest {:.2f}: the evaluate's mean {:.3f} ms at the whole input ({}x{}), {:.3f} ms at the smaller ({}x{}), over {} and {} calls",
                    ts.dlssExtentTest, s_extentN[0] ? s_extentMs[0] / s_extentN[0] : 0.0, in.Width, in.Height, s_extentN[1] ? s_extentMs[1] / s_extentN[1] : 0.0,
                    std::max(1u, static_cast<std::uint32_t>(in.Width * ts.dlssExtentTest + 0.5f)), std::max(1u, static_cast<std::uint32_t>(in.Height * ts.dlssExtentTest + 0.5f)),
                    s_extentN[0], s_extentN[1]);
        }
        if (r != sl::Result::eOk) return fail("slEvaluateFeature", r);
        return out;
    }
}
