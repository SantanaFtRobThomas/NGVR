#include "RenderTargets.h"
#include "Config.h"
#include "Dlss.h"
#include "Headset.h"

#include <d3d11.h>
#include <dxgi.h>
#undef ERROR

namespace ngvr
{
    namespace
    {
        using RTM = RE::BSGraphics::RenderTargetManager;
        using CreateRT = void (*)(RTM*, RE::BSGraphics::RenderTargetID, const RE::BSGraphics::RenderTargetProperties*, RE::BSGraphics::RenderTargetCreationMode);
        using CreateDS = void (*)(RTM*, RE::BSGraphics::DepthStencilTargetID, const RE::BSGraphics::DepthStencilTargetCreationProperties*, RE::BSGraphics::RenderTargetCreationMode);
        CreateRT g_createRT = nullptr;
        CreateDS g_createDS = nullptr;
        std::vector<std::unique_ptr<REL::THook<void()>>> g_hooks;
        int g_logged = 0;

        // The size a window-sized target becomes. 0 = leave the engine alone.
        void EyeSize(std::uint32_t& a_w, std::uint32_t& a_h)
        {
            const auto& s = GetSettings();
            a_w = static_cast<std::uint32_t>(s.eyeWidth); a_h = static_cast<std::uint32_t>(s.eyeHeight);
            if ((a_w == 0 || a_h == 0) && GetHeadset()) GetHeadset()->RecommendedSize(a_w, a_h);
            if (a_w == 0 || a_h == 0) a_w = a_h = 0;
            if (s.renderScale > 0 && a_w) {
                a_w = static_cast<std::uint32_t>(a_w * s.renderScale + 0.5f);
                a_h = static_cast<std::uint32_t>(a_h * s.renderScale + 0.5f);
            }
        }

        // What the game renders: the eye's size, less whatever DLSS will add back. [DLSS] fRenderFractionMax's size, for the session: a
        // smaller share asked live is a corner of these.
        void RenderSize(std::uint32_t& a_w, std::uint32_t& a_h)
        {
            EyeSize(a_w, a_h);
            const float f = dlss::TargetShare();
            if (a_w && f != 1.0f) {
                a_w = std::max(1u, static_cast<std::uint32_t>(a_w * f + 0.5f));
                a_h = std::max(1u, static_cast<std::uint32_t>(a_h * f + 0.5f));
            }
        }

        // Window-sized targets, and their 1/2, 1/4 and 1/8 versions, follow the eye size; anything else is left alone.
        bool Scaled(std::uint32_t& a_w, std::uint32_t& a_h, const char* a_what, int a_id, bool a_uiUses = false)
        {
            std::uint32_t eyeW = 0, eyeH = 0;
            if (a_uiUses) EyeSize(eyeW, eyeH);
            else RenderSize(eyeW, eyeH);
            // The window fields hold the outer window (1286x752 for a 1280x720 game); the targets use the client size,
            // which the swap chain knows.
            auto* rd = RE::BSGraphics::GetRendererData();
            std::uint32_t winW = 0, winH = 0;
            if (auto* sc = rd ? reinterpret_cast<IDXGISwapChain*>(rd->renderWindow[0].swapChain) : nullptr) {
                DXGI_SWAP_CHAIN_DESC desc{};
                if (SUCCEEDED(sc->GetDesc(&desc))) { winW = desc.BufferDesc.Width; winH = desc.BufferDesc.Height; }
            }
            if (g_logged < 8) REX::INFO("targets: {} {}: {}x{} (window {}x{}, eye {}x{}, renderer data {:p})", a_what, a_id, a_w, a_h, winW, winH, eyeW, eyeH, static_cast<void*>(rd));
            if (!eyeW || !winW || !winH || !a_w || !a_h) { ++g_logged; return false; }
            for (std::uint32_t d : { 1u, 2u, 4u, 8u }) {
                if (a_w * d == winW && a_h * d == winH) {
                    const std::uint32_t nw = std::max(1u, eyeW / d), nh = std::max(1u, eyeH / d);
                    if (g_logged++ < 200) REX::INFO("targets: {} {}: {}x{} -> {}x{} (window {}x{}, eye {}x{})", a_what, a_id, a_w, a_h, nw, nh, winW, winH, eyeW, eyeH);
                    a_w = nw; a_h = nh;
                    return true;
                }
            }
            if (g_logged++ < 200) REX::DEBUG("targets: {} {}: {}x{} kept", a_what, a_id, a_w, a_h);
            return false;
        }

        // The UI binds the world's main depth target. A UI wider than its depth target gets black boxes over its widgets (see "The limit"
        // in HANDOFF.md), so with DLSS rendering the world below the eye's size the UI gets a depth target of its own, at the eye's size.
        // It sits in the main depth target's slot, as the engine has no way to name another, except while the world is rendering.
        RE::BSGraphics::DepthStencilTarget g_otherDepth{};   // whichever of the two isn't in the slot
        bool g_haveUiDepth = false;
        bool g_uiDepthInSlot = false;

        RE::BSGraphics::DepthStencilTarget* MainDepthSlot(RTM* a_manager)
        {
            auto* rd = RE::BSGraphics::GetRendererData();
            if (!rd || !a_manager) return nullptr;
            const auto platform = a_manager->GetDepthStencilTargetPlatformID(static_cast<std::size_t>(RE::BSGraphics::DepthStencilTargetID::kMain));
            return platform < std::size(rd->depthStencilTargets) ? &rd->depthStencilTargets[platform] : nullptr;
        }

        void MakeUiDepth(RTM* a_manager)
        {
            if (!GetSettings().uiOwnDepth || dlss::TargetShare() >= 1.0f) return;
            auto* rd = RE::BSGraphics::GetRendererData();
            auto* main = MainDepthSlot(a_manager);
            auto* device = rd ? reinterpret_cast<ID3D11Device*>(rd->device) : nullptr;
            if (!main || !device || !main->texture) { REX::WARN("targets: no main depth target to copy for the UI"); return; }
            std::uint32_t w = 0, h = 0;
            EyeSize(w, h);
            D3D11_TEXTURE2D_DESC d{};
            reinterpret_cast<ID3D11Texture2D*>(main->texture)->GetDesc(&d);
            d.Width = w; d.Height = h;
            ID3D11Texture2D* texture = nullptr;
            if (FAILED(device->CreateTexture2D(&d, nullptr, &texture))) { REX::ERROR("targets: can't make the UI's depth target"); return; }
            auto copyViews = [&](auto& a_from, auto& a_to) {
                for (std::size_t i = 0; i < std::size(a_from); ++i) {
                    a_to[i] = nullptr;
                    if (auto* view = reinterpret_cast<ID3D11DepthStencilView*>(a_from[i])) {
                        D3D11_DEPTH_STENCIL_VIEW_DESC desc{};
                        view->GetDesc(&desc);
                        ID3D11DepthStencilView* made = nullptr;
                        if (FAILED(device->CreateDepthStencilView(texture, &desc, &made))) REX::ERROR("targets: can't make a view of the UI's depth target");
                        a_to[i] = reinterpret_cast<std::remove_reference_t<decltype(a_to[i])>>(made);
                    }
                }
            };
            auto copyResourceView = [&](auto* a_from) -> ID3D11ShaderResourceView* {
                ID3D11ShaderResourceView* made = nullptr;
                if (auto* view = reinterpret_cast<ID3D11ShaderResourceView*>(a_from)) {
                    D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
                    view->GetDesc(&desc);
                    if (FAILED(device->CreateShaderResourceView(texture, &desc, &made))) REX::ERROR("targets: can't make a resource view of the UI's depth target");
                }
                return made;
            };
            g_otherDepth = *main;
            main->texture = reinterpret_cast<decltype(main->texture)>(texture);
            copyViews(g_otherDepth.dsView, main->dsView);
            copyViews(g_otherDepth.dsViewReadOnlyDepth, main->dsViewReadOnlyDepth);
            copyViews(g_otherDepth.dsViewReadOnlyStencil, main->dsViewReadOnlyStencil);
            copyViews(g_otherDepth.dsViewReadOnlyDepthStencil, main->dsViewReadOnlyDepthStencil);
            main->srViewDepth = reinterpret_cast<decltype(main->srViewDepth)>(copyResourceView(g_otherDepth.srViewDepth));
            main->srViewStencil = reinterpret_cast<decltype(main->srViewStencil)>(copyResourceView(g_otherDepth.srViewStencil));
            g_haveUiDepth = true;
            g_uiDepthInSlot = true;
            REX::INFO("targets: the UI has its own depth target, {}x{}; the world's is smaller", w, h);
        }

        // The main depth target's about to be made again: the world's put back in its slot for the game to replace, and the UI's own,
        // NGVR's to free, released (its texture and every view made of it), on either path, so neither it nor the old world's is kept.
        void DropUiDepth()
        {
            if (!g_haveUiDepth) return;
            UseWorldDepth(true);
            const auto release = [](auto*& a_p) { if (a_p) { reinterpret_cast<IUnknown*>(a_p)->Release(); a_p = nullptr; } };
            auto& d = g_otherDepth;
            for (auto* views : { &d.dsView, &d.dsViewReadOnlyDepth, &d.dsViewReadOnlyStencil, &d.dsViewReadOnlyDepthStencil })
                for (auto*& v : *views) release(v);
            release(d.srViewDepth);
            release(d.srViewStencil);
            release(d.texture);
            d = {};
            g_haveUiDepth = false;
            g_uiDepthInSlot = false;
            REX::WARN("targets: the main depth target is being made again: the UI's own depth target released, and made again with it if it's still wanted");
        }

        bool KeepWindowSize(int a_id)
        {
            for (int k : GetSettings().windowSizeTargets) if (k == a_id) return true;
            return false;
        }

        void HookedCreateRT(RTM* a_self, RE::BSGraphics::RenderTargetID a_id, const RE::BSGraphics::RenderTargetProperties* a_props, RE::BSGraphics::RenderTargetCreationMode a_mode)
        {
            if (a_props && GetSettings().eyeSizedTargets && !KeepWindowSize(static_cast<int>(a_id))) {
                auto p = *a_props;
                const auto& uiTargets = GetSettings().uiEyeSizeTargets;
                const bool uiUses = std::find(uiTargets.begin(), uiTargets.end(), static_cast<int>(a_id)) != uiTargets.end();
                if (Scaled(p.width, p.height, "render target", static_cast<int>(a_id), uiUses)) { g_createRT(a_self, a_id, &p, a_mode); return; }
            }
            g_createRT(a_self, a_id, a_props, a_mode);
        }

        void HookedCreateDS(RTM* a_self, RE::BSGraphics::DepthStencilTargetID a_id, const RE::BSGraphics::DepthStencilTargetCreationProperties* a_props, RE::BSGraphics::RenderTargetCreationMode a_mode)
        {
            const auto& keep = GetSettings().windowSizeDepthTargets;
            if (a_id == RE::BSGraphics::DepthStencilTargetID::kMain) DropUiDepth();
            if (a_props && GetSettings().eyeSizedTargets && std::find(keep.begin(), keep.end(), static_cast<int>(a_id)) == keep.end()) {
                auto p = *a_props;
                if (Scaled(p.properties.width, p.properties.height, "depth target", static_cast<int>(a_id))) {
                    g_createDS(a_self, a_id, &p, a_mode);
                    if (a_id == RE::BSGraphics::DepthStencilTargetID::kMain) MakeUiDepth(a_self);
                    return;
                }
            }
            g_createDS(a_self, a_id, a_props, a_mode);
        }

        // Every `call rel32` in .text whose target is a_function gets redirected to a_thunk.
        template <class Fn>
        int HookCallers(std::uintptr_t a_function, Fn* a_thunk, const char* a_name)
        {
            const auto mod = REX::FModule::GetExecutingModule();
            const auto text = mod.GetSection(".text");
            const auto* bytes = reinterpret_cast<const std::uint8_t*>(text.GetAddress());
            const auto size = text.GetSize();
            int n = 0;
            for (std::size_t i = 0; i + 5 <= size; ++i) {
                if (bytes[i] != 0xE8) continue;
                std::int32_t rel; std::memcpy(&rel, bytes + i + 1, 4);
                const auto site = text.GetAddress() + i;
                if (site + 5 + rel != a_function) continue;
                auto hook = std::make_unique<REL::THook<void()>>(a_name, REL::Offset{ site - mod.GetBaseAddress() }, 0, reinterpret_cast<void (*)()>(a_thunk));
                hook->Init();
                if (hook->Enable()) { g_hooks.push_back(std::move(hook)); ++n; }
                i += 4;
            }
            return n;
        }
    }

    void EyeTargetSize(std::uint32_t& a_w, std::uint32_t& a_h)
    {
        a_w = a_h = 0;
        if (GetSettings().eyeSizedTargets) RenderSize(a_w, a_h);
    }

    void UseWorldDepth(bool a_world)
    {
        if (!g_haveUiDepth || g_uiDepthInSlot != a_world) return;
        auto* slot = MainDepthSlot(RTM::GetSingleton());
        if (!slot) return;
        std::swap(*slot, g_otherDepth);
        g_uiDepthInSlot = !a_world;
    }

    bool HaveUiDepth() { return g_haveUiDepth; }

    ID3D11DepthStencilView* UiDepthViewFor(ID3D11DepthStencilView* a_world)
    {
        if (!g_haveUiDepth || g_uiDepthInSlot || !a_world) return nullptr;
        auto* slot = MainDepthSlot(RTM::GetSingleton());
        if (!slot) return nullptr;
        const auto find = [&](const auto& a_in, const auto& a_out) -> ID3D11DepthStencilView* {
            for (std::size_t i = 0; i < std::size(a_in); ++i)
                if (reinterpret_cast<ID3D11DepthStencilView*>(a_in[i]) == a_world) return reinterpret_cast<ID3D11DepthStencilView*>(a_out[i]);
            return nullptr;
        };
        if (auto* v = find(slot->dsView, g_otherDepth.dsView)) return v;
        if (auto* v = find(slot->dsViewReadOnlyDepth, g_otherDepth.dsViewReadOnlyDepth)) return v;
        if (auto* v = find(slot->dsViewReadOnlyStencil, g_otherDepth.dsViewReadOnlyStencil)) return v;
        return find(slot->dsViewReadOnlyDepthStencil, g_otherDepth.dsViewReadOnlyDepthStencil);
    }

    void EyeOutputSize(std::uint32_t& a_w, std::uint32_t& a_h)
    {
        a_w = a_h = 0;
        if (GetSettings().eyeSizedTargets) EyeSize(a_w, a_h);
    }

    bool InstallRenderTargetHooks()
    {
        if (!GetSettings().eyeSizedTargets) { REX::INFO("targets: [Stereo] bEyeSizedTargets=0, the engine's sizes stay"); return false; }
        const auto rt = REL::Relocation<std::uintptr_t>{ RE::ID::BSGraphics::RenderTargetManager::CreateRenderTarget }.address();
        const auto ds = REL::Relocation<std::uintptr_t>{ RE::ID::BSGraphics::RenderTargetManager::CreateDepthStencilTarget }.address();
        g_createRT = reinterpret_cast<CreateRT>(rt);
        g_createDS = reinterpret_cast<CreateDS>(ds);
        const int a = HookCallers(rt, &HookedCreateRT, "CreateRenderTarget caller");
        const int b = HookCallers(ds, &HookedCreateDS, "CreateDepthStencilTarget caller");
        REX::INFO("targets: hooked {} CreateRenderTarget and {} CreateDepthStencilTarget call sites", a, b);
        return a > 0;
    }
}
