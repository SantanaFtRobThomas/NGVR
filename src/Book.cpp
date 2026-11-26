#include "Book.h"
#include "BoneTree.h"
#include "Camera.h"
#include "Config.h"
#include "Forever.h"
#include "HandLogic.h"
#include "ShapeLogic.h"

#include <atomic>
#include <chrono>
#include <d3d11.h>
#include <cstring>
#include <format>
#include <mutex>

namespace ngvr::book
{
    namespace
    {
        constexpr std::ptrdiff_t kModel = 0x118;   // BookMenu's model, an NiAVObject (0x141034b50 sets it, the destructor 0x141033085 lets it go)

        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        REL::THookVFT<void(RE::IMenu*, float, std::uint64_t)>* g_advance = nullptr;
        std::atomic<std::int64_t>     g_lastAdvance{ 0 };
        RE::NiPointer<RE::NiAVObject> g_copy, g_from;   // the copy in the world and the menu's own it follows
        RE::NiPointer<RE::NiNode>     g_parent;
        hands::Xform                  g_place;          // the copy's root in the world, set as the menu opened
        bool                          g_placed = false;
        bool                          g_clearedBG = false, g_clearedPause = false;
        bool                          g_logged = false;
        std::int64_t                  g_madeAt = 0;
        std::atomic<bool>             g_shown{ false };
        std::atomic<bool>             g_failed{ false };   // the world's cull never reached the copy: the menu's own back
        // [Book] bNoteOnPanel: a note's text is the menu's movie, which its renderer (Interface3D, "BookMenu", made at 0x141034d1a)
        // draws into render target 19 (1024 square, in the right eye's pass only, nta7's bind trace) and onto the model's page ("Base Page1:0", matched as
        // "Base Page1" at 0x141034d74) only where it draws the model itself, into each eye's picture: the copy in the world was blank
        // paper (cbn1). Pointing the renderer at the copy instead (mode 1 with the copy as its world root, as a terminal's monitor
        // has it) drew no page at all, even at the terminal's offscreen size 0 (cbn5, cbo1, cbo6). The menu's own model with the world
        // drawn behind it had the text in the right eye only (cbo8; nor with target 64 kept, cbp2, or bInterfaceLayersOnce 0, cbp1).
        // So a note is left to the game: its frozen picture on the panel, the text in both eyes (cbn4). A magazine has the page too
        // (cbq2, a comic in BookMenu), but its cover is the model's own and the copy shows it (zbk2): told apart by its featured item
        // message, which all 120 of Fallout4.esm's magazines have and none of its 207 other books.
        std::atomic<bool>             g_noteChecked{ false };
        bool                          g_note = false;
        // [Book] bNoteText: the note's copy in the world too, and its text, the menu's movie, laid on the copy's page in each eye, as FO4VR
        // shows a note's text on a panel in the world (its BookMenu at fBookMenuX, Y and Z:VRUI over WSBookMenuModel). The page's corners
        // in its own shape's space, read once from its points and texture coordinates, and the part of the texture it spans; then each
        // update its corners in the world, for the Present thread.
        bool                          g_pageRead = false, g_pageOk = false;
        math::Vec3                    g_pageLocal[4];
        float                         g_pageUv[4]{};
        RE::NiPointer<RE::NiAVObject> g_copyPage;
        std::mutex                    g_quadMutex;
        bool                          g_quadOn = false;
        math::Vec3                    g_quad[4];
        std::atomic<bool>             g_noteText{ false };
        // [Book] bNoteOnUi: the note on the panel. The page's texture (the paper), held while it's up; its shape's width over its height.
        std::atomic<bool>             g_ui{ false };
        bool                          g_uiFrozen = false;
        ID3D11Texture2D*              g_paper = nullptr;   // under g_quadMutex
        float                         g_pageAspect = 0;

        // The page's four corners as its texture has them: the points nearest the corners of the span of its texture coordinates.
        bool ReadPage(RE::NiAVObject* a_page)
        {
            auto* const shape = a_page ? a_page->IsTriShape() : nullptr;
            if (!shape || shape->skinInstance) return false;
            auto* const rd = static_cast<RE::BSGraphics::TriShape*>(shape->rendererData);
            auto* const vb = rd ? rd->vertexBuffer : nullptr;
            const auto layout = shape::LayoutOf(shape->vertexDesc.desc);
            const std::uint32_t count = shape->numVertices;
            if (!vb || !vb->data || vb->invalidCpuData || !layout.hasUv || count < 3 || static_cast<std::size_t>(count) * layout.stride > vb->dataSize) return false;
            const auto* const data = static_cast<const std::uint8_t*>(vb->data);
            float u0 = 1e9f, v0 = 1e9f, u1 = -1e9f, v1 = -1e9f;
            for (std::uint32_t i = 0; i < count; ++i) {
                float u = 0, v = 0;
                shape::UvAt(data, layout, i, u, v);
                u0 = std::min(u0, u); u1 = std::max(u1, u); v0 = std::min(v0, v); v1 = std::max(v1, v);
            }
            if (!(u1 > u0 && v1 > v0)) return false;
            const float want[4][2]{ { u0, v0 }, { u1, v0 }, { u0, v1 }, { u1, v1 } };
            for (int c = 0; c < 4; ++c) {
                float best = 1e9f;
                for (std::uint32_t i = 0; i < count; ++i) {
                    float u = 0, v = 0;
                    shape::UvAt(data, layout, i, u, v);
                    const float d = (u - want[c][0]) * (u - want[c][0]) + (v - want[c][1]) * (v - want[c][1]);
                    if (d < best) { best = d; g_pageLocal[c] = shape::PositionAt(data, layout, i); }
                }
            }
            g_pageUv[0] = u0; g_pageUv[1] = v0; g_pageUv[2] = u1; g_pageUv[3] = v1;
            REX::INFO("book: the note's page '{}': {} points, its texture's ({:.3f} {:.3f}) to ({:.3f} {:.3f}), corners ({:.1f} {:.1f} {:.1f}) ({:.1f} {:.1f} {:.1f}) "
                      "({:.1f} {:.1f} {:.1f}) ({:.1f} {:.1f} {:.1f}) ([Book] bNoteText)", a_page->name.c_str(), count, u0, v0, u1, v1, g_pageLocal[0].x, g_pageLocal[0].y,
                g_pageLocal[0].z, g_pageLocal[1].x, g_pageLocal[1].y, g_pageLocal[1].z, g_pageLocal[2].x, g_pageLocal[2].y, g_pageLocal[2].z, g_pageLocal[3].x,
                g_pageLocal[3].y, g_pageLocal[3].z);
            return true;
        }

        void NoteQuadOff()
        {
            g_noteText = false;
            std::scoped_lock l(g_quadMutex);
            g_quadOn = false;
        }

        // The book BookMenu shows: its menu's setup reads its art at +0x188 (0x141034b94) and its text offsets at +0x180 (0x141034dd4).
        const RE::TESObjectBOOK* MenuBook()
        {
            return *reinterpret_cast<RE::TESObjectBOOK* const*>(REL::Offset{ 0x3312578 }.address());
        }

        // The first shape under a_root whose name starts with a_prefix, any case: as the renderer's visitor matches its screen shape
        // (0x140a3be99, a compare of the prefix's length). The note's isn't named "Base Page1" itself (cbn8: no such object).
        RE::NiAVObject* FindPage(RE::NiAVObject* a_root, const RE::BSFixedString& a_prefix)
        {
            if (!a_root || a_prefix.empty()) return nullptr;
            if (a_root->IsGeometry() && a_root->name.c_str() && _strnicmp(a_root->name.c_str(), a_prefix.c_str(), a_prefix.length()) == 0) return a_root;
            if (auto* const n = a_root->IsNode())
                for (auto& c : n->children)
                    if (auto* const f = FindPage(c.get(), a_prefix)) return f;
            return nullptr;
        }

        RE::Interface3D::Renderer* BookRenderer()
        {
            static const RE::BSFixedString& name = Forever<RE::BSFixedString>("BookMenu");
            return RE::Interface3D::Renderer::GetByName(name);
        }

        // The menu's tree's transforms and hidden flags onto the copy's, node for node (the copy is its clone), and the fade nodes' fades:
        // as [Lockpick] bWorld's copies, which the world never brought up from fade 0 otherwise. Not the roots' hidden flags.
        void Match(const RE::NiAVObject* a_from, RE::NiAVObject* a_to, bool a_root = false)
        {
            if (!a_from || !a_to) return;
            if (!a_root) a_to->local = a_from->local;
            if (!a_root && a_to->GetAppCulled() != a_from->GetAppCulled()) a_to->SetAppCulled(a_from->GetAppCulled());
            if (auto* const ff = const_cast<RE::NiAVObject*>(a_from)->IsFadeNode()) {
                if (auto* const tf = a_to->IsFadeNode()) {
                    tf->currentFade = ff->currentFade;
                    tf->currentDecalFade = ff->currentDecalFade;
                }
            }
            const auto* const f = const_cast<RE::NiAVObject*>(a_from)->IsNode();
            auto* const t = a_to->IsNode();
            if (!f || !t) return;
            const auto n = std::min(f->children.size(), t->children.size());
            for (decltype(f->children.size()) i = 0; i < n; ++i) Match(f->children[i].get(), t->children[i].get());
        }

        void PutBack()
        {
            if (g_copy && g_parent) g_parent->DetachChild(g_copy.get());
            g_copy.reset();
            if (g_from && g_from->GetAppCulled()) g_from->SetAppCulled(false);
            g_from.reset();
        }

        void Drop(const char* a_why)
        {
            PutBack();
            g_parent.reset();
            g_placed = g_logged = false;
            g_failed = false;
            g_clearedBG = g_clearedPause = false;
            g_noteChecked = g_note = false;
            g_pageRead = g_pageOk = false;
            g_copyPage.reset();
            NoteQuadOff();
            g_uiFrozen = false;
            if (g_ui.exchange(false)) REX::INFO("book: the note off the panel: {} ([Book] bNoteOnUi)", a_why);
            {
                std::scoped_lock l(g_quadMutex);
                if (g_paper) g_paper->Release();
                g_paper = nullptr;
            }
            if (g_shown.exchange(false)) REX::INFO("book: the book in the world taken away: {} ([Book] bWorld)", a_why);
        }

        // Where FO4VR puts its book: fWorldAhead ahead of the eyes along where they face (level) and fWorldDown below them, facing them
        // as the menu has it face its own camera (the UI scene's +y away and +z up, as the lockpick's scene: lkx9), at fWorldScale.
        void Place()
        {
            const auto& s = GetSettings();
            auto* const cam = RE::PlayerCamera::GetSingleton();
            auto* const root = cam ? cam->cameraRoot.get() : nullptr;
            if (!root) return;
            float h = ngvr::PlayHeading();
            if (const Frame frame = GetLatestFrame(); frame.head.valid) {
                math::Mat3 hmd;
                std::memcpy(hmd.m, frame.head.rot, sizeof hmd.m);
                h = math::WrapPi(h + math::WrapPi(math::TrackingYaw(hmd) - PlayYaw()));
            }
            const math::Vec3 forward{ std::sin(h), std::cos(h), 0 }, right{ std::cos(h), -std::sin(h), 0 }, up{ 0, 0, 1 };
            const math::Vec3 eyes{ root->world.translate.x, root->world.translate.y, root->world.translate.z };
            g_place.r = math::Mul(math::FromColumns(right, forward, up), hands::FromEulerDegrees(s.bookWorldTurn[0], s.bookWorldTurn[1], s.bookWorldTurn[2]));
            g_place.t = math::Add(eyes, math::Add(math::Scale(forward, s.bookWorldAhead), math::Scale(up, -s.bookWorldDown)));
            g_place.s = s.bookWorldScale;
            g_placed = true;
            REX::INFO("book: the book in the world at ({:.1f} {:.1f} {:.1f}), {:.1f} units ahead of the eyes at ({:.1f} {:.1f} {:.1f}) heading {:.1f} and {:.1f} below, "
                      "scale {:.2f} ([Book] bWorld)", g_place.t.x, g_place.t.y, g_place.t.z, s.bookWorldAhead, eyes.x, eyes.y, eyes.z, math::Deg(h), s.bookWorldDown,
                s.bookWorldScale);
        }

        void SetFreeze(RE::IMenu* a_menu, bool a_off)
        {
            auto* const ui = RE::UI::GetSingleton();
            if (!ui) return;
            const auto before = a_menu->menuFlags.underlying();
            if (a_off) {
                if (a_menu->menuFlags.all(RE::UI_MENU_FLAGS::kFreezeFrameBackground) && ui->freezeFrameMenuBG > 0) {
                    a_menu->menuFlags.reset(RE::UI_MENU_FLAGS::kFreezeFrameBackground);
                    --ui->freezeFrameMenuBG;
                    g_clearedBG = true;
                }
                if (a_menu->menuFlags.all(RE::UI_MENU_FLAGS::kFreezeFramePause) && ui->freezeFramePause > 0) {
                    a_menu->menuFlags.reset(RE::UI_MENU_FLAGS::kFreezeFramePause);
                    --ui->freezeFramePause;
                    g_clearedPause = true;
                }
            } else {
                if (g_clearedBG) { a_menu->menuFlags.set(RE::UI_MENU_FLAGS::kFreezeFrameBackground); ++ui->freezeFrameMenuBG; }
                if (g_clearedPause) { a_menu->menuFlags.set(RE::UI_MENU_FLAGS::kFreezeFramePause); ++ui->freezeFramePause; }
                g_clearedBG = g_clearedPause = false;
            }
            REX::INFO("book: the menu's flags {:#x} now {:#x}: {} (the UI's freeze counts now {} and {}) ([Book] bWorld)", static_cast<std::uint32_t>(before),
                static_cast<std::uint32_t>(a_menu->menuFlags.underlying()), a_off ? "the world drawn behind it" : "its frozen picture back", ui->freezeFrameMenuBG,
                ui->freezeFramePause);
        }

        // The texture a shape's material draws as its colour: its lighting shader's diffuse, as the terminal's glass has it (Terminal.cpp).
        ID3D11Texture2D* PaperOf(RE::NiAVObject* a_page, std::string& a_said)
        {
            auto* const geometry = a_page ? a_page->IsGeometry() : nullptr;
            auto* const property = geometry ? geometry->properties[1].get() : nullptr;
            auto* const lighting = property ? netimmerse_cast<RE::BSLightingShaderProperty*>(property) : nullptr;
            auto* const material = lighting ? static_cast<RE::BSLightingShaderMaterialBase*>(lighting->material) : nullptr;
            auto* const texture = material ? material->diffuseTexture.get() : nullptr;
            auto* const renderer = texture ? texture->rendererTexture : nullptr;
            auto* const tex = renderer ? reinterpret_cast<ID3D11Texture2D*>(renderer->texture) : nullptr;
            if (!tex) {
                a_said = !property ? "no shader" : !lighting ? "not a lighting shader" : !material ? "no material" : !texture ? "no diffuse texture" : "a texture not loaded";
                return nullptr;
            }
            D3D11_TEXTURE2D_DESC d{};
            tex->GetDesc(&d);
            a_said = std::format("'{}', {}x{} format {} with {} mip level(s)", texture->name.c_str(), d.Width, d.Height, static_cast<int>(d.Format), d.MipLevels);
            return tex;
        }

        // [Book] bNoteOnUi: a note on the panel. The world drawn behind the menu and its model hidden, as with bNoteText, but no copy in
        // the world: the page's texture and its text drawn on the panel by Stereo.cpp's PipboyScreen. A page that can't be read leaves
        // the note to the game.
        void NoteOnUiTick(RE::IMenu* a_menu, RE::NiAVObject* a_model)
        {
            if (!g_pageRead) {
                g_pageRead = true;
                auto* const r = BookRenderer();
                auto* const page = r ? FindPage(a_model, r->screenGeomName) : nullptr;
                g_pageOk = page && ReadPage(page);
                if (!g_pageOk) {
                    REX::WARN("book: the note's page couldn't be read: the note is left to the game ([Book] bNoteOnUi)");
                    return;
                }
                const float w = math::Length(math::Sub(g_pageLocal[1], g_pageLocal[0])), h = math::Length(math::Sub(g_pageLocal[2], g_pageLocal[0]));
                std::string said;
                ID3D11Texture2D* const paper = PaperOf(page, said);
                {
                    std::scoped_lock l(g_quadMutex);
                    if (g_paper) g_paper->Release();
                    g_paper = paper;
                    if (g_paper) g_paper->AddRef();
                    g_pageAspect = h > 0 ? w / h : 0.7f;
                }
                REX::INFO("book: the note on the panel, {:.1f} by {:.1f} units, its paper {} ([Book] bNoteOnUi)", w, h, paper ? said : "not found (" + said + "): its text alone");
            }
            if (!g_pageOk) return;
            if (!g_uiFrozen) {
                g_uiFrozen = true;
                SetFreeze(a_menu, true);
            }
            if (!a_model->GetAppCulled()) a_model->SetAppCulled(true);
            g_noteText = true;   // the text kept from target 19 (Stereo.cpp's BookTextBind)
            g_ui = true;
        }

        void AfterAdvance(RE::IMenu* a_menu)
        {
            const auto& s = GetSettings();
            if (!s.bookWorld || !a_menu) return;
            auto* const model = *reinterpret_cast<RE::NiAVObject**>(reinterpret_cast<std::byte*>(a_menu) + kModel);
            if (!model) return;   // not made yet
            if (g_failed) {
                if (g_copy) {
                    PutBack();
                    SetFreeze(a_menu, false);
                }
                return;
            }
            if ((s.bookNoteOnPanel || s.bookNoteText || s.bookNoteOnUi) && !g_noteChecked) {
                g_noteChecked = true;
                auto* const r = BookRenderer();
                auto* const page = r ? FindPage(model, r->screenGeomName) : nullptr;
                const auto* const book = MenuBook();
                const bool featured = book && book->featuredItemMessage;
                g_note = page && !featured;
                REX::INFO("book: {:08X} has {} and {} featured item message: {} ([Book] bNoteOnPanel)", book ? book->GetFormID() : 0,
                    page ? std::format("the menu's page '{}'", page->name.c_str()) : std::string("no page"), featured ? "a" : "no",
                    !g_note ? "copied into the world" : s.bookNoteOnUi ? "a note, on the panel ([Book] bNoteOnUi)" :
                    s.bookNoteText ? "a note, copied into the world with its text laid on its page ([Book] bNoteText)" :
                    "a note, left to the game, its picture on the panel, where its text is drawn in both eyes");
            }
            if (g_note && s.bookNoteOnUi) {   // on the panel, or left to the game if its page can't be read
                NoteOnUiTick(a_menu, model);
                return;
            }
            if (g_note && !s.bookNoteText) return;
            if (!g_parent) {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                auto* const body = player ? player->Get3D(false) : nullptr;
                auto* const parent = body ? body->parent : nullptr;
                if (!parent) { REX::WARN("book: no node for the book in the world: the player's body isn't in it ([Book] bWorld)"); return; }
                g_parent = RE::NiPointer<RE::NiNode>(parent);
            }
            if (!g_placed) {
                SetFreeze(a_menu, true);
                Place();
                if (!g_placed) return;
            }
            if (g_from.get() != model || !g_copy) {
                PutBack();
                auto* const copy = static_cast<RE::NiAVObject*>(model->Clone());
                if (!copy) { REX::WARN("book: the book's model wouldn't copy ([Book] bWorld)"); g_failed = true; return; }
                g_copy = RE::NiPointer<RE::NiAVObject>(copy);
                g_from = RE::NiPointer<RE::NiAVObject>(model);
                g_madeAt = NowMs();
                g_logged = false;
                g_parent->AttachChild(copy, false);
                REX::INFO("book: the book's model '{}' copied into the world: in the menu's scene at ({:.1f} {:.1f} {:.1f}) scale {:.2f}, its bound {:.1f} units across ([Book] bWorld)",
                    model->name.c_str(), model->local.translate.x, model->local.translate.y, model->local.translate.z, model->local.scale, model->worldBound.fRadius * 2);
            }
            Match(model, g_copy.get(), true);
            if (g_copy->GetAppCulled()) g_copy->SetAppCulled(false);
            // The world's cull never reaching the copy (its fade node's frame count still 0 half a second on): the menu's own back, with
            // its frozen picture, so there's always a book.
            if (NowMs() - g_madeAt > 500) {
                if (auto* const fade = g_copy->IsFadeNode(); fade && fade->frameCounter == 0) {
                    g_failed = true;
                    REX::WARN("book: the world never drew the book's copy: the menu's own back ([Book] bWorld)");
                    return;
                }
            }
            if (!model->GetAppCulled()) model->SetAppCulled(true);
            // The menu's turn and size in its scene, about the copy's place in the world: the book flies in on the menu's camera, which
            // isn't the eyes', so its place in the scene isn't taken.
            hands::Xform local = hands::ToXform(model->local);
            local.t = { 0, 0, 0 };
            const hands::Xform world = hands::Compose(g_place, local);
            hands::FromXform(hands::Compose(hands::Inverse(hands::ToXform(g_parent->world)), world), g_copy->local);
            RE::NiUpdateData data;
            g_copy->UpdateDownwardPass(data, 0);
            g_shown = true;
            if (g_note) {   // [Book] bNoteText: the page's corners in the world, as the copy's now placed
                if (!g_pageRead) {
                    g_pageRead = true;
                    auto* const r = BookRenderer();
                    auto* const page = r ? FindPage(g_copy.get(), r->screenGeomName) : nullptr;
                    g_pageOk = page && ReadPage(page);
                    if (g_pageOk) g_copyPage.reset(page);
                    else REX::WARN("book: the note's page couldn't be read: its text isn't laid on it ([Book] bNoteText)");
                }
                if (g_pageOk && g_copyPage) {
                    const hands::Xform x = hands::ToXform(g_copyPage->world);
                    std::scoped_lock l(g_quadMutex);
                    for (int c = 0; c < 4; ++c) g_quad[c] = hands::Apply(x, g_pageLocal[c]);
                    g_quadOn = true;
                    g_noteText = true;
                }
            }
            if (!g_logged && NowMs() - g_madeAt > 2000) {
                g_logged = true;
                const auto& r = model->local.rotate.entry;
                REX::INFO("book: 2 s on, the menu's model at ({:.1f} {:.1f} {:.1f}) scale {:.2f} rows ({:.2f} {:.2f} {:.2f})({:.2f} {:.2f} {:.2f})({:.2f} {:.2f} {:.2f}); "
                          "the copy's world ({:.1f} {:.1f} {:.1f}), bound r {:.1f}{} ([Book] bWorld)", model->local.translate.x, model->local.translate.y,
                    model->local.translate.z, model->local.scale, r[0][0], r[0][1], r[0][2], r[1][0], r[1][1], r[1][2], r[2][0], r[2][1], r[2][2],
                    g_copy->world.translate.x, g_copy->world.translate.y, g_copy->world.translate.z, g_copy->worldBound.fRadius,
                    g_copy->IsFadeNode() ? std::format(", fade {:.2f} frame {}", g_copy->IsFadeNode()->currentFade, g_copy->IsFadeNode()->frameCounter) : std::string());
            }
        }

        void HookedAdvance(RE::IMenu* a_menu, float a_delta, std::uint64_t a_time)
        {
            g_lastAdvance = NowMs();
            (*g_advance)(a_menu, a_delta, a_time);
            AfterAdvance(a_menu);
        }
    }

    void Install()
    {
        const auto& s = GetSettings();
        if (!s.bookWorld) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("book: only known for 1.11.240: [Book] bWorld does nothing");
            return;
        }
        static REL::THookVFT<void(RE::IMenu*, float, std::uint64_t)> advance{ "BookMenu::AdvanceMovie", RE::VTABLE::BookMenu[0], 4, &HookedAdvance };
        g_advance = &advance;
        const bool ok = advance.Init() && advance.Enable();
        REX::INFO("book: the book menu's model in the world ([Book] bWorld): {}", ok ? "hooked" : "FAILED");
    }

    void WorldTick()
    {
        if ((g_shown || g_noteChecked) && NowMs() - g_lastAdvance.load() > 250) Drop("its menu's gone");
    }

    bool WorldShown() { return g_shown.load() && !g_failed.load(); }

    bool NoteTextWanted() { return g_noteText.load() && !g_failed.load(); }

    bool NoteOnUi(ID3D11Texture2D*& a_paper, float (&a_uv)[4], float& a_aspect)
    {
        if (!g_ui.load() || g_failed.load()) return false;
        std::scoped_lock l(g_quadMutex);
        a_paper = g_paper;
        for (int i = 0; i < 4; ++i) a_uv[i] = g_pageUv[i];
        a_aspect = g_pageAspect;
        return true;
    }

    bool NoteOnUiShown() { return g_ui.load() && !g_failed.load(); }

    bool NoteQuad(math::Vec3 (&a_corners)[4], float (&a_uv)[4])
    {
        if (!NoteTextWanted()) return false;
        std::scoped_lock l(g_quadMutex);
        if (!g_quadOn) return false;
        for (int c = 0; c < 4; ++c) a_corners[c] = g_quad[c];
        for (int i = 0; i < 4; ++i) a_uv[i] = g_pageUv[i];
        return true;
    }
}
