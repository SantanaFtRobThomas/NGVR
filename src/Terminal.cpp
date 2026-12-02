#include "Terminal.h"
#include "Lockpick.h"
#include "Minigames.h"
#include "Forever.h"
#include "MenuRef.h"
#include "Blit.h"
#include "BoneTree.h"
#include "PoseMath.h"
#include "Config.h"
#include "Debug.h"
#include "HandLogic.h"
#include "Hands.h"
#include "Panel.h"
#include "ShapeLogic.h"
#include "TerminalLogic.h"
#include "UiLogic.h"

#include "Scaleform/G/GFx_Viewport.h"

#include <d3d11.h>
#include <functional>
#include <memory>

namespace ngvr::terminal
{
    namespace
    {
        // The glass as the game thread found it when the menu came up: its triangles in its own axes and where it is in the world. A
        // terminal doesn't move while it's in use, so the frames after read this copy, not the game's scene.
        struct Monitor
        {
            Glass         glass;
            hands::Xform  world;
            bool          found = false;
        };

        std::mutex                     g_mutex;
        std::shared_ptr<const Monitor> g_monitor;     // under g_mutex
        std::atomic<bool>              g_asked{ false }, g_on{ false }, g_shows{ false };
        std::atomic<bool>              g_projected{ false };   // [Terminal] bProjected: the terminal's screen is on the panel now
        RE::NiPointer<RE::NiAVObject>  g_hidden;               // the glass bProjected hid; the game thread's alone
        float                          g_hiddenScale = 1;      // its own scale, given back as it's shown
        RE::NiPointer<RE::NiAVObject>  g_blank;                // [Terminal] bProjectedBlank: the model's own glass, dark, shown in its place
        RE::NiPointer<RE::NiNode>      g_blankParent;
        std::atomic<int>               g_clickHand{ -1 };

        // The Present thread's own, Update to Draw.
        math::Vec3     g_beamFrom, g_beamTo;   // tracking space, metres
        bool           g_beamHit = false;
        float          g_beamMetres = 0;
        ui::Cursor     g_cursor;
        bool           g_haveCursor = false, g_down = false, g_heard = false;
        ui::ClickHold  g_hold;
        ui::HoverGate  g_hover;
        int            g_rehover = 0;
        auto           g_lastUpdate = std::chrono::steady_clock::now();


        // The path of a shape's diffuse texture, or empty.
        std::string DiffuseOf(RE::BSTriShape* a_shape)
        {
            auto* const property = a_shape->properties[1].get();
            auto* const lighting = property ? netimmerse_cast<RE::BSLightingShaderProperty*>(property) : nullptr;
            auto* const material = lighting ? static_cast<RE::BSLightingShaderMaterialBase*>(lighting->material) : nullptr;
            auto* const texture = material ? material->diffuseTexture.get() : nullptr;
            return texture && texture->name.c_str() ? std::string(texture->name.c_str()) : std::string{};
        }

        // A shape's points, texture coordinates and triangles as the game keeps them on the CPU, or false if it doesn't.
        bool ReadGlass(RE::BSTriShape* a_shape, Glass& a_out)
        {
            if (!a_shape || a_shape->skinInstance) return false;
            auto* const rd = static_cast<RE::BSGraphics::TriShape*>(a_shape->rendererData);
            auto* const vb = rd ? rd->vertexBuffer : nullptr;
            auto* const ib = rd ? rd->indexBuffer : nullptr;
            const auto layout = shape::LayoutOf(a_shape->vertexDesc.desc);
            const std::uint32_t count = a_shape->numVertices, triangles = a_shape->numTriangles;
            if (!vb || !vb->data || vb->invalidCpuData || !ib || !ib->data || ib->invalidCpuData || !layout.hasUv) return false;
            if (count == 0 || static_cast<std::size_t>(count) * layout.stride > vb->dataSize || static_cast<std::size_t>(triangles) * 6 > ib->dataSize) return false;
            const auto* const data = static_cast<const std::uint8_t*>(vb->data);
            a_out.points.resize(count);
            a_out.uv.resize(count);
            for (std::uint32_t i = 0; i < count; ++i) {
                a_out.points[i] = shape::PositionAt(data, layout, i);
                shape::UvAt(data, layout, i, a_out.uv[i][0], a_out.uv[i][1]);
            }
            const auto* const index = static_cast<const std::uint16_t*>(ib->data);
            a_out.triangles.resize(triangles);
            for (std::uint32_t t = 0; t < triangles; ++t) a_out.triangles[t] = { index[t * 3], index[t * 3 + 1], index[t * 3 + 2] };
            return true;
        }

        void EachShape(RE::NiAVObject* a_node, int a_depth, const std::function<void(RE::BSTriShape*)>& a_each)
        {
            if (!a_node || a_depth > 24) return;
            if (auto* const node = a_node->IsNode()) {
                for (auto& child : node->children) EachShape(child.get(), a_depth + 1, a_each);
                return;
            }
            if (auto* const shape = a_node->IsTriShape()) a_each(shape);
        }

        // On the game thread, as the menu comes up. The terminal: the reference whose model holds what the menu culled (its scrolling
        // text, 'ScreenType:0', trm4), else the nearest terminal within 4 m. Its glass: of its shapes with the Pip-Boy screen's texture,
        // the one whose coordinates span the most (35 terminal meshes: always one); else the shape with as many points and triangles as
        // a culled one, which the game's text lies over (all but TerminalOnImprovisedWorkshop.nif, one point off).
        // a_shape: the glass itself, for [Terminal] bProjected to hide (on the game thread; Monitor is shared with the Present thread
        // and holds no reference to the game's scene).
        std::shared_ptr<const Monitor> FindMonitor(RE::BSTriShape** a_shape = nullptr)
        {
            auto out = std::make_shared<Monitor>();
            auto* const ui = RE::UI::GetSingleton();
            static const RE::BSFixedString& name = Forever<RE::BSFixedString>("TerminalMenu");
            auto menu = menus::Get(ui, name);
            if (!menu) { REX::INFO("terminal: TerminalMenu went before its monitor was looked for"); return out; }
            auto* const terminalMenu = static_cast<RE::TerminalMenu*>(menu.get());
            RE::TESObjectREFR* ref = nullptr;
            std::vector<std::pair<std::uint32_t, std::uint32_t>> culled;   // points and triangles
            for (const auto& object : terminalMenu->culledObjects) {
                if (!object) continue;
                if (auto* const shape = object->IsTriShape()) culled.emplace_back(shape->numVertices, shape->numTriangles);
                if (!ref) ref = RE::TESObjectREFR::FindReferenceFor3D(object.get());
            }
            const char* how = "it holds what the menu culled";
            if (!ref) {
                how = "the nearest terminal";
                auto* const me = RE::PlayerCharacter::GetSingleton();
                auto* const tes = RE::TES::GetSingleton();
                float best = 0;
                if (me && tes) {
                    tes->ForEachReferenceInRange(me->data.location, 280.0f, [&](RE::TESObjectREFR* a_ref) {
                        auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
                        if (base && base->GetFormType() == RE::ENUM_FORM_ID::kTERM && !a_ref->IsDisabled()) {
                            const float d = a_ref->data.location.GetDistance(me->data.location);
                            if (!ref || d < best) { ref = a_ref; best = d; }
                        }
                        return RE::BSContainer::ForEachResult::kContinue;
                    });
                }
            }
            auto* const root = ref ? ref->Get3D() : nullptr;
            if (!root) { REX::INFO("terminal: no terminal's model found ({}); the panel as before", ref ? "its reference has none" : "none within 4 m"); return out; }
            RE::BSTriShape* byTexture = nullptr;
            RE::BSTriShape* byCount = nullptr;
            float widest = -1;
            Glass texGlass, countGlass;
            std::string seen;
            EachShape(root, 0, [&](RE::BSTriShape* a_shape) {
                const std::string diffuse = DiffuseOf(a_shape);
                Glass g;
                const bool read = ReadGlass(a_shape, g);
                const bool screen = IsScreenTexture(diffuse);
                if (screen || GetSettings().laserLog)
                    seen += std::format(" '{}' ({} points, {} triangles, texture '{}'{})", a_shape->name.c_str(), a_shape->numVertices, a_shape->numTriangles, diffuse, read ? "" : ", unread");
                if (!read) return;
                if (screen) {
                    const float span = UvSpan(g.uv);
                    if (span > widest) { widest = span; byTexture = a_shape; texGlass = std::move(g); }
                    return;
                }
                const bool asCulled = std::ranges::any_of(culled, [&](const auto& a_c) { return a_c.first == a_shape->numVertices && a_c.second == a_shape->numTriangles; });
                const std::string_view shapeName = a_shape->name.c_str() ? a_shape->name.c_str() : "";
                if (!byCount && asCulled && !a_shape->GetAppCulled() && shapeName.find("ScreenType") == std::string_view::npos) { byCount = a_shape; countGlass = std::move(g); }
            });
            RE::BSTriShape* const chosen = byTexture ? byTexture : byCount;
            if (!chosen) {
                REX::INFO("terminal: {:08X} ({}): no glass found among its shapes{}; the panel as before", ref->GetFormID(), how, seen.empty() ? std::string{} : ":" + seen);
                return out;
            }
            out->glass = byTexture ? std::move(texGlass) : std::move(countGlass);
            out->world = hands::ToXform(chosen->world);
            out->found = true;
            if (a_shape) *a_shape = chosen;
            if (byTexture) {
                // What the glass's material samples (the user's play test of 2026-11-16, item 52: the text a little blurry): its diffuse
                // texture's size and mip levels, and whether it's the Pip-Boy screen's target. ted1: not the target, a texture of its own.
                auto* const property = byTexture->properties[1].get();
                auto* const lighting = property ? netimmerse_cast<RE::BSLightingShaderProperty*>(property) : nullptr;
                auto* const material = lighting ? static_cast<RE::BSLightingShaderMaterialBase*>(lighting->material) : nullptr;
                auto* const texture = material ? material->diffuseTexture.get() : nullptr;
                auto* const renderer = texture ? texture->rendererTexture : nullptr;
                auto* const rd = RE::BSGraphics::GetRendererData();
                const int slot = GetSettings().pipboyTarget;
                const auto* target = rd && slot >= 0 && slot < 101 ? &rd->renderTargets[slot] : nullptr;
                const auto describe = [](const void* a_texture) {
                    if (!a_texture) return std::string("none");
                    D3D11_TEXTURE2D_DESC d{};
                    reinterpret_cast<ID3D11Texture2D*>(const_cast<void*>(a_texture))->GetDesc(&d);
                    return std::format("{}x{}, {} mip level{}, format {}", d.Width, d.Height, d.MipLevels, d.MipLevels == 1 ? "" : "s", static_cast<int>(d.Format));
                };
                const void* const glassTexture = renderer ? static_cast<const void*>(renderer->texture) : nullptr;
                const void* const screenTexture = target ? static_cast<const void*>(target->texture) : nullptr;
                REX::INFO("terminal: the glass samples {} ({}); the Pip-Boy screen's target {} is {}", describe(glassTexture),
                    glassTexture && glassTexture == screenTexture ? "that target" : "its own texture", slot, describe(screenTexture));
            }
            REX::INFO("terminal: {:08X} ({}): its glass is '{}' ({}), {} points, {} triangles, at ({:.1f} {:.1f} {:.1f}) turned {:.0f} degrees; the laser works it ([Terminal] bLaserOnMonitor){}",
                ref->GetFormID(), how, chosen->name.c_str(), byTexture ? "the screen's texture" : "as many points and triangles as the culled text", out->glass.points.size(),
                out->glass.triangles.size(), out->world.t.x, out->world.t.y, out->world.t.z, math::Deg(std::atan2(out->world.r.m[1][0], out->world.r.m[0][0])),
                seen.empty() ? std::string{} : "; shapes:" + seen);
            return out;
        }

        // The menu's movie hears the laser at a_x, a_y in its viewport's coordinates, a_down the button.
        bool TellMovie(float a_u, float a_v, bool a_down, float* a_x = nullptr, float* a_y = nullptr)
        {
            auto* const ui = RE::UI::GetSingleton();
            static const RE::BSFixedString& name = Forever<RE::BSFixedString>("TerminalMenu");
            auto menu = menus::Get(ui, name);
            auto* const movie = menu ? menu->uiMovie.get() : nullptr;
            if (!movie) return false;
            Scaleform::GFx::Viewport vp;
            movie->GetViewport(&vp);
            const float x = a_u * static_cast<float>(vp.bufferWidth) - static_cast<float>(vp.left);
            const float y = a_v * static_cast<float>(vp.bufferHeight) - static_cast<float>(vp.top);
            movie->NotifyMouseState(x, y, DryClick(a_down, "the terminal's movie") ? 1u : 0u, 0);
            if (a_x) *a_x = x;
            if (a_y) *a_y = y;
            return true;
        }

        // On the game thread: [Terminal] bProjected's hiding of the monitor's glass as the terminal's screen goes onto the panel, so the
        // menu isn't on the monitor behind it too, and its showing again as the menu goes (only what was hidden here).
        // Hidden by its scale, not its culled flag: culled (tpj1), the menu still showed on the monitor behind the panel. a_check: the
        // hide looked at again a while after, and done again if something gave the glass its scale back.
        void ScaleGlass(RE::NiAVObject* a_glass, float a_scale)
        {
            a_glass->local.scale = a_scale;
            RE::NiUpdateData data;
            a_glass->UpdateDownwardPass(data, 0);
        }

        // [Terminal] bProjectedBlank: while the glass is hidden, a glass of NGVR's in its place, renamed so the menu's renderer, which
        // finds the glass by its name, doesn't know it: the monitor shows a dark glass, as a terminal that's off. The renderer draws the
        // menu onto the glass past its culled flag (tpj1) and its own screen mode (tdk3: set to none, the menu still showed, in white),
        // and the glass's own shader is the menu's by the time it's hidden (tdk5: a copy of it showed the menu), so the copy is the
        // terminal model's own glass, as it loads, before any menu. The real glass stays hidden by its scale. The game thread's alone.
        void BlankCopy(RE::BSTriShape* a_glass)
        {
            if (!a_glass || !a_glass->parent || g_blank) return;
            auto* const ref = RE::TESObjectREFR::FindReferenceFor3D(a_glass);
            auto* const base = ref ? ref->GetObjectReference() : nullptr;
            auto* const model = base ? base->As<RE::TESModel>() : nullptr;
            const char* const path = model ? model->GetModel() : nullptr;
            if (!path || !*path) { REX::INFO("terminal: the terminal's model isn't known: the monitor's left hollow ([Terminal] bProjectedBlank)"); return; }
            RE::NiPointer<RE::NiNode> loaded;
            RE::BSModelDB::DBTraits::ArgsType args{};
            args.prepareAfterLoad = 1;
            args.performProcess = 1;
            args.loadTextures = 1;
            const auto error = RE::BSModelDB::Demand(path, std::addressof(loaded), args);
            RE::NiAVObject* own = nullptr;
            const auto find = [&](auto&& a_self, RE::NiAVObject* a_object) -> void {
                if (!a_object || own) return;
                if (a_object->IsGeometry() && a_object->name == a_glass->name) { own = a_object; return; }
                if (auto* const n = a_object->IsNode())
                    for (auto& child : n->children) a_self(a_self, child.get());
            };
            find(find, loaded.get());
            auto* const copy = own ? static_cast<RE::NiAVObject*>(own->Clone()) : nullptr;
            if (!copy) {
                REX::INFO("terminal: '{}' {}: the monitor's left hollow ([Terminal] bProjectedBlank)", path,
                    !loaded ? std::format("didn't load (error {})", static_cast<int>(error)) : std::format("has no '{}'", a_glass->name.c_str()));
                return;
            }
            g_blank = RE::NiPointer<RE::NiAVObject>(copy);
            static const RE::BSFixedString& blankName = Forever<RE::BSFixedString>("NGVR blank glass");
            copy->name = blankName;
            copy->local = a_glass->local;
            copy->local.scale = g_hiddenScale;
            copy->SetAppCulled(false);
            g_blankParent = RE::NiPointer<RE::NiNode>(a_glass->parent);
            g_blankParent->AttachChild(copy, true);
            RE::NiUpdateData data;
            copy->UpdateDownwardPass(data, 0);
            REX::INFO("terminal: the glass of '{}' as it loads put in the hidden one's place, blank ([Terminal] bProjectedBlank)", path);
        }

        void DropBlankCopy()
        {
            if (!g_blank) return;
            if (g_blankParent) g_blankParent->DetachChild(g_blank.get());
            g_blank.reset();
            g_blankParent.reset();
            REX::INFO("terminal: the glass's copy taken away ([Terminal] bProjectedBlank)");
        }

        void HideGlass(bool a_hide, bool a_check = false)
        {
            if (!a_hide) {
                if (g_hidden) {
                    DropBlankCopy();
                    ScaleGlass(g_hidden.get(), g_hiddenScale);
                    REX::INFO("terminal: the monitor's glass '{}' shown again", g_hidden->name.c_str());
                    g_hidden.reset();
                }
                return;
            }
            if (a_check) {
                if (!g_hidden) return;
                const bool kept = g_hidden->local.scale == 0 && g_hidden->world.scale == 0;
                if (static int s_said = 0; s_said++ < 2 || !kept)
                    REX::INFO("terminal: the hidden glass '{}' {} (culled {}, its scale {:.2f}, in the world {:.2f})", g_hidden->name.c_str(),
                        kept ? "stays hidden" : "was shown again by the game: hidden again", g_hidden->GetAppCulled() ? 1 : 0, g_hidden->local.scale, g_hidden->world.scale);
                if (!kept) ScaleGlass(g_hidden.get(), 0);
                return;
            }
            if (g_hidden) return;
            RE::BSTriShape* glass = nullptr;
            FindMonitor(&glass);
            if (!glass) return;
            // What the game's TerminalMenu renderer draws the menu onto, for the log: its glass and mask by name and material.
            static const RE::BSFixedString& rname = Forever<RE::BSFixedString>("TerminalMenu");
            if (auto* const r = RE::Interface3D::Renderer::GetByName(rname)) {
                const auto str = [](const RE::BSFixedString& a_s) { return std::string(a_s.c_str() ? a_s.c_str() : ""); };
                const auto& root = r->worldAttachedElementRoot;
                REX::INFO("terminal: the TerminalMenu renderer draws on '{}' (material '{}'), masked '{}' ('{}'); screen mode {}, its world root '{}', the glass's root '{}'",
                    str(r->screenGeomName), str(r->screenMaterialName), str(r->maskedGeomName), str(r->maskedMaterialName), static_cast<int>(r->screenmode.underlying()),
                    root ? str(root->name) : std::string("none"), glass->parent ? str(glass->parent->name) : std::string("none"));
            }
            g_hidden = RE::NiPointer<RE::NiAVObject>(glass);
            g_hiddenScale = glass->local.scale;
            ScaleGlass(glass, 0);
            if (GetSettings().terminalProjectedBlank) BlankCopy(glass);
            REX::INFO("terminal: the monitor's glass '{}' hidden while its screen is on the panel ([Terminal] bProjected, culled {})", g_hidden->name.c_str(), glass->GetAppCulled() ? 1 : 0);
        }

        void Release()
        {
            if (g_down || g_heard) TellMovie(-10, -10, false);
            g_down = g_heard = g_haveCursor = false;
            g_hold = {};
            g_hover = {};
            g_rehover = 0;
            g_clickHand = -1;
            g_shows = false;
        }
    }

    void Update(const Frame& a_frame)
    {
        const auto& s = GetSettings();
        const auto now = std::chrono::steady_clock::now();
        const float seconds = std::min(0.1f, std::chrono::duration<float>(now - g_lastUpdate).count());
        g_lastUpdate = now;
        bool up = false;
        if ((s.terminalLaserOnMonitor && s.laserEnabled) || s.terminalProjected) {
            if (auto* const ui = RE::UI::GetSingleton()) {
                std::vector<std::string> stack;
                for (const auto& m : menus::Stack(ui)) if (m) stack.emplace_back(m->menuName.c_str());
                up = ui::OnTopOfStack(stack, "TerminalMenu", s.pipboyPassive);
            }
        }
        // [Terminal] bProjected: the screen on the panel (Stereo.cpp's PipboyScreen), the monitor's glass hidden meanwhile; the laser on
        // the panel, not the monitor.
        if (const bool projected = up && s.terminalProjected; projected != g_projected.load()) {
            g_projected = projected;
            REX::INFO("terminal: {}", projected ? "its screen projected on the panel ([Terminal] bProjected)" : "its screen off the panel");
            if (auto* const task = F4SE::GetTaskInterface()) task->AddTask([projected] { HideGlass(projected); });
        }
        if (g_projected) {   // looked at again every second
            static auto s_lastCheck = now;
            if (now - s_lastCheck > std::chrono::seconds(1)) {
                s_lastCheck = now;
                if (auto* const task = F4SE::GetTaskInterface()) task->AddTask([] { HideGlass(true, true); });
            }
        }
        if (s.terminalProjected) up = false;
        if (!up) {
            if (g_on || g_shows || g_down) Release();
            g_on = false;
            if (g_asked) {
                std::scoped_lock l(g_mutex);
                g_monitor.reset();
                g_asked = false;
            }
            return;
        }
        if (!g_asked.exchange(true)) {
            if (auto* const task = F4SE::GetTaskInterface()) {
                task->AddTask([] {
                    auto found = FindMonitor();
                    std::scoped_lock l(g_mutex);
                    if (g_asked) g_monitor = std::move(found);
                });
            }
        }
        std::shared_ptr<const Monitor> monitor;
        {
            std::scoped_lock l(g_mutex);
            monitor = g_monitor;
        }
        g_on = monitor && monitor->found;
        if (!g_on) return;

        // The laser: the panel's own line, into the world as [Laser] bConsolePick takes it, then into the glass's axes.
        const int hand = s.laserHandAt;
        const auto& c = a_frame.hand[hand];
        math::Vec3 worldFrom, worldAlong;
        if (!c.tracked || !c.pose.valid) { Release(); return; }
        const math::Vec3 from = PosOf(c.pose);
        const math::Vec3 dir = ui::LaserDirection(MatOf(c.pose), s.laserPitch);
        if (!hands::WorldFromTrack(from, dir, worldFrom, worldAlong)) { Release(); return; }
        const hands::Xform toGlass = hands::Inverse(monitor->world);
        const math::Vec3 localFrom = hands::Apply(toGlass, worldFrom);
        const math::Vec3 localAlong = math::Scale(math::Mul(toGlass.r, worldAlong), toGlass.s);
        const GlassHit hit = HitGlass(monitor->glass, localFrom, localAlong);
        const float units = math::kUnitsPerMetre * s.worldScale;
        g_beamHit = hit.hit;
        g_beamMetres = hit.hit && units > 0 ? hit.along / units : s.laserMissLength;
        g_beamFrom = from;
        g_beamTo = math::Add(from, math::Scale(dir, g_beamMetres));
        g_shows = true;

        // Into the menu's movie as its mouse, as the panel's laser goes into a menu's: smoothed, held through a click, heard only once it
        // moves (fHoverSlopPixels), and before a press the movie hears it leave and come back, so the row under it takes the highlight
        // first, not the one the pad last chose (the panel's lz7).
        const bool wasDown = g_down;
        const bool pulled = (c.buttons & kTrigger) != 0;
        bool down = pulled && (hit.hit || wasDown);
        if (!down) g_rehover = 0;
        if (down && !wasDown) {   // held back two frames: the first the movie hears it leave, the second come back, the third the press
            if (g_rehover == 0) g_rehover = 3;
            if (--g_rehover > 0) down = false;
        }
        const bool leaving = g_rehover == 2;
        constexpr float kW = 1752, kH = 1400;   // the movie's buffer (trm4); the settings' pixels taken as its
        if (hit.hit || wasDown) {
            const ui::Cursor target{ std::clamp(hit.u, 0.0f, 1.0f) * kW, std::clamp(hit.v, 0.0f, 1.0f) * kH };
            const ui::Cursor smooth = hit.hit ? ui::SmoothCursor(g_cursor, target, s.laserSmoothing, s.laserSnapPixels, g_haveCursor) : g_cursor;
            g_cursor = smooth;
            g_haveCursor = true;
            const ui::Cursor at = ui::HoldForClick(g_hold, smooth, down, s.laserClickSlop);
            const bool heard = ui::PassHover(g_hover, at, s.laserHoverSlop, seconds, s.laserHoverSettle) || down || wasDown || g_rehover > 0 || !g_heard;
            if (heard) {
                float x = 0, y = 0;
                TellMovie(leaving ? -10 : at.x / kW, leaving ? -10 : at.y / kH, down, &x, &y);
                if (s.laserLog && down != wasDown)
                    REX::INFO("terminal: {} at u {:.3f} v {:.3f}, the movie's ({:.0f} {:.0f}); the glass {:.2f} m off", down ? "press" : "release", at.x / kW, at.y / kH, x, y, g_beamMetres);
                g_heard = true;
            }
        } else if (g_heard) {   // off the glass: the menu's hover goes, as a mouse leaving its window's would
            TellMovie(-10, -10, false);
            g_heard = false;
            g_haveCursor = false;
            g_hover = {};
        }
        g_down = down;
        g_clickHand = (hit.hit || down || g_rehover > 0) ? hand : -1;
        static int s_frames = 0;
        if (s.laserLog && (s_frames++ < 3 || s_frames % 300 == 0)) {
            REX::INFO("terminal: the laser {} ({:.1f} {:.1f} {:.1f}) in the glass's axes, along ({:.2f} {:.2f} {:.2f}){}", hit.hit ? "meets the glass from" : "misses it from",
                localFrom.x, localFrom.y, localFrom.z, localAlong.x, localAlong.y, localAlong.z, hit.hit ? std::format(" at u {:.3f} v {:.3f}, {:.0f} units on", hit.u, hit.v, hit.along) : std::string{});
        }
    }

    bool PicturePoint(float a_u, float a_v, math::Vec3& a_track)
    {
        std::shared_ptr<const Monitor> monitor;
        {
            std::scoped_lock l(g_mutex);
            monitor = g_monitor;
        }
        math::Vec3 local;
        if (!g_on || !monitor || !monitor->found || !PointAtUv(monitor->glass, a_u, a_v, local)) return false;
        return hands::TrackFromWorld(hands::Apply(monitor->world, local), a_track);
    }

    bool OnMonitor() { return g_on; }
    bool Projected() { return g_projected; }
    int ClickHand() { return g_on ? g_clickHand.load() : -1; }
    bool LaserShows() { return g_on && g_shows; }

    std::string WorldMenus(const std::string& a_list)
    {
        std::string out = a_list;
        const auto add = [&](const char* a_name) { out += out.empty() ? a_name : std::string(",") + a_name; };
        if (g_on) add("TerminalMenu");
        // [Lockpick] bWorld: its lock's in the world, nothing on the panel. bSkip: never on the panel, from its first frame (the play log of
        // 2 December placed the panel 30 ms before the menu's 3D was up); nothing of it is drawn (lockpick::HideForSkip).
        if (lockpick::WorldShown() || minigames::SkipsLocks()) add("LockpickingMenu");
        return out;
    }

    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        auto* const hs = GetHeadset();
        if (!hs || !a_ctx || !a_eye || !g_on || !g_shows || !a_frame.head.valid) return;
        const auto& s = GetSettings();
        const auto& e = hs->Eye(a_eyeIndex);
        const auto headPos = PosOf(a_frame.head);
        const auto headRot = MatOf(a_frame.head);
        const auto eyePos = EyeAt(a_frame.head, e);
        math::Vec3 corners[4];
        float clip[4][4];
        ui::BeamCorners(g_beamFrom, g_beamTo, eyePos, s.laserBeamWidth * 0.5f, corners);
        panel::EyeClip(corners, headPos, headRot, e, clip);
        blit::DrawSolid(a_ctx, a_eye, clip, s.laserColor);
        if (!g_beamHit) return;
        // The dot, facing the eye, the size the panel's has at its distance.
        const float size = s.laserDotSize * std::clamp(g_beamMetres / std::max(s.panelDepth, 0.1f), 0.05f, 2.0f);
        const auto toEye = math::Normalized(math::Sub(eyePos, g_beamTo));
        const auto side = math::Normalized(math::Cross(math::Mul(headRot, math::Vec3{ 0, 1, 0 }), toEye));
        const auto up = math::Cross(toEye, side);
        ui::PanelPose dot;
        dot.centre = g_beamTo;
        dot.right = side;
        dot.up = up;
        dot.width = dot.height = size;
        ui::PanelCorners(dot, corners);
        panel::EyeClip(corners, headPos, headRot, e, clip);
        blit::DrawSolid(a_ctx, a_eye, clip, s.laserColor);
    }
}
