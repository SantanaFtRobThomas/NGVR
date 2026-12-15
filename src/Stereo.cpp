#include <cstring>
#include "MenuRef.h"
#include "Forever.h"
#include <functional>
#include <map>
#include <set>
#include <unordered_map>
#include "RE/I/ImageSpaceEffectScalableAmbientObscuranceCS.h"
#include "RE/I/ImageSpaceManager.h"
#include "Stereo.h"
#include "Dlss.h"
#include "GpuTimer.h"
#include "PixelTrace.h"
#include "ShaderPatch.h"
#include "OnePass.h"
#include "ShaderSwap.h"
#include "ThreadTrace.h"
#include "VisQuery.h"
#include "DlssLogic.h"
#include "DynamicResLogic.h"
#include "WaitLogic.h"
#include "PerfMeter.h"
#include "Camera.h"
#include "Body.h"
#include "BoneTree.h"
#include "Hands.h"
#include "Sight.h"
#include "HandHud.h"
#include "Prompts.h"
#include "Subtitles.h"
#include "OffPrompt.h"
#include "PauseEntry.h"
#include "Markers.h"
#include "QuestMarkers.h"
#include "NudgeAxes.h"
#include "Scope.h"
#include "ScopeLogic.h"
#include "Menu.h"
#include "Input.h"
#include "CallSite.h"
#include "OrderedListLogic.h"
#include "Keyboard.h"
#include "Pad.h"
#include "Lockpick.h"
#include "Book.h"
#include "Holotape.h"
#include "TreeGuard.h"
#include "UiLists.h"
#include "Config.h"
#include "Vats.h"
#include "GameSpeed.h"
#include "Debug.h"
#include "Blit.h"
#include "Borrow.h"
#include "AoHands.h"
#include "Foveate.h"
#include "Panel.h"
#include "BodyLogic.h"
#include "RE/I/Interface3D.h"
#include "RE/H/HUDMenu.h"
#include <atomic>
#include "Terminal.h"
#include "Lamp.h"
#include "ArmorSpeed.h"
#include "Headset.h"
#include "MathLogic.h"
#include "UiLogic.h"
#include "RenderTargets.h"
#include "WeaponTest.h"
#include "WetAo.h"
#include "Where.h"
#include "Workshop.h"
#include "SlowWork.h"
#include "SubmitQueue.h"
#include "GameReticle.h"

#include <d3d11.h>
#include <dxgi.h>
#undef ERROR  // wingdi.h defines ERROR, which REX::ERROR is not

namespace ngvr
{
    namespace
    {
        using PresentFn = HRESULT(__stdcall*)(IDXGISwapChain*, UINT, UINT);
        PresentFn        g_presentOld = nullptr;
        ID3D11Device*    g_device = nullptr;
        ID3D11DeviceContext* g_context = nullptr;
        ID3D11Texture2D* g_eye = nullptr;        // a copy of the back buffer, shown to both eyes for now
        UINT             g_eyeW = 0, g_eyeH = 0;
        DXGI_FORMAT      g_eyeFormat = DXGI_FORMAT_UNKNOWN;
        std::uint64_t    g_frames = 0, g_copyFails = 0, g_submitFails = 0;

        // Timing: wall-clock per stage, averaged over the frames between two log lines.
        struct Stat { double sum = 0; std::uint64_t n = 0; void add(double v) { sum += v; ++n; } double avg() { return n ? sum / static_cast<double>(n) : 0; } void reset() { sum = 0; n = 0; } };
        double g_lateWaitMs = 0;   // [VR] bLatePoseWait: this frame's wait at the world's render, added to the present's in g_tWait
        // [VR] bWaitAtGBuffer: this frame's poses were predicted at the world's render (g_predicted), so its wait is owed at the left
        // eye's G-buffer, armed once the scope's render is done (g_waitArmed). g_gBufferWaitHooked: the G-buffer's site is hooked.
        bool g_predicted = false, g_waitArmed = false, g_gBufferWaitHooked = false;
        double g_gBufferWaitMs = 0;   // [VR] bWaitAtGBuffer: this frame's wait at the left eye's G-buffer, out of world L, in g_tLateWait
        Stat   g_tGBufferWait;     // [VR] bWaitAtGBuffer: g_tLateWait's share made at the left eye's G-buffer
        Stat   g_tLateWait;        // [VR] bLatePoseWait: g_tWait's share made at the world's render; the rest is the present's (PostPresentHandoff)
        Stat   g_tToWorld;         // from the end of the present's wait to the world's render: the work bLatePoseWait lets run beside the GPU
        std::chrono::steady_clock::time_point g_waitEnded{};   // the end of the last present's wait
        Stat g_tFrame, g_tWorld0, g_tImage0, g_tWorld1, g_tImage1, g_tWait, g_tPresent, g_tAppGpu;
        // The runtime's own timing of each frame it timed (Headset::LastFrameTiming), each frame number once: the compositor's GPU work
        // shares the card with the game's, so a frame longer than the game's GPU work alone shows where the rest went.
        Stat g_tCompGpu, g_tTotalGpu, g_tSubmit;
        std::uint32_t g_lastTimedFrame = 0, g_timedFrames = 0, g_shownAgain = 0, g_misPresented = 0, g_dropped = 0;
        std::chrono::steady_clock::time_point g_lastPresent{};
        inline double Ms(std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); }

        void CompositeUI(ID3D11Texture2D* a_eye, int a_eyeIndex);
        // A UI layer as the last frame left it, when [UI] bFreshLayers carries the layers from frame to frame.
        std::map<int, ID3D11Texture2D*> g_uiCopy;
        std::map<int, blit::MipCopy> g_uiMips;   // the same with mipmaps, which is what the eyes draw
        double g_secondBeginMs = 0;   // [Debug] bTraceStages: the second eye's DrawWorld::Begin this frame
        std::chrono::steady_clock::time_point g_stageEyeMark{};
        std::uint64_t g_stageEyeDraws = 0;
        void StageEyeEnd(int a_eye);
        std::uint64_t g_drawCalls = 0;
        bool g_censusGBuffer = false;   // [Debug] bShaderCensus: the left eye's G-buffer is being drawn
        void StageFrameDone();
        void WrapInterface3D();
        bool g_uiBindTrace = false;
        int  g_uiBindSlot = -2;          // [Debug] bTraceUiBinds: the render target slot the first bound view is (-1: not a game target)
        // [UI] bInspectNoGameCopy: the other menu's target NGVR draws onto the panel itself (set at Present for the next frame's draws), and
        // whether the menus' layer is bound now; while both, a draw into the layer that reads that target is the game's copy, and skipped.
        std::atomic<ID3D11Texture2D*> g_skipCopyOf{ nullptr };
        bool g_menuLayerBound = false;
        std::uint64_t g_copiesSkipped = 0;
        // [Book] bNoteText: inside the game's interface calls; render target 19 bound there and the draw count then, and NGVR's copy of it
        // as its binding ended, the book menu's movie, a note's text (book::NoteQuad).
        bool g_inInterface = false, g_noteBound = false, g_noteTexOk = false;
        std::uint64_t g_noteBoundAt = 0;
        ID3D11Texture2D* g_noteTex = nullptr;
        int g_noteCopies = 0;
        constexpr int kNoteTarget = 19;   // the book menu's offscreen target, 1024 square (nta7)
        void TraceUiDraw(ID3D11DeviceContext* a_ctx, UINT a_count);
        bool g_layersDumpNow = false;    // this Present dumped the eyes: CarryUiLayers dumps the UI layers too, before it clears them
        // [UI] bMenuTurns: the menus' turns laid over each other since the last Present, in the layer's own format; a turn whose glow went
        // back into the layer, so its picture there is whole; this frame's turns kept so far.
        ID3D11Texture2D* g_turnsTex = nullptr;
        bool g_turnEnded = false;
        int  g_turnsKept = 0;
        void InstallOmSetHook();
        // [Stereo] iWorldTargetOther: while an image-space pass runs, which of iWorldTarget and iWorldTargetOther it last bound to draw
        // into (-1: neither yet). Its last draw goes to the other when a pass runs after the tonemap (the refraction pass, the highlight's
        // outline), and the game shows that one (pixel traces wpt3 to wpt5).
        bool g_worldWatch = false;
        int  g_worldLast = -1;
        void WatchWorldTarget(bool a_on)
        {
            const int other = GetSettings().worldTargetOther;
            g_worldWatch = a_on && other >= 0 && other != GetSettings().worldTarget;
            if (a_on) g_worldLast = -1;
        }
        void NoteWorldTargetBind(ID3D11RenderTargetView* a_rtv)
        {
            auto* const rd = RE::BSGraphics::GetRendererData();
            if (!rd || !a_rtv) return;
            ID3D11Resource* res = nullptr;
            a_rtv->GetResource(&res);
            if (!res) return;
            for (const int slot : { GetSettings().worldTarget, GetSettings().worldTargetOther })
                if (slot >= 0 && slot < 101 && reinterpret_cast<ID3D11Resource*>(rd->renderTargets[slot].texture) == res) g_worldLast = slot;
            res->Release();
        }
        // The target the last image-space pass finished in: iWorldTarget unless iWorldTargetOther was drawn into after it.
        bool ModelMenuOpen(const std::vector<std::string>& a_menus);
        int WorldTargetSlot()
        {
            const auto& s = GetSettings();
            if (g_worldLast < 0) return s.worldTarget;
            // [Stereo] sWorldTargetOnlyMenus: the game draws an inspected item into the other at its flat-screen place.
            if (g_worldLast == s.worldTargetOther && ModelMenuOpen(s.worldTargetOnlyMenus)) return s.worldTarget;
            return g_worldLast;
        }
        void ClearTurns(ID3D11DeviceContext* a_ctx);
        void UiBindTrace(bool a_on);
        ID3D11Texture2D* g_world = nullptr;   // the back buffer right after DrawWorld::Render_PreUI, before the UI
        bool             g_worldValid = false;
        std::atomic<std::uint32_t> g_worldThread{ 0 };

        ID3D11Texture2D* CloneLike(ID3D11Texture2D* a_src, UINT a_bind, D3D11_USAGE a_usage, UINT a_cpu)
        {
            D3D11_TEXTURE2D_DESC d{};
            a_src->GetDesc(&d);
            d.BindFlags = a_bind; d.MiscFlags = 0; d.CPUAccessFlags = a_cpu; d.Usage = a_usage;
            d.SampleDesc = { 1, 0 }; d.MipLevels = 1; d.ArraySize = 1;
            ID3D11Texture2D* t = nullptr;
            if (FAILED(g_device->CreateTexture2D(&d, nullptr, &t))) return nullptr;
            return t;
        }

        // [Debug] bLogNonFinite: the texels of a float colour target that are infinite or not a number, counted, with the box they lie in.
        // One such texel in the scene goes into image-space's blurs and comes out as a black block (play-test item 24's steps, ex9: the
        // tonemap read a nonzero pixel and wrote 0).
        void LogNonFinite(ID3D11Texture2D* a_tex, std::string_view a_what)
        {
            if (!a_tex) return;
            D3D11_TEXTURE2D_DESC d{};
            a_tex->GetDesc(&d);
            const bool f11 = d.Format == DXGI_FORMAT_R11G11B10_FLOAT, f16 = d.Format == DXGI_FORMAT_R16G16B16A16_FLOAT;
            if (!f11 && !f16) { REX::INFO("stereo: non-finite texels in {}: format {} not read", a_what, static_cast<int>(d.Format)); return; }
            auto* staging = CloneLike(a_tex, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ);
            if (!staging) return;
            g_context->CopyResource(staging, a_tex);
            D3D11_MAPPED_SUBRESOURCE m{};
            if (FAILED(g_context->Map(staging, 0, D3D11_MAP_READ, 0, &m))) { staging->Release(); return; }
            std::uint64_t count = 0, negative = 0;
            UINT x0 = d.Width, y0 = d.Height, x1 = 0, y1 = 0;
            for (UINT y = 0; y < d.Height; ++y) {
                const auto* row = static_cast<const std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch;
                for (UINT x = 0; x < d.Width; ++x) {
                    bool bad = false;
                    if (f11) {
                        std::uint32_t v;
                        std::memcpy(&v, row + x * 4, 4);
                        bad = ((v >> 6) & 0x1f) == 0x1f || ((v >> 17) & 0x1f) == 0x1f || ((v >> 27) & 0x1f) == 0x1f;
                    } else {
                        std::uint16_t h[4];
                        std::memcpy(h, row + x * 8, 8);
                        for (int c = 0; c < 3; ++c) { bad |= ((h[c] >> 10) & 0x1f) == 0x1f; if ((h[c] & 0x8000) && (h[c] & 0x7fff)) ++negative; }
                    }
                    if (!bad) continue;
                    ++count;
                    x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y);
                }
            }
            g_context->Unmap(staging, 0);
            staging->Release();
            if (count) REX::INFO("stereo: non-finite texels in {} ({}x{}): {}, from ({} {}) to ({} {}){}", a_what, d.Width, d.Height, count, x0, y0, x1, y1, f16 ? std::format("; negative channels {}", negative) : std::string{});
            else REX::INFO("stereo: non-finite texels in {} ({}x{}): none{}", a_what, d.Width, d.Height, f16 ? std::format("; negative channels {}", negative) : std::string{});
        }

        // Writes an R8G8B8A8/B8G8R8A8 texture as a 24-bit BMP, through a staging copy. For looking at what the headset gets.
        bool DumpBmp(ID3D11Texture2D* a_tex, const std::filesystem::path& a_path, bool a_alphaOnly = false)
        {
            if (!a_tex) return false;
            D3D11_TEXTURE2D_DESC d{};
            a_tex->GetDesc(&d);
            const bool rgba = d.Format == DXGI_FORMAT_R8G8B8A8_UNORM || d.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || d.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS;
            const bool r32 = d.Format == DXGI_FORMAT_R32_FLOAT;
            const bool bgra = d.Format == DXGI_FORMAT_B8G8R8A8_UNORM || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || d.Format == DXGI_FORMAT_B8G8R8A8_TYPELESS;
            const bool f11 = d.Format == DXGI_FORMAT_R11G11B10_FLOAT;
            const bool f16 = d.Format == DXGI_FORMAT_R16G16B16A16_FLOAT;
            const bool rg16f = d.Format == DXGI_FORMAT_R16G16_FLOAT, rg16u = d.Format == DXGI_FORMAT_R16G16_UNORM;   // motion vectors: 0.5 is still, one unit of 1/64 of the screen is full scale
            const bool rg = rg16f || rg16u;
            float rgMin[2]{ 1e9f, 1e9f }, rgMax[2]{ -1e9f, -1e9f }; double rgAbs[2]{};
            if (!rgba && !bgra && !f11 && !f16 && !r32 && !rg) { REX::WARN("stereo: dump: format {} not handled", static_cast<int>(d.Format)); return false; }
            auto* staging = CloneLike(a_tex, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ);
            if (!staging) return false;
            g_context->CopyResource(staging, a_tex);
            D3D11_MAPPED_SUBRESOURCE m{};
            if (FAILED(g_context->Map(staging, 0, D3D11_MAP_READ, 0, &m))) { staging->Release(); return false; }
            const UINT w = d.Width, h = d.Height, rowBytes = (w * 3 + 3) & ~3u;
            std::vector<std::uint8_t> out(54 + rowBytes * h, 0);
            auto put32 = [&](std::size_t at, std::uint32_t v) { for (int i = 0; i < 4; ++i) out[at + i] = static_cast<std::uint8_t>(v >> (8 * i)); };
            out[0] = 'B'; out[1] = 'M'; put32(2, static_cast<std::uint32_t>(out.size())); put32(10, 54); put32(14, 40);
            put32(18, w); put32(22, h); out[26] = 1; out[28] = 24; put32(34, rowBytes * h);
            for (UINT y = 0; y < h; ++y) {
                const auto* src = static_cast<const std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch;
                auto* dst = out.data() + 54 + static_cast<std::size_t>(h - 1 - y) * rowBytes;
                auto to8 = [](float v) { v = v < 0 ? 0 : v > 1 ? 1 : v; return static_cast<std::uint8_t>(v * 255.0f + 0.5f); };
                auto half = [](std::uint16_t h) {
                    const int e = (h >> 10) & 0x1f, f = h & 0x3ff;
                    float v = e == 0 ? std::ldexp(static_cast<float>(f), -24) : e == 31 ? 1e9f : std::ldexp(static_cast<float>(f | 0x400), e - 25);
                    return (h & 0x8000) ? -v : v;
                };
                auto unpackSmall = [](std::uint32_t bits, int mBits) {   // the 11- and 10-bit floats of R11G11B10: 5 exponent bits, no sign
                    const int e = static_cast<int>(bits >> mBits) & 0x1f, m = static_cast<int>(bits) & ((1 << mBits) - 1);
                    return e == 0 ? std::ldexp(static_cast<float>(m), -14 - mBits) : e == 31 ? 1e9f : std::ldexp(static_cast<float>(m | (1 << mBits)), e - 15 - mBits);
                };
                for (UINT x = 0; x < w; ++x, dst += 3) {
                    if ((rgba || bgra) && a_alphaOnly) { dst[0] = dst[1] = dst[2] = src[3]; src += 4; }
                    else if (rgba || bgra) { dst[0] = rgba ? src[2] : src[0]; dst[1] = src[1]; dst[2] = rgba ? src[0] : src[2]; src += 4; }
                    else if (rg) {
                        std::uint16_t v[2]; std::memcpy(v, src, 4); src += 4;
                        const float xy[2]{ rg16f ? half(v[0]) : v[0] / 65535.0f, rg16f ? half(v[1]) : v[1] / 65535.0f };
                        for (int c = 0; c < 2; ++c) { rgMin[c] = std::min(rgMin[c], xy[c]); rgMax[c] = std::max(rgMax[c], xy[c]); rgAbs[c] += std::abs(xy[c]); }
                        dst[2] = to8(0.5f + xy[0] * 32.0f); dst[1] = to8(0.5f + xy[1] * 32.0f); dst[0] = 128;
                    }
                    else if (r32) {
                        float v; std::memcpy(&v, src, 4); src += 4;
                        dst[0] = dst[1] = dst[2] = to8(v);
                    }
                    else if (f11) {
                        std::uint32_t v; std::memcpy(&v, src, 4); src += 4;
                        dst[2] = to8(unpackSmall(v & 0x7ff, 6)); dst[1] = to8(unpackSmall((v >> 11) & 0x7ff, 6)); dst[0] = to8(unpackSmall(v >> 22, 5));
                    } else {
                        std::uint16_t v[4]; std::memcpy(v, src, 8); src += 8;
                        dst[2] = to8(half(v[0])); dst[1] = to8(half(v[1])); dst[0] = to8(half(v[2]));
                    }
                }
            }
            if (rg) REX::INFO("stereo: {}: x {:.5f} to {:.5f}, mean abs {:.6f}; y {:.5f} to {:.5f}, mean abs {:.6f}", a_path.filename().string(), rgMin[0], rgMax[0], rgAbs[0] / (w * h), rgMin[1], rgMax[1], rgAbs[1] / (w * h));
            g_context->Unmap(staging, 0);
            staging->Release();
            std::ofstream f(a_path, std::ios::binary);
            f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
            REX::INFO("stereo: dumped {}x{} to {}", w, h, a_path.string());
            return true;
        }

        std::filesystem::path DumpDir()
        {
            wchar_t buf[1024];
            REX::W32::GetModuleFileNameW(REX::W32::GetCurrentModule(), buf, 1024);
            return std::filesystem::path(buf).parent_path() / L"NGVR-dumps";
        }

        REL::THook<void()>* g_renderHook = nullptr;
        REL::THook<void()>* g_imagespaceHook = nullptr;

        // [Stereo] bWaitForUiJob. The UI's frame job (ID 2227547, 0x140bd54f0) calls UI::ProcessMessages (0x141a80610) at +0x5e, then the
        // menus' advance (0x141a81810) at +0x6a, and ends by signalling an event. The main thread waits for that event (0x140c383a5) just
        // before DrawWorld::Imagespace (0x140c383c2), whose interface renders read VATSMenu's parts for the target highlights
        // (TransferCachedShaderFXQuadsForRenderer) and the menus (UI::CustomRenderHasMenus). The left eye's Imagespace runs inside the
        // world render, before that wait, so it raced the job: VATSMenu's part list was spoilt and its destructor crashed as VATS
        // closed (gvt1b, gvt3a, gvt3b, the user's 2026-11-15). The job holds g_uiJobMutex from the first call to the end of the second;
        // the left eye's pass holds it around its Imagespace. Each side waits a bounded time, so neither can hang the game.
        REL::THook<void(RE::UI*)>* g_uiProcessHook = nullptr;
        REL::THook<void(RE::UI*)>* g_uiAdvanceHook = nullptr;
        std::timed_mutex           g_uiJobMutex;
        thread_local bool          t_uiJobLocked = false;
        std::atomic<bool>          g_uiJobBusy{ false };
        std::atomic<std::uint32_t> g_uiJobStarts{ 0 }, g_uiJobTimeouts{ 0 };
        std::atomic<std::uint32_t> g_leftPassThread{ 0 };   // the thread holding g_uiJobMutex for the left eye's pass: a job run there doesn't lock it again
        std::uint32_t              g_leftOverlaps = 0, g_leftWaits = 0, g_leftTimeouts = 0, g_leftPasses = 0;
        std::atomic<std::uint32_t> g_rightOverlaps{ 0 };   // the game's own pass, after its wait for the job: the control, 0 if the game serialises

        void HookedUiProcessMessages(RE::UI* a_ui)
        {
            if (GetSettings().stereoWaitForUiJob && g_leftPassThread.load(std::memory_order_acquire) != REX::W32::GetCurrentThreadId()) {
                t_uiJobLocked = g_uiJobMutex.try_lock_for(std::chrono::milliseconds(100));
                if (!t_uiJobLocked) g_uiJobTimeouts.fetch_add(1, std::memory_order_relaxed);
            }
            g_uiJobStarts.fetch_add(1, std::memory_order_acq_rel);
            g_uiJobBusy.store(true, std::memory_order_release);
            (*g_uiProcessHook)(a_ui);
        }
        void HookedUiAdvanceMenus(RE::UI* a_ui)
        {
            (*g_uiAdvanceHook)(a_ui);
            g_uiJobBusy.store(false, std::memory_order_release);
            if (t_uiJobLocked) {
                t_uiJobLocked = false;
                g_uiJobMutex.unlock();
            }
        }
        void InstallUiJobHooks()
        {
            static REL::THook<void(RE::UI*)> process{ "UI frame job: ProcessMessages call", REL::ID{ 2227547 }, 0x5e, &HookedUiProcessMessages };
            static REL::THook<void(RE::UI*)> advance{ "UI frame job: menus' advance call", REL::ID{ 2227547 }, 0x6a, &HookedUiAdvanceMenus };
            g_uiProcessHook = &process;
            g_uiAdvanceHook = &advance;
            const bool ok = process.Init() && advance.Init() && process.Enable() && advance.Enable();
            REX::INFO("stereo: the UI's frame job hooked for bWaitForUiJob: {}", ok ? "installed" : "FAILED");
            if (!ok) g_uiProcessHook = g_uiAdvanceHook = nullptr;
        }
        // Around an Imagespace of ours before the game's wait (the left eye's, the scope's): the job's lock taken (bWaitForUiJob), and
        // whether a job ran during the pass counted.
        struct EarlyPassUiGuard
        {
            bool          held = false;
            bool          busyBefore = false;
            std::uint32_t startsBefore = 0;
            EarlyPassUiGuard()
            {
                if (GetSettings().stereoWaitForUiJob && g_uiProcessHook) {
                    held = g_uiJobMutex.try_lock();
                    if (!held) {
                        ++g_leftWaits;
                        held = g_uiJobMutex.try_lock_for(std::chrono::milliseconds(50));
                        if (!held) ++g_leftTimeouts;
                    }
                    if (held) g_leftPassThread.store(REX::W32::GetCurrentThreadId(), std::memory_order_release);
                }
                busyBefore = g_uiJobBusy.load(std::memory_order_acquire);
                startsBefore = g_uiJobStarts.load(std::memory_order_acquire);
            }
            ~EarlyPassUiGuard()
            {
                if (busyBefore || g_uiJobBusy.load(std::memory_order_acquire) || g_uiJobStarts.load(std::memory_order_acquire) != startsBefore) ++g_leftOverlaps;
                if (held) {
                    g_leftPassThread.store(0, std::memory_order_release);
                    g_uiJobMutex.unlock();
                }
                if (++g_leftPasses % 600 == 0 && g_uiProcessHook) {
                    static int s_lines = 0;
                    static std::uint32_t s_last[5]{};
                    const std::uint32_t now[5]{ g_leftOverlaps, g_leftWaits, g_leftTimeouts, g_uiJobTimeouts.load(std::memory_order_relaxed), g_rightOverlaps.load(std::memory_order_relaxed) };
                    if (s_lines == 0 || (s_lines < 40 && !std::equal(now, now + 5, s_last))) {
                        ++s_lines;
                        std::copy_n(now, 5, s_last);
                        REX::INFO("stereo: left image-space passes and the UI's job, {} passes, {} jobs: {} overlapped, {} waited for it, {} gave up waiting; the job gave up waiting {} times; "
                                  "the game's own pass overlapped {} times (bWaitForUiJob {})",
                                  g_leftPasses, g_uiJobStarts.load(std::memory_order_relaxed), now[0], now[1], now[2], now[3], now[4], GetSettings().stereoWaitForUiJob ? 1 : 0);
                    }
                }
            }
        };
        std::uint64_t g_worldFrames = 0;
        int           g_presentsWithoutWorld = 0;   // presents in a row with no world render since the one before ([Stereo] iBlackAfterPresents)
        ID3D11Texture2D* g_post = nullptr;    // the back buffer right after DrawWorld::Imagespace (tonemapped), before the UI
        bool             g_postValid = false;
        ID3D11Texture2D* g_preUi = nullptr;   // [UI] bConsoleNoWorld: the back buffer after the last image-space pass of a world render, before the UI
        bool             g_preUiValid = false;
        std::uint64_t    g_preUiAt = 0;        // the world render it's from

        bool MenuNeedsPanel();
        Frame g_renderFrame;   // the frame this frame's world was drawn from: what's hung on the hands has to match it

        // The finished, tonemapped world of this frame before the HUD: render target [Stereo] iWorldTarget (3 in 1.11.240,
        // R11G11B10_FLOAT, linear) after DrawWorld::Imagespace. The back buffer has the HUD on it by then.
        bool             g_stereoFrame = false;   // this frame is being rendered per eye
        void             LogImagespace(int a_eye);
        std::uint64_t    g_stereoFrames = 0, g_stereoLogged = 0;

        void SetSkyPrevious(RE::NiAVObject* a_object, float a_dx, float a_dy, float a_dz)
        {
            a_object->previousWorld = a_object->world;
            a_object->previousWorld.translate.x += a_dx;
            a_object->previousWorld.translate.y += a_dy;
            a_object->previousWorld.translate.z += a_dz;
            if (auto* const node = a_object->IsNode()) {
                for (auto& child : node->children) { if (child) SetSkyPrevious(child.get(), a_dx, a_dy, a_dz); }
            }
        }

        // ---- what DLSS needs from each eye ------------------------------------------------------------------------
        dlss::Jitter g_eyeJitter[2]{};
        std::uint64_t g_eyeJitterFrame[2]{};
        bool g_boundsThisEye = false; // [Debug] bMaskDepthBounds: the right eye's world, in a window masked with the depth bounds test
        bool g_boundsOn = false;      // the depth bounds test is on now
        bool g_boundsAvailable = false;   // DXVK's extension context was found
        void DepthBounds(bool a_on);
        void DrawScopeOnEye(ID3D11Texture2D* a_eye, int a_eyeIndex);
        void DrawNoteOnEye(ID3D11Texture2D* a_eye, int a_eyeIndex);
        bool g_passHooked = false;    // [Debug] bTracePasses: Dispatch is hooked
        bool g_dispatchHooked = false;   // Dispatch is hooked (bTracePasses or bAoDepthView)
        // [Stereo] bAoDepthView: while the AO's Render runs, its dispatches that read a view of g_aoDepthTex (the game's depth) at slot 0 read
        // g_aoDepthSwap instead; g_aoDepthSwaps counts them.
        bool                      g_aoDepthViewReady = false;
        ID3D11ShaderResourceView* g_aoDepthSwap = nullptr;
        ID3D11Resource*           g_aoDepthTex = nullptr;
        int                       g_aoDepthSwaps = 0;
        bool g_passTrace = false;     // noting each draw and dispatch of the right eye, this frame
        const char* g_passStage = nullptr;   // the stage being drawn, for bTracePasses
        void NotePass(ID3D11DeviceContext* a_ctx, bool a_dispatch);
        void LogPasses();
        UINT g_lastDispatch[3]{};     // the group counts of the dispatch being noted
        bool g_dumpPending = false;   // the dump frame ([Debug] iDumpFrame and the like), from the world render's start to the Present that writes it

        // [Stereo] bFirstPersonHistory. A node's update (NiAVObject::UpdateWorldData, 0x1416c8ac0 in 1.11.240: world at +0x70 copied to
        // previousWorld at +0xc0 first; ROCK's HeldScenePresentationPolicy.h says the same) makes what it was this frame its "last frame".
        // NGVR updates the first person again after the game, two or three times a frame (the skeleton under the head, the hands and gun,
        // the arms on the body), so by the render a moving gun's previousWorld is where it already is: its motion vectors read 0, which
        // DLSS takes for a gun standing still. The still Pip-Boy's read 40 px. So before each eye renders, every node in the first person gets back where
        // it was when that eye last drew it. A node new this frame keeps previousWorld = world: no motion.
        struct NodeHistory { std::unordered_map<const RE::NiAVObject*, RE::NiTransform> last, now; };
        NodeHistory g_fpHistory[2];
        void ForEachNode(RE::NiAVObject* a_object, const std::function<void(RE::NiAVObject*)>& a_fn)
        {
            a_fn(a_object);
            if (auto* const node = a_object->IsNode()) {
                for (auto& child : node->children) { if (child) ForEachNode(child.get(), a_fn); }
            }
        }
        bool SameTransform(const RE::NiTransform& a, const RE::NiTransform& b) { return std::memcmp(&a, &b, sizeof a) == 0; }
        void KeepFirstPersonHistory(int a_eye)
        {
            if (a_eye < 0) { for (auto& h : g_fpHistory) { h.last.clear(); h.now.clear(); } return; }
            auto& h = g_fpHistory[a_eye];
            h.now.clear();
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const fp = player ? player->firstPerson3D.get() : nullptr;
            std::size_t nodes = 0, stale = 0, moved = 0, sinceLeft = 0;
            if (fp) {
                ForEachNode(fp, [&](RE::NiAVObject* a_node) {
                    ++nodes;
                    stale += SameTransform(a_node->previousWorld, a_node->world);
                    if (a_eye == 1) {   // the left eye's of this frame, as it drew them: anything that moves the first person between the eyes
                        const auto left = g_fpHistory[0].last.find(a_node);
                        sinceLeft += left != g_fpHistory[0].last.end() && !SameTransform(left->second, a_node->world);
                    }
                    const auto it = h.last.find(a_node);
                    a_node->previousWorld = it != h.last.end() ? it->second : a_node->world;
                    moved += !SameTransform(a_node->previousWorld, a_node->world);
                    h.now.emplace(a_node, a_node->world);
                });
            }
            std::swap(h.last, h.now);
            static bool s_said = false;
            if (!s_said || (g_dumpPending && GetSettings().dumpDepth)) {
                s_said = true;
                REX::INFO("stereo: eye {}'s first person: {} nodes, {} with previousWorld at where they're drawn, {} moved since the eye last drew them{}", a_eye, nodes, stale, moved,
                    a_eye == 1 ? std::format(", {} moved since the left eye drew them", sinceLeft) : std::string{});
            }
        }

        // The renderer's cache of camera data, the entry for a camera: BSGraphics::State+0x140, 0x250 each, camera at +0x238, jitter flag at +0x240.
        char* CameraEntry(const RE::NiCamera* a_camera, bool a_jitter)
        {
            auto* const state = reinterpret_cast<char*>(RE::BSGraphics::State::GetSingleton());
            auto* const base = *reinterpret_cast<char**>(state + 0x140);
            const auto count = *reinterpret_cast<std::uint32_t*>(state + 0x150);
            for (std::uint32_t i = 0; i < count; ++i) {
                char* const e = base + i * 0x250;
                if (*reinterpret_cast<const RE::NiCamera**>(e + 0x238) == a_camera && *reinterpret_cast<bool*>(e + 0x240) == a_jitter) return e;
            }
            return nullptr;
        }

        // [Debug] iDynamicResTestMode 3: the renderer's own dynamic resolution over both eyes, DLSS taking the corner each eye drew. The
        // ratios as they were, put back once the right eye's picture is upscaled; each eye's viewport as its world render left it.
        struct DynamicFrame
        {
            float         w = 1, h = 1;
            bool          on = false;
            bool          pending = false;
            std::uint32_t drawn[2][2]{};   // each eye's drawn width and height, 0 = the whole target
            bool          viewportSet = false, viewportWas = false;   // [Debug] bDynamicResViewport: told, and as it was
            float         asked = 0;                 // the share of each side asked for this frame
            float         atStart[2][2]{};           // the renderer's ratios as each eye's world began
        } g_dynFrame;
        struct { std::uint32_t w = 0, h = 0; float asked = 0; } g_dynGood[2];   // each eye's last plausible drawn size, and its ask
        int g_dynDiffer = 0;   // frames an eye drew another size than asked, for the log
        // [DLSS] bDynamic's controller (DynamicResLogic.h), and the share of each side the eyes draw this frame through the renderer's dynamic
        // resolution: the controller's, or [Debug] fDynamicResTest in iDynamicResTestMode 3. 0 = the whole target, the renderer left alone.
        dynres::Controller g_dynCtl;
        float g_frameRatio = 0;
        bool g_frameDynamic = false;   // this frame's eyes went through DLSS with the controller on: it's given the frame's time
        bool g_dynTimer = false;       // the GPU timer started for it
        bool g_frameMenuWhole = false;   // [DLSS] sDynamicWholeMenus or bDynamicWholeWithScope: the whole size this frame for that
        // [DLSS] bDynamicFreshUvs. The image-space draws a dynamic resolution's frame through ImageSpaceManager's dynamic screen shape
        // (+0x38), whose texture coordinates FUN_142186110 writes as the render's ratio times 2 (from Render_PreUI at 0x1421f9f3b). The
        // draw uploads them once a frame: it skips while the shape's stamp (+0x174) is the frame counter (ID 2704653; 0x14221f2ca,
        // 0x141821268). So after [Scope] bRender's picture the eyes' tonemap read 0.626 (the scope's 0.313) for 1.074 (ptZ7, ptY7 at
        // 0.40, ptO7 without the scope: batch-1289). The upload writes one of 5 slots of its vertex buffer, one a frame (0x1438e13c4),
        // no-overwrite, so a second this frame would change what the scope's still queued draws read: a discard first leaves them theirs.
        void FreshScreenUvs()
        {
            auto* const ism = RE::ImageSpaceManager::GetSingleton();
            auto* const shape = ism ? ism->dynamicScreenTriShape.get() : nullptr;
            if (!shape || !g_context) return;
            auto* const base = reinterpret_cast<std::uint8_t*>(shape);
            auto* const holder = *reinterpret_cast<std::uint8_t**>(base + 0x190);
            // The game waits on +0x28's event while +0x44 counts a pending creation (0x141821288).
            if (!holder || *reinterpret_cast<std::uint32_t*>(holder + 0x44) > 0) return;
            auto* const buffer = *reinterpret_cast<ID3D11Buffer**>(holder);
            if (!buffer) return;
            D3D11_MAPPED_SUBRESOURCE m{};
            if (FAILED(g_context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
                if (static bool s_said = false; !std::exchange(s_said, true)) REX::WARN("dynamic: the screen shape's vertex buffer didn't map ([DLSS] bDynamicFreshUvs)");
                return;
            }
            g_context->Unmap(buffer, 0);
            static REL::Relocation<std::uint32_t*> frame{ REL::ID(2704653) };
            *reinterpret_cast<std::uint32_t*>(base + 0x174) = *frame - 1;
            if (static bool s_said = false; !std::exchange(s_said, true)) REX::INFO("dynamic: the eyes upload their own screen texture coordinates after the scope's ([DLSS] bDynamicFreshUvs)");
        }
        // The renderer's ratio for this frame's eyes, a share of each side of their targets: [DLSS] bDynamic's, or the share [DLSS] sMode and
        // fRenderFraction ask live under the size the targets were made at (fRenderFractionMax). 0 = their whole size, the game's own path.
        float FrameRatioAndRung(const Settings& a_s, bool a_dlss, bool a_scopeRendered, int& a_rung);
        float FrameRatio(const Settings& a_s, bool a_dlss, bool a_scopeRendered)
        {
            int rung = 0;
            const float r = FrameRatioAndRung(a_s, a_dlss, a_scopeRendered, rung);
            if (a_dlss) dlss::SetRung(rung);
            return r;
        }
        // a_rung: [DLSS] bDynamic's ladder for this frame (dlss::SetRung), 0 unless the controller's share asks for another.
        float FrameRatioAndRung(const Settings& a_s, bool a_dlss, bool a_scopeRendered, int& a_rung)
        {
            g_frameMenuWhole = false;
            a_rung = 0;
            if (!a_dlss) return 0;
            const float top = dlss::TargetShare(), share = dlss::FrameShare();
            // A corner of the targets this frame, unless one of these below takes it to their whole size.
            const bool corner = a_s.dlssDynamic || a_s.dynamicResTestMode == 3 || share < top - 1e-4f;
            // A guard below draws the targets' whole size, at the frame's mode where it takes that, else at Quality's rung (a live
            // UltraPerformance on larger targets). No mode takes targets under half the eye: the corner stays then.
            const int wholeRung = corner ? dlss::WholeRung() : 0;
            if (corner && wholeRung < 0)
                if (static bool s_said = false; !std::exchange(s_said, true))
                    REX::WARN("dynamic: no DLSS mode takes the targets' whole size ({:.3f} of the eye) with {}: the whole size for [DLSS] sDynamicWholeMenus, "
                              "bDynamicWholeWithScope and [Stereo] bBorrowRightEye waits for a mode that does", top, dlss::ModeNow());
            const bool guarded = corner && wholeRung >= 0;
            const auto ratioFor = [&](float a_share) {   // the renderer's ratio drawing that share of the eye, in whole pixels
                std::uint32_t ew = 0, eh = 0, tw = 0, th = 0;
                EyeOutputSize(ew, eh);
                EyeTargetSize(tw, th);
                const float r = tw && ew ? dlss::CornerRatio(a_share, ew, eh, tw, th) : a_share / top;
                return r < 0.9999f ? std::min(r, 1.0f) : 0.0f;
            };
            // [DLSS] sDynamicWholeMenus: a container's item drew small in the top left of its menu under the dynamic viewport (ctH0,
            // ctN1, ctN4, ctN5; ctH1 with the list, as at the whole size), and the Pip-Boy INV's (piH1; piD1 with it). The whole size
            // while one's open.
            if (guarded && ModelMenuOpen(a_s.dlssDynamicWholeMenus)) {
                if (static bool s_said = false; !std::exchange(s_said, true)) REX::INFO("dynamic: the whole size while a menu in [DLSS] sDynamicWholeMenus is open");
                g_frameMenuWhole = true;
                a_rung = wholeRung;
                return 0;
            }
            // [DLSS] bDynamicWholeWithScope: [Scope] bRender's picture renders first in the frame at its own ratio, and eyes drawn at a
            // ratio after it came out zoomed into their top left by their ratio over the scope's (scH1, scH3, scR1, scR3: batches 1212
            // to 1215), whatever theirs. Not in the renderer's state, the world camera or the render target manager (batches 1216, 1217).
            if (guarded && a_scopeRendered && a_s.dlssDynamicWholeWithScope) {
                if (static bool s_said = false; !std::exchange(s_said, true)) REX::INFO("dynamic: the whole size while a scope's picture renders ([DLSS] bDynamicWholeWithScope)");
                g_frameMenuWhole = true;
                a_rung = wholeRung;
                return 0;
            }
            if (guarded && a_s.borrowRightEye) {   // borrowing sizes by the whole target
                static bool s_said = false;
                if (!std::exchange(s_said, true)) REX::WARN("dynamic: the eyes draw their targets' whole size ({:.3f} of the eye) while [Stereo] bBorrowRightEye is on: "
                    "[DLSS] bDynamic, and an sMode or fRenderFraction asking less than the targets, wait for it", top);
                a_rung = wholeRung;
                return 0;
            }
            if (a_s.dlssDynamic) {   // the controller's ratio is a share of what sMode and fRenderFraction ask
                const float asked = std::max(share, 1e-3f);
                const std::string_view mode = dlss::LiveMode();
                static float s_asked = 0;
                static std::string_view s_mode;
                const bool newShare = std::exchange(s_asked, asked) != asked, newMode = std::exchange(s_mode, mode) != mode;
                const bool newAsk = newShare || newMode;    // sMode or fRenderFraction changed live (Quality to DLAA asks the same share)
                const bool wasUltra = g_dynCtl.AtUltra();   // on the last ask's tuning
                // The floor: the mode's own least share as well as DLSS's last report of it, which a new mode's evaluate gives a frame late
                // and the ultra rung's never (Quality to DLAA there kept Quality's half, and its third).
                g_dynCtl.t.floor = std::max(a_s.dlssDynamicMin, std::max(dlss::MinDrawnShare(), dlss::SharesOf(mode).lo) / asked);
                // [DLSS] bDynamicUltra: UltraPerformance's third, a rung under the floor
                g_dynCtl.t.ultra = a_s.dlssDynamicUltra && asked > 0.34f ? (1.0f / 3.0f) / asked : 0.0f;
                // [DLSS] fDynamicModelBelow: sDynamicLowModel under it
                g_dynCtl.t.modelBelow = a_s.dlssDynamicModelBelow > 0 ? a_s.dlssDynamicModelBelow / asked : 0.0f;
                if (newAsk) g_dynCtl.NewAsk(wasUltra);
                g_dynCtl.Fit();
                a_rung = g_dynCtl.Rung();
                return ratioFor(g_dynCtl.ratio * asked);
            }
            if (a_s.dynamicResTest > 0 && a_s.dynamicResTestMode == 3) return a_s.dynamicResTest;
            return share < top - 1e-4f ? ratioFor(share) : 0;
        }
        const char* StepName(dynres::Step a_step)
        {
            switch (a_step) {
            case dynres::Step::kDown: return "down";
            case dynres::Step::kUp: return "up";
            case dynres::Step::kKept: return "the descent ends at the highest ratio within 1% of its shortest frames";
            case dynres::Step::kUndone: return "the descent undone, the frames not the GPU's";
            case dynres::Step::kProbe: return "a step up to see";
            case dynres::Step::kProbeBack: return "the step up made the frames longer: back";
            default: return "";
            }
        }
        // Once a frame at its present, for a frame the controller ran in.
        void DynamicStep(double a_frameMs, Headset* a_hs)
        {
            const auto& s = GetSettings();
            const float hz = a_hs && a_hs->RefreshHz() > 1.0f ? a_hs->RefreshHz() : 72.0f;   // none reported: the Quest's least
            const float period = 1000.0f / hz;
            if (static bool s_said = false; !std::exchange(s_said, true))
                REX::INFO("dynamic: [DLSS] bDynamic runs: the headset's period {:.2f} ms ({:.0f} Hz{}), so a frame is late past {:.2f} ms; sMode={}, the floor {:.3f} of the {:.3f} "
                          "it asks, a side ([DLSS] fDynamicMin {:.2f}, the mode's least input {:.3f} of the eye)",
                    period, hz, a_hs && a_hs->RefreshHz() > 1.0f ? "" : ", none reported", period * 1.05f, dlss::ModeNow(), g_dynCtl.t.floor, dlss::FrameShare(), s.dlssDynamicMin,
                    dlss::MinDrawnShare());
            auto& t = g_dynCtl.t;
            t.step = s.dlssDynamicStep;
            t.window = s.dlssDynamicWindow;
            t.lateShare = s.dlssDynamicLateShare;
            t.downShare = s.dlssDynamicDownShare;
            t.upShare = s.dlssDynamicUpShare;
            t.holdFrames = static_cast<int>(s.dlssDynamicHoldSeconds * hz);
            const float was = g_dynCtl.ratio;
            const auto step = g_dynCtl.Add(static_cast<float>(a_frameMs), gputimer::TakeSpanMs(), period);
            if (step == dynres::Step::kNone) return;
            static int s_logged = 0;
            if (s_logged++ < 200 || s_logged % 100 == 0)
                REX::INFO("dynamic: {:.2f} a side, was {:.2f} ({}): {} of {} frames late, {:.2f} ms a frame, the GPU's span {:.2f} ms, the headset's period {:.2f} ms",
                    g_dynCtl.ratio, was, StepName(step), g_dynCtl.windowLate, g_dynCtl.windowFrames, g_dynCtl.windowMean, g_dynCtl.windowGpu, period);
        }
        // [VR] bWaitWhenLate: whether this frame's wait is made at the left eye's G-buffer (WaitLogic.h), judged at each present
        waitlogic::Governor g_waitGov;
        bool g_frameWaitJudged = false;   // this frame drew the world with the governor deciding its wait: it's given the frame's time
        int  g_waitPresentsAway = 0;     // presents since the governor's last frame: a load's run of them is a new place
        // [PerfMeter]: this frame drew the world in stereo, and where its pose wait was made (0 none, 1 the world's render, 2 the G-buffer)
        bool   g_meterWorld = false;
        int    g_meterWait = 0;
        double g_meterWaitMs = 0;   // the render thread's waits for the headset this frame
        struct WaitTally { int frames = 0, on = 0, ons = 0, probes = 0, held = 0; } g_waitTally;
        const char* WaitStepName(waitlogic::Step a_step)
        {
            switch (a_step) {
            case waitlogic::Step::kOn: return "the frames ran late with it at the world's render: the wait at the left eye's G-buffer";
            case waitlogic::Step::kProbe: return "tried at the world's render again";
            case waitlogic::Step::kProbeLate: return "the try ran late: back to the G-buffer";
            case waitlogic::Step::kProbeHeld: return "the try held the headset's rate: kept at the world's render";
            default: return "";
            }
        }
        // Once a frame at its present, for a frame the governor decided.
        void WaitStep(double a_frameMs, Headset* a_hs)
        {
            const auto& s = GetSettings();
            const float hz = a_hs && a_hs->RefreshHz() > 1.0f ? a_hs->RefreshHz() : 72.0f;
            const float period = 1000.0f / hz;
            auto& t = g_waitGov.t;
            t.lateShare = s.waitLateShare;
            t.firstProbeSeconds = s.waitFirstProbeSeconds;
            t.maxProbeSeconds = s.waitMaxProbeSeconds;
            if (static bool s_said = false; !std::exchange(s_said, true))
                REX::INFO("wait: [VR] bWaitWhenLate runs: the headset's period {:.2f} ms ({:.0f} Hz), so {} frames a mean over {:.2f} ms are late; "
                    "the wait at the world's render to start with", period, hz, t.window, period * (1.0f + t.lateShare));
            auto& n = g_waitTally;
            ++n.frames;
            if (g_waitGov.on) ++n.on;
            const auto step = g_waitGov.Add(static_cast<float>(a_frameMs), period);
            if (step == waitlogic::Step::kOn) ++n.ons;
            if (step == waitlogic::Step::kProbe) ++n.probes;
            if (step == waitlogic::Step::kProbeHeld) ++n.held;
            if (step != waitlogic::Step::kNone) {
                static int s_logged = 0;
                if (s_logged++ < 200 || s_logged % 100 == 0)
                    REX::INFO("wait: {}{}", WaitStepName(step), step == waitlogic::Step::kProbe ? std::format(" (after {:.0f} s at the G-buffer)", g_waitGov.probeSeconds)
                        : step == waitlogic::Step::kProbeHeld ? std::format(" (the frames {:.2f} ms)", g_waitGov.lastMean)
                        : std::format(" (the frames {:.2f} ms; the next try in {:.0f} s)", g_waitGov.lastMean, g_waitGov.probeSeconds));
            }
            if (n.frames >= 3600) {
                REX::INFO("wait: of {} frames, {} waited at the left eye's G-buffer ([VR] bWaitWhenLate); moved there {} times, tried at the world's render {} times, {} held",
                    n.frames, n.on, n.ons, n.probes, n.held);
                n = {};
            }
        }
        bool DynamicBothEyes(const Settings&, bool a_dlss) { return a_dlss && g_frameRatio > 0; }
        std::uint32_t DynamicSide(const Settings& a_s, bool a_dlss, std::uint32_t a_side)
        {
            return DynamicBothEyes(a_s, a_dlss) ? std::max(1u, static_cast<std::uint32_t>(a_side * g_frameRatio + 0.5f)) : a_side;
        }
        ID3D11Texture2D* MainDepthTexture();
        void NoteEyeDrawn(int a_eye)
        {
            g_dynFrame.drawn[a_eye][0] = g_dynFrame.drawn[a_eye][1] = 0;
            if (!g_dynFrame.pending || !g_context) return;
            D3D11_VIEWPORT vp{};
            UINT n = 1;
            g_context->RSGetViewports(&n, &vp);
            if (n != 1 || vp.Width < 1 || vp.Height < 1) return;
            // the pixels whose middles are inside: a viewport 639.74 wide covers 640, 644.48 high 644
            g_dynFrame.drawn[a_eye][0] = static_cast<std::uint32_t>(std::lround(vp.TopLeftX + vp.Width) - std::lround(vp.TopLeftX));
            g_dynFrame.drawn[a_eye][1] = static_cast<std::uint32_t>(std::lround(vp.TopLeftY + vp.Height) - std::lround(vp.TopLeftY));
            // Another size than asked (seen at the fake head's steps, mvH0: 1105x1205 for 1049x1143): logged with the renderer's ratios.
            if (auto* const main = MainDepthTexture(); main && g_dynFrame.asked > 0) {
                D3D11_TEXTURE2D_DESC d{};
                main->GetDesc(&d);
                const long askedW = std::lround(g_dynFrame.asked * static_cast<float>(d.Width)), askedH = std::lround(g_dynFrame.asked * static_cast<float>(d.Height));
                // [DLSS] bDynamicDrawnFallback: a viewport well under the ask is a later pass's, not the world's: about 3 s after a load,
                // now and then, 16x1 for 17 frames and each evaluate failed (piH0, batch-1219). The last good size at this ask.
                auto& good = g_dynGood[a_eye];
                const bool under = static_cast<double>(g_dynFrame.drawn[a_eye][0]) < 0.9 * askedW || static_cast<double>(g_dynFrame.drawn[a_eye][1]) < 0.9 * askedH;
                if (under && GetSettings().dlssDynamicDrawnFallback) {
                    const bool same = good.asked == g_dynFrame.asked && good.w > 0;
                    static int s_warned = 0;
                    if (s_warned++ < 20 || s_warned % 500 == 0)
                        REX::WARN("dynres: eye {}'s viewport after its world was {}x{}, under the {}x{} asked ({} such): DLSS takes {} ([DLSS] bDynamicDrawnFallback)",
                            a_eye, g_dynFrame.drawn[a_eye][0], g_dynFrame.drawn[a_eye][1], askedW, askedH, s_warned, same ? "the last good size" : "the asked size");
                    g_dynFrame.drawn[a_eye][0] = same ? good.w : static_cast<std::uint32_t>(askedW);
                    g_dynFrame.drawn[a_eye][1] = same ? good.h : static_cast<std::uint32_t>(askedH);
                } else if (!under) {
                    good = { g_dynFrame.drawn[a_eye][0], g_dynFrame.drawn[a_eye][1], g_dynFrame.asked };
                }
                if (std::labs(static_cast<long>(g_dynFrame.drawn[a_eye][0]) - askedW) > 1 || std::labs(static_cast<long>(g_dynFrame.drawn[a_eye][1]) - askedH) > 1) {
                    auto* const rtm = RE::BSGraphics::RenderTargetManager::GetSingleton();
                    if (++g_dynDiffer <= 40 || g_dynDiffer % 100 == 0)
                        REX::INFO("dynres: eye {} drew {}x{}, asked {}x{} ({:.3f} a side; {} such eyes): the renderer's ratio {:.3f} x {:.3f} as it began, {:.3f} x {:.3f} now, activated {}",
                            a_eye, g_dynFrame.drawn[a_eye][0], g_dynFrame.drawn[a_eye][1], askedW, askedH, g_dynFrame.asked, g_dynDiffer,
                            g_dynFrame.atStart[a_eye][0], g_dynFrame.atStart[a_eye][1], rtm ? rtm->GetDynamicWidthRatio() : -1.0f, rtm ? rtm->GetDynamicHeightRatio() : -1.0f,
                            rtm && rtm->IsDynamicResolutionCurrentlyActivated());
                }
            }
            static int s_logged = 0;
            if (s_logged++ < 4 || g_dumpPending)
                REX::INFO("dynres: eye {}'s world drew {}x{} at {},{}; {}", a_eye, vp.Width, vp.Height, vp.TopLeftX, vp.TopLeftY, dlss::BoundBias(g_context));
        }
        // Before each eye's world render in mode 3: the renderer's state as the eye starts (logged for the first frames), and with
        // [Debug] bDynamicResViewport its dynamic viewport made the default.
        void PrepareDynamicEye(const Settings& a_s, int a_eye)
        {
            if (!g_dynFrame.pending) return;
            auto* const rtm = RE::BSGraphics::RenderTargetManager::GetSingleton();
            if (!rtm) return;
            g_dynFrame.atStart[a_eye][0] = rtm->GetDynamicWidthRatio();
            g_dynFrame.atStart[a_eye][1] = rtm->GetDynamicHeightRatio();
            static int s_logged[2]{};
            if (s_logged[a_eye]++ < 4)
                REX::INFO("dynres: before eye {}'s world: ratio {:.3f} x {:.3f}, activated {}, the dynamic viewport the default {}{}", a_eye,
                    rtm->GetDynamicWidthRatio(), rtm->GetDynamicHeightRatio(), rtm->IsDynamicResolutionCurrentlyActivated(),
                    rtm->IsUsingDynamicResolutionViewportAsDefaultViewport(), a_s.dynamicResViewport ? " (made so, [Debug] bDynamicResViewport)" : "");
            if (!a_s.dynamicResViewport) return;
            if (!std::exchange(g_dynFrame.viewportSet, true)) g_dynFrame.viewportWas = rtm->IsUsingDynamicResolutionViewportAsDefaultViewport();
            rtm->SetUseDynamicResolutionViewportAsDefaultViewport(true);
        }
        void RestoreDynamicFrame()
        {
            if (!std::exchange(g_dynFrame.pending, false)) return;
            foveate::SetDrawn(1, 1);
            auto* const rtm = RE::BSGraphics::RenderTargetManager::GetSingleton();
            if (!rtm) return;
            rtm->SetDynamicResolutionState(g_dynFrame.w, g_dynFrame.h, g_dynFrame.on);
            if (std::exchange(g_dynFrame.viewportSet, false)) rtm->SetUseDynamicResolutionViewportAsDefaultViewport(g_dynFrame.viewportWas);
        }

        // The sample's place in the pixel for this eye's next frame, into the renderer's state: FUN_14182d750 adds it to the projection.
        void SetEyeJitter(int a_eye, std::uint32_t a_width, std::uint32_t a_height)
        {
            const auto j = dlss::JitterFor(g_eyeJitterFrame[a_eye]++, static_cast<std::uint32_t>(std::max(0, GetSettings().dlssJitterPhases)), a_width, a_height);
            g_eyeJitter[a_eye] = j;
            auto* const gfx = RE::BSGraphics::State::GetSingleton();
            gfx->offsetX = j.clipX;
            gfx->offsetY = j.clipY;
        }

        bool ReadDepth(ID3D11Texture2D* a_tex, std::vector<float>& a_out, D3D11_TEXTURE2D_DESC& a_desc);
        ID3D11Texture2D* KeptDepthForDlss(int a_eye);

        // [Debug] bDumpDepth at the dump frame: what a depth texture holds, for checking the one DLSS is given.
        void LogDepthStats(const char* a_what, int a_eye, ID3D11Texture2D* a_tex)
        {
            std::vector<float> v;
            D3D11_TEXTURE2D_DESC d{};
            if (!a_tex || !ReadDepth(a_tex, v, d)) { REX::WARN("dlss: eye {} {}: not read", a_eye, a_what); return; }
            std::size_t nonzero = 0, ones = 0;
            float lo = 1e30f, hi = -1e30f;
            for (const float x : v) { nonzero += x != 0.0f; ones += x >= 1.0f; lo = std::min(lo, x); hi = std::max(hi, x); }
            REX::INFO("dlss: eye {} {} {:p}: {}x{} format {}, non-zero {:.1f}%, at 1 {:.1f}%, {:.6f} to {:.6f}", a_eye, a_what, static_cast<void*>(a_tex), d.Width, d.Height,
                static_cast<int>(d.Format), 100.0 * nonzero / v.size(), 100.0 * ones / v.size(), lo, hi);
        }

        ID3D11Texture2D* EvaluateDlss(int a_eye, ID3D11Texture2D* a_colour)
        {
            const auto& s = GetSettings();
            auto* const rd = RE::BSGraphics::GetRendererData();
            auto* const camera = RE::Main::WorldRootCamera();
            char* const e = camera ? CameraEntry(camera, true) : nullptr;
            // [DLSS] iDepthTarget is a logical ID, looked up each frame; the platform slot it maps to isn't the same number (kMain, 1, is
            // slot 2 in 1.11.240, and slot 1 holds a target that's empty by then).
            auto* const manager = RE::BSGraphics::RenderTargetManager::GetSingleton();
            const int depthSlot = manager && s.dlssDepthTarget >= 0 && s.dlssDepthTarget < static_cast<int>(RE::BSGraphics::DepthStencilTargetID::kCount)
                ? static_cast<int>(manager->GetDepthStencilTargetPlatformID(static_cast<std::size_t>(s.dlssDepthTarget))) : -1;
            if (!rd || !e || s.dlssMotionTarget < 0 || s.dlssMotionTarget >= 101 || depthSlot < 0 || depthSlot >= static_cast<int>(std::size(rd->depthStencilTargets))) return nullptr;
            dlss::EyeFrame f;
            EyeOutputSize(f.outputWidth, f.outputHeight);
            f.colour = a_colour;
            f.depth = reinterpret_cast<ID3D11Texture2D*>(rd->depthStencilTargets[depthSlot].texture);
            if (auto* kept = KeptDepthForDlss(a_eye)) f.depth = kept;   // [DLSS] bWorkshopDepth: the game cleared kMain in workshop mode
            f.motion = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[s.dlssMotionTarget].texture);
            f.jitterX = g_eyeJitter[a_eye].pixelX * s.dlssJitterSignX;
            f.jitterY = g_eyeJitter[a_eye].pixelY * s.dlssJitterSignY;
            f.inputWidth = g_dynFrame.drawn[a_eye][0];
            f.inputHeight = g_dynFrame.drawn[a_eye][1];
            // ViewData's fields from BSGraphics.h, already in Streamline's order: logged, the projection's rows end (0 0 -3 0) and
            // (x y 1 1), so they're row major for row vectors, depth 0 at the near plane and 1 at infinity. The projection carries
            // the jitter in that third row, and Streamline wants it without.
            static thread_local float proj[16];
            std::memcpy(proj, e + 0x90, sizeof proj);
            proj[8] -= g_eyeJitter[a_eye].clipX * proj[11];
            proj[9] -= g_eyeJitter[a_eye].clipY * proj[11];
            const auto* const current = reinterpret_cast<const float*>(e + 0x150);
            const auto* const previous = reinterpret_cast<const float*>(e + 0x190);
            f.proj = proj;
            f.current = current;
            f.previous = previous;
            std::memcpy(f.camUp, e + 0x20, 12);
            std::memcpy(f.camRight, e + 0x30, 12);
            std::memcpy(f.camForward, e + 0x40, 12);
            std::memcpy(f.camPos, e + 0x210, 12);
            std::memcpy(&f.nearZ, reinterpret_cast<const char*>(&camera->viewFrustum) + 0x10, sizeof(float));   // NiFrustum's near and far, which <windows.h> makes macros of
            std::memcpy(&f.farZ, reinterpret_cast<const char*>(&camera->viewFrustum) + 0x14, sizeof(float));
            f.frame = g_stereoFrames;
            // A jump in the camera means a load or a teleport: the history is of somewhere else. BSGraphics' current and previous position.
            const auto* const posNow = reinterpret_cast<const float*>(e + 0x21c);
            const auto* const posThen = reinterpret_cast<const float*>(e + 0x228);
            const float jump = std::hypot(posNow[0] - posThen[0], posNow[1] - posThen[1], posNow[2] - posThen[2]);
            f.reset = jump > s.dlssResetDistance;
            if (g_stereoFrames == 200) {
                const auto* m = reinterpret_cast<const float*>(e + 0x90);
                const auto* v = reinterpret_cast<const float*>(e + 0x110);
                REX::INFO("dlss: eye {} proj as stored {:.4f} {:.4f} {:.4f} {:.4f} / {:.4f} {:.4f} {:.4f} {:.4f} / {:.4f} {:.4f} {:.4f} {:.4f} / {:.4f} {:.4f} {:.4f} {:.4f}", a_eye, m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11], m[12], m[13], m[14], m[15]);
                REX::INFO("dlss: eye {} view-proj as stored {:.4f} {:.4f} {:.4f} {:.4f} / {:.4f} {:.4f} {:.4f} {:.4f} / {:.4f} {:.4f} {:.4f} {:.4f} / {:.4f} {:.4f} {:.4f} {:.4f}", a_eye, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13], v[14], v[15]);
                REX::INFO("dlss: eye {} jitter pixels {:.3f} {:.3f}, near {} far {}, colour {:p} depth {:p} motion {:p}", a_eye, f.jitterX, f.jitterY, f.nearZ, f.farZ, static_cast<void*>(f.colour), static_cast<void*>(f.depth), static_cast<void*>(f.motion));
            }
            if (g_dumpPending && s.dumpDepth) {
                D3D11_TEXTURE2D_DESC c{};
                a_colour->GetDesc(&c);
                REX::INFO("dlss: eye {} colour in {}x{}", a_eye, c.Width, c.Height);
                DumpBmp(a_colour, DumpDir() / std::format("eye{}-dlss-in.bmp", a_eye));   // DLSS's input, the drawn corner in its top left
                LogDepthStats("depth given", a_eye, f.depth);
                LogDepthStats("platform slot 1", a_eye, reinterpret_cast<ID3D11Texture2D*>(rd->depthStencilTargets[1].texture));   // what it was given before 1.11.240's mapping was found
            }
            return dlss::Evaluate(g_context, a_eye, f);
        }

        // A depth target's contents as floats, row by row from the top, through a staging copy. False for a format it doesn't read.
        bool ReadDepth(ID3D11Texture2D* a_tex, std::vector<float>& a_out, D3D11_TEXTURE2D_DESC& a_desc)
        {
            a_tex->GetDesc(&a_desc);
            const auto fmt = a_desc.Format;
            const bool d24 = fmt == DXGI_FORMAT_R24G8_TYPELESS || fmt == DXGI_FORMAT_D24_UNORM_S8_UINT;
            const bool f32 = fmt == DXGI_FORMAT_R32_TYPELESS || fmt == DXGI_FORMAT_D32_FLOAT || fmt == DXGI_FORMAT_R32_FLOAT;
            const bool f32s8 = fmt == DXGI_FORMAT_R32G8X24_TYPELESS || fmt == DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
            if (!d24 && !f32 && !f32s8) return false;
            auto* staging = CloneLike(a_tex, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ);
            if (!staging) return false;
            g_context->CopyResource(staging, a_tex);
            D3D11_MAPPED_SUBRESOURCE m{};
            if (FAILED(g_context->Map(staging, 0, D3D11_MAP_READ, 0, &m))) { staging->Release(); return false; }
            a_out.assign(static_cast<std::size_t>(a_desc.Width) * a_desc.Height, 0.0f);
            for (UINT y = 0; y < a_desc.Height; ++y) {
                const auto* row = static_cast<const std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch;
                for (UINT x = 0; x < a_desc.Width; ++x) {
                    float v = 0;
                    if (d24) { std::uint32_t u; std::memcpy(&u, row + x * 4, 4); v = static_cast<float>(u & 0xffffff) / 16777215.0f; }
                    else std::memcpy(&v, row + x * (f32s8 ? 8 : 4), 4);
                    a_out[static_cast<std::size_t>(y) * a_desc.Width + x] = v;
                }
            }
            g_context->Unmap(staging, 0);
            staging->Release();
            return true;
        }

        // [Debug] bDumpDepth, at the dump frame: the eye's colour before the HUD (eyeN-colour.bmp), the main depth target (eyeN-depth.raw:
        // "NGZ1", width, height and DXGI format as uint32, then a float per pixel, row by row from the top, 0 at the near plane) and the
        // camera (eyeN-camera.txt). For tools/warpeye.py, which builds one eye from the other to see what a depth warp would get wrong.
        // It also logs what every depth target of the eye's size holds, to show which one has the world's depth at this point.
        void DumpEyeForWarp(int a_eye, ID3D11Texture2D* a_colour)
        {
            auto* const rd = RE::BSGraphics::GetRendererData();
            auto* const manager = RE::BSGraphics::RenderTargetManager::GetSingleton();
            auto* const camera = RE::Main::WorldRootCamera();
            char* e = camera ? CameraEntry(camera, true) : nullptr;   // the entry EvaluateDlss reads, else the other
            if (!e && camera) e = CameraEntry(camera, false);
            if (!rd || !manager || !e || !a_colour) { REX::WARN("stereo: depth dump: eye {} has no renderer, camera or colour", a_eye); return; }
            const auto dir = DumpDir();
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            DumpBmp(a_colour, dir / std::format("eye{}-colour.bmp", a_eye));
            D3D11_TEXTURE2D_DESC c{};
            a_colour->GetDesc(&c);
            const int mainSlot = static_cast<int>(manager->GetDepthStencilTargetPlatformID(static_cast<std::size_t>(RE::BSGraphics::DepthStencilTargetID::kMain)));
            std::vector<float> depth, mainDepth;
            D3D11_TEXTURE2D_DESC d{}, mainDesc{};
            for (int slot = 0; slot < static_cast<int>(std::size(rd->depthStencilTargets)); ++slot) {
                auto* tex = reinterpret_cast<ID3D11Texture2D*>(rd->depthStencilTargets[slot].texture);
                if (!tex) continue;
                D3D11_TEXTURE2D_DESC t{};
                tex->GetDesc(&t);
                if (t.Width != c.Width || t.Height != c.Height) continue;
                if (!ReadDepth(tex, depth, d)) { REX::WARN("stereo: depth dump: eye {} slot {} format {} not read", a_eye, slot, static_cast<int>(t.Format)); continue; }
                std::size_t nonzero = 0, ones = 0;
                float lo = 1e30f, hi = -1e30f;
                for (const float v : depth) { nonzero += v != 0.0f; ones += v >= 1.0f; lo = std::min(lo, v); hi = std::max(hi, v); }
                REX::INFO("stereo: depth dump: eye {} platform slot {}{}: format {}, non-zero {:.1f}%, at 1 {:.1f}%, {:.6f} to {:.6f}", a_eye, slot, slot == mainSlot ? " (kMain)" : "",
                    static_cast<int>(t.Format), 100.0 * nonzero / depth.size(), 100.0 * ones / depth.size(), lo, hi);
                if (slot == mainSlot) { mainDepth.swap(depth); mainDesc = d; }
            }
            if (mainDepth.empty()) { REX::WARN("stereo: depth dump: eye {}: the main depth target (slot {}) isn't the eye's size or wasn't read", a_eye, mainSlot); return; }
            std::ofstream f(dir / std::format("eye{}-depth.raw", a_eye), std::ios::binary);
            const std::uint32_t head[4]{ 0x315a474e, mainDesc.Width, mainDesc.Height, static_cast<std::uint32_t>(mainDesc.Format) };   // "NGZ1"
            f.write(reinterpret_cast<const char*>(head), sizeof head);
            f.write(reinterpret_cast<const char*>(mainDepth.data()), static_cast<std::streamsize>(mainDepth.size() * sizeof(float)));
            // The renderer's camera entry, as EvaluateDlss reads it: the projection (row vectors, 0 at the near plane, 1 at infinity),
            // the view-projection with no translation, and the 12 floats from +0x210, which hold the eye's position.
            std::ofstream t(dir / std::format("eye{}-camera.txt", a_eye));
            auto put = [&](const char* a_name, std::size_t a_at, int a_n) {
                const auto* v = reinterpret_cast<const float*>(e + a_at);
                t << a_name;
                for (int i = 0; i < a_n; ++i) t << ' ' << std::format("{:.9g}", v[i]);
                t << '\n';
            };
            put("proj", 0x90, 16);
            put("viewproj", 0x110, 16);
            put("pos", 0x210, 12);
            put("current", 0x150, 16);    // what the motion vectors are worked out from: this frame's, with the second position in "pos"
            put("previous", 0x190, 16);   // and the eye's last frame's, with the third
            put("up", 0x20, 3);
            put("right", 0x30, 3);
            put("forward", 0x40, 3);
            t << std::format("colour {}x{} depth {}x{} format {} slot {}\n", c.Width, c.Height, mainDesc.Width, mainDesc.Height, static_cast<int>(mainDesc.Format), mainSlot);
            // The motion vectors ([DLSS] iMotionTarget) as they are now, after any borrowing composed into them (eyeN-motion.raw: "NGM1", width,
            // height and DXGI format as uint32, then each pixel's bytes as stored, row by row from the top). For tools/mvcheck.py.
            const int motionSlot = GetSettings().dlssMotionTarget;
            auto* const motion = motionSlot >= 0 && motionSlot < 101 ? reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[motionSlot].texture) : nullptr;
            D3D11_TEXTURE2D_DESC md{};
            if (motion) motion->GetDesc(&md);
            if (!motion || md.Format != DXGI_FORMAT_R16G16_FLOAT) { REX::WARN("stereo: depth dump: eye {}: no R16G16_FLOAT motion target in slot {}", a_eye, motionSlot); return; }
            auto* const staging = CloneLike(motion, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ);
            if (!staging) return;
            g_context->CopyResource(staging, motion);
            D3D11_MAPPED_SUBRESOURCE m{};
            if (SUCCEEDED(g_context->Map(staging, 0, D3D11_MAP_READ, 0, &m))) {
                std::ofstream mf(dir / std::format("eye{}-motion.raw", a_eye), std::ios::binary);
                const std::uint32_t mhead[4]{ 0x314d474e, md.Width, md.Height, static_cast<std::uint32_t>(md.Format) };   // "NGM1"
                mf.write(reinterpret_cast<const char*>(mhead), sizeof mhead);
                for (UINT y = 0; y < md.Height; ++y) mf.write(static_cast<const char*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch, static_cast<std::streamsize>(md.Width) * 4);
                g_context->Unmap(staging, 0);
            }
            staging->Release();
        }

        // [Debug] bLogRenderers: the named UI renderers' targets and modes, a line for each when any of it changes (at most 60).
        void LogRenderers()
        {
            static int s_lines = 0;
            if (!GetSettings().logRenderers || s_lines >= 60) return;
            static const char* const kNames[]{ "HUDScreenModel", "FlatScreenModel", "PipboyMenu", "PowerArmorRenderer", "TerminalMenu", "BookMenu" };
            static std::string s_was[std::size(kNames)];
            for (std::size_t i = 0; i < std::size(kNames); ++i) {
                auto* r = RE::Interface3D::Renderer::GetByName(RE::BSFixedString{ kNames[i] });
                const std::string now = r ? std::format("target {} swap {} size {} screen {} depth {} enabled {} offscreen 3D {} post {} blend {} always {} bg {} deferred {} premult {} clear {} intensity {:.2f} {:.2f} WA {:.2f} {:.2f} shapes {}", r->customRenderTarget,
                    r->customSwapTarget, static_cast<int>(r->omsize.underlying()), static_cast<int>(r->screenmode.underlying()), static_cast<int>(r->depth.underlying()), r->enabled,
                    r->offscreen3DEnabled, static_cast<int>(r->postfx.underlying()), static_cast<int>(r->menuBlend.underlying()), r->alwaysRenderWhenEnabled, static_cast<int>(r->bgmode.underlying()), r->defRenderMainScreen,
                    r->usePremultAlpha, r->clearRenderTarget, r->menuDiffuseIntensity, r->menuEmitIntensity, r->menuDiffuseIntensityWA, r->menuEmitIntensityWA,
                    r->displayGeometry.size()) : std::string{ "none" };
                if (now == s_was[i]) continue;
                s_was[i] = now;
                ++s_lines;
                REX::INFO("renderers: {}: {}", kNames[i], now);
            }
        }

        void CopyWorldTargetTo(ID3D11Texture2D*& a_dst, bool& a_valid, int a_eyeIndex)
        {
            if (a_eyeIndex == 0) LogRenderers();
            auto* rd = RE::BSGraphics::GetRendererData();
            const int idx = WorldTargetSlot();
            if (static int s_said[2]{ -2, -2 }; GetSettings().worldTargetOther >= 0 && a_eyeIndex >= 0 && a_eyeIndex < 2 && idx != s_said[a_eyeIndex]) {
                s_said[a_eyeIndex] = idx;
                REX::INFO("stereo: the {} eye's image-space pass ended in render target {} ([Stereo] iWorldTargetOther)", a_eyeIndex == 0 ? "left" : "right", idx);
            }
            auto* src = (rd && idx >= 0 && idx < 101) ? reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[idx].texture) : nullptr;
            if (!src || !g_device) { a_valid = false; return; }
            if (g_passTrace && a_eyeIndex == 1) { g_passTrace = false; LogPasses(); }
            if (gputimer::PassTracing() && !g_passTrace) g_passStage = nullptr;   // the image-space labels end here
            DepthBounds(false);
            if (g_stereoFrame) gputimer::Stamp(a_eyeIndex == 0 ? gputimer::kImageL : gputimer::kImageR);
            if (g_stereoFrame && dlss::Ready()) { if (auto* upscaled = EvaluateDlss(a_eyeIndex, src)) src = upscaled; }
            if (a_eyeIndex == 1) RestoreDynamicFrame();   // [Debug] iDynamicResTestMode 3: both eyes drawn and upscaled
            if (g_stereoFrame) gputimer::Stamp(a_eyeIndex == 0 ? gputimer::kDlssL : gputimer::kDlssR);
            if (g_stereoFrame && g_dumpPending && GetSettings().dumpDepth) DumpEyeForWarp(a_eyeIndex, src);
            D3D11_TEXTURE2D_DESC b{};
            src->GetDesc(&b);
            if (a_dst) {
                D3D11_TEXTURE2D_DESC a{};
                a_dst->GetDesc(&a);
                if (a.Width != b.Width || a.Height != b.Height) { a_dst->Release(); a_dst = nullptr; }
            }
            if (!a_dst) {
                // SteamVR refuses R11G11B10_FLOAT (error 105), so the eye is RGBA8 and the blit encodes sRGB on the way.
                D3D11_TEXTURE2D_DESC d = b;
                d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
                d.MiscFlags = 0; d.CPUAccessFlags = 0; d.Usage = D3D11_USAGE_DEFAULT; d.SampleDesc = { 1, 0 }; d.MipLevels = 1; d.ArraySize = 1;
                if (SUCCEEDED(g_device->CreateTexture2D(&d, nullptr, &a_dst)))
                    REX::INFO("stereo: eye texture from render target {} ({}x{} format {}): RGBA8 {}x{}", idx, b.Width, b.Height, static_cast<int>(b.Format), d.Width, d.Height);
            }
            // [Camera] fDeathGreySeconds: the world in grey once the player's dead, darker by fDeathGreyBrightness, eased in.
            const float grey = g_stereoFrame ? DeathGrey() : 0.0f;
            const float grade[2]{ grey, 1.0f + (GetSettings().deathGreyBrightness - 1.0f) * grey };
            // [Stereo] bEdgeAntialias: only while nothing else antialiases the eye (DLSS off or given up).
            const bool edgeAa = g_stereoFrame && GetSettings().edgeAntialias && !dlss::Ready();
            if (const float sharpen = GetSettings().sharpen; a_dst && blit::Init(g_device))
                a_valid = grey > 0.0f || edgeAa ? blit::DrawEye(g_context, src, a_dst, sharpen, grade, edgeAa) : sharpen > 0.0f ? blit::DrawSharpened(g_context, src, a_dst, sharpen) : blit::Draw(g_context, src, a_dst, true);
            else a_valid = false;
            if (a_valid && g_stereoFrame) DrawScopeOnEye(a_dst, a_eyeIndex);
            if (a_valid && g_stereoFrame) DrawNoteOnEye(a_dst, a_eyeIndex);   // [Book] bNoteText
            if (a_valid) CompositeUI(a_dst, a_eyeIndex);
            // [Camera] fPowerArmorFadeSeconds: black over the eye through the way into or out of power armor.
            if (const float fade = armorspeed::FadeAlpha(); a_valid && g_stereoFrame && fade > 0.0f) {
                const float whole[4][4]{ { -1, -1, 0, 1 }, { 1, -1, 0, 1 }, { -1, 1, 0, 1 }, { 1, 1, 0, 1 } };
                const float black[4]{ 0, 0, 0, fade };
                blit::DrawSolid(g_context, a_dst, whole, black);
            }
            if (g_stereoFrame) gputimer::Stamp(a_eyeIndex == 0 ? gputimer::kCopyL : gputimer::kCopyR);
        }

        std::atomic<bool> g_firstInWorldNow{ false };   // what the game was last told for the first person's depth ([Stereo] bFirstPersonInWorld)

        // The eye's depth as the game left it after this eye's world, which is still in the main depth target here, for the laser
        // sight ([Sight] bDepthTest): its view and the world projection's two terms that give the distance.
        ID3D11Texture2D* MainDepthTexture();
        sight::EyeDepth EyeDepthNow(int a_eyeIndex)
        {
            sight::EyeDepth out;
            out.firstInWorld = g_firstInWorldNow;
            // [Debug] iDynamicResTestMode 3: the eye drew its depth's top left corner only (NoteEyeDrawn), so the overlays read that
            if (a_eyeIndex >= 0 && a_eyeIndex < 2 && g_dynFrame.drawn[a_eyeIndex][0] > 0 && g_dynFrame.drawn[a_eyeIndex][1] > 0) {
                if (auto* const main = MainDepthTexture()) {
                    D3D11_TEXTURE2D_DESC d{};
                    main->GetDesc(&d);
                    out.drawnX = std::min(1.0f, static_cast<float>(g_dynFrame.drawn[a_eyeIndex][0]) / static_cast<float>(std::max(1u, d.Width)));
                    out.drawnY = std::min(1.0f, static_cast<float>(g_dynFrame.drawn[a_eyeIndex][1]) / static_cast<float>(std::max(1u, d.Height)));
                }
            }
            auto* const rd = RE::BSGraphics::GetRendererData();
            auto* const manager = RE::BSGraphics::RenderTargetManager::GetSingleton();
            auto* const camera = RE::Main::WorldRootCamera();
            char* e = camera ? CameraEntry(camera, true) : nullptr;
            if (!e && camera) e = CameraEntry(camera, false);
            if (!rd || !manager || !e) return out;
            const auto slot = manager->GetDepthStencilTargetPlatformID(static_cast<std::size_t>(RE::BSGraphics::DepthStencilTargetID::kMain));
            if (slot >= std::size(rd->depthStencilTargets)) return out;
            out.srv = reinterpret_cast<ID3D11ShaderResourceView*>(rd->depthStencilTargets[slot].srViewDepth);
            const auto* proj = reinterpret_cast<const float*>(e + 0x90);   // row vectors: z's row is (x y p22 1), the last (0 0 p32 0)
            out.p22 = proj[10];
            out.p32 = proj[14];
            return out;
        }

        // [Workshop] bPointerBeamDepth: each eye's depth as its world left it. In workshop mode the game clears the main depth after the
        // world and before image space (wpt2: kMain held the ground's depth to the world's end, then the next draw found 1.0 and stencil
        // 0, and DLSS and the depth dump read 1.0 everywhere), so the placing beam reads this copy instead.
        ID3D11Texture2D* g_keptDepth[2]{};
        ID3D11ShaderResourceView* g_keptDepthSrv[2]{};
        bool g_keptDepthNow[2]{};
        bool g_keptDepthFailed = false;
        void KeepEyeDepth(int a_eye)
        {
            g_keptDepthNow[a_eye] = false;
            auto* const main = MainDepthTexture();
            if (!main || g_keptDepthFailed) return;
            D3D11_TEXTURE2D_DESC d{};
            main->GetDesc(&d);
            if (d.Format != DXGI_FORMAT_R24G8_TYPELESS || d.SampleDesc.Count != 1 || d.ArraySize != 1 || d.MipLevels != 1) return;
            if (g_keptDepth[a_eye]) {
                D3D11_TEXTURE2D_DESC c{};
                g_keptDepth[a_eye]->GetDesc(&c);
                if (c.Width != d.Width || c.Height != d.Height) {
                    g_keptDepthSrv[a_eye]->Release(); g_keptDepthSrv[a_eye] = nullptr;
                    g_keptDepth[a_eye]->Release(); g_keptDepth[a_eye] = nullptr;
                }
            }
            if (!g_keptDepth[a_eye]) {
                g_keptDepth[a_eye] = CloneLike(main, D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_DEFAULT, 0);
                D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
                sd.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS; sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1;
                if (!g_keptDepth[a_eye] || FAILED(g_device->CreateShaderResourceView(g_keptDepth[a_eye], &sd, &g_keptDepthSrv[a_eye]))) {
                    REX::ERROR("stereo: no copy of eye {}'s depth ({}x{}) for [Workshop] bPointerBeamDepth or [Sight] bWorldEndDepth; the beams read the main depth", a_eye, d.Width, d.Height);
                    if (g_keptDepth[a_eye]) { g_keptDepth[a_eye]->Release(); g_keptDepth[a_eye] = nullptr; }
                    g_keptDepthFailed = true;
                    return;
                }
                REX::INFO("stereo: eye {}'s depth kept at the world's end ({}x{}) for [Workshop] bPointerBeamDepth, [Sight] bWorldEndDepth or [DLSS] bWorkshopDepth", a_eye, d.Width, d.Height);
            }
            g_context->CopyResource(g_keptDepth[a_eye], main);
            g_keptDepthNow[a_eye] = true;
        }
        // [DLSS] bWorkshopDepth: in workshop mode DLSS is given each eye's depth as its world left it. The game clears kMain there
        // between the world and image space (wpt2) in its own pass, the right eye's: DLSS read it at 1.0 everywhere, as if that eye's
        // whole view were sky, and its history smeared as the player moved, in the right eye only (30b's 22:30 F10s). wsm11 (off): the
        // left eye's depth 29.6% at 1.0, the right's 100%; wsm12 (on): 30.3% and 30.8%, and wsm18 the same with [Workshop]
        // bPointerBeamDepth and [Sight] bWorldEndDepth off. The sky motion pass ([DLSS] bSkyCameraMotion) reads it too, so at 1.0 it would have given every
        // pixel the camera's motion (inferred: the motion dumps read 0).
        bool DlssTakesKeptDepth() { return GetSettings().dlssWorkshopDepth && workshop::InMode() && dlss::Ready(); }
        ID3D11Texture2D* KeptDepthForDlss(int a_eye)
        {
            if (a_eye < 0 || a_eye > 1 || !g_keptDepthNow[a_eye] || !g_keptDepth[a_eye] || !DlssTakesKeptDepth()) return nullptr;
            return g_keptDepth[a_eye];
        }
        bool KeepsEyeDepth()
        {
            const auto& s = GetSettings();
            if (s.workshopPointerBeam && s.workshopPointerBeamDepth && workshop::InMode()) return true;
            if (DlssTakesKeptDepth()) return true;
            if (!s.sightEnabled || !s.sightDepthTest || !s.sightWorldEndDepth) return false;
            // [Sight] bWorldEndDepthOnlyInArmor: the 3D interface that draws into the depth after the world is the power armor's (pbk4);
            // out of it the depth holds the world still (pbk6), and the copy is 0.3 ms of GPU a frame at the headset's size (sxd1, sxf1).
            const bool keep = !s.sightWorldEndDepthArmorOnly || RE::PowerArmor::PlayerInPowerArmor();
            static int s_said = -1;
            if (s_said != static_cast<int>(keep)) {
                s_said = keep;
                REX::INFO("stereo: the laser sight's depth {} ([Sight] bWorldEndDepth{})", keep ? "copied as each eye's world ends" : "read as it is, out of power armor",
                    s.sightWorldEndDepthArmorOnly ? ", bWorldEndDepthOnlyInArmor" : "");
            }
            return keep;
        }
        // The eye's depth for the placing beam: the copy from the world's end when one was kept this frame, else as EyeDepthNow.
        sight::EyeDepth EyeDepthKept(int a_eyeIndex)
        {
            auto out = EyeDepthNow(a_eyeIndex);
            if (a_eyeIndex >= 0 && a_eyeIndex < 2 && g_keptDepthNow[a_eyeIndex] && g_keptDepthSrv[a_eyeIndex]) out.srv = g_keptDepthSrv[a_eyeIndex];
            return out;
        }

        // The Scaleform layers ([UI] iHudLayers, 17 and 18 in 1.11.240: HUD on black with alpha, laid out for the
        // window) alpha-blended into a rectangle on the eye: fHudScale of the eye's width, centred on where a point
        // fHudDepth metres straight ahead lands in that eye, plus offsets. Centring it on the image instead made the eyes
        // diverge by 8.6 degrees on the Quest 2, whose eye images are asymmetric: the HUD was double in the headset.
        void CompositeUI(ID3D11Texture2D* a_eye, int a_eyeIndex)
        {
            const auto& s = GetSettings();
            if (!s.hudInEyes || !a_eye) return;
            if (s.flatOnPanel && MenuNeedsPanel()) return;   // the same layers hold the menu now, and the panel carries it
            auto* rd = RE::BSGraphics::GetRendererData();
            if (!rd) return;
            D3D11_TEXTURE2D_DESC ed{};
            a_eye->GetDesc(&ed);
            const float ew = static_cast<float>(ed.Width), eh = static_cast<float>(ed.Height);
            // The game draws the UI into the top-left window-sized part of the layer (BSScaleformManager::InitMovieViewport
            // sizes the viewport from the screen size), whatever the layer's own size. Measured on a 1600x1600 layer:
            // the HUD's bounds ended at x 791, y 683 for a 1280x720 window.
            float vw = 0, vh = 0;
            if (auto* sc = reinterpret_cast<IDXGISwapChain*>(rd->renderWindow[0].swapChain)) {
                DXGI_SWAP_CHAIN_DESC desc{};
                if (SUCCEEDED(sc->GetDesc(&desc))) { vw = static_cast<float>(desc.BufferDesc.Width); vh = static_cast<float>(desc.BufferDesc.Height); }
            }
            math::ImagePoint centre{ 0.5f, 0.5f };
            if (auto* hs = GetHeadset()) {
                const auto& e = hs->Eye(a_eyeIndex);
                centre = math::PointAheadInEye(math::EyeTangentsFromRaw(e.left, e.right, e.top, e.bottom), e.toHead[0][3], s.hudDepth);
            }
            for (int idx : s.hudLayers) {
                auto* layer = (idx >= 0 && idx < 101) ? reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[idx].texture) : nullptr;
                if (s.freshLayers) { const auto copy = g_uiCopy.find(idx); layer = copy != g_uiCopy.end() ? copy->second : nullptr; const auto mips = g_uiMips.find(idx); if (layer && s.uiMips && mips != g_uiMips.end() && mips->second.tex) layer = mips->second.tex; }
                if (!layer) continue;
                D3D11_TEXTURE2D_DESC ld{};
                layer->GetDesc(&ld);
                const float sw = vw > 0 ? std::min(vw, static_cast<float>(ld.Width)) : static_cast<float>(ld.Width);
                const float sh = vh > 0 ? std::min(vh, static_cast<float>(ld.Height)) : static_cast<float>(ld.Height);
                const float srcRect[4]{ 0, 0, sw, sh };
                if (idx == s.hudLayers.front()) markers::SetOverlaySizes(ew, eh, sw, sh);
                const float w = ew * s.hudScale, h = w * sh / sw;
                const float rect[4]{ centre.u * ew - w * 0.5f + s.hudOffsetX * ew, centre.v * eh - h * 0.5f + s.hudOffsetY * eh, w, h };
                blit::Draw(g_context, layer, a_eye, true, rect, false, true, srcRect);
            }
            sight::Draw(g_context, a_eye, a_eyeIndex, g_renderFrame, GetSettings().sightWorldEndDepth ? EyeDepthKept(a_eyeIndex) : EyeDepthNow(a_eyeIndex));   // [Sight] bWorldEndDepth
            handhud::Draw(g_context, a_eye, a_eyeIndex, g_renderFrame);
            questmarkers::Draw(g_context, a_eye, a_eyeIndex, g_renderFrame);
            menu::DrawMarkerLabel(g_context, a_eye, a_eyeIndex, g_renderFrame);   // [QuestMarkers] bPlayerMarkerLabel
            nudgeaxes::Draw(g_context, a_eye, a_eyeIndex, g_renderFrame);
            nudgeaxes::DrawPointer(g_context, a_eye, a_eyeIndex, g_renderFrame, EyeDepthKept(a_eyeIndex));
            menu::DrawPalette(g_context, a_eye, a_eyeIndex, g_renderFrame);
            menu::DrawNudgeBox(g_context, a_eye, a_eyeIndex, g_renderFrame);
            menu::DrawPerfMeter(g_context, a_eye, a_eyeIndex, g_renderFrame);   // [PerfMeter]
        }

        // The game never clears its UI layers. Each widget clears its own rectangle, draws there, and that rectangle goes to the back buffer,
        // so the window is right, but a layer keeps whatever closed or moved away: a pause menu stays in it for good, over the world if
        // the eyes take the layer whole. The layer as this frame made it goes to a copy for the eyes of the next frame, which take
        // the UI before the game draws that frame's, and is cleared, so it holds next frame's widgets alone. Seen in the dumps with stereo
        // on and off: the same stale pixels.
        // [UI] sModelLayerMenus: one of these menus is open, so its 3D models go into the eyes.
        bool ModelMenuOpen(const std::vector<std::string>& a_menus)
        {
            auto* ui = a_menus.empty() ? nullptr : RE::UI::GetSingleton();
            if (!ui) return false;
            for (const auto& name : a_menus) {
                const RE::BSFixedString menu(name);
                if (menus::IsOpen(ui, menu)) return true;
            }
            return false;
        }

        // [UI] bInspectLayerWhenDrawn: the Present count at each game render target's last bind as a target, for the item targets. A menu
        // with no item to show leaves its target alone, holding the last item drawn there (cmda: a container's pistol over an empty barter).
        std::uint64_t g_targetBoundAt[101]{};
        void NoteTargetBind(UINT a_count, ID3D11RenderTargetView* const* a_rtvs)
        {
            const auto& s = GetSettings();
            auto* rd = RE::BSGraphics::GetRendererData();
            if (!rd || !a_rtvs) return;
            const auto note = [&](int a_slot) {
                if (a_slot < 0 || a_slot >= 101) return;
                auto* rtv = reinterpret_cast<ID3D11RenderTargetView*>(rd->renderTargets[a_slot].rtView);
                for (UINT i = 0; rtv && i < a_count; ++i)
                    if (a_rtvs[i] == rtv) {
                        static std::set<int> s_said;
                        if (s_said.insert(a_slot).second) REX::INFO("stereo: [UI] bInspectLayerWhenDrawn: the game drew into render target {}, frame {}", a_slot, g_frames);
                        g_targetBoundAt[a_slot] = g_frames;
                        return;
                    }
            };
            note(s.inspectLayer);
            for (const int own : s.inspectLayerOf) if (own != s.inspectLayer) note(own);
        }
        bool TargetDrawn(const char* a_menu, int a_slot)
        {
            if (a_slot < 0 || a_slot >= 101) return true;
            // Its binds this frame come before this frame's Present counts it: one behind is this frame's.
            const bool drawn = g_targetBoundAt[a_slot] && g_frames - g_targetBoundAt[a_slot] <= 2;
            static std::string s_was;
            const std::string now = std::format("{}'s render target {}: {}", a_menu, a_slot, drawn ? "drawn, goes over" : "not drawn, left out");
            if (now != s_was) {
                s_was = now;
                REX::INFO("stereo: [UI] bInspectLayerWhenDrawn: {} (frame {}, last drawn at {})", now, g_frames, g_targetBoundAt[a_slot]);
            }
            return drawn;
        }

        // [UI] bInspectLayerOtherDrawn: another of sInspectLayerMenus' targets than a_own that the game drew into this frame, -1 for none.
        // ExamineMenu shows a magazine or bobblehead picked up in 45, the container's, not the bench's 25 (zbkC's rt45, the whole comic).
        int OtherDrawn(const char* a_menu, int a_own)
        {
            const auto& s = GetSettings();
            const auto drawn = [](int a_slot) { return a_slot >= 0 && a_slot < 101 && g_targetBoundAt[a_slot] && g_frames - g_targetBoundAt[a_slot] <= 2; };
            int found = -1;
            if (s.inspectLayer != a_own && drawn(s.inspectLayer)) found = s.inspectLayer;
            for (const int own : s.inspectLayerOf)
                if (found < 0 && own != a_own && drawn(own)) found = own;
            static std::string s_was;
            std::string now = found >= 0 ? std::format("{} takes render target {}, which the game drew into, for its own {} ([UI] bInspectLayerOtherDrawn)", a_menu, found, a_own) : std::string{};
            if (now != s_was) {
                s_was = now;
                if (!now.empty()) REX::INFO("stereo: {}", now);
            }
            return found;
        }

        // [UI] sInspectLayerMenus: the render target of the first of them that's open, its own ("Menu:target") or iInspectLayer; -1 if
        // none is open, or with bInspectLayerWhenDrawn, if the game didn't draw into that target this frame (nor, with
        // bInspectLayerOtherDrawn, into another of the list's, which sets a_other).
        int InspectLayerOpen(bool& a_other)
        {
            a_other = false;
            const auto& s = GetSettings();
            auto* ui = s.inspectLayerMenus.empty() ? nullptr : RE::UI::GetSingleton();
            if (!ui) return -1;
            for (std::size_t i = 0; i < s.inspectLayerMenus.size(); ++i) {
                const RE::BSFixedString name(s.inspectLayerMenus[i]);
                if (!menus::IsOpen(ui, name)) continue;
                const int own = i < s.inspectLayerOf.size() ? s.inspectLayerOf[i] : -1;
                const int target = own >= 0 ? own : s.inspectLayer;
                if (s.inspectLayerWhenDrawn && !TargetDrawn(s.inspectLayerMenus[i].c_str(), target)) {
                    const int other = s.inspectLayerOtherDrawn ? OtherDrawn(s.inspectLayerMenus[i].c_str(), target) : -1;
                    a_other = other >= 0;
                    return other;
                }
                return target;
            }
            return -1;
        }

        // [UI] bConsoleFromScreen: the console isn't drawn with the menus (its menu lacks kCustomRendering, con3) but straight onto the
        // flat screen, where it is by Present (con8's present.bmp): its part of that, opaque, over a_layer, the menus' layer the panel shows.
        void ConsoleOver(ID3D11Texture2D* a_flat, ID3D11Texture2D* a_layer)
        {
            const auto& s = GetSettings();
            static const std::vector<std::string> console{ "Console" };
            if (!s.consoleFromScreen || !a_flat || !a_layer || !ModelMenuOpen(console)) return;
            D3D11_TEXTURE2D_DESC fd{}, ld{};
            a_flat->GetDesc(&fd);
            a_layer->GetDesc(&ld);
            const float* f = s.consoleRegion;
            if (!(f[2] > 0 && f[3] > 0)) return;
            const float src[4]{ f[0] * fd.Width, f[1] * fd.Height, f[2] * fd.Width, f[3] * fd.Height };
            const float dst[4]{ f[0] * ld.Width, f[1] * ld.Height, f[2] * ld.Width, f[3] * ld.Height };
            // [UI] bConsoleNoWorld: only where the flat screen differs from itself before the UI, this world render's
            const bool toldApart = s.consoleNoWorld && g_preUiValid && g_preUiAt == g_worldFrames;
            const bool drawn = toldApart ? blit::DrawToldApart(g_context, a_flat, g_preUi, s.consoleShade, a_layer, dst, src, s.consoleAnyShade) : blit::Draw(g_context, a_flat, a_layer, false, dst, false, false, src);
            static int s_said = -1;
            if (s_said != (toldApart ? 1 : 0)) {
                s_said = toldApart ? 1 : 0;
                REX::INFO("stereo: the console from the flat screen ({}x{}) over the menus' layer ({}x{}){}, [UI] bConsoleFromScreen{}", fd.Width, fd.Height, ld.Width, ld.Height,
                    drawn ? "" : ": not drawn", toldApart ? "; only what differs from the world before the UI, [UI] bConsoleNoWorld" : "");
            }
        }

        // [UI] bMenuTurns: the menus' layer, a_tex, as a menu's turn left it, laid over the turns before it, then blanked for the next.
        // Each turn starts by blanking its own rectangles there; nothing else of the game reads the layer once that turn has gone to the
        // flat screen.
        void KeepTurn(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_tex, ID3D11RenderTargetView* a_rtv)
        {
            D3D11_TEXTURE2D_DESC td{}, kd{};
            a_tex->GetDesc(&td);
            if (g_turnsTex) { g_turnsTex->GetDesc(&kd); if (kd.Width != td.Width || kd.Height != td.Height || kd.Format != td.Format) { g_turnsTex->Release(); g_turnsTex = nullptr; } }
            if (!g_turnsTex) {
                g_turnsTex = CloneLike(a_tex, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, D3D11_USAGE_DEFAULT, 0);
                ClearTurns(a_ctx);
            }
            // The layer's colour already carries its alpha: Scaleform blends onto a cleared rectangle, and the HUD's glow is colour with
            // none (mtv1: kept as straight alpha, the compass lost its glow).
            if (!g_turnsTex || !blit::DrawPremultipliedOver(a_ctx, a_tex, g_turnsTex)) return;
            const float none[4]{};
            a_ctx->ClearRenderTargetView(a_rtv, none);
            ++g_turnsKept;
        }
        // At each OMSetRenderTargets, before the game's: the menus' layer bound without a depth target is a turn's glow going back in, after
        // which its picture is whole; bound with one, the next turn starts.
        void MenuTurnBind(ID3D11DeviceContext* a_ctx, UINT a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv)
        {
            static bool s_inside = false;   // the blit binds its own targets
            if (s_inside || !a_count || !a_rtvs || !a_rtvs[0]) return;
            const auto& s = GetSettings();
            auto* rd = RE::BSGraphics::GetRendererData();
            if (!rd || s.menuLayer < 0 || s.menuLayer >= 101) return;
            auto* rtv = reinterpret_cast<ID3D11RenderTargetView*>(rd->renderTargets[s.menuLayer].rtView);
            auto* tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[s.menuLayer].texture);
            if (!rtv || !tex || a_rtvs[0] != rtv) return;
            if (!a_dsv) { g_turnEnded = true; return; }
            if (!g_turnEnded) return;
            g_turnEnded = false;
            s_inside = true;
            KeepTurn(a_ctx, tex, rtv);
            s_inside = false;
        }

        void ClearTurns(ID3D11DeviceContext* a_ctx)
        {
            ID3D11RenderTargetView* rtv = nullptr;
            if (!g_turnsTex || !g_device || FAILED(g_device->CreateRenderTargetView(g_turnsTex, nullptr, &rtv))) return;
            const float none[4]{};
            a_ctx->ClearRenderTargetView(rtv, none);
            rtv->Release();
        }
        // [UI] sOwnImageMenus: each named menu's own picture, and the Present count it was kept at. The game draws the menus' movies one
        // after another into the menus' layer in one turn (bTraceUiBinds, own4 and own6: the workshop's 15 draws, then the tutorial box's,
        // between one bind of the layer and the next), each by 2287380 (0x141b19a20: the menu's movie's display handle to the Scaleform renderer),
        // which 2284760 (0x141a81f20) calls for each menu on the stack that draws there, at +0x105. Around a named menu's call, the layer as
        // the menus before it left it is set aside and the layer cleared, so the menu draws onto nothing; that is its own picture, and the
        // layer is then put back with it over what was set aside, as it would have been. Scaleform blends colour by its alpha and alpha by
        // one onto the layer, so a picture drawn onto nothing carries its alpha in its colour, and one laid over another by
        // DrawPremultipliedOver is the two drawn in turn (bMenuTurns, mtv0 and mtv2: within 1 of 255).
        struct OwnImage { ID3D11Texture2D* tex = nullptr; std::uint64_t at = 0; int said = 0; std::uint64_t draws = 0; int held = 0; int heldSaid = 0; };
        constexpr int kOwnImages = 8;
        OwnImage g_ownImages[kOwnImages];
        ID3D11Texture2D* g_ownBelow = nullptr;   // the menus' layer as the menus before the named one left it
        ID3D11Texture2D* g_ownSpare = nullptr;   // where its picture goes over its background quads
        using MenuRender_t = std::uint64_t(RE::IMenu*, bool, std::uint64_t);
        REL::THook<MenuRender_t>* g_menuRender = nullptr;
        bool EnsureLike(ID3D11Texture2D*& a_tex, ID3D11Texture2D* a_like)
        {
            D3D11_TEXTURE2D_DESC ld{}, td{};
            a_like->GetDesc(&ld);
            if (a_tex) { a_tex->GetDesc(&td); if (td.Width != ld.Width || td.Height != ld.Height || td.Format != ld.Format) { a_tex->Release(); a_tex = nullptr; } }
            if (!a_tex) a_tex = CloneLike(a_like, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, D3D11_USAGE_DEFAULT, 0);
            return a_tex != nullptr;
        }
        // The menu's background quads (GameMenuBase's cachedBackgroundFXInfos with kBackgroundQuad, fractions of its movie's viewport) filled
        // with their own colour under its own picture, as FO4VR shows a box: a script's box (0.016 0.22 0.018, alpha 1, logged in own8) with
        // its middle (4 57 5) through (fvui1's db_0). The flat game lays that colour over the world see-through, later, by its last pass
        // over the menus' quads (own14's flat frame), so the layer has none of it (own9: the workshop's tutorial box only its own black at
        // 0.9 alpha). a_vp: the viewport its
        // movie drew in. Returns how many there were.
        int BackgroundQuads(RE::IMenu* a_menu, ID3D11Texture2D*& a_pic, const D3D11_VIEWPORT& a_vp)
        {
            auto* gm = RE::fallout_cast<RE::GameMenuBase*>(a_menu);
            if (!gm || !(a_vp.Width > 0) || !(a_vp.Height > 0)) return 0;
            std::vector<std::pair<RE::NiRect<float>, RE::NiColorA>> quads;
            {
                RE::BSAutoReadLock l{ gm->cachedQuadsLock };
                for (const auto& f : gm->cachedBackgroundFXInfos)
                    if ((f.shaderFX.enabledStates.underlying() & static_cast<std::uint32_t>(RE::UIShaderColors::Flags::kBackgroundQuad)) != 0)
                        quads.emplace_back(f.renderQuad, f.shaderFX.backgroundColor);
            }
            ID3D11RenderTargetView* rtv = nullptr;
            if (quads.empty() || !EnsureLike(g_ownSpare, a_pic) || FAILED(g_device->CreateRenderTargetView(g_ownSpare, nullptr, &rtv))) return 0;
            const float none[4]{};
            g_context->ClearRenderTargetView(rtv, none);
            rtv->Release();
            D3D11_TEXTURE2D_DESC d{};
            a_pic->GetDesc(&d);
            const float w = static_cast<float>(d.Width), h = static_cast<float>(d.Height);
            for (const auto& [q, c] : quads) {
                const float x0 = 2 * (a_vp.TopLeftX + q.left * a_vp.Width) / w - 1, x1 = 2 * (a_vp.TopLeftX + q.right * a_vp.Width) / w - 1;
                const float y0 = 1 - 2 * (a_vp.TopLeftY + q.top * a_vp.Height) / h, y1 = 1 - 2 * (a_vp.TopLeftY + q.bottom * a_vp.Height) / h;
                const float corners[4][4]{ { x0, y0, 0, 1 }, { x1, y0, 0, 1 }, { x0, y1, 0, 1 }, { x1, y1, 0, 1 } };
                const float colour[4]{ c.r, c.g, c.b, c.a };
                blit::DrawSolid(g_context, g_ownSpare, corners, colour);
            }
            if (!blit::DrawPremultipliedOver(g_context, a_pic, g_ownSpare)) return 0;
            std::swap(a_pic, g_ownSpare);
            return static_cast<int>(quads.size());
        }
        // [Scope] bGameReticle: NGVR's reticle menu (GameReticle.cpp) draws with the HUD's renderer, onto nothing, and its picture is
        // kept apart: a square round its movie's middle, as tall as the movie (ScopeMenu.swf's stage is 1280 by 720, NoBorder), with
        // mipmaps for the scope's small picture. The target is then put back as the menus before it left it, so nothing of it shows on
        // the HUD's overlay, a panel or the flat window. A target NGVR can't copy, it isn't drawn into (the call's result is unused,
        // 0x141a82025).
        // The game may draw the menu twice a Present, the first draw empty (gew8, gew9: from about 8 s into a run, the same target,
        // thread and flag), and a change of frame reaches the drawing a draw or more late (gov7). So the picture is the largest of
        // each channel over the draws after a change, the first kSkip of them left out: an empty draw adds nothing. The movie stands
        // still on its frame, so after kKeep draws it isn't drawn again until the frame changes.
        struct GameReticleImage
        {
            ID3D11Texture2D*          tex = nullptr;   // the picture, with mipmaps
            ID3D11ShaderResourceView* srv = nullptr;
            ID3D11Texture2D*          crop = nullptr;  // one draw's square
            std::uint64_t             seen = 0;        // the Present count the game last asked the menu to draw at
            int                       frame = -1;      // the overlay's frame drawn since the last change
            int                       draws = 0;       // draws of it since
            int                       kept = 0;        // of those, in the picture
            int                       said = 0;
            std::uint32_t             dumped = 0;      // [Debug] bDumpGameReticles: the frames kept as bmp, a bit each
        };
        constexpr int kSkip = 6, kKeep = 40, kUsable = 12;
        GameReticleImage g_gameReticle;
        ID3D11Texture2D* g_reticleBelow = nullptr;   // the target as the menus before NGVR's reticle menu left it
        DXGI_FORMAT Typed(DXGI_FORMAT a_format)
        {
            switch (a_format) {
            case DXGI_FORMAT_R8G8B8A8_TYPELESS: return DXGI_FORMAT_R8G8B8A8_UNORM;
            case DXGI_FORMAT_B8G8R8A8_TYPELESS: return DXGI_FORMAT_B8G8R8A8_UNORM;
            case DXGI_FORMAT_R10G10B10A2_TYPELESS: return DXGI_FORMAT_R10G10B10A2_UNORM;
            case DXGI_FORMAT_R16G16B16A16_TYPELESS: return DXGI_FORMAT_R16G16B16A16_FLOAT;
            default: return a_format;
            }
        }
        void ReleaseGameReticle(GameReticleImage& a_g)
        {
            if (a_g.srv) { a_g.srv->Release(); a_g.srv = nullptr; }
            if (a_g.tex) { a_g.tex->Release(); a_g.tex = nullptr; }
            if (a_g.crop) { a_g.crop->Release(); a_g.crop = nullptr; }
        }
        // [Debug] bDumpGameReticles: the picture's alpha, its mean, read back (a stall: dumping only).
        double MeanAlpha(ID3D11Texture2D* a_tex)
        {
            D3D11_TEXTURE2D_DESC sd{};
            a_tex->GetDesc(&sd);
            sd.MipLevels = 1; sd.BindFlags = 0; sd.MiscFlags = 0; sd.Usage = D3D11_USAGE_STAGING; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            ID3D11Texture2D* st = nullptr;
            if (FAILED(g_device->CreateTexture2D(&sd, nullptr, &st))) return -1;
            g_context->CopySubresourceRegion(st, 0, 0, 0, 0, a_tex, 0, nullptr);
            D3D11_MAPPED_SUBRESOURCE m{};
            std::uint64_t sum = 0;
            if (SUCCEEDED(g_context->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
                for (UINT y = 0; y < sd.Height; ++y) {
                    const auto* row = static_cast<const std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch;
                    for (UINT x = 0; x < sd.Width; ++x) sum += row[4 * x + 3];
                }
                g_context->Unmap(st, 0);
            }
            st->Release();
            return static_cast<double>(sum) / (255.0 * sd.Width * sd.Height);
        }
        std::uint64_t ReticleMenuRender(RE::IMenu* a_menu, bool a_flag, std::uint64_t a_r8)
        {
            const auto& s = GetSettings();
            auto& g = g_gameReticle;
            g.seen = g_frames;
            const int shown = gamereticle::Shown();
            if (shown != g.frame) { g.frame = shown; g.draws = 0; g.kept = 0; }
            if (g.tex && g.kept >= kKeep) return 0;   // still on its frame: the picture stands
            ID3D11RenderTargetView* layerRtv = nullptr;
            if (g_context) g_context->OMGetRenderTargets(1, &layerRtv, nullptr);
            ID3D11Resource* res = nullptr;
            if (layerRtv) layerRtv->GetResource(&res);
            ID3D11Texture2D* layer = nullptr;
            if (res) { res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&layer)); res->Release(); }
            D3D11_TEXTURE2D_DESC ld{};
            if (layer) layer->GetDesc(&ld);
            const bool usable = layer && g_device && ld.SampleDesc.Count == 1 && ld.ArraySize == 1 && blit::Init(g_device) && EnsureLike(g_reticleBelow, layer);
            if (!usable) {
                if (g.said == 0) { g.said = -1; REX::WARN("stereo: [Scope] bGameReticle: the reticle menu's target can't be copied ({}): not drawn", layer ? "multisampled or an array" : "none bound"); }
                if (layer) layer->Release();
                if (layerRtv) layerRtv->Release();
                return 0;
            }
            g_context->CopyResource(g_reticleBelow, layer);
            const float none[4]{};
            g_context->ClearRenderTargetView(layerRtv, none);
            const auto r = (*g_menuRender)(a_menu, a_flag, a_r8);
            UINT viewports = 1;
            D3D11_VIEWPORT vp{};
            g_context->RSGetViewports(&viewports, &vp);   // the movie's, as it drew
            const UINT side = std::min({ static_cast<UINT>(vp.Height + 0.5f), ld.Height, ld.Width });
            const UINT x0 = static_cast<UINT>(std::clamp(vp.TopLeftX + 0.5f * (vp.Width - static_cast<float>(side)), 0.0f, static_cast<float>(ld.Width - side)));
            const UINT y0 = static_cast<UINT>(std::clamp(vp.TopLeftY + 0.5f * (vp.Height - static_cast<float>(side)), 0.0f, static_cast<float>(ld.Height - side)));
            const DXGI_FORMAT format = Typed(ld.Format);
            if (g.tex) {
                D3D11_TEXTURE2D_DESC td{};
                g.tex->GetDesc(&td);
                if (td.Width != side || td.Format != format) { ReleaseGameReticle(g); g.kept = 0; }
            }
            if (!g.tex && side > 0) {
                D3D11_TEXTURE2D_DESC td{};
                td.Width = td.Height = side;
                td.MipLevels = 0;   // all of them
                td.ArraySize = 1;
                td.Format = format;
                td.SampleDesc = { 1, 0 };
                td.Usage = D3D11_USAGE_DEFAULT;
                td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
                td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
                D3D11_TEXTURE2D_DESC cd = td;
                cd.MipLevels = 1;
                cd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                cd.MiscFlags = 0;
                if (FAILED(g_device->CreateTexture2D(&td, nullptr, &g.tex)) || FAILED(g_device->CreateShaderResourceView(g.tex, nullptr, &g.srv)) ||
                    FAILED(g_device->CreateTexture2D(&cd, nullptr, &g.crop))) {
                    ReleaseGameReticle(g);
                    REX::WARN("stereo: [Scope] bGameReticle: no picture for the overlay ({} square, format {})", side, static_cast<int>(ld.Format));
                }
            }
            if (g.tex && ++g.draws > kSkip) {
                const D3D11_BOX box{ x0, y0, 0, x0 + side, y0 + side, 1 };
                g_context->CopySubresourceRegion(g.crop, 0, 0, 0, 0, layer, 0, &box);
                blit::DrawMax(g_context, g.crop, g.tex, g.kept == 0);
                g_context->GenerateMips(g.srv);
                ++g.kept;
                if (g.said >= 0 && g.said < 2) {
                    ++g.said;
                    REX::INFO("stereo: [Scope] bGameReticle: the overlay's frame {} kept (viewport {:.0f} {:.0f} {:.0f}x{:.0f}, a {} square at {} {} of the {}x{} "
                        "target, format {})", g.frame, vp.TopLeftX, vp.TopLeftY, vp.Width, vp.Height, side, x0, y0, ld.Width, ld.Height, static_cast<int>(ld.Format));
                }
                if (s.dumpGameReticles && (g.kept == 1 || g.kept == 2 || g.kept == kKeep))
                    REX::INFO("stereo: [Scope] bGameReticle: frame {} after {} draws, {} kept: this draw's alpha {:.4f}, the picture's {:.4f}", g.frame, g.draws, g.kept,
                        MeanAlpha(g.crop), MeanAlpha(g.tex));
                if (s.dumpGameReticles && g.kept == kKeep && g.frame >= 0 && g.frame < 32 && !(g.dumped & (1u << g.frame))) {
                    g.dumped |= 1u << g.frame;
                    // Its first mip in a texture of one: DumpBmp's CopyResource needs the same mips (gew10's were empty).
                    if (auto* const one = CloneLike(g.tex, 0, D3D11_USAGE_DEFAULT, 0)) {
                        g_context->CopySubresourceRegion(one, 0, 0, 0, 0, g.tex, 0, nullptr);
                        DumpBmp(one, DumpDir() / std::format("game-reticle-{:02}.bmp", g.frame));
                        DumpBmp(one, DumpDir() / std::format("game-reticle-{:02}a.bmp", g.frame), true);
                        one->Release();
                    }
                }
            }
            g_context->CopyResource(layer, g_reticleBelow);
            layer->Release();
            layerRtv->Release();
            return r;
        }
        // [Scope] bGameReticle: the overlay's picture of a_frame, once settled, while the game still asks for the menu (this frame or the last).
        ID3D11ShaderResourceView* GameReticlePicture(int a_frame)
        {
            const auto& g = g_gameReticle;
            return g.srv && g.seen && g_frames - g.seen <= 2 && g.frame == a_frame && g.kept >= kUsable ? g.srv : nullptr;
        }
        std::uint64_t OwnMenuRender(RE::IMenu* a_menu, bool a_flag, std::uint64_t a_r8)
        {
            const auto& s = GetSettings();
            if (a_menu && std::string_view{ a_menu->menuName.c_str() ? a_menu->menuName.c_str() : "" } == menus::kNgvrReticleMenu)
                return ReticleMenuRender(a_menu, a_flag, a_r8);
            int which = -1;
            if (a_menu)
                for (int i = 0; i < kOwnImages && i < static_cast<int>(s.ownImageMenus.size()); ++i)
                    if (a_menu->menuName == s.ownImageMenus[i].c_str()) { which = i; break; }
            const auto draws = g_drawCalls;   // counted only while the context's draws are hooked; the menu's own, read before any blit here
            const auto say = [&](std::uint64_t a_drawn, std::string_view a_what) {
                if (g_uiBindTrace && GetSettings().traceMenuDisplay) REX::INFO("uibind: {} drawn, {} draws{}", a_menu ? a_menu->menuName.c_str() : "?", a_drawn, a_what);
            };
            auto* rd = RE::BSGraphics::GetRendererData();
            auto* layer = rd && s.menuLayer >= 0 && s.menuLayer < 101 ? reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[s.menuLayer].texture) : nullptr;
            auto* layerRtv = layer ? reinterpret_cast<ID3D11RenderTargetView*>(rd->renderTargets[s.menuLayer].rtView) : nullptr;
            ID3D11RenderTargetView* bound = nullptr;
            if (which >= 0 && g_context) g_context->OMGetRenderTargets(1, &bound, nullptr);
            if (bound) bound->Release();
            auto& o = g_ownImages[std::max(which, 0)];
            // Only into the menus' layer: a menu drawn anywhere else (an offscreen renderer's) is left as it is.
            if (which < 0 || !layerRtv || bound != layerRtv || !blit::Init(g_device) || !EnsureLike(g_ownBelow, layer) || !EnsureLike(o.tex, layer)) {
                if (which >= 0 && o.said == 0) {
                    o.said = -1;
                    REX::WARN("stereo: [UI] sOwnImageMenus: {} isn't drawn into the menus' layer {} here: its own picture not kept", s.ownImageMenus[which], s.menuLayer);
                }
                const auto r = (*g_menuRender)(a_menu, a_flag, a_r8);
                say(g_drawCalls - draws, "");
                return r;
            }
            g_context->CopyResource(g_ownBelow, layer);
            const float none[4]{};
            g_context->ClearRenderTargetView(layerRtv, none);
            const auto r = (*g_menuRender)(a_menu, a_flag, a_r8);
            const auto drawn = g_drawCalls - draws;
            UINT viewports = 1;
            D3D11_VIEWPORT vp{};
            g_context->RSGetViewports(&viewports, &vp);   // the movie's, as it drew
            // [UI] iOwnImageHoldFrames: a draw cut short, under half the draws of the last picture kept (this frame or the one before), keeps
            // that picture. As a hint's text changes the sleep menu draws 1 of its 7 here (bed20: 1 draw in each frame of a hover change, 7
            // or 8 in the others), so its own picture was its lines alone and the small panel's text blinked out (bed16 to bed18, six of six
            // hover changes); the window had it all, so the rest is drawn elsewhere in that frame (inferred). A script's box is drawn here
            // twice a frame, 0 draws then 4 (mbx5): the first is held, the second kept, each frame. Never more than that many in a row: a
            // menu that's really drawn with less shows so.
            const bool hold = s.ownImageHoldFrames > 0 && o.draws > 2 && drawn * 2 < o.draws && o.at + 1 >= g_frames && o.held < s.ownImageHoldFrames;
            if (hold) {
                ++o.held;
                if (drawn > 0 && o.heldSaid < 20) {   // each menu's own 20; not a twice-drawn box's empty pass, every frame
                    ++o.heldSaid;
                    REX::INFO("stereo: [UI] iOwnImageHoldFrames: {} drawn with {} draws where its picture had {}: that picture kept, frame {} ({} in a row)",
                        s.ownImageMenus[which], drawn, o.draws, g_frames, o.held);
                }
            } else {
                g_context->CopyResource(o.tex, layer);
                o.draws = drawn;
                o.held = 0;
            }
            if (static int s_dumped = 0; s.dumpTargets && s.traceMenuDisplay && g_uiBindTrace && s_dumped < 2) {   // [Debug] the layer under the menu, as the game drew it
                DumpBmp(g_ownBelow, DumpDir() / std::format("own-below-{}.bmp", s_dumped));
                DumpBmp(g_ownBelow, DumpDir() / std::format("own-below-{}a.bmp", s_dumped), true);
                ++s_dumped;
            }
            const bool over = blit::DrawPremultipliedOver(g_context, layer, g_ownBelow);
            g_context->CopyResource(layer, g_ownBelow);
            const int quads = hold ? 0 : BackgroundQuads(a_menu, o.tex, vp);   // a picture kept has its quads
            o.at = g_frames;
            if (o.said >= 0 && o.said < 3) {
                ++o.said;
                REX::INFO("stereo: [UI] sOwnImageMenus: {}'s own picture kept as it drew into the menus' layer ({} draws, viewport {:.0f} {:.0f} {:.0f}x{:.0f}), {} background quads "
                    "under it, frame {}{}", s.ownImageMenus[which], drawn, vp.TopLeftX, vp.TopLeftY, vp.Width, vp.Height, quads, g_frames,
                    over ? "" : ": the menus under it NOT put back");
            }
            say(drawn, ", its own picture kept");
            return r;
        }
        void InstallOwnImageHook()
        {
            const auto& s = GetSettings();
            if (s.ownImageMenus.empty() && !s.scopeGameReticle && !s.dumpGameReticles) return;   // [Scope] bGameReticle's menu needs it too
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 } || !callsite::CallsTo(2284760, 0x105, 2287380)) {
                REX::WARN("stereo: [UI] sOwnImageMenus: the game's menu drawing isn't as read in 1.11.240: no menu's own picture kept");
                return;
            }
            static REL::THook<MenuRender_t> hook{ "a menu's movie drawn", REL::ID{ 2284760 }, 0x105, &OwnMenuRender };
            g_menuRender = &hook;
            const bool ok = hook.Init() && hook.Enable();
            REX::INFO("stereo: [UI] sOwnImageMenus: the menus' drawing {} ({} named)", ok ? "hooked" : "NOT hooked", s.ownImageMenus.size());
            if (!ok) g_menuRender = nullptr;
        }
        // [UI] sOwnImageMenus: the named menu's own picture, if one was kept this frame or the last.
        ID3D11Texture2D* OwnImageFor(std::string_view a_menu)
        {
            const auto& s = GetSettings();
            if (a_menu.empty()) return nullptr;
            for (int i = 0; i < kOwnImages && i < static_cast<int>(s.ownImageMenus.size()); ++i)
                if (s.ownImageMenus[i] == a_menu) {
                    const auto& o = g_ownImages[i];
                    return o.tex && o.at && g_frames - o.at <= 2 ? o.tex : nullptr;
                }
            return nullptr;
        }
        // [UI] bMenuTurns, first thing at Present, before anything reads the menus' layer: with menus kept from this frame's earlier turns,
        // the last turn over them, and all of them copied back into the layer as they are. The next frame's turns start from nothing.
        void FinishTurns()
        {
            const auto& s = GetSettings();
            auto* rd = RE::BSGraphics::GetRendererData();
            const int kept = g_turnsKept;
            g_turnsKept = 0;
            g_turnEnded = false;
            if (!s.menuTurns || !s.freshLayers || kept <= 0 || !g_turnsTex || !rd || !g_context || !g_device || s.menuLayer < 0 || s.menuLayer >= 101) return;
            auto* rtv = reinterpret_cast<ID3D11RenderTargetView*>(rd->renderTargets[s.menuLayer].rtView);
            auto* tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[s.menuLayer].texture);
            if (!rtv || !tex) return;
            KeepTurn(g_context, tex, rtv);
            const bool done = g_turnsKept > 0;   // the last turn kept too
            if (done) g_context->CopyResource(tex, g_turnsTex);
            ClearTurns(g_context);
            g_turnsKept = 0;
            static int s_said = 0;
            if (s_said < 5) { ++s_said; REX::INFO("stereo: [UI] bMenuTurns: {} menu turns kept this frame, laid over each other in the menus' layer{}", kept + 1, done ? "" : ": FAILED"); }
        }

        void CarryUiLayers()
        {
            const auto& s = GetSettings();
            auto* rd = RE::BSGraphics::GetRendererData();
            if (!s.freshLayers || !rd || !g_context) return;
            auto carry = [&](int a_idx, bool a_keepCopy) {
                if (a_idx < 0 || a_idx >= 101) return;
                auto* tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[a_idx].texture);
                auto* rtv = reinterpret_cast<ID3D11RenderTargetView*>(rd->renderTargets[a_idx].rtView);
                if (!tex || !rtv) return;
                if (g_layersDumpNow && s.dumpTargets) {
                    DumpBmp(tex, DumpDir() / std::format("present-rt{:02}.bmp", a_idx));
                    DumpBmp(tex, DumpDir() / std::format("present-rt{:02}a.bmp", a_idx), true);
                }
                if (a_keepCopy) {
                    auto*& copy = g_uiCopy[a_idx];
                    D3D11_TEXTURE2D_DESC td{}, cd{};
                    tex->GetDesc(&td);
                    if (copy) { copy->GetDesc(&cd); if (cd.Width != td.Width || cd.Height != td.Height || cd.Format != td.Format) { copy->Release(); copy = nullptr; } }
                    if (!copy) copy = CloneLike(tex, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, D3D11_USAGE_DEFAULT, 0);
                    if (!copy) return;
                    g_context->CopyResource(copy, tex);
                    const bool first = !s.hudLayers.empty() && a_idx == s.hudLayers.front();
                    if (first && s.modelLayer >= 0 && s.modelLayer < 101 && s.modelLayer != a_idx && ModelMenuOpen(s.modelLayerMenus)) {
                        // The models are drawn across the whole of their target, which is stretched over the whole layer, as the flat screen has it,
                        // and shown only inside sModelLayerRegion, as the flat screen clips them to the workshop row's brackets.
                        if (auto* models = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[s.modelLayer].texture)) {
                            D3D11_TEXTURE2D_DESC md{};
                            models->GetDesc(&md);
                            const float* f = s.modelLayerRegion;
                            const float src[4]{ f[0] * md.Width, f[1] * md.Height, f[2] * md.Width, f[3] * md.Height };
                            const float dst[4]{ f[0] * td.Width, f[1] * td.Height, f[2] * td.Width, f[3] * td.Height };
                            if (f[2] > 0 && f[3] > 0) blit::Draw(g_context, models, copy, false, dst, false, true, src);
                        }
                    }
                    if (first && !(s.flatOnPanel && MenuNeedsPanel())) handhud::TakePieces(g_context, g_device, copy);
                    blit::WithMips(g_context, copy, g_uiMips[a_idx]);
                }
                const float none[4]{ 0, 0, 0, 0 };
                g_context->ClearRenderTargetView(rtv, none);
            };
            for (int idx : s.hudLayers) carry(idx, true);
            if (std::find(s.hudLayers.begin(), s.hudLayers.end(), s.menuLayer) == s.hudLayers.end()) carry(s.menuLayer, false);
            g_layersDumpNow = false;
        }

        void CopyBackBufferTo(ID3D11Texture2D*& a_dst, bool& a_valid)
        {
            if (!g_device) return;
            auto* rd = RE::BSGraphics::GetRendererData();
            auto* sc = rd ? reinterpret_cast<IDXGISwapChain*>(rd->renderWindow[0].swapChain) : nullptr;
            if (!sc) return;
            ID3D11Texture2D* bb = nullptr;
            if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb))) || !bb) return;
            if (a_dst) {   // the back buffer resized or changed format: CopyResource would do nothing, and the copy would be last size's frame
                D3D11_TEXTURE2D_DESC have{}, want{};
                a_dst->GetDesc(&have);
                bb->GetDesc(&want);
                if (have.Width != want.Width || have.Height != want.Height || have.Format != want.Format) { a_dst->Release(); a_dst = nullptr; a_valid = false; }
            }
            if (!a_dst) a_dst = CloneLike(bb, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, D3D11_USAGE_DEFAULT, 0);
            if (a_dst) { g_context->CopyResource(a_dst, bb); a_valid = true; }
            bb->Release();
        }

        // ---- true stereo: the world rendered once per eye ----------------------------------------------------------
        ID3D11Texture2D* g_eyeTex[2]{};
        bool             g_eyeValid[2]{};
        std::uint64_t    g_pollsAtWorldStart = 0;
        std::uint64_t    g_cameraUpdatesAtWorldStart = 0;
        int              g_eyeIndex = 0;

        // [Debug] bKeepLeftLists (lever 1's spike): the batch renderers clear each list of passes as they draw it when their
        // autoClearPasses (BSBatchRenderer +0x350) is set (FUN_14221f620 zeroes the list's head after drawing it, FUN_142220ac0 a
        // geometry group's). With it off through the left eye's draw, its lists stay for the right eye to draw again, if the right eye
        // doesn't cull and accumulate its own (sSkipStage). The two accumulators are at 0x143e622a8 and 0x143e622b0 (MainAccum's head
        // clears both), each with its batch renderer at +0xC8. Reading the geometry groups off the batch renderer's +0x358 as CommonLibF4 lays
        // them out crashed (lvk1 to lvk3), so only the two batch renderers are set; that alone left the lists emptied (lvk4 to lvk6),
        // and with the groups' own (KeepGroup) the game hangs at the right eye's first frame (lvk7 to lvk9), likely a pass the right
        // eye accumulates again being linked into a list that still holds it.
        struct KeptGroup { std::byte* br = nullptr; bool was = false; };
        KeptGroup g_keptGroups[32];
        void SetAutoClear(bool a_on)
        {
            static bool s_logged = false;
            int set = 0;
            for (const std::uintptr_t at : { 0x3e622a8u, 0x3e622b0u }) {
                auto* const accum = *REL::Relocation<std::byte**>{ REL::Offset{ at } }.get();
                if (!accum) continue;
                auto* const br = accum + 0xC8;
                *reinterpret_cast<bool*>(br + 0x350) = a_on;
                ++set;
            }
            // And the geometry groups' own batch renderers (each made with its own flag, 0x142220a7d), as the left eye's draw met them.
            for (auto& kept : g_keptGroups) {
                if (!kept.br) break;
                *reinterpret_cast<bool*>(kept.br + 0x350) = a_on ? kept.was : false;
                ++set;
            }
            if (a_on) std::ranges::fill(g_keptGroups, KeptGroup{});
            static int s_said = 0;
            if (!s_logged || (a_on && s_said < 3)) { s_logged = true; if (a_on) ++s_said; REX::INFO("stereo: bKeepLeftLists: autoClearPasses {} on {} batch renderers", a_on, set); }
        }
        // A geometry group's batch renderer (the accumulator's +0x420 + index * 8, then its first word), its flag off for the left eye.
        void KeepGroup(std::uint64_t a_accum, std::int64_t a_index)
        {
            if (!a_accum || a_index < 0 || a_index > 22) return;
            auto* const group = *reinterpret_cast<std::byte**>(a_accum + 0x420 + a_index * 8);
            auto* const br = group ? *reinterpret_cast<std::byte**>(group) : nullptr;
            if (!br) return;
            for (auto& kept : g_keptGroups) {
                if (kept.br == br) return;
                if (!kept.br) {
                    kept = { br, *reinterpret_cast<bool*>(br + 0x350) };
                    *reinterpret_cast<bool*>(br + 0x350) = false;
                    return;
                }
            }
        }
        // [Debug] bLogImagespace with bTraceStages (which counts the draws): each eye's image-space pass's draws, and the two interface calls' within it.
        std::uint64_t g_isDraws[3][3]{};   // [eye][the pass, interface 0, interface 1]
        void TraceLightFlag(const char* a_when, const char* a_where);
        bool g_maskHooked = false;    // [Debug] fMaskRightEye: ClearDepthStencilView is hooked
        bool g_borrowReady = false;   // [Stereo] bBorrowRightEye: the shaders are made and ClearDepthStencilView is hooked
        bool g_borrowThisEye = false; // the right eye's world render, borrowing from the left eye
        // [Stereo] bBorrowBeforeForward: the eye whose world render is running (0, 1; -1 outside both), how often each reached the game's
        // forward stage, and whether this frame's left eye was kept before it and the right eye composed before its own.
        int g_eyeWorld = -1;
        int g_forwardFires[2]{};
        bool g_forwardHooked = false;
        bool g_keptBeforeForward = false;
        bool g_composedBeforeForward = false;
        // [Debug] sPixelTrace: the eye's size is the main depth's, so only targets that size are watched.
        void PixelTraceBegin(int a_eye)
        {
            D3D11_TEXTURE2D_DESC desc{};
            if (auto* depth = MainDepthTexture()) depth->GetDesc(&desc);
            pixeltrace::EyeBegin(a_eye, g_dumpPending, desc.Width, desc.Height);
        }
        void LogBorrowed();
        constexpr int kAoNormalsSlot = 20;   // 1.11.240: the G-buffer's normals (R16G16_UNORM), which the AO reads (lk31)
        constexpr int kWaterTargetSlot = 24;   // 1.11.240: the G-buffer's fourth target (R8G8B8A8), which the forward stage's water reads (wtp5, bft24)
        ID3D11Texture2D* GameTarget(RE::BSGraphics::RendererData* a_rd, int a_slot)
        {
            return a_rd && a_slot >= 0 && a_slot < static_cast<int>(std::size(a_rd->renderTargets)) ? reinterpret_cast<ID3D11Texture2D*>(a_rd->renderTargets[a_slot].texture) : nullptr;
        }
        // [Stereo] bBorrowHighlight: the mask the game's VATS and workshop highlight draws what it lights into, at the end of each eye's world
        // render, and its image-space outline reads. Null with the setting off.
        ID3D11Texture2D* HighlightMask(RE::BSGraphics::RendererData* a_rd)
        {
            const auto& s = GetSettings();
            auto* const manager = RE::BSGraphics::RenderTargetManager::GetSingleton();
            if (!s.borrowHighlight || !manager || s.borrowHighlightTarget < 0) return nullptr;
            const int slot = static_cast<int>(manager->GetRenderTargetPlatformID(static_cast<std::size_t>(s.borrowHighlightTarget)));
            auto* const mask = GameTarget(a_rd, slot);
            static bool s_logged = false;
            if (!s_logged && mask) {
                s_logged = true;
                D3D11_TEXTURE2D_DESC d{};
                mask->GetDesc(&d);
                REX::INFO("borrow: the highlight's mask, logical target {}, is slot {}: {}x{}, format {}", s.borrowHighlightTarget, slot, d.Width, d.Height, static_cast<int>(d.Format));
            }
            return mask;
        }
        // The renderer's cache entry for the world camera as the eye being drawn has it: the one with the jitter, which EvaluateDlss
        // reads, else the other. Pointers into the cache, good until the next eye.
        borrow::Camera EyeCamera()
        {
            auto* const camera = RE::Main::WorldRootCamera();
            char* e = camera ? CameraEntry(camera, true) : nullptr;
            if (!e && camera) e = CameraEntry(camera, false);
            if (!e) return {};
            // +0x150 and +0x21c: this frame's view-projection and position for the motion vectors; +0x190 and +0x228: the eye's own last
            // frame's, which HookedShiftCameras keeps per eye.
            return { reinterpret_cast<const float*>(e + 0x110), reinterpret_cast<const float*>(e + 0x90), reinterpret_cast<const float*>(e + 0x210),
                     reinterpret_cast<const float*>(e + 0x150), reinterpret_cast<const float*>(e + 0x21c), reinterpret_cast<const float*>(e + 0x190),
                     reinterpret_cast<const float*>(e + 0x228), g_firstInWorldNow };
        }
        bool g_maskThisEye = false;   // the right eye's world render, in a masked window
        int g_maskClears = 0;         // clears of the main depth seen in this eye
        std::chrono::steady_clock::time_point g_tImageStart{};
        RE::NiTransform  g_headLocal;              // the camera root's transform before the eyes were applied
        RE::NiFrustum    g_headFrustum;
        float            g_headFirstPerson[3]{};   // the first-person camera's position before the eyes were applied
        bool             g_scopeRendered = false;  // the scope's world render ran this frame, before the left eye's

        // DrawWorld::Move1stPersonToOrigin (2318293) draws the arms and the weapon in their own space near the world origin,
        // from a camera that shares the world camera's rotation and frustum but takes its position from these three floats.
        float* FirstPersonCameraPosition() { return reinterpret_cast<float*>(REL::ID{ 2712911 }.address()); }

        // [Debug] iTraceAfterPause: the world renders after the game unpauses (the Pip-Boy closing, say), a line each, to catch the hands
        // drawn somewhere else for a moment. Two ways that could happen: the hands not placed that frame, or placed and then moved again before
        // the eyes draw them. The game sets the first-person camera's floats in Main::OnIdle (ID 2228974, 0x140c3910e) from the first-person
        // state's position before the render, and ApplyEye replaces them with the head the hands were placed from, or keeps the game's when
        // they weren't. Its other writer, 0x1401dbdb0, is a static initializer.
        struct PauseTrace
        {
            bool         wasPaused = false;
            int          left = 0, index = 0;
            int          cameraState = -1, weaponState = -1;
            const char*  hands = "";
            bool         culled = false, handFound = false;
            float        game[3]{}, drew[3]{};
            RE::NiPoint3 placed, afterLeft;
        } g_pauseTrace;
        RE::NiAVObject* GunHandNode()
        {
            auto* const p = RE::PlayerCharacter::GetSingleton();
            auto* const fp = p ? p->firstPerson3D.get() : nullptr;
            static const RE::BSFixedString& s_right = Forever<RE::BSFixedString>("RArm_Hand");
            static const RE::BSFixedString& s_left = Forever<RE::BSFixedString>("LArm_Hand");
            return fp ? fp->GetObjectByName(GetSettings().gunHand == 0 ? s_left : s_right) : nullptr;
        }

        // [Debug] bDumpFirstPersonTree: the first-person skeleton, a line per node.
        void LogTree(RE::NiAVObject* a_obj, int a_depth)
        {
            if (!a_obj || a_depth > 60) return;
            const auto& lt = a_obj->local.translate;
            const auto& wt = a_obj->world.translate;
            const auto& r = a_obj->world.rotate;
            const auto* const collision = a_obj->collisionObject.get();
            REX::INFO("tree {:{}}{} '{}' culled {} local ({:.2f} {:.2f} {:.2f}) world ({:.2f} {:.2f} {:.2f}) x({:.2f} {:.2f} {:.2f}) y({:.2f} {:.2f} {:.2f}) z({:.2f} {:.2f} {:.2f}){}{}", "", a_depth, a_obj->GetRTTI() ? a_obj->GetRTTI()->GetName() : "?", a_obj->name.c_str(), a_obj->GetAppCulled(),
                lt.x, lt.y, lt.z, wt.x, wt.y, wt.z, r.entry[0].x, r.entry[0].y, r.entry[0].z, r.entry[1].x, r.entry[1].y, r.entry[1].z, r.entry[2].x, r.entry[2].y, r.entry[2].z,
                collision ? "; collision " : "", collision && collision->GetRTTI() ? collision->GetRTTI()->GetName() : "");
            if (auto* n = a_obj->IsNode()) {
                for (auto& c : n->children) LogTree(c.get(), a_depth + 1);
            }
        }

        // [Debug] bDumpLights: each light node under a_obj, with the names of its parents, where it is and which way its axes point.
        void LogLights(RE::NiAVObject* a_obj, const char* a_tree, int a_depth = 0)
        {
            if (!a_obj || a_depth > 80) return;
            const char* rtti = a_obj->GetRTTI() ? a_obj->GetRTTI()->GetName() : "";
            if (std::string_view(rtti).find("Light") != std::string_view::npos) {
                std::string path;
                for (auto* up = a_obj->parent; up && path.size() < 400; up = up->parent) path = std::string(up->name.c_str()) + (path.empty() ? "" : " > ") + path;
                const auto& wt = a_obj->world.translate;
                const auto& r = a_obj->world.rotate;
                REX::INFO("lights: {} {} '{}' culled {} under {} world ({:.1f} {:.1f} {:.1f}) x({:.2f} {:.2f} {:.2f}) y({:.2f} {:.2f} {:.2f}) z({:.2f} {:.2f} {:.2f})", a_tree, rtti,
                    a_obj->name.c_str(), a_obj->GetAppCulled(), path, wt.x, wt.y, wt.z, r.entry[0].x, r.entry[0].y, r.entry[0].z, r.entry[1].x, r.entry[1].y, r.entry[1].z, r.entry[2].x, r.entry[2].y, r.entry[2].z);
            }
            if (auto* n = a_obj->IsNode())
                for (auto& c : n->children) LogLights(c.get(), a_tree, a_depth + 1);
        }

        math::Mat3 RowsToMat(const RE::NiMatrix3& m)   // NiMatrix3 rows are the local axes: transpose into column form
        {
            math::Mat3 r;
            for (int i = 0; i < 3; ++i) { r.m[0][i] = m.entry[i].x; r.m[1][i] = m.entry[i].y; r.m[2][i] = m.entry[i].z; }
            return r;
        }

        // While this is set the game rebuilds the world camera's frustum from its FOV setting and the screen's aspect:
        // once in DrawWorld::Begin and twice in Render_PreUI, just before the renderer makes its matrices. A frustum
        // written beforehand is gone by then. Clear, the camera keeps what it was given and the first-person camera
        // copies it from there. Put back after the eye renders; nothing else sets it again until the game's settings do.
        bool& GameFovSetsFrustum()
        {
            static REL::Relocation<bool*> flag{ REL::ID{ 4784627 } };
            return *flag.get();
        }

        // [Debug] bTraceCull. FUN_1417fe9e0 (Address Library 2276370) takes a camera and builds cull planes from its frustum at +0x160 and its
        // world transform at +0x70; the main loop's cull functions 2317489 and 2317490 call it from these seven places (re/text.asm). Also
        // sampled: the camera between renders, after ApplyEye(-1), as the frame's render starts, after the game's own Begin, and the camera the sun's
        // cascades are fitted to (slot 14 of BSShadowDirectionalLight).
        namespace culltrace
        {
            struct Range
            {
                std::uint32_t n = 0, otherCamera = 0;
                float topMin = 1e9f, topMax = -1e9f, bottomMin = 1e9f, bottomMax = -1e9f;
            };
            constexpr std::uintptr_t kSites[]{ 0x21bc2f7, 0x21bc3af, 0x21bc706, 0x21bc7d2, 0x21bcb5c, 0x21bcb72, 0x21bcc5e };
            constexpr int kSiteCount = static_cast<int>(std::size(kSites));
            constexpr int kSunFit = 2;
            constexpr int kPoints = 3 + kSiteCount;   // 0 between renders, 1 as a render starts, 2 the sun's cascade fit, then the sites
            Range g_range[2][kPoints];
            std::uint32_t g_frames[2]{};
            std::mutex g_lock;
            std::atomic<bool> g_pipboy{ false };
            REL::THook<std::uint64_t(void*, RE::NiCamera*)>* g_hooks[kSiteCount]{};

            void Note(int a_point, const RE::NiCamera* a_cam)
            {
                if (!a_cam) return;
                const auto& f = a_cam->viewFrustum;
                std::scoped_lock lock{ g_lock };
                auto& r = g_range[g_pipboy.load() ? 1 : 0][a_point];
                ++r.n;
                if (a_cam != RE::Main::WorldRootCamera()) ++r.otherCamera;
                r.topMin = std::min(r.topMin, f.top);
                r.topMax = std::max(r.topMax, f.top);
                r.bottomMin = std::min(r.bottomMin, f.bottom);
                r.bottomMax = std::max(r.bottomMax, f.bottom);
            }

            template <int N>
            std::uint64_t Hooked(void* a_planes, RE::NiCamera* a_cam)
            {
                Note(3 + N, a_cam);
                return (*g_hooks[N])(a_planes, a_cam);
            }

            bool PipboyOpen()
            {
                auto* uiSingleton = RE::UI::GetSingleton();
                if (!uiSingleton) return false;
                for (const auto& m : menus::Stack(uiSingleton)) { if (m && m->menuName == "PipboyMenu") return true; }
                return false;
            }

            // At the start of each world render, before NGVR moves the camera.
            void RenderStarts()
            {
                if (!GetSettings().traceCull) return;
                const bool open = PipboyOpen();
                g_pipboy = open;
                {
                    std::scoped_lock lock{ g_lock };
                    ++g_frames[open ? 1 : 0];
                }
                Note(1, RE::Main::WorldRootCamera());
                static std::uint32_t s_frames = 0;
                if (++s_frames < 600) return;
                s_frames = 0;
                std::scoped_lock lock{ g_lock };
                for (int p = 0; p < 2; ++p) {
                    if (!g_frames[p]) continue;
                    std::string line;
                    for (int i = 0; i < kPoints; ++i) {
                        const auto& r = g_range[p][i];
                        if (!r.n) continue;
                        const auto name = i == 0 ? std::string{ "between" } : i == 1 ? std::string{ "start" } : i == kSunFit ? std::string{ "sun fit" } : std::format("{:x}", 0x140000000 + kSites[i - 3]);
                        line += std::format("; {} x{} top {:.3f}..{:.3f} bottom {:.3f}..{:.3f}", name, r.n, r.topMin, r.topMax, r.bottomMin, r.bottomMax);
                        if (r.otherCamera) line += std::format(" ({} another camera)", r.otherCamera);
                    }
                    REX::INFO("culltrace: Pip-Boy {}, {} renders{}", p ? "open" : "closed", g_frames[p], line);
                }
                for (auto& row : g_range) std::ranges::fill(row, Range{});
                std::ranges::fill(g_frames, 0u);
            }

            void Install()
            {
                if (!GetSettings().traceCull) return;
                static REL::THook<std::uint64_t(void*, RE::NiCamera*)> h0{ "cull planes 0", REL::Offset{ kSites[0] }, 0, &Hooked<0> };
                static REL::THook<std::uint64_t(void*, RE::NiCamera*)> h1{ "cull planes 1", REL::Offset{ kSites[1] }, 0, &Hooked<1> };
                static REL::THook<std::uint64_t(void*, RE::NiCamera*)> h2{ "cull planes 2", REL::Offset{ kSites[2] }, 0, &Hooked<2> };
                static REL::THook<std::uint64_t(void*, RE::NiCamera*)> h3{ "cull planes 3", REL::Offset{ kSites[3] }, 0, &Hooked<3> };
                static REL::THook<std::uint64_t(void*, RE::NiCamera*)> h4{ "cull planes 4", REL::Offset{ kSites[4] }, 0, &Hooked<4> };
                static REL::THook<std::uint64_t(void*, RE::NiCamera*)> h5{ "cull planes 5", REL::Offset{ kSites[5] }, 0, &Hooked<5> };
                static REL::THook<std::uint64_t(void*, RE::NiCamera*)> h6{ "cull planes 6", REL::Offset{ kSites[6] }, 0, &Hooked<6> };
                REL::THook<std::uint64_t(void*, RE::NiCamera*)>* all[]{ &h0, &h1, &h2, &h3, &h4, &h5, &h6 };
                int ok = 0;
                for (int i = 0; i < kSiteCount; ++i) { g_hooks[i] = all[i]; all[i]->Init(); ok += all[i]->Enable() ? 1 : 0; }
                REX::INFO("culltrace: {} of {} cull plane hooks installed", ok, kSiteCount);
            }
        }

        // Between renders the game culls what's in the cells from the camera's frustum (the main loop's cull and the worker jobs read it straight off the camera),
        // and everything it drops is gone from both eyes. So it holds all they can see. With the game's own, about 80 by 50 degrees, looking up by 25 lost the ground.
        // Near and far stay as the game set them.
        void PutWholeView(RE::NiCamera* a_cam)
        {
            const auto& s = GetSettings();
            auto* hs = GetHeadset();
            if (!a_cam || !hs || !s.cullWholeView || !s.useEyeFrustum) return;
            const auto& l = hs->Eye(0);
            const auto& r = hs->Eye(1);
            const auto view = math::WholeView(math::EyeTangentsFromRaw(l.left, l.right, l.top, l.bottom), math::EyeTangentsFromRaw(r.left, r.right, r.top, r.bottom), s.cullMargin);
            a_cam->viewFrustum.left = view.left;
            a_cam->viewFrustum.right = view.right;
            a_cam->viewFrustum.top = view.up;
            a_cam->viewFrustum.bottom = view.down;
        }

        // While a menu pauses the game, Main::OnIdle (2228917) takes a path that sets the camera's FOV every frame outside VATS: FUN_1421c8cc0 (2317601) on
        // the world root (Address Library 2698065), called at 0x140c3408c and 0x140c34531 (re/text.asm). That rebuilds the whole frustum from the game's FOV,
        // and the same path then culls the cells (0x140c345f7) from it. [Debug] bTraceCull with the Pip-Boy open: the cull read the game's 0.472 every frame
        // while the camera held the whole view between renders, and the ground went below 25 degrees, as before bCullWholeView. So the whole view goes back on.
        REL::THook<void(void*, float, void*, void*, bool)>* g_idleFovHooks[2]{};
        template <int N>
        void HookedIdleFov(void* a_root, float a_fov, void* a_3, void* a_4, bool a_5)
        {
            (*g_idleFovHooks[N])(a_root, a_fov, a_3, a_4, a_5);
            if (!g_stereoFrame) return;   // the last render was flat: the game's own view is right
            PutWholeView(RE::Main::WorldRootCamera());
            if (static bool s_logged[2]{}; !s_logged[N]) {
                s_logged[N] = true;
                REX::INFO("stereo: the game set the camera's FOV from its idle loop ({}), and the whole view went back on for the cull", N ? "0x140c34531" : "0x140c3408c");
            }
        }
        void InstallIdleFovHooks()
        {
            if (!GetSettings().cullWholeView) return;
            static REL::THook<void(void*, float, void*, void*, bool)> h0{ "Main::OnIdle FOV set 1", REL::Offset{ 0xc3408c }, 0, &HookedIdleFov<0> };
            static REL::THook<void(void*, float, void*, void*, bool)> h1{ "Main::OnIdle FOV set 2", REL::Offset{ 0xc34531 }, 0, &HookedIdleFov<1> };
            g_idleFovHooks[0] = &h0; g_idleFovHooks[1] = &h1;
            h0.Init(); h1.Init();
            REX::INFO("stereo: idle-loop FOV hooks {} {}", h0.Enable() ? "ok" : "FAILED", h1.Enable() ? "ok" : "FAILED");
        }

        // [Stereo] bFirstPersonInWorld (play-test items 9 and 10: the hands and weapons drawn in front of everything). DrawWorld::Begin
        // (2318286, 0x1421f0ac0) shares the depth range out by a flag (2712889, 0x143e62250). Clear, the first-person pass gets 0 to 0.01
        // (4784622 is set to the constant 0.01 at 4585284) and the world 0.01 to 1 (2712859 to the same), so the arms and the weapon are
        // over everything; set, the first person gets 0 to 1.0 (4585305) and the world 0 to 1, and the render (0x1421f3271) gives the
        // first-person camera the world camera's frustum, near plane and all, after Move1stPersonToOrigin set its near to 1. The constants
        // were read from the exe; the log below has what Begin made of them. Main::OnIdle (2228974) sets the flag each frame by calling
        // 2318348 at +0x448 with what it read from the player's behaviour graph (variable 0x11 by a virtual call, which the game's static
        // list of graph variable names calls bRenderFirstPersonInWorld: inferred, not traced). The setting passes 1 there instead.
        REL::THook<void(bool)>* g_firstInWorldHook = nullptr;
        void HookedSetFirstPersonInWorld(bool a_game)
        {
            const bool on = a_game || GetSettings().firstPersonInWorld;
            (*g_firstInWorldHook)(on);
            g_firstInWorldNow = on;
            // A line when the game's own value or what Begin last made of it changes: the first person's range, then the world's.
            static int s_game = -1;
            static float s_was[4]{ -1, -1, -1, -1 };
            const auto at = [](std::uint64_t a_id) { return *reinterpret_cast<const float*>(REL::ID{ a_id }.address()); };
            const float now[4]{ at(2712858), at(4784622), at(2712859), at(4784623) };
            if (s_game != static_cast<int>(a_game) || !std::equal(now, now + 4, s_was)) {
                s_game = a_game;
                std::copy_n(now, 4, s_was);
                REX::INFO("stereo: the game's first person in world {}, passed {}; the last frame's depth ranges: first person {:.4f} to {:.4f}, world {:.4f} to {:.4f}",
                    a_game ? 1 : 0, on ? 1 : 0, now[0], now[1], now[2], now[3]);
            }
        }
        void InstallFirstPersonInWorld()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("stereo: the first person's depth switch is only known for 1.11.240; bFirstPersonInWorld does nothing");
                return;
            }
            const auto site = REL::ID{ 2228974 }.address() + 0x448;
            const auto setter = REL::ID{ 2318348 }.address();
            const auto* body = reinterpret_cast<const std::uint8_t*>(setter);
            const auto called = callsite::Target(site);
            const auto wrote = setter + 6 + *reinterpret_cast<const std::int32_t*>(body + 2);   // mov [rip+rel32], cl; ret
            if (!callsite::Is(site, setter) || body[0] != 0x88 || body[1] != 0x0D || body[6] != 0xC3 || wrote != REL::ID{ 2712889 }.address()) {
                REX::WARN("stereo: the first person's depth switch isn't as expected ({:#x} calls {:#x}, which writes {:#x}); bFirstPersonInWorld does nothing", site, called, wrote);
                return;
            }
            static REL::THook<void(bool)> hook{ "Main::OnIdle first person in world", REL::ID{ 2228974 }, 0x448, &HookedSetFirstPersonInWorld };
            g_firstInWorldHook = &hook;
            hook.Init();
            REX::INFO("stereo: the first person's depth switch hook {}", hook.Enable() ? "installed" : "FAILED");
        }

        void CameraPlaced(RE::NiAVObject* a_root, RE::NiCamera* a_nicam, int a_eye);
        // Moves the camera root to the eye (the headset's eye-to-head offset, in the root's own axes) and sets the
        // NiCamera's frustum to the eye's projection. a_eye < 0 restores the head.
        void ApplyEye(int a_eye)
        {
            auto* cam = RE::PlayerCamera::GetSingleton();
            auto* root = cam ? cam->cameraRoot.get() : nullptr;
            auto* nicam = RE::Main::WorldRootCamera();
            if (!root || !nicam) return;
            if (a_eye < 0) {
                root->local = g_headLocal;
                nicam->viewFrustum = g_headFrustum;
                PutWholeView(nicam);
                std::copy_n(g_headFirstPerson, 3, FirstPersonCameraPosition());
            } else {
                auto* hs = GetHeadset();
                const auto& s = GetSettings();
                const auto& e = hs->Eye(a_eye);
                if (a_eye == 0) { g_headLocal = root->local; g_headFrustum = nicam->viewFrustum; }
                // eye offset: tracking x (right) -> the root's right axis; y (up) -> up; -z (forward) -> forward
                const math::CameraAxes axes{ s.cameraForwardAxis, s.cameraUpAxis, s.cameraRightAxis };
                const float k = math::kUnitsPerMetre * s.worldScale * s.eyeOffsetScale;
                // [Debug] iRightCameraBlock: both eyes' places and projection offsets, worked out here at the left eye, before either renders
                if (a_eye == 0 && (s.rightCameraBlock > 0 || s.singlePass)) {
                    math::Vec3 place[2];
                    float offX[2]{}, offY[2]{};
                    for (int w = 0; w < 2; ++w) {
                        const auto& ee = hs->Eye(w);
                        const math::Vec3 off = math::Add(math::Add(math::Scale(math::AxisVec(axes.right), ee.toHead[0][3] * k),
                                                                   math::Scale(math::AxisVec(axes.up), ee.toHead[1][3] * k)),
                                                         math::Scale(math::AxisVec(axes.forward), -ee.toHead[2][3] * k));
                        place[w] = math::Mul(RowsToMat(g_headLocal.rotate), off);
                        if (s.useEyeFrustum) {
                            const auto tt = math::EyeTangentsFromRaw(ee.left, ee.right, ee.top, ee.bottom);
                            offX[w] = -(tt.right + tt.left) / (tt.right - tt.left);
                            offY[w] = -(tt.up + tt.down) / (tt.up - tt.down);
                        }
                    }
                    const float dPos[3]{ place[1].x - place[0].x, place[1].y - place[0].y, place[1].z - place[0].z };
                    shaderswap::EyesAhead(offX[1] - offX[0], offY[1] - offY[0], dPos);
                }
                math::Vec3 localOff = math::Add(math::Add(math::Scale(math::AxisVec(axes.right), e.toHead[0][3] * k),
                                                          math::Scale(math::AxisVec(axes.up), e.toHead[1][3] * k)),
                                                math::Scale(math::AxisVec(axes.forward), -e.toHead[2][3] * k));
                const math::Vec3 worldOff = math::Mul(RowsToMat(g_headLocal.rotate), localOff);
                root->local = g_headLocal;
                root->local.translate.x += worldOff.x;
                root->local.translate.y += worldOff.y;
                root->local.translate.z += worldOff.z;
                // The same offset in the first-person space, or the hands and the gun have no depth at all. With the hands on the controllers, the head
                // is what they're placed from, so the first-person camera starts there and not at the game's own place for it.
                {
                    float* fp = FirstPersonCameraPosition();
                    if (a_eye == 0) std::copy_n(fp, 3, g_headFirstPerson);
                    float from[3];
                    if (!hands::FirstPersonHead(from)) std::copy_n(g_headFirstPerson, 3, from);
                    const float eye = s.firstPersonPerEye ? 1.0f : 0.0f;
                    fp[0] = from[0] + worldOff.x * eye;
                    fp[1] = from[1] + worldOff.y * eye;
                    fp[2] = from[2] + worldOff.z * eye;
                }
                // NiFrustum: left/bottom negative, right/top positive, at distance 1.
                nicam->viewFrustum = g_headFrustum;
                if (s.useEyeFrustum) {
                    const auto t = math::EyeTangentsFromRaw(e.left, e.right, e.top, e.bottom);
                    nicam->viewFrustum.left = t.left;
                    nicam->viewFrustum.right = t.right;
                    nicam->viewFrustum.top = t.up;
                    nicam->viewFrustum.bottom = t.down;
                }
            }
            CameraPlaced(root, nicam, a_eye);
        }

        // After the camera root's been given a place and the world camera a frustum: the tree updated, and what DrawWorld::Begin set for the
        // head once a frame set again for this camera. a_eye 0 and 1 are the eyes, 2 the scope's render, below 0 the head.
        void CameraPlaced(RE::NiAVObject* a_root, RE::NiCamera* a_nicam, int a_eye)
        {
            RE::NiUpdateData data;
            a_root->UpdateDownwardPass(data, 0);
            if (a_eye == 0) WatchRenderCamera(a_root);   // [Debug] bLogCamera
            // The sky is a small dome, its clouds 300 to 600 units out, that looks infinitely far away only because it's kept on the camera. DrawWorld::Begin does that once a
            // frame, at the head. Left there, each eye sees it from a little to one side, and the clouds sit about 4 metres away, following your head around.
            if (GetSettings().skyOnEye) {
                if (auto* const sky = RE::Sky::GetSingleton(); sky && sky->root) {
                    sky->root->local.translate = a_nicam->world.translate;
                    RE::NiUpdateData skyData;
                    skyData.camera = a_nicam;   // as Begin has it
                    sky->root->UpdateDownwardPass(skyData, 0);
                    if (GetSettings().perEyeTemporal && a_eye >= 0 && a_eye <= 1) {
                        // That move reads as motion: the objects' previousWorld is now the other eye's, which puts the distance
                        // between the eyes in the sky's motion vectors. So: where this eye saw them on its last frame.
                        static RE::NiPoint3 s_lastEye[2]{};
                        static bool s_seen[2]{};
                        const auto& now = a_nicam->world.translate;
                        const auto& then = s_seen[a_eye] ? s_lastEye[a_eye] : now;
                        SetSkyPrevious(sky->root.get(), then.x - now.x, then.y - now.y, then.z - now.z);
                        s_lastEye[a_eye] = now;
                        s_seen[a_eye] = true;
                    }
                }
            }
            // DrawWorld::Begin gave the culling processes the head's frustum once per frame; each eye needs its own, or
            // the wider headset view loses objects at its edges. 1.11.240 only until the globals have IDs.
            if (GetSettings().cullPerEye && REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
                for (auto off : { std::uintptr_t{ 0x3e622a8 }, std::uintptr_t{ 0x3e622b0 } }) {   // Address Library 2712909, 2712910
                    if (auto* cull = *reinterpret_cast<RE::NiCullingProcess**>(REL::Offset{ off }.address())) cull->SetFrustum(&a_nicam->viewFrustum);
                }
            }
            // [Stereo] bFirstPersonOwnFrustum. With the first person in the world's depth range (the flag 2712889, bFirstPersonInWorld), the
            // render gives the first-person camera (0x143e622d0) the world camera's frustum (0x1421f3271, NiCamera::SetViewFrustum), but
            // only after MainAccum has culled the arms and the gun from that camera (FUN_1421f1fd0, the culler 0x142f97f20). So each render
            // culled them with the frustum of the render before it: the left eye with the scope's, a few degrees wide, which dropped the
            // gun from the scoped eye unless it crossed that narrow view (psr7). Given here, before the render, each culls with its own.
            // With the flag clear (bFirstPersonInWorld 0, the default) the render gives it the same sides with the first person's own near
            // plane instead (0x1421f2bd0, called at 0x1421f317e), after the cull too, and the scoped eye lost the gun the same way (psr29):
            // given here with the near plane it kept from the render before.
            if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
                const bool shared = *reinterpret_cast<const bool*>(REL::ID{ 2712889 }.address());
                auto* const fpCam = *reinterpret_cast<RE::NiCamera**>(REL::Offset{ 0x3e622d0 }.address());
                const bool give = fpCam && GetSettings().firstPersonOwnFrustum;
                // The first three left eyes after a scope's render, given or not: the frustum the cull would have had.
                static int s_said = 0;
                if (fpCam && a_eye == 0 && g_scopeRendered && s_said < 3) {
                    ++s_said;
                    const auto& was = fpCam->viewFrustum;
                    const auto& now = a_nicam->viewFrustum;
                    REX::INFO("stereo: the first-person camera's frustum as the left eye starts after a scope's render: left {:.4f} right {:.4f} top {:.4f} bottom {:.4f}; "
                              "the eye's {:.4f} {:.4f} {:.4f} {:.4f}; {}{} ([Stereo] bFirstPersonOwnFrustum)",
                        was.left, was.right, was.top, was.bottom, now.left, now.right, now.top, now.bottom, give ? "given the eye's before its cull" : "left as it was",
                        shared || !give ? std::string{} : std::format(", its own near plane {:.2f} kept (the first person not in the world's depth)", reinterpret_cast<const float*>(&was)[4]));
                }
                if (give) {
                    RE::NiFrustum f = a_nicam->viewFrustum;
                    if (!shared) reinterpret_cast<float*>(&f)[4] = reinterpret_cast<const float*>(&fpCam->viewFrustum)[4];   // near: a windows.h macro
                    fpCam->SetViewFrustum(f);
                }
            }
        }

        // [Stereo] bRightEyeLights. Every render, MainAccum runs precull's pass (FUN_1421ae5d0), which ends in FUN_1421af1b0: for each light
        // registered with precull (FUN_1421add90, at load) it calls FUN_14051d0b0 with whether the light's in what precull found visible,
        // and that sets light+0x17c, which makes the light update (FUN_1421fd330) cull the light. On the right eye's pass every light came
        // out hidden, with the same 184 visible IDs in the list: at the Vault 81 entry 0 of 100 lights lit, against 54 in the left eye, so
        // the right eye's cave was dark. Precull's visibility depends on where the camera stands, and
        // the eyes stand 64 mm apart, so the right eye's pass skips the callbacks (the tail jump at 0x1421aeaa4) and the left eye's
        // visibility stands. The set the pass filled is cleared by the next left eye's pass. Why the right eye's pass hides them isn't known.
        // The culling processes the light update tests against (Address Library 2712909, 2712910), for [Debug] bTraceStages's light log.
        constexpr std::uintptr_t kLightCullers[]{ 0x3e622a8, 0x3e622b0 };
        constexpr std::size_t kCullPlanesAt = 0x3c;   // NiCullingProcess::planes (CommonLibF4 RE/N/NiCullingProcess.h; FUN_1421fd330 reads +0x3c to +0x9c)
        RE::NiCullingProcess* LightCuller(int a_i)
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) return nullptr;
            return *reinterpret_cast<RE::NiCullingProcess**>(REL::Offset{ kLightCullers[a_i] }.address());
        }
        REL::THook<int()>* g_precullCallbacksHook = nullptr;
        int HookedPrecullCallbacks()
        {
            if (g_stereoFrame && g_eyeIndex >= 1 && GetSettings().rightEyeLights) return 0;   // the scope's render (2) too
            return (*g_precullCallbacksHook)();
        }
        // [Scope] bRender. Render_PreUI (ID 2318321, 0x1421f9c90) calls UpdateDynamicResolution (ID 2277195, 0x141839ed0) at 0x1421f9f2f, its
        // one caller in re/text.asm, with the camera's place and turn against the last call's. Every 30 calls the camera's moved it steps the
        // ratios by +0xFC8 (0.029), so the scope's picture came out 392x397 and 432x426 by turns, its texture made again 200 times (scp6). The
        // scope's render skips it and keeps the ratio it set. So do the eyes at [DLSS] bDynamic's or test mode 3's ratio: at the fake
        // head's steps eye 0 began at 0.500 and drew 1105x1205, 0.527 (mdA0, batch-1211), and eye 1 began there.
        REL::THook<void(void*, void*, void*, void*, void*)>* g_dynamicResolutionHook = nullptr;
        void HookedUpdateDynamicResolution(void* a_manager, void* a_2, void* a_3, void* a_4, void* a_5)
        {
            if (g_stereoFrame && (g_eyeIndex == 2 || (g_dynFrame.pending && GetSettings().dlssDynamicKeepRatio))) return;
            (*g_dynamicResolutionHook)(a_manager, a_2, a_3, a_4, a_5);
        }
        // [Stereo] bImageSpaceTailOnce. DrawWorld::Imagespace (0x1421fa200) runs the image-space effects in two ranges, 0 to 13 and then,
        // after the interface's first call, 15 to 21 (the gamma LUT, its resize, FXAA, TAA, bokeh depth of field, the dynamic resolution's
        // upsample) through FUN_142185420 at 0x1421fa2b7, into the window's back buffer. Each eye's picture is taken from iWorldTarget,
        // finished before the second range, so the left eye's second range went only to the back buffer, which the right eye's then
        // draws again. Five arguments: the manager, the first and last effect, 1, and the target from 0x143e62240 on the stack. The
        // return goes unread (0x1421fa2bc on).
        using EffectRangeFn = std::uint64_t(void*, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);
        REL::THook<EffectRangeFn>* g_imageSpaceTailHook = nullptr;
        // [Stereo] bImageSpaceTailUnbind. The game binds a texture only when its record of the stage's slot (the render thread's
        // BSGraphics::Context shadowState, +0x1B70; psTexture at +0x3E0, compared at 0x1418176d8) holds another, and D3D takes a texture
        // off a stage by itself when its resource is bound as a target. Effects 15 to 21, or the interface's second call, rebound the
        // slots between the eyes; with both skipped the left composite's sixth texture stayed in the record, the right eye's world drew
        // into it (so D3D unbound it), and the right composite went without it (ptA9 against ptC9, batch-1294). So the textures that are
        // also targets come off the device and out of both records (shadowState and lastDrawCallShadowState, +0x2480).
        bool IsTargetView(ID3D11ShaderResourceView* a_view)
        {
            if (!a_view) return false;
            ID3D11Resource* res = nullptr;
            a_view->GetResource(&res);
            if (!res) return false;
            bool target = false;
            ID3D11Texture2D* tex = nullptr;
            if (SUCCEEDED(res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&tex))) && tex) {
                D3D11_TEXTURE2D_DESC d{};
                tex->GetDesc(&d);
                target = (d.BindFlags & (D3D11_BIND_RENDER_TARGET | D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_UNORDERED_ACCESS)) != 0;
                tex->Release();
            }
            res->Release();
            return target;
        }
        // The render thread's context: the game's thread-local block (its TLS index, ID 2787938) + 0xB20 (0x1418176c1).
        RE::BSGraphics::Context* RenderThreadContext()
        {
            static REL::Relocation<std::uint32_t*> tlsIndex{ REL::ID(2787938) };
            auto** const blocks = reinterpret_cast<std::uint8_t**>(__readgsqword(0x58));
            auto* const block = blocks ? blocks[*tlsIndex] : nullptr;
            return block ? *reinterpret_cast<RE::BSGraphics::Context**>(block + 0xB20) : nullptr;
        }
        void UnbindTargetTextures()
        {
            auto* const ctx = RenderThreadContext();
            if (!ctx || !g_context) return;
            int dropped = 0;
            const auto stage = [&](bool a_pixel) {
                ID3D11ShaderResourceView* bound[16]{};
                if (a_pixel) g_context->PSGetShaderResources(0, 16, bound);
                else g_context->CSGetShaderResources(0, 16, bound);
                auto* const wanted = a_pixel ? ctx->shadowState.psTexture : ctx->shadowState.csTexture;
                auto* const applied = a_pixel ? ctx->lastDrawCallShadowState.psTexture : ctx->lastDrawCallShadowState.csTexture;
                for (int i = 0; i < 16; ++i) {
                    auto* const w = reinterpret_cast<ID3D11ShaderResourceView*>(wanted[i]);
                    auto* const a = reinterpret_cast<ID3D11ShaderResourceView*>(applied[i]);
                    if (IsTargetView(bound[i]) || IsTargetView(w) || IsTargetView(a)) {
                        ID3D11ShaderResourceView* const none = nullptr;
                        if (a_pixel) g_context->PSSetShaderResources(i, 1, &none);
                        else g_context->CSSetShaderResources(i, 1, &none);
                        wanted[i] = nullptr;
                        applied[i] = nullptr;
                        ++dropped;
                    }
                    if (bound[i]) bound[i]->Release();
                }
            };
            stage(true);
            stage(false);
            if (static bool s_said = false; !std::exchange(s_said, true))
                REX::INFO("stereo: {} target textures taken off where the left eye's last image-space passes were skipped ([Stereo] bImageSpaceTailUnbind)", dropped);
        }
        std::uint64_t HookedImageSpaceTail(void* a_manager, std::uint32_t a_first, std::uint32_t a_last, std::uint32_t a_4, std::uint32_t a_target)
        {
            if (g_stereoFrame && g_eyeIndex == 0 && GetSettings().imageSpaceTailOnce) {
                if (static bool s_said = false; !std::exchange(s_said, true))
                    REX::INFO("stereo: image-space effects {} to {} made in the right eye's pass only ([Stereo] bImageSpaceTailOnce)", a_first, a_last);
                if (GetSettings().imageSpaceTailUnbind) UnbindTargetTextures();
                return 0;
            }
            return (*g_imageSpaceTailHook)(a_manager, a_first, a_last, a_4, a_target);
        }
        void InstallImageSpaceTail()
        {
            if (!GetSettings().imageSpaceTailOnce) return;
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("stereo: [Stereo] bImageSpaceTailOnce only for 1.11.240"); return; }
            // The site: call 0x142185420 with 15 and 21 set up just before it (mov edx,0xf; lea r9d,[rdx-0xe]; lea r8d,[rdx+0x6]).
            const auto* site = reinterpret_cast<const std::uint8_t*>(REL::Offset{ 0x21fa2b7 }.address());
            const auto* setup = reinterpret_cast<const std::uint8_t*>(REL::Offset{ 0x21fa29f }.address());
            const std::int32_t rel = *reinterpret_cast<const std::int32_t*>(site + 1);
            if (site[0] != 0xE8 || REL::Offset{ 0x21fa2bc }.address() + rel != REL::Offset{ 0x2185420 }.address() || setup[0] != 0xBA || setup[1] != 0x0F) {
                REX::WARN("stereo: [Stereo] bImageSpaceTailOnce: the image-space call isn't where it was, left alone");
                return;
            }
            static REL::THook<EffectRangeFn> hook{ "DrawWorld::Imagespace's effects 15 to 21", REL::Offset{ 0x21fa2b7 }, 0, &HookedImageSpaceTail };
            g_imageSpaceTailHook = &hook;
            hook.Init();
            if (!hook.Enable()) REX::ERROR("stereo: [Stereo] bImageSpaceTailOnce: hook failed");
        }

        void InstallScopeDynamicResolution()
        {
            const auto& s = GetSettings();
            if (!s.scopeRender && !((s.dlss || s.dynamicResTestMode == 3) && s.dlssDynamicKeepRatio)) return;   // [DLSS] fRenderFraction may go under the targets live
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("scope: bRender is only for 1.11.240"); return; }
            static REL::THook<void(void*, void*, void*, void*, void*)> hook{ "UpdateDynamicResolution (ID 2277195) from Render_PreUI", REL::Offset{ 0x21f9f2f }, 0,
                &HookedUpdateDynamicResolution };
            hook.Init();
            const bool ok = hook.Enable();
            if (ok) g_dynamicResolutionHook = &hook;   // RenderScope waits for it
            REX::INFO("scope: the scope's render, and eyes at [DLSS] bDynamic's ratio, keep their own dynamic resolution: {}", ok ? "installed" : "FAILED");
        }

        void InstallRightEyeLights()
        {
            if (!GetSettings().rightEyeLights) return;
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("stereo: bRightEyeLights is only for 1.11.240"); return; }
            static REL::THook<int()> hook{ "precull's light callbacks (FUN_1421af1b0) from its pass", REL::Offset{ 0x21aeaa4 }, 0, &HookedPrecullCallbacks };
            g_precullCallbacksHook = &hook;
            hook.Init();
            REX::INFO("stereo: the right eye keeps the left eye's precull light visibility: {}", hook.Enable() ? "installed" : "FAILED");
        }

        // After the game's world render (geometry, lights, forward) and after its image-space pass: copies of the back buffer.

        // Precull (previs, "BSPreCulledObjects"): the game's precomputed visibility, applied at the top of Render_PreUI.
        // [Stereo] iPrecull: 0 leave it; 1 SetTempDisabled while stereo renders; 2 answer QEnabled with false for the
        // second eye only, so the first eye's visibility pass is reused.
        REL::THook<bool()>* g_precullHooks[2]{};
        bool g_precullWasDisabled = false;
        template <int N>
        bool HookedPrecullEnabled()
        {
            const bool enabled = (*g_precullHooks[N])();
            if (g_stereoFrame && g_eyeIndex >= 1 && GetSettings().precull == 2) return false;   // the scope's render (2) too
            return enabled;
        }

        void ApplyPrecullMode(bool a_stereo)
        {
            const bool want = a_stereo && GetSettings().precull == 1;
            if (want != g_precullWasDisabled) {
                RE::BSPreCulledObjects::SetTempDisabled(want, true);
                g_precullWasDisabled = want;
                REX::INFO("stereo: precull temp-disabled = {}", want);
            }
        }

        // [Debug] sWatchActor: what's being shot at, logged once a second while testing shots. "nearest" locks on to the actor
        // nearest the player after ten seconds, and goes on watching it, even dead.
        // The third-person model, for the body: what's there while the camera is in first person. Test aid.
        void LogTree(RE::NiAVObject* a_node, int a_depth, int a_most, int& a_budget)
        {
            if (!a_node || a_budget-- <= 0) return;
            const auto& t = a_node->world.translate;
            REX::INFO("body: {:{}}'{}' flags {:#x} at ({:.1f} {:.1f} {:.1f}){}", "", a_depth * 2, a_node->name.c_str(), a_node->flags.flags, t.x, t.y, t.z, a_node->IsNode() ? "" : " (leaf)");
            // A skinned shape: the bones it's drawn on and where they are, for a piece that shows where it shouldn't (the armor's floating
            // piece, the user's F10 of 16:56:28).
            if (auto* geo = a_node->IsGeometry(); geo && geo->skinInstance) {
                std::string bones;
                for (auto* bone : geo->skinInstance->bones) {
                    if (!bone) { bones += " (empty)"; continue; }
                    const auto& b = bone->world.translate;
                    bones += std::format(" {}({:.0f} {:.0f} {:.0f})", bone->name.c_str(), b.x, b.y, b.z);
                }
                REX::INFO("body: {:{}}  skinned on {} bones:{}", "", a_depth * 2, geo->skinInstance->bones.size(), bones);
            }
            if (a_depth >= a_most) return;
            if (auto* node = a_node->IsNode()) for (auto& child : node->children) LogTree(child.get(), a_depth + 1, a_most, a_budget);
        }

        // Every shape under a model at any depth, with where its bound is: a piece hung deep, on a bone, that the three-level tree
        // above doesn't reach (the armor's floating piece).
        void LogShapes(RE::NiAVObject* a_node, const char* a_parent, int a_depth, bool a_hiddenAbove, int& a_budget)
        {
            if (!a_node || a_budget <= 0) return;
            const bool hidden = a_hiddenAbove || a_node->GetAppCulled();
            if (a_node->IsGeometry()) {
                --a_budget;
                const auto& b = a_node->worldBound;
                REX::INFO("body: shape '{}' under '{}' depth {}{} bound ({:.0f} {:.0f} {:.0f}) r {:.0f}", a_node->name.c_str(), a_parent, a_depth,
                    a_node->GetAppCulled() ? " hidden" : hidden ? " hidden above" : "", b.center.x, b.center.y, b.center.z, b.fRadius);
            }
            if (auto* node = a_node->IsNode())
                for (auto& child : node->children) LogShapes(child.get(), a_node->name.c_str(), a_depth + 1, hidden, a_budget);
        }

        // [Debug] sFindShapes: every shape named with one of the words (any case) under a root, with its path, its own culled flag or a
        // parent's, and its bound: a piece drawn that the models' own trees don't hold (Q's arm plate left with a stocked rifle, pqn2).
        struct Near
        {
            float               reach = -1;   // "@N" in the list: shapes shown within N units of the camera, whatever their names
            RE::NiPoint3        at;
            std::vector<const RE::NiAVObject*> skip;   // the player's models, logged by name instead
        };
        void FindEverywhere(RE::NiAVObject* a_node, const std::vector<std::string>& a_words, const Near& a_near, std::string& a_path, int a_depth, bool a_hiddenAbove, int& a_budget)
        {
            if (!a_node || a_budget <= 0 || a_depth > 96) return;
            const bool hidden = a_hiddenAbove || a_node->GetAppCulled();
            if (a_node->IsGeometry()) {
                const auto& b = a_node->worldBound;
                const bool named = body::NameHasAny(a_node->name.c_str(), a_words);
                const bool close = a_near.reach >= 0 && !hidden && b.center.GetDistance(a_near.at) - b.fRadius < a_near.reach;
                if (!named && !close) return;
                --a_budget;
                const std::string_view path = a_path.size() > 240 ? std::string_view(a_path).substr(a_path.size() - 240) : std::string_view(a_path);
                REX::INFO("find: '{}' {:#x}{} bound ({:.0f} {:.0f} {:.0f}) r {:.0f} under {}", a_node->name.c_str(), reinterpret_cast<std::uintptr_t>(a_node),
                    a_node->GetAppCulled() ? " hidden" : hidden ? " hidden above" : "", b.center.x, b.center.y, b.center.z, b.fRadius, path);
                return;
            }
            auto* const node = a_node->IsNode();
            if (!node) return;
            const auto length = a_path.size();
            a_path += '/';
            a_path += a_node->name.c_str();
            for (auto& child : node->children) {
                if (a_near.reach >= 0 && std::ranges::find(a_near.skip, child.get()) != a_near.skip.end()) {
                    Near byName;   // the player's models by name only: their own frames aren't the world's
                    FindEverywhere(child.get(), a_words, byName, a_path, a_depth + 1, hidden, a_budget);
                    continue;
                }
                FindEverywhere(child.get(), a_words, a_near, a_path, a_depth + 1, hidden, a_budget);
            }
            a_path.resize(length);
        }

        void FindShapesEverywhere(const std::string& a_list)
        {
            std::vector<std::string> words;
            Near around;
            for (auto part : std::views::split(std::string_view(a_list), ',')) {
                const std::string_view word{ part.begin(), part.end() };
                if (word.size() > 1 && word[0] == '@') around.reach = std::strtof(std::string(word.substr(1)).c_str(), nullptr);
                else if (!word.empty()) words.emplace_back(word);
            }
            if (words.empty() && around.reach < 0) return;
            if (auto* camera = RE::PlayerCamera::GetSingleton(); camera && camera->cameraRoot) around.at = camera->cameraRoot->world.translate;
            std::vector<RE::NiAVObject*> roots;
            if (auto* me = RE::PlayerCharacter::GetSingleton()) {
                for (const bool first : { true, false }) {
                    RE::NiAVObject* top = me->Get3D(first);
                    around.skip.push_back(top);
                    std::string chain;
                    for (auto* at = top; at; at = at->parent) { chain += std::format(" '{}'", at->name.c_str()); top = at; }
                    REX::INFO("find: the {} person's model and its parents:{}", first ? "first" : "third", chain);
                    if (top && std::ranges::find(roots, top) == roots.end()) roots.push_back(top);
                }
            }
            if (auto* world = RE::Main::GetWorldRootNode(); world && std::ranges::find(roots, static_cast<RE::NiAVObject*>(world)) == roots.end()) roots.push_back(world);
            for (auto* root : roots) {
                int budget = 80;
                std::string path;
                REX::INFO("find: under '{}' {:#x} ([Debug] sFindShapes={}); the camera at ({:.0f} {:.0f} {:.0f})", root->name.c_str(), reinterpret_cast<std::uintptr_t>(root), a_list,
                    around.at.x, around.at.y, around.at.z);
                FindEverywhere(root, words, around, path, 0, false, budget);
            }
        }

        void DumpBody()
        {
            auto* me = RE::PlayerCharacter::GetSingleton();
            if (!me) return;
            for (const bool first : { false, true }) {
                auto* root = me->Get3D(first);
                REX::INFO("body: {} person root {:#x}", first ? "first" : "third", reinterpret_cast<std::uintptr_t>(root));
                int budget = 60;
                LogTree(root, 0, 3, budget);
                int shapes = 250;
                LogShapes(root, "", 0, false, shapes);
            }
        }

        // What you carry, as it changes: the proof that an activation took something.
        void WatchInventory()
        {
            if (!GetSettings().logActivate) return;
            static auto s_next = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (now < s_next) return;
            s_next = now + std::chrono::seconds(1);
            auto* me = RE::PlayerCharacter::GetSingleton();
            if (!me || !me->inventoryList) return;
            static std::map<std::uint32_t, std::uint32_t> s_was;
            static bool s_first = true;
            std::map<std::uint32_t, std::uint32_t> counts;
            {
                const RE::BSAutoReadLock lock{ me->inventoryList->rwLock };
                for (const auto& item : me->inventoryList->data) if (item.object) counts[item.object->GetFormID()] += item.GetCount();
            }
            if (!s_first) {
                for (const auto& [id, count] : counts) if (const auto was = s_was.find(id); was == s_was.end() || was->second != count) REX::INFO("inventory: {:08X} now {}", id, count);
                for (const auto& [id, count] : s_was) if (!counts.contains(id)) REX::INFO("inventory: {:08X} now 0", id);
            }
            s_first = false;
            s_was = std::move(counts);
        }

        void WatchActor()
        {
            const auto& which = GetSettings().watchActor;
            if (which.empty()) return;
            static auto s_next = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (now < s_next) return;
            s_next = now + std::chrono::seconds(1);
            auto* me = RE::PlayerCharacter::GetSingleton();
            if (!me || !me->Get3D()) return;
            static std::uint32_t s_locked = 0;
            RE::TESObjectREFR* ref = nullptr;
            if (which == "nearest") {
                if (s_locked) {
                    ref = RE::TESForm::GetFormByID<RE::TESObjectREFR>(s_locked);
                } else if (auto* lists = RE::ProcessLists::GetSingleton()) {
                    float best = 1e12f;
                    for (const auto& h : lists->highActorHandles) {
                        auto a = h.get();
                        if (!a || a.get() == me) continue;
                        const float dx = a->data.location.x - me->data.location.x, dy = a->data.location.y - me->data.location.y;
                        if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; ref = a.get(); }
                    }
                    static int s_ticks = 0;   // what the console placed has arrived by the tenth second
                    if (ref && ++s_ticks >= 10) s_locked = ref->GetFormID();
                }
            } else {
                ref = RE::TESForm::GetFormByID<RE::TESObjectREFR>(static_cast<std::uint32_t>(std::strtoul(which.c_str(), nullptr, 16)));
            }
            if (!ref) return;
            auto* actor = ref->As<RE::Actor>();
            auto* avs = RE::ActorValue::GetSingleton();
            REX::INFO("watch: {:08X} at ({:.1f} {:.1f} {:.1f}); health {:.1f}; player at ({:.1f} {:.1f} {:.1f}) heading {:.1f}", ref->GetFormID(), ref->data.location.x, ref->data.location.y, ref->data.location.z,
                actor && avs && avs->health ? actor->GetActorValue(*avs->health) : -1.0f, me->data.location.x, me->data.location.y, me->data.location.z, me->data.angle.z * 57.29578f);
        }

        // [Debug] bLogHeadLag: the head this frame against the camera the renderer's own matrices have, for 1500 frames from the 1000th. What was written
        // to the camera proves nothing here: read it where it's used. tools/t/headlag.py turns a fake head's sweep into frames behind.
        void LogHeadLag()
        {
            static int s_n = 0;
            // [Debug] fLogHeadLagAfterSeconds: from that long after a load instead, for a moment late in a test run (a menu opening).
            const float after = GetSettings().logHeadLagAfter;
            if ((after > 0 ? DebugSecondsSinceLoad() < after : g_stereoFrames <= 1000) || s_n >= 1500 || !g_renderFrame.head.valid) return;
            auto* const state = reinterpret_cast<char*>(RE::BSGraphics::State::GetSingleton());
            auto* const base = *reinterpret_cast<char**>(state + 0x140);   // the renderer's cache of camera data: 0x250 each
            const auto count = *reinterpret_cast<std::uint32_t*>(state + 0x150);
            for (std::uint32_t i = 0; i < count; ++i) {
                char* const e = base + i * 0x250;
                if (*reinterpret_cast<RE::NiCamera**>(e + 0x238) != RE::Main::WorldRootCamera()) continue;
                const auto* const dir = reinterpret_cast<const float*>(e + 0x40);   // ViewData::viewDir
                const auto* const pos = reinterpret_cast<const float*>(e + 0x210);  // posAdjust
                math::Mat3 hmd;
                std::memcpy(hmd.m, g_renderFrame.head.rot, sizeof hmd.m);
                ++s_n;
                REX::INFO("headlag: pose {} camera {} head yaw {:.3f} x {:.4f} rendered heading {:.3f} at {:.3f} {:.3f}; pitch {:.2f}, height {:.2f}, at {:.2f} s", g_renderFrame.serial, CameraFrameSerial(), math::Deg(math::TrackingYaw(hmd)), g_renderFrame.head.pos[0],
                    math::Deg(math::HeadingOf(math::Vec3{ dir[0], dir[1], dir[2] })), pos[0], pos[1], math::Deg(std::asin(std::clamp(dir[2], -1.0f, 1.0f))), pos[2], DebugSecondsSinceLoad());
                return;
            }
        }

        // The sun's shadows in Render_PreUI: BSShadowDirectionalLight's slot 14 (0x142250a00) fits the cascades to the camera, 0x142250400 culls for them, and
        // slot 10 (0x142250340) draws them. All three run for each eye, and each eye's maps are fitted to where that eye is. The right eye can use the left's,
        // since the cull frustum already holds both eyes' views: that's 1,300 draws fewer at Sanctuary, and both eyes get the same shadow edges.
        // Two things have to survive to the right eye:
        // - Each cascade's draw (0x14224f510, shared with the other shadow lights) also works out the matrix the light pass reads, so slot 10 still runs. With no
        //   cull there's nothing left in it to draw, so all it has to skip is clearing the map.
        // - The other shadow lights draw into the sun's map after the sun's light pass: target 6, slice 0, with a clear, 11 draws at Sanctuary. Left alone that
        //   wipes the near cascade and the right eye has no sun shadow. So a slice gets copied the first time another light is about to write over it.
        struct SunMapSave
        {
            ID3D11Texture2D* copy = nullptr;
            int              target = -1;
            bool             saved[8]{};
        };
        SunMapSave g_sunMap;
        bool g_shareSunShadows = false;    // this frame, the left eye's maps are for both eyes
        bool g_skipSunShadows = false;     // the right eye, while they are
        bool g_inSunDraw = false;
        REL::THookVFT<std::uint64_t(void*, void*, std::uint64_t, std::uint64_t)>* g_sunFitHook = nullptr;
        REL::THookVFT<void(void*, std::uint32_t)>* g_sunDrawHook = nullptr;
        REL::THook<void(void*, void*)>* g_sunCullHook[2]{};
        REL::THook<void(void*, int, int, int)>* g_cascadeDepthHook = nullptr;
        ID3D11Texture2D* DepthTargetTexture(int a_target)
        {
            auto* rd = RE::BSGraphics::GetRendererData();
            auto* manager = RE::BSGraphics::RenderTargetManager::GetSingleton();
            if (!rd || !manager || a_target < 0 || a_target >= static_cast<int>(RE::BSGraphics::DepthStencilTargetID::kCount)) return nullptr;
            const auto platform = static_cast<int>(manager->GetDepthStencilTargetPlatformID(static_cast<std::size_t>(a_target)));
            if (platform < 0 || platform >= static_cast<int>(std::size(rd->depthStencilTargets))) return nullptr;
            return reinterpret_cast<ID3D11Texture2D*>(rd->depthStencilTargets[platform].texture);
        }
        void SaveSunMapSlice(int a_slice)
        {
            if (a_slice < 0 || a_slice >= static_cast<int>(std::size(g_sunMap.saved)) || g_sunMap.saved[a_slice]) return;
            auto* tex = DepthTargetTexture(g_sunMap.target);
            if (!tex || !g_context) return;
            D3D11_TEXTURE2D_DESC d{};
            tex->GetDesc(&d);
            if (!g_sunMap.copy) {
                D3D11_TEXTURE2D_DESC c = d;
                c.BindFlags = 0;
                ID3D11Device* device = nullptr;
                g_context->GetDevice(&device);
                if (device) { if (FAILED(device->CreateTexture2D(&c, nullptr, &g_sunMap.copy))) REX::ERROR("stereo: can't make the copy of the sun's shadow map"); device->Release(); }
                if (!g_sunMap.copy) return;
                REX::INFO("stereo: other shadow lights draw over the sun's map, so its slices get copied for the right eye: {}x{}, format {}, {} slices", d.Width, d.Height, static_cast<int>(d.Format), d.ArraySize);
            }
            const auto sub = D3D11CalcSubresource(0, static_cast<UINT>(a_slice), d.MipLevels);
            g_context->CopySubresourceRegion(g_sunMap.copy, sub, 0, 0, 0, tex, sub, nullptr);
            g_sunMap.saved[a_slice] = true;
        }
        void RestoreSunMap()
        {
            auto* tex = DepthTargetTexture(g_sunMap.target);
            if (!tex || !g_sunMap.copy || !g_context) return;
            D3D11_TEXTURE2D_DESC d{};
            tex->GetDesc(&d);
            for (int i = 0; i < static_cast<int>(std::size(g_sunMap.saved)); ++i) {
                if (!g_sunMap.saved[i]) continue;
                const auto sub = D3D11CalcSubresource(0, static_cast<UINT>(i), d.MipLevels);
                g_context->CopySubresourceRegion(tex, sub, 0, 0, 0, g_sunMap.copy, sub, nullptr);
            }
        }
        std::uint64_t HookedSunFit(void* a_light, void* a_camera, std::uint64_t a_3, std::uint64_t a_4)
        {
            if (GetSettings().traceCull && !g_skipSunShadows) culltrace::Note(culltrace::kSunFit, static_cast<RE::NiCamera*>(a_camera));
            return g_skipSunShadows ? 0 : (*g_sunFitHook)(a_light, a_camera, a_3, a_4);
        }
        void HookedSunDraw(void* a_light, std::uint32_t a_cascades)
        {
            if (g_skipSunShadows) RestoreSunMap();
            g_inSunDraw = true;
            (*g_sunDrawHook)(a_light, a_cascades);
            g_inSunDraw = false;
        }
        template <int N>
        void HookedSunCull(void* a_light, void* a_state)
        {
            if (!g_skipSunShadows) (*g_sunCullHook[N])(a_light, a_state);
        }
        void HookedCascadeDepth(void* a_state, int a_target, int a_mode, int a_slice)
        {
            constexpr int kKeepContents = 3;   // 0 clears
            if (g_inSunDraw) g_sunMap.target = a_target;
            else if (g_shareSunShadows && !g_skipSunShadows && a_target == g_sunMap.target) SaveSunMapSlice(a_slice);
            (*g_cascadeDepthHook)(a_state, a_target, g_inSunDraw && g_skipSunShadows ? kKeepContents : a_mode, a_slice);
        }
        void InstallSunShadowHooks()
        {
            static REL::THookVFT<std::uint64_t(void*, void*, std::uint64_t, std::uint64_t)> fit{ "BSShadowDirectionalLight fit", REL::Offset{ RE::VTABLE::BSShadowDirectionalLight[0].offset() }, 14, &HookedSunFit };
            static REL::THookVFT<void(void*, std::uint32_t)> draw{ "BSShadowDirectionalLight draw", REL::Offset{ RE::VTABLE::BSShadowDirectionalLight[0].offset() }, 10, &HookedSunDraw };
            static REL::THook<void(void*, void*)> cull0{ "sun shadow cull, jobs", REL::Offset{ 0x21f326c }, 0, &HookedSunCull<0> };
            static REL::THook<void(void*, void*)> cull1{ "sun shadow cull, no jobs", REL::Offset{ 0x21f5d08 }, 0, &HookedSunCull<1> };
            static REL::THook<void(void*, int, int, int)> depth{ "cascade depth bind", REL::Offset{ 0x224f5e2 }, 0, &HookedCascadeDepth };
            g_sunFitHook = &fit; g_sunDrawHook = &draw; g_sunCullHook[0] = &cull0; g_sunCullHook[1] = &cull1; g_cascadeDepthHook = &depth;
            fit.Init(); draw.Init(); cull0.Init(); cull1.Init(); depth.Init();
            const bool ok = fit.Enable() && draw.Enable() && cull0.Enable() && cull1.Enable() && depth.Enable();
            REX::INFO("stereo: sun shadow hooks {}", ok ? "installed" : "FAILED");
        }

        // [Scope] bRender: the scope's picture, a third render, from the eyepiece along the barrel (scope::ViewThisFrame), narrowed by the
        // magnification. It's drawn at fRenderScale of the eye's render a side by the renderer's own dynamic resolution (RenderTargetManager
        // +0xFB8 and +0xFBC: HANDOFF's dyn runs), kept through its image-space, so the finished picture is the top-left corner of the world
        // target. It comes first in the frame, before the left eye: between the eyes the ratio read 0.30 and the world drew at full size all
        // the same (scp4). Copied by blit, not CopyWorldTargetTo, which would run DLSS on it. The eye index is 2: the per-eye camera history,
        // the stage timers and the pixel trace leave it alone, and it gets the right eye's light and precull answers. The camera root and
        // frustum are put back after, for ApplyEye(0) to take as the head.
        ID3D11Texture2D* g_scopeTex = nullptr;
        bool             g_scopeValid = false;
        scope::View      g_scopeView;   // what the picture was drawn from, for bDraw
        float            g_scopeTan[3]{};   // for bDraw, as tangents at the eye: the field stop, the picture's half width and half height
        void RenderScope(RE::BSGraphics::State* a_gfx)
        {
            const auto& s = GetSettings();
            scope::View v;
            g_scopeValid = false;
            g_scopeRendered = false;
            if (!s.scopeRender || !g_dynamicResolutionHook || !scope::ViewThisFrame(v)) return;
            auto* const cam = RE::PlayerCamera::GetSingleton();
            auto* const root = cam ? cam->cameraRoot.get() : nullptr;
            auto* const nicam = RE::Main::WorldRootCamera();
            auto* const rtm = RE::BSGraphics::RenderTargetManager::GetSingleton();
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const target = GameTarget(RE::BSGraphics::GetRendererData(), s.worldTarget);
            if (!root || !nicam || !rtm || !player || !target || !blit::Init(g_device)) return;
            // First-person space is drawn from the first-person camera as the world is from the world camera, turned the same way: so the
            // eyepiece is in the world where it's drawn, by the left eye's two cameras' difference.
            // The head: where ApplyEye starts the first-person camera, and the world camera as Camera.cpp left it.
            float fp[3];
            if (!hands::FirstPersonHead(fp)) std::copy_n(FirstPersonCameraPosition(), 3, fp);
            const auto& eyeAt = nicam->world.translate;
            const RE::NiMatrix3 eyeTurn = nicam->world.rotate;   // for the log
            const math::Vec3 at{ v.at.x + eyeAt.x - fp[0], v.at.y + eyeAt.y - fp[1], v.at.z + eyeAt.z - fp[2] };
            const RE::NiTransform headLocal = root->local;
            const RE::NiFrustum headFrustum = nicam->viewFrustum;
            // The root turned to look down the barrel, as Camera.cpp turns it for the head, then moved so the world camera, which hangs off
            // it, comes out at the eyepiece.
            const auto look = scope::LookAxes(v.forward, v.up);
            math::Mat3 turn = math::CameraRotation({ look.forward, look.up, look.right }, math::CameraAxes{ s.cameraForwardAxis, s.cameraUpAxis, s.cameraRightAxis });
            if (root->parent) turn = math::Mul(math::Transpose(RowsToMat(root->parent->world.rotate)), turn);
            for (int i = 0; i < 3; ++i) { root->local.rotate.entry[i].x = turn.m[0][i]; root->local.rotate.entry[i].y = turn.m[1][i]; root->local.rotate.entry[i].z = turn.m[2][i]; }
            {
                RE::NiUpdateData data;
                root->UpdateDownwardPass(data, 0);
                root->local.translate.x += at.x - nicam->world.translate.x;
                root->local.translate.y += at.y - nicam->world.translate.y;
                root->local.translate.z += at.z - nicam->world.translate.z;
            }
            D3D11_TEXTURE2D_DESC td{};
            target->GetDesc(&td);
            const float scale = s.scopeRenderScale;
            // The picture's size: what the game's viewport came out as last time at this size and scale (392x397 of 1307x1307 at 0.3, scp5:
            // it rounds the ratio its own way), else the ratio's share of the target.
            static struct { UINT targetW = 0, targetH = 0, w = 0, h = 0; float scale = 0; } s_drew;
            const bool same = s_drew.targetW == td.Width && s_drew.targetH == td.Height && s_drew.scale == scale && s_drew.w > 0;
            UINT w = same ? s_drew.w : std::max(1u, static_cast<UINT>(static_cast<float>(td.Width) * scale));
            UINT h = same ? s_drew.h : std::max(1u, static_cast<UINT>(static_cast<float>(td.Height) * scale));
            const auto tan = scope::PictureTangents(v.tanHalf, static_cast<float>(w), static_cast<float>(h));
            nicam->viewFrustum = headFrustum;
            nicam->viewFrustum.left = -tan.x;
            nicam->viewFrustum.right = tan.x;
            nicam->viewFrustum.top = tan.y;
            nicam->viewFrustum.bottom = -tan.y;
            CameraPlaced(root, nicam, 2);
            static int s_logged = 0;
            if (s_logged++ % 600 == 0) {
                const auto& c = nicam->world.translate;
                const auto& r = nicam->world.rotate;
                REX::INFO("scope: render {}: the camera at ({:.1f} {:.1f} {:.1f}), {:.2f} units from the eyepiece; looking ({:.3f} {:.3f} {:.3f}); tangents {:.4f} x {:.4f}; picture {}x{} of {}x{}; "
                          "the world camera's rows ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}), the head's ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}); parent {}; +0xFE4 {} +0xFE5 {}",
                    s_logged, c.x, c.y, c.z, std::sqrt((c.x - at.x) * (c.x - at.x) + (c.y - at.y) * (c.y - at.y) + (c.z - at.z) * (c.z - at.z)),
                    look.forward.x, look.forward.y, look.forward.z, tan.x, tan.y, w, h, td.Width, td.Height,
                    r.entry[0].x, r.entry[0].y, r.entry[0].z, r.entry[1].x, r.entry[1].y, r.entry[1].z, r.entry[2].x, r.entry[2].y, r.entry[2].z,
                    eyeTurn.entry[0].x, eyeTurn.entry[0].y, eyeTurn.entry[0].z, eyeTurn.entry[1].x, eyeTurn.entry[1].y, eyeTurn.entry[1].z, eyeTurn.entry[2].x, eyeTurn.entry[2].y, eyeTurn.entry[2].z,
                    nicam->parent == root ? "the root" : nicam->parent ? nicam->parent->name.c_str() : "none",
                    *(reinterpret_cast<const std::uint8_t*>(rtm) + 0xFE4), *(reinterpret_cast<const std::uint8_t*>(rtm) + 0xFE5));
            }
            // The gun and the hands would fill the view from inside the scope.
            auto* const fp3d = player->firstPerson3D.get();
            // [Scope] bHideFirstPersonBySwitch: Main::OnIdle decides each frame whether the first person is drawn (0x140c38eaa: not if its
            // node is culled), into 0x142f97b40, which the render's passes read (MainAccum's 0x1421f278a among them). Off for this render,
            // and back after, the first person is left out without writing any node's flags. Culling the node itself raced the game's
            // threads, which write the same flags word: one that read it while it was hidden here wrote it back hidden after it was shown
            // again, and with it the hands and gun stayed gone (the user's play test of 2026-11-17, 23:38:34, a recon-scoped 10mm; inferred).
            std::uint8_t* const drawFirst = s.scopeHideFirstPersonBySwitch && REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }
                ? reinterpret_cast<std::uint8_t*>(REL::Offset{ 0x2f97b40 }.address()) : nullptr;
            const std::uint8_t drawFirstWas = drawFirst ? *drawFirst : 0;
            if (drawFirst) {
                *drawFirst = 0;
                static bool s_said = false;
                if (!s_said) { s_said = true; REX::INFO("scope: the first person left out of the scope's render by the game's own switch, {} before it ([Scope] bHideFirstPersonBySwitch)", drawFirstWas); }
            }
            auto* const fpHidden = drawFirst ? nullptr : fp3d;   // the node whose flags this render writes, if any
            const bool fpCulled = fpHidden && fpHidden->GetAppCulled();
            if (fpHidden) fpHidden->SetAppCulled(true);
            // [Scope] bHideFirstPersonParts: the game's first-person pass shows that node again for its own cull (MainAccum, 0x1421f2793
            // and 0x1421f2b47: SetAppCulled(false) on the player's Get3D(true), FUN_1421f1fd0 its children into the first person's list;
            // Render_PreUI puts the node's flag back at the render's end). So the gun was drawn into the picture anyway, from the head's
            // first-person place with the scope's turn and frustum (psr8: grey metal; psr13, the first person's group not drawn: none).
            // Its children are hidden as well, which the game leaves alone.
            static std::vector<std::pair<RE::NiPointer<RE::NiAVObject>, bool>>& s_fpParts = Forever<std::vector<std::pair<RE::NiPointer<RE::NiAVObject>, bool>>>();
            s_fpParts.clear();
            if (fpHidden && s.scopeHideFirstPersonParts) {
                if (auto* const node = fpHidden->IsNode())
                    for (auto& child : node->children)
                        if (child) { s_fpParts.emplace_back(child, child->GetAppCulled()); child->SetAppCulled(true); }
                static bool s_said = false;
                if (!s_said) {
                    s_said = true;
                    REX::INFO("scope: the first person's {} parts hidden in the scope's render ([Scope] bHideFirstPersonParts); the game's own first-person node is {}",
                        s_fpParts.size(), player->Get3D(true) == fp3d ? "the player's firstPerson3D" : "another node");
                }
            }
            // [Scope] bHideBody: the body is the player's third-person 3D, its arms along the gun in front of the eyepiece.
            auto* const body = GetSettings().scopeHideBody ? player->Get3D(false) : nullptr;
            const bool bodyCulled = body && body->GetAppCulled();
            if (body) body->SetAppCulled(true);
            // [Debug] fScopeCullWindowMs: a test's wait with all that hidden, so another thread's write to those flags lands in it more often.
            if (s.scopeCullWindowMs > 0) std::this_thread::sleep_for(std::chrono::microseconds(static_cast<int>(s.scopeCullWindowMs * 1000.0f)));
            const auto taaWas = a_gfx->GetTAAState();
            a_gfx->SetTAAState(RE::BSGraphics::TAA_STATE::kDisabled);   // its history would be the eyes'
            bool& gameFov = GameFovSetsFrustum();
            const bool gameFovWas = gameFov;
            gameFov = false;
            g_eyeIndex = 2;
            threadtrace::SetEye(2);
            g_skipSunShadows = s.sunShadowsOnce;   // the left eye's maps from the last frame, which the eyes' own hooks kept
            DepthBounds(false);
            const float dynW = rtm->GetDynamicWidthRatio(), dynH = rtm->GetDynamicHeightRatio();
            const bool dynOn = rtm->IsDynamicResolutionCurrentlyActivated();
            rtm->SetDynamicResolutionState(scale, scale, true);
            (*g_renderHook)();
            g_scopeRendered = true;
            if (s.dlssDynamicFreshUvs) FreshScreenUvs();
            {
                D3D11_VIEWPORT vp{};
                UINT n = 1;
                g_context->RSGetViewports(&n, &vp);
                const auto vw = static_cast<UINT>(vp.Width), vh = static_cast<UINT>(vp.Height);
                if (n == 1 && vw > 0 && vh > 0 && vw <= td.Width && vh <= td.Height) {
                    if (vw != s_drew.w || vh != s_drew.h) REX::INFO("scope: the picture drew {}x{} of {}x{} at {:.2f}", vw, vh, td.Width, td.Height, scale);
                    s_drew = { td.Width, td.Height, vw, vh, scale };
                    w = vw;
                    h = vh;
                }
            }
            // [Debug] bDumpDepth: once, at the 300th, the colour targets as the scope's world render leaves them, the viewport, and the world target after
            // its image-space, to see where its picture is.
            const bool dump = s.dumpDepth && s_logged == 300;
            if (dump) {
                const auto dir = DumpDir();
                std::error_code ec;
                std::filesystem::create_directories(dir, ec);
                auto* const rd = RE::BSGraphics::GetRendererData();
                for (const int slot : { 1, 2, 3, 4 })
                    if (auto* tex = GameTarget(rd, slot)) DumpBmp(tex, dir / std::format("scope-world-rt{}.bmp", slot));
                D3D11_VIEWPORT vp{};
                UINT n = 1;
                g_context->RSGetViewports(&n, &vp);
                REX::INFO("scope: dumped at render {}: the viewport after its world {}x{} at {},{}; the ratios {:.2f} x {:.2f}", s_logged, vp.Width, vp.Height, vp.TopLeftX, vp.TopLeftY,
                    rtm->GetDynamicWidthRatio(), rtm->GetDynamicHeightRatio());
            }
            // [Scope] bKeepEyeAdaptation. The HDR effect blends the adapted luminance it reads toward this view's by 1 - (1 - speed k)^(dt k')
            // (its params, FUN_14220a730, vtable entry 9 of ImageSpaceEffectHDR), the speed being the manager's +0x80: CommonLibF4's
            // currentEOFData.baseData.hdrData.eyeAdaptSpeed. At 0 it writes back what it read, so the eyes' adaptation goes on from theirs.
            auto* const ism = s.scopeKeepAdaptation ? RE::ImageSpaceManager::GetSingleton() : nullptr;
            const float adaptSpeed = ism ? ism->currentEOFData.baseData.hdrData.eyeAdaptSpeed : 0.0f;
            if (ism) ism->currentEOFData.baseData.hdrData.eyeAdaptSpeed = 0.0f;
            // [Scope] bNightVision: the pass reads the manager's current data as it runs (as the adaptation speed above shows), so a
            // night-vision scope's look goes into its cinematic and tint settings for this pass only, and they're put back after.
            auto* const nvIsm = v.nightVision ? RE::ImageSpaceManager::GetSingleton() : nullptr;
            RE::ImageSpaceBaseData::Cinematic nvCinematic{};
            RE::ImageSpaceBaseData::Tint      nvTint{};
            if (nvIsm) {
                auto& base = nvIsm->currentEOFData.baseData;
                nvCinematic = base.cinematicData;
                nvTint = base.tintData;
                const float* nv = s.scopeNightVisionLook;
                base.cinematicData = { nv[0], nv[1], nv[2] };
                base.tintData = { nv[3], { nv[4], nv[5], nv[6] } };
                static bool s_said = false;
                if (!s_said) {
                    s_said = true;
                    REX::INFO("scope: night vision: cinematic {:.2f} {:.2f} {:.2f} and tint {:.2f} ({:.2f} {:.2f} {:.2f}) in place of {:.2f} {:.2f} {:.2f} and {:.2f} ({:.2f} {:.2f} {:.2f})",
                        nv[0], nv[1], nv[2], nv[3], nv[4], nv[5], nv[6], nvCinematic.saturation, nvCinematic.brightness, nvCinematic.contrast,
                        nvTint.amount, nvTint.color.red, nvTint.color.green, nvTint.color.blue);
                }
            }
            WatchWorldTarget(true);
            {
                const EarlyPassUiGuard uiGuard;   // [Stereo] bWaitForUiJob: the scope's pass comes before the game's wait too
                RE::DrawWorld::Imagespace();
            }
            WatchWorldTarget(false);
            // [Stereo] iWorldTargetOther: the scope's picture from the target its own image-space pass ended in.
            auto* const finished = GameTarget(RE::BSGraphics::GetRendererData(), WorldTargetSlot());
            if (nvIsm) {
                nvIsm->currentEOFData.baseData.cinematicData = nvCinematic;
                nvIsm->currentEOFData.baseData.tintData = nvTint;
            }
            if (ism) ism->currentEOFData.baseData.hdrData.eyeAdaptSpeed = adaptSpeed;
            if (dump && finished) DumpBmp(finished, DumpDir() / "scope-image.bmp");
            if (g_scopeTex) {
                D3D11_TEXTURE2D_DESC have{};
                g_scopeTex->GetDesc(&have);
                if (have.Width != w || have.Height != h) { g_scopeTex->Release(); g_scopeTex = nullptr; }
            }
            if (!g_scopeTex) {
                D3D11_TEXTURE2D_DESC d{};
                d.Width = w; d.Height = h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc = { 1, 0 };
                d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
                if (SUCCEEDED(g_device->CreateTexture2D(&d, nullptr, &g_scopeTex))) REX::INFO("scope: picture texture {}x{}", w, h);
            }
            const float corner[4]{ 0, 0, static_cast<float>(w), static_cast<float>(h) };
            g_scopeValid = g_scopeTex && finished && blit::Draw(g_context, finished, g_scopeTex, true, nullptr, false, false, corner);
            g_scopeView = v;
            {   // the picture spans the frustum's tangents, which are the eye's over the magnification: tanHalf is the field's over it
                const float field = std::tan(0.5f * s.scopeFieldDegrees * 3.14159265f / 180.0f);
                const float m = v.tanHalf > 0 ? field / v.tanHalf : 1.0f;
                g_scopeTan[0] = field; g_scopeTan[1] = tan.x * m; g_scopeTan[2] = tan.y * m;
            }
            rtm->SetDynamicResolutionState(dynW, dynH, dynOn);
            g_skipSunShadows = false;
            gameFov = gameFovWas;
            a_gfx->SetTAAState(taaWas);
            {   // Another thread may change the culls while the picture renders (rls4: the body shown again during it). Logged, to find
                // who hid the first person for good after a weapons bench (the user's play test, F10 115213).
                if (drawFirst) *drawFirst = drawFirstWas;
                const bool fpChanged = fpHidden && !fpHidden->GetAppCulled();
                const bool bodyChanged = body && !body->GetAppCulled();
                static int s_fpChanged = 0, s_bodyChanged = 0;
                if (fpChanged && s_fpChanged++ < 20)
                    REX::INFO("scope: during the picture's render something showed the first person again (it was {} before); put back as it was", fpCulled ? "hidden" : "shown");
                if (bodyChanged && s_bodyChanged++ < 5)
                    REX::INFO("scope: during the picture's render something showed the body again (it was {} before); put back as it was", bodyCulled ? "hidden" : "shown");
                if (fpHidden) fpHidden->SetAppCulled(fpCulled);
                if (body) body->SetAppCulled(bodyCulled);
                std::size_t partsShown = 0;
                for (auto& [part, was] : s_fpParts) {
                    partsShown += !part->GetAppCulled();
                    part->SetAppCulled(was);
                }
                static int s_partsChanged = 0;
                if (partsShown && s_partsChanged++ < 20)
                    REX::INFO("scope: during the picture's render something showed {} of the first person's {} parts again; put back as they were", partsShown, s_fpParts.size());
                s_fpParts.clear();
            }
            root->local = headLocal;
            nicam->viewFrustum = headFrustum;
            CameraPlaced(root, nicam, -1);
            // What this render put on the z-prepass list would be drawn again by the left eye.
            if (s.clearZPrepass) { static REL::Relocation<void (*)()> clear{ REL::ID{ 2276968 } }; clear(); }
        }

        // [Scope] bDraw: each eye's camera as it drew, in first-person space, so the picture goes on the eyepiece where the gun was drawn. The
        // first-person camera is turned as the world camera is (DrawWorld::Move1stPersonToOrigin), and its frustum is the same.
        scope::EyeCamera g_eyeCamera[2];
        bool             g_eyeCameraKept[2]{};
        math::Vec3       g_eyeWorldAt[2];   // the eye's place in the world, where g_eyeCamera's is the first person's (the scope's space)
        // [VATS] bLog: whether anything rewrote the world camera's frustum while an eye was being drawn. In VATS the flat game's own
        // camera did, from the menu's job thread, so the left eye alone came out zoomed toward the target (vez0 to vez4, until [VATS]
        // bLeaveView). Counted each frame in VATS, logged once a second.
        struct EyeCameraCheck
        {
            bool          on = false;
            RE::NiFrustum placed[2]{};
            int           frames = 0, changed[2]{};
            std::chrono::steady_clock::time_point since{};
        } g_eyeCameraCheck;
        void EyeCameraPlaced(int a_eye)
        {
            auto& c = g_eyeCameraCheck;
            if (a_eye == 0) {
                static const RE::BSFixedString& kVats = Forever<RE::BSFixedString>("VATSMenu");
                auto* const ui = RE::UI::GetSingleton();
                c.on = GetSettings().vatsLog && ui && menus::IsOpen(ui, kVats);
            }
            if (!c.on) return;
            if (auto* const nicam = RE::Main::WorldRootCamera()) c.placed[a_eye] = nicam->viewFrustum;
        }
        void EyeCameraDrawn(int a_eye)
        {
            auto& c = g_eyeCameraCheck;
            auto* const nicam = c.on ? RE::Main::WorldRootCamera() : nullptr;
            if (!nicam) return;
            const auto& p = c.placed[a_eye];
            const auto& f = nicam->viewFrustum;
            if (f.left != p.left || f.right != p.right || f.top != p.top || f.bottom != p.bottom) ++c.changed[a_eye];
            if (a_eye != 1) return;
            ++c.frames;
            const auto now = std::chrono::steady_clock::now();
            if (c.since == std::chrono::steady_clock::time_point{}) c.since = now;
            if (now - c.since < std::chrono::seconds(1)) return;
            REX::INFO("vats: the world camera's frustum changed during the left eye's render in {} of {} frames, the right eye's in {}", c.changed[0], c.frames, c.changed[1]);
            c.frames = c.changed[0] = c.changed[1] = 0;
            c.since = now;
        }

        void KeepEyeCamera(int a_eye)
        {
            auto* const nicam = RE::Main::WorldRootCamera();
            g_eyeCameraKept[a_eye] = nicam != nullptr;
            if (!nicam) return;
            const float* const fp = FirstPersonCameraPosition();
            const auto& r = nicam->world.rotate;   // the NiCamera's rows: forward, up, right (Camera.cpp)
            const auto& f = nicam->viewFrustum;
            g_eyeCamera[a_eye] = { { fp[0], fp[1], fp[2] }, { r.entry[0].x, r.entry[0].y, r.entry[0].z }, { r.entry[1].x, r.entry[1].y, r.entry[1].z },
                { r.entry[2].x, r.entry[2].y, r.entry[2].z }, f.left, f.right, f.top, f.bottom };
            g_eyeWorldAt[a_eye] = { nicam->world.translate.x, nicam->world.translate.y, nicam->world.translate.z };
        }
        // [Stereo] bBorrowEdgeParts: the first person's forearms and hands, and what the hand holds, as balls where they're drawn, and the
        // right eye's first-person camera they're drawn from. The radii are generous, a forearm in a sleeve: its three bones are about 6
        // units apart, so balls of 7 leave no gap along it. The hand is the wrist, the knuckles, and the thumb's and middle finger's ends.
        // What's held is the box round its points (hands::HeldBox) as a row of balls, else its bound's one ball.
        constexpr int kMostHeldBalls = 12;
        int DrawnParts(std::array<borrow::Ball, 14 + kMostHeldBalls>& a_out, borrow::EyeView& a_view)
        {
            constexpr double kForearmUnits = 7, kWristUnits = 8, kFingerUnits = 6;
            // The first-person root is culled through the world's pass, which draws it in a pass of its own, so it can't say whether it's
            // shown: the camera's state does.
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const fp = player ? player->firstPerson3D.get() : nullptr;
            auto* const cam = RE::PlayerCamera::GetSingleton();
            if (!fp || !cam || !cam->currentState || cam->currentState->id.get() != RE::CameraState::kFirstPerson) return 0;
            const auto& e = g_eyeCamera[1];
            const math::Vec3* axes[4]{ &e.at, &e.forward, &e.up, &e.right };
            double* into[4]{ a_view.at, a_view.forward, a_view.up, a_view.right };
            for (int i = 0; i < 4; ++i) { into[i][0] = axes[i]->x; into[i][1] = axes[i]->y; into[i][2] = axes[i]->z; }
            a_view.left = e.left; a_view.rightTan = e.right_; a_view.top = e.top; a_view.bottom = e.bottom;
            static const auto& s_names = Forever<std::array<RE::BSFixedString, 14>>(std::array<RE::BSFixedString, 14>{ "RArm_ForeArm1", "RArm_ForeArm2", "RArm_ForeArm3", "RArm_Hand", "RArm_Finger13", "RArm_Finger31", "RArm_Finger33",
                "LArm_ForeArm1", "LArm_ForeArm2", "LArm_ForeArm3", "LArm_Hand", "LArm_Finger13", "LArm_Finger31", "LArm_Finger33" });
            static const RE::BSFixedString& s_weapon = Forever<RE::BSFixedString>("WEAPON");
            int n = 0;
            for (int i = 0; i < 14; ++i) {
                auto* const node = fp->GetObjectByName(s_names[i]);
                if (!node) continue;
                const auto& t = node->world.translate;
                a_out[n++] = { { t.x, t.y, t.z }, i % 7 < 3 ? kForearmUnits : i % 7 == 3 ? kWristUnits : kFingerUnits };
            }
            auto* const held = fp->GetObjectByName(s_weapon);
            if (!held || held->GetAppCulled()) return n;
            math::Vec3 lo, hi;
            if (hands::HeldBox(lo, hi)) {
                const double l[3]{ lo.x, lo.y, lo.z }, h[3]{ hi.x, hi.y, hi.z };
                const int made = borrow::BoxBalls(l, h, a_out.data() + n, kMostHeldBalls);
                const auto on = hands::ToXform(held->world);
                for (int k = n; k < n + made; ++k) {
                    auto& b = a_out[k];
                    const auto c = hands::Apply(on, math::Vec3{ static_cast<float>(b.c[0]), static_cast<float>(b.c[1]), static_cast<float>(b.c[2]) });
                    b.c[0] = c.x; b.c[1] = c.y; b.c[2] = c.z;
                    b.r *= held->world.scale;
                }
                return n + made;
            }
            if (held->worldBound.fRadius > 0) {
                const auto& b = held->worldBound;
                a_out[n++] = { { b.center.x, b.center.y, b.center.z }, b.fRadius };
            }
            return n;
        }

        // The eye's place on the scope's frame decides what it sees (ScopeLogic.h, SampleDisc): with no light through the exit pupil it's
        // not drawn, and the gun's own eyepiece shows.
        // [Book] bNoteText: the note's text, the book menu's movie as NGVR kept it from render target 19, over the page of the note's copy in
        // the world, from this eye: its corners from the page's shape, the part of the texture the page spans. Straight alpha, no depth:
        // the page is the nearest thing ahead while the menu's up.
        void DrawNoteOnEye(ID3D11Texture2D* a_eye, int a_eyeIndex)
        {
            if (!g_noteTexOk || !g_noteTex || a_eyeIndex < 0 || a_eyeIndex > 1 || !g_eyeCameraKept[a_eyeIndex]) return;
            if (book::NoteOnUiShown()) return;   // [Book] bNoteOnUi: on the panel instead
            math::Vec3 corners[4];
            float uv[4];
            if (!book::NoteQuad(corners, uv)) { g_noteTexOk = false; return; }
            scope::EyeCamera eye = g_eyeCamera[a_eyeIndex];
            eye.at = g_eyeWorldAt[a_eyeIndex];
            float clip[4][4];
            if (!scope::PointsClip(corners, eye, clip, 1.0f)) return;
            D3D11_TEXTURE2D_DESC d{};
            g_noteTex->GetDesc(&d);
            const float w = static_cast<float>(d.Width), h = static_cast<float>(d.Height);
            const float src[4]{ uv[0] * w, uv[1] * h, (uv[2] - uv[0]) * w, (uv[3] - uv[1]) * h };
            const bool drawn = blit::DrawQuad(g_context, g_noteTex, a_eye, clip, true, false, src);
            static int s_said[2]{};
            if (s_said[a_eyeIndex]++ % 600 == 0)
                REX::INFO("book: the note's text {} on the page in eye {}: corners at pixels ({:.0f} {:.0f}) ({:.0f} {:.0f}) ({:.0f} {:.0f}) ({:.0f} {:.0f}) ([Book] bNoteText)",
                    drawn ? "drawn" : "NOT drawn", a_eyeIndex, (0.5f + 0.5f * clip[0][0] / clip[0][3]) * 1000, (0.5f - 0.5f * clip[0][1] / clip[0][3]) * 1000,
                    (0.5f + 0.5f * clip[1][0] / clip[1][3]) * 1000, (0.5f - 0.5f * clip[1][1] / clip[1][3]) * 1000, (0.5f + 0.5f * clip[2][0] / clip[2][3]) * 1000,
                    (0.5f - 0.5f * clip[2][1] / clip[2][3]) * 1000, (0.5f + 0.5f * clip[3][0] / clip[3][3]) * 1000, (0.5f - 0.5f * clip[3][1] / clip[3][3]) * 1000);
        }

        void DrawScopeOnEye(ID3D11Texture2D* a_eye, int a_eyeIndex)
        {
            const auto& s = GetSettings();
            if (!s.scopeDraw || !g_scopeValid || !g_scopeTex || a_eyeIndex < 0 || a_eyeIndex > 1 || !g_eyeCameraKept[a_eyeIndex]) return;
            const auto& v = g_scopeView;
            const auto& eye = g_eyeCamera[a_eyeIndex];
            scope::Eyepiece ep;
            ep.radius = v.radius;
            ep.tanField = g_scopeTan[0];
            ep.tanX = g_scopeTan[1];
            ep.tanY = g_scopeTan[2];
            ep.relief = scope::Relief(s.scopeEyeRelief, v.radius, ep.tanField);
            ep.pupil = s.scopeExitPupil;
            ep.edge = s.scopePupilEdge;
            ep.window = v.window;   // [Scope] sEyepieces' five numbers: a sight's window
            ep.halfWidth = v.halfWidth;
            ep.halfHeight = v.halfHeight;
            const auto on = scope::EyeOn(v.at, v.forward, v.up, eye.at);
            const bool light = scope::AnyLight(on, ep);
            float corners[4][4];
            // [Scope] sScreenShapes: a recon screen is a display, seen by an eye anywhere behind it within fScreenViewDegrees, not only
            // through an exit pupil.
            const bool placed = v.screen ? scope::FacesScreen(on, s.scopeScreenViewDegrees) && scope::RectClip(v.at, v.forward, v.up, v.halfWidth, v.halfHeight, eye, corners)
                                         : light && (v.window ? scope::RectClip(v.at, v.forward, v.up, v.halfWidth, v.halfHeight, eye, corners)
                                                              : scope::DiscClip(v.at, v.forward, v.up, v.radius, eye, corners));
            const auto crop = v.screen ? scope::ScreenCrop(v.halfWidth, v.halfHeight, ep.tanField, ep.tanX, ep.tanY) : scope::Crop{};
            static int s_logged[2]{};
            if (s.scopeLog && s_logged[a_eyeIndex]++ % 600 == 0) {
                // Where the scope's line is in this eye, for the crosshair: a direction, so as far away as anything.
                float ax = 0, ay = 0;
                const bool ahead = scope::DirectionInEye(v.forward, eye, ax, ay);
                D3D11_TEXTURE2D_DESC d{};
                a_eye->GetDesc(&d);
                REX::INFO("scope: eye {} at {}: {:.2f} right, {:.2f} up and {:.2f} behind the eyepiece; relief {:.2f}, pupil {:.2f}, field {:.4f}, picture {:.4f} x {:.4f}; {}; "
                          "the scope's line at pixel ({:.1f} {:.1f}) of {}x{}{}; the eye's frustum {:.4f} {:.4f} {:.4f} {:.4f}",
                    a_eyeIndex, s_logged[a_eyeIndex], on.x, on.y, on.z, ep.relief, ep.pupil, ep.tanField, ep.tanX, ep.tanY,
                    v.screen ? (placed ? std::format("a recon screen {:.2f} by {:.2f}, drawn, {:.3f} by {:.3f} of the picture", 2 * v.halfWidth, 2 * v.halfHeight, crop.x, crop.y)
                                       : std::string("a recon screen, not facing the eye")) :
                    !light ? std::string("no light through, not drawn") : !placed ? std::string("not in front of the eye") :
                    std::format("drawn{}{}", v.window ? std::format(", a window {:.2f} by {:.2f}", 2 * v.halfWidth, 2 * v.halfHeight) : std::string(),
                        v.reticleCount > 0 ? std::format(", the scope's own reticle ({} shape{}) in place of the crosshair", v.reticleCount, v.reticleCount > 1 ? "s" : "") : std::string()),
                    (0.5f + 0.5f * ax) * static_cast<float>(d.Width),
                    (0.5f - 0.5f * ay) * static_cast<float>(d.Height), d.Width, d.Height, ahead ? "" : ", behind the eye", eye.left, eye.right_, eye.top, eye.bottom);
            }
            if (!placed) return;
            // A screen seen from the side isn't looking through: scripts that wait for the player's sights (the recon scope's marking)
            // still need the eye on the axis.
            if (!v.screen || light) scope::NoteLookedThrough();
            blit::ScopeLook look;
            look.reticleWidth = s.scopeReticleWidth;
            std::copy_n(s.scopeReticleColor, 4, look.reticle);
            look.rimShare = s.scopeRimShare;
            look.rimDarkness = s.scopeRimDarkness;
            look.tanField = ep.tanField;
            look.tanX = ep.tanX;
            look.tanY = ep.tanY;
            look.eye[0] = on.x; look.eye[1] = on.y; look.eye[2] = on.z;
            look.radius = ep.radius;
            look.relief = ep.relief;
            look.pupil = ep.pupil;
            look.edge = ep.edge;
            look.screen = v.screen;
            look.cropX = crop.x;
            look.cropY = crop.y;
            look.window = v.window;
            look.halfWidth = v.halfWidth;
            look.halfHeight = v.halfHeight;
            // [Scope] sReticleShapes: the scope's own reticle where it points, in place of the crosshair.
            look.ownCount = v.screen ? 0 : v.reticleCount;
            for (int k = 0; k < look.ownCount; ++k) {
                const auto& r = v.reticles[k];
                look.own[k].texture = r.texture;
                look.own[k].halfX = r.halfX;
                look.own[k].halfY = r.halfY;
                look.own[k].ahead = r.ahead;
                std::copy_n(r.colour, 4, look.own[k].colour);
            }
            if (look.ownCount > 0) look.reticle[3] = 0;
            look.ownSpread = s.scopeReticleSpreadPixels;
            // [Scope] bGameReticle: the game's overlay in place of the scope's own shapes and the crosshair, once its picture of the frame
            // wanted is kept; until then, those as they were.
            if (v.gameFrame >= 0)
                if (auto* const game = GameReticlePicture(v.gameFrame)) {
                    static int s_said = 0;
                    if (s_said < 2) { ++s_said; REX::INFO("stereo: [Scope] bGameReticle: the overlay's frame {} in the scope's picture (eye {})", v.gameFrame, a_eyeIndex); }
                    look.game = game;
                    look.gameAperture = s.scopeGameReticleAperture;
                    look.ownCount = 0;
                    look.reticle[3] = 0;
                } else if (static int s_missed = 0; s_missed < 4 && g_frames % 200 == 0) {
                    ++s_missed;
                    REX::INFO("stereo: [Scope] bGameReticle: no picture of the overlay's frame {} yet (a picture {}, of frame {} from {} draws, asked at {}, now {})", v.gameFrame,
                        g_gameReticle.srv != nullptr, g_gameReticle.frame, g_gameReticle.kept, g_gameReticle.seen, g_frames);
                }
            // [Scope] bScreenDepth: the eye's depth as the laser sight reads it, so the scope's own rim over the screen's edge (the
            // pistols' recon models, rtn1) and a hand in front stay in front. [Scope] bEyepieceDepth: a round eyepiece's picture the same.
            if (v.screen ? s.scopeScreenDepth : s.scopeEyepieceDepth) {
                blit::GlowLook depth;
                sight::DepthInto(depth, EyeDepthKept(a_eyeIndex));
                look.depth = depth.depth;
                look.p22 = depth.p22; look.p32 = depth.p32; look.firstTop = depth.firstTop; look.firstNear = depth.firstNear;
                look.drawnX = depth.drawnX; look.drawnY = depth.drawnY;
                // [Scope] fEyepieceDepthMargin: an eyepiece's own, so the scope's glass just behind its picture doesn't hide it: the Harpoon
                // Gun's Short Scope has its glass tilted 42 degrees, half of it up to 1.0 unit nearer than the picture's middle, and the
                // user saw the picture "still occluded by the model" (the weapon test of 27 November, F10 23:34:21).
                // [Scope] fWindowDepthMargin: a window's, so the sight's frame round it stays in front of the picture's corners.
                look.depthMargin = v.screen ? s.scopeScreenDepthMargin : v.window ? s.scopeWindowDepthMargin : s.scopeEyepieceDepthMargin;
            }
            blit::DrawScope(g_context, g_scopeTex, a_eye, corners, look);
        }

        // [VR] bWaitAtGBuffer with iWaitSite 1: the frame's wait made after NGVR's frame setup (the hands, the body, the scope's render),
        // which ran while the GPU finished the frame before, and the camera placed again from the wait's head pose before the left eye's
        // setup, so both eyes are drawn from it. The hands keep the poses predicted at the world's render.
        void WaitBeforeLeftEye()
        {
            g_waitArmed = false;
            auto* hs = GetHeadset();
            if (!hs) return;
            const auto t0 = std::chrono::steady_clock::now();
            if (Frame waited; hs->WaitBeforeEyes(waited) && waited.head.valid) {
                threadtrace::SetPath(true);
                Frame f = GetLatestFrame();
                f.head = waited.head;
                SetLatestPoses(f);
                g_renderFrame.head = waited.head;
                g_renderFrame.headsetOff = waited.headsetOff;
                PlaceCameraFromNewestPose();
            }
            g_lateWaitMs += Ms(t0, std::chrono::steady_clock::now());
        }
        void HookedRenderPreUI()
        {
            if (g_waitEnded.time_since_epoch().count()) {
                g_tToWorld.add(Ms(g_waitEnded, std::chrono::steady_clock::now()));
                g_waitEnded = {};
            }
            UseWorldDepth(true);
            if (g_uiBindTrace) REX::INFO("uibind: world render starts");
            WrapInterface3D();
            ++g_worldFrames;
            g_worldThread = ::GetCurrentThreadId();
            if (g_worldFrames == 1) DebugGameLoaded();   // a new game from the console sends no load message
            culltrace::RenderStarts();
            if (const auto& s = GetSettings(); s.dumpFrame > 0 && g_worldFrames == static_cast<std::uint64_t>(s.dumpFrame)) {
                g_dumpPending = true;
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    const auto& pos = player->data.location; const auto& ang = player->data.angle;
                    REX::INFO("stereo: dump at world render {}: player at ({:.0f} {:.0f} {:.0f}) heading {:.1f} deg, cell {}", g_worldFrames, pos.x, pos.y, pos.z,
                        math::Deg(ang.z), player->parentCell ? player->parentCell->GetFormEditorID() : "-");
                }
            }
            auto* hs = GetHeadset();
            const auto& s = GetSettings();
            g_stereoFrame = s.stereo && hs && g_device;
            treeguard::RenderStarts(s.treeEditsBetweenRenders && g_stereoFrame);   // before the counts: a wait for an edit isn't an overlap; ended at the right eye
            g_pollsAtWorldStart = InputPollCount();
            g_cameraUpdatesAtWorldStart = CameraUpdateCount();
            wetao::BeforeWorld(false);   // [Stereo] bAoForRain, the scope's render and the left eye's
            g_predicted = g_waitArmed = false;
            // [VR] bWaitWhenLate: the governor says where this frame's wait is made
            g_frameWaitJudged = hs && s.latePoseWait && s.waitAtGBuffer && s.waitWhenLate && g_gBufferWaitHooked && g_stereoFrame;
            if (hs && s.latePoseWait) {
                // [VR] bLatePoseWait: the frame's wait made here, once the game's update is done, so the update ran while the GPU finished the
                // frame before. The camera (PlaceCameraFromNewestPose) and the hands (hands::Update) below take these poses.
                // [VR] bWaitAtGBuffer: the poses predicted here instead, and the wait made at the left eye's G-buffer (WaitAtGBuffer).
                const auto tw0 = std::chrono::steady_clock::now();
                Frame late;
                if (s.waitAtGBuffer && (!g_frameWaitJudged || g_waitGov.on) && g_gBufferWaitHooked && g_stereoFrame && hs->PredictBeforeWait(late)) {
                    g_predicted = true;
                    hands::SteadyHands(late);
                    SetLatestPoses(late);
                } else if (hs->WaitBeforeEyes(late)) {
                    hands::SteadyHands(late);
                    SetLatestPoses(late);
                    threadtrace::SetPath(true);
                }
                g_lateWaitMs += Ms(tw0, std::chrono::steady_clock::now());
            }
            g_meterWorld = g_stereoFrame;   // [PerfMeter]
            g_meterWait = hs && s.latePoseWait ? (g_predicted ? 2 : 1) : 0;
            g_renderFrame = GetLatestFrame();
            auto& pt = g_pauseTrace;
            if (s.traceAfterPause > 0) {
                auto* const ui = RE::UI::GetSingleton();
                const bool paused = ui && ui->GameIsPaused();
                if (pt.wasPaused && !paused) {
                    pt.left = s.traceAfterPause;
                    pt.index = 0;
                    REX::INFO("trace after pause: the game unpaused at world render {}", g_worldFrames);
                }
                pt.wasPaused = paused;
                if (pt.left > 0) std::copy_n(FirstPersonCameraPosition(), 3, pt.game);
            }
            if (g_stereoFrame) {
                PlaceCameraFromNewestPose();
                slowwork::Run("hands::Update", [] { hands::Update(g_renderFrame); });
                holotape::PoseDeck();   // [Pipboy] bTapeDeckOpens, after the arms
            }
            slowwork::Run("body::Update", [] { body::Update(); });
            if (g_stereoFrame) lamp::Update();   // [Pipboy] bLightFollowsHead
            if (g_stereoFrame) handhud::Update();
            handhud::SetMovieValues();
            WatchActor();
            WatchInventory();
            ApplyPrecullMode(g_stereoFrame);
            if (!g_stereoFrame) {
                KeepFirstPersonHistory(-1);
                (*g_renderHook)();
                CopyBackBufferTo(g_world, g_worldValid);
                return;
            }
            ++g_stereoFrames;
            // Left eye: world, then the image-space pass the caller would only run once, then keep the picture.
            auto t0 = std::chrono::steady_clock::now();   // taken again after the scope's render, so the left eye's time is its own
            bool& gameFov = GameFovSetsFrustum();
            const bool gameFovWas = gameFov;
            if (s.useEyeFrustum) gameFov = false;
            // The camera jitters for TAA on the renderer's own TAA state, whether or not the resolve runs: with the resolve
            // off, that's a picture that shakes by half a pixel every frame. The game clears this for menus the same way.
            auto* const gfx = RE::BSGraphics::State::GetSingleton();
            const auto taaWas = gfx->GetTAAState();
            // DLSS wants the jitter, with its own values, and the resolve off: HookedTaaIsActive answers false.
            const bool useDlss = dlss::Ready();
            std::uint32_t eyeW = 0, eyeH = 0;
            EyeTargetSize(eyeW, eyeH);
            if (useDlss) gfx->SetTAAState(RE::BSGraphics::TAA_STATE::kEnabled);
            else if (s.disableTAA) gfx->SetTAAState(RE::BSGraphics::TAA_STATE::kDisabled);
            gputimer::Stamp(gputimer::kStart);
            RenderScope(gfx);
            gputimer::Stamp(gputimer::kScope);
            g_waitArmed = std::exchange(g_predicted, false);   // [VR] bWaitAtGBuffer: after the scope's render, which may fill a G-buffer of its own
            if (g_waitArmed && s.waitSite == 1) WaitBeforeLeftEye();
            t0 = std::chrono::steady_clock::now();
            g_stageEyeMark = t0;
            g_stageEyeDraws = g_drawCalls;
            g_eyeIndex = 0;
            threadtrace::SetEye(0);
            if (s.keepLeftLists) SetAutoClear(false);
            PixelTraceBegin(0);
            vats::BeforeEyes();
            ApplyEye(0);
            hands::NoteBeamsAtEye(0);
            KeepEyeCamera(0);
            EyeCameraPlaced(0);
            RestoreDynamicFrame();   // one a frame left owing never carries into the next
            if (useDlss) dlss::LatchFrame();   // [DLSS] sMode, sPreset and fRenderFraction, live
            g_frameRatio = FrameRatio(s, useDlss, g_scopeRendered);
            g_frameDynamic = useDlss && s.dlssDynamic && !s.borrowRightEye && !g_frameMenuWhole;   // those frames aren't judged
            if ((g_frameDynamic || s.perfMeter) && !s.traceGpu && !std::exchange(g_dynTimer, true)) gputimer::Init(g_device, g_context);   // its GPU span, or [PerfMeter]'s
            if (useDlss) dlss::FollowRatio(g_frameRatio > 0 ? g_frameRatio : 1.0f);   // [DLSS] bMipBias: log2 of what's drawn over the output, less 1
            if (useDlss) SetEyeJitter(0, DynamicSide(s, useDlss, eyeW), DynamicSide(s, useDlss, eyeH));
            g_shareSunShadows = s.sunShadowsOnce;
            std::ranges::fill(g_sunMap.saved, false);
            if (s.firstPersonHistory) KeepFirstPersonHistory(0);
            {   // Each change of the first person's cull as the left eye starts, with the camera's state: who hid the gun and hands.
                static int s_last = -1, s_logged = 0;
                auto* const p = RE::PlayerCharacter::GetSingleton();
                auto* const fp = p ? p->firstPerson3D.get() : nullptr;
                const int now = fp ? fp->GetAppCulled() : -1;
                if (now != s_last && s_logged < 200) {
                    ++s_logged;
                    auto* const cam = RE::PlayerCamera::GetSingleton();
                    REX::INFO("first person: {} at world render {}; camera state {}, weapon state {}", now == 1 ? "hidden" : now == 0 ? "shown" : "none",
                        g_worldFrames, cam && cam->currentState ? static_cast<int>(cam->currentState->id.get()) : -1, p ? static_cast<int>(p->weaponState) : -1);
                }
                s_last = now;
            }
            if (pt.left > 0) {
                auto* const cam = RE::PlayerCamera::GetSingleton();
                auto* const p = RE::PlayerCharacter::GetSingleton();
                pt.cameraState = cam && cam->currentState ? static_cast<int>(cam->currentState->id.get()) : -1;
                pt.weaponState = p ? static_cast<int>(p->weaponState) : -1;
                pt.hands = hands::UpdateExit();
                auto* const fp = p ? p->firstPerson3D.get() : nullptr;
                pt.culled = fp && fp->GetAppCulled();
                auto* const hand = GunHandNode();
                pt.handFound = hand != nullptr;
                if (hand) pt.placed = hand->world.translate;
                std::copy_n(FirstPersonCameraPosition(), 3, pt.drew);
            }
            TraceLightFlag("before", "the left eye's render");
            // [Debug] fDynamicResTest: the renderer's own dynamic resolution for the left eye, to see whether a small third render for a scope
            // can be had this way. The ratios are RenderTargetManager +0xFB8 and +0xFBC: CommonLibF4's GetDynamicResolutionOffsets, and
            // UpdateDynamicResolution (ID 2277195, 0x141839ed0) writing 1.0 to both. The game's code reads them in 56 places.
            // Mode 3 ([Debug] iDynamicResTestMode, with DLSS only): both eyes, the ratio left in place through the right eye's image-space and
            // put back once its picture is upscaled (RestoreDynamicFrame).
            // [DLSS] bDynamic: the same as mode 3 at the controller's ratio (g_frameRatio).
            const bool dynTest = s.dynamicResTest > 0 && s.dynamicResTestMode != 3;   // modes 1 and 2: the left eye only, for tests
            const float dynRatio = dynTest ? s.dynamicResTest : g_frameRatio;
            auto* const dynRtm = dynRatio > 0 ? RE::BSGraphics::RenderTargetManager::GetSingleton() : nullptr;
            float dynW = 1, dynH = 1;
            bool dynOn = false;
            if (dynRtm) {
                dynW = dynRtm->GetDynamicWidthRatio();
                dynH = dynRtm->GetDynamicHeightRatio();
                dynOn = dynRtm->IsDynamicResolutionCurrentlyActivated();
                dynRtm->SetDynamicResolutionState(dynRatio, dynRatio, true);
                if (!dynTest) {
                    g_dynFrame = { dynW, dynH, dynOn, true, {} };
                    g_dynFrame.asked = dynRatio;
                    foveate::SetDrawn(dynRatio, dynRatio);
                }
                static int s_dynLogged = 0;
                if (s_dynLogged++ < 3) REX::INFO("dynres: the left eye at {:.2f} a side ({}); before it {:.2f} x {:.2f}, activated {}", dynRatio,
                    dynTest ? std::format("test mode {}", s.dynamicResTestMode) : s.dlssDynamic ? std::string("[DLSS] bDynamic")
                        : s.dynamicResTest > 0 ? std::string("test mode 3") : std::string("[DLSS] sMode or fRenderFraction under the targets' size"), dynW, dynH, dynOn);
            }
            g_eyeWorld = 0;
            g_forwardFires[0] = g_forwardFires[1] = 0;
            g_keptBeforeForward = false;
            PrepareDynamicEye(s, 0);
            (*g_renderHook)();
            g_eyeWorld = -1;
            NoteEyeDrawn(0);
            if (g_forwardHooked && g_forwardFires[0] != 1) { static int s_warned = 0; if (s_warned++ < 3) REX::WARN("borrow: the left eye's world reached the forward stage {} times, where 1 was expected", g_forwardFires[0]); }
            if (dynRtm && dynTest && s.dynamicResTestMode == 1) dynRtm->SetDynamicResolutionState(dynW, dynH, dynOn);
            TraceLightFlag("after", "the left eye's render");
            EyeCameraDrawn(0);
            if (pt.left > 0)
                if (auto* const hand = GunHandNode()) pt.afterLeft = hand->world.translate;
            gputimer::Stamp(gputimer::kWorldL);
            // [Debug] bDumpDepth: the colour targets as the left eye's world render leaves them, to see which holds the lit scene.
            if (g_dumpPending && s.dumpDepth) {
                if (auto* rd = RE::BSGraphics::GetRendererData())
                    for (const int slot : { 1, 2, 3, 4, kAoNormalsSlot })
                        if (auto* t = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[slot].texture)) DumpBmp(t, DumpDir() / std::format("leftworld-rt{}.bmp", slot));
            }
            if (g_dumpPending && s.logNonFinite)
                if (auto* rd = RE::BSGraphics::GetRendererData()) LogNonFinite(GameTarget(rd, s.borrowColourTarget), "the left eye's world");
            if (g_borrowReady && g_keptBeforeForward) {
                borrow::KeepLeftHighlight(g_context, HighlightMask(RE::BSGraphics::GetRendererData()));
            } else if (g_borrowReady) {
                auto* const rd = RE::BSGraphics::GetRendererData();
                borrow::KeepLeft(g_context, MainDepthTexture(), GameTarget(rd, s.borrowColourTarget), GameTarget(rd, s.dlssMotionTarget), EyeCamera(), HighlightMask(rd),
                                 s.borrowAoDepth && s.borrowAoNormals ? GameTarget(rd, kAoNormalsSlot) : nullptr);
            }
            g_keptDepthNow[1] = false;
            if (KeepsEyeDepth()) KeepEyeDepth(0); else g_keptDepthNow[0] = false;
            pixeltrace::EyeEnd(0);
            if (s.traceStages) StageEyeEnd(0);
            if (s.logHeadLag) LogHeadLag();
            const auto t1 = std::chrono::steady_clock::now();
            auto* renderer = RE::BSGraphics::Renderer::GetSingleton();
            std::optional<EarlyPassUiGuard> uiGuard;
            uiGuard.emplace();   // [Stereo] bWaitForUiJob: before the renderer's lock, so the job never waits on it while holding ours
            if (s.stereoLockImagespace && renderer) renderer->Lock();
            LogImagespace(0);
            if (g_dumpPending && s.logNonFinite)
                if (auto* rd = RE::BSGraphics::GetRendererData()) LogNonFinite(GameTarget(rd, s.borrowColourTarget), "the left eye's image-space input");
            const auto leftDraws = g_drawCalls;
            WatchWorldTarget(true);
            RE::DrawWorld::Imagespace();
            WatchWorldTarget(false);
            g_isDraws[0][0] += g_drawCalls - leftDraws;
            pixeltrace::ImagespaceEnd(0);
            if (s.stereoLockImagespace && renderer) renderer->Unlock();
            uiGuard.reset();
            CopyWorldTargetTo(g_eyeTex[0], g_eyeValid[0], 0);
            if (dynRtm && dynTest && s.dynamicResTestMode == 2) dynRtm->SetDynamicResolutionState(dynW, dynH, dynOn);
            const auto t2 = std::chrono::steady_clock::now();
            // The z-prepass list (ID 2276968 clears it, DoZPrePass 2276973 draws it; the game clears once a frame, from 0x1403715b5 and 0x140a3e060) still
            // holds what the left eye just drew. Left there, the right eye draws all of it again on top of its own: at Boston
            // Common 3,742 z-prepass draws against the left eye's 1,873. It's depth only, so nothing shows but the time.
            if (s.clearZPrepass) { static REL::Relocation<void (*)()> clear{ REL::ID{ 2276968 } }; clear(); }
            if (s.keepLeftLists) SetAutoClear(true);
            // Right eye: world now; the caller's own Imagespace follows and HookedImagespace keeps that picture.
            g_eyeIndex = 1;
            threadtrace::SetEye(1);
            PixelTraceBegin(1);
            g_stageEyeMark = std::chrono::steady_clock::now();
            g_stageEyeDraws = g_drawCalls;
            ApplyEye(1);
            wetao::BeforeWorld(true);
            hands::NoteBeamsAtEye(1);
            KeepEyeCamera(1);
            EyeCameraPlaced(1);
            const auto tBegin = std::chrono::steady_clock::now();
            if (s.beginSecondEye) RE::DrawWorld::Begin();   // the game's per-frame setup, which its caller ran once before the first eye
            g_secondBeginMs = Ms(tBegin, std::chrono::steady_clock::now());
            if (useDlss) SetEyeJitter(1, DynamicSide(s, useDlss, eyeW), DynamicSide(s, useDlss, eyeH));
            g_skipSunShadows = g_shareSunShadows;
            DepthBounds(false);
            if (g_boundsAvailable) {
                const int phase = gputimer::Windows() % 3;   // off, the mask, the mask and the depth bounds test
                g_maskThisEye = g_maskHooked && phase >= 1;
                g_boundsThisEye = phase == 2;
            } else {
                g_maskThisEye = g_maskHooked && gputimer::Windows() % 2 == 1;
            }
            g_borrowThisEye = g_borrowReady && (!s.borrowAlternate || gputimer::Windows() % 2 == 1);
            g_maskClears = 0;
            g_passTrace = g_passHooked && g_worldFrames == 600;
            g_passStage = nullptr;
            if (s.firstPersonHistory) KeepFirstPersonHistory(1);
            TraceLightFlag("before", "the right eye's render");
            g_eyeWorld = 1;
            g_composedBeforeForward = false;
            PrepareDynamicEye(s, 1);
            (*g_renderHook)();
            g_eyeWorld = -1;
            NoteEyeDrawn(1);
            if (g_forwardHooked && g_forwardFires[1] != 1) { static int s_warned = 0; if (s_warned++ < 3) REX::WARN("borrow: the right eye's world reached the forward stage {} times, where 1 was expected", g_forwardFires[1]); }
            TraceLightFlag("after", "the right eye's render");
            EyeCameraDrawn(1);
            if (pt.left > 0) {
                --pt.left;
                const auto apart = [](const RE::NiPoint3& a, const RE::NiPoint3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); };
                auto* const hand = GunHandNode();
                const float byLeft = pt.handFound ? apart(pt.placed, pt.afterLeft) : -1.0f;
                const float byRight = pt.handFound && hand ? apart(pt.placed, hand->world.translate) : -1.0f;
                float holdLive = 0, holdUsed = 0;
                hands::HoldTrace(holdLive, holdUsed);
                REX::INFO("trace after pause {}: camera state {}, weapon state {}; hands {}; first person culled {}; the first-person camera ({:.2f} {:.2f} {:.2f}) as the game "
                          "left it, ({:.2f} {:.2f} {:.2f}) for the left eye; the gun hand at ({:.1f} {:.1f} {:.1f}), moved {:.2f} by the end of the left eye's render and {:.2f} by the right's; "
                          "the animation holds the weapon {:.1f} from the hand, {:.1f} used",
                    ++pt.index, pt.cameraState, pt.weaponState, pt.hands, pt.culled, pt.game[0], pt.game[1], pt.game[2], pt.drew[0], pt.drew[1], pt.drew[2],
                    pt.placed.x, pt.placed.y, pt.placed.z, byLeft, byRight, holdLive, holdUsed);
            }
            if (g_passTrace) g_passStage = "image-space, after the world";
            if ((g_maskThisEye || g_borrowThisEye) && g_maskClears != 1) { static int s_warned = 0; if (s_warned++ < 3) REX::WARN("mask: the right eye cleared the main depth {} times, where 1 was expected", g_maskClears); }
            g_maskThisEye = false;
            if (g_dumpPending && s.logNonFinite)
                if (auto* rd = RE::BSGraphics::GetRendererData()) LogNonFinite(GameTarget(rd, s.borrowColourTarget), g_borrowThisEye ? "the right eye's world, before the borrow's compose" : "the right eye's world");
            if (g_borrowThisEye) {
                // Image-space has to run on every pixel.
                DepthBounds(false);
                auto* const rd = RE::BSGraphics::GetRendererData();
                if (g_composedBeforeForward) {
                    borrow::FinishRightHighlight(g_context, HighlightMask(rd));
                } else {
                    gputimer::StageStamp(1, "before the compose");
                    borrow::FinishRight(g_context, MainDepthTexture(), GameTarget(rd, s.borrowColourTarget), GameTarget(rd, s.dlssMotionTarget), HighlightMask(rd));
                    gputimer::StageStamp(1, "borrow compose");
                }
                if (g_dumpPending && s.dumpDepth) LogBorrowed();
            }
            g_borrowThisEye = false;
            g_skipSunShadows = g_shareSunShadows = false;
            gputimer::Stamp(gputimer::kWorldR);
            if (KeepsEyeDepth()) KeepEyeDepth(1); else g_keptDepthNow[1] = false;
            pixeltrace::EyeEnd(1);
            if (s.traceStages) StageEyeEnd(1);
            gameFov = gameFovWas;
            gfx->SetTAAState(taaWas);
            const auto t3 = std::chrono::steady_clock::now();
            // [VR] bWaitAtGBuffer: the wait made inside the left eye is the pose wait's, not the eye's
            const double gBufferWait = std::exchange(g_gBufferWaitMs, 0.0);
            if (s.latePoseWait && s.waitAtGBuffer && s.waitSite == 0) g_tGBufferWait.add(gBufferWait);
            g_tWorld0.add(Ms(t0, t1) - gBufferWait); g_tImage0.add(Ms(t1, t2)); g_tWorld1.add(Ms(t2, t3));
            if (s.traceStages) StageFrameDone();
            threadtrace::FrameDone();
            visquery::FrameDone();
            g_tImageStart = t3;
        }
        // [Debug] iDumpFrame: every 8-bit colour render target after the image-space pass, to find where the picture is.
        void DumpRenderTargets()
        {
            auto* rd = RE::BSGraphics::GetRendererData();
            if (!rd) return;
            const auto dir = DumpDir();
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            if (auto* manager = RE::BSGraphics::RenderTargetManager::GetSingleton()) {
                std::string map;
                for (std::size_t i = 0; i < 101; ++i) map += std::format(" {}:{}", i, static_cast<int>(manager->GetRenderTargetPlatformID(i)));
                REX::INFO("stereo: render targets, logical:slot{}", map);
                map.clear();
                for (std::size_t i = 0; i < static_cast<std::size_t>(RE::BSGraphics::DepthStencilTargetID::kCount); ++i) {
                    const auto slot = static_cast<int>(manager->GetDepthStencilTargetPlatformID(i));
                    D3D11_TEXTURE2D_DESC d{};
                    if (slot >= 0 && slot < static_cast<int>(std::size(rd->depthStencilTargets))) {
                        if (auto* tex = reinterpret_cast<ID3D11Texture2D*>(rd->depthStencilTargets[slot].texture)) tex->GetDesc(&d);
                    }
                    map += std::format(" {}:{}({}x{})", i, slot, d.Width, d.Height);
                }
                REX::INFO("stereo: depth targets, logical:slot(size){}", map);
            }
            for (int i = 0; i < 101; ++i) {
                auto* tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[i].texture);
                if (!tex) continue;
                D3D11_TEXTURE2D_DESC d{};
                tex->GetDesc(&d);
                REX::INFO("stereo: render target {}: {}x{} format {} mips {} bind {:#x}", i, d.Width, d.Height, static_cast<int>(d.Format), d.MipLevels, d.BindFlags);
                if (d.Width >= 512 && d.Height >= 512) DumpBmp(tex, dir / std::format("rt{:02}.bmp", i));
                if (d.Format == DXGI_FORMAT_R8G8B8A8_UNORM && d.Width >= 512) DumpBmp(tex, dir / std::format("rt{:02}a.bmp", i), true);   // the alpha, for a layer
            }
        }

        // The five calls after DrawWorld::Imagespace in its caller (re/text.asm 0x140c383dd .. 0x140c383fb, IDs 2284888,
        // 2284747, 2224097, 2318323, 2318369): the back buffer is dumped after each at the dump frame, to see where the
        // finished picture and then the UI arrive.
        // Round two: the five calls that follow Imagespace in its caller, then the five calls inside ID 2318323
        // (0x1421fa3b0). With [Debug] bMarkBackBuffer the back buffer is magenta until the frame paints it.
        constexpr std::uintptr_t kProbeSites[]{ 0xc383dd, 0xc383e8, 0xc383f1, 0xc383f6, 0xc383fb, 0x21fa3bd, 0x21fa3cb, 0x21fa3d7, 0x21fa3e5, 0x21fa3ea };
        constexpr int kProbes = 10;
        REL::THook<void()>* g_probeHooks[kProbes]{};
        template <int N>
        void HookedProbe()
        {
            (*g_probeHooks[N])();
            if (g_dumpPending) {
                ID3D11Texture2D* probe = nullptr; bool valid = false;
                CopyBackBufferTo(probe, valid);
                if (valid) { DumpBmp(probe, DumpDir() / std::format("after{}.bmp", N)); probe->Release(); }
            }
        }

        // ---- the flat panel: what the game draws flat, floating ahead of the eyes ----------------------------------
        ID3D11Texture2D* g_panelEye[2]{};   // the eyes on frames with no world of their own: black, with the panel
        ID3D11Texture2D* g_shown[2]{};      // what the headset was last given for each eye, for the window and the flipbook
        ID3D11Texture2D* Shown(int a_eye) { return g_shown[a_eye] ? g_shown[a_eye] : g_eyeTex[a_eye]; }

        // The game's menu stack holds a menu that doesn't leave the world on show ([UI] sWorldMenus, bPanelOnlyForInput).
        bool MenuNeedsPanel()
        {
            auto* uiSingleton = RE::UI::GetSingleton();
            if (!uiSingleton) return false;
            return ui::NeedsPanel(panel::MenusUp(), terminal::WorldMenus(GetSettings().worldMenus), GetSettings().panelOnlyForInput);
        }

        // [UI] sWholePictureMenus: a menu is up that the game draws straight into its picture, not into the UI's layer
        // (iMenuLayer). The perk chart is: lz15's dump of every render target had none of it, the UI's layer only the HUD's
        // HP and AP, while the presented frame had the whole chart (lz16 present.bmp). Its flags (0x40d04c3) are a plain flat
        // menu's, renderer FlatScreenModel, but for kLargeScaleformRenderCacheMode, which no other menu measured had.
        bool WholePictureMenuUp()
        {
            auto* uiSingleton = RE::UI::GetSingleton();
            const auto& list = GetSettings().wholePictureMenus;
            if (!uiSingleton || list.empty()) return false;
            for (const auto& m : menus::Stack(uiSingleton)) { if (m && ui::NameInList(list, m->menuName.c_str())) return true; }
            return false;
        }

        // DrawWorld::Imagespace calls two function pointers that draw the interface's 3D pieces (re/text.asm 0x1421fa293 and 0x1421fa2d0). The game stores
        // them every frame, through 0x1421fa6f0 and 0x1421fa700, as the same function with a flag (0x140a3b640, 0x140a3b650). The second is where the HUD's
        // widgets reach the UI's layers, with the main depth target bound: a bind trace shows it inside the world's window. So those calls get the UI's depth.
        using InterfaceFn = std::uint64_t (*)(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t);
        InterfaceFn g_interfaceFn[2]{};
        // [Stereo] sKeepScreenMenus: the game draws a menu's screen in the world (a terminal's monitor) from one render target, [Pipboy]
        // iScreenTarget, which the first interface call rewrites in each picture's image-space pass: in the left eye's, NGVR's extra one,
        // it binds slot 53, draws nothing there and copies it into 52; in the right eye's it draws the menu into 53 (6 draws) and copies
        // that (trm1's bind trace). So the right eye's world showed an empty screen and the left eye's the last frame's (tc18, trm0).
        // While a listed menu is up, the target is copied aside before the left eye's call and back after it.
        ID3D11Texture2D* g_keptScreen = nullptr;
        // [Stereo] sInterfaceOnceMenus: whether a listed menu is up; the change logged.
        bool InterfaceOnceMenuUp()
        {
            const auto& list = GetSettings().interfaceOnceMenus;
            if (list.empty()) return false;
            const char* up = nullptr;
            if (auto* uiSingleton = RE::UI::GetSingleton())
                for (const auto& m : menus::Stack(uiSingleton))
                    if (m && ui::NameInList(list, m->menuName.c_str())) { up = m->menuName.c_str(); break; }
            static bool s_was = false;
            if ((up != nullptr) != s_was) {
                s_was = up != nullptr;
                if (up) REX::INFO("stereo: '{}' is up: the interface's 3D pieces drawn in the right eye's image-space pass only ([Stereo] sInterfaceOnceMenus)", up);
                else REX::INFO("stereo: the interface's 3D pieces drawn in both eyes' image-space passes again");
            }
            return up != nullptr;
        }
        // [Stereo] sInterfaceDrawLast: these renderers drawn after the others of their depth in each interface call. At each call the game
        // sorts its menu renderers by depth with a sort that swaps two of equal depth every time (0x140a3cbe0, 0x140a3f550), so the order of
        // FlatScreenModel and HUDScreenModel, both drawn in the second call, flipped at each call: with three calls a frame it flipped each
        // frame, with four it held one way or the other for the whole menu. The weapons bench's highlight of the picked part shows only with
        // FlatScreenModel drawn last: the user's flicker of 26 November, item 4. For the call its depth is raised by one, which only the
        // sorts read, while no renderer drawn in the call has a greater depth; put back after it, under the renderers' lock.
        class DrawLast
        {
        public:
            explicit DrawLast(bool a_secondCall)
            {
                const auto& names = GetSettings().interfaceDrawLast;
                if (names.empty()) return;
                static REL::Relocation<RE::BSReadWriteLock*> lock{ REL::ID(4803745) };
                static REL::Relocation<RE::BSTArray<RE::Interface3D::Renderer*>*> renderers{ REL::ID(4803746) };
                const RE::BSAutoWriteLock l{ *lock };
                std::vector<RE::Interface3D::Renderer*> drawn;
                for (auto* r : *renderers)
                    if (r && r->enabled && r->postAA == a_secondCall) drawn.push_back(r);
                std::string said;
                int raise = 0;
                for (const auto& name : names) {
                    const auto it = std::ranges::find_if(drawn, [&](const RE::Interface3D::Renderer* a_r) { return a_r->name.c_str() && _stricmp(a_r->name.c_str(), name.c_str()) == 0; });
                    if (it == drawn.end()) continue;
                    auto* const r = *it;
                    const auto depth = r->depth.underlying();
                    std::string ties;
                    bool above = false;
                    for (const auto* other : drawn) {
                        if (other == r || std::ranges::any_of(m_raised, [&](const auto& a_was) { return a_was.first == other; })) continue;
                        const auto otherDepth = other->depth.underlying();
                        if (otherDepth > depth) above = true;
                        if (otherDepth == depth) ties += std::format("{}'{}'", ties.empty() ? "" : ", ", other->name.c_str() ? other->name.c_str() : "?");
                    }
                    if (ties.empty() || above) continue;
                    m_raised.emplace_back(r, depth);
                    r->depth = static_cast<RE::UI_DEPTH_PRIORITY>(depth + 1 + raise++);
                    said += std::format(" '{}' after {};", name, ties);
                }
                static std::string s_said;
                static int s_lines = 0;
                if (said != s_said && s_lines < 20) {
                    ++s_lines;
                    if (!said.empty()) REX::INFO("stereo: in the interface's {} call,{} drawn after those of its depth ([Stereo] sInterfaceDrawLast)", a_secondCall ? "second" : "first", said);
                }
                if (!said.empty() || a_secondCall) s_said = said;
            }
            ~DrawLast()
            {
                if (m_raised.empty()) return;
                static REL::Relocation<RE::BSReadWriteLock*> lock{ REL::ID(4803745) };
                const RE::BSAutoWriteLock l{ *lock };
                for (auto& [r, depth] : m_raised) r->depth = static_cast<RE::UI_DEPTH_PRIORITY>(depth);
            }
            DrawLast(const DrawLast&) = delete;
            DrawLast& operator=(const DrawLast&) = delete;

        private:
            std::vector<std::pair<RE::Interface3D::Renderer*, std::int32_t>> m_raised;
        };

        ID3D11Texture2D* ScreenToKeep()
        {
            const auto& s = GetSettings();
            if (s.keepScreenMenus.empty() || !g_stereoFrame || g_eyeIndex != 0 || !g_device || !g_context) return nullptr;
            const char* up = nullptr;
            if (auto* uiSingleton = RE::UI::GetSingleton())
                for (const auto& m : menus::Stack(uiSingleton))
                    if (m && ui::NameInList(s.keepScreenMenus, m->menuName.c_str())) { up = m->menuName.c_str(); break; }
            static bool s_kept = false;
            auto* const target = up ? GameTarget(RE::BSGraphics::GetRendererData(), s.pipboyTarget) : nullptr;
            if ((target != nullptr) != s_kept) {
                s_kept = target != nullptr;
                if (s_kept) REX::INFO("stereo: '{}' is up: render target {} kept through the left eye's interface call ([Stereo] sKeepScreenMenus)", up, s.pipboyTarget);
                else REX::INFO("stereo: render target {} left to the interface calls again", s.pipboyTarget);
            }
            if (!target) return nullptr;
            D3D11_TEXTURE2D_DESC want{};
            target->GetDesc(&want);
            if (g_keptScreen) {
                D3D11_TEXTURE2D_DESC have{};
                g_keptScreen->GetDesc(&have);
                if (have.Width != want.Width || have.Height != want.Height || have.Format != want.Format || have.MipLevels != want.MipLevels ||
                    have.ArraySize != want.ArraySize || have.SampleDesc.Count != want.SampleDesc.Count) {
                    g_keptScreen->Release();
                    g_keptScreen = nullptr;
                }
            }
            if (!g_keptScreen) {
                D3D11_TEXTURE2D_DESC d = want;
                d.Usage = D3D11_USAGE_DEFAULT;
                d.BindFlags = 0;
                d.CPUAccessFlags = 0;
                d.MiscFlags = 0;
                if (FAILED(g_device->CreateTexture2D(&d, nullptr, &g_keptScreen))) {
                    static bool s_warned = false;
                    if (!s_warned) REX::WARN("stereo: no copy of render target {} ({}x{}, format {}) made: the screen not kept", s.pipboyTarget, want.Width, want.Height, static_cast<int>(want.Format));
                    s_warned = true;
                    g_keptScreen = nullptr;
                    return nullptr;
                }
                REX::INFO("stereo: a copy of render target {} made, {}x{}, format {}", s.pipboyTarget, want.Width, want.Height, static_cast<int>(want.Format));
            }
            return target;
        }
        // [Terminal] bTintScreen: with the game's screen effect off ([Pipboy] bScreenEffects=0) the screen target is grey, so a terminal used
        // on its monitor showed white text that bloomed (the user's F10 134956). After the right eye's interface call, the game's last write
        // to it this frame, it's drawn over in the Pip-Boy colour, each pixel's brightness in that colour: the next left eye's world and
        // this right eye's (by the left call's keep, sKeepScreenMenus) both show that.
        ID3D11Texture2D* g_tintSource = nullptr;
        void TintScreen()
        {
            const auto& s = GetSettings();
            static bool s_was = false;
            const bool on = s.terminalTintScreen && !s.pipboyScreenEffects && terminal::OnMonitor() && g_device && g_context;
            auto* const target = on ? GameTarget(RE::BSGraphics::GetRendererData(), s.pipboyTarget) : nullptr;
            if ((target != nullptr) != s_was) {
                s_was = target != nullptr;
                REX::INFO("stereo: {}", s_was ? std::format("the terminal's screen, render target {}, tinted ([Terminal] bTintScreen, brightness {:.2f})", s.pipboyTarget, s.terminalScreenBrightness)
                                               : std::string("the terminal's screen left as the game draws it"));
            }
            if (!target) return;
            D3D11_TEXTURE2D_DESC want{};
            target->GetDesc(&want);
            if (g_tintSource) {
                D3D11_TEXTURE2D_DESC have{};
                g_tintSource->GetDesc(&have);
                if (have.Width != want.Width || have.Height != want.Height || have.Format != want.Format) { g_tintSource->Release(); g_tintSource = nullptr; }
            }
            if (!g_tintSource) {
                D3D11_TEXTURE2D_DESC d{};
                d.Width = want.Width; d.Height = want.Height; d.MipLevels = 1; d.ArraySize = 1; d.Format = want.Format;
                d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                if (want.SampleDesc.Count != 1 || want.ArraySize != 1 || FAILED(g_device->CreateTexture2D(&d, nullptr, &g_tintSource))) {
                    static bool s_warned = false;
                    if (!s_warned) REX::WARN("stereo: no copy of render target {} ({}x{}, format {}) for its tint", s.pipboyTarget, want.Width, want.Height, static_cast<int>(want.Format));
                    s_warned = true;
                    g_tintSource = nullptr;
                    return;
                }
            }
            if (want.MipLevels == 1) g_context->CopyResource(g_tintSource, target);
            else g_context->CopySubresourceRegion(g_tintSource, 0, 0, 0, 0, target, 0, nullptr);
            const float* colour = panel::PipboyScreenColour();
            const float tint[4]{ colour[0] * s.terminalScreenBrightness, colour[1] * s.terminalScreenBrightness, colour[2] * s.terminalScreenBrightness, 1.0f };
            if (!blit::DrawQuad(g_context, g_tintSource, target, nullptr, false, false, nullptr, 1.0f, false, tint)) {
                static bool s_failed = false;
                if (!s_failed) REX::WARN("stereo: the tint of render target {} (format {}) wasn't drawn", s.pipboyTarget, static_cast<int>(want.Format));
                s_failed = true;
            }
        }
        // [UI] sItemWorldDepthMenus: inside the interface's first call with the world's depth target kept; a bind of targets bigger than
        // that gets the UI's own view in its place, as the call had before, so nothing it draws there is cut to the world's size.
        bool g_itemDepthCall = false;
        ID3D11DepthStencilView* BindDepth(UINT a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv)
        {
            if (!g_itemDepthCall || !a_dsv || !a_count || !a_rtvs || !a_rtvs[0]) return a_dsv;
            auto* const ui = UiDepthViewFor(a_dsv);
            if (!ui) return a_dsv;
            const auto size = [](ID3D11View* a_view, UINT& a_w, UINT& a_h) {
                ID3D11Resource* res = nullptr;
                a_view->GetResource(&res);
                D3D11_TEXTURE2D_DESC d{};
                if (res) { static_cast<ID3D11Texture2D*>(res)->GetDesc(&d); res->Release(); }
                a_w = d.Width; a_h = d.Height;
            };
            UINT tw = 0, th = 0, dw = 0, dh = 0;
            size(a_rtvs[0], tw, th);
            size(a_dsv, dw, dh);
            if (tw <= dw && th <= dh) return a_dsv;
            if (static int s_said = 0; s_said < 3) { ++s_said; REX::INFO("stereo: a {}x{} bind in the interface's first call gets the UI's own depth target, not the world's {}x{} ([UI] sItemWorldDepthMenus)", tw, th, dw, dh); }
            return ui;
        }
        template <int N>
        std::uint64_t WrappedInterface3D(std::uint64_t a_1, std::uint64_t a_2, std::uint64_t a_3, std::uint64_t a_4)
        {
            if constexpr (N == 0) {
                // [Stereo] sInterfaceOnceMenus: the left eye's call is NGVR's extra one; the UI draws once, after both eyes, from the last.
                // The game reloads what it needs after the call, so its return goes unread (re/text.asm 0x1421fa299, 0x1421fa2e3).
                if (g_stereoFrame && g_eyeIndex == 0 && InterfaceOnceMenuUp()) return 0;
            } else {
                // [Stereo] bInterfaceLayersOnce: the second call (re/text.asm 0x1421fa2d0) draws the HUD's widgets and their glow into the
                // UI's layers, which the UI draws once, after both eyes. Its return goes unread too (0x1421fa2d6 jumps on to 0x1421fa2f5).
                if (g_stereoFrame && g_eyeIndex == 0 && GetSettings().interfaceLayersOnce) {
                    if (static bool s_said = false; !std::exchange(s_said, true))
                        REX::INFO("stereo: the interface's second call made in the right eye's image-space pass only ([Stereo] bInterfaceLayersOnce)");
                    return 0;
                }
            }
            if (g_uiBindTrace) REX::INFO("uibind: interface render {} starts", N);
            // [UI] sItemWorldDepthMenus: a menu's item is drawn into the world's G-buffer in the first call and lit from the main depth
            // target, so the world's stays there; a bind bigger than it gets the UI's own (BindDepth).
            bool itemDepth = false;
            if constexpr (N == 0) {
                itemDepth = HaveUiDepth() && !GetSettings().itemWorldDepthMenus.empty() && ModelMenuOpen(GetSettings().itemWorldDepthMenus);
                if (static bool s_was = false; itemDepth != s_was) {
                    s_was = itemDepth;
                    REX::INFO("stereo: the interface's first call keeps {} depth target{}", itemDepth ? "the world's" : "the UI's own", itemDepth ? ", a bigger bind the UI's own ([UI] sItemWorldDepthMenus)" : "");
                }
            }
            const bool depth = HaveUiDepth() && !itemDepth;   // [Debug] bLogImagespace wraps them without it, only to count their draws
            if (depth) UseWorldDepth(false);
            g_itemDepthCall = itemDepth;
            const auto draws = g_drawCalls;
            ID3D11Texture2D* kept = nullptr;
            if constexpr (N == 0) kept = ScreenToKeep();   // [Stereo] sKeepScreenMenus
            if (kept) g_context->CopyResource(g_keptScreen, kept);
            // [Debug] bTraceGpuPasses: DrawWorld::Imagespace (0x1421fa200) runs effects 0 to 13, the first call, effects 15 to 21 and the
            // second: the passes named by where they fall.
            const bool label = gputimer::PassTracing() && !g_passTrace;
            if (label) g_passStage = N == 0 ? "if0" : "if1";
            const char* const outerStage = threadtrace::EnterStage(N == 0 ? "interface 0" : "interface 1");   // [Debug] sPixelTrace's draws named by it
            // [Debug] iDumpInterfaceTarget: a game target at the first call's start and end in each eye, once (the left eye's, then the right's).
            static int s_iftDone = 0;   // bit 0 the left eye's, bit 1 the right's
            const int ift = GetSettings().dumpInterfaceTarget;
            ID3D11Texture2D* iftTex = nullptr;
            if constexpr (N == 0) {
                if (ift >= 0 && s_iftDone != 3 && g_eyeIndex >= 0 && g_eyeIndex <= 1 && !(s_iftDone & (1 << g_eyeIndex)) &&
                    (g_eyeIndex == 0 || (s_iftDone & 1) != 0) && DebugSecondsSinceLoad() >= GetSettings().dumpInterfaceTargetAt)
                    iftTex = GameTarget(RE::BSGraphics::GetRendererData(), ift);
            }
            if (iftTex) DumpBmp(iftTex, DumpDir() / std::format("ift{}-eye{}-start.bmp", ift, g_eyeIndex));
            // [DLSS] bInterfaceNoJitter: DLSS's sample offset (the eye's jitter, set before its world) out of the projection for the
            // call. The item a menu shows turning (the weapons bench's gun) is drawn in it with no temporal pass after, so it shook by
            // the offset from frame to frame: the user's "flickers/shimmers" of 26 November, item 5 (wbS: four presents, four pictures of
            // the still gun; wbT, DLSS off, and wbU, this on: two, alternating). The world's frame already has its offset; it's put back
            // for the rest of the eye's pass.
            auto* const gfx = GetSettings().dlssInterfaceNoJitter ? RE::BSGraphics::State::GetSingleton() : nullptr;
            const float offsetWas[2]{ gfx ? gfx->offsetX : 0.0f, gfx ? gfx->offsetY : 0.0f };
            if (gfx) { gfx->offsetX = 0; gfx->offsetY = 0; }
            g_inInterface = true;
            std::optional<DrawLast> drawLast;
            drawLast.emplace(N == 1);   // [Stereo] sInterfaceDrawLast
            const auto result = g_interfaceFn[N](a_1, a_2, a_3, a_4);
            drawLast.reset();
            g_inInterface = false;
            if (gfx) { gfx->offsetX = offsetWas[0]; gfx->offsetY = offsetWas[1]; }
            if (iftTex) {
                DumpBmp(iftTex, DumpDir() / std::format("ift{}-eye{}-end.bmp", ift, g_eyeIndex));
                s_iftDone |= 1 << g_eyeIndex;
                REX::INFO("stereo: render target {} dumped at the first interface call's start and end in eye {} ([Debug] iDumpInterfaceTarget)", ift, g_eyeIndex);
            }
            threadtrace::EnterStage(outerStage);
            if (label) g_passStage = N == 0 ? "is.15-21" : "is.after";
            if (kept) g_context->CopyResource(kept, g_keptScreen);
            if constexpr (N == 0) if (g_stereoFrame && g_eyeIndex == 1) TintScreen();   // [Terminal] bTintScreen
            if (g_eyeIndex >= 0 && g_eyeIndex <= 2) g_isDraws[g_eyeIndex][1 + N] += g_drawCalls - draws;
            if (depth) UseWorldDepth(true);
            g_itemDepthCall = false;
            if (g_uiBindTrace) REX::INFO("uibind: interface render {} ends", N);
            return result;
        }
        template <int N>
        void WrapInterfacePointer(std::uint64_t a_id)
        {
            auto& fn = *reinterpret_cast<InterfaceFn*>(REL::ID{ a_id }.address());
            if (!fn || fn == &WrappedInterface3D<N>) return;
            g_interfaceFn[N] = fn;
            fn = &WrappedInterface3D<N>;
        }
        void WrapInterface3D()
        {
            if (!HaveUiDepth() && !GetSettings().logImagespace && GetSettings().keepScreenMenus.empty() && !GetSettings().terminalTintScreen &&
                GetSettings().interfaceOnceMenus.empty() && !GetSettings().interfaceLayersOnce && GetSettings().interfaceDrawLast.empty()) return;   // [Stereo] sKeepScreenMenus needs the first call wrapped
            WrapInterfacePointer<0>(2712900);
            WrapInterfacePointer<1>(2712901);
        }

        // [Debug] bLogImagespace: what an eye's image-space pass works from, as it starts.
        void LogImagespace(int a_eye)
        {
            if (!GetSettings().logImagespace) return;
            auto* const ism = RE::ImageSpaceManager::GetSingleton();
            if (!ism) return;
            const auto& h = ism->currentEOFData.baseData.hdrData;
            std::string on;
            for (decltype(ism->effectList.size()) i = 0; i < ism->effectList.size(); ++i)
                if (auto* e = ism->effectList[i]; e && e->isActive) on += std::format(" {}", i);
            // The top-level effects (ImageSpaceEffectEnum below 72) whose own IsActive says yes as the pass starts: the flag above can be
            // set and the effect still skip itself, or the other way round (play-test item 2, the right eye's extra draws in workshop mode).
            std::string active;
            for (decltype(ism->effectList.size()) i = 0; i < ism->effectList.size() && i < 72; ++i)
                if (auto* e = ism->effectList[i]; e && e->IsActive()) active += std::format(" {}", i);
            const std::string now = std::format("main target {}, base {:p}, override {:p}, console {:p}; HDR speed {:.3f} tonemap {:.3f} bloom {:.3f}/{:.3f} exposure {:.3f} to {:.3f} sun {:.3f} sky {:.3f} grey {:.3f}; effects on:{}; top-level IsActive:{}",
                ism->mainTarget, static_cast<const void*>(ism->baseData), static_cast<const void*>(ism->overRideBaseData), static_cast<const void*>(ism->consoleBaseData),
                h.eyeAdaptSpeed, h.tonemapE, h.bloomThreshold, h.bloomScale, h.autoExposureMin, h.autoExposureMax, h.sunlightScale, h.skyScale, h.middleGray, on, active);
            static std::string s_said[2];
            static std::uint64_t s_at[2]{};
            if (now != s_said[a_eye] || g_worldFrames >= s_at[a_eye] + 600) {
                REX::INFO("stereo: {} eye's image-space: {}", a_eye == 0 ? "left" : "right", now);
                s_said[a_eye] = now;
                s_at[a_eye] = g_worldFrames;
            }
        }

        void HookedImagespace()
        {
            if (g_stereoFrame) LogImagespace(1);
            if (g_stereoFrame && g_dumpPending && GetSettings().logNonFinite)
                if (auto* rd = RE::BSGraphics::GetRendererData()) LogNonFinite(GameTarget(rd, GetSettings().borrowColourTarget), "the right eye's image-space input");
            // [Debug] bDumpDepth: the right eye's world as its render leaves them, beside the left's leftworld-rt*.
            if (g_stereoFrame && g_dumpPending && GetSettings().dumpDepth) {
                if (auto* rd = RE::BSGraphics::GetRendererData())
                    for (const int slot : { 1, 2, 3, 4, kAoNormalsSlot })
                        if (auto* tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[slot].texture)) DumpBmp(tex, DumpDir() / std::format("rightworld-rt{}.bmp", slot));
            }
            const auto rightDraws = g_drawCalls;
            WatchWorldTarget(g_stereoFrame);
            const bool uiBusyBefore = g_uiJobBusy.load(std::memory_order_acquire);
            const auto uiStartsBefore = g_uiJobStarts.load(std::memory_order_acquire);
            (*g_imagespaceHook)();
            treeguard::RenderEnds();   // [Camera] bTreeEditsBetweenRenders: the world's drawn, this frame or not a stereo one
            if (uiBusyBefore || g_uiJobBusy.load(std::memory_order_acquire) || g_uiJobStarts.load(std::memory_order_acquire) != uiStartsBefore)
                g_rightOverlaps.fetch_add(1, std::memory_order_relaxed);
            WatchWorldTarget(false);
            if (const auto& cs = GetSettings(); cs.consoleNoWorld && cs.consoleFromScreen) {
                static const std::vector<std::string> console{ "Console" };
                if (ModelMenuOpen(console)) { CopyBackBufferTo(g_preUi, g_preUiValid); g_preUiAt = g_worldFrames; }
            }
            if (g_stereoFrame) pixeltrace::ImagespaceEnd(1);
            if (g_stereoFrame) {
                g_isDraws[1][0] += g_drawCalls - rightDraws;
                if (static std::uint64_t s_frames = 0; GetSettings().logImagespace && ++s_frames % 300 == 0) {
                    // The interface calls are counted only while they're wrapped (WrapInterface3D, with the UI's depth).
                    if (g_interfaceFn[0])
                        REX::INFO("stereo: image-space draws over 300 frames: left {} (interface {} {}), right {} (interface {} {})",
                            g_isDraws[0][0], g_isDraws[0][1], g_isDraws[0][2], g_isDraws[1][0], g_isDraws[1][1], g_isDraws[1][2]);
                    else
                        REX::INFO("stereo: image-space draws over 300 frames: left {}, right {} (the interface calls not wrapped, so not counted)", g_isDraws[0][0], g_isDraws[1][0]);
                    for (auto& e : g_isDraws) std::ranges::fill(e, 0);
                }
            }
            UiBindTrace(false);
            if (g_dumpPending && GetSettings().dumpTargets) DumpRenderTargets();
            if (g_stereoFrame) {
                CopyWorldTargetTo(g_eyeTex[1], g_eyeValid[1], 1);
                threadtrace::SetPath(false);   // the frame's last GPU work is queued: from here the GPU's tail runs beside the next update
                ApplyEye(-1);
                if (GetSettings().traceCull) culltrace::Note(0, RE::Main::WorldRootCamera());
                g_tImage1.add(Ms(g_tImageStart, std::chrono::steady_clock::now()));
                // Does the game's update run alongside the world's render? Poses written here race with it if so.
                static std::uint32_t s_frames = 0, s_overlapped = 0, s_cameraOverlapped = 0;
                ++s_frames;
                if (InputPollCount() != g_pollsAtWorldStart) ++s_overlapped;
                if (CameraUpdateCount() != g_cameraUpdatesAtWorldStart) ++s_cameraOverlapped;
                if (s_frames == 600) {
                    REX::INFO("stereo: the game read the pad during {} of the last {} world renders, and placed the camera during {}; tree edits held off {}, let through after three {}, the render waited for one {} ([Camera] bTreeEditsBetweenRenders {})",
                        s_overlapped, s_frames, s_cameraOverlapped, treeguard::g_skipped.exchange(0), treeguard::g_forced.exchange(0), treeguard::g_waited.exchange(0), GetSettings().treeEditsBetweenRenders);
                    s_frames = s_overlapped = s_cameraOverlapped = 0;
                }
                if (g_stereoFrames == 1 || g_stereoFrames % 1200 == 0) {
                    // DrawWorld::Begin (0x1421f0ac0) takes the frame's camera from the global at 0x143e62218 (Address Library
                    // 2712878) and gives its frustum to the culling processes at 0x143e622a8 / 0x143e622b0 (2712909 / 2712910).
                    if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
                        auto* beginCam = *reinterpret_cast<RE::NiCamera**>(REL::Offset{ 0x3e62218 }.address());
                        auto* cull0 = *reinterpret_cast<RE::NiCullingProcess**>(REL::Offset{ 0x3e622a8 }.address());
                        auto* cull1 = *reinterpret_cast<RE::NiCullingProcess**>(REL::Offset{ 0x3e622b0 }.address());
                        REX::INFO("stereo: Begin's camera {:p} '{}' (WorldRootCamera {:p}); culling processes {:p} {:p}",
                            static_cast<void*>(beginCam), beginCam ? beginCam->name.c_str() : "-", static_cast<void*>(RE::Main::WorldRootCamera()),
                            static_cast<void*>(cull0), static_cast<void*>(cull1));
                    }
                    auto* hs = GetHeadset();
                    const auto& l = hs->Eye(0);
                    REX::INFO("stereo: stereo frame {}: eye offsets x {:+.4f}/{:+.4f} m, left frustum l {:.3f} r {:.3f} t {:.3f} b {:.3f}",
                        g_stereoFrames, l.toHead[0][3], hs->Eye(1).toHead[0][3], l.left, l.right, l.bottom, l.top);
                }
            } else {
                CopyBackBufferTo(g_post, g_postValid);
            }
            UseWorldDepth(false);
            UiBindTrace(true);
        }


        // With the Pip-Boy open: its screen's texture, and where the game has it in the window. The game constrains the cursor to that
        // part of the window (MenuCursor's constraints) and maps it onto the movie, so drawing the texture there makes the laser line up.
        bool PipboyScreen(panel::Screen& a_out)
        {
            const auto& s = GetSettings();
            auto* uiSingleton = RE::UI::GetSingleton();
            auto* rd = RE::BSGraphics::GetRendererData();
            auto* mc = RE::MenuCursor::GetSingleton();
            if (!uiSingleton || !rd || !mc || s.pipboyTarget < 0 || s.pipboyTarget >= 101) return false;
            bool open = false;
            if (s.pipboyMode != "none")
                for (const auto& m : menus::Stack(uiSingleton)) { if (m && m->menuName == "PipboyMenu") open = true; }
            // [Terminal] bProjected: the terminal's screen, which the game draws into the same target, projected as the Pip-Boy's is; its
            // movie hears the laser itself, the whole texture its buffer (as bLaserOnMonitor's glass takes it).
            // [Book] bNoteOnUi: a note's paper and its text, kept from target 19, drawn on the panel; the laser works the panel as with no
            // screen, for the menu's buttons.
            if (float uv[4], aspect = 0; !open && book::NoteOnUi(a_out.tex, uv, aspect)) {
                a_out.over = g_noteTexOk ? g_noteTex : nullptr;
                std::copy_n(uv, 4, a_out.crop);
                a_out.aspect = aspect;
                a_out.menu = "BookMenu";
                a_out.windowCursor = false;
                a_out.drawOnly = true;
                return a_out.tex != nullptr || a_out.over != nullptr;
            }
            if (!open && terminal::Projected()) {
                a_out.tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[s.pipboyTarget].texture);
                a_out.menu = "TerminalMenu";
                a_out.windowCursor = false;
                return a_out.tex != nullptr;
            }
            if (!open) return false;
            a_out.tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[s.pipboyTarget].texture);
            a_out.u0 = mc->leftConstraintPct; a_out.u1 = 1.0f - mc->rightConstraintPct;
            a_out.v0 = mc->topConstraintPct; a_out.v1 = 1.0f - mc->bottomConstraintPct;
            // [Pipboy] sPowerArmorCrop: in power armor the game draws the screen in the middle of its texture, black round it (pmad1: u 0.18
            // to 0.82, v 0.18 to 0.82), and the whole texture on the panel showed it small in its frame (the user's F10 of 16:54:28).
            if (RE::PowerArmor::PlayerInPowerArmor()) std::copy_n(s.pipboyArmorCrop, 4, a_out.crop);
            if (static float s_logged = -1; s_logged != a_out.u0) {
                s_logged = a_out.u0;
                REX::INFO("stereo: Pip-Boy's screen in the window: u {:.3f}..{:.3f} v {:.3f}..{:.3f}; cursor range x {}..{} y {}..{}", a_out.u0, a_out.u1, a_out.v0, a_out.v1, mc->minCursorX, mc->maxCursorX, mc->minCursorY, mc->maxCursorY);
            }
            return a_out.tex != nullptr && a_out.u1 > a_out.u0 && a_out.v1 > a_out.v0;
        }

        // a_flat (the game's flat picture) drawn as the panel over both of a_eyes. a_blend: by its alpha, over the world.
        bool DrawPanel(ID3D11Texture2D* a_flat, ID3D11Texture2D* a_eyes[2], bool a_clear, bool a_blend)
        {
            if (!a_flat || !blit::Init(g_device)) return false;
            D3D11_TEXTURE2D_DESC fd{};
            a_flat->GetDesc(&fd);
            const Frame frame = GetLatestFrame();
            panel::Screen pipboy;
            const bool hasPipboy = PipboyScreen(pipboy);
            panel::Update(frame, true, fd.Height ? static_cast<float>(fd.Width) / static_cast<float>(fd.Height) : 1.0f, static_cast<int>(fd.Width), static_cast<int>(fd.Height), hasPipboy ? &pipboy : nullptr);
            // [UI] sOwnImageMenus: the small panel's menu by its own picture, as it drew alone: nothing of the menus drawn before it.
            auto* own = a_blend ? OwnImageFor(panel::PartMenu()) : nullptr;
            if (own) {
                D3D11_TEXTURE2D_DESC od{};
                own->GetDesc(&od);
                if (od.Width != fd.Width || od.Height != fd.Height) own = nullptr;
            }
            static std::string s_ownSaid;
            if (const std::string now = own ? std::string(panel::PartMenu()) : std::string(); now != s_ownSaid) {
                s_ownSaid = now;
                REX::INFO("stereo: the small panel {}", own ? std::format("shows {}'s own picture, [UI] sOwnImageMenus", now) : std::string("shows the menus' layer"));
            }
            static blit::MipCopy s_mips, s_ownMips;
            auto* const flat = own ? blit::WithMips(g_context, own, s_ownMips) : blit::WithMips(g_context, a_flat, s_mips);
            for (int i = 0; i < 2; ++i) {
                if (!a_eyes[i] || !panel::Draw(g_context, flat, a_eyes[i], i, frame, a_clear, a_blend)) return false;
            }
            return true;
        }

        // [Menu] NGVR's menu over both eyes, after everything else, with the pose its Update had.
        void DrawMenu(ID3D11Texture2D* a_left, ID3D11Texture2D* a_right, const Frame& a_frame)
        {
            // [Subtitles] bOwn: the line below the eyes, over a conversation's panel too.
            menu::DrawSubtitles(g_context, a_left, 0, a_frame);
            menu::DrawSubtitles(g_context, a_right, 1, a_frame);
            // [WeaponTest]: what's in hand, above the line of sight.
            menu::DrawWeaponTest(g_context, a_left, 0, a_frame);
            menu::DrawWeaponTest(g_context, a_right, 1, a_frame);
            // [Activate] bBothPrompts: the other hand's own prompt, on that hand.
            menu::DrawOffPrompt(g_context, a_left, 0, a_frame);
            menu::DrawOffPrompt(g_context, a_right, 1, a_frame);
            if (!menu::IsOpen()) return;
            menu::Draw(g_context, a_left, 0, a_frame);
            menu::Draw(g_context, a_right, 1, a_frame);
        }

        // The eyes for a frame with no world, made at the headset's size the first time they're needed.
        bool EnsurePanelEyes()
        {
            if (g_panelEye[0] && g_panelEye[1]) return true;
            auto* hs = GetHeadset();
            if (!hs) return false;
            std::uint32_t w = 0, h = 0;
            hs->RecommendedSize(w, h);
            D3D11_TEXTURE2D_DESC d{};
            d.Width = w; d.Height = h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            d.SampleDesc = { 1, 0 }; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            for (auto*& t : g_panelEye) {
                if (!t && FAILED(g_device->CreateTexture2D(&d, nullptr, &t))) { REX::ERROR("stereo: panel eye {}x{} failed", w, h); return false; }
            }
            REX::INFO("stereo: panel eyes {}x{}; panel {} m wide, {} m ahead", w, h, GetSettings().panelWidth, GetSettings().panelDepth);
            return true;
        }

        bool EnsureEyeTexture(ID3D11Texture2D* a_backBuffer)
        {
            D3D11_TEXTURE2D_DESC bb{};
            a_backBuffer->GetDesc(&bb);
            if (g_eye && g_eyeW == bb.Width && g_eyeH == bb.Height && g_eyeFormat == bb.Format) return true;
            if (g_eye) { g_eye->Release(); g_eye = nullptr; }
            D3D11_TEXTURE2D_DESC d = bb;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            d.MiscFlags = 0;
            d.CPUAccessFlags = 0;
            d.Usage = D3D11_USAGE_DEFAULT;
            d.SampleDesc = { 1, 0 };
            d.MipLevels = 1;
            d.ArraySize = 1;
            const auto hr = g_device->CreateTexture2D(&d, nullptr, &g_eye);
            if (FAILED(hr)) { REX::ERROR("stereo: CreateTexture2D {}x{} format {} failed {:#x}", d.Width, d.Height, static_cast<int>(d.Format), static_cast<unsigned>(hr)); return false; }
            g_eyeW = d.Width; g_eyeH = d.Height; g_eyeFormat = d.Format;
            REX::INFO("stereo: eye texture {}x{} format {} (back buffer samples {}, bind {:#x})", d.Width, d.Height, static_cast<int>(d.Format), bb.SampleDesc.Count, bb.BindFlags);
            return true;
        }

        HRESULT __stdcall HookedPresent(IDXGISwapChain* a_sc, UINT a_sync, UINT a_flags)
        {
            if (gputimer::PassTracing()) gputimer::PassMark("present hook");   // [Debug] bTraceGpuPasses: what the game drew after the eyes ends here
            submitq::OnPresent();
            ++g_frames;
            DebugFrame();
            FinishTurns();
            if (static std::uint64_t s_worldAtPresent = 0; g_worldFrames != s_worldAtPresent) { s_worldAtPresent = g_worldFrames; g_presentsWithoutWorld = 0; }
            else ++g_presentsWithoutWorld;
            g_shown[0] = g_shown[1] = nullptr;   // set again by this present's submit
            if (const auto& ds = GetSettings(); ds.dumpPresented > 0 && g_frames == static_cast<std::uint64_t>(ds.dumpPresented)) g_dumpPending = true;
            auto* hs = GetHeadset();
            const auto mark = [](const char* a_what) { if (gputimer::PassTracing()) gputimer::PassMark(a_what); };
            if (hs) prompts::Update();
            mark("after prompts");
            if (hs) subtitles::Update();
            mark("after subtitles");
            if (hs) offprompt::Update();
            mark("after offprompt");
            if (hs) pauseentry::Update();
            mark("after pauseentry");
            // Set for the next frame, so its image-space pass can dump the render targets ([Debug] bDumpTargets) before its Present.
            const bool dumpNextFrame = [] {
                static bool dumpedAtSeconds = false;
                if (dumpedAtSeconds || GetSettings().dumpAfterSeconds <= 0 || DebugSecondsSinceLoad() < GetSettings().dumpAfterSeconds) return false;
                dumpedAtSeconds = true;
                return true;
            }();
            bool eyesBlack = false;   // iBlackAfterPresents' black eyes this present: the back buffer is cleared after it (below)
            g_skipCopyOf.store(nullptr, std::memory_order_relaxed);   // [UI] bInspectNoGameCopy: NGVR's own draws of the item below aren't skipped
            if (hs) {
                ID3D11Texture2D* bb = nullptr;
                if (SUCCEEDED(a_sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb))) && bb) {
                    if (EnsureEyeTexture(bb)) {
                        const auto& s = GetSettings();
                        Frame menuFrame = GetLatestFrame();   // the pose the eyes were drawn from: nothing waits for a new one before Present
                        keyboard::Unfilter(menuFrame);        // [Input] bOwnKeyboard: its keys typed on with the trigger the game's held from
                        lockpick::WorldTick();                // [Lockpick] bWorld: its copies out of the scene once the menu's gone
                        book::WorldTick();                    // [Book] bWorld: the same for the book's
                        mark("before menu");
                        ID3D11Texture2D* skipCopyNext = nullptr;   // [UI] bInspectNoGameCopy, for the next frame's draws, set as this block ends
                        const struct SkipStore { ID3D11Texture2D*& next; ~SkipStore() { g_skipCopyOf.store(next, std::memory_order_relaxed); } } skipStore{ skipCopyNext };
                        menu::Update(g_device, g_context, menuFrame);
                        mark("after menu");
                        terminal::Update(menuFrame);   // [Terminal] bLaserOnMonitor, before the panel's decision: its menu may not want the panel
                        mark("after terminal");
                        // [Stereo] bEyesBeforeUI: the headset gets the world without the 2D UI (the window keeps it)
                        // [Stereo] iBlackAfterPresents: no world for that long (a loading screen) while a menu needs the panel, so the panel
                        // goes on black, not once more over the last world the eyes had (the user's F10 of 12:55:42: a trail of its frame).
                        const bool staleEyes = s.blackAfterPresents > 0 && g_presentsWithoutWorld >= s.blackAfterPresents && s.flatOnPanel && MenuNeedsPanel();
                        if (static bool s_wasStale = false; staleEyes != s_wasStale) {
                            s_wasStale = staleEyes;
                            if (staleEyes) REX::INFO("stereo: {} presents with no world render: the eyes black with the panel ([Stereo] iBlackAfterPresents)", g_presentsWithoutWorld);
                            else REX::INFO("stereo: the eyes have the world again");
                        }
                        eyesBlack = staleEyes;
                        const bool worldEyes = g_stereoFrame && g_eyeValid[0] && g_eyeValid[1] && !staleEyes;
                        if (worldEyes && s.flatOnPanel && MenuNeedsPanel()) {
                            // The panel goes over the world the eyes already have: the menus alone, from the UI's layer with its
                            // alpha, or the whole flat picture.
                            auto* rd = RE::BSGraphics::GetRendererData();
                            const bool whole = WholePictureMenuUp();
                            auto* layer = (s.menuOnly && !whole && rd && s.menuLayer >= 0 && s.menuLayer < 101) ? reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[s.menuLayer].texture) : nullptr;
                            ID3D11Texture2D* eyes[2]{ g_eyeTex[0], g_eyeTex[1] };
                            ConsoleOver(bb, layer);
                            // [UI] sInspectLayerMenus: the item a menu shows turning, as the weapons bench's ExamineMenu does, drawn into
                            // iInspectLayer across the whole target, which is stretched over the whole layer, as the flat screen has it (run
                            // wbt2's rt25 and present.bmp). Its alpha is 0 there, so it goes over where it isn't black. Onto the menus' layer
                            // as the panel takes it (wbw2: onto the HUD layer's copy, it never reached the panel).
                            // The container's and barter's item is in a target of its own, 45 on 1.11.240 (cmd0's rt45): "Menu:target".
                            bool fromOther = false;   // [UI] bInspectLayerOtherDrawn's: another menu's target
                            if (const int target = InspectLayerOpen(fromOther); layer && target >= 0 && target < 101 && target != s.menuLayer) {
                                if (auto* item = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[target].texture)) {
                                    // [UI] bInspectUnderMenus: under the menus, as the flat screen has it (the user's F10 of 23:18:42:
                                    // the bench's 10mm over the menu's title).
                                    static ID3D11Texture2D* s_underCopy = nullptr;
                                    // [UI] bInspectOtherOver: an item from another menu's target (a comic) over the game's copies of it.
                                    // [UI] bInspectNoGameCopy: those copies not drawn, so under, as the flat game has its text over a comic.
                                    const bool noCopy = fromOther && s.inspectNoGameCopy;
                                    if (noCopy) skipCopyNext = item;
                                    const bool under = s.inspectUnderMenus && !(fromOther && s.inspectOtherOver && !noCopy);
                                    const bool drawn = under ? blit::DrawKeyedUnder(g_context, item, layer, s_underCopy) : blit::DrawKeyed(g_context, item, layer);
                                    static int s_said = -1;
                                    if (s_said != target * 2 + (under ? 1 : 0)) {
                                        s_said = target * 2 + (under ? 1 : 0);
                                        REX::INFO("stereo: the inspected item from render target {} {} the menus' layer {} for the panel{}, [UI] sInspectLayerMenus{}", target, under ? "under" : "over",
                                            s.menuLayer, drawn ? "" : ": not drawn", noCopy ? " (the game's copy not drawn, [UI] bInspectNoGameCopy)" : fromOther && s.inspectOtherOver ? " ([UI] bInspectOtherOver)" : "");
                                    }
                                }
                            }
                            if (s.dumpFlipLayer && s.dumpEverySeconds > 0 && s.dumpAfterSeconds > 0) {   // [Debug] bDumpFlipLayer
                                static int s_still = 0, s_after = -1;
                                if (s_after < 0 && DebugSecondsSinceLoad() >= s.dumpAfterSeconds + static_cast<float>(s_still) * s.dumpEverySeconds) s_after = 0;
                                if (s_after >= 0) {
                                    const auto dir = DumpDir();
                                    if (layer) DumpBmp(layer, dir / std::format("flip{:02}-layer-{}.bmp", s_still, s_after));
                                    if (eyes[0]) DumpBmp(eyes[0], dir / std::format("flip{:02}-eye-{}.bmp", s_still, s_after));
                                    if (++s_after > 3) { s_after = -1; ++s_still; }
                                }
                            }
                            if (layer) DrawPanel(layer, eyes, false, true);
                            else {
                                g_context->CopyResource(g_eye, bb);
                                DrawPanel(g_eye, eyes, false, false);
                            }
                            DrawMenu(g_eyeTex[0], g_eyeTex[1], menuFrame);
                            g_shown[0] = g_eyeTex[0]; g_shown[1] = g_eyeTex[1];
                            if (submitq::Direct direct("submit"); !hs->Submit(g_eyeTex[0], g_eyeTex[1], false)) ++g_submitFails;
                        } else if (worldEyes) {
                            panel::Update(GetLatestFrame(), false, 1.0f, 0, 0, nullptr);
                            for (int i = 0; i < 2; ++i) terminal::Draw(g_context, g_eyeTex[i], i, menuFrame);
                            mark("before DrawMenu");
                            DrawMenu(g_eyeTex[0], g_eyeTex[1], menuFrame);
                            mark("after DrawMenu");
                            g_shown[0] = g_eyeTex[0]; g_shown[1] = g_eyeTex[1];
                            if (submitq::Direct direct("submit"); !hs->Submit(g_eyeTex[0], g_eyeTex[1], false)) ++g_submitFails;
                        } else {
                            if (!staleEyes && s.eyesBeforeUI && g_postValid && !WholePictureMenuUp()) g_context->CopyResource(g_eye, g_post);
                            else g_context->CopyResource(g_eye, bb);
                            if (s.flatOnPanel && EnsurePanelEyes() && DrawPanel(g_eye, g_panelEye, true, false)) {
                                DrawMenu(g_panelEye[0], g_panelEye[1], menuFrame);
                                g_shown[0] = g_panelEye[0]; g_shown[1] = g_panelEye[1];
                                if (submitq::Direct direct("submit"); !hs->Submit(g_panelEye[0], g_panelEye[1], false)) ++g_submitFails;
                            } else {
                                g_shown[0] = g_shown[1] = g_eye;
                                if (submitq::Direct direct("submit"); !hs->Submit(g_eye, g_eye, false)) ++g_submitFails;
                            }
                        }
                        if (g_dumpPending) {
                            g_dumpPending = false;
                            g_layersDumpNow = true;
                            const auto dir = DumpDir();
                            std::error_code ec;
                            std::filesystem::create_directories(dir, ec);
                            DumpBmp(bb, dir / "present.bmp");
                            DumpBmp(bb, dir / "present-alpha.bmp", true);
                            if (g_worldValid) DumpBmp(g_world, dir / "world.bmp");
                            if (g_postValid) DumpBmp(g_post, dir / "post.bmp");
                            if (g_preUiValid) DumpBmp(g_preUi, dir / "preui.bmp");
                            if (g_eyeValid[0]) DumpBmp(g_eyeTex[0], dir / "left.bmp");
                            if (g_eyeValid[1]) DumpBmp(g_eyeTex[1], dir / "right.bmp");
                            if (g_panelEye[0]) DumpBmp(g_panelEye[0], dir / "panel-left.bmp");
                        }
                    } else ++g_copyFails;
                    bb->Release();
                } else ++g_copyFails;
            }
            if (dumpNextFrame) g_dumpPending = true;
            CarryUiLayers();
            // [Debug] fDumpEverySeconds: a flipbook of the Pip-Boy's screen and the left eye, each with the cursor where the game has it.
            // [Debug] sLogNodes: these first-person nodes' local transforms, on each frame one has moved since it was last logged, such as
            // a gun's bolt as the game's own animations work it.
            if (const auto& ds = GetSettings(); !ds.logNodes.empty()) {
                static std::map<std::string, RE::NiTransform> s_logged;
                static std::map<std::string, std::pair<bool, float>> s_shown;   // culled, and the world scale, as last logged
                auto* p = RE::PlayerCharacter::GetSingleton();
                if (auto* fp = p ? p->firstPerson3D.get() : nullptr) {
                    std::string_view rest = ds.logNodes;
                    while (!rest.empty()) {
                        const auto comma = rest.find(',');
                        std::string name{ rest.substr(0, comma) };
                        rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
                        while (!name.empty() && name.front() == ' ') name.erase(name.begin());
                        while (!name.empty() && name.back() == ' ') name.pop_back();
                        auto* n = name.empty() ? nullptr : fp->GetObjectByName(RE::BSFixedString{ name.c_str() });
                        if (!n) continue;
                        const auto& l = n->local;
                        auto& was = s_logged[name];
                        float moved = std::fabs(l.translate.x - was.translate.x) + std::fabs(l.translate.y - was.translate.y) + std::fabs(l.translate.z - was.translate.z);
                        for (int i = 0; i < 3; ++i) moved += std::fabs(l.rotate.entry[i].x - was.rotate.entry[i].x) + std::fabs(l.rotate.entry[i].y - was.rotate.entry[i].y) + std::fabs(l.rotate.entry[i].z - was.rotate.entry[i].z);
                        // Culled, by itself or a node above it, and its world scale: whether it's drawn at all.
                        bool culled = false;
                        for (RE::NiAVObject* up = n; up && !culled; up = up->parent) culled = up->GetAppCulled();
                        auto& shownWas = s_shown[name];
                        const bool shownMoved = culled != shownWas.first || std::fabs(n->world.scale - shownWas.second) > 0.001f;
                        if (moved < 0.005f && !shownMoved) continue;
                        was = l;
                        shownWas = { culled, n->world.scale };
                        REX::INFO("node {:.3f} s '{}' local ({:.3f} {:.3f} {:.3f}) rows ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}); scale {:.3f}, world scale {:.3f}, culled {} (itself {})", DebugSecondsSinceLoad(), name,
                            l.translate.x, l.translate.y, l.translate.z, l.rotate.entry[0].x, l.rotate.entry[0].y, l.rotate.entry[0].z, l.rotate.entry[1].x, l.rotate.entry[1].y, l.rotate.entry[1].z,
                            l.rotate.entry[2].x, l.rotate.entry[2].y, l.rotate.entry[2].z, l.scale, n->world.scale, culled, n->GetAppCulled());
                    }
                }
            }
            if (const auto& ds = GetSettings(); ds.dumpEverySeconds > 0 && ds.dumpAfterSeconds > 0) {
                static int s_flip = 0;
                const float t = DebugSecondsSinceLoad();
                if (t >= ds.dumpAfterSeconds + static_cast<float>(s_flip) * ds.dumpEverySeconds) {
                    auto* mc = RE::MenuCursor::GetSingleton();
                    REX::INFO("flipbook {}: at {:.1f} s, the game's cursor ({} {})", s_flip, t, mc ? mc->cursorPosX : -1, mc ? mc->cursorPosY : -1);
                    if (auto* p = RE::PlayerCharacter::GetSingleton()) {
                        REX::INFO("flipbook {}: the player at ({:.0f} {:.0f}), heading {:.1f}; weapon state {} drawn {} gun state {}", s_flip, p->data.location.x, p->data.location.y, math::Deg(p->data.angle.z),
                            static_cast<int>(p->weaponState), p->GetWeaponMagicDrawn(), static_cast<int>(p->gunState));
                        auto* fp = p->firstPerson3D.get();
                        auto* tp = p->Get3D(false);
                        if (auto* wc = RE::Main::WorldRootCamera()) REX::INFO("flipbook {}: world camera minus the player ({:.2f} {:.2f} {:.2f})", s_flip, wc->world.translate.x - p->data.location.x, wc->world.translate.y - p->data.location.y, wc->world.translate.z - p->data.location.z);
                        {
                            // The game's clock and VATS: the global time multiplier and its target, VATS's mode and slowdowns, the camera's
                            // state and the player's action points.
                            auto*       vats = RE::VATS::GetSingleton();
                            auto*       avs = RE::ActorValue::GetSingleton();
                            auto*       pcam = RE::PlayerCamera::GetSingleton();
                            const float ap = avs && avs->actionPoints ? p->GetActorValue(*avs->actionPoints) : -1.0f;
                            REX::INFO("flipbook {}: time x{:.3f} (target {:.3f}); VATS mode {} commands {} slowdown {:.3f} player {:.3f}, player update x{:.3f}; camera state {}; action points {:.2f}",
                                s_flip, RE::BSTimer::QGlobalTimeMultiplier(), RE::BSTimer::QGlobalTimeMultiplierTarget(), vats ? static_cast<int>(vats->mode.underlying()) : -1,
                                vats ? static_cast<int>(vats->commands.size()) : -1,
                                vats ? vats->magicTimeSlowdown : -1.0f, vats ? vats->playerMagicTimeSlowdown : -1.0f, vats ? vats->GetPlayerUpdateMult() : -1.0f,
                                pcam && pcam->currentState ? static_cast<int>(pcam->currentState->id.get()) : -1, ap);
                        }
                        if (ds.dumpLights) {
                            auto* const pl = RE::PlayerCharacter::GetSingleton();
                            auto* const cam = RE::PlayerCamera::GetSingleton();
                            REX::INFO("lights: flipbook {}", s_flip);
                            if (pl) LogLights(pl->Get3D(false), "third");
                            LogLights(fp, "first");
                            if (cam) LogLights(cam->cameraRoot.get(), "camera");
                            if (pl) {
                                REX::INFO("lights: the Pip-Boy light {} ({} player lights)", pl->niPipboyLight ? "is there" : "is none", pl->playerLights.size());
                                if (pl->niPipboyLight) LogLights(pl->niPipboyLight.get(), "pipboy");
                                for (auto& entry : pl->playerLights)
                                    if (auto* light = entry.first.get()) LogLights(light, entry.second ? "player (flag)" : "player");
                            }
                        }
                        if (fp && ds.dumpFirstPersonTree && s_flip == 0) {
                            LogTree(fp, 0);
                            if (auto* tree = RE::BSUtilities::GetFlattenedBoneTree(fp)) {
                                REX::INFO("flat bones: {} ({} expanded)", tree->boneCount, tree->boneCountExpanded);
                                for (int i = 0; i < tree->boneCount; ++i) {
                                    const auto& b = tree->bone[i];
                                    REX::INFO("flat {} '{}' parent {} child {} count {} sibling {} node {} deferred {} local ({:.2f} {:.2f} {:.2f}) x({:.2f} {:.2f} {:.2f}) y({:.2f} {:.2f} {:.2f}) z({:.2f} {:.2f} {:.2f}) scale {:.2f} world ({:.2f} {:.2f} {:.2f}) nodeparent '{}'", i, b.name.c_str(), b.parent, b.child, b.childCount, b.sibling, b.node ? 1 : 0, b.deferredAttach,
                                        b.local.translate.x, b.local.translate.y, b.local.translate.z, b.local.rotate.entry[0].x, b.local.rotate.entry[0].y, b.local.rotate.entry[0].z, b.local.rotate.entry[1].x, b.local.rotate.entry[1].y, b.local.rotate.entry[1].z, b.local.rotate.entry[2].x, b.local.rotate.entry[2].y, b.local.rotate.entry[2].z, b.local.scale,
                                        b.world.translate.x, b.world.translate.y, b.world.translate.z, b.node && b.node->parent ? b.node->parent->name.c_str() : "-");
                                }
                            }
                            if (auto* wn = fp->GetObjectByName("WEAPON")) LogTree(wn, 0);
                            if (auto* tree = RE::BSUtilities::GetFlattenedBoneTree(fp)) {
                                for (int i = 0; i < tree->boneCount; ++i) {
                                    const auto& b = tree->bone[i];
                                    if (!b.node) continue;
                                    const auto& l = b.node->local; const auto& w = b.node->world;
                                    REX::INFO("noded {} '{}' local ({:.2f} {:.2f} {:.2f}) x({:.3f} {:.3f} {:.3f}) y({:.3f} {:.3f} {:.3f}) z({:.3f} {:.3f} {:.3f}) world ({:.2f} {:.2f} {:.2f}) x({:.3f} {:.3f} {:.3f}) y({:.3f} {:.3f} {:.3f}) z({:.3f} {:.3f} {:.3f})", i, b.name.c_str(),
                                        l.translate.x, l.translate.y, l.translate.z, l.rotate.entry[0].x, l.rotate.entry[0].y, l.rotate.entry[0].z, l.rotate.entry[1].x, l.rotate.entry[1].y, l.rotate.entry[1].z, l.rotate.entry[2].x, l.rotate.entry[2].y, l.rotate.entry[2].z,
                                        w.translate.x, w.translate.y, w.translate.z, w.rotate.entry[0].x, w.rotate.entry[0].y, w.rotate.entry[0].z, w.rotate.entry[1].x, w.rotate.entry[1].y, w.rotate.entry[1].z, w.rotate.entry[2].x, w.rotate.entry[2].y, w.rotate.entry[2].z);
                                }
                            }
                        }
                        auto* w = fp ? fp->GetObjectByName("WEAPON") : nullptr;
                        auto* h = fp ? fp->GetObjectByName("RArm_Hand") : nullptr;
                        auto* cam = RE::PlayerCamera::GetSingleton();
                        auto* root = cam ? cam->cameraRoot.get() : nullptr;
                        if (fp) REX::INFO("flipbook {}: first person 3D '{}' culled {} at ({:.1f} {:.1f} {:.1f}); WEAPON {} culled {} at ({:.1f} {:.1f} {:.1f}); RArm_Hand {} at ({:.1f} {:.1f} {:.1f}); camera root at ({:.1f} {:.1f} {:.1f}); third person {}", s_flip, fp->name.c_str(), fp->GetAppCulled(), fp->world.translate.x, fp->world.translate.y, fp->world.translate.z,
                            w != nullptr, w ? w->GetAppCulled() : false, w ? w->world.translate.x : 0, w ? w->world.translate.y : 0, w ? w->world.translate.z : 0,
                            h != nullptr, h ? h->world.translate.x : 0, h ? h->world.translate.y : 0, h ? h->world.translate.z : 0,
                            root ? root->world.translate.x : 0, root ? root->world.translate.y : 0, root ? root->world.translate.z : 0, tp != nullptr);
                    }
                    if (ds.dumpHudMovie) handhud::DumpMovie("HUDMenu", 3);
                    for (const auto& menu : ds.dumpMenus) handhud::DumpMovie(menu, 6);
                    if (ds.dumpButtonHints) prompts::DumpHints();
                    if (ds.dumpBody) DumpBody();
                    if (!ds.findShapes.empty()) FindShapesEverywhere(ds.findShapes);
                    if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
                        const auto* fpPos = reinterpret_cast<const float*>(REL::ID{ 2712911 }.address());
                        const auto* fpCam = *reinterpret_cast<RE::NiCamera**>(REL::ID{ 2712915 }.address());
                        const auto* wCam = RE::Main::WorldRootCamera();
                        const auto* srcCam = *reinterpret_cast<RE::NiCamera**>(REL::ID{ 2712877 }.address());
                        if (fpCam && wCam && srcCam) REX::INFO("flipbook {}: world root camera {} source of the first-person frustum {}; frustum l {:.3f} r {:.3f} t {:.3f} b {:.3f}; first-person l {:.3f} r {:.3f} t {:.3f} b {:.3f} near {:.2f} far {:.0f}", s_flip, static_cast<const void*>(wCam), static_cast<const void*>(srcCam),
                            srcCam->viewFrustum.left, srcCam->viewFrustum.right, srcCam->viewFrustum.top, srcCam->viewFrustum.bottom, fpCam->viewFrustum.left, fpCam->viewFrustum.right, fpCam->viewFrustum.top, fpCam->viewFrustum.bottom, reinterpret_cast<const float*>(&fpCam->viewFrustum)[4], reinterpret_cast<const float*>(&fpCam->viewFrustum)[5]);
                        REX::INFO("flipbook {}: first-person camera position global ({:.2f} {:.2f} {:.2f}); first-person camera at ({:.2f} {:.2f} {:.2f}); world camera at ({:.2f} {:.2f} {:.2f})", s_flip, fpPos[0], fpPos[1], fpPos[2],
                            fpCam ? fpCam->world.translate.x : 0, fpCam ? fpCam->world.translate.y : 0, fpCam ? fpCam->world.translate.z : 0,
                            wCam ? wCam->world.translate.x : 0, wCam ? wCam->world.translate.y : 0, wCam ? wCam->world.translate.z : 0);
                    }
                    const auto dir = DumpDir();
                    if (auto* rd = RE::BSGraphics::GetRendererData()) {
                        if (auto* pip = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[ds.pipboyTarget].texture)) DumpBmp(pip, dir / std::format("flip{:02}-pip.bmp", s_flip));
                    }
                    if (g_eyeValid[0]) DumpBmp(Shown(0), dir / std::format("flip{:02}-left.bmp", s_flip));
                    if (g_eyeValid[1]) DumpBmp(Shown(1), dir / std::format("flip{:02}-right.bmp", s_flip));
                    if (g_scopeValid) DumpBmp(g_scopeTex, dir / std::format("flip{:02}-scope.bmp", s_flip));
                    if (ds.dumpFlipUi) {   // [Debug] bDumpFlipUi
                        ID3D11Texture2D* bb = nullptr;
                        if (SUCCEEDED(a_sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb))) && bb) {
                            DumpBmp(bb, dir / std::format("flip{:02}-ui.bmp", s_flip));
                            bb->Release();
                        }
                    }
                    ++s_flip;
                }
            }
            // The window: one eye, letterboxed, instead of the game's own copy (the right eye squashed, with the HUD).
            if (gputimer::PassTracing()) gputimer::PassMark("before the window's picture");
            if (hs && g_stereoFrame) {
                const auto& ms = GetSettings();
                const int eye = ms.mirror == "left" ? 0 : ms.mirror == "right" ? 1 : -1;
                ID3D11Texture2D* bb = nullptr;
                if (eye >= 0 && g_eyeValid[eye] && SUCCEEDED(a_sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb))) && bb) {
                    D3D11_TEXTURE2D_DESC wd{}, ed{};
                    bb->GetDesc(&wd); Shown(eye)->GetDesc(&ed);
                    // Fit the eye's aspect into the window, centred. The headset's projection is asymmetric, so the
                    // picture's centre isn't the gaze, but it is the right shape.
                    const float ww = static_cast<float>(wd.Width), wh = static_cast<float>(wd.Height);
                    const float ea = static_cast<float>(ed.Width) / static_cast<float>(ed.Height);
                    float w = ww, h = ww / ea;
                    if (h > wh) { h = wh; w = wh * ea; }
                    const float rect[4]{ (ww - w) * 0.5f, (wh - h) * 0.5f, w, h };
                    blit::Draw(g_context, Shown(eye), bb, false, rect, true);
                    bb->Release();
                }
            }
            const auto tp0 = std::chrono::steady_clock::now();
            if (hs && !GetSettings().windowVsync) a_sync = 0;   // the headset's WaitGetPoses paces the frame, not the monitor
            if (gputimer::PassTracing()) gputimer::PassMark("present");
            HRESULT hr;
            {
                submitq::Direct direct("present");   // [Game] iSubmitThread: DXVK presents what the queue has given it
                hr = g_presentOld(a_sc, a_sync, a_flags);
            }
            const auto tp1 = std::chrono::steady_clock::now();
            if (gputimer::PassTracing()) gputimer::PassMark("after the present");
            g_tPresent.add(Ms(tp0, tp1));
            // iBlackAfterPresents: a loading screen draws over the back buffer without clearing it, so what was last in it stayed under the
            // next present's panel: the eye mirrored into it, panel and all, shown again smaller each present (the user's F10 of 17:01:00,
            // run lsc0), or with no mirror the last world the game drew, frozen (lsm1). Black after each such present, the next has its own.
            if (eyesBlack && g_device) {
                ID3D11Texture2D* bb = nullptr;
                if (SUCCEEDED(a_sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb))) && bb) {
                    ID3D11RenderTargetView* rtv = nullptr;
                    if (SUCCEEDED(g_device->CreateRenderTargetView(bb, nullptr, &rtv)) && rtv) {
                        const float black[4]{ 0, 0, 0, 1 };
                        g_context->ClearRenderTargetView(rtv, black);
                        rtv->Release();
                    }
                    bb->Release();
                }
            }
            if (GetSettings().markBackBuffer && g_device) {
                // Paint the back buffer magenta so a dump shows whether the frame has painted it yet.
                ID3D11Texture2D* bb = nullptr;
                if (SUCCEEDED(a_sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb))) && bb) {
                    ID3D11RenderTargetView* rtv = nullptr;
                    if (SUCCEEDED(g_device->CreateRenderTargetView(bb, nullptr, &rtv)) && rtv) {
                        const float magenta[4]{ 1, 0, 1, 1 };
                        g_context->ClearRenderTargetView(rtv, magenta);
                        rtv->Release();
                    }
                    bb->Release();
                }
            }
            if (hs) {
                // Blocks until the runtime is ready for the next frame; that pose is what the next camera update uses.
                const auto tw0 = std::chrono::steady_clock::now();
                Frame frame = hs->WaitFrame();
                if (!frame.late) threadtrace::SetPath(true);   // the frame's wait was this one
                // [VR] bLatePoseWait: no wait was made; the update reads the poses the world was last drawn from, steadied then.
                if (frame.late) TakeLatestPoses(frame);
                pad::Apply(frame);           // [Input] sPadRegions: the wands' pads, their clicks by region, before anything reads them
                keyboard::Update(frame);     // [Input] bKeyboard: while it's up, the controllers reach nothing in the game
                if (!frame.late) hands::SteadyHands(frame);   // [Hands] bHandDamping, once a frame, so everything that reads the hands has the same ones
                SetLatestFrame(frame);
                g_waitEnded = std::chrono::steady_clock::now();
                if (GetSettings().latePoseWait) g_tLateWait.add(g_lateWaitMs);
                g_meterWaitMs = Ms(tw0, g_waitEnded) + std::exchange(g_lateWaitMs, 0.0);
                g_tWait.add(g_meterWaitMs);
                if (Headset::FrameTiming ft; hs->LastFrameTiming(ft) && ft.index != g_lastTimedFrame) {
                    g_lastTimedFrame = ft.index;
                    g_tAppGpu.add(ft.appGpuMs); g_tCompGpu.add(ft.compositorGpuMs); g_tTotalGpu.add(ft.totalGpuMs); g_tSubmit.add(ft.submitMs);
                    ++g_timedFrames;
                    if (ft.presents > 1) ++g_shownAgain;
                    g_misPresented += ft.misPresented; g_dropped += ft.dropped;
                }
            }
            const auto now = std::chrono::steady_clock::now();
            if (g_lastPresent.time_since_epoch().count()) g_tFrame.add(Ms(g_lastPresent, now));
            if (std::exchange(g_frameDynamic, false) && g_lastPresent.time_since_epoch().count()) DynamicStep(Ms(g_lastPresent, now), hs);   // [DLSS] bDynamic
            if (GetSettings().perfMeter && g_lastPresent.time_since_epoch().count()) {   // [PerfMeter]
                const auto& s = GetSettings();
                perfmeter::FrameFacts f;
                f.frameMs = Ms(g_lastPresent, now);
                f.waitMs = g_meterWaitMs;
                f.periodMs = 1000.0f / (hs && hs->RefreshHz() > 1.0f ? hs->RefreshHz() : 72.0f);
                f.gpuMs = gputimer::LastSpanMs();
                f.world = std::exchange(g_meterWorld, false);
                f.dlss = dlss::Ready();
                f.dynamic = s.dlssDynamic && f.dlss;
                f.share = (g_frameRatio > 0 ? g_frameRatio : 1.0f) * dlss::TargetShare();   // of the output, a side
                f.mode = dlss::ModeNow();
                f.model = dlss::ModelNow();
                f.wait = g_meterWait;
                if (const auto* ui = RE::UI::GetSingleton()) f.menus = ui->menuStack.size() | (ui->menuMode << 16);   // counts only
                perfmeter::AddFrame(f);
            }
            g_meterWaitMs = 0;
            if (std::exchange(g_frameWaitJudged, false) && g_lastPresent.time_since_epoch().count()) {   // [VR] bWaitWhenLate
                if (std::exchange(g_waitPresentsAway, 0) >= 30) {   // a load (or a menu that stops the world): the place may be lighter
                    g_waitGov.NewPlace();
                    if (g_waitGov.on) REX::INFO("wait: a new place: the next try at the world's render in {:.0f} s", g_waitGov.probeSeconds);
                }
                WaitStep(Ms(g_lastPresent, now), hs);
            } else {
                ++g_waitPresentsAway;
            }
            g_lastPresent = now;
            SampleHavokStep();
            where::PollKey();
            weapontest::PollKeys();
            if (g_frames == 1 || g_frames % 600 == 0) {
                const auto p = GetLatestPose();
                if (auto* player = RE::PlayerCharacter::GetSingleton(); player && player->parentCell) {
                    const auto& pos = player->data.location;
                    std::string menus;
                    if (auto* ui = RE::UI::GetSingleton()) {
                        for (const auto& m : menus::Stack(ui)) { if (m) { menus += m->menuName.c_str(); menus += ' '; } }
                    }
                    REX::INFO("player: at ({:.0f} {:.0f} {:.0f}) heading {:.1f} deg; menus: {}", pos.x, pos.y, pos.z, math::Deg(player->data.angle.z), menus);
                }
                REX::INFO("stereo: frame {} present {:#x} on thread {}; world renders {} on thread {}; copy fails {} submit fails {}; pose {} ({:.2f} {:.2f} {:.2f})",
                    g_frames, static_cast<unsigned>(hr), ::GetCurrentThreadId(), g_worldFrames, g_worldThread.load(), g_copyFails, g_submitFails,
                    p.valid ? "valid" : "invalid", p.pos[0], p.pos[1], p.pos[2]);
                REX::INFO("timing: frame {:.2f} ms ({:.1f} fps) over {} frames; world L {:.2f} + image L {:.2f} + world R {:.2f} + image R {:.2f}; present {:.2f}, pose wait {:.2f}{}; "
                          "the wait's end to the world's render {:.2f}; game clock {:.1f} s/s; havok {}",
                    g_tFrame.avg(), g_tFrame.avg() > 0 ? 1000.0 / g_tFrame.avg() : 0.0, g_tFrame.n, g_tWorld0.avg(), g_tImage0.avg(), g_tWorld1.avg(), g_tImage1.avg(), g_tPresent.avg(), g_tWait.avg(),
                    g_tLateWait.n ? (g_tGBufferWait.n ? std::format(" (at the world's render {:.2f}, of it at the left eye's G-buffer {:.2f}, not in world L)", g_tLateWait.avg(), g_tGBufferWait.avg())
                                                      : std::format(" (at the world's render {:.2f})", g_tLateWait.avg())) : std::string(),
                    g_tToWorld.avg(), GameClockRate(), HavokStepInfo());
                if (g_tAppGpu.n)
                    REX::INFO("timing: game's GPU work {:.2f} ms a frame, as SteamVR measured it; the compositor's {:.2f} ms; present to the game's work done {:.2f} ms; "
                              "Submit {:.2f} ms; of {} frames it timed, {} shown more than once, {} shown late, {} times the one before shown again",
                        g_tAppGpu.avg(), g_tCompGpu.avg(), g_tTotalGpu.avg(), g_tSubmit.avg(), g_timedFrames, g_shownAgain, g_misPresented, g_dropped);
                for (auto* st : { &g_tFrame, &g_tWorld0, &g_tImage0, &g_tWorld1, &g_tImage1, &g_tWait, &g_tPresent, &g_tAppGpu, &g_tCompGpu, &g_tTotalGpu, &g_tSubmit, &g_tToWorld, &g_tLateWait, &g_tGBufferWait }) st->reset();
                g_timedFrames = g_shownAgain = g_misPresented = g_dropped = 0;
            }
            return hr;
        }
    }

    namespace
    {
        // [Debug] bTraceTaa: the game's state at the TAA pass's draw call. The engine binds through a shadow state flushed at
        // the draw, so this has to be read there. Virtual table of ID3D11DeviceContext: DrawIndexed 12, Draw 13.
        using DrawIndexedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);
        using DrawFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT);
        DrawIndexedFn g_drawIndexedOld = nullptr;
        DrawFn g_drawOld = nullptr;
        bool g_inTaa = false;
        int g_taaDrawsLogged = 0;

        void TraceTaaDraw(ID3D11DeviceContext* a_ctx, const char* a_when)
        {
            const bool dump = g_dumpPending;
            if (g_taaDrawsLogged >= 8 && !dump) return;
            ++g_taaDrawsLogged;
            auto describe = [&](ID3D11Resource* a_res, const std::string& a_label) {
                ID3D11Texture2D* tex = nullptr;
                if (!a_res || FAILED(a_res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&tex))) || !tex) return;
                D3D11_TEXTURE2D_DESC d{};
                tex->GetDesc(&d);
                int platform = -1;
                if (auto* rd = RE::BSGraphics::GetRendererData()) {
                    for (int i = 0; i < 101; ++i) {
                        if (reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[i].texture) == tex) { platform = i; break; }
                    }
                }
                REX::INFO("taa: eye {} {} {}: {}x{} format {} platform slot {} ({:p})", g_eyeIndex, a_when, a_label, d.Width, d.Height, static_cast<int>(d.Format), platform, static_cast<void*>(tex));
                if (dump) DumpBmp(tex, DumpDir() / std::format("taa-e{}-{}-{}.bmp", g_eyeIndex, a_when, a_label));
                tex->Release();
            };
            ID3D11ShaderResourceView* srv[8]{};
            a_ctx->PSGetShaderResources(0, 8, srv);
            ID3D11RenderTargetView* rtv[2]{};
            ID3D11DepthStencilView* dsv = nullptr;
            a_ctx->OMGetRenderTargets(2, rtv, &dsv);
            D3D11_VIEWPORT vp{}; UINT vpCount = 1;
            a_ctx->RSGetViewports(&vpCount, &vp);
            REX::INFO("taa: eye {} {}: viewport {}x{} at {},{}", g_eyeIndex, a_when, vp.Width, vp.Height, vp.TopLeftX, vp.TopLeftY);
            for (int i = 0; i < 8; ++i) {
                if (!srv[i]) continue;
                ID3D11Resource* res = nullptr;
                srv[i]->GetResource(&res);
                describe(res, std::format("srv{}", i));
                if (res) res->Release();
                srv[i]->Release();
            }
            for (int i = 0; i < 2; ++i) {
                if (!rtv[i]) continue;
                ID3D11Resource* res = nullptr;
                rtv[i]->GetResource(&res);
                describe(res, std::format("rtv{}", i));
                if (res) res->Release();
                rtv[i]->Release();
            }
            if (dsv) dsv->Release();
        }
        // [Book] bNoteText: the book menu's movie reaches render target 19 (1024 square) in the first interface call of the right eye's
        // pass, one draw, just before the menu's model is drawn with it on its page; the left eye's call binds 19 and draws nothing, so
        // its page was blank (nta7's bind trace). As a binding of 19 in that call ends with draws into it, it's kept in NGVR's own texture.
        void BookTextBind(ID3D11DeviceContext* a_ctx, UINT a_count, ID3D11RenderTargetView* const* a_rtvs)
        {
            auto* const rd = RE::BSGraphics::GetRendererData();
            if (!rd || !book::NoteTextWanted()) { g_noteBound = false; return; }
            auto* const tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[kNoteTarget].texture);
            bool now = false;
            if (g_inInterface && tex && a_count && a_rtvs && a_rtvs[0]) {
                ID3D11Resource* res = nullptr;
                a_rtvs[0]->GetResource(&res);
                now = res == tex;
                if (res) res->Release();
            }
            if (g_noteBound && g_drawCalls > g_noteBoundAt && tex && g_device) {
                D3D11_TEXTURE2D_DESC td{}, nd{};
                tex->GetDesc(&td);
                if (g_noteTex) { g_noteTex->GetDesc(&nd); if (nd.Width != td.Width || nd.Height != td.Height || nd.Format != td.Format) { g_noteTex->Release(); g_noteTex = nullptr; } }
                if (!g_noteTex) g_noteTex = CloneLike(tex, D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_DEFAULT, 0);
                if (g_noteTex) {
                    a_ctx->CopyResource(g_noteTex, tex);
                    g_noteTexOk = true;
                    if (++g_noteCopies <= 2) {
                        REX::INFO("book: the note's text kept from render target {} ({}x{} format {}) after {} draw(s) into it in the first interface call, eye {} ([Book] bNoteText)",
                            kNoteTarget, td.Width, td.Height, static_cast<int>(td.Format), g_drawCalls - g_noteBoundAt, g_eyeIndex);
                    }
                }
            }
            if (now) g_noteBoundAt = g_drawCalls;
            g_noteBound = now;
        }
        shaderswap::Originals DrawOriginals();   // after the hooks' originals below
        // [UI] bInspectNoGameCopy: this draw is the game laying the inspected item's target into the menus' layer. The game draws the item
        // into a target the eye's size (853 square at Quality), then lays it into the 1280x720 layer with the flat screen's mapping, which
        // cuts and enlarges it (zcF's pixel trace, draw 483: rt45 read into the layer). NGVR draws the target whole itself.
        bool IsGameItemCopy(ID3D11DeviceContext* a_ctx)
        {
            if (!g_menuLayerBound) return false;
            auto* const item = g_skipCopyOf.load(std::memory_order_relaxed);
            if (!item) return false;
            ID3D11ShaderResourceView* srv = nullptr;
            a_ctx->PSGetShaderResources(0, 1, &srv);
            if (!srv) return false;
            ID3D11Resource* res = nullptr;
            srv->GetResource(&res);
            const bool copy = res == item;
            if (res) res->Release();
            srv->Release();
            if (copy && g_copiesSkipped++ < 3) REX::INFO("stereo: the game's copy of the inspected item into the menus' layer skipped ([UI] bInspectNoGameCopy)");
            return copy;
        }
        // Unbinds the render target to read it back: not needed, CopyResource reads a bound target.
        void STDMETHODCALLTYPE HookedDrawIndexed(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_start, INT a_base)
        {
            ++g_drawCalls;
            if (g_passTrace) NotePass(a_ctx, false);
            if (g_inTaa) TraceTaaDraw(a_ctx, "before");
            if (g_uiBindTrace) TraceUiDraw(a_ctx, a_count);
            if (g_censusGBuffer) shaderswap::CountDraw(a_ctx);
            if (shaderswap::Snooping()) shaderswap::SnoopDraw(a_ctx);
            if (IsGameItemCopy(a_ctx)) return;
            g_drawIndexedOld(a_ctx, a_count, a_start, a_base);
            if (shaderswap::SideWanted()) shaderswap::SideAfter(a_ctx, { shaderswap::DrawKind::Indexed, a_count, 1, a_start, a_base, 0 }, DrawOriginals());
            if (shaderswap::ReplayWanted()) shaderswap::Replay(a_ctx, { shaderswap::DrawKind::Indexed, a_count, 1, a_start, a_base, 0 }, DrawOriginals());
            if (onepass::Drawing()) onepass::AfterDraw(a_ctx, { shaderswap::DrawKind::Indexed, a_count, 1, a_start, a_base, 0 }, DrawOriginals());
            if (g_inTaa) TraceTaaDraw(a_ctx, "after");
        }
        void STDMETHODCALLTYPE HookedDraw(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_start)
        {
            ++g_drawCalls;
            if (g_passTrace) NotePass(a_ctx, false);
            if (g_inTaa) TraceTaaDraw(a_ctx, "before");
            if (g_uiBindTrace) TraceUiDraw(a_ctx, a_count);
            if (g_censusGBuffer) shaderswap::CountDraw(a_ctx);
            if (shaderswap::Snooping()) shaderswap::SnoopDraw(a_ctx);
            if (IsGameItemCopy(a_ctx)) return;
            g_drawOld(a_ctx, a_count, a_start);
            if (shaderswap::SideWanted()) shaderswap::SideAfter(a_ctx, { shaderswap::DrawKind::Plain, a_count, 1, a_start, 0, 0 }, DrawOriginals());
            if (shaderswap::ReplayWanted()) shaderswap::Replay(a_ctx, { shaderswap::DrawKind::Plain, a_count, 1, a_start, 0, 0 }, DrawOriginals());
            if (onepass::Drawing()) onepass::AfterDraw(a_ctx, { shaderswap::DrawKind::Plain, a_count, 1, a_start, 0, 0 }, DrawOriginals());
            if (g_inTaa) TraceTaaDraw(a_ctx, "after");
        }
        using DrawIndexedInstancedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
        using DrawInstancedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT);
        DrawIndexedInstancedFn g_drawIndexedInstancedOld = nullptr;
        DrawInstancedFn g_drawInstancedOld = nullptr;
        void STDMETHODCALLTYPE HookedDrawIndexedInstanced(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_instances, UINT a_start, INT a_base, UINT a_startInstance)
        {
            ++g_drawCalls;
            if (g_passTrace) NotePass(a_ctx, false);
            if (g_uiBindTrace) TraceUiDraw(a_ctx, a_count);
            if (g_censusGBuffer) shaderswap::CountDraw(a_ctx);
            if (shaderswap::Snooping()) shaderswap::SnoopDraw(a_ctx);
            if (IsGameItemCopy(a_ctx)) return;
            g_drawIndexedInstancedOld(a_ctx, a_count, a_instances, a_start, a_base, a_startInstance);
            if (shaderswap::SideWanted()) shaderswap::SideAfter(a_ctx, { shaderswap::DrawKind::IndexedInstanced, a_count, a_instances, a_start, a_base, a_startInstance }, DrawOriginals());
            if (shaderswap::ReplayWanted()) shaderswap::Replay(a_ctx, { shaderswap::DrawKind::IndexedInstanced, a_count, a_instances, a_start, a_base, a_startInstance }, DrawOriginals());
            if (onepass::Drawing()) onepass::AfterDraw(a_ctx, { shaderswap::DrawKind::IndexedInstanced, a_count, a_instances, a_start, a_base, a_startInstance }, DrawOriginals());
        }
        void STDMETHODCALLTYPE HookedDrawInstanced(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_instances, UINT a_start, UINT a_startInstance)
        {
            ++g_drawCalls;
            if (g_passTrace) NotePass(a_ctx, false);
            if (g_uiBindTrace) TraceUiDraw(a_ctx, a_count);
            if (g_censusGBuffer) shaderswap::CountDraw(a_ctx);
            if (shaderswap::Snooping()) shaderswap::SnoopDraw(a_ctx);
            if (IsGameItemCopy(a_ctx)) return;
            g_drawInstancedOld(a_ctx, a_count, a_instances, a_start, a_startInstance);
            if (shaderswap::SideWanted()) shaderswap::SideAfter(a_ctx, { shaderswap::DrawKind::Instanced, a_count, a_instances, a_start, 0, a_startInstance }, DrawOriginals());
            if (shaderswap::ReplayWanted()) shaderswap::Replay(a_ctx, { shaderswap::DrawKind::Instanced, a_count, a_instances, a_start, 0, a_startInstance }, DrawOriginals());
            if (onepass::Drawing()) onepass::AfterDraw(a_ctx, { shaderswap::DrawKind::Instanced, a_count, a_instances, a_start, 0, a_startInstance }, DrawOriginals());
        }
        REL::THookVFT<void(RE::ImageSpaceEffectTemporalAA*, void*, void*)>* g_taaRenderHook = nullptr;
        void HookedTaaRender(RE::ImageSpaceEffectTemporalAA* a_self, void* a_a, void* a_b)
        {
            g_inTaa = true;
            (*g_taaRenderHook)(a_self, a_a, a_b);
            g_inTaa = false;
        }
        // [Debug] bTraceStages: main thread milliseconds per stage of the world render for each eye, with draw calls. MainAccum (2318292)
        // is the cull and the scene lists; the stages after it submit them. The split says what drawing each eye once could save.
        struct StageSpec { const char* name; std::uint32_t site; bool inside; };   // inside: a part of another stage, not added to the total
        constexpr StageSpec kStages[]{
            { "pre", 0x21f9f3b, false }, { "light", 0x21f9f59, false }, { "accum", 0x21f9f5e, false }, { "setup", 0x21f9f69, false }, { "s33f0", 0x21f9f6e, false }, { "prepass", 0x21f9f73, false },
            { "s4de0", 0x21f9ff6, false }, { "s4130", 0x21f9ffb, false }, { "lights", 0x21fa02c, false }, { "composite", 0x21fa031, false }, { "forward", 0x21fa036, false },
            { "p.5ea0a", 0x21f3bb7, true }, { "p.6cd0a", 0x21f3bd0, true }, { "p.6010a", 0x21f3bdc, true }, { "p.6cd0b", 0x21f3c21, true }, { "p.5ea0b", 0x21f3c3b, true },
            { "p.group0", 0x21f3c4c, true }, { "p.8450", 0x21f3cbd, true }, { "p.group1", 0x21f3cd0, true }, { "p.6010b", 0x21f3cdc, true },
            // Inside MainAccum: FUN_1421b9050 (the shadow scene node and the light culler), and in FUN_1421f1010 precull's pass
            // (FUN_1421ae5d0) and the light update after it (FUN_1421f0e90). All take four register arguments or fewer.
            { "a.b9050", 0x21f2417, true }, { "a.precull", 0x21f1184, true }, { "a.lights", 0x21f1189, true },
            // And the rest of MainAccum (lever 1, the right eye reusing the left eye's scene lists: where its 0.8 ms goes). With
            // threaded accumulation (FUN_1417de920 true) FUN_1417de930 opens the culling groups' jobs, FUN_1417dea10 (six arguments, not
            // hooked) posts each group, FUN_1417de950 closes; without, FUN_1417e0270 and FUN_1417e08c0 cull each group here. Then
            // FUN_1417e1c10 twice, FUN_141800150, and FUN_1421c3c00 three times: the accumulators' lists. FUN_1417de970 after.
            { "a.mtopen", 0x21f26d2, true }, { "a.mtclose", 0x21f27db, true }, { "a.cull", 0x21f280a, true }, { "a.e1c10", 0x21f2959, true },
            { "a.00150", 0x21f2974, true }, { "a.acc1", 0x21f29d1, true }, { "a.acc2", 0x21f29ee, true }, { "a.acc3", 0x21f2a19, true },
            { "a.de970", 0x21f2a31, true },
            // MainAccum's head: FUN_1422cfc00 on each of the two accumulators (0x143e622a8, 0x143e622b0), and the main group's reset
            // (FUN_1417e0270) just before its cull: what might empty the left eye's lists before the right eye could draw them.
            { "a.head1", 0x21f2386, true }, { "a.head2", 0x21f2392, true }, { "a.reset", 0x21f27f7, true },
            // The other groups MainAccum culls the same way: the main group's other (0x142f97c40, when FUN_1421ae520 says no), the
            // group at 0x142f97db0 with its FUN_1417e0a40 after, and the array at 0x143e62380 (0x170 each, count at 0x143e62390), each
            // reset, culled and finished. Left out of the right eye with [Debug] bKeepLeftLists, every one, the game hangs at its first
            // stereo world as with the main group's alone (batch-1316, 26 Nov): lever 1 stays closed.
            { "a.reset2", 0x21f281f, true }, { "a.cull2", 0x21f2832, true }, { "a.reset3", 0x21f2847, true }, { "a.cull3", 0x21f285a, true },
            { "a.fin3", 0x21f286d, true }, { "a.resetN", 0x21f28a0, true }, { "a.cullN", 0x21f28af, true }, { "a.finN", 0x21f28c5, true },
        };
        constexpr int kStageCount = static_cast<int>(std::size(kStages));
        constexpr int kForwardStage = 10;
        using StageFn = std::uint64_t(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t);   // the register arguments pass straight through
        // [Stereo] bZPrePass=0. The game's G-buffer draws only test depth and leave writing it to the z-prepass, so with no z-prepass
        // whatever's drawn later paints over them. While the G-buffer fills, every draw's state that tests without writing becomes its
        // writing twin, unless it blends: a decal would claim depth where it's see-through. Shaders that discard would too, until
        // ShaderPatch takes their forced early depth test off. The game caches what it last set, so both ends of that stretch put the
        // right state back for it.
        using SetDepthFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11DepthStencilState*, UINT);
        using SetBlendFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11BlendState*, const FLOAT*, UINT);
        SetDepthFn g_setDepthOld = nullptr;
        SetBlendFn g_setBlendOld = nullptr;
        ID3D11DepthStencilState* g_depthAsked = nullptr;   // what the game last asked for
        UINT g_depthRefAsked = 0;
        bool g_inGBuffer = false;
        bool g_blendOpaque = true;
        struct DepthTwin { ID3D11DepthStencilState* asked; ID3D11DepthStencilState* writing; };
        std::vector<DepthTwin> g_depthTwins;
        struct BlendKind { ID3D11BlendState* state; bool opaque; };
        std::vector<BlendKind> g_blendKinds;
        ID3D11DepthStencilState* WritingTwin(ID3D11DepthStencilState* a_state)
        {
            if (!a_state) return nullptr;
            for (const auto& twin : g_depthTwins) { if (twin.asked == a_state) return twin.writing; }
            D3D11_DEPTH_STENCIL_DESC desc{};
            a_state->GetDesc(&desc);
            ID3D11DepthStencilState* writing = a_state;
            if (desc.DepthEnable && desc.DepthWriteMask == D3D11_DEPTH_WRITE_MASK_ZERO) {
                desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
                if (FAILED(g_device->CreateDepthStencilState(&desc, &writing))) writing = a_state;
            }
            g_depthTwins.push_back({ a_state, writing });
            return writing;
        }
        bool BlendIsOpaque(ID3D11BlendState* a_state)
        {
            if (!a_state) return true;
            for (const auto& kind : g_blendKinds) { if (kind.state == a_state) return kind.opaque; }
            D3D11_BLEND_DESC desc{};
            a_state->GetDesc(&desc);
            bool opaque = desc.RenderTarget[0].RenderTargetWriteMask != 0;
            for (int i = 0; i < (desc.IndependentBlendEnable ? 8 : 1); ++i) { if (desc.RenderTarget[i].BlendEnable) opaque = false; }
            g_blendKinds.push_back({ a_state, opaque });
            return opaque;
        }
        ID3D11DepthStencilState* DepthToSet(ID3D11DepthStencilState* a_asked) { return g_inGBuffer && g_blendOpaque ? WritingTwin(a_asked) : a_asked; }
        void STDMETHODCALLTYPE HookedSetDepth(ID3D11DeviceContext* a_ctx, ID3D11DepthStencilState* a_state, UINT a_ref)
        {
            g_depthAsked = a_state;
            g_depthRefAsked = a_ref;
            g_setDepthOld(a_ctx, DepthToSet(a_state), a_ref);
        }
        void STDMETHODCALLTYPE HookedSetBlend(ID3D11DeviceContext* a_ctx, ID3D11BlendState* a_state, const FLOAT* a_factor, UINT a_mask)
        {
            g_setBlendOld(a_ctx, a_state, a_factor, a_mask);
            const bool opaque = BlendIsOpaque(a_state);
            if (opaque == g_blendOpaque) return;
            g_blendOpaque = opaque;
            if (g_inGBuffer) g_setDepthOld(a_ctx, DepthToSet(g_depthAsked), g_depthRefAsked);
        }
        void SetInGBuffer(bool a_in)
        {
            if (!g_setDepthOld) return;
            g_inGBuffer = a_in;
            g_setDepthOld(g_context, DepthToSet(g_depthAsked), g_depthRefAsked);
        }
        constexpr std::uint32_t kPrepassSite = 0x21f9f73;   // FUN_1421f38b0: every group that fills the G-buffer
        // [Stereo] bFoveatedShading: the world stages it shades coarser, by the call site the stage hooks take.
        constexpr int FoveateKind(std::uint32_t a_site)
        {
            return a_site == kPrepassSite ? foveate::kGBuffer : a_site == 0x21fa02c ? foveate::kLights : a_site == 0x21fa031 ? foveate::kComposite : a_site == 0x21fa036 ? foveate::kForward : 0;
        }
        void FoveateEnter(int a_kind)
        {
            if (!g_stereoFrame || (g_eyeIndex != 0 && g_eyeIndex != 1)) return;
            // [Stereo] bSinglePass: the left eye's G-buffer, drawn into NGVR's targets two eyes wide, takes both eyes' rates side by side
            if (a_kind == foveate::kGBuffer && g_eyeIndex == 0 && onepass::Drawing()) foveate::EnterSideBySide(foveate::kGBuffer, MainDepthTexture());
            else foveate::Enter(g_eyeIndex, static_cast<foveate::Stage>(a_kind), MainDepthTexture());
        }
        REL::THook<StageFn>* g_gBufferHook = nullptr;
        // [VR] bWaitAtGBuffer with iWaitSite 0: the frame's wait, owed since its poses were predicted at the world's render, made as the left
        // eye's G-buffer starts: what the render thread did before it (the eye's setup, the culls) ran while the GPU finished the frame before.
        void WaitAtGBuffer()
        {
            g_waitArmed = false;
            auto* hs = GetHeadset();
            if (!hs) return;
            const auto t0 = std::chrono::steady_clock::now();
            // [Debug] bTraceStages with bTraceGpu and bTraceGpuFlush: the GPU's stretch over the wait is how long it idled for it
            gputimer::StageStamp(0, "before the pose wait");
            Frame waited;
            hs->WaitBeforeEyes(waited);
            gputimer::StageStamp(0, "pose wait");
            threadtrace::SetPath(true);
            const double ms = Ms(t0, std::chrono::steady_clock::now());
            g_lateWaitMs += ms;
            g_gBufferWaitMs += ms;
        }
        std::uint64_t HookedGBuffer(std::uint64_t a_1, std::uint64_t a_2, std::uint64_t a_3, std::uint64_t a_4)
        {
            // [Stereo] bSinglePass: the left eye's G-buffer drawn for both eyes, the right eye's put in from it and left out
            const int eye = g_eyeIndex;
            if (g_waitArmed && eye == 0) WaitAtGBuffer();
            const bool onePass = GetSettings().singlePass && g_stereoFrame && (eye == 0 || eye == 1);
            if (onePass && eye == 1 && onepass::SkipRight(g_context)) return 0;
            SetInGBuffer(true);
            if (onePass) shaderswap::GBufferStage(g_context, eye, true, "prepass");
            FoveateEnter(foveate::kGBuffer);
            const auto result = (*g_gBufferHook)(a_1, a_2, a_3, a_4);
            foveate::Leave();
            SetInGBuffer(false);
            if (onePass) shaderswap::GBufferStage(g_context, eye, false, "prepass");
            return result;
        }
        // The G-buffer's site, for bZPrePass=0 and bFoveatedShading both, unless bTraceStages has it.
        bool EnsureGBufferHook()
        {
            if (GetSettings().traceStages) return true;
            static const bool s_ok = [] {
                static REL::THook<StageFn> hook{ "G-buffer", REL::Offset{ kPrepassSite }, 0, &HookedGBuffer };
                g_gBufferHook = &hook;
                hook.Init();
                return hook.Enable();
            }();
            return s_ok;
        }
        // [Stereo] iAoFirstPerson 1. FUN_1421f38b0 draws the first person's group (accumulator 0x143e62330, from its own camera) before
        // the world's; this is its last call for it. With no z-prepass the depth then holds the first person alone (AoHands.h).
        constexpr std::uint32_t kFirstPersonGroupEndSite = 0x21f3bdc;
        REL::THook<StageFn>* g_firstGroupHook = nullptr;
        void AfterFirstPersonGroup()
        {
            if (GetSettings().aoFirstPerson == 1) aohands::KeepFirstPerson(g_context, MainDepthTexture());
        }
        std::uint64_t HookedFirstGroupEnd(std::uint64_t a_1, std::uint64_t a_2, std::uint64_t a_3, std::uint64_t a_4)
        {
            const auto result = (*g_firstGroupHook)(a_1, a_2, a_3, a_4);
            AfterFirstPersonGroup();
            return result;
        }
        REL::THook<StageFn>* g_stageHooks[kStageCount]{};
        double g_stageMs[2][kStageCount]{};
        std::uint64_t g_stageDraws[2][kStageCount]{};
        double g_stageBeginMs = 0;
        double g_stageBeforeMs[2]{}, g_stageAfterMs[2]{};   // from the eye's start to the first stage; from the last stage to the eye's end
        std::uint64_t g_stageBeforeDraws[2]{};
        std::uint32_t g_stageFrames = 0;
        // With bTraceStages, on the frame the stages are logged: the first eight lights' +0x17c (which makes FUN_1421fd330 cull a light),
        // logged wherever it has changed since the last look, to find what sets it between the eyes.
        void TraceLightFlag(const char* a_when, const char* a_where)
        {
            if (!GetSettings().traceStages || g_stageFrames < 598) return;
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) return;
            const auto* node = *reinterpret_cast<std::uint8_t* const*>(REL::Offset{ 0x3e5df60 }.address());
            if (!node) return;
            const auto size = *reinterpret_cast<const std::uint32_t*>(node + 0x168);
            const auto* list = *reinterpret_cast<std::uint8_t* const* const*>(node + 0x158);
            std::string now;
            for (std::uint32_t i = 0; list && i < size && i < 8; ++i) now += list[i] ? std::format("{}", list[i][0x17c]) : "-";
            // precull's visible list (0x143e5e678, its count at 0x143e5e688), which FUN_1421ae5d0 reads
            now += std::format(" visible list {}", *reinterpret_cast<const std::uint32_t*>(REL::Offset{ 0x3e5e688 }.address()));
            static std::string s_was;
            if (now != s_was) REX::INFO("lights: +0x17c {} {} {} (frame {}, eye {})", now, a_when, a_where, g_stageFrames, g_eyeIndex);
            s_was = now;
        }
        // With bTraceStages, once per 600 frames as each eye's lights stage (0x1421f4fd0) starts: the tiled lights' double buffer
        // (index 0x143e710a0, counts 0x143e62630, used when 0x143e62254 is set) and each shadow scene node's (0x143e5df60, five) light lists:
        // sizes of the lists at +0x158, +0x170, +0x188 and what FUN_1421be060 found visible in each (+0x148, +0x14c, +0x150). 1.11.240.
        void LogLightLists(int a_eye)
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) return;
            const auto at = [](std::uintptr_t a_off) { return REL::Offset{ a_off }.address(); };
            const auto idx = *reinterpret_cast<const std::uint32_t*>(at(0x3e710a0));
            const auto* counts = reinterpret_cast<const std::uint32_t*>(at(0x3e62630));
            std::string text = std::format("lights: eye {} tiled {} index {} counts {} {}", a_eye, *reinterpret_cast<const std::uint8_t*>(at(0x3e62254)), idx, counts[0], counts[1]);
            const auto* nodes = reinterpret_cast<std::uint8_t* const*>(at(0x3e5df60));
            for (int n = 0; n < 5; ++n) {
                const auto* node = nodes[n];
                if (!node) continue;
                const auto u32 = [&](std::size_t a_o) { return *reinterpret_cast<const std::uint32_t*>(node + a_o); };
                text += std::format("; node {}: lists {} {} {} visible {} {} {}", n, u32(0x168), u32(0x180), u32(0x198), u32(0x148), u32(0x14c), u32(0x150));
                const auto size = u32(0x168);
                const auto* list = *reinterpret_cast<std::uint8_t* const* const*>(node + 0x158);
                if (list && size) {
                    text += " states";
                    for (std::uint32_t i = 0; i < size && i < 12; ++i) if (list[i]) text += std::format(" {:x}", *reinterpret_cast<const std::uint32_t*>(list[i] + 0x18));
                }
                // Why FUN_1421fd330 gave each of the first six 0xff: the light node's flag bit 0, the light's +0x17c, its colour (with
                // +0x171), and its sphere (the node's world translate, radius +0x138) against the culler's planes: the least margin.
                const auto* cull = reinterpret_cast<const std::uint8_t*>(LightCuller(0));
                for (std::uint32_t i = 0; n == 0 && list && cull && i < size && i < 6; ++i) {
                    const auto* light = list[i];
                    const auto* ln = light ? *reinterpret_cast<const std::uint8_t* const*>(light + 0xb8) : nullptr;
                    if (!ln) continue;
                    const auto f = [&](std::size_t a_o) { return *reinterpret_cast<const float*>(ln + a_o); };
                    const auto* planes = reinterpret_cast<const float*>(cull + kCullPlanesAt);
                    float least = 1e30f;
                    for (int p = 0; p < 6; ++p) least = std::min(least, f(0xa0) * planes[p * 4] + f(0xa4) * planes[p * 4 + 1] + f(0xa8) * planes[p * 4 + 2] - planes[p * 4 + 3] + f(0x138));
                    text += std::format("; light {}: type {} flags {:x} 17c {} 171 {} colour {:.2f} {:.2f} {:.2f} at {:.0f} {:.0f} {:.0f} r {:.0f} margin {:.0f}", i,
                        *reinterpret_cast<const std::uint32_t*>(light + 0x180), *reinterpret_cast<const std::uint32_t*>(ln + 0x108), light[0x17c], light[0x171],
                        f(0x12c), f(0x130), f(0x134), f(0xa0), f(0xa4), f(0xa8), f(0x138), least);
                }
            }
            REX::INFO("{}", text);
        }
        // [Stereo] bBorrowBeforeForward. The game's forward stage draws the effects (a laser's glow among them) over the lit world. Kept
        // after it, the left eye's colour took them into the right eye's borrowed pixels by the depth behind them, so a glow with no depth
        // of its own landed off where the right eye saw it, a step part way along the laser's (play-test item 26: lbr1, and lbr0 without
        // the borrowing; lbk0: sSkipStage forward:1 took the glow out of the right eye). The left eye is kept as it reaches its forward
        // stage, and the right eye composed as it reaches its own, so each draws its effects for itself, over every pixel. Only the
        // first time each eye's world render reaches the stage; without it, the keep and the compose stay at the end of the world.
        void BeforeForward()
        {
            const int eye = g_eyeWorld;
            const auto& s = GetSettings();
            if ((eye != 0 && eye != 1) || ++g_forwardFires[eye] != 1 || !g_borrowReady || !s.borrowBeforeForward) return;
            auto* const rd = RE::BSGraphics::GetRendererData();
            if (!rd) return;
            if (eye == 0) {
                // Not the highlight mask: kept here it held a stale picture (vhb1); it is kept at the end of the world (KeepLeftHighlight).
                // [Debug] iBorrowFillTarget: that target kept in the normals' place, to be filled at the right eye's borrowed pixels too
                const int fill = s.borrowFillTarget;
                gputimer::StageStamp(0, "before the keep");
                borrow::KeepLeft(g_context, MainDepthTexture(), GameTarget(rd, s.borrowColourTarget), GameTarget(rd, s.dlssMotionTarget), EyeCamera(), nullptr,
                                 fill >= 0 ? GameTarget(rd, fill) : s.borrowAoDepth && s.borrowAoNormals ? GameTarget(rd, kAoNormalsSlot) : nullptr);
                gputimer::StageStamp(0, "borrow keep");
                if (s.borrowWaterTarget) {
                    borrow::KeepLeftWater(g_context, GameTarget(rd, kWaterTargetSlot));
                    gputimer::StageStamp(0, "water target keep");
                }
                g_keptBeforeForward = true;
            } else if (g_borrowThisEye && g_keptBeforeForward) {
                DepthBounds(false);   // the forward stage draws over every pixel
                gputimer::StageStamp(1, "before the compose");
                // [Stereo] bBorrowWaterTarget: the water draws over every pixel here too, and reads render target 24, which the right eye's
                // world never drew at the borrowed pixels: it bent nothing under it there (21b, F10 10:42:41; bft24 against wpw1).
                if (s.borrowWaterTarget) {
                    const bool filled = borrow::FillWater(g_context, GameTarget(rd, kWaterTargetSlot));
                    static int s_said = 0;
                    if (s_said == 0 || (!filled && s_said == 1)) {
                        s_said = filled ? 1 : 2;
                        if (filled) REX::INFO("borrow: the water's render target {} filled from the left eye's at the borrowed pixels before the forward stage ([Stereo] bBorrowWaterTarget)", kWaterTargetSlot);
                        else REX::WARN("borrow: the water's render target {} NOT filled at the borrowed pixels ([Stereo] bBorrowWaterTarget)", kWaterTargetSlot);
                    }
                    gputimer::StageStamp(1, "water target fill");
                }
                if (const int fill = s.borrowFillTarget; fill >= 0) {
                    // [Debug] iBorrowFillTarget: the left eye's that target at the borrowed pixels too. Binding it to draw nulls any view of it
                    // the game has bound to read, past the eight SavedDraw puts back: every pixel shader view goes back after.
                    constexpr UINT kSlots = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;
                    ID3D11ShaderResourceView* views[kSlots]{};
                    g_context->PSGetShaderResources(0, kSlots, views);
                    const bool filled = borrow::AoInputs(g_context, GameTarget(rd, fill), GameTarget(rd, s.dlssMotionTarget));
                    g_context->PSSetShaderResources(0, kSlots, views);
                    for (auto* v : views) if (v) v->Release();
                    static bool s_said = false;
                    if (!s_said) { s_said = true; REX::INFO("borrow: render target {} {} at the borrowed pixels before the forward stage ([Debug] iBorrowFillTarget)", fill, filled ? "filled from the left eye's" : "NOT filled"); }
                }
                borrow::FinishRight(g_context, MainDepthTexture(), GameTarget(rd, s.borrowColourTarget), GameTarget(rd, s.dlssMotionTarget), nullptr);
                gputimer::StageStamp(1, "borrow compose");
                g_composedBeforeForward = true;
            }
        }
        // [Debug] sSkipStage: for each stage, whether each eye leaves it out (bit 0 the left, bit 1 the right).
        int g_skipStage[kStageCount]{};
        template <int N>
        std::uint64_t HookedStage(std::uint64_t a_1, std::uint64_t a_2, std::uint64_t a_3, std::uint64_t a_4)
        {
            const int eye = g_eyeIndex;
            const auto draws = g_drawCalls;
            const auto t0 = std::chrono::steady_clock::now();
            const bool inEye = g_stereoFrame && (eye == 0 || eye == 1);
            if constexpr (N == 0) { if (inEye) { g_stageBeforeMs[eye] += Ms(g_stageEyeMark, t0); g_stageBeforeDraws[eye] += g_drawCalls - g_stageEyeDraws; gputimer::StageStamp(eye, "start"); } }
            if constexpr (kStages[N].site == kPrepassSite) { if (g_waitArmed && eye == 0) WaitAtGBuffer(); }   // [VR] bWaitAtGBuffer
            if constexpr (kStages[N].site == 0x21fa02c) { if (inEye && g_stageFrames == 599) LogLightLists(eye); }
            TraceLightFlag("before", kStages[N].name);
            // [Stereo] bSinglePass: the right eye's G-buffer, put in from the left eye's pass
            if constexpr (kStages[N].site == kPrepassSite) { if (inEye && eye == 1 && onepass::SkipRight(g_context)) return 0; }
            if (const int skip = g_skipStage[N]; skip && (skip == 3 || (g_stereoFrame && (eye == 0 || eye == 1) && (skip >> eye & 1)))) return 0;
            // [Debug] bKeepLeftLists: the group this pass draws, as the game names it: FUN_1421d6cd0's fourth argument, FUN_1421d6f50's
            // second, and 2, 3 and 4 inside FUN_1421d5ea0 and FUN_1421d6010.
            if (GetSettings().keepLeftLists && g_stereoFrame && eye == 0) {
                constexpr std::string_view name = kStages[N].name;
                if constexpr (name.starts_with("p.6cd0")) KeepGroup(a_1, static_cast<std::int32_t>(a_4));
                if constexpr (name.starts_with("p.group")) KeepGroup(a_1, static_cast<std::int32_t>(a_2));
                if constexpr (name.starts_with("p.5ea0") || name.starts_with("p.6010")) { KeepGroup(a_1, 2); KeepGroup(a_1, 3); KeepGroup(a_1, 4); }
            }
            if constexpr (N == kForwardStage) BeforeForward();
            const char* outerStage = threadtrace::EnterStage(kStages[N].name);
            const char* outerPass = g_passStage;
            g_passStage = kStages[N].name;
            constexpr bool gBuffer = kStages[N].site == kPrepassSite;   // the site's taken while tracing
            if constexpr (gBuffer) SetInGBuffer(true);
            if constexpr (gBuffer) g_censusGBuffer = GetSettings().shaderCensus && inEye && eye == 0;
            if constexpr (gBuffer) { if (inEye) shaderswap::GBufferStage(g_context, eye, true, kStages[N].name); }
            constexpr int foveateKind = FoveateKind(kStages[N].site);
            if constexpr (foveateKind != 0) FoveateEnter(foveateKind);
            const auto result = (*g_stageHooks[N])(a_1, a_2, a_3, a_4);
            if constexpr (foveateKind != 0) foveate::Leave();
            if constexpr (gBuffer) SetInGBuffer(false);
            if constexpr (gBuffer) g_censusGBuffer = false;
            if constexpr (gBuffer) { if (inEye) shaderswap::GBufferStage(g_context, eye, false, kStages[N].name); }
            if constexpr (kStages[N].site == kFirstPersonGroupEndSite) AfterFirstPersonGroup();   // the site's taken while tracing
            threadtrace::EnterStage(outerStage);
            g_passStage = outerPass;
            TraceLightFlag("after", kStages[N].name);
            if (inEye) {
                gputimer::StageStamp(eye, kStages[N].name);
                const auto t1 = std::chrono::steady_clock::now();
                g_stageMs[eye][N] += Ms(t0, t1);
                g_stageDraws[eye][N] += g_drawCalls - draws;
                if constexpr (N == kForwardStage) g_stageEyeMark = t1;
            }
            return result;
        }
        void LogStages()
        {
            if (++g_stageFrames < 600) return;
            std::string left, right;
            double total[2]{};
            std::uint64_t draws[2]{};
            for (int i = 0; i < kStageCount; ++i) {
                left += std::format(" {} {:.2f}/{}", kStages[i].name, g_stageMs[0][i] / g_stageFrames, g_stageDraws[0][i] / g_stageFrames);
                right += std::format(" {} {:.2f}/{}", kStages[i].name, g_stageMs[1][i] / g_stageFrames, g_stageDraws[1][i] / g_stageFrames);
                if (!kStages[i].inside) {
                    total[0] += g_stageMs[0][i] / g_stageFrames; total[1] += g_stageMs[1][i] / g_stageFrames;
                    draws[0] += g_stageDraws[0][i] / g_stageFrames; draws[1] += g_stageDraws[1][i] / g_stageFrames;
                }
                g_stageMs[0][i] = g_stageMs[1][i] = 0;
                g_stageDraws[0][i] = g_stageDraws[1][i] = 0;
            }
            REX::INFO("stages: left {:.2f} ms, {} draws, before {:.2f} with {} draws, after {:.2f}:{}", total[0], draws[0], g_stageBeforeMs[0] / g_stageFrames, g_stageBeforeDraws[0] / g_stageFrames, g_stageAfterMs[0] / g_stageFrames, left);
            REX::INFO("stages: right {:.2f} ms, {} draws, before {:.2f} with {} draws, after {:.2f}:{}; second Begin {:.2f}", total[1], draws[1], g_stageBeforeMs[1] / g_stageFrames, g_stageBeforeDraws[1] / g_stageFrames, g_stageAfterMs[1] / g_stageFrames, right, g_stageBeginMs / g_stageFrames);
            g_stageBeforeDraws[0] = g_stageBeforeDraws[1] = 0;
            g_stageBeforeMs[0] = g_stageBeforeMs[1] = g_stageAfterMs[0] = g_stageAfterMs[1] = 0;
            g_stageBeginMs = 0;
            shaderswap::LogCensus(g_stageFrames);
            g_stageFrames = 0;
        }
        void StageFrameDone() { g_stageBeginMs += g_secondBeginMs; LogStages(); }
        // [Debug] bTraceUiBinds: from the end of the world's last image-space pass of frame iDumpFrame to the next world render, each OMSetRenderTargets:
        // the targets, their sizes and the depth target's size, with the draws made since the last. What the UI really draws on.
        using OmSetFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*);
        OmSetFn g_omSetOld = nullptr;
        std::uint64_t g_uiBindDraws = 0;
        // [Debug] bTraceGpuPasses: a mark at each change of the bound targets, and at the first of a run of compute dispatches, named by
        // the eye, the stage and the target (the game's platform slot, -1 for one that isn't the game's, such as NGVR's or the swap chain's).
        bool g_passMarkCompute = false;
        ID3D11RenderTargetView* g_passMarkRtv = nullptr;
        ID3D11DepthStencilView* g_passMarkDsv = nullptr;
        std::string PassTargetName(ID3D11Resource* a_res)
        {
            if (!a_res) return "none";
            auto* rd = RE::BSGraphics::GetRendererData();
            int slot = -1;
            for (int k = 0; rd && k < 101; ++k) if (reinterpret_cast<ID3D11Resource*>(rd->renderTargets[k].texture) == a_res) { slot = k; break; }
            D3D11_RESOURCE_DIMENSION dim{};
            a_res->GetType(&dim);
            D3D11_TEXTURE2D_DESC d{};
            if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D) static_cast<ID3D11Texture2D*>(a_res)->GetDesc(&d);
            return std::format("rt{} {}x{} f{}", slot, d.Width, d.Height, static_cast<int>(d.Format));
        }
        const char* PassEye() { return !g_stereoFrame ? "-" : g_eyeIndex == 0 ? "L" : g_eyeIndex == 1 ? "R" : "S"; }
        void PassMarkTargets(UINT a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv)
        {
            ID3D11RenderTargetView* rtv = a_count && a_rtvs ? a_rtvs[0] : nullptr;
            if (!g_passMarkCompute && rtv == g_passMarkRtv && a_dsv == g_passMarkDsv) return;
            g_passMarkCompute = false; g_passMarkRtv = rtv; g_passMarkDsv = a_dsv;
            ID3D11Resource* res = nullptr;
            if (rtv) rtv->GetResource(&res);
            std::string name = PassTargetName(res);
            if (res) res->Release();
            if (!rtv && a_dsv) {
                ID3D11Resource* d = nullptr;
                a_dsv->GetResource(&d);
                D3D11_TEXTURE2D_DESC dd{};
                if (d) { static_cast<ID3D11Texture2D*>(d)->GetDesc(&dd); d->Release(); }
                name = std::format("depth only {}x{}", dd.Width, dd.Height);
            }
            gputimer::PassMark(std::format("{} {} {}{}{}", PassEye(), g_passStage ? g_passStage : "-", name, a_count > 1 ? std::format(" +{}", a_count - 1) : std::string{}, a_dsv ? " d" : ""));
        }
        void PassMarkDispatch(ID3D11DeviceContext* a_ctx)
        {
            if (g_passMarkCompute) return;
            g_passMarkCompute = true;
            ID3D11UnorderedAccessView* uav = nullptr;
            a_ctx->CSGetUnorderedAccessViews(0, 1, &uav);
            ID3D11Resource* res = nullptr;
            if (uav) { uav->GetResource(&res); uav->Release(); }
            const std::string name = PassTargetName(res);
            if (res) res->Release();
            gputimer::PassMark(std::format("{} {} compute into {}", PassEye(), g_passStage ? g_passStage : "-", name));
        }
        void STDMETHODCALLTYPE HookedOmSet(ID3D11DeviceContext* a_ctx, UINT a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv)
        {
            if (gputimer::PassTracing() && a_ctx == g_context) PassMarkTargets(a_count, a_rtvs, a_dsv);
            shaderswap::NoteTargets(a_count, a_rtvs, a_dsv);
            // [Stereo] bSinglePass: the left eye's G-buffer targets swapped for NGVR's twice as wide; the rest below sees the game's
            ID3D11RenderTargetView* onePassRtvs[8]{};
            ID3D11DepthStencilView* onePassDsv = nullptr;
            const bool onePass = onepass::Substitute(a_ctx, a_count, a_rtvs, a_dsv, onePassRtvs, &onePassDsv);
            if (g_uiBindTrace) {
                auto* rd = RE::BSGraphics::GetRendererData();
                std::string line;
                g_uiBindSlot = -2;
                for (UINT i = 0; i < a_count; ++i) {
                    if (!a_rtvs || !a_rtvs[i]) { line += " -"; continue; }
                    ID3D11Resource* res = nullptr;
                    a_rtvs[i]->GetResource(&res);
                    int slot = -1;
                    for (int k = 0; rd && k < 101; ++k) if (reinterpret_cast<ID3D11Resource*>(rd->renderTargets[k].texture) == res) { slot = k; break; }
                    D3D11_TEXTURE2D_DESC d{};
                    if (auto* tex = static_cast<ID3D11Texture2D*>(res)) tex->GetDesc(&d);
                    line += std::format(" slot {} {}x{}", slot, d.Width, d.Height);
                    if (i == 0) g_uiBindSlot = slot;
                    if (res) res->Release();
                }
                std::string depth = " no depth";
                if (a_dsv) {
                    ID3D11Resource* res = nullptr;
                    a_dsv->GetResource(&res);
                    D3D11_TEXTURE2D_DESC d{};
                    if (auto* tex = static_cast<ID3D11Texture2D*>(res)) tex->GetDesc(&d);
                    depth = std::format(" depth {}x{}", d.Width, d.Height);
                    if (res) res->Release();
                }
                REX::INFO("uibind: {} draws, then{};{}", g_drawCalls - g_uiBindDraws, line, depth);
                g_uiBindDraws = g_drawCalls;
                // A menu's turn starts with the menus' layer (18) bound with a depth target: the layer as the menus before it left it.
                static int s_dumps = 0;
                if (g_uiBindSlot == 18 && a_dsv && rd && s_dumps < 12 && GetSettings().dumpTargets)
                    if (auto* tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[18].texture)) {
                        REX::INFO("uibind: the menus' layer as this turn starts: uibind-{:02}.bmp", s_dumps);
                        DumpBmp(tex, DumpDir() / std::format("uibind-{:02}.bmp", s_dumps));
                        DumpBmp(tex, DumpDir() / std::format("uibind-{:02}a.bmp", s_dumps), true);
                        ++s_dumps;
                    }
            }
            if (const auto& s = GetSettings(); s.menuTurns && s.freshLayers) MenuTurnBind(a_ctx, a_count, a_rtvs, a_dsv);
            if (GetSettings().inspectLayerWhenDrawn) NoteTargetBind(a_count, a_rtvs);
            BookTextBind(a_ctx, a_count, a_rtvs);   // [Book] bNoteText
            if (g_skipCopyOf.load(std::memory_order_relaxed)) {   // [UI] bInspectNoGameCopy
                const auto& s = GetSettings();
                auto* rd = RE::BSGraphics::GetRendererData();
                g_menuLayerBound = rd && s.menuLayer >= 0 && s.menuLayer < 101 && a_count && a_rtvs && a_rtvs[0] &&
                    a_rtvs[0] == reinterpret_cast<ID3D11RenderTargetView*>(rd->renderTargets[s.menuLayer].rtView);
            } else g_menuLayerBound = false;
            if (g_worldWatch && a_count && a_rtvs) NoteWorldTargetBind(a_rtvs[0]);
            g_omSetOld(a_ctx, a_count, onePass ? onePassRtvs : a_rtvs, BindDepth(a_count, onePass ? onePassRtvs : a_rtvs, onePass ? onePassDsv : a_dsv));
        }
        shaderswap::Originals DrawOriginals()
        {
            return { reinterpret_cast<void*>(g_drawIndexedOld), reinterpret_cast<void*>(g_drawIndexedInstancedOld), reinterpret_cast<void*>(g_omSetOld),
                reinterpret_cast<void*>(g_setDepthOld), reinterpret_cast<void*>(g_drawOld), reinterpret_cast<void*>(g_drawInstancedOld) };
        }
        // [Debug] bTraceUiBinds: each draw into the UI's layers (17, 18), or a target that isn't the game's (-1: the back buffer, or
        // Scaleform's own), with the viewport, the scissor and whether the rasterizer clips to it.
        void TraceUiDraw(ID3D11DeviceContext* a_ctx, UINT a_count)
        {
            if (g_uiBindSlot != 17 && g_uiBindSlot != 18 && g_uiBindSlot != -1) return;
            static int s_lines = 0;
            if (++s_lines > 4000) return;
            UINT n = 1;
            D3D11_VIEWPORT vp{};
            a_ctx->RSGetViewports(&n, &vp);
            UINT m = 1;
            D3D11_RECT sc{};
            a_ctx->RSGetScissorRects(&m, &sc);
            ID3D11RasterizerState* rs = nullptr;
            a_ctx->RSGetState(&rs);
            D3D11_RASTERIZER_DESC rd{};
            if (rs) { rs->GetDesc(&rd); rs->Release(); }
            ID3D11PixelShader* ps = nullptr;
            a_ctx->PSGetShader(&ps, nullptr, nullptr);
            ID3D11BlendState* bs = nullptr;
            FLOAT factor[4]{};
            UINT mask = 0;
            a_ctx->OMGetBlendState(&bs, factor, &mask);
            D3D11_BLEND_DESC bd{};
            if (bs) { bs->GetDesc(&bd); bs->Release(); }
            const auto& b = bd.RenderTarget[0];
            const std::string blend = !bs ? std::string{ "default" } : !b.BlendEnable ? std::format("off, mask {:x}", b.RenderTargetWriteMask)
                : std::format("colour {}*src {} {}*dst, alpha {}*src {} {}*dst, mask {:x}", static_cast<int>(b.SrcBlend), static_cast<int>(b.BlendOp), static_cast<int>(b.DestBlend),
                    static_cast<int>(b.SrcBlendAlpha), static_cast<int>(b.BlendOpAlpha), static_cast<int>(b.DestBlendAlpha), b.RenderTargetWriteMask);
            // What it reads: each of the pixel shader's first four textures, as a game target or its size.
            std::string reads;
            {
                ID3D11ShaderResourceView* srv[4]{};
                a_ctx->PSGetShaderResources(0, 4, srv);
                auto* grd = RE::BSGraphics::GetRendererData();
                for (int i = 0; i < 4; ++i) {
                    if (!srv[i]) continue;
                    ID3D11Resource* res = nullptr;
                    srv[i]->GetResource(&res);
                    int slot = -1;
                    for (int k = 0; grd && k < 101; ++k) if (reinterpret_cast<ID3D11Resource*>(grd->renderTargets[k].texture) == res) { slot = k; break; }
                    D3D11_TEXTURE2D_DESC d{};
                    D3D11_RESOURCE_DIMENSION dim{};
                    if (res) res->GetType(&dim);
                    if (res && dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D) static_cast<ID3D11Texture2D*>(res)->GetDesc(&d);
                    reads += slot >= 0 ? std::format(" t{}=target {}", i, slot) : std::format(" t{}={}x{}", i, d.Width, d.Height);
                    if (res) res->Release();
                    srv[i]->Release();
                }
            }
            REX::INFO("uibind: draw {} into slot {}: {} vertices, viewport ({:.0f} {:.0f}) {:.0f}x{:.0f}, scissor {} ({} {}) to ({} {}), ps {:x}, blend {}; reads{}", g_drawCalls - g_uiBindDraws,
                g_uiBindSlot, a_count, vp.TopLeftX, vp.TopLeftY, vp.Width, vp.Height, rs ? (rd.ScissorEnable ? "on" : "off") : "default off", sc.left, sc.top, sc.right, sc.bottom,
                reinterpret_cast<std::uintptr_t>(ps) & 0xffffff, blend, reads.empty() ? " nothing" : reads);
            if (ps) ps->Release();
        }
        void UiBindTrace(bool a_on)
        {
            if (!GetSettings().traceUiBinds) return;
            static bool s_done = false;
            if (a_on == g_uiBindTrace) return;
            // At iDumpFrame, or with fDumpAfterSeconds, the frame its stills are taken at.
            const bool atFrame = GetSettings().dumpFrame > 0 && g_worldFrames >= static_cast<std::uint64_t>(GetSettings().dumpFrame);
            if (a_on && (s_done || !(atFrame || g_dumpPending))) return;
            g_uiBindTrace = a_on;
            g_uiBindDraws = g_drawCalls;
            REX::INFO("uibind: {}", a_on ? "from here to the end of the next frame's last image-space pass" : "end");
            if (!a_on) s_done = true;
        }
        void StageEyeEnd(int a_eye) { g_stageAfterMs[a_eye] += Ms(g_stageEyeMark, std::chrono::steady_clock::now()); }

        // [Debug] fMaskRightEye: after the game clears the main depth in the right eye's world render, a copy puts the near plane over the
        // mask, so the world's depth-tested draws skip it. No pipeline state is touched: it's a CopyResource from a texture made once.
        // DXVK's extension context, as d3d11_interfaces.h in DXVK (zlib licence) lays it out, up to the depth bounds test. Proton's stock
        // DXVK has it; plain D3D11 doesn't, and QueryInterface fails there.
        struct IDxvkExtContext : public IUnknown
        {
            virtual void STDMETHODCALLTYPE MultiDrawIndirect(UINT, ID3D11Buffer*, UINT, UINT) = 0;
            virtual void STDMETHODCALLTYPE MultiDrawIndexedIndirect(UINT, ID3D11Buffer*, UINT, UINT) = 0;
            virtual void STDMETHODCALLTYPE MultiDrawIndirectCount(UINT, ID3D11Buffer*, UINT, ID3D11Buffer*, UINT, UINT) = 0;
            virtual void STDMETHODCALLTYPE MultiDrawIndexedIndirectCount(UINT, ID3D11Buffer*, UINT, ID3D11Buffer*, UINT, UINT) = 0;
            virtual void STDMETHODCALLTYPE SetDepthBoundsTest(BOOL, FLOAT, FLOAT) = 0;
            virtual void STDMETHODCALLTYPE SetBarrierControl(UINT) = 0;
        };
        constexpr GUID kIIDDxvkExtContext{ 0xfd0bca13, 0x5cb6, 0x4c3a, { 0x98, 0x7e, 0x47, 0x50, 0xde, 0x2c, 0xa7, 0x91 } };
        IDxvkExtContext* g_dxvkExt = nullptr;
        void DepthBounds(bool a_on)
        {
            if (!g_dxvkExt || a_on == g_boundsOn) return;
            submitq::Run([ext = g_dxvkExt, a_on] { ext->SetDepthBoundsTest(a_on ? TRUE : FALSE, a_on ? 1e-6f : 0.0f, 1.0f); });   // [Game] iSubmitThread: in the context's order
            g_boundsOn = a_on;
        }

        using ClearDsvFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11DepthStencilView*, UINT, FLOAT, UINT8);
        ClearDsvFn g_clearDsvOld = nullptr;
        ID3D11Texture2D* g_maskDepth = nullptr;
        D3D11_TEXTURE2D_DESC g_maskDesc{};
        ID3D11Texture2D* MainDepthTexture()
        {
            auto* rd = RE::BSGraphics::GetRendererData();
            auto* manager = RE::BSGraphics::RenderTargetManager::GetSingleton();
            if (!rd || !manager) return nullptr;
            const auto slot = manager->GetDepthStencilTargetPlatformID(static_cast<std::size_t>(RE::BSGraphics::DepthStencilTargetID::kMain));
            return slot < std::size(rd->depthStencilTargets) ? reinterpret_cast<ID3D11Texture2D*>(rd->depthStencilTargets[slot].texture) : nullptr;
        }
        bool MakeMaskDepth(ID3D11Texture2D* a_like)
        {
            D3D11_TEXTURE2D_DESC d{};
            a_like->GetDesc(&d);
            if (g_maskDepth && d.Width == g_maskDesc.Width && d.Height == g_maskDesc.Height && d.Format == g_maskDesc.Format) return true;
            if (g_maskDepth) { g_maskDepth->Release(); g_maskDepth = nullptr; }
            if (d.Format != DXGI_FORMAT_R24G8_TYPELESS) { REX::WARN("mask: the main depth is format {}, only R24G8 is handled", static_cast<int>(d.Format)); return false; }
            auto* staging = CloneLike(a_like, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_WRITE);
            if (!staging) return false;
            D3D11_MAPPED_SUBRESOURCE m{};
            if (FAILED(g_context->Map(staging, 0, D3D11_MAP_WRITE, 0, &m))) { staging->Release(); return false; }
            const UINT masked = static_cast<UINT>(std::clamp(GetSettings().maskRightEye, 0.0f, 1.0f) * static_cast<float>(d.Width));
            for (UINT y = 0; y < d.Height; ++y) {
                auto* row = reinterpret_cast<std::uint32_t*>(static_cast<std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch);
                for (UINT x = 0; x < d.Width; ++x) row[x] = x < masked ? 0u : 0x00ffffffu;   // depth 0 at the near plane, else 1 as the clear leaves it; stencil 0
            }
            g_context->Unmap(staging, 0);
            g_maskDepth = CloneLike(a_like, 0, D3D11_USAGE_DEFAULT, 0);
            if (g_maskDepth) g_context->CopyResource(g_maskDepth, staging);
            staging->Release();
            g_maskDesc = d;
            REX::INFO("mask: {}x{}, the first {} columns at the near plane", d.Width, d.Height, masked);
            return g_maskDepth != nullptr;
        }
        void STDMETHODCALLTYPE HookedClearDsv(ID3D11DeviceContext* a_ctx, ID3D11DepthStencilView* a_dsv, UINT a_flags, FLOAT a_depth, UINT8 a_stencil)
        {
            g_clearDsvOld(a_ctx, a_dsv, a_flags, a_depth, a_stencil);
            if ((!g_maskThisEye && !g_borrowThisEye) || !a_dsv || a_ctx != g_context) return;
            ID3D11Resource* res = nullptr;
            a_dsv->GetResource(&res);
            auto* const main = MainDepthTexture();
            const bool isMain = res && res == main;
            if (res) res->Release();
            if (!isMain) return;
            static int s_logged = 0;
            if (s_logged < 4) { ++s_logged; REX::INFO("mask: right eye cleared the main depth (clear {} this eye), flags {} depth {} stencil {}", g_maskClears + 1, a_flags, a_depth, a_stencil); }
            if (!(a_flags & D3D11_CLEAR_DEPTH)) return;   // 1.11.240 clears the stencil alone a second time, which leaves the mask
            if (g_maskClears++ != 0) return;
            if (g_borrowThisEye) {
                gputimer::StageStamp(1, "before the mask");   // each stage's time is named by the mark that ends it
                borrow::Camera camera = EyeCamera();
                std::array<borrow::Ball, 14 + kMostHeldBalls> parts;
                if (GetSettings().borrowEdgeParts && g_eyeCameraKept[1]) {
                    camera.partCount = DrawnParts(parts, camera.view);
                    camera.parts = parts.data();
                }
                foveate::Pause();   // the mask's passes write depth and data a pixel at a time
                if (borrow::MaskRight(g_context, a_dsv, camera)) DepthBounds(true);   // from here to the end of the right eye's world
                foveate::Resume();
                gputimer::StageStamp(1, "borrow mask");
                return;
            }
            if (MakeMaskDepth(main)) {
                g_context->CopyResource(main, g_maskDepth);
                if (g_boundsThisEye) DepthBounds(true);   // from here to the right eye's copy, every draw with a depth target skips depth 0
            }
        }
        bool HookClearDsv()
        {
            if (g_clearDsvOld) return true;
            auto** vtable = *reinterpret_cast<void***>(g_context);
            std::uint32_t oldProtect = 0;
            if (!REX::W32::VirtualProtect(&vtable[53], sizeof(void*), 0x04 /*PAGE_READWRITE*/, &oldProtect)) { REX::ERROR("mask: can't hook ClearDepthStencilView"); return false; }
            g_clearDsvOld = reinterpret_cast<ClearDsvFn>(vtable[53]);
            vtable[53] = reinterpret_cast<void*>(&HookedClearDsv);
            REX::W32::VirtualProtect(&vtable[53], sizeof(void*), oldProtect, &oldProtect);
            return true;
        }
        bool FindDepthBounds()
        {
            if (!g_dxvkExt) {
                const HRESULT hr = g_context->QueryInterface(kIIDDxvkExtContext, reinterpret_cast<void**>(&g_dxvkExt));
                if (FAILED(hr)) g_dxvkExt = nullptr;
            }
            return g_dxvkExt != nullptr;
        }
        // [Stereo] bBorrowAoDepth. The game's AO (ImageSpaceEffectScalableAmbientObscuranceCS) is compute passes from the main depth, which
        // the depth bounds test can't mask: in the right eye they read the near plane at every borrowed pixel, and the pixels it drew
        // itself beside them came out darkened, with a line along the first person's zone's straight top and bottom (batch-298: abr1's right
        // eye, one-row steps of 0.075 and 0.12 in the AO's share; none past 0.01 without borrowing). Its Render, vtable slot 1 (0x14220d540
        // in 1.11.240), gets the borrowed depth in place of the near plane while it runs.
        using SaoRenderFn = void (*)(void*, void*, void*);
        SaoRenderFn g_saoRenderOld = nullptr;
        // [Stereo] bAoOwnHistory. The AO steadies itself with its last result: two half-size targets, slots 48 and 49, which it takes in
        // turn by a count at +0x110 that each Render steps and wraps at 2 (0x14220d58b): one way round it writes 48 and reads 49, the other
        // the reverse. Two Renders a frame give each eye the same way round every frame, so each eye's history was the other eye's
        // result, reprojected by its own motion vectors: a ghost of the hand in the left eye where the right eye saw it (F10 103949,
        // agh1's dumps: 49 held the left eye's view, 48 the right's, after both). With it, each eye keeps its own copy of both targets and
        // its own count, put back before its Render and taken after, so each eye sees what the flat game would.
        constexpr int kAoHistorySlots[2]{ 48, 49 };
        constexpr std::ptrdiff_t kAoTurnOffset = 0x110;
        struct AoHistory
        {
            ID3D11Texture2D* copy[2]{};
            std::int32_t     turn = 0;
            bool             valid = false;
        };
        AoHistory g_aoHistory[3];   // the left eye, the right, and [Scope] bRender's render (eye 2), which had been sharing the left's
        bool AoHistoryReady(AoHistory& a_h, ID3D11Texture2D* const (&a_game)[2])
        {
            for (int i = 0; i < 2; ++i) {
                D3D11_TEXTURE2D_DESC g{}, c{};
                a_game[i]->GetDesc(&g);
                if (a_h.copy[i]) a_h.copy[i]->GetDesc(&c);
                if (!a_h.copy[i] || c.Width != g.Width || c.Height != g.Height || c.Format != g.Format || c.MipLevels != g.MipLevels || c.ArraySize != g.ArraySize) {
                    if (a_h.copy[i]) { a_h.copy[i]->Release(); a_h.copy[i] = nullptr; }
                    a_h.valid = false;
                    g.BindFlags = D3D11_BIND_SHADER_RESOURCE; g.MiscFlags = 0; g.CPUAccessFlags = 0; g.Usage = D3D11_USAGE_DEFAULT;
                    if (FAILED(g_device->CreateTexture2D(&g, nullptr, &a_h.copy[i]))) { a_h.copy[i] = nullptr; return false; }
                }
            }
            return true;
        }
        void HookedSaoRender(void* a_self, void* a_2, void* a_3)
        {
            // [Debug] bAoLeftEyeOnly: the right eye's AO not run at all, so the left eye's runs once a frame, its count and both targets
            // taking turns as in the flat game: the reference the per-eye history is measured against. The right eye's picture is wrong.
            if (GetSettings().aoLeftEyeOnly && g_stereoFrame && g_eyeIndex == 1) return;
            if (wetao::DrawBlank(g_context)) return;   // [Stereo] bAoForRain
            const bool fill = GetSettings().borrowAoDepth && g_stereoFrame && g_eyeIndex == 1;
            // [Stereo] iAoFirstPerson 1: the first person reads as the far plane while the AO runs, on top of the borrowed fill, and the
            // depth goes back before the borrowed fill comes out. Its draw wants the depth bounds test off too.
            const bool hideFirst = GetSettings().aoFirstPerson == 1;
            const bool bounds = g_boundsOn;
            if (fill || hideFirst) DepthBounds(false);
            // [Stereo] bAoDepthView: the AO reads a depth of NGVR's own, made in one pass, and the game's depth isn't written; else the borrowed
            // depth and the far plane go into the game's depth and come out after.
            const bool view = g_aoDepthViewReady && (fill || hideFirst);
            bool filled = false, hidFirst = false;
            if (view) {
                ID3D11ShaderResourceView* const borrowed = fill ? borrow::BorrowedView() : nullptr;
                g_aoDepthSwap = aohands::AoDepth(g_context, MainDepthTexture(), hideFirst, borrowed, hidFirst);
                g_aoDepthTex = g_aoDepthSwap ? MainDepthTexture() : nullptr;
                g_aoDepthSwaps = 0;
                filled = g_aoDepthSwap && borrowed;
            } else {
                filled = fill && borrow::AoDepth(g_context, MainDepthTexture(), true);
                hidFirst = hideFirst && aohands::Hide(g_context, MainDepthTexture());
            }
            {
                // A line when it changes, the first 6: a world render with no first person kept (the scope's) would flip it every frame.
                static int s_said = -1, s_lines = 0;
                if (hideFirst && s_said != static_cast<int>(hidFirst) && s_lines < 6) {
                    s_said = hidFirst;
                    ++s_lines;
                    REX::INFO("ao hands: the AO {} the first person ([Stereo] iAoFirstPerson 1){}", hidFirst ? "doesn't see" : "sees", s_lines == 6 ? "; no more of these lines" : "");
                }
            }
            // [Stereo] bBorrowAoNormals: the rest of what the AO reads at a borrowed pixel (its compute pass binds the normals, slot 20, and the
            // motion vectors, slot 29, beside the depth and its last result: lk31's trace).
            if (filled && GetSettings().borrowAoNormals) {
                auto* const rd = RE::BSGraphics::GetRendererData();
                const bool inputs = rd && borrow::AoInputs(g_context, GameTarget(rd, kAoNormalsSlot), GameTarget(rd, GetSettings().dlssMotionTarget));
                static int s_said = -1;
                if (s_said != static_cast<int>(inputs)) {
                    s_said = inputs;
                    REX::INFO("borrow: the right eye's AO {} the left eye's normals and motion at borrowed pixels ([Stereo] bBorrowAoNormals)", inputs ? "gets" : "doesn't get");
                }
            }
            // [Debug] bDumpDepth: the depth as the AO reads it, borrowed pixels filled (eye1-aodepth.raw, eyeN-depth.raw's "NGZ1" layout).
            if (filled && g_dumpPending && GetSettings().dumpDepth) {
                std::vector<float> depth;
                D3D11_TEXTURE2D_DESC d{};
                if (ReadDepth(view ? aohands::AoDepthTexture() : MainDepthTexture(), depth, d)) {
                    const auto dir = DumpDir();
                    std::error_code ec;
                    std::filesystem::create_directories(dir, ec);
                    std::ofstream f(dir / "eye1-aodepth.raw", std::ios::binary);
                    const std::uint32_t head[4]{ 0x315a474e, d.Width, d.Height, static_cast<std::uint32_t>(d.Format) };
                    f.write(reinterpret_cast<const char*>(head), sizeof head);
                    f.write(reinterpret_cast<const char*>(depth.data()), static_cast<std::streamsize>(depth.size() * sizeof(float)));
                    REX::INFO("borrow: the AO's depth dumped ({}x{})", d.Width, d.Height);
                }
            }
            const bool own = GetSettings().aoOwnHistory && g_stereoFrame && a_self;
            const int historyOf = g_eyeIndex == 2 ? 2 : (g_eyeIndex & 1);
            AoHistory& history = g_aoHistory[historyOf];
            if (own && historyOf == 2) {
                static bool s_scopeSaid = false;
                if (!s_scopeSaid) { s_scopeSaid = true; REX::INFO("stereo: the scope's render runs the AO; it keeps its own history, not the left eye's (bAoOwnHistory)"); }
            }
            ID3D11Texture2D* game[2]{};
            bool kept = false;
            if (own) {
                auto* const rd = RE::BSGraphics::GetRendererData();
                for (int i = 0; i < 2; ++i) game[i] = GameTarget(rd, kAoHistorySlots[i]);
                kept = game[0] && game[1] && AoHistoryReady(history, game);
                auto* const turn = reinterpret_cast<std::int32_t*>(static_cast<std::byte*>(a_self) + kAoTurnOffset);
                if (kept && history.valid) {
                    for (int i = 0; i < 2; ++i) g_context->CopyResource(game[i], history.copy[i]);
                    *turn = history.turn;
                }
                static bool s_said = false;
                if (!s_said) {
                    s_said = true;
                    REX::INFO("stereo: each eye's AO keeps its own history, slots {} and {} ([Stereo] bAoOwnHistory){}", kAoHistorySlots[0], kAoHistorySlots[1], kept ? "" : ": NOT, the targets weren't there");
                }
            }
            g_saoRenderOld(a_self, a_2, a_3);
            if (kept) {
                for (int i = 0; i < 2; ++i) g_context->CopyResource(history.copy[i], game[i]);
                history.turn = *reinterpret_cast<const std::int32_t*>(static_cast<const std::byte*>(a_self) + kAoTurnOffset);
                history.valid = true;
            }
            // [Debug] bDumpDepth: each eye's AO as its passes leave it: every half-size target (the AO's passes run at half the eye's size).
            if (g_stereoFrame && g_dumpPending && GetSettings().dumpDepth) {
                if (auto* rd = RE::BSGraphics::GetRendererData()) {
                    D3D11_TEXTURE2D_DESC md{};
                    if (auto* main = MainDepthTexture()) main->GetDesc(&md);
                    for (int slot = 0; slot < 101; ++slot) {
                        auto* tex = reinterpret_cast<ID3D11Texture2D*>(rd->renderTargets[slot].texture);
                        D3D11_TEXTURE2D_DESC d{};
                        if (tex) tex->GetDesc(&d);
                        if (tex && d.Width == md.Width / 2 && d.Height == md.Height / 2) DumpBmp(tex, DumpDir() / std::format("ao-eye{}-rt{}.bmp", g_eyeIndex, slot));
                    }
                }
            }
            if (view && g_aoDepthSwap) {
                // A line the first time, and if a Render's dispatches never read the game's depth (its own was made for nothing).
                static int s_said = -1;
                const int swaps = std::min(g_aoDepthSwaps, 2);
                if (s_said != swaps) {
                    s_said = swaps;
                    if (swaps) REX::INFO("ao depth: the AO's {} read{} NGVR's depth, not the game's ([Stereo] bAoDepthView)", g_aoDepthSwaps == 1 ? "dispatch" : "dispatches", g_aoDepthSwaps == 1 ? "s" : "");
                    else REX::WARN("ao depth: no dispatch of the AO read the game's depth, so NGVR's wasn't used ([Stereo] bAoDepthView)");
                }
            }
            g_aoDepthSwap = nullptr;
            g_aoDepthTex = nullptr;
            if (hidFirst && !view) aohands::Restore(g_context, MainDepthTexture());
            if (filled) {
                if (!view && !GetSettings().borrowAoKeepFill) borrow::AoDepth(g_context, MainDepthTexture(), false);
                static bool s_logged = false;
                if (!s_logged) { s_logged = true; REX::INFO("borrow: the right eye's AO reads the borrowed depth ([Stereo] bBorrowAoDepth{})", view ? ", through bAoDepthView" : ""); }
            }
            if (fill || hideFirst) DepthBounds(bounds);
        }
        void InstallBorrowAoDepth()
        {
            static bool s_done = false;
            if (s_done) return;
            s_done = true;
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("borrow: bBorrowAoDepth is only for 1.11.240"); return; }
            auto** slot = reinterpret_cast<void**>(REL::Relocation<std::uintptr_t>{ RE::ImageSpaceEffectScalableAmbientObscuranceCS::VTABLE[0] }.address()) + 1;
            std::uint32_t oldProtect = 0;
            if (!REX::W32::VirtualProtect(slot, sizeof(void*), 0x04 /*PAGE_READWRITE*/, &oldProtect)) { REX::ERROR("borrow: can't hook the AO's Render"); return; }
            g_saoRenderOld = reinterpret_cast<SaoRenderFn>(*slot);
            *slot = reinterpret_cast<void*>(&HookedSaoRender);
            REX::W32::VirtualProtect(slot, sizeof(void*), oldProtect, &oldProtect);
            REX::INFO("borrow: the AO's Render hooked at {:p} (it was {:p}), for bBorrowAoDepth", static_cast<void*>(slot), reinterpret_cast<void*>(g_saoRenderOld));
        }
        // [Stereo] iAoFirstPerson 1: the AO's Render hooked, and the depth kept after the first person's group.
        void InstallAoFirstPerson()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("ao hands: iAoFirstPerson is only for 1.11.240"); return; }
            if (GetSettings().zPrePass) { REX::WARN("ao hands: iAoFirstPerson needs bZPrePass=0, as the z-prepass draws the world's depth first; off"); return; }
            if (!aohands::Init(g_device)) return;
            InstallBorrowAoDepth();
            if (GetSettings().traceStages) { REX::INFO("ao hands: the first person's depth kept from the stage trace's hook"); return; }
            if (!callsite::Is(REL::Offset{ kFirstPersonGroupEndSite }.address(), REL::Offset{ 0x21d6010 }.address())) { REX::WARN("ao hands: the first person's group's last call isn't as expected; off"); return; }
            static REL::THook<StageFn> hook{ "G-buffer first person's group", REL::Offset{ kFirstPersonGroupEndSite }, 0, &HookedFirstGroupEnd };
            g_firstGroupHook = &hook;
            hook.Init();
            REX::INFO("ao hands: the hook after the first person's group {}", hook.Enable() ? "installed" : "FAILED");
        }
        // [Stereo] bBorrowRightEye.
        void InstallBorrow()
        {
            if (!borrow::Init(g_device) || !HookClearDsv()) return;
            const bool bounds = FindDepthBounds();
            g_borrowReady = true;
            InstallBorrowAoDepth();   // read per frame, so the hook is in whenever borrowing is (or bAoOwnHistory)
            REX::INFO("borrow: on{}; DXVK's extension context {}", GetSettings().borrowAlternate ? ", in odd GPU timer windows" : "",
                bounds ? "found: the full-screen passes skip borrowed pixels" : "NOT found: without the depth bounds test the lights and the other full-screen passes still run on borrowed pixels");
        }

        // [Debug] bDumpDepth with bBorrowRightEye, at the dump frame: how much of the right eye was borrowed, in the log, and borrow-mask.pgm:
        // black where the right eye drew for itself, grey where it borrowed sky, white where it borrowed anything else.
        void LogBorrowed()
        {
            std::vector<float> v;
            D3D11_TEXTURE2D_DESC d{};
            auto* const t = borrow::BorrowedDepth();
            if (!t || !ReadDepth(t, v, d)) { REX::WARN("borrow: the borrowed depth wasn't read"); return; }
            std::size_t borrowed = 0, sky = 0;
            std::string pgm = std::format("P5\n{} {}\n255\n", d.Width, d.Height);
            pgm.reserve(pgm.size() + v.size());
            for (const float x : v) {
                borrowed += x < 1.5f;
                sky += x >= 1.0f && x < 1.5f;
                pgm.push_back(static_cast<char>(x >= 1.5f ? 0 : x >= 1.0f ? 110 : 255));
            }
            const auto z = borrow::LastZone();
            REX::INFO("borrow: {}x{}, {:.1f}% borrowed, {:.1f}% of that sky; the first person's zone runs from its leftmost column {:+} to its rightmost {:+}, {} rows either side; {}",
                d.Width, d.Height, 100.0 * borrowed / v.size(), borrowed ? 100.0 * sky / borrowed : 0.0, z.left, z.right, z.rows,
                z.edgeFirst <= z.edgeLast ? std::format("the strip past the edge kept for the parts in rows {} to {}", z.edgeFirst, z.edgeLast) : std::string("no parts at the edge"));
            std::error_code ec;
            std::filesystem::create_directories(DumpDir(), ec);
            std::ofstream f(DumpDir() / "borrow-mask.pgm", std::ios::binary);
            f.write(pgm.data(), static_cast<std::streamsize>(pgm.size()));
        }

        void InstallClearDsvHook()
        {
            if (!HookClearDsv()) return;
            g_maskHooked = true;
            if (GetSettings().maskDepthBounds) {
                g_boundsAvailable = FindDepthBounds();
                REX::INFO("mask: DXVK's extension context {}", g_boundsAvailable ? "found: windows 1, 4, 7... masked, 2, 5, 8... masked with the depth bounds test, over every depth target" : "NOT found");
            } else {
                REX::INFO("mask: [Debug] fMaskRightEye {}: the right eye's world is masked in odd GPU timer windows", GetSettings().maskRightEye);
            }
        }

        // [Debug] bTracePasses: for each stage of the right eye's world, and its image-space pass, what the draws have bound. A pass could only
        // skip pixels by a stencil mask if a depth-stencil view is bound, or could be; compute dispatches can't be masked at all.
        struct PassStats
        {
            std::uint32_t draws = 0, dsv = 0, mainDsv = 0, readOnlyDsv = 0, depthTest = 0, depthWrite = 0, stencil = 0, dispatches = 0;
            std::set<std::string> stencilModes;
            std::set<std::string> targets;   // the render targets drawn to: platform slot, size and format
            std::set<int> psReads;           // the game's render targets the draws' pixel shaders have bound (platform slots; 1000 + a depth target's)
            std::map<std::string, std::pair<int, std::uint32_t>> forwardReads;   // the forward stage's draws by what each slot reads: how many, and the first's place
        };
        std::vector<std::pair<std::string, PassStats>> g_passStats;   // in the order the stages came
        void NotePass(ID3D11DeviceContext* a_ctx, bool a_dispatch)
        {
            const std::string name = g_passStage ? g_passStage : "outside a stage";
            if (g_passStats.empty() || g_passStats.back().first != name) g_passStats.emplace_back(name, PassStats{});
            auto& p = g_passStats.back().second;
            if (a_dispatch) {
                ++p.dispatches;
                // the first UAV's and SRV's texture and size, to compare a compute pass's reach with the eye's (the AO's blur tiles)
                auto* const rd = RE::BSGraphics::GetRendererData();
                auto describe = [&](ID3D11Resource* a_r) {
                    if (!a_r) return std::string{ "-" };
                    int slot = -1;
                    for (int k = 0; rd && k < 101; ++k) if (reinterpret_cast<ID3D11Resource*>(rd->renderTargets[k].texture) == a_r) { slot = k; break; }
                    D3D11_RESOURCE_DIMENSION dim{};
                    a_r->GetType(&dim);
                    D3D11_TEXTURE2D_DESC td{};
                    if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D) static_cast<ID3D11Texture2D*>(a_r)->GetDesc(&td);
                    return std::format("{} {}x{} f{}", slot, td.Width, td.Height, static_cast<int>(td.Format));
                };
                ID3D11UnorderedAccessView* uav = nullptr;
                ID3D11ShaderResourceView* srv = nullptr;
                a_ctx->CSGetUnorderedAccessViews(0, 1, &uav);
                a_ctx->CSGetShaderResources(0, 1, &srv);
                ID3D11Resource* ur = nullptr;
                ID3D11Resource* sr = nullptr;
                if (uav) uav->GetResource(&ur);
                if (srv) srv->GetResource(&sr);
                // and every other SRV bound, which the AO's normals showed were there (lk30)
                std::string more;
                ID3D11ShaderResourceView* srvs[8]{};
                a_ctx->CSGetShaderResources(1, 8, srvs);
                for (int k = 0; k < 8; ++k) {
                    if (!srvs[k]) continue;
                    ID3D11Resource* r = nullptr;
                    srvs[k]->GetResource(&r);
                    more += std::format(" srv{} {}", k + 1, describe(r));
                    if (r) r->Release();
                    srvs[k]->Release();
                }
                if (p.targets.size() < 16) p.targets.insert(std::format("cs#{} {}x{}x{} uav0 {} srv0 {}{}", p.dispatches, g_lastDispatch[0], g_lastDispatch[1], g_lastDispatch[2], describe(ur), describe(sr), more));
                if (ur) ur->Release();
                if (sr) sr->Release();
                if (uav) uav->Release();
                if (srv) srv->Release();
                return;
            }
            ++p.draws;
            // which of the game's targets the pixel shader can read: does anything after the AO read its own depth (iAoFirstPerson)?
            {
                ID3D11ShaderResourceView* views[16]{};
                a_ctx->PSGetShaderResources(0, 16, views);
                auto* const rdr = RE::BSGraphics::GetRendererData();
                const bool forward = name == "forward";
                std::string reads;
                for (int slot = 0; slot < 16; ++slot) {
                    auto* const v = views[slot];
                    if (!v) continue;
                    if (forward) {
                        ID3D11Resource* fr = nullptr;
                        v->GetResource(&fr);
                        std::string what = "-";
                        for (int k = 0; rdr && fr && k < 101 && what == "-"; ++k) if (reinterpret_cast<ID3D11Resource*>(rdr->renderTargets[k].texture) == fr) what = std::format("{}", k);
                        for (int k = 0; rdr && fr && k < 13 && what == "-"; ++k) {
                            if (reinterpret_cast<ID3D11Resource*>(rdr->depthStencilTargets[k].texture) != fr) continue;
                            what = fr == MainDepthTexture() ? std::string{ "main depth" } : std::format("depth{}", k);
                        }
                        if (what == "-" && fr) {
                            D3D11_TEXTURE2D_DESC td{};
                            D3D11_RESOURCE_DIMENSION dim{};
                            fr->GetType(&dim);
                            if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D) static_cast<ID3D11Texture2D*>(fr)->GetDesc(&td);
                            what = std::format("{}x{}", td.Width, td.Height);
                        }
                        if (fr) fr->Release();
                        reads += std::format(" {}:{}", slot, what);
                    }
                    ID3D11Resource* r = nullptr;
                    v->GetResource(&r);
                    bool found = false;
                    for (int k = 0; rdr && r && k < 101; ++k) if (reinterpret_cast<ID3D11Resource*>(rdr->renderTargets[k].texture) == r) { p.psReads.insert(k); found = true; break; }
                    // and the depth targets (platform slot 2 is the main depth on 1.11.240): which the forward stage's water reads (21b)
                    for (int k = 0; !found && rdr && r && k < 13; ++k) if (reinterpret_cast<ID3D11Resource*>(rdr->depthStencilTargets[k].texture) == r) { p.psReads.insert(1000 + k); break; }
                    if (r) r->Release();
                    v->Release();
                }
                if (forward) {
                    // and what it draws to, and its pixel shader, so the water's draw can be told from a copy's
                    ID3D11RenderTargetView* rtv0 = nullptr;
                    a_ctx->OMGetRenderTargets(1, &rtv0, nullptr);
                    std::string to = "none";
                    if (rtv0) {
                        ID3D11Resource* tr = nullptr;
                        rtv0->GetResource(&tr);
                        for (int k = 0; rdr && tr && k < 101; ++k) if (reinterpret_cast<ID3D11Resource*>(rdr->renderTargets[k].texture) == tr) { to = std::format("{}", k); break; }
                        if (tr) tr->Release();
                        rtv0->Release();
                    }
                    ID3D11PixelShader* ps = nullptr;
                    a_ctx->PSGetShader(&ps, nullptr, nullptr);
                    // and its depth and stencil tests: the stencil at borrowed pixels is 0, the left eye's isn't
                    std::string tests = "no depth state";
                    ID3D11DepthStencilState* dss = nullptr;
                    UINT ref = 0;
                    a_ctx->OMGetDepthStencilState(&dss, &ref);
                    if (dss) {
                        D3D11_DEPTH_STENCIL_DESC dd{};
                        dss->GetDesc(&dd);
                        tests = std::format("depth {} func {}", dd.DepthEnable ? "on" : "off", static_cast<int>(dd.DepthFunc));
                        if (dd.StencilEnable) tests += std::format(", stencil func {} ref {} read {:x}", static_cast<int>(dd.FrontFace.StencilFunc), ref, dd.StencilReadMask);
                        dss->Release();
                    }
                    reads = std::format(" to {}, ps {:p}, {};{}", to, static_cast<void*>(ps), tests, reads.empty() ? std::string{ " none" } : reads);
                    if (ps) ps->Release();
                }
                if (forward && (p.forwardReads.size() < 40 || p.forwardReads.contains(reads))) {
                    auto& [count, first] = p.forwardReads[reads];
                    if (count++ == 0) first = p.draws;
                }
            }
            ID3D11RenderTargetView* rtvs[8]{};
            ID3D11DepthStencilView* dsv = nullptr;
            a_ctx->OMGetRenderTargets(8, rtvs, &dsv);
            auto* const rd = RE::BSGraphics::GetRendererData();
            for (int i = 0; i < 8; ++i) {
                if (!rtvs[i]) continue;
                ID3D11Resource* r = nullptr;
                rtvs[i]->GetResource(&r);
                int slot = -1;
                for (int k = 0; rd && k < 101; ++k) if (reinterpret_cast<ID3D11Resource*>(rd->renderTargets[k].texture) == r) { slot = k; break; }
                D3D11_TEXTURE2D_DESC td{};
                if (r) { static_cast<ID3D11Texture2D*>(r)->GetDesc(&td); r->Release(); }
                if (p.targets.size() < 12) p.targets.insert(std::format("rt{} {} {}x{} f{}", i, slot, td.Width, td.Height, static_cast<int>(td.Format)));
                rtvs[i]->Release();
            }
            if (dsv) {
                ++p.dsv;
                ID3D11Resource* r = nullptr;
                dsv->GetResource(&r);
                if (r && r == MainDepthTexture()) ++p.mainDsv;
                if (r) r->Release();
                D3D11_DEPTH_STENCIL_VIEW_DESC vd{};
                dsv->GetDesc(&vd);
                if (vd.Flags) ++p.readOnlyDsv;
                dsv->Release();
            }
            ID3D11DepthStencilState* st = nullptr;
            UINT ref = 0;
            a_ctx->OMGetDepthStencilState(&st, &ref);
            if (st) {
                D3D11_DEPTH_STENCIL_DESC d{};
                st->GetDesc(&d);
                if (d.DepthEnable) ++p.depthTest;
                if (d.DepthEnable && d.DepthWriteMask) ++p.depthWrite;
                if (d.StencilEnable) {
                    ++p.stencil;
                    if (p.stencilModes.size() < 6) p.stencilModes.insert(std::format("func {} pass {} ref {} read {:x} write {:x}", static_cast<int>(d.FrontFace.StencilFunc),
                        static_cast<int>(d.FrontFace.StencilPassOp), ref, d.StencilReadMask, d.StencilWriteMask));
                }
                st->Release();
            }
        }
        void LogPasses()
        {
            REX::INFO("passes: the right eye, one frame, {} stretches", g_passStats.size());
            // The SAO effect's numbers (its UpdateParams, 0x14220cff0 in 1.11.240, fills +0xB0 to +0x10C from the frustum, the render
            // target manager's size at +0x20 and +0x24 and its dynamic resolution at +0xFB8 and +0xFBC), and that size.
            if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
                const auto* rtm = reinterpret_cast<const std::uint8_t*>(REL::Offset{ 0x2f4d750 }.address());
                REX::INFO("passes: render target manager size {}x{}, dynamic resolution {} {}", *reinterpret_cast<const std::uint32_t*>(rtm + 0x20),
                    *reinterpret_cast<const std::uint32_t*>(rtm + 0x24), *reinterpret_cast<const float*>(rtm + 0xFB8), *reinterpret_cast<const float*>(rtm + 0xFBC));
                if (auto* manager = RE::ImageSpaceManager::GetSingleton()) {
                    if (const auto* sao = reinterpret_cast<const std::uint8_t*>(manager->GetEffect(RE::ImageSpaceManager::ImageSpaceEffectEnum::EFFECT_SAO_CS))) {
                        std::string v;
                        for (std::size_t o = 0xB0; o < 0x120; o += 4) v += std::format(" {:x}:{}", o, o == 0xC0 || o == 0x110 ? static_cast<double>(*reinterpret_cast<const std::uint32_t*>(sao + o)) : static_cast<double>(*reinterpret_cast<const float*>(sao + o)));
                        REX::INFO("passes: the SAO effect's parameters{}", v);
                    }
                }
            }
            if (auto* const rdd = RE::BSGraphics::GetRendererData()) {
                std::string list;
                for (int k = 0; k < 13; ++k) {
                    auto* const t = reinterpret_cast<ID3D11Texture2D*>(rdd->depthStencilTargets[k].texture);
                    if (!t) continue;
                    D3D11_TEXTURE2D_DESC td{};
                    t->GetDesc(&td);
                    list += std::format(" depth{} {}x{} f{} array {}", k, td.Width, td.Height, static_cast<int>(td.Format), td.ArraySize);
                }
                REX::INFO("passes: the game's depth targets:{}", list);
            }
            for (const auto& [name, p] : g_passStats) {
                std::string modes;
                for (const auto& m : p.stencilModes) modes += "; " + m;
                modes += "; targets:";
                for (const auto& t : p.targets) modes += " [" + t + "]";
                modes += "; pixel shaders read:";
                for (const int k : p.psReads) modes += k >= 1000 ? std::format(" depth{}", k - 1000) : std::format(" {}", k);
                REX::INFO("passes: {}: {} draws, {} with a depth-stencil view ({} the main depth, {} read-only), {} depth-tested, {} writing depth, {} with stencil on, {} dispatches{}",
                    name, p.draws, p.dsv, p.mainDsv, p.readOnlyDsv, p.depthTest, p.depthWrite, p.stencil, p.dispatches, modes);
                std::vector<std::pair<std::uint32_t, std::string>> byPlace;
                for (const auto& [reads, seen] : p.forwardReads) byPlace.emplace_back(seen.second, std::format("{} draws from draw {} read, slot:target,{}", seen.first, seen.second, reads));
                std::sort(byPlace.begin(), byPlace.end());
                for (const auto& [place, line] : byPlace) REX::INFO("passes: {}: {}", name, line);
            }
            g_passStats.clear();
        }
        using DispatchFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT);
        using DispatchIndirectFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Buffer*, UINT);
        DispatchFn g_dispatchOld = nullptr;
        DispatchIndirectFn g_dispatchIndirectOld = nullptr;
        void STDMETHODCALLTYPE HookedDispatch(ID3D11DeviceContext* a_ctx, UINT a_x, UINT a_y, UINT a_z)
        {
            if (gputimer::PassTracing() && a_ctx == g_context) PassMarkDispatch(a_ctx);
            g_lastDispatch[0] = a_x; g_lastDispatch[1] = a_y; g_lastDispatch[2] = a_z;
            // [Stereo] bAoDepthView: the AO's dispatch that reads the game's depth (its first, linearising it into slot 39) reads NGVR's, and the
            // game's view goes back after, as the game caches what it bound.
            ID3D11ShaderResourceView* was = nullptr;
            bool swapped = false;
            if (g_aoDepthSwap) {
                a_ctx->CSGetShaderResources(0, 1, &was);
                if (was) {
                    ID3D11Resource* r = nullptr;
                    was->GetResource(&r);
                    swapped = r == g_aoDepthTex;
                    if (r) r->Release();
                }
                if (swapped) {
                    a_ctx->CSSetShaderResources(0, 1, &g_aoDepthSwap);
                    ++g_aoDepthSwaps;
                }
            }
            if (g_passTrace) NotePass(a_ctx, true);
            g_dispatchOld(a_ctx, a_x, a_y, a_z);
            if (swapped) a_ctx->CSSetShaderResources(0, 1, &was);
            if (was) was->Release();
        }
        void STDMETHODCALLTYPE HookedDispatchIndirect(ID3D11DeviceContext* a_ctx, ID3D11Buffer* a_args, UINT a_offset)
        {
            g_lastDispatch[0] = g_lastDispatch[1] = g_lastDispatch[2] = 0;   // indirect: the counts are in a_args
            if (g_passTrace) NotePass(a_ctx, true);
            g_dispatchIndirectOld(a_ctx, a_args, a_offset);
        }
        void InstallDrawHooks();
        // [Debug] bTraceMenuDisplay: HUDMenu's PreDisplay (5), AdvanceMovie (4) and PostDisplay (6), each logged with its thread, the render
        // target bound (its index in the game's list, -1 for another, -2 for none) and the draws counted since PreDisplay.
        using MenuDisplayFn = void (*)(void*);
        using MenuAdvanceFn = void (*)(void*, float, std::uint64_t);
        MenuDisplayFn g_menuPreOld = nullptr;
        MenuDisplayFn g_menuPostOld = nullptr;
        MenuAdvanceFn g_menuAdvanceOld = nullptr;
        std::uint64_t g_menuPreDraws = 0;
        std::atomic<int> g_menuSaid{ 0 };
        int BoundTargetIndex()
        {
            if (!g_context) return -2;
            ID3D11RenderTargetView* rtv = nullptr;
            g_context->OMGetRenderTargets(1, &rtv, nullptr);
            if (!rtv) return -2;
            ID3D11Resource* res = nullptr;
            rtv->GetResource(&res);
            rtv->Release();
            int index = -1;
            if (auto* rd = RE::BSGraphics::GetRendererData(); rd && res) {
                for (int i = 0; i < 101; ++i) {
                    if (reinterpret_cast<ID3D11Resource*>(rd->renderTargets[i].texture) == res) { index = i; break; }
                }
            }
            if (index == -1 && res) {   // not the game's: its size and format, once each
                static std::vector<ID3D11Resource*> s_told;
                if (std::ranges::find(s_told, res) == s_told.end() && s_told.size() < 8) {
                    s_told.push_back(res);
                    D3D11_TEXTURE2D_DESC d{};
                    static_cast<ID3D11Texture2D*>(res)->GetDesc(&d);
                    REX::INFO("menu display: that target is {:p}, {}x{} format {} bind {:#x}", static_cast<void*>(res), d.Width, d.Height, static_cast<int>(d.Format), d.BindFlags);
                }
            }
            if (res) res->Release();
            return index;
        }
        void MenuSay(const char* a_what)
        {
            if (!g_uiBindTrace && g_menuSaid.fetch_add(1) >= 40) return;   // and all of the frame [Debug] bTraceUiBinds traces
            REX::INFO("menu display: HUDMenu {} on thread {}, target {}, {} draws since PreDisplay", a_what, ::GetCurrentThreadId(), BoundTargetIndex(),
                g_drawCalls - g_menuPreDraws);
        }
        void HookedMenuPre(void* a_self)
        {
            g_menuPreDraws = g_drawCalls;
            MenuSay("PreDisplay");
            g_menuPreOld(a_self);
        }
        void HookedMenuPost(void* a_self)
        {
            MenuSay("PostDisplay");
            g_menuPostOld(a_self);
        }
        void HookedMenuAdvance(void* a_self, float a_delta, std::uint64_t a_time)
        {
            if (static std::atomic<int> s_advances{ 0 }; s_advances.fetch_add(1) < 3) REX::INFO("menu display: HUDMenu AdvanceMovie on thread {}", ::GetCurrentThreadId());
            g_menuAdvanceOld(a_self, a_delta, a_time);
        }
        void InstallMenuDisplayTrace()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("menu display: only for 1.11.240"); return; }
            InstallDrawHooks();
            auto** vtable = reinterpret_cast<void**>(REL::Relocation<std::uintptr_t>{ RE::HUDMenu::VTABLE[0] }.address());
            std::uint32_t oldProtect = 0;
            if (!REX::W32::VirtualProtect(&vtable[4], sizeof(void*) * 3, 0x04 /*PAGE_READWRITE*/, &oldProtect)) { REX::ERROR("menu display: can't hook HUDMenu"); return; }
            g_menuAdvanceOld = reinterpret_cast<MenuAdvanceFn>(vtable[4]);
            g_menuPreOld = reinterpret_cast<MenuDisplayFn>(vtable[5]);
            g_menuPostOld = reinterpret_cast<MenuDisplayFn>(vtable[6]);
            vtable[4] = reinterpret_cast<void*>(&HookedMenuAdvance);
            vtable[5] = reinterpret_cast<void*>(&HookedMenuPre);
            vtable[6] = reinterpret_cast<void*>(&HookedMenuPost);
            REX::W32::VirtualProtect(&vtable[4], sizeof(void*) * 3, oldProtect, &oldProtect);
            REX::INFO("menu display: HUDMenu's AdvanceMovie, PreDisplay and PostDisplay hooked ({:p} {:p} {:p}); this thread {}", reinterpret_cast<void*>(g_menuAdvanceOld),
                reinterpret_cast<void*>(g_menuPreOld), reinterpret_cast<void*>(g_menuPostOld), ::GetCurrentThreadId());
        }

        bool InstallDispatchHook()
        {
            if (g_dispatchHooked) return true;
            auto** vtable = *reinterpret_cast<void***>(g_context);
            std::uint32_t oldProtect = 0;
            if (!REX::W32::VirtualProtect(&vtable[41], sizeof(void*) * 2, 0x04 /*PAGE_READWRITE*/, &oldProtect)) { REX::ERROR("stereo: can't hook Dispatch"); return false; }
            g_dispatchOld = reinterpret_cast<DispatchFn>(vtable[41]);
            g_dispatchIndirectOld = reinterpret_cast<DispatchIndirectFn>(vtable[42]);
            vtable[41] = reinterpret_cast<void*>(&HookedDispatch);
            vtable[42] = reinterpret_cast<void*>(&HookedDispatchIndirect);
            REX::W32::VirtualProtect(&vtable[41], sizeof(void*) * 2, oldProtect, &oldProtect);
            g_dispatchHooked = true;
            return true;
        }
        void InstallPassTrace()
        {
            InstallDrawHooks();
            if (!InstallDispatchHook()) return;
            g_passHooked = true;
            REX::INFO("passes: tracing the right eye's draws and dispatches once, at world render 600");
        }
        // [Stereo] bAoDepthView: with bBorrowAoDepth (and borrowing) or iAoFirstPerson=1, the AO reads NGVR's own depth.
        void InstallAoDepthView()
        {
            const auto& s = GetSettings();
            if (!(s.borrowAoDepth && s.borrowRightEye) && s.aoFirstPerson != 1) { REX::INFO("ao depth: bAoDepthView has nothing to do without bBorrowAoDepth or iAoFirstPerson=1"); return; }
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("ao depth: bAoDepthView is only for 1.11.240"); return; }
            if (!aohands::Init(g_device) || !InstallDispatchHook()) { REX::WARN("ao depth: bAoDepthView off"); return; }
            InstallBorrowAoDepth();
            g_aoDepthViewReady = true;
            REX::INFO("ao depth: on; the AO's Render reads NGVR's depth through the Dispatch hook ([Stereo] bAoDepthView)");
        }

        // [Game] bFixDrawListHang: each call of the game's back-to-front draw of a scene's sorted passes (FUN_1421d7120, nine callers)
        // checks the accumulator's ordered list first (OrderedListLogic.h), so a head left on it with a count of 0, or a node linked
        // twice, can't hold the draw in its loop for ever. Logged each time it writes the list: what was wrong, the head's shape and its
        // parent, the eye, and the view the draw sorts along.
        void GuardOrderedList(void* a_accumulator, std::uint32_t a_site)
        {
            if (!a_accumulator) return;
            auto* acc = static_cast<std::byte*>(a_accumulator);
            const auto r = orderedlist::Check(orderedlist::Read(acc + 0x4d8));
            if (!r.fixed) return;
            static std::atomic<int> s_times{ 0 };
            const int n = ++s_times;
            if (n > 20 && n % 100 != 0) return;
            std::string shape = "?", parent = "?";
            if (auto* obj = reinterpret_cast<RE::NiAVObject*>(orderedlist::Read(r.head + orderedlist::kNodeShape))) {
                shape = obj->name.c_str() ? obj->name.c_str() : "";
                if (obj->parent) parent = obj->parent->name.c_str() ? obj->parent->name.c_str() : "";
            }
            // NiAccumulator::camera (+0x10): which render this is. Its world place, and its x axis (the way an NiCamera looks).
            std::string camera = "none";
            if (const auto* cam = *reinterpret_cast<RE::NiCamera* const*>(acc + 0x10)) {
                const auto& w = cam->world;
                camera = std::format("'{}' at ({:.0f} {:.0f} {:.0f}) looking ({:.2f} {:.2f} {:.2f})", cam->name.c_str() ? cam->name.c_str() : "",
                    w.translate.x, w.translate.y, w.translate.z, w.rotate.entry[0].x, w.rotate.entry[1].x, w.rotate.entry[2].x);
            }
            REX::WARN("stereo: the game's ordered draw list (the draw called at {:#x}) had {}: {} node(s) from its head, its count {}; the "
                      "count and tail set from them, so the draw doesn't freeze. Its head '{}' under '{}'; eye {}{}; camera {}; time {} ([Game] "
                      "bFixDrawListHang)",
                0x140000000ull + a_site, r.cycle ? "a node linked twice (a cycle, cut)" : "its head set with a count of 0", r.walked, r.countWas,
                shape, parent, g_eyeIndex, g_stereoFrame ? "" : " (not a stereo frame)", camera, n);
        }
        // [Debug] bPlantDrawListFault: once, in a stereo frame with the player in a cell, a list with passes on it gets the count 0 the
        // freezes had, just before the forward stage's sorted draw (and the guard, which runs after this).
        void PlantOrderedListFault(void* a_accumulator)
        {
            static std::atomic<bool> s_planted{ false };
            if (!GetSettings().plantDrawListFault || s_planted || !a_accumulator || !g_stereoFrame) return;
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !player->parentCell) return;
            auto* list = orderedlist::Read(static_cast<std::byte*>(a_accumulator) + 0x4d8);
            if (!list || !orderedlist::Read(list + orderedlist::kHead)) return;
            std::uint32_t count = 0;
            std::memcpy(&count, list + orderedlist::kCount, sizeof(count));
            if (count == 0 || s_planted.exchange(true)) return;
            const std::uint32_t zero = 0;
            std::memcpy(list + orderedlist::kCount, &zero, sizeof(zero));
            REX::WARN("stereo: planted: the forward stage's ordered draw list's count {} set to 0, its head left on it, eye {} ([Debug] "
                      "bPlantDrawListFault); with [Game] bFixDrawListHang {} the draw {}", count, g_eyeIndex, GetSettings().fixDrawListHang ? 1 : 0,
                GetSettings().fixDrawListHang ? "is set right next" : "freezes now");
        }
        // [Game] bFixDrawListHang inside the sorted draw's loop: each look for the next pass (FUN_142221890, called at 0x1421d71df and
        // 0x1421d7217 with the batch renderer, the accumulator's +0xc8) checks for the freeze's state first, a head with a count of 0, in
        // two reads; the walk only then. tkk6 froze so with the check before the draw passing: the list went wrong inside the loop.
        // [Debug] bPlantDrawListFaultInLoop: once, in a stereo frame, the forward stage's list given that state at the loop's second look.
        template <std::uint32_t Site>
        struct OrderedListPeekHook
        {
            using Fn = float(std::byte*, const float*, float);
            static inline REL::THook<Fn>* hook = nullptr;
            static float Call(std::byte* a_renderer, const float* a_at, float a_bias)
            {
                if (a_renderer) {
                    std::byte* list = orderedlist::Read(a_renderer + 0x410);
                    if constexpr (Site == 0x21d7217)
                        if (GetSettings().plantDrawListFaultInLoop && g_stereoFrame && list && orderedlist::Read(list + orderedlist::kHead)) {
                            static std::atomic<bool> s_planted{ false };
                            std::uint32_t count = 0;
                            std::memcpy(&count, list + orderedlist::kCount, sizeof(count));
                            auto* player = RE::PlayerCharacter::GetSingleton();
                            if (count > 0 && player && player->parentCell && !s_planted.exchange(true)) {
                                const std::uint32_t zero = 0;
                                std::memcpy(list + orderedlist::kCount, &zero, sizeof(zero));
                                REX::WARN("stereo: planted: an ordered draw list's count {} set to 0 inside the sorted draw's loop, its head left on it, "
                                          "eye {} ([Debug] bPlantDrawListFaultInLoop); with [Game] bFixDrawListHang {} the draw {}", count, g_eyeIndex,
                                    GetSettings().fixDrawListHang ? 1 : 0, GetSettings().fixDrawListHang ? "is set right next" : "freezes now");
                            }
                        }
                    if (GetSettings().fixDrawListHang && list && orderedlist::Read(list + orderedlist::kHead)) {
                        std::uint32_t count = 0;
                        std::memcpy(&count, list + orderedlist::kCount, sizeof(count));
                        if (count == 0) GuardOrderedList(a_renderer - 0xc8, Site);
                    }
                }
                return (*hook)(a_renderer, a_at, a_bias);
            }
            static bool Install()
            {
                if (!callsite::Is(REL::Offset{ Site }.address(), REL::Offset{ 0x2221890 }.address())) return false;
                static REL::THook<Fn> h{ "ordered draw list loop guard", REL::Offset{ Site }, 0, &Call };
                hook = &h;
                h.Init();
                return h.Enable();
            }
        };
        template <std::uint32_t Site>
        struct OrderedListHook
        {
            using Fn = void(void*, std::uint64_t, std::uint64_t, std::uint64_t);
            static inline REL::THook<Fn>* hook = nullptr;
            static void Call(void* a_accumulator, std::uint64_t a_2, std::uint64_t a_3, std::uint64_t a_4)
            {
                if constexpr (Site == 0x21f963d) PlantOrderedListFault(a_accumulator);
                if (GetSettings().fixDrawListHang) GuardOrderedList(a_accumulator, Site);
                (*hook)(a_accumulator, a_2, a_3, a_4);
            }
            static bool Install()
            {
                if (!callsite::Is(REL::Offset{ Site }.address(), REL::Offset{ 0x21d7120 }.address())) return false;
                static REL::THook<Fn> h{ "ordered draw list guard", REL::Offset{ Site }, 0, &Call };
                hook = &h;
                h.Init();
                return h.Enable();
            }
        };
        void InstallOrderedListGuard()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("stereo: bFixDrawListHang is only for 1.11.240"); return; }
            int ok = 0;
            ok += OrderedListHook<0x21c5635>::Install();
            ok += OrderedListHook<0x21d5a70>::Install();
            ok += OrderedListHook<0x21d5ddb>::Install();
            ok += OrderedListHook<0x21f8f32>::Install();
            ok += OrderedListHook<0x21f8f9c>::Install();
            ok += OrderedListHook<0x21f908e>::Install();
            ok += OrderedListHook<0x21f94e1>::Install();
            ok += OrderedListHook<0x21f954b>::Install();
            ok += OrderedListHook<0x21f963d>::Install();
            int inLoop = 0;
            inLoop += OrderedListPeekHook<0x21d71df>::Install();
            inLoop += OrderedListPeekHook<0x21d7217>::Install();
            REX::INFO("stereo: the ordered draw list hooks on {} of the 9 calls of the sorted draw, and {} of the 2 looks inside its loop ([Game] "
                      "bFixDrawListHang {}, [Debug] bPlantDrawListFault {}, bPlantDrawListFaultInLoop {})",
                ok, inLoop, GetSettings().fixDrawListHang ? 1 : 0, GetSettings().plantDrawListFault ? 1 : 0, GetSettings().plantDrawListFaultInLoop ? 1 : 0);
        }

        // [Stereo] bFoveatedShading: the lights, composite and forward stages' own hooks, unless bTraceStages has their sites.
        template <std::uint32_t Site>
        struct FoveateStageHook
        {
            static inline REL::THook<StageFn>* hook = nullptr;
            static std::uint64_t Call(std::uint64_t a_1, std::uint64_t a_2, std::uint64_t a_3, std::uint64_t a_4)
            {
                if constexpr (Site == kStages[kForwardStage].site) BeforeForward();   // bBorrowBeforeForward shares the forward stage's hook
                FoveateEnter(FoveateKind(Site));
                const auto result = (*hook)(a_1, a_2, a_3, a_4);
                foveate::Leave();
                return result;
            }
            static bool Install(const char* a_name)
            {
                static REL::THook<StageFn> h{ a_name, REL::Offset{ Site }, 0, &Call };
                hook = &h;
                h.Init();
                return h.Enable();
            }
        };
        void InstallFoveation()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("foveate: bFoveatedShading is only for 1.11.240"); return; }
            if (!foveate::Init(g_device, g_context)) return;
            bool ok = true;
            if (!GetSettings().traceStages) {
                ok = EnsureGBufferHook() && ok;
                ok = FoveateStageHook<0x21fa02c>::Install("lights") && ok;
                ok = FoveateStageHook<0x21fa031>::Install("composite") && ok;
                const bool forward = FoveateStageHook<0x21fa036>::Install("forward");
                g_forwardHooked = g_forwardHooked || forward;
                ok = forward && ok;
            }
            REX::INFO("foveate: the world stages' hooks {}", ok ? "installed" : "FAILED");
        }

        void InstallUiBindTrace()
        {
            InstallDrawHooks();
            InstallOmSetHook();
        }
        void InstallOmSetHook()
        {
            if (g_omSetOld) return;
            auto** vtable = *reinterpret_cast<void***>(g_context);
            std::uint32_t oldProtect = 0;
            if (!REX::W32::VirtualProtect(&vtable[33], sizeof(void*), 0x04 /*PAGE_READWRITE*/, &oldProtect)) return;
            g_omSetOld = reinterpret_cast<OmSetFn>(vtable[33]);
            vtable[33] = reinterpret_cast<void*>(&HookedOmSet);
            REX::W32::VirtualProtect(&vtable[33], sizeof(void*), oldProtect, &oldProtect);
        }
        void InstallDrawHooks()
        {
            if (g_drawIndexedOld) return;
            auto** vtable = *reinterpret_cast<void***>(g_context);
            std::uint32_t oldProtect = 0;
            if (!REX::W32::VirtualProtect(&vtable[12], sizeof(void*) * 2, 0x04 /*PAGE_READWRITE*/, &oldProtect)) { REX::ERROR("trace: can't hook the draw calls"); return; }
            g_drawIndexedOld = reinterpret_cast<DrawIndexedFn>(vtable[12]);
            g_drawOld = reinterpret_cast<DrawFn>(vtable[13]);
            vtable[12] = reinterpret_cast<void*>(&HookedDrawIndexed);
            vtable[13] = reinterpret_cast<void*>(&HookedDraw);
            REX::W32::VirtualProtect(&vtable[12], sizeof(void*) * 2, oldProtect, &oldProtect);
            if (!REX::W32::VirtualProtect(&vtable[20], sizeof(void*) * 2, 0x04 /*PAGE_READWRITE*/, &oldProtect)) return;
            g_drawIndexedInstancedOld = reinterpret_cast<DrawIndexedInstancedFn>(vtable[20]);
            g_drawInstancedOld = reinterpret_cast<DrawInstancedFn>(vtable[21]);
            vtable[20] = reinterpret_cast<void*>(&HookedDrawIndexedInstanced);
            vtable[21] = reinterpret_cast<void*>(&HookedDrawInstanced);
            REX::W32::VirtualProtect(&vtable[20], sizeof(void*) * 2, oldProtect, &oldProtect);
        }
        template <int... N>
        void InstallStageHooksFor(std::integer_sequence<int, N...>)
        {
            (([] {
                static REL::THook<StageFn> hook{ kStages[N].name, REL::Offset{ kStages[N].site }, 0, &HookedStage<N> };
                g_stageHooks[N] = &hook;
                hook.Init();
                if (!hook.Enable()) REX::ERROR("stages: hook {} failed", kStages[N].name);
            }()), ...);
        }
        void InstallStageTrace()
        {
            InstallDrawHooks();
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("stages: only for 1.11.240"); return; }
            // A list, comma-separated, of stages, each "name" (both eyes) or "name:0" / "name:1" (that eye only).
            std::string_view list = GetSettings().skipStage;
            while (!list.empty()) {
                const auto comma = list.find(',');
                std::string_view item = list.substr(0, comma);
                list = comma == std::string_view::npos ? std::string_view{} : list.substr(comma + 1);
                int eyes = 3;
                if (const auto colon = item.find(':'); colon != std::string_view::npos) {
                    eyes = item.substr(colon + 1) == "1" ? 2 : 1;
                    item = item.substr(0, colon);
                }
                for (int i = 0; i < kStageCount; ++i)
                    if (item == kStages[i].name) {
                        g_skipStage[i] = eyes;
                        REX::INFO("stages: {} left undrawn{}", kStages[i].name, eyes == 3 ? "" : eyes == 1 ? " in the left eye" : " in the right eye");
                    }
            }
            InstallStageHooksFor(std::make_integer_sequence<int, kStageCount>{});
            g_forwardHooked = true;
            REX::INFO("stages: trace installed");
        }
        // [Stereo] bBorrowBeforeForward: the forward stage's hook alone, unless bTraceStages put them all in.
        void InstallBorrowForward()
        {
            if (!g_forwardHooked) {
                if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("borrow: the forward stage's hook is only for 1.11.240; kept after the world"); return; }
                InstallStageHooksFor(std::integer_sequence<int, kForwardStage>{});
                g_forwardHooked = true;
            }
            REX::INFO("borrow: the left eye kept, and the right eye composed, before the forward stage (bBorrowBeforeForward)");
        }
        void InstallNoZPrepass()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) return;
            auto** vtable = *reinterpret_cast<void***>(g_context);
            std::uint32_t oldProtect = 0;
            if (!REX::W32::VirtualProtect(&vtable[35], 2 * sizeof(void*), 0x04 /*PAGE_READWRITE*/, &oldProtect)) { REX::ERROR("stereo: the context's vtable can't be written"); return; }
            g_setBlendOld = reinterpret_cast<SetBlendFn>(vtable[35]);
            vtable[35] = reinterpret_cast<void*>(&HookedSetBlend);
            g_setDepthOld = reinterpret_cast<SetDepthFn>(vtable[36]);
            vtable[36] = reinterpret_cast<void*>(&HookedSetDepth);
            REX::W32::VirtualProtect(&vtable[35], 2 * sizeof(void*), oldProtect, &oldProtect);
            const bool ok = EnsureGBufferHook();
            REX::INFO("stereo: no z-prepass, the G-buffer writes depth: {}", ok ? "installed" : "FAILED");
            shaderpatch::LogCounts();
        }
        void InstallTaaTrace()
        {
            InstallDrawHooks();
            static REL::THookVFT<void(RE::ImageSpaceEffectTemporalAA*, void*, void*)> hook{ "ImageSpaceEffectTemporalAA::Render", REL::Offset{ RE::VTABLE::ImageSpaceEffectTemporalAA[0].offset() }, 1, &HookedTaaRender };
            g_taaRenderHook = &hook;
            hook.Init();
            REX::INFO("taa: trace {}", hook.Enable() ? "installed" : "FAILED");
        }
    }

    namespace
    {
        // The renderer keeps one "previous frame" per camera: FUN_14182c050 moves current to previous, once per world render.
        // With two renders a frame, each eye's previous is the other eye's, and the motion vectors hold the distance between
        // the eyes: with a still head, x runs -0.17 to -0.07 of the picture. So each eye gets its own last frame put back first.
        struct EyeCameraHistory { const void* camera; bool jitter; std::array<std::uint8_t, 0x40> viewProj; std::array<std::uint8_t, 12> position; };
        std::vector<EyeCameraHistory> g_eyeHistory[2];

        // [Debug] bLogEyeHistory: per eye and camera entry, the largest gap between this frame's view-projection (+0x150) and the last
        // (+0x190), and between the positions (+0x21c, +0x228), over 600 of that eye's shifts. Motion vectors come from these.
        void LogEyeHistory(int a_eye, const char* a_base, std::uint32_t a_count)
        {
            struct Gap { const void* camera; bool jitter; float viewProj = 0, position = 0; int seen = 0, moved = 0; };
            static std::vector<Gap> s_gaps[2];
            static int s_shifts[2]{};
            auto& gaps = s_gaps[a_eye];
            for (std::uint32_t i = 0; i < a_count; ++i) {
                const char* const e = a_base + i * 0x250;
                const auto* const camera = *reinterpret_cast<void* const*>(e + 0x238);
                const bool jitter = *reinterpret_cast<const bool*>(e + 0x240);
                Gap* g = nullptr;
                for (auto& x : gaps) if (x.camera == camera && x.jitter == jitter) g = &x;
                if (!g) { gaps.push_back({ camera, jitter }); g = &gaps.back(); }
                const auto* const now = reinterpret_cast<const float*>(e + 0x150);
                const auto* const then = reinterpret_cast<const float*>(e + 0x190);
                float vp = 0;
                for (int k = 0; k < 16; ++k) vp = std::max(vp, std::abs(now[k] - then[k]));
                const auto* const pNow = reinterpret_cast<const float*>(e + 0x21c);
                const auto* const pThen = reinterpret_cast<const float*>(e + 0x228);
                const float pos = std::hypot(pNow[0] - pThen[0], pNow[1] - pThen[1], pNow[2] - pThen[2]);
                g->viewProj = std::max(g->viewProj, vp);
                g->position = std::max(g->position, pos);
                ++g->seen;
                g->moved += vp > 1e-5f || pos > 1e-3f;
            }
            if (++s_shifts[a_eye] < 600) return;
            s_shifts[a_eye] = 0;
            for (auto& g : gaps) {
                REX::INFO("eye history: eye {} camera {} {}: over {} shifts the view-projection's largest gap {:.6f}, the position's {:.3f}; {} moved",
                    a_eye, g.camera, g.jitter ? "jittered" : "plain", g.seen, g.viewProj, g.position, g.moved);
                g = { g.camera, g.jitter };
            }
        }
        REL::THook<void(RE::BSGraphics::State*)>* g_shiftCamerasHook = nullptr;
        void HookedShiftCameras(RE::BSGraphics::State* a_state)
        {
            const int eye = g_eyeIndex;
            if (!g_stereoFrame || eye < 0 || eye > 1 || !GetSettings().perEyeTemporal) { (*g_shiftCamerasHook)(a_state); return; }
            auto* const state = reinterpret_cast<char*>(a_state);
            auto* const base = *reinterpret_cast<char**>(state + 0x140);
            const auto count = *reinterpret_cast<std::uint32_t*>(state + 0x150);
            auto& history = g_eyeHistory[eye];
            auto find = [&](const void* a_camera, bool a_jitter) -> EyeCameraHistory* {
                for (auto& h : history) if (h.camera == a_camera && h.jitter == a_jitter) return &h;
                return nullptr;
            };
            for (std::uint32_t i = 0; i < count; ++i) {
                char* const e = base + i * 0x250;
                if (auto* h = find(*reinterpret_cast<void**>(e + 0x238), *reinterpret_cast<bool*>(e + 0x240))) {
                    std::memcpy(e + 0x150, h->viewProj.data(), 0x40);   // currentViewProjUnjittered
                    std::memcpy(e + 0x21c, h->position.data(), 12);     // currentPosAdjust
                }
            }
            (*g_shiftCamerasHook)(a_state);
            for (std::uint32_t i = 0; i < count; ++i) {
                char* const e = base + i * 0x250;
                const auto* camera = *reinterpret_cast<void**>(e + 0x238);
                const bool jitter = *reinterpret_cast<bool*>(e + 0x240);
                auto* h = find(camera, jitter);
                if (!h) {
                    history.push_back({ camera, jitter, {}, {} });
                    h = &history.back();
                    std::memcpy(e + 0x190, e + 0x150, 0x40);   // nothing to compare with yet: no motion
                    std::memcpy(e + 0x228, e + 0x21c, 12);
                }
                std::memcpy(h->viewProj.data(), e + 0x150, 0x40);
                std::memcpy(h->position.data(), e + 0x21c, 12);
            }
            if (GetSettings().logEyeHistory) LogEyeHistory(eye, base, count);
        }

        // TAA keeps one history; with two eyes through it per frame each eye reprojects the other's picture and smears.
        // Until each eye has its own history, [Stereo] bDisableTAA answers IsActive with false while stereo renders.
        REL::THookVFT<bool(RE::ImageSpaceEffectTemporalAA*)>* g_taaActiveHook = nullptr;
        bool HookedTaaIsActive(RE::ImageSpaceEffectTemporalAA* a_self)
        {
            if (g_stereoFrame && (GetSettings().disableTAA || dlss::Ready())) return false;
            if (GetSettings().noTaaAlways) return false;
            return (*g_taaActiveHook)(a_self);
        }

        // [Stereo] bBokehDepthOfField=0. The game's caller sets the depth of field's strengths before its own image-space call (the
        // checks in ImageSpaceEffectBokehDepthOfField::IsActive, 0x142215b90, read the ImageSpaceManager's +0x10c and +0x11c), so in
        // workshop mode it runs in the right eye's pass and not the left's (wst2: effect 20 active in the right's only). After the colour
        // grading (effect 15) it moves the graded output into render target 3, which NGVR copies and encodes again (wst1).
        REL::THookVFT<bool(RE::ImageSpaceEffectBokehDepthOfField*)>* g_bokehActiveHook = nullptr;
        bool HookedBokehIsActive(RE::ImageSpaceEffectBokehDepthOfField* a_self)
        {
            if (g_stereoFrame && !GetSettings().bokehDepthOfField) return false;
            return (*g_bokehActiveHook)(a_self);
        }
    }

    bool InstallPresentHook()
    {
        auto* rd = RE::BSGraphics::GetRendererData();
        if (!rd || !rd->device || !rd->context || !rd->renderWindow[0].swapChain) {
            REX::ERROR("stereo: renderer data not ready ({:p})", static_cast<void*>(rd));
            return false;
        }
        g_device = reinterpret_cast<ID3D11Device*>(rd->device);
        g_context = reinterpret_cast<ID3D11DeviceContext*>(rd->context);
        submitq::Install(g_device, g_context);   // [Game] iSubmitThread: before any other hook on the context, which go on top of its
        auto* sc = reinterpret_cast<IDXGISwapChain*>(rd->renderWindow[0].swapChain);
        // IDXGISwapChain's virtual table: IUnknown 0-2, IDXGIObject 3-6, IDXGIDeviceSubObject 7, Present 8.
        auto** vtable = *reinterpret_cast<void***>(sc);
        std::uint32_t oldProtect = 0;
        if (!REX::W32::VirtualProtect(&vtable[8], sizeof(void*), 0x04 /*PAGE_READWRITE*/, &oldProtect)) {
            REX::ERROR("stereo: VirtualProtect on the swap chain's vtable failed");
            return false;
        }
        g_presentOld = reinterpret_cast<PresentFn>(vtable[8]);
        vtable[8] = reinterpret_cast<void*>(&HookedPresent);
        REX::W32::VirtualProtect(&vtable[8], sizeof(void*), oldProtect, &oldProtect);
        DXGI_SWAP_CHAIN_DESC desc{};
        sc->GetDesc(&desc);
        REX::INFO("stereo: Present hooked on swap chain {:p} ({}x{} format {} buffers {} windowed {}); device {:p}", static_cast<void*>(sc),
            desc.BufferDesc.Width, desc.BufferDesc.Height, static_cast<int>(desc.BufferDesc.Format), desc.BufferCount, desc.Windowed, static_cast<void*>(g_device));
        // ImageSpaceEffect's virtual table: 0 dtor, 1 Render, 2 Dispatch, 3 Setup, 4 Shutdown, 5 BorrowTextures,
        // 6 ReturnTextures, 7 UpdateComputeShaderParam, 8 IsActive (RE/I/ImageSpaceEffect.h).
        static REL::THookVFT<bool(RE::ImageSpaceEffectTemporalAA*)> taaHook{ "ImageSpaceEffectTemporalAA::IsActive", REL::Offset{ RE::VTABLE::ImageSpaceEffectTemporalAA[0].offset() }, 8, &HookedTaaIsActive };
        g_taaActiveHook = &taaHook;
        taaHook.Init();
        REX::INFO("stereo: TAA IsActive hook {}", taaHook.Enable() ? "installed" : "FAILED");
        // CommonLibF4's VTABLE::ImageSpaceEffectBokehDepthOfField (ID 795043, 0x142915fc0), whose RTTI in the exe is
        // .?AVImageSpaceEffectBokehDepthOfField@@; slot 8, 0x142215b90.
        static REL::THookVFT<bool(RE::ImageSpaceEffectBokehDepthOfField*)> bokehHook{ "ImageSpaceEffectBokehDepthOfField::IsActive",
            REL::Offset{ RE::VTABLE::ImageSpaceEffectBokehDepthOfField[0].offset() }, 8, &HookedBokehIsActive };
        g_bokehActiveHook = &bokehHook;
        bokehHook.Init();
        REX::INFO("stereo: bokeh depth of field IsActive hook {}", bokehHook.Enable() ? "installed" : "FAILED");
        if (GetSettings().traceTaa) InstallTaaTrace();
        if (GetSettings().traceStages) InstallStageTrace();
        if (GetSettings().latePoseWait && GetSettings().waitAtGBuffer) {
            g_gBufferWaitHooked = REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 } && EnsureGBufferHook();
            REX::INFO("stereo: the pose wait at the left eye's G-buffer, its poses predicted at the world's render ([VR] bWaitAtGBuffer): {}",
                g_gBufferWaitHooked ? "hooked" : "FAILED, the wait stays at the world's render");
        }
        if (GetSettings().traceUiBinds) InstallUiBindTrace();
        if ((GetSettings().menuTurns && GetSettings().freshLayers) || GetSettings().inspectLayerWhenDrawn || GetSettings().worldTargetOther >= 0 ||
            !GetSettings().itemWorldDepthMenus.empty()) InstallOmSetHook();
        if (const auto& s = GetSettings(); s.bookWorld && s.bookNoteText) { InstallDrawHooks(); InstallOmSetHook(); }   // [Book] bNoteText
        if (const auto& s = GetSettings(); s.inspectNoGameCopy && s.inspectLayerWhenDrawn && s.inspectLayerOtherDrawn && !s.inspectLayerMenus.empty()) {
            InstallDrawHooks();   // [UI] bInspectNoGameCopy
            InstallOmSetHook();
            REX::INFO("stereo: the draw and render target hooks for [UI] bInspectNoGameCopy {}", g_drawIndexedOld && g_omSetOld ? "installed" : "FAILED");
        }
        if (GetSettings().singlePass) {
            // [Stereo] bSinglePass: the left eye's G-buffer binds swapped and its draws made again for the right eye
            InstallDrawHooks();
            InstallOmSetHook();
            REX::INFO("stereo: one pass: the draw and render target hooks {}", g_drawIndexedOld && g_omSetOld ? "installed" : "FAILED");
            if (g_drawIndexedOld && g_omSetOld) onepass::Hooked();
        }
        if (GetSettings().traceGpu) gputimer::Init(g_device, g_context);
        if (GetSettings().traceGpu && GetSettings().traceGpuPasses) {   // [Debug] bTraceGpuPasses: marks at the targets' changes and the dispatches
            InstallOmSetHook();
            InstallDispatchHook();
        }
        if (GetSettings().borrowRightEye) InstallBorrow();
        else if (GetSettings().maskRightEye > 0.0f && GetSettings().traceGpu) InstallClearDsvHook();
        if (GetSettings().aoOwnHistory) InstallBorrowAoDepth();
        if (GetSettings().aoFirstPerson == 1) InstallAoFirstPerson();
        if (!GetSettings().ambientOcclusion && GetSettings().aoForRain && !GetSettings().screenSpaceReflections) InstallBorrowAoDepth();   // the AO's Render, for wetao::DrawBlank
        if (GetSettings().aoDepthView) InstallAoDepthView();
        if (GetSettings().foveatedShading) InstallFoveation();
        if (GetSettings().fixDrawListHang || GetSettings().plantDrawListFault || GetSettings().plantDrawListFaultInLoop) InstallOrderedListGuard();
        if (g_borrowReady && GetSettings().borrowBeforeForward) InstallBorrowForward();   // after foveation, whose forward hook it shares
        if (GetSettings().tracePasses) InstallPassTrace();
        if (GetSettings().traceMenuDisplay) InstallMenuDisplayTrace();
        InstallOwnImageHook();   // [UI] sOwnImageMenus
        // [UI] iOwnImageHoldFrames: a menu's draw cut short is told by its draws, counted by the hooks on the draw calls (in only for some
        // settings before: the repo INI's run counted none, mbx4).
        if (const auto& s = GetSettings(); g_menuRender && s.ownImageHoldFrames > 0 && !s.ownImageMenus.empty()) {
            InstallDrawHooks();
            REX::INFO("stereo: [UI] iOwnImageHoldFrames: the draw calls {} for the menus' own pictures", g_drawIndexedOld ? "counted" : "NOT counted");
        }
        threadtrace::Install(g_context);
        pixeltrace::Install(g_device, g_context);
        if (!GetSettings().zPrePass) InstallNoZPrepass();   // after the trace, so bTraceDepth sees the state that's really set
        else shaderpatch::LogCounts();   // [Stereo] fNormalAwayLimit's count
        // DrawWorld::Render_PreUI (CommonLibF4 ID 2318321, 0x1421f9c90 in 1.11.240) has one caller, re/text.asm
        // `call 0x1421f9c90` at 0x140c3831a: the frame's world render, before the UI.
        if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
            // FUN_14182c050 has three callers (re/text.asm); this one, 0x1421f32dd in FUN_1421f30b0, is the one each eye's world render goes through.
            static REL::THook<void(RE::BSGraphics::State*)> shiftHook{ "BSGraphics::State shift cameras", REL::Offset{ 0x21f32dd }, 0, &HookedShiftCameras };
            g_shiftCamerasHook = &shiftHook;
            shiftHook.Init();
            REX::INFO("stereo: per-eye camera history hook {}", shiftHook.Enable() ? "installed" : "FAILED");
            static REL::THook<void()> hook{ "DrawWorld::Render_PreUI call", REL::Offset{ 0xc3831a }, 0, &HookedRenderPreUI };
            g_renderHook = &hook;
            hook.Init();
            REX::INFO("stereo: Render_PreUI call hook {}", hook.Enable() ? "installed" : "FAILED");
            // BSPreCulledObjects::QEnabled (ID 2317324) is called twice inside Render_PreUI (re/text.asm 0x1421f9d05 and
            // 0x1421f9f40): the precull setup and the accumulation both ask it.
            static REL::THook<bool()> pc0{ "BSPreCulledObjects::QEnabled call 1", REL::Offset{ 0x21f9d05 }, 0, &HookedPrecullEnabled<0> };
            static REL::THook<bool()> pc1{ "BSPreCulledObjects::QEnabled call 2", REL::Offset{ 0x21f9f40 }, 0, &HookedPrecullEnabled<1> };
            g_precullHooks[0] = &pc0; g_precullHooks[1] = &pc1;
            pc0.Init(); pc1.Init();
            REX::INFO("stereo: precull QEnabled call hooks {} {}", pc0.Enable() ? "ok" : "FAILED", pc1.Enable() ? "ok" : "FAILED");
            // The same caller runs DrawWorld::Imagespace (ID 2318322, 0x1421fa200) at 0x140c383c2, after the world render;
            // the tonemapped picture is on the back buffer after it, still without the UI.
            static REL::THook<void()> hook2{ "DrawWorld::Imagespace call", REL::Offset{ 0xc383c2 }, 0, &HookedImagespace };
            g_imagespaceHook = &hook2;
            hook2.Init();
            REX::INFO("stereo: Imagespace call hook {}", hook2.Enable() ? "installed" : "FAILED");
            if (GetSettings().stereoWaitForUiJob) InstallUiJobHooks();   // [Stereo] bWaitForUiJob, read at load
            uilists::Install();   // [Stereo] bGuardUiLists, [Debug] bTraceUiLists
            InstallSunShadowHooks();
            InstallIdleFovHooks();
            InstallFirstPersonInWorld();
            InstallRightEyeLights();
            InstallScopeDynamicResolution();
            InstallImageSpaceTail();   // [Stereo] bImageSpaceTailOnce
            culltrace::Install();
            if (GetSettings().dumpFrame > 0) {
                static REL::THook<void()> p0{ "probe0", REL::Offset{ kProbeSites[0] }, 0, &HookedProbe<0> };
                static REL::THook<void()> p1{ "probe1", REL::Offset{ kProbeSites[1] }, 0, &HookedProbe<1> };
                static REL::THook<void()> p2{ "probe2", REL::Offset{ kProbeSites[2] }, 0, &HookedProbe<2> };
                static REL::THook<void()> p3{ "probe3", REL::Offset{ kProbeSites[3] }, 0, &HookedProbe<3> };
                static REL::THook<void()> p4{ "probe4", REL::Offset{ kProbeSites[4] }, 0, &HookedProbe<4> };
                static REL::THook<void()> p5{ "probe5", REL::Offset{ kProbeSites[5] }, 0, &HookedProbe<5> };
                static REL::THook<void()> p6{ "probe6", REL::Offset{ kProbeSites[6] }, 0, &HookedProbe<6> };
                static REL::THook<void()> p7{ "probe7", REL::Offset{ kProbeSites[7] }, 0, &HookedProbe<7> };
                static REL::THook<void()> p8{ "probe8", REL::Offset{ kProbeSites[8] }, 0, &HookedProbe<8> };
                static REL::THook<void()> p9{ "probe9", REL::Offset{ kProbeSites[9] }, 0, &HookedProbe<9> };
                REL::THook<void()>* all[]{ &p0, &p1, &p2, &p3, &p4, &p5, &p6, &p7, &p8, &p9 };
                for (int i = 0; i < kProbes; ++i) { g_probeHooks[i] = all[i]; all[i]->Init(); all[i]->Enable(); }
                REX::INFO("stereo: {} probe hooks installed for the frame dump", kProbes);
            }
        } else {
            REX::WARN("stereo: the Render_PreUI call site is only known for 1.11.240; eyes get the frame with UI");
        }
        return true;
    }

    // [Scope] bGameReticle: NGVR's reticle menu is opened only with the menus' draw hooked, which keeps its picture off the HUD.
    bool MenuDrawHooked() { return g_menuRender != nullptr; }
}
