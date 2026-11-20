#include "HintImages.h"

#include <d3d11.h>

#include <cstring>
#include <format>
#include <utility>
#include <vector>

namespace ngvr::hintimages
{
    namespace
    {
        // BSScaleformImageLoader's add (Fallout4.exe 0x141c9b9c0, reached from the menus' BSScaleformExternalTexture setters
        // 0x141b1de60, 0x141b1def0, 0x141b1df40 through BSScaleformManager +0x28): the image's name is its NiTexture's (+0x10, through
        // 0x141b1df90), CRC'd into the loader's map; the picture is the NiTexture's renderer texture's (+0x38) shader view, whose
        // resource and size it reads (0x141820b40, 0x14181c3a0) and hands to Scaleform's texture manager. Its prologue, to know it.
        constexpr std::uintptr_t kAddImage = 0x1c9b9c0;
        constexpr std::uint8_t   kAddPrologue[]{ 0x40, 0x55, 0x56, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8B, 0xEC };

        // BSScaleformExternalTexture's layout (CommonLibF4's), the NiTexture a plain pointer: these are never given back, so its count
        // never falls to 0 and its vtable is never called for the delete.
        struct External
        {
            void*              texture;        // 00 NiTexture*
            std::uint32_t      renderTarget;   // 08
            RE::BSFixedString  path;           // 10
        };
        static_assert(sizeof(External) == 0x18);

        // The parts of an NiTexture the loader reads: its count (+8), name (+0x10), renderer texture (+0x38); 0x48 in all.
        struct alignas(8) FakeNiTexture
        {
            std::uintptr_t     vtable;        // 00 NiTexture's own, for anything that looks
            std::uint32_t      refCount;      // 08
            std::uint32_t      pad0C;
            RE::BSFixedString  name;          // 10
            std::uint32_t      flags;         // 18
            std::uint32_t      pad1C;
            void*              prev;          // 20
            void*              next;          // 28
            void*              stream;        // 30
            void*              renderer;      // 38 BSGraphics::Texture*
            std::uint64_t      degrade;       // 40
        };
        static_assert(sizeof(FakeNiTexture) == 0x48 && offsetof(FakeNiTexture, name) == 0x10 && offsetof(FakeNiTexture, renderer) == 0x38);

        enum class Made { kThere, kNotYet, kNever };
        Made g_state = Made::kNotYet;

        std::string ImageName(glyphs::Glyph a_g) { return std::format("NGVR_Glyph_{}", glyphs::Name(a_g)); }

        Made Make()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("hint images: the game's image loader is only known for 1.11.240: the hints keep the game's glyphs");
                return Made::kNever;
            }
            const auto add = REL::Offset{ kAddImage }.address();
            if (std::memcmp(reinterpret_cast<const void*>(add), kAddPrologue, sizeof kAddPrologue) != 0) {
                REX::WARN("hint images: the image loader's add at {:#x} isn't as known: the hints keep the game's glyphs", add);
                return Made::kNever;
            }
            auto* manager = RE::BSScaleformManager::GetSingleton();
            auto* loader = manager ? manager->imageLoader.get() : nullptr;
            auto* rd = RE::BSGraphics::GetRendererData();
            auto* device = rd ? reinterpret_cast<ID3D11Device*>(rd->device) : nullptr;
            if (!loader || !device) {   // asked again on a later frame
                static bool s_said = false;
                if (!std::exchange(s_said, true)) REX::INFO("hint images: no {} yet: the hints keep the game's glyphs till there is", !loader ? "Scaleform image loader" : "renderer");
                return Made::kNotYet;
            }
            using AddFn = bool (*)(void*, External*);
            const auto addImage = reinterpret_cast<AddFn>(add);
            std::vector<std::uint8_t> mips(glyphs::kMipBytes);
            int made = 0;
            for (unsigned i = 1; i < static_cast<unsigned>(glyphs::Glyph::Count); ++i) {
                const auto g = static_cast<glyphs::Glyph>(i);
                glyphs::PaintMips(g, mips.data());
                D3D11_TEXTURE2D_DESC d{};
                d.Width = d.Height = glyphs::kPixels;
                d.MipLevels = glyphs::kMipLevels;
                d.ArraySize = 1;
                d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                d.SampleDesc = { 1, 0 };
                d.Usage = D3D11_USAGE_IMMUTABLE;
                d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                D3D11_SUBRESOURCE_DATA init[glyphs::kMipLevels]{};
                std::size_t at = 0;
                for (unsigned l = 0, w = glyphs::kPixels; l < glyphs::kMipLevels; ++l, w /= 2) {
                    init[l] = { mips.data() + at, w * 4, 0 };
                    at += static_cast<std::size_t>(w) * w * 4;
                }
                ID3D11Texture2D* tex = nullptr;
                ID3D11ShaderResourceView* view = nullptr;
                if (FAILED(device->CreateTexture2D(&d, init, &tex)) || !tex || FAILED(device->CreateShaderResourceView(tex, nullptr, &view)) || !view) {
                    if (tex) tex->Release();
                    REX::WARN("hint images: glyph {}'s texture couldn't be made", glyphs::Name(g));
                    continue;
                }
                // Kept for the session: the renderer's texture (srView +0, texture +8; CommonLibF4's BSGraphics::Texture, 0x40), the
                // NiTexture naming it, and the external texture handed over.
                auto* renderer = new RE::BSGraphics::Texture{};
                renderer->srView = reinterpret_cast<REX::W32::ID3D11ShaderResourceView*>(view);
                renderer->texture = reinterpret_cast<REX::W32::ID3D11Texture2D*>(tex);
                auto* ni = new FakeNiTexture{};
                ni->vtable = REL::Relocation<std::uintptr_t>{ RE::VTABLE::NiTexture[0] }.address();
                ni->refCount = 1;
                ni->name = RE::BSFixedString(ImageName(g).c_str());
                ni->renderer = renderer;
                auto* external = new External{ ni, 0, RE::BSFixedString(ImageName(g).c_str()) };
                if (addImage(loader, external)) ++made;
                else REX::WARN("hint images: the loader didn't take glyph {}", glyphs::Name(g));
            }
            REX::INFO("hint images: {} of {} glyphs handed to the game's image loader, as {} and the rest ([Prompts] bNvvrGlyphs)", made,
                static_cast<unsigned>(glyphs::Glyph::Count) - 1, Url(glyphs::Glyph::A));
            return made == static_cast<int>(glyphs::Glyph::Count) - 1 ? Made::kThere : Made::kNever;
        }
    }

    bool Ready()
    {
        if (g_state == Made::kNotYet) g_state = Make();
        return g_state == Made::kThere;
    }

    std::string Url(glyphs::Glyph a_g) { return "img://" + ImageName(a_g); }
}
