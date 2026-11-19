// OnePass.cpp - see OnePass.h.
#include "OnePass.h"
#include "Config.h"
#include "GpuTimer.h"
#include "SavedDraw.h"
#include "SinglePassCopy.h"
#include "SinglePassLogic.h"

#include <windows.h>
#include <d3d11.h>
#include <intrin.h>
#undef ERROR   // wingdi.h's, over REX::ERROR

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <string>
#include <utility>
#include <vector>

namespace ngvr::onepass
{
    namespace
    {
        // Why a frame's right eye drew its own G-buffer.
        enum Why { kNoBlocks, kNotMade, kOtherBind, kOtherDraw, kOtherBlock, kCopy, kNotReached, kCheck, kWhyCount };
        constexpr const char* kWhyNames[kWhyCount]{ "no camera blocks yet", "NGVR's targets not made yet", "a bind of some of the G-buffer's targets with others",
            "a draw into other targets", "a draw with another buffer 12", "a copy that failed", "the right eye's G-buffer not reached", "a check frame" };

        struct Targets
        {
            bool made = false, failed = false;
            UINT count = 0, width = 0, height = 0;
            std::array<ID3D11Resource*, 8> game{};   // the game's G-buffer textures, held so their addresses can't be another's
            ID3D11Resource* gameDepth = nullptr;     // held
            std::array<DXGI_FORMAT, 8> viewFormat{}, texFormat{};
            DXGI_FORMAT depthFormat = DXGI_FORMAT_UNKNOWN;
            std::array<ID3D11Texture2D*, 8> tex{};   // NGVR's, twice as wide
            std::array<ID3D11RenderTargetView*, 8> rtv{};
            ID3D11Texture2D* depth = nullptr;
            ID3D11DepthStencilView* dsv = nullptr;
            ID3D11DepthStencilView* gameDsv = nullptr;   // NGVR's own view of the game's depth, written by the copies
            std::vector<std::pair<void*, void*>> views;  // each of the game's views met in a bind (held), and NGVR's for it (null: not one of the set)
        };
        Targets g_t;

        // Before the targets are made: the game's last full G-buffer bind in the left eye's stage, to make them after. Not owned.
        ID3D11RenderTargetView* g_seenRtv[8]{};
        UINT g_seenCount = 0;
        ID3D11DepthStencilView* g_seenDsv = nullptr;

        bool g_hooked = false;    // the draw and bind hooks were installed at the start (Stereo.cpp)
        bool g_inLeft = false;    // the left eye's G-buffer stage is running
        bool g_active = false;    // and drawing into NGVR's targets
        bool g_bound = false;     // NGVR's are bound now, in place of the game's
        bool g_rightOk = false;   // every draw so far was drawn again into the right half
        bool g_waiting = false;   // the left half is in the game's targets, the right half waits for the right eye
        bool g_ours = false;      // NGVR's own binds pass the hook as they are
        bool g_drewOurs = false;  // this frame's left eye drew into NGVR's targets
        bool g_strangers = false; // this frame's left eye bound a whole G-buffer set NGVR's weren't made after: the game's were remade
        Why g_why = kWhyCount;
        ID3D11RenderTargetView* g_askedRtv[8]{};   // what the game last asked to bind; not owned
        UINT g_askedCount = 0;
        ID3D11DepthStencilView* g_askedDsv = nullptr;

        // [Debug] iSinglePassCheck
        bool g_checking = false;
        int g_checkFrames = 0;
        std::vector<std::vector<std::uint8_t>> g_putIn;   // the game's targets as the right half was put in, then the depth
        std::size_t g_putInPitch = 0;
        std::vector<float> g_wouldWrite;

        // over 600 frames
        int g_frames = 0, g_onePass = 0, g_whyCount[kWhyCount]{};
        std::uint64_t g_replayed = 0;
        // main-thread time by the processor's clock (__rdtsc, a few cycles: QueryPerformanceCounter may be a system call under Wine),
        // scaled to milliseconds by QueryPerformanceCounter over the window: the left eye's G-buffer stage from its start to the copy
        // back's end, of it the replays and the copy back, and the right eye's skipped stage
        std::uint64_t g_tscStage = 0, g_tscReplay = 0, g_tscBack = 0, g_tscSkip = 0, g_tscStageStart = 0;
        std::uint64_t g_windowTsc = 0;
        LARGE_INTEGER g_windowQpc{};
        int g_timedFrames = 0;

        void Count(Why a_why) { if (a_why >= 0 && a_why < kWhyCount) ++g_whyCount[a_why]; }

        void LogWindow()
        {
            if (++g_frames < 600) return;
            std::string why;
            for (int i = 0; i < kWhyCount; ++i)
                if (g_whyCount[i]) why += std::format("{}{} {}", why.empty() ? "" : ", ", kWhyNames[i], g_whyCount[i]);
            REX::INFO("one pass: over {} frames, {} drew the G-buffer once for both eyes, {:.1f} draws a frame made again for the right eye; the right eye drew its own in {}{}{}",
                g_frames, g_onePass, static_cast<double>(g_replayed) / g_frames, g_frames - g_onePass, why.empty() ? "" : ": ", why);
            const std::uint64_t tsc = __rdtsc();
            LARGE_INTEGER qpc{}, freq{};
            QueryPerformanceCounter(&qpc);
            QueryPerformanceFrequency(&freq);
            if (g_windowTsc && g_timedFrames && qpc.QuadPart > g_windowQpc.QuadPart && freq.QuadPart) {
                const double ms = 1000.0 * static_cast<double>(qpc.QuadPart - g_windowQpc.QuadPart) / static_cast<double>(freq.QuadPart);
                const double perMs = static_cast<double>(tsc - g_windowTsc) / ms;   // processor clock ticks a millisecond
                const auto a = [&](std::uint64_t t) { return static_cast<double>(t) / perMs / g_timedFrames; };
                REX::INFO("one pass: main thread a frame over {} frames gone one pass: the left eye's G-buffer {:.3f} ms, of it the right eye's draws {:.3f} and the copy back {:.3f}; the right eye's put in {:.3f}",
                    g_timedFrames, a(g_tscStage), a(g_tscReplay), a(g_tscBack), a(g_tscSkip));
            }
            g_windowTsc = tsc;
            g_windowQpc = qpc;
            g_tscStage = g_tscReplay = g_tscBack = g_tscSkip = 0;
            g_timedFrames = 0;
            g_frames = g_onePass = 0;
            g_replayed = 0;
            for (auto& n : g_whyCount) n = 0;
        }

        bool Make(ID3D11DeviceContext* a_ctx, ID3D11RenderTargetView* const* a_rtv, UINT a_count, ID3D11DepthStencilView* a_dsv)
        {
            ID3D11Device* device = nullptr;
            a_ctx->GetDevice(&device);
            if (!device) return false;
            Targets t;
            std::string formats, why;
            bool ok = a_count >= 1 && a_count <= 8 && a_dsv;
            for (UINT i = 0; ok && i < a_count; ++i) {
                ID3D11Texture2D* tex = spcopy::TextureOf(a_rtv[i]);
                if (!tex) { ok = false; why = "a target isn't a texture"; break; }
                t.game[i] = tex;   // held from here
                D3D11_TEXTURE2D_DESC d{};
                tex->GetDesc(&d);
                D3D11_RENDER_TARGET_VIEW_DESC v{};
                a_rtv[i]->GetDesc(&v);
                if (v.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2D || v.Texture2D.MipSlice != 0 || d.SampleDesc.Count != 1 || d.ArraySize != 1) { ok = false; why = "a target isn't a plain 2D one"; break; }
                if (i > 0 && (d.Width != t.width || d.Height != t.height)) { ok = false; why = "the targets' sizes differ"; break; }
                t.texFormat[i] = d.Format;
                t.viewFormat[i] = v.Format;
                t.width = d.Width;
                t.height = d.Height;
                formats += std::format(" {}", static_cast<int>(d.Format));
                d.Width *= 2;
                d.MipLevels = 1; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_RENDER_TARGET; d.CPUAccessFlags = 0; d.MiscFlags = 0;
                if (FAILED(device->CreateTexture2D(&d, nullptr, &t.tex[i])) || FAILED(device->CreateRenderTargetView(t.tex[i], &v, &t.rtv[i]))) { ok = false; why = "a target couldn't be made"; break; }
                ++t.count;
            }
            if (ok) {
                ID3D11Texture2D* tex = spcopy::TextureOf(a_dsv);   // held as gameDepth
                D3D11_TEXTURE2D_DESC d{};
                if (tex) tex->GetDesc(&d);
                D3D11_DEPTH_STENCIL_VIEW_DESC v{};
                a_dsv->GetDesc(&v);
                t.gameDepth = tex;
                t.depthFormat = d.Format;
                if (!tex || d.Format != DXGI_FORMAT_R24G8_TYPELESS || v.ViewDimension != D3D11_DSV_DIMENSION_TEXTURE2D || d.SampleDesc.Count != 1 || d.Width != t.width || d.Height != t.height) {
                    ok = false;
                    why = std::format("the depth isn't a 24-bit one with stencil the targets' size (format {}, {}x{})", static_cast<int>(d.Format), d.Width, d.Height);
                } else {
                    v.Flags = 0;
                    v.Texture2D.MipSlice = 0;
                    ok = SUCCEEDED(device->CreateDepthStencilView(tex, &v, &t.gameDsv));
                    d.Width *= 2;
                    d.MipLevels = 1; d.ArraySize = 1; d.Usage = D3D11_USAGE_DEFAULT; d.CPUAccessFlags = 0; d.MiscFlags = 0;
                    d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;   // read by the copies
                    ok = ok && SUCCEEDED(device->CreateTexture2D(&d, nullptr, &t.depth)) && SUCCEEDED(device->CreateDepthStencilView(t.depth, &v, &t.dsv));
                    ok = ok && spcopy::CanCopyFrom(device, t.depth);
                    if (!ok) why = "the depth couldn't be made, or copied from";
                }
            }
            device->Release();
            if (!ok) {
                for (auto*& v : t.rtv) d3d::Drop(v);
                for (auto*& v : t.tex) d3d::Drop(v);
                for (auto*& v : t.game) d3d::Drop(v);
                d3d::Drop(t.gameDepth);
                d3d::Drop(t.dsv);
                d3d::Drop(t.depth);
                d3d::Drop(t.gameDsv);
                REX::ERROR("one pass: NGVR's G-buffer targets couldn't be made ({}): [Stereo] bSinglePass does nothing", why);
                g_t.failed = true;
                return false;
            }
            t.made = true;
            g_t = std::move(t);
            REX::INFO("one pass: NGVR's G-buffer targets made, like the game's {} ({}) at {}x{} with depth format {}, twice as wide", g_t.count, formats.substr(1), g_t.width,
                g_t.height, static_cast<int>(g_t.depthFormat));
            return true;
        }

        void Release()
        {
            for (auto& [game, ours] : g_t.views) static_cast<IUnknown*>(game)->Release();
            for (auto*& v : g_t.game) d3d::Drop(v);
            d3d::Drop(g_t.gameDepth);
            for (auto*& v : g_t.rtv) d3d::Drop(v);
            for (auto*& v : g_t.tex) d3d::Drop(v);
            d3d::Drop(g_t.dsv);
            d3d::Drop(g_t.depth);
            d3d::Drop(g_t.gameDsv);
            g_t = {};
        }

        // NGVR's view for one of the game's, or null when it isn't a view of one of the G-buffer's targets as they were made after.
        void* ViewFor(void* a_view, bool a_depth)
        {
            for (const auto& [game, ours] : g_t.views) if (game == a_view) return ours;
            void* ours = nullptr;
            ID3D11Texture2D* tex = spcopy::TextureOf(static_cast<ID3D11View*>(a_view));
            if (tex) tex->Release();
            if (a_depth) {
                D3D11_DEPTH_STENCIL_VIEW_DESC v{};
                static_cast<ID3D11DepthStencilView*>(a_view)->GetDesc(&v);
                if (tex && tex == g_t.gameDepth && v.ViewDimension == D3D11_DSV_DIMENSION_TEXTURE2D && v.Texture2D.MipSlice == 0) ours = g_t.dsv;
            } else {
                D3D11_RENDER_TARGET_VIEW_DESC v{};
                static_cast<ID3D11RenderTargetView*>(a_view)->GetDesc(&v);
                for (UINT i = 0; i < g_t.count; ++i)
                    if (tex && tex == g_t.game[i] && v.Format == g_t.viewFormat[i] && v.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2D && v.Texture2D.MipSlice == 0) ours = g_t.rtv[i];
            }
            static_cast<IUnknown*>(a_view)->AddRef();   // held: its address can't come back as another's
            g_t.views.emplace_back(a_view, ours);
            return ours;
        }

        // One half of NGVR's targets (from x a_fromX) into the game's: the colours by region, depth and stencil by draws.
        bool CopyHalf(ID3D11DeviceContext* a_ctx, UINT a_fromX)
        {
            const D3D11_BOX box{ a_fromX, 0, 0, a_fromX + g_t.width, g_t.height, 1 };
            for (UINT i = 0; i < g_t.count; ++i) a_ctx->CopySubresourceRegion(g_t.game[i], 0, 0, 0, 0, g_t.tex[i], 0, &box);
            return spcopy::CopyDepth(a_ctx, g_t.depth, g_t.gameDsv, static_cast<int>(a_fromX), 0, static_cast<int>(g_t.width), static_cast<int>(g_t.height),
                static_cast<unsigned>(GetSettings().singlePassStencilBits) & 0xFF);
        }

        void DrawAgain(ID3D11DeviceContext* a_ctx, const shaderswap::DrawArgs& a_args, const shaderswap::Originals& a_originals)
        {
            using shaderswap::DrawKind;
            switch (a_args.kind) {
            case DrawKind::Indexed:
                if (a_originals.drawIndexed) reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT)>(a_originals.drawIndexed)(a_ctx, a_args.count, a_args.start, a_args.base);
                break;
            case DrawKind::Plain:
                if (a_originals.draw) reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT)>(a_originals.draw)(a_ctx, a_args.count, a_args.start);
                break;
            case DrawKind::IndexedInstanced:
                if (a_originals.drawIndexedInstanced)
                    reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT)>(a_originals.drawIndexedInstanced)(a_ctx, a_args.count,
                        a_args.instances, a_args.start, a_args.base, a_args.startInstance);
                break;
            case DrawKind::Instanced:
                if (a_originals.drawInstanced)
                    reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT)>(a_originals.drawInstanced)(a_ctx, a_args.count, a_args.instances,
                        a_args.start, a_args.startInstance);
                break;
            }
        }

        // The game's G-buffer targets and depth read back, in its order (the depth last). Slow: check frames only.
        bool ReadGame(ID3D11DeviceContext* a_ctx, std::vector<std::vector<std::uint8_t>>& a_out, std::size_t& a_pitch)
        {
            ID3D11Device* device = nullptr;
            a_ctx->GetDevice(&device);
            if (!device) return false;
            a_out.assign(g_t.count + 1, {});
            bool ok = true;
            for (UINT i = 0; i <= g_t.count && ok; ++i) {
                auto* tex = static_cast<ID3D11Texture2D*>(i < g_t.count ? g_t.game[i] : g_t.gameDepth);
                const int bytes = spcopy::FormatBytes(i < g_t.count ? g_t.texFormat[i] : g_t.depthFormat);
                std::size_t pitch = 0;
                ok = bytes > 0 && spcopy::ReadBack(a_ctx, device, tex, bytes, a_out[i], pitch);
                if (i == g_t.count) a_pitch = pitch;
            }
            device->Release();
            return ok;
        }

        // [Debug] iSinglePassCheck: the right eye's G-buffer as one pass put it in, against its own drawn right after; and the block
        // written into buffer 12 against what the right eye's own last upload left.
        void LogCheck(const std::vector<std::vector<std::uint8_t>>& a_own, std::size_t a_depthPitch)
        {
            const int w = static_cast<int>(g_t.width), h = static_cast<int>(g_t.height);
            const auto& put = g_putIn;
            if (put.size() != a_own.size() || put.empty() || put.back().size() != a_own.back().size()) { REX::WARN("one pass: check {}: not read back", g_checkFrames); return; }
            const auto d = singlepass::CompareDepth(put.back().data(), a_depthPitch, a_own.back().data(), a_depthPitch, w, h, 0, 4, 0x00FFFFFF, 0x00FFFFFF, 16);
            const auto s = singlepass::CompareDepth(put.back().data(), a_depthPitch, a_own.back().data(), a_depthPitch, w, h, 0, 4, 0xFF000000, 0, 0);
            const double n = d.both ? static_cast<double>(d.both) : 1.0;
            std::string line = std::format("depth drawn in both {}, the same to the bit {:.3f}%, within 16 steps {:.3f}%, drawn by one pass only {}, by the eye only {}; stencil "
                                           "not 0 in both {} (the same {}), in one pass's only {}, the eye's only {}",
                d.both, 100.0 * d.equal / n, 100.0 * d.within / n, d.sideOnly, d.refOnly, s.both, s.equal, s.sideOnly, s.refOnly);
            for (UINT i = 0; i < g_t.count; ++i) {
                const int bytes = spcopy::FormatBytes(g_t.texFormat[i]);
                const std::size_t pitch = static_cast<std::size_t>(w) * bytes;
                const auto t = singlepass::CompareTarget(put[i].data(), pitch, a_own[i].data(), pitch, w, h, 0, bytes, spcopy::KindOf(g_t.texFormat[i]), d.same);
                const double m = t.compared ? static_cast<double>(t.compared) : 1.0;
                line += std::format("; target {} the same {:.3f}%, within rounding {:.3f}%, past 256 units {}", i, 100.0 * t.equal / m, 100.0 * t.within / m, t.buckets[3]);
            }
            REX::INFO("one pass: check {}: the right eye's G-buffer put in from one pass against its own drawn after: {}", g_checkFrames, line);
            const auto& own = shaderswap::GameBlockNow();
            std::string rows;
            const std::size_t count = std::min(own.size(), g_wouldWrite.size()) / 4;
            for (std::size_t row = 0; row < count; ++row) {
                float worst = 0;
                for (int c = 0; c < 4; ++c) worst = std::max(worst, std::abs(own[row * 4 + c] - g_wouldWrite[row * 4 + c]));
                if (worst > 1e-5f) rows += std::format(" {}:{:.3g}", row, worst);
            }
            REX::INFO("one pass: check {}: buffer 12 as one pass leaves it against the right eye's own last upload, {} rows: rows past 1e-5{}", g_checkFrames, count,
                rows.empty() ? ": none" : rows);
        }
    }

    void Hooked() { g_hooked = true; }

    void LeftBegin(ID3D11DeviceContext* a_ctx)
    {
        g_inLeft = g_hooked;   // without the hooks (turned on after the start) nothing's done
        g_active = g_bound = g_rightOk = g_drewOurs = g_strangers = false;
        if (!g_hooked) return;
        if (g_waiting) Count(kNotReached);   // last frame's right eye never came
        g_waiting = false;
        g_why = kWhyCount;
        LogWindow();
        if (!a_ctx || g_t.failed) return;
        if (!shaderswap::BlocksReady()) { g_why = kNoBlocks; return; }
        if (!g_t.made) { g_why = kNotMade; return; }
        g_active = g_rightOk = true;
        g_tscStageStart = __rdtsc();
        a_ctx->ClearDepthStencilView(g_t.dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
        // what's bound as the stage starts: the game's hook on its binds follows from here
        ID3D11RenderTargetView* rtv[8]{};
        ID3D11DepthStencilView* dsv = nullptr;
        a_ctx->OMGetRenderTargets(8, rtv, &dsv);
        UINT count = 0;
        for (UINT i = 0; i < 8; ++i) if (rtv[i]) count = i + 1;
        ID3D11RenderTargetView* out[8]{};
        ID3D11DepthStencilView* outDsv = nullptr;
        if (Substitute(a_ctx, count, rtv, dsv, out, &outDsv)) {
            g_ours = true;
            a_ctx->OMSetRenderTargets(count, out, outDsv);
            g_ours = false;
        }
        for (auto* v : rtv) if (v) v->Release();
        if (dsv) dsv->Release();
    }

    bool Substitute(ID3D11DeviceContext* a_ctx, unsigned a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv,
        ID3D11RenderTargetView** a_outRtvs, ID3D11DepthStencilView** a_outDsv)
    {
        if (g_ours || !g_inLeft || a_count > 8) return false;
        g_askedCount = a_count;
        for (UINT i = 0; i < 8; ++i) g_askedRtv[i] = i < a_count && a_rtvs ? a_rtvs[i] : nullptr;
        g_askedDsv = a_dsv;
        bool full = a_count >= 6 && a_dsv && a_rtvs;
        for (UINT i = 0; full && i < a_count; ++i) full = a_rtvs[i] != nullptr;
        if (full && (!g_t.made || !g_active)) {
            // a whole G-buffer set: what NGVR's targets are made (or remade) after
            g_seenCount = a_count;
            for (UINT i = 0; i < 8; ++i) g_seenRtv[i] = g_askedRtv[i];
            g_seenDsv = a_dsv;
        }
        if (!g_active) return false;
        UINT mine = 0, other = 0;
        for (UINT i = 0; i < 8; ++i) a_outRtvs[i] = nullptr;
        *a_outDsv = nullptr;
        for (UINT i = 0; i < a_count; ++i) {
            if (!a_rtvs || !a_rtvs[i]) continue;
            a_outRtvs[i] = static_cast<ID3D11RenderTargetView*>(ViewFor(a_rtvs[i], false));
            a_outRtvs[i] ? ++mine : ++other;
        }
        if (a_dsv) {
            *a_outDsv = static_cast<ID3D11DepthStencilView*>(ViewFor(a_dsv, true));
            *a_outDsv ? ++mine : ++other;
        }
        g_bound = mine && !other;
        if (!mine && full) {
            // a whole set none of which NGVR's were made after: the game's targets were made again (a new size). Noted, for NGVR's to
            // be made again after it at the stage's end.
            g_strangers = true;
            g_seenCount = a_count;
            for (UINT i = 0; i < 8; ++i) g_seenRtv[i] = g_askedRtv[i];
            g_seenDsv = a_dsv;
        }
        if (g_bound || !mine) return g_bound;   // all NGVR's, or other targets altogether (their draws are seen by AfterDraw)
        // Some of the G-buffer's targets with others: from here the left eye's stage goes on in the game's own, its draws so far put in
        // first; the right eye draws its own.
        g_ours = true;
        const bool copied = CopyHalf(a_ctx, 0);
        g_ours = false;
        if (!copied) REX::ERROR("one pass: the left eye's G-buffer couldn't be put back");
        g_active = g_rightOk = false;
        g_why = kOtherBind;
        return false;
    }

    bool Drawing() { return g_active; }

    void AfterDraw(ID3D11DeviceContext* a_ctx, const shaderswap::DrawArgs& a_args, const shaderswap::Originals& a_originals)
    {
        if (!g_active || !g_rightOk) return;
        if (!g_bound) { g_rightOk = false; g_why = kOtherDraw; return; }
        g_drewOurs = true;
        const std::uint64_t start = __rdtsc();
        struct Timed { std::uint64_t s; ~Timed() { g_tscReplay += __rdtsc() - s; } } timed{ start };
        ID3D11Buffer* game = shaderswap::GameBlockBuffer();
        ID3D11Buffer* bound = nullptr;
        a_ctx->VSGetConstantBuffers(12, 1, &bound);
        if (bound) bound->Release();
        if (bound != game) { g_rightOk = false; g_why = kOtherBlock; return; }
        D3D11_VIEWPORT vp[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{}, moved[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
        UINT viewports = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        a_ctx->RSGetViewports(&viewports, vp);
        D3D11_RECT rc[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{}, movedRc[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
        UINT rects = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        a_ctx->RSGetScissorRects(&rects, rc);
        const float dx = static_cast<float>(g_t.width);
        for (UINT i = 0; i < viewports; ++i) { moved[i] = vp[i]; moved[i].TopLeftX += dx; }
        for (UINT i = 0; i < rects; ++i) { movedRc[i] = rc[i]; movedRc[i].left += static_cast<LONG>(g_t.width); movedRc[i].right += static_cast<LONG>(g_t.width); }
        ID3D11Buffer* right = shaderswap::RightBlockBuffer();
        a_ctx->VSSetConstantBuffers(12, 1, &right);
        if (viewports) a_ctx->RSSetViewports(viewports, moved);
        if (rects) a_ctx->RSSetScissorRects(rects, movedRc);
        DrawAgain(a_ctx, a_args, a_originals);
        a_ctx->VSSetConstantBuffers(12, 1, &game);
        if (viewports) a_ctx->RSSetViewports(viewports, vp);
        if (rects) a_ctx->RSSetScissorRects(rects, rc);
        ++g_replayed;
    }

    void LeftEnd(ID3D11DeviceContext* a_ctx)
    {
        g_inLeft = false;
        if (!a_ctx) return;
        if (!g_active) {
            if (!g_t.made && !g_t.failed && g_seenCount) Make(a_ctx, g_seenRtv, g_seenCount, g_seenDsv);
            Count(g_why);
            return;
        }
        g_active = g_bound = false;
        gputimer::StageStamp(0, "sp.draws");
        const std::uint64_t backStart = __rdtsc();
        g_ours = true;
        a_ctx->OMSetRenderTargets(g_askedCount, g_askedRtv, g_askedDsv);   // what the game's state has bound
        // only what was drawn into NGVR's goes back: a frame whose draws all went to the game's own keeps them
        const bool copied = !g_drewOurs || CopyHalf(a_ctx, 0);
        g_ours = false;
        if (g_strangers) {
            REX::INFO("one pass: the game's G-buffer targets were made again; NGVR's are made again after them");
            Release();
            Make(a_ctx, g_seenRtv, g_seenCount, g_seenDsv);
            g_rightOk = false;
            g_why = kNotMade;
        }
        if (!copied) {
            REX::ERROR("one pass: the left eye's G-buffer couldn't be put back: [Stereo] bSinglePass stops");
            g_t.failed = true;
            g_rightOk = false;
            g_why = kCopy;
        }
        g_waiting = g_rightOk;
        if (!g_waiting) Count(g_why);
        const std::uint64_t end = __rdtsc();
        g_tscBack += end - backStart;
        g_tscStage += end - g_tscStageStart;
    }

    bool SkipRight(ID3D11DeviceContext* a_ctx)
    {
        if (!g_waiting || !a_ctx) return false;
        g_waiting = false;
        const std::uint64_t start = __rdtsc();
        const int check = GetSettings().singlePassCheck;
        const bool checkFrame = check == 1 && ++g_checkFrames % 600 == 300;
        g_ours = true;
        const bool copied = CopyHalf(a_ctx, g_t.width);
        g_ours = false;
        gputimer::StageStamp(1, "sp.in");
        if (!copied) { Count(kCopy); return false; }
        if (checkFrame) {
            // read back as put in; then the right eye's own G-buffer drawn from a cleared depth, as the game would, and read back at its end
            g_checking = ReadGame(a_ctx, g_putIn, g_putInPitch);
            g_wouldWrite = shaderswap::FinishRightBlocks(a_ctx, false, false);
            a_ctx->ClearDepthStencilView(g_t.gameDsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
            Count(kCheck);
            return false;
        }
        shaderswap::FinishRightBlocks(a_ctx, check != 2, true);   // 2: the control, the block not written
        ++g_onePass;
        g_tscSkip += __rdtsc() - start;
        ++g_timedFrames;
        return true;
    }

    void RightEnd(ID3D11DeviceContext* a_ctx)
    {
        if (!g_checking || !a_ctx) return;
        g_checking = false;
        std::vector<std::vector<std::uint8_t>> own;
        std::size_t pitch = 0;
        if (ReadGame(a_ctx, own, pitch) && pitch == g_putInPitch) LogCheck(own, pitch);
        else REX::WARN("one pass: check {}: the right eye's own G-buffer not read back", g_checkFrames);
        g_putIn.clear();
    }
}
