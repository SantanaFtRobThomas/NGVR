#include "Debug.h"
#include "MenuRef.h"

#include <charconv>
#include <map>

#include "Block.h"
#include "CallSite.h"
#include "Config.h"
#include "EquippedWeapon.h"
#include "GunMods.h"
#include "Quick.h"
#include "Reload.h"
#include "ShapeLogic.h"
#include "WeaponTest.h"
#include "Where.h"
#include "Workshop.h"

#include "Scaleform/G/GFx_Viewport.h"

namespace ngvr
{
    namespace
    {
        std::atomic<bool>     g_started{ false }, g_quit{ false };
        std::atomic<int>      g_menuFrames{ 0 };
        std::chrono::steady_clock::time_point g_startTime;
        std::atomic<bool>     g_loadedPending{ false };
        std::chrono::steady_clock::time_point g_loadedTime;

        // a leveled actor's base is made at spawn, so also match ExtraLeveledCreature's original base, which a script can name
        RE::TESObjectREFR* NearestOf(std::uint32_t a_base, float& a_distance)
        {
            auto* const me = RE::PlayerCharacter::GetSingleton();
            auto* const tes = RE::TES::GetSingleton();
            RE::TESObjectREFR* best = nullptr;
            if (!me || !tes) return nullptr;
            tes->ForEachReferenceInRange(me->data.location, 1400.0f, [&](RE::TESObjectREFR* a_ref) {
                auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
                const auto* const leveled = a_base && a_ref && a_ref->extraList ? a_ref->extraList->GetByType<RE::ExtraLeveledCreature>() : nullptr;
                const bool match = a_base ? base && (base->GetFormID() == a_base || (leveled && leveled->originalBase && leveled->originalBase->GetFormID() == a_base))
                                          : base && a_ref != me && a_ref->GetFormType() == RE::ENUM_FORM_ID::kACHR && !a_ref->IsDead(false);
                if (match && !a_ref->IsDeleted() && !a_ref->IsDisabled()) {
                    const float d = a_ref->data.location.GetDistance(me->data.location);
                    if (!best || d < a_distance) { best = a_ref; a_distance = d; }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            return best;
        }

        void DumpTerminalShapes(RE::NiAVObject* a_node, int a_depth)
        {
            if (!a_node || a_depth > 20) return;
            if (auto* const node = a_node->IsNode()) {
                for (auto& child : node->children) DumpTerminalShapes(child.get(), a_depth + 1);
                return;
            }
            auto* const shape = a_node->IsTriShape();
            const auto& w = a_node->world;
            REX::INFO("debug: terminal:  {} '{}' culled {} at ({:.1f} {:.1f} {:.1f}) scale {:.3f} rows ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f})",
                shape ? "shape" : "geometry", a_node->name.c_str(), a_node->GetAppCulled(), w.translate.x, w.translate.y, w.translate.z, w.scale,
                w.rotate.entry[0].x, w.rotate.entry[0].y, w.rotate.entry[0].z, w.rotate.entry[1].x, w.rotate.entry[1].y, w.rotate.entry[1].z,
                w.rotate.entry[2].x, w.rotate.entry[2].y, w.rotate.entry[2].z);
            if (!shape) return;
            auto* const rd = static_cast<RE::BSGraphics::TriShape*>(shape->rendererData);
            auto* const vb = rd ? rd->vertexBuffer : nullptr;
            auto* const ib = rd ? rd->indexBuffer : nullptr;
            const std::uint64_t desc = shape->vertexDesc.desc;
            REX::INFO("debug: terminal:    {} points {} triangles, desc {:#x} (renderer's {:#x}); points data {} size {} invalid {}; indices data {} size {} invalid {}",
                shape->numVertices, shape->numTriangles, desc, rd ? rd->vertexDesc.desc : 0, vb ? vb->data : nullptr, vb ? vb->dataSize : 0, vb ? vb->invalidCpuData : false,
                ib ? ib->data : nullptr, ib ? ib->dataSize : 0, ib ? ib->invalidCpuData : false);
            const std::string_view name = a_node->name.c_str() ? a_node->name.c_str() : "";
            if (name.find("Screen") == std::string_view::npos || name.find("ScreenType") != std::string_view::npos) return;
            if (!vb || !vb->data || vb->invalidCpuData) return;
            const std::uint32_t stride = static_cast<std::uint32_t>(desc & 0xF) * 4;
            const std::uint32_t posAt = static_cast<std::uint32_t>((desc >> 2) & 0x3C), uvAt = static_cast<std::uint32_t>((desc >> 6) & 0x3C);
            const bool full = ((desc >> 44) & 0x400) != 0;
            if (!stride || static_cast<std::size_t>(shape->numVertices) * stride > vb->dataSize) return;
            const auto* const data = static_cast<const std::uint8_t*>(vb->data);
            for (std::uint32_t i = 0; i < shape->numVertices; ++i) {
                const std::uint8_t* const v = data + static_cast<std::size_t>(i) * stride;
                float p[3];
                if (full) std::memcpy(p, v + posAt, sizeof p);
                else {
                    std::uint16_t h[3];
                    std::memcpy(h, v + posAt, sizeof h);
                    for (int k = 0; k < 3; ++k) p[k] = shape::HalfToFloat(h[k]);
                }
                std::uint16_t uv[2];
                std::memcpy(uv, v + uvAt, sizeof uv);
                REX::INFO("debug: terminal:     point {} ({:.3f} {:.3f} {:.3f}) uv ({:.4f} {:.4f})", i, p[0], p[1], p[2], shape::HalfToFloat(uv[0]), shape::HalfToFloat(uv[1]));
            }
            if (ib && ib->data && !ib->invalidCpuData && ib->dataSize >= shape->numTriangles * 6u) {
                const auto* const idx = static_cast<const std::uint16_t*>(ib->data);
                std::string some;
                for (std::uint32_t t = 0; t < std::min<std::uint32_t>(shape->numTriangles, 600); ++t)
                    some += std::format(" {} {} {},", idx[t * 3], idx[t * 3 + 1], idx[t * 3 + 2]);
                REX::INFO("debug: terminal:     triangles{}", some);
            }
        }

        void DumpTerminals()
        {
            auto* const me = RE::PlayerCharacter::GetSingleton();
            auto* const tes = RE::TES::GetSingleton();
            if (!me || !tes) return;
            auto* const ui = RE::UI::GetSingleton();
            if (auto menu = menus::Get(ui, RE::BSFixedString("TerminalMenu")); menu && menu->uiMovie) {
                Scaleform::GFx::Viewport vp;
                menu->uiMovie->GetViewport(&vp);
                REX::INFO("debug: terminal: TerminalMenu up, flags {:#x}, movie viewport buffer {}x{} at ({} {}) size {}x{}", static_cast<std::uint32_t>(menu->menuFlags.underlying()),
                    vp.bufferWidth, vp.bufferHeight, vp.left, vp.top, vp.width, vp.height);
                for (const auto& o : static_cast<RE::TerminalMenu*>(menu.get())->culledObjects)
                    REX::INFO("debug: terminal: TerminalMenu culled '{}'", o ? o->name.c_str() : "");
            }
            if (auto* mc = RE::MenuCursor::GetSingleton())
                REX::INFO("debug: terminal: cursor ({} {}) constraints l {:.3f} r {:.3f} t {:.3f} b {:.3f}", mc->cursorPosX, mc->cursorPosY, mc->leftConstraintPct, mc->rightConstraintPct, mc->topConstraintPct, mc->bottomConstraintPct);
            tes->ForEachReferenceInRange(me->data.location, 400.0f, [&](RE::TESObjectREFR* a_ref) {
                auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
                if (!base || base->GetFormType() != RE::ENUM_FORM_ID::kTERM) return RE::BSContainer::ForEachResult::kContinue;
                auto* const root = a_ref->Get3D();
                REX::INFO("debug: terminal: {:08X} (base {:08X}) {:.0f} units away, 3D '{}'", a_ref->GetFormID(), base->GetFormID(), a_ref->data.location.GetDistance(me->data.location),
                    root ? root->name.c_str() : "none");
                DumpTerminalShapes(root, 0);
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }

        // mask 0x101 rejects no-access and guard pages
        bool Readable(const void* a_p, std::size_t a_size)
        {
            REX::W32::MEMORY_BASIC_INFORMATION mbi{};
            if (!a_p || !REX::W32::VirtualQuery(a_p, &mbi, sizeof mbi) || mbi.state != REX::W32::MEM_COMMIT || (mbi.protect & 0x101u)) return false;
            return reinterpret_cast<std::uintptr_t>(mbi.baseAddress) + mbi.regionSize >= reinterpret_cast<std::uintptr_t>(a_p) + a_size;
        }

        std::string TypeName(const void* a_p)
        {
            const auto base = REX::FModule::GetExecutingModule().GetBaseAddress();
            const auto* const dos = reinterpret_cast<const REX::W32::IMAGE_DOS_HEADER*>(base);
            const auto size = reinterpret_cast<const REX::W32::IMAGE_NT_HEADERS64*>(base + dos->lfanew)->optionalHeader.imageSize;
            const auto in = [&](std::uintptr_t a) { return a >= base && a < base + size; };
            if (!Readable(a_p, 8)) return {};
            const auto vtbl = *reinterpret_cast<const std::uintptr_t*>(a_p);
            if (!in(vtbl) || !in(vtbl - 8)) return {};
            const auto col = *reinterpret_cast<const std::uintptr_t*>(vtbl - 8);
            if (!in(col) || !in(col + 16)) return {};
            const auto td = base + *reinterpret_cast<const std::uint32_t*>(col + 12);
            if (!in(td + 0x10)) return {};
            const char* name = reinterpret_cast<const char*>(td + 0x10);
            return std::string(name, strnlen(name, 120));
        }

        void DumpBookMenu()
        {
            auto* const ui = RE::UI::GetSingleton();
            auto menu = menus::Get(ui, RE::BSFixedString("BookMenu"));
            if (!menu) { REX::INFO("debug: bookmenu: not open"); return; }
            REX::INFO("debug: bookmenu: at {:#x}, flags {:#x}, type {}", reinterpret_cast<std::uintptr_t>(menu.get()), static_cast<std::uint32_t>(menu->menuFlags.underlying()), TypeName(menu.get()));
            // only NiAVObject types by name, so nothing virtual is called on anything else
            const auto describe = [](const std::string& a_where, const void* a_p, const std::string& a_type) {
                const bool ni = a_type.starts_with(".?AVNi") || a_type.starts_with(".?AVBS");
                const bool av = ni && (a_type.find("Node") != std::string::npos || a_type.find("TriShape") != std::string::npos ||
                                       a_type.find("NiCamera") != std::string::npos || a_type.find("Geometry") != std::string::npos);
                if (!av) {
                    if (ni || a_type.find("Model") != std::string::npos || a_type.find("Book") != std::string::npos)
                        REX::INFO("debug: bookmenu: {} {}", a_where, a_type);
                    return;
                }
                const auto* const o = static_cast<const RE::NiAVObject*>(a_p);
                std::string chain;
                int up = 0;
                for (auto* p = o->parent; p && up < 8; p = p->parent, ++up) chain += std::format(" < '{}'", p->name.c_str());
                const auto* const node = const_cast<RE::NiAVObject*>(o)->IsNode();
                const auto& r = o->world.rotate.entry;
                REX::INFO("debug: bookmenu: {} {} '{}' local ({:.1f} {:.1f} {:.1f}) scale {:.2f} world ({:.1f} {:.1f} {:.1f}) rows ({:.2f} {:.2f} {:.2f})({:.2f} {:.2f} {:.2f}), "
                          "bound r {:.1f}, culled {}, {} children; parents{}",
                    a_where, a_type, o->name.c_str(), o->local.translate.x, o->local.translate.y, o->local.translate.z, o->local.scale, o->world.translate.x,
                    o->world.translate.y, o->world.translate.z, r[0][0], r[0][1], r[0][2], r[1][0], r[1][1], r[1][2], o->worldBound.fRadius, o->GetAppCulled(),
                    node ? node->children.size() : 0, chain.empty() ? " none" : chain);
            };
            const auto* const bytes = reinterpret_cast<const std::byte*>(menu.get());
            for (std::ptrdiff_t at = 0x10; at < 0x300; at += 8) {
                const void* const p = *reinterpret_cast<const void* const*>(bytes + at);
                const std::string type = TypeName(p);
                if (!type.empty()) { describe(std::format("+{:#x}", at), p, type); continue; }
                if (reinterpret_cast<std::uintptr_t>(p) % 8 || !Readable(p, 0x80)) continue;
                for (std::ptrdiff_t in = 0; in < 0x80; in += 8) {
                    const void* const q = *reinterpret_cast<const void* const*>(reinterpret_cast<const std::byte*>(p) + in);
                    const std::string t2 = TypeName(q);
                    if (!t2.empty()) describe(std::format("+{:#x} -> +{:#x}", at, in), q, t2);
                }
            }
        }

        std::chrono::steady_clock::time_point g_actWatchUntil{}, g_actWatchFrom{};

        std::chrono::steady_clock::time_point g_hpWatchUntil{};

        // id 2240613, the fCombatHitConeAngle test called at 2236862 +0x47E; a blocking target blocks only hits that pass it
        using Cone_t = bool(void*, void*, void*, float, void*, std::uint8_t);
        bool g_noCone = false;
        REL::THook<Cone_t>* g_coneHook = nullptr;
        bool HookedCone(void* a_target, void* a_attacker, void* a_r8, float a_mult, void* a_out, std::uint8_t a_flag)
        {
            const bool in = (*g_coneHook)(a_target, a_attacker, a_r8, a_mult, a_out, a_flag);
            auto* const t = static_cast<RE::TESObjectREFR*>(a_target);
            auto* const at = static_cast<RE::TESObjectREFR*>(a_attacker);
            REX::INFO("debug: blockfor: the hit's cone test, {:X} on {:X} (x{:.2f}): {}", at ? at->GetFormID() : 0, t ? t->GetFormID() : 0, a_mult, in ? "inside" : "outside");
            return in;
        }

        void HookCone()
        {
            static bool s_done = false;
            if (s_done) return;
            s_done = true;
            static REL::THook<Cone_t> cone{ "the hit's cone test", REL::ID{ 2236862 }, 0x47E, &HookedCone };
            g_coneHook = &cone;
            REX::INFO("debug: blockfor: the hit's cone test {}", g_noCone ? "left alone (nocone)" :
                callsite::CallsTo(2236862, 0x47E, 2240613) && cone.Init() && cone.Enable() ? "hooked" : "not hooked");
        }

        void RunCommands(const std::string& a_list)
        {
            std::string_view rest = a_list;
            while (!rest.empty()) {
                const auto semi = rest.find(';');
                auto cmd = config::trim(rest.substr(0, semi));
                rest.remove_prefix(semi == std::string_view::npos ? rest.size() : semi + 1);
                if (cmd.empty()) continue;
                if (cmd == "ngvr.where") { where::Log("console"); continue; }
                // also takes a load-order hex form id, since sTimedCommands can't hold the '|' of plugin|id
                if (constexpr std::string_view gm = "ngvr.gunmod "; cmd.starts_with(gm)) {
                    std::string args(config::trim(cmd.substr(gm.size())));
                    const bool off = args.ends_with(" off");
                    if (off) args = std::string(config::trim(std::string_view(args).substr(0, args.size() - 4)));
                    const auto bar = args.find('|');
                    auto* const handler = RE::TESDataHandler::GetSingleton();
                    auto* const form = bar == std::string::npos ? RE::TESForm::GetFormByID(static_cast<std::uint32_t>(std::strtoul(args.c_str(), nullptr, 16)))
                                       : handler ? handler->LookupForm(static_cast<std::uint32_t>(std::strtoul(args.c_str() + bar + 1, nullptr, 16)) & 0xFFFFFF, args.substr(0, bar))
                                                 : nullptr;
                    const auto result = gunmods::Change(form ? form->As<RE::BGSMod::Attachment::Mod>() : nullptr, !off);
                    REX::INFO("debug: gunmod {}{}: {}{}", args, off ? " off" : "", result.done ? "" : "not done: ", result.why);
                    continue;
                }
                if (constexpr std::string_view qm = "ngvr.queuemod "; cmd.starts_with(qm)) {
                    std::string args(config::trim(cmd.substr(qm.size())));
                    const bool off = args.ends_with(" off");
                    if (off) args = std::string(config::trim(std::string_view(args).substr(0, args.size() - 4)));
                    auto* const player = RE::PlayerCharacter::GetSingleton();
                    const auto gun = player ? equipped::InHand(player) : equipped::Weapon{};
                    std::string said = "no gun drawn";
                    if (gun) reload::QueueGunMod(gun.form->GetFormID(), static_cast<std::uint32_t>(std::strtoul(args.c_str(), nullptr, 16)), !off, said);
                    REX::INFO("debug: queuemod {}{}: {}", args, off ? " off" : "", said);
                    continue;
                }
                if (cmd == "ngvr.gunmods") {
                    REX::INFO("debug: the gun in hand's stacks: {}", gunmods::StacksInHand());
                    continue;
                }
                if (cmd == "ngvr.equipother") {
                    auto* const player = RE::PlayerCharacter::GetSingleton();
                    auto* const manager = RE::ActorEquipManager::GetSingleton();
                    const auto gun = player ? equipped::InHand(player) : equipped::Weapon{};
                    std::string said = "no gun drawn";
                    if (gun && manager && player->inventoryList) {
                        said = "no other stack";
                        RE::TESBoundObject* object = nullptr;
                        RE::BSTSmartPointer<RE::TBO_InstanceData> instance;
                        std::uint32_t index = 0, chosen = 0;
                        {
                            const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
                            for (auto& entry : player->inventoryList->data) {
                                if (entry.object != gun.form) continue;
                                for (auto* stack = entry.stackData.get(); stack && index < 16; stack = stack->nextStack.get(), ++index) {
                                    if (!stack->GetCount() || stack->IsEquipped()) continue;
                                    object = entry.object;
                                    chosen = index;
                                    if (stack->extra)
                                        if (const auto* extra = stack->extra->GetByType<RE::ExtraInstanceData>()) instance = extra->data;
                                    break;
                                }
                                break;
                            }
                        }
                        if (object) {
                            const RE::BGSObjectInstance what(object, instance.get());
                            const bool answered = manager->EquipObject(player, what, chosen, 1, nullptr, false, false, true, true, false);
                            said = std::format("stack {} equipped (answered {})", chosen, answered);
                        }
                    }
                    REX::INFO("debug: equipother: {}", said);
                    continue;
                }
                // runs on the thread the [WeaponTest] keys' work runs on
                if (constexpr std::string_view wt = "ngvr.wt "; cmd.starts_with(wt)) {
                    const std::string args(config::trim(cmd.substr(wt.size())));
                    REX::INFO("debug: wt {}: {}", args, weapontest::Command(args));
                    continue;
                }
                // the game's UseQuickkeyItem misses this key: it reads the inventory interface, which the Pip-Boy's own favouriting updates
                if (constexpr std::string_view fav = "ngvr.fav "; cmd.starts_with(fav)) {
                    const std::string args(config::trim(cmd.substr(fav.size())));
                    std::uint32_t id = 0;
                    int index = -1;
                    const auto space = args.find(' ');
                    std::from_chars(args.data(), args.data() + (space == std::string::npos ? args.size() : space), id, 16);
                    if (space != std::string::npos) std::from_chars(args.data() + space + 1, args.data() + args.size(), index);
                    auto* const player = RE::PlayerCharacter::GetSingleton();
                    bool set = false;
                    if (player && player->inventoryList && index >= 0 && index < 12) {
                        const RE::BSAutoWriteLock lock{ player->inventoryList->rwLock };
                        for (auto& entry : player->inventoryList->data) {
                            for (auto* stack = entry.stackData.get(); stack; stack = stack->nextStack.get()) {
                                if (!stack->extra) continue;
                                const auto* had = stack->extra->GetByType<RE::ExtraFavorite>();
                                if (had && had->quickkeyIndex == index) stack->extra->ClearFavorite();
                                if (!set && entry.object && entry.object->GetFormID() == id && stack->GetCount()) { stack->extra->SetFavorite(static_cast<char>(index)); set = true; }
                            }
                        }
                    }
                    REX::INFO("debug: fav {:08X} as quick key {}: {}", id, index, set ? "set" : "not carried with extra data, or no such key");
                    continue;
                }
                if (cmd == "ngvr.favcross") { quick::OpenFavouritesCross("the console"); continue; }
                if (constexpr std::string_view help = "ngvr.help "; cmd.starts_with(help)) {
                    const std::string arg(config::trim(cmd.substr(help.size())));
                    const auto id = static_cast<std::uint32_t>(std::strtoul(arg.c_str(), nullptr, 16));
                    auto* const message = RE::TESForm::GetFormByID<RE::BGSMessage>(id);
                    // the help message manager's show, as Message.ShowAsHelpMessage calls it (flat 1.11.240 only)
                    using show_t = void(void*, RE::BGSMessage*, const RE::BSFixedString&, float, float, std::int32_t, const RE::BSFixedString&, std::int32_t);
                    static REL::Relocation<show_t*> show{ REL::Offset{ 0x104be30 } };
                    static REL::Relocation<void**> manager{ REL::Offset{ 0x31f0ac8 } };
                    const RE::BSFixedString event(std::format("ngvr{:06X}", id).c_str()), context("");
                    const bool shown = message && *manager.get();
                    if (shown) show(*manager.get(), message, event, 6.0f, 1.0f, 1, context, 0);
                    REX::INFO("debug: help message {:06X}: {}", id, !message ? "no such message" : shown ? "shown" : "no help message manager");
                    continue;
                }
                if (constexpr std::string_view show = "ngvr.showmenu "; cmd.starts_with(show)) {
                    const std::string name(config::trim(cmd.substr(show.size())));
                    const bool queued = QueueMenuMessage(name.c_str(), 1);
                    REX::INFO("debug: showing the menu '{}'{}", name, queued ? "" : ": no message queue");
                    continue;
                }
                if (constexpr std::string_view act = "ngvr.act "; cmd.starts_with(act)) {
                    const std::string name(config::trim(cmd.substr(act.size())));
                    auto* const action = RE::TESForm::GetFormByEditorID<RE::BGSAction>(RE::BSFixedString(name.c_str()));
                    auto* const me = RE::PlayerCharacter::GetSingleton();
                    const bool done = action && me && me->PerformAction(action, nullptr);
                    REX::INFO("debug: act {}: {}; blocking {}", name, !action ? "no such action" : done ? "performed" : "refused", me && me->GetBlocking() ? 1 : 0);
                    g_actWatchUntil = std::chrono::steady_clock::now() + std::chrono::seconds(3);
                    g_actWatchFrom = std::chrono::steady_clock::now();
                    continue;
                }
                if (constexpr std::string_view bf = "ngvr.blockfor "; cmd.starts_with(bf)) {
                    const std::string n(config::trim(cmd.substr(bf.size())));
                    float secs = 0;
                    std::from_chars(n.data(), n.data() + n.size(), secs);
                    g_noCone = n.ends_with("nocone");
                    HookCone();
                    block::ForceFor(secs);
                    auto* const me = RE::PlayerCharacter::GetSingleton();
                    REX::INFO("debug: blockfor {} s; the player's blocking now {}", secs, me && me->GetBlocking() ? 1 : 0);
                    continue;
                }
                if (constexpr std::string_view hw = "ngvr.hpwatch "; cmd.starts_with(hw)) {
                    const std::string n(config::trim(cmd.substr(hw.size())));
                    float secs = 0;
                    std::from_chars(n.data(), n.data() + n.size(), secs);
                    g_hpWatchUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int>(secs * 1000));
                    REX::INFO("debug: hpwatch {} s", secs);
                    continue;
                }
                if (cmd == "ngvr.refflags") {
                    auto* const me = RE::PlayerCharacter::GetSingleton();
                    auto* const tes = RE::TES::GetSingleton();
                    std::map<std::string, std::pair<int, int>> byType, byFile;
                    std::string misc;
                    int miscs = 0;
                    if (me && tes)
                        tes->ForEachReferenceInRange(me->data.location, 1400.0f, [&](RE::TESObjectREFR* a_ref) {
                            auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
                            if (!base) return RE::BSContainer::ForEachResult::kContinue;
                            auto& c = byType[std::string(base->GetFormTypeString())];
                            ++((a_ref->GetFormFlags() & 0x400) ? c.first : c.second);
                            // the plugin that made it is file 0; the one whose record wins is file -1
                            const auto* const first = a_ref->GetFile(0);
                            const auto* const last = a_ref->GetFile(-1);
                            const auto name = [](const RE::TESFile* a_f) {
                                return a_f ? std::format("{}{}{}", a_f->GetFilename(), a_f->IsLight() ? " light" : "", a_f->flags.any(RE::TESFile::RecordFlag::kMaster) ? " master" : "")
                                           : std::string("none");
                            };
                            auto& f = byFile[first == last ? name(first) : name(first) + " < " + name(last)];
                            ++((a_ref->GetFormFlags() & 0x400) ? f.first : f.second);
                            if (base->GetFormType() == RE::ENUM_FORM_ID::kMISC && miscs++ < 8)
                                misc += std::format(" {:08X} (base {:08X}) {:08X};", a_ref->GetFormID(), base->GetFormID(), a_ref->GetFormFlags());
                            return RE::BSContainer::ForEachResult::kContinue;
                        });
                    std::string types;
                    for (const auto& [t, c] : byType) types += std::format(" {} {}/{};", t, c.first, c.first + c.second);
                    std::string files;
                    for (const auto& [t, c] : byFile) files += std::format(" {} {}/{};", t, c.first, c.first + c.second);
                    REX::INFO("debug: refs within 14 m, persistent of all by base type:{} by plugin (made < wins):{} loose things:{}", types, files, misc.empty() ? " none" : misc);
                    continue;
                }
                if (constexpr std::string_view prid = "ngvr.prid "; cmd.starts_with(prid)) {
                    const std::string hex(config::trim(cmd.substr(prid.size())));
                    std::uint32_t id = 0;
                    if (hex != "actor") std::from_chars(hex.data(), hex.data() + hex.size(), id, 16);
                    float distance = 0;
                    auto* const ref = hex == "actor" || id ? NearestOf(id, distance) : nullptr;
                    auto* const base = ref ? ref->GetObjectReference() : nullptr;
                    REX::INFO("debug: prid {}: {}", hex == "actor" ? std::string("actor") : std::format("{:08X}", id),
                        ref ? std::format("{:08X} (base {:08X}), {:.0f} units away, form flags {:08X}", ref->GetFormID(), base ? base->GetFormID() : 0, distance, ref->GetFormFlags())
                            : std::string("none within 20 m"));
                    if (ref) RE::Console::ExecuteCommand(std::format("prid {:08X}", ref->GetFormID()).c_str());
                    continue;
                }
                if (constexpr std::string_view withref = "ngvr.withref "; cmd.starts_with(withref)) {
                    const std::string args(config::trim(cmd.substr(withref.size())));
                    const auto space = args.find(' ');
                    const std::string hex = args.substr(0, space);
                    std::string line = space == std::string::npos ? std::string() : std::string(config::trim(args.substr(space + 1)));
                    std::uint32_t id = 0;
                    std::from_chars(hex.data(), hex.data() + hex.size(), id, 16);
                    float distance = 0;
                    auto* const ref = id ? NearestOf(id, distance) : nullptr;
                    if (!ref || line.empty()) {
                        REX::INFO("debug: withref {}: {}", hex, ref ? "no command" : "none within 20 m");
                        continue;
                    }
                    const std::string refId = std::format("{:08X}", ref->GetFormID());
                    for (auto at = line.find("{ref}"); at != std::string::npos; at = line.find("{ref}", at + refId.size())) line.replace(at, 5, refId);
                    REX::INFO("debug: withref {:08X}: {}", id, line);
                    RE::Console::ExecuteCommand(line.c_str());
                    continue;
                }
                if (constexpr std::string_view rewire = "ngvr.rewire "; cmd.starts_with(rewire)) {
                    const std::string hex(config::trim(cmd.substr(rewire.size())));
                    std::uint32_t id = 0;
                    std::from_chars(hex.data(), hex.data() + hex.size(), id, 16);
                    float distance = 0;
                    auto* const ref = id ? NearestOf(id, distance) : nullptr;
                    auto* const links = ref && ref->extraList ? ref->extraList->GetByType<RE::ExtraPowerLinks>() : nullptr;
                    int rebuilt = 0;
                    if (links) {
                        for (const auto& link : links->powerLinks) {
                            auto* const wire = RE::TESForm::GetFormByID<RE::TESObjectREFR>(link.formID);
                            auto* const base = wire ? wire->GetObjectReference() : nullptr;
                            REX::INFO("debug: rewire: {:08X} links to {:08X} (type {}), base {:08X}", ref->GetFormID(), link.formID, link.linkType, base ? base->GetFormID() : 0);
                            if (wire) { wire->RebuildBendableSpline(true, nullptr); ++rebuilt; }
                        }
                    }
                    REX::INFO("debug: rewire {:08X}: {}", id, !ref ? std::string("none within 20 m") : !links ? std::format("{:08X} has no power links", ref->GetFormID()) : std::format("{:08X}, {} wires rebuilt", ref->GetFormID(), rebuilt));
                    continue;
                }
                if (constexpr std::string_view nudge = "ngvr.nudge "; cmd.starts_with(nudge)) {
                    const auto name = config::trim(cmd.substr(nudge.size()));
                    const auto said = workshop::Nudge(name);
                    REX::INFO("debug: nudge {}: {}", name, said.empty() ? std::string("no such nudge") : said);
                    continue;
                }
                // nearest by base form, since the console's placeatme doesn't say which reference it made
                if (constexpr std::string_view pick = "ngvr.pickup "; cmd.starts_with(pick)) {
                    const std::string hex(config::trim(cmd.substr(pick.size())));
                    std::uint32_t id = 0;
                    std::from_chars(hex.data(), hex.data() + hex.size(), id, 16);
                    auto* const me = RE::PlayerCharacter::GetSingleton();
                    auto* const tes = RE::TES::GetSingleton();
                    RE::TESObjectREFR* best = nullptr;
                    float bestDistance = 0;
                    if (me && tes && id) {
                        tes->ForEachReferenceInRange(me->data.location, 1400.0f, [&](RE::TESObjectREFR* a_ref) {
                            auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
                            if (base && base->GetFormID() == id && !a_ref->IsDeleted() && !a_ref->IsDisabled()) {
                                const float d = a_ref->data.location.GetDistance(me->data.location);
                                if (!best || d < bestDistance) { best = a_ref; bestDistance = d; }
                            }
                            return RE::BSContainer::ForEachResult::kContinue;
                        });
                    }
                    const bool took = best && best->ActivateRef(me, nullptr, 1, false, false, false);
                    REX::INFO("debug: pick up {:08X}: {}", id, best ? std::format("{:08X}, {:.0f} units away, {}", best->GetFormID(), bestDistance, took ? "activated" : "not activated") : std::string("none within 20 m"));
                    continue;
                }
                if (constexpr std::string_view ontop = "ngvr.ontop "; cmd.starts_with(ontop)) {
                    const std::string args(config::trim(cmd.substr(ontop.size())));
                    std::uint32_t ids[2]{};
                    float units = 0;
                    const char* at = args.data();
                    const char* const end = args.data() + args.size();
                    for (auto& id : ids) {
                        while (at < end && *at == ' ') ++at;
                        at = std::from_chars(at, end, id, 16).ptr;
                    }
                    while (at < end && *at == ' ') ++at;
                    std::from_chars(at, end, units);
                    auto* const me = RE::PlayerCharacter::GetSingleton();
                    auto* const tes = RE::TES::GetSingleton();
                    RE::TESObjectREFR* best[2]{};
                    if (me && tes && ids[0] && ids[1]) {
                        float bestDistance[2]{};
                        tes->ForEachReferenceInRange(me->data.location, 1400.0f, [&](RE::TESObjectREFR* a_ref) {
                            auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
                            if (!base || a_ref->IsDeleted() || a_ref->IsDisabled()) return RE::BSContainer::ForEachResult::kContinue;
                            for (int i = 0; i < 2; ++i) {
                                const float d = a_ref->data.location.GetDistance(me->data.location);
                                if (base->GetFormID() == ids[i] && (!best[i] || d < bestDistance[i])) { best[i] = a_ref; bestDistance[i] = d; }
                            }
                            return RE::BSContainer::ForEachResult::kContinue;
                        });
                    }
                    if (!best[0] || !best[1]) { REX::INFO("debug: on top: {:X} or {:X} isn't within 20 m", ids[0], ids[1]); continue; }
                    const auto to = best[1]->data.location;
                    REX::INFO("debug: on top: {:08X} set {:.1f} units above {:08X} at ({:.1f} {:.1f} {:.1f})", best[0]->GetFormID(), units, best[1]->GetFormID(), to.x, to.y, to.z);
                    for (const auto& [axis, value] : { std::pair{ 'x', to.x }, std::pair{ 'y', to.y }, std::pair{ 'z', to.z + units } })
                        RE::Console::ExecuteCommand(std::format("{:08X}.setpos {} {:.2f}", best[0]->GetFormID(), axis, value).c_str());
                    continue;
                }
                if (cmd == "ngvr.terminal") {
                    DumpTerminals();
                    continue;
                }
                if (cmd == "ngvr.cullfp") {
                    auto* const me = RE::PlayerCharacter::GetSingleton();
                    auto* const fp = me ? me->firstPerson3D.get() : nullptr;
                    if (fp) fp->SetAppCulled(true);
                    REX::INFO("debug: the first person's root {}", fp ? "culled" : "not there");
                    continue;
                }
                // flags word set raw, not by SetAppCulled, as another thread's late write-back leaves it
                if (cmd == "ngvr.cullfpraw") {
                    auto* const me = RE::PlayerCharacter::GetSingleton();
                    auto* const fp = me ? me->firstPerson3D.get() : nullptr;
                    if (fp) *reinterpret_cast<volatile std::uint64_t*>(reinterpret_cast<std::uint8_t*>(fp) + 0x108) |= 1;
                    REX::INFO("debug: the first person's root's culled bit {}", fp ? "set in its flags word" : "not set: no root");
                    continue;
                }
                if (cmd == "ngvr.bookmenu") {
                    DumpBookMenu();
                    continue;
                }
                // flag 0x10 teaches a perk, 0x8 read, by Skyrim's layout
                if (constexpr std::string_view bk = "ngvr.book "; cmd.starts_with(bk)) {
                    const std::string hex(config::trim(cmd.substr(bk.size())));
                    std::uint32_t id = 0;
                    std::from_chars(hex.data(), hex.data() + hex.size(), id, 16);
                    auto* const book = RE::TESForm::GetFormByID<RE::TESObjectBOOK>(id);
                    auto* const me = RE::PlayerCharacter::GetSingleton();
                    if (!book || !me) { REX::INFO("debug: book {:08X}: not a book", id); continue; }
                    const auto flags = static_cast<std::uint8_t>(book->data.flags);
                    auto* const perk = (flags & 0x10) ? book->data.teaches.perk : nullptr;
                    REX::INFO("debug: book {:08X}: the player has {}; flags {:#04x}; teaches {}{}", id, me->GetInventoryObjectCount(book), flags,
                        perk ? std::format("perk {:08X} '{}'", perk->GetFormID(), perk->GetFormEditorID()) : std::string("no perk"),
                        perk ? std::format(", the player's rank in it {}", me->GetPerkRank(perk)) : std::string());
                    continue;
                }
                REX::INFO("debug: console '{}'", cmd);
                RE::Console::ExecuteCommand(std::string(cmd).c_str());
            }
        }
    }

    namespace
    {
        // printf id 2248591 (0x14103c0c0, ConsoleLog::Print) passes its finished line to AddString 2248593 at +0xA0
        REL::THook<void(void*, const char*)>* g_consoleHook = nullptr;
        void HookedConsoleLine(void* a_log, const char* a_line)
        {
            if (a_line) {
                std::string_view line{ a_line };
                while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.remove_suffix(1);
                REX::INFO("console: {}", line);
            }
            (*g_consoleHook)(a_log, a_line);
        }
    }

    // id 2284929 AddMessage at 0x141a89630; queue pointer id 4796377 at 0x1430e8b20, as the game's call at 0x1402d42c1 loads them
    bool QueueMenuMessage(const char* a_menu, int a_type)
    {
        auto* const queue = *reinterpret_cast<RE::UIMessageQueue**>(REL::ID{ 4796377 }.address());
        if (!queue) return false;
        using AddMessage = void (*)(RE::UIMessageQueue*, const RE::BSFixedString&, RE::UI_MESSAGE_TYPE);
        static REL::Relocation<AddMessage> add{ REL::ID{ 2284929 } };
        add(queue, RE::BSFixedString(a_menu), static_cast<RE::UI_MESSAGE_TYPE>(a_type));
        return true;
    }

    void InstallConsoleLog()
    {
        if (!GetSettings().logConsole) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("debug: the console log is only known for 1.11.240"); return; }
        const auto site = REL::Relocation<std::uintptr_t>{ REL::ID{ 2248591 } }.address() + 0xA0;
        if (!callsite::Is(site, REL::ID{ 2248593 }.address())) { REX::WARN("debug: the console's print isn't where expected; no console log"); return; }
        static REL::THook<void(void*, const char*)> hook{ "console log", REL::ID{ 2248591 }, 0xA0, &HookedConsoleLine };
        g_consoleHook = &hook;
        REX::INFO("debug: console log {}", hook.Init() && hook.Enable() ? "on" : "FAILED");
    }

    namespace
    {
        // slot 1 SetPosition of vtable id 366547 (0x142679cb8, RTTI .?AVBSXAudio2AudioListener@@), function at 0x141649eb0
        REL::THookVFT<void(RE::BSXAudio2AudioListener*, const RE::NiPoint3&)>* g_listenerHook = nullptr;
        std::mutex   g_listenerMutex;
        RE::NiPoint3 g_listenerAt{};
        bool         g_listenerSeen = false;
        void HookedListenerSetPosition(RE::BSXAudio2AudioListener* a_this, const RE::NiPoint3& a_pos)
        {
            (*g_listenerHook)(a_this, a_pos);
            { std::scoped_lock l(g_listenerMutex); g_listenerAt = a_pos; g_listenerSeen = true; }
            if (!GetSettings().logListener) return;
            static auto s_last = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (now - s_last < std::chrono::seconds(1)) return;
            s_last = now;
            const auto dist = [](const RE::NiPoint3& a, const RE::NiPoint3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); };
            RE::NiPoint3 player{}, camera{};
            if (auto* p = RE::PlayerCharacter::GetSingleton()) player = p->data.location;
            if (auto* c = RE::PlayerCamera::GetSingleton(); c && c->cameraRoot) camera = c->cameraRoot->world.translate;
            const auto& f = a_this->m_frontOrientation;
            const auto& t = a_this->m_topOrientation;
            const auto& x = a_this->m_x3DListener;
            REX::INFO("debug: the sound listener at ({:.1f} {:.1f} {:.1f}), front ({:.2f} {:.2f} {:.2f}) top ({:.2f} {:.2f} {:.2f}); the player at ({:.1f} {:.1f} {:.1f}), {:.1f} off; the camera root at ({:.1f} {:.1f} {:.1f}), {:.1f} off; X3DAudio's: at ({:.1f} {:.1f} {:.1f}), front ({:.2f} {:.2f} {:.2f}) top ({:.2f} {:.2f} {:.2f}) velocity ({:.1f} {:.1f} {:.1f})",
                a_pos.x, a_pos.y, a_pos.z, f.x, f.y, f.z, t.x, t.y, t.z, player.x, player.y, player.z, dist(a_pos, player), camera.x, camera.y, camera.z, dist(a_pos, camera),
                x.position.x, x.position.y, x.position.z, x.orientFront.x, x.orientFront.y, x.orientFront.z, x.orientTop.x, x.orientTop.y, x.orientTop.z, x.velocity.x, x.velocity.y, x.velocity.z);
        }
    }

    namespace
    {
        // import from X3DAudio1_7.dll, which is Wine's own under Proton
        using X3DCalculate = void(__stdcall*)(const std::uint8_t*, const REX::W32::X3DAUDIO_LISTENER*, const REX::W32::X3DAUDIO_EMITTER*, std::uint32_t, REX::W32::X3DAUDIO_DSP_SETTINGS*);
        X3DCalculate g_x3dCalculate = nullptr;
        // set at an explosion's first update by its log, under g_blastMutex
        std::chrono::steady_clock::time_point                                         g_blastUntil{};
        float                                                                         g_blastDistance = 0.0f;
        int                                                                           g_blastSaid = 0;
        std::unordered_map<const void*, std::chrono::steady_clock::time_point>        g_blastEmitters;
        std::mutex                                                                    g_blastMutex;
        void __stdcall HookedX3DCalculate(const std::uint8_t* a_instance, const REX::W32::X3DAUDIO_LISTENER* a_listener, const REX::W32::X3DAUDIO_EMITTER* a_emitter, std::uint32_t a_flags,
            REX::W32::X3DAUDIO_DSP_SETTINGS* a_dsp)
        {
            g_x3dCalculate(a_instance, a_listener, a_emitter, a_flags, a_dsp);
            if (!a_listener || !a_emitter || !a_dsp) return;
            const auto& l = a_listener->position;
            const auto& e = a_emitter->position;
            const float d = std::sqrt((e.x - l.x) * (e.x - l.x) + (e.y - l.y) * (e.y - l.y) + (e.z - l.z) * (e.z - l.z));
            const int kind = d < 400.0f ? 0 : d > 800.0f ? 1 : -1;
            static std::chrono::steady_clock::time_point s_last[2]{};
            static int s_said[2]{};
            bool blast = false;
            {
                std::scoped_lock l2(g_blastMutex);
                const auto now = std::chrono::steady_clock::now();
                // emitters as far off as the blast are taken as its own sounds, so they bypass the rate limit below
                if (now < g_blastUntil && std::abs(d - g_blastDistance) < 60.0f && g_blastSaid < 30) {
                    auto& seen = g_blastEmitters[a_emitter];
                    if (seen == std::chrono::steady_clock::time_point{} || now - seen > std::chrono::milliseconds(400)) { seen = now; ++g_blastSaid; blast = true; }
                }
                if (!blast) {
                    if (kind < 0 || s_said[kind] >= 60 || now - s_last[kind] < std::chrono::milliseconds(500)) return;
                    s_last[kind] = now;
                    ++s_said[kind];
                }
            }
            const auto points = [](const REX::W32::X3DAUDIO_DISTANCE_CURVE* a_curve) {
                if (!a_curve || !a_curve->points) return std::string("default");
                std::string out;
                for (std::uint32_t i = 0; i < a_curve->pointCount && i < 8; ++i) out += std::format("{}{:.2f}:{:.2f}", i ? " " : "", a_curve->points[i].distance, a_curve->points[i].dspSetting);
                return out;
            };
            float sum = 0.0f, most = 0.0f;
            const std::uint32_t n = a_dsp->srcChannelCount * a_dsp->dstChannelCount;
            if (a_dsp->matrixCoefficients && (a_flags & 1))
                for (std::uint32_t i = 0; i < n && i < 64; ++i) { sum += a_dsp->matrixCoefficients[i]; most = std::max(most, a_dsp->matrixCoefficients[i]); }
            REX::INFO("debug: X3DAudio, {} {} {:.0f} units off: flags {:#x}, channels {} to {}, scaler {:.1f}, inner radius {:.1f}, curve {}; got matrix sum {:.4f} most {:.4f}, distance {:.1f}, delay {:.4f}, doppler {:.3f}; "
                      "LPF direct {:.3f} (curve {}), LPF reverb {:.3f} (curve {}), reverb {:.3f} (curve {}), LFE curve {}",
                blast ? "the blast's emitter" : "an emitter", static_cast<const void*>(a_emitter), d, a_flags, a_dsp->srcChannelCount, a_dsp->dstChannelCount, a_emitter->curveDistanceScaler,
                a_emitter->innerRadius, points(a_emitter->volumeCurve), sum, most, a_dsp->emitterToListenerDistance, a_dsp->delayTimes && (a_flags & 2) ? a_dsp->delayTimes[0] : -1.0f,
                a_dsp->dopplerFactor, a_dsp->lpfDirectCoefficient, points(a_emitter->lpfDirectCurve), a_dsp->lpfReverbCoefficient, points(a_emitter->lpfReverbCurve), a_dsp->reverbLevel,
                points(a_emitter->reverbCurve), points(a_emitter->lfeCurve));
        }
    }

    namespace
    {
        // slot 0x0C of vtable id 40050, 0x14164e490, puts X3DAudio results on the voice at +0x220; voice slots: Wine's XAudio2SourceVoice_Vtbl
        struct VoiceLog
        {
            float                                         volume = -1.0f;
            std::array<std::pair<const void*, float>, 4>  sends{};
            float                                         filter = -1.0f;
            int                                           starts = 0;
            int                                           stops = 0;
            int                                           wma = -1;
            std::string                                   other;
            void Note(std::string_view a_name, const std::string& a_args)
            {
                const auto at = other.find(std::string(a_name) + "#");
                if (at == std::string::npos) { other += std::format(" {}#1({})", a_name, a_args); return; }
                const auto end = other.find(' ', at + 1);
                const auto hash = at + a_name.size() + 1;
                const int count = std::atoi(other.c_str() + hash) + 1;
                other.replace(at, (end == std::string::npos ? other.size() : end) - at, std::format("{}#{}({})", a_name, count, a_args));
            }
        };
        std::mutex                                  g_voiceMutex;
        std::unordered_map<const void*, VoiceLog>   g_voices;
        using VoiceSetVolume = long(__stdcall*)(void*, float, std::uint32_t);
        using VoiceSetOutputMatrix = long(__stdcall*)(void*, void*, std::uint32_t, std::uint32_t, const float*, std::uint32_t);
        using VoiceSetOutputFilter = long(__stdcall*)(void*, void*, const float*, std::uint32_t);   // params are XAUDIO2_FILTER_PARAMETERS: type, frequency, 1/Q
        using VoiceStartStop = long(__stdcall*)(void*, std::uint32_t, std::uint32_t);
        VoiceSetVolume       g_voiceSetVolume = nullptr;
        VoiceSetOutputMatrix g_voiceSetOutputMatrix = nullptr;
        VoiceSetOutputFilter g_voiceSetOutputFilter = nullptr;
        VoiceStartStop       g_voiceStart = nullptr;
        VoiceStartStop       g_voiceStop = nullptr;
        long __stdcall HookedVoiceSetVolume(void* a_voice, float a_volume, std::uint32_t a_operation)
        {
            bool pcm = false;
            { std::scoped_lock l(g_voiceMutex); auto& v = g_voices[a_voice]; v.volume = a_volume; pcm = v.wma == 0; }
            if (pcm && GetSettings().soundTest == 2) a_volume = 0.0f;
            return g_voiceSetVolume(a_voice, a_volume, a_operation);
        }
        long __stdcall HookedVoiceSetOutputMatrix(void* a_voice, void* a_destination, std::uint32_t a_sources, std::uint32_t a_destinations, const float* a_matrix, std::uint32_t a_operation)
        {
            float sum = 0.0f;
            for (std::uint32_t i = 0; a_matrix && i < a_sources * a_destinations && i < 64; ++i) sum += a_matrix[i];
            {
                std::scoped_lock l(g_voiceMutex);
                auto& sends = g_voices[a_voice].sends;
                auto it = std::find_if(sends.begin(), sends.end(), [&](auto& a_send) { return a_send.first == a_destination; });
                if (it == sends.end()) it = std::find_if(sends.begin(), sends.end(), [](auto& a_send) { return a_send.first == nullptr; });
                if (it != sends.end()) *it = { a_destination ? a_destination : reinterpret_cast<void*>(1), sum };
            }
            return g_voiceSetOutputMatrix(a_voice, a_destination, a_sources, a_destinations, a_matrix, a_operation);
        }
        long __stdcall HookedVoiceSetOutputFilter(void* a_voice, void* a_destination, const float* a_parameters, std::uint32_t a_operation)
        {
            if (a_parameters) { std::scoped_lock l(g_voiceMutex); g_voices[a_voice].filter = a_parameters[1]; }
            if (GetSettings().soundTest == 1) return 0;
            return g_voiceSetOutputFilter(a_voice, a_destination, a_parameters, a_operation);
        }
        void* g_voiceOther[32]{};
        void NoteVoice(void* a_voice, std::string_view a_name, const std::string& a_args) { std::scoped_lock l(g_voiceMutex); g_voices[a_voice].Note(a_name, a_args); }
        long __stdcall HookedVoiceSetOutputVoices(void* a_voice, const std::uint32_t* a_sends)
        {
            std::string args = a_sends ? std::format("{}", a_sends[0]) : "null";
            if (a_sends && a_sends[0]) {
                const auto* list = *reinterpret_cast<const std::uint8_t* const*>(reinterpret_cast<const std::uint8_t*>(a_sends) + 8);   // {flags, pad, voice} each 16 bytes
                for (std::uint32_t i = 0; list && i < a_sends[0] && i < 4; ++i)
                    args += std::format(" {:#x}:{}", *reinterpret_cast<const std::uint32_t*>(list + i * 16), *reinterpret_cast<void* const*>(list + i * 16 + 8));
            }
            NoteVoice(a_voice, "outputs", args);
            return reinterpret_cast<long(__stdcall*)(void*, const std::uint32_t*)>(g_voiceOther[1])(a_voice, a_sends);
        }
        long __stdcall HookedVoiceSetEffectChain(void* a_voice, const std::uint32_t* a_chain)
        {
            NoteVoice(a_voice, "chain", a_chain ? std::format("{}", a_chain[0]) : "null");
            return reinterpret_cast<long(__stdcall*)(void*, const std::uint32_t*)>(g_voiceOther[2])(a_voice, a_chain);
        }
        long __stdcall HookedVoiceEnableEffect(void* a_voice, std::uint32_t a_index, std::uint32_t a_operation)
        {
            NoteVoice(a_voice, "enable", std::format("{}", a_index));
            return reinterpret_cast<long(__stdcall*)(void*, std::uint32_t, std::uint32_t)>(g_voiceOther[3])(a_voice, a_index, a_operation);
        }
        long __stdcall HookedVoiceDisableEffect(void* a_voice, std::uint32_t a_index, std::uint32_t a_operation)
        {
            NoteVoice(a_voice, "disable", std::format("{}", a_index));
            return reinterpret_cast<long(__stdcall*)(void*, std::uint32_t, std::uint32_t)>(g_voiceOther[4])(a_voice, a_index, a_operation);
        }
        long __stdcall HookedVoiceSetEffectParameters(void* a_voice, std::uint32_t a_index, const void* a_parameters, std::uint32_t a_size, std::uint32_t a_operation)
        {
            std::string args = std::format("{} {}b", a_index, a_size);
            for (std::uint32_t i = 0; a_parameters && i * 4 < a_size && i < 6; ++i) args += std::format(" {:.3f}", static_cast<const float*>(a_parameters)[i]);
            NoteVoice(a_voice, "effect", args);
            return reinterpret_cast<long(__stdcall*)(void*, std::uint32_t, const void*, std::uint32_t, std::uint32_t)>(g_voiceOther[6])(a_voice, a_index, a_parameters, a_size, a_operation);
        }
        long __stdcall HookedVoiceSetFilterParameters(void* a_voice, const float* a_parameters, std::uint32_t a_operation)
        {
            NoteVoice(a_voice, "filter", a_parameters ? std::format("{} {:.3f} {:.3f}", *reinterpret_cast<const std::int32_t*>(a_parameters), a_parameters[1], a_parameters[2]) : "null");
            return reinterpret_cast<long(__stdcall*)(void*, const float*, std::uint32_t)>(g_voiceOther[8])(a_voice, a_parameters, a_operation);
        }
        long __stdcall HookedVoiceSetChannelVolumes(void* a_voice, std::uint32_t a_count, const float* a_volumes, std::uint32_t a_operation)
        {
            std::string args = std::format("{}", a_count);
            for (std::uint32_t i = 0; a_volumes && i < a_count && i < 4; ++i) args += std::format(" {:.3f}", a_volumes[i]);
            NoteVoice(a_voice, "channels", args);
            return reinterpret_cast<long(__stdcall*)(void*, std::uint32_t, const float*, std::uint32_t)>(g_voiceOther[14])(a_voice, a_count, a_volumes, a_operation);
        }
        // buffers are XAUDIO2_BUFFER {flags, bytes, data, play begin, play length, ...} and XAUDIO2_BUFFER_WMA {cumulative bytes per packet, packet count}
        long __stdcall HookedVoiceSubmitSourceBuffer(void* a_voice, const std::uint32_t* a_buffer, const std::uint32_t* a_wma)
        {
            if (a_buffer) {
                { std::scoped_lock l(g_voiceMutex); g_voices[a_voice].wma = a_wma ? 1 : 0; }
                if (GetSettings().soundTest == 2 && !a_wma && g_voiceSetVolume) g_voiceSetVolume(a_voice, 0.0f, 0);
                const auto* data = *reinterpret_cast<const std::int16_t* const*>(a_buffer + 2);
                int nonzero = 0;
                for (std::uint32_t i = 0; !a_wma && data && i < a_buffer[1] / 2 && i < 4096; ++i) nonzero += data[i] != 0;
                NoteVoice(a_voice, "submit", std::format("{:#x} {}b from {} for {}{}{}", a_buffer[0], a_buffer[1], a_buffer[4], a_buffer[5],
                    a_wma ? std::format(" wma {} packets", a_wma[2]) : std::string{}, a_wma ? std::string{} : std::format(", {} of the first 4096 nonzero", nonzero)));
            }
            return reinterpret_cast<long(__stdcall*)(void*, const std::uint32_t*, const std::uint32_t*)>(g_voiceOther[21])(a_voice, a_buffer, a_wma);
        }
        long __stdcall HookedVoiceSetFrequencyRatio(void* a_voice, float a_ratio, std::uint32_t a_operation)
        {
            NoteVoice(a_voice, "ratio", std::format("{:.3f}", a_ratio));
            return reinterpret_cast<long(__stdcall*)(void*, float, std::uint32_t)>(g_voiceOther[26])(a_voice, a_ratio, a_operation);
        }
        long __stdcall HookedVoiceStart(void* a_voice, std::uint32_t a_flags, std::uint32_t a_operation)
        {
            { std::scoped_lock l(g_voiceMutex); ++g_voices[a_voice].starts; }
            return g_voiceStart(a_voice, a_flags, a_operation);
        }
        long __stdcall HookedVoiceStop(void* a_voice, std::uint32_t a_flags, std::uint32_t a_operation)
        {
            { std::scoped_lock l(g_voiceMutex); ++g_voices[a_voice].stops; }
            return g_voiceStop(a_voice, a_flags, a_operation);
        }
        void HookVoice(void* a_voice)
        {
            static std::once_flag s_once;
            std::call_once(s_once, [a_voice] {
                auto** const vtbl = *reinterpret_cast<void***>(a_voice);
                std::uint32_t old = 0;
                if (!REX::W32::VirtualProtect(&vtbl[0], 27 * sizeof(void*), 0x04 /*PAGE_READWRITE*/, &old)) { REX::WARN("debug: the XAudio2 voice's methods can't be hooked"); return; }
                const std::pair<int, void*> others[]{ { 1, &HookedVoiceSetOutputVoices }, { 2, &HookedVoiceSetEffectChain }, { 3, &HookedVoiceEnableEffect },
                    { 4, &HookedVoiceDisableEffect }, { 6, &HookedVoiceSetEffectParameters }, { 8, &HookedVoiceSetFilterParameters },
                    { 14, &HookedVoiceSetChannelVolumes }, { 21, &HookedVoiceSubmitSourceBuffer }, { 26, &HookedVoiceSetFrequencyRatio } };
                for (auto& [slot, hook] : others) { g_voiceOther[slot] = vtbl[slot]; vtbl[slot] = hook; }
                g_voiceSetOutputFilter = reinterpret_cast<VoiceSetOutputFilter>(vtbl[10]);
                g_voiceSetVolume = reinterpret_cast<VoiceSetVolume>(vtbl[12]);
                g_voiceSetOutputMatrix = reinterpret_cast<VoiceSetOutputMatrix>(vtbl[16]);
                g_voiceStart = reinterpret_cast<VoiceStartStop>(vtbl[19]);
                g_voiceStop = reinterpret_cast<VoiceStartStop>(vtbl[20]);
                vtbl[10] = reinterpret_cast<void*>(&HookedVoiceSetOutputFilter);
                vtbl[12] = reinterpret_cast<void*>(&HookedVoiceSetVolume);
                vtbl[16] = reinterpret_cast<void*>(&HookedVoiceSetOutputMatrix);
                vtbl[19] = reinterpret_cast<void*>(&HookedVoiceStart);
                vtbl[20] = reinterpret_cast<void*>(&HookedVoiceStop);
                REX::W32::VirtualProtect(&vtbl[0], 27 * sizeof(void*), old, &old);
                REX::INFO("debug: the XAudio2 voice's methods hooked (vtable {})", static_cast<const void*>(vtbl));
            });
        }

        // only under g_blastMutex: the blasts of the current 2 s window
        std::vector<std::uint32_t> g_blastSoundIDs;
        std::vector<float>         g_blastDistances;
        REL::THookVFT<void(RE::BSGameSound*)>* g_soundAttenuationHook = nullptr;
        void HookedSoundAttenuation(RE::BSGameSound* a_this)
        {
            (*g_soundAttenuationHook)(a_this);
            if (!a_this) return;
            const auto base = reinterpret_cast<std::uintptr_t>(a_this);
            void* const voice = *reinterpret_cast<void**>(base + 0x220);
            if (voice) HookVoice(voice);
            RE::NiPoint3 listener{};
            { std::scoped_lock l(g_listenerMutex); listener = g_listenerAt; }
            const auto& e = a_this->emitterPosition;
            const float d = std::sqrt((e.x - listener.x) * (e.x - listener.x) + (e.y - listener.y) * (e.y - listener.y) + (e.z - listener.z) * (e.z - listener.z));
            {
                static std::unordered_map<const void*, std::chrono::steady_clock::time_point> s_seen;
                static int s_said = 0;
                std::scoped_lock l(g_blastMutex);
                const auto now = std::chrono::steady_clock::now();
                if (now >= g_blastUntil) { s_said = 0; s_seen.clear(); return; }
                const bool ours = std::find(g_blastSoundIDs.begin(), g_blastSoundIDs.end(), a_this->soundID) != g_blastSoundIDs.end();
                if (!ours && std::none_of(g_blastDistances.begin(), g_blastDistances.end(), [d](float a_d) { return std::abs(d - a_d) < 60.0f; })) return;
                auto& seen = s_seen[a_this];
                if (s_said >= 60 || (seen != std::chrono::steady_clock::time_point{} && now - seen < std::chrono::milliseconds(400))) return;
                seen = now;
                ++s_said;
            }
            VoiceLog v{};
            if (voice) { std::scoped_lock l(g_voiceMutex); if (auto it = g_voices.find(voice); it != g_voices.end()) v = it->second; }
            std::string sends;
            for (auto& [to, sum] : v.sends) if (to) sends += std::format(" {}:{:.4f}", to, sum);
            const auto u16 = [base](std::uintptr_t a_off) { return *reinterpret_cast<const std::uint16_t*>(base + a_off); };
            REX::INFO("debug: blast sound {:#x} {}: emitter {:.0f} units off, effective distance {:.0f}; volume {:.3f}; millibels descriptor {} fade {} past-reach {} BA {}; "
                      "flags {:#x} output {:#x}; its voice {}: volume {:.4f}, matrices{}, low-pass {:.3f}, started {} stopped {};{}",
                a_this->soundID, static_cast<const void*>(a_this), d, a_this->effectiveDistance, a_this->volume, u16(0xB4), u16(0xB6), u16(0xB8), u16(0xBA),
                a_this->flags.underlying(), a_this->outputFlags, voice, v.volume, sends.empty() ? " none" : sends, v.filter, v.starts, v.stops, v.other.empty() ? " nothing else" : v.other);
        }
    }

    namespace
    {
        // slot 0xC7 Update of vtable id 1408942 (0x14257c7f0, RTTI .?AVExplosion@@), function at 0x140e265d0
        REL::THookVFT<void(RE::Explosion*, float)>* g_explosionHook = nullptr;
        void HookedExplosionUpdate(RE::Explosion* a_this, float a_delta)
        {
            const float before = a_this ? a_this->age : 0.0f;
            (*g_explosionHook)(a_this, a_delta);
            if (!a_this) return;
            const float age = a_this->age;
            const bool first = a_this->frameCount <= 1 && before == 0.0f;
            if (!first && !(before < 0.5f && age >= 0.5f)) return;
            static int s_said = 0;
            if (s_said++ > 40) return;
            RE::NiPoint3 listener{};
            bool seen = false;
            { std::scoped_lock l(g_listenerMutex); listener = g_listenerAt; seen = g_listenerSeen; }
            const auto& at = a_this->data.location;
            const float dx = at.x - listener.x, dy = at.y - listener.y, dz = at.z - listener.z;
            if (first) {
                std::scoped_lock l(g_blastMutex);
                const auto now = std::chrono::steady_clock::now();
                if (now >= g_blastUntil) { g_blastSaid = 0; g_blastEmitters.clear(); g_blastSoundIDs.clear(); g_blastDistances.clear(); }
                g_blastUntil = now + std::chrono::seconds(2);
                g_blastDistance = std::sqrt(dx * dx + dy * dy + dz * dz);
                for (auto& h : a_this->soundHandles)
                    if (g_blastSoundIDs.size() < 32 && std::find(g_blastSoundIDs.begin(), g_blastSoundIDs.end(), h.soundID) == g_blastSoundIDs.end()) g_blastSoundIDs.push_back(h.soundID);
                if (g_blastDistances.size() < 16) g_blastDistances.push_back(g_blastDistance);
            }
            auto* const base = a_this->GetObjectReference();
            auto* const expl = base ? base->As<RE::BGSExplosion>() : nullptr;
            const auto id = [](const RE::TESForm* a_form) { return a_form ? a_form->GetFormID() : 0u; };
            std::string handles;
            for (auto& h : a_this->soundHandles) handles += std::format(" {:#x}:{}{}", h.soundID, static_cast<int>(h.state), h.soundID != 0xFFFFFFFF && h.IsPlaying() ? " playing" : "");
            RE::NiPoint3 node = at;
            if (auto* const obj = a_this->Get3D()) node = obj->world.translate;
            REX::INFO("debug: explosion {:08X} ({:08X}) age {:.2f}: at ({:.0f} {:.0f} {:.0f}), its 3D at ({:.0f} {:.0f} {:.0f}), {:.0f} units from the listener{}; sounds {:08X} and {:08X}, level {}; audio lifetime {:.2f}, flags {:#x}; handles{}",
                id(a_this), id(base), age, at.x, at.y, at.z, node.x, node.y, node.z, std::sqrt(dx * dx + dy * dy + dz * dz), seen ? "" : " (none seen yet)", id(expl ? expl->data.sound1 : nullptr),
                id(expl ? expl->data.sound2 : nullptr), expl ? static_cast<int>(expl->data.soundLevel.underlying()) : -1, a_this->audioLifetime, a_this->flags.underlying(), handles.empty() ? " none" : handles);
        }
    }

    void InstallListenerLog()
    {
        const auto& s = GetSettings();
        if (!s.logListener && !s.logExplosions) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("debug: the listener log is only known for 1.11.240"); return; }
        static REL::THookVFT<void(RE::BSXAudio2AudioListener*, const RE::NiPoint3&)> hook{ "BSXAudio2AudioListener::SetPosition",
            REL::Offset{ RE::VTABLE::BSXAudio2AudioListener[0].offset() }, 1, &HookedListenerSetPosition };
        g_listenerHook = &hook;
        REX::INFO("debug: listener log {}", hook.Init() && hook.Enable() ? "on" : "FAILED");
        if (s.logListener) {
            const auto old = REX::FModule::GetExecutingModule().SetImportFunctionPointer("X3DAudioCalculate", "X3DAudio1_7.dll", reinterpret_cast<void*>(&HookedX3DCalculate));
            g_x3dCalculate = reinterpret_cast<X3DCalculate>(old);
            REX::INFO("debug: X3DAudioCalculate import {}", old ? "hooked" : "NOT FOUND");
        }
        if (!s.logExplosions) return;
        static REL::THookVFT<void(RE::Explosion*, float)> explosion{ "Explosion::Update", REL::Offset{ RE::VTABLE::Explosion[0].offset() }, 0xC7, &HookedExplosionUpdate };
        g_explosionHook = &explosion;
        REX::INFO("debug: explosion log {}", explosion.Init() && explosion.Enable() ? "on" : "FAILED");
        if (!s.logListener) return;
        static REL::THookVFT<void(RE::BSGameSound*)> attenuation{ "BSXAudio2GameSound::Unk_0C", REL::Offset{ RE::VTABLE::BSXAudio2GameSound[0].offset() }, 0x0C, &HookedSoundAttenuation };
        g_soundAttenuationHook = &attenuation;
        REX::INFO("debug: sound attenuation log {}", attenuation.Init() && attenuation.Enable() ? "on" : "FAILED");
    }

    std::atomic<bool> g_loadedEver{ false };
    void DebugGameLoaded()
    {
        g_loadedTime = std::chrono::steady_clock::now();
        g_loadedEver = true;
        if (GetSettings().loadedCommands.empty()) return;
        g_loadedPending = true;
    }

    float DebugSecondsSinceLoad()
    {
        if (!g_loadedEver) return -1;
        return std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count();
    }

    bool DryPresses()
    {
        const float after = GetSettings().dryPressesAfter;
        if (after <= 0) return false;
        const float t = DebugSecondsSinceLoad();
        static bool s_said = false;
        const bool dry = t >= after;
        if (dry && !s_said) { s_said = true; REX::INFO("debug: dry presses from now on ([Debug] fDryPressesAfterSeconds {:.1f})", after); }
        return dry;
    }

    bool DryClick(bool a_down, const char* a_where)
    {
        if (!DryPresses()) return a_down;
        static bool s_was = false;
        if (a_down != s_was) { s_was = a_down; REX::INFO("debug: dry: the laser's click {} into {}", a_down ? "down" : "up", a_where); }
        return false;
    }

    namespace
    {
        using HarnessPresentFn = long(__stdcall*)(void*, std::uint32_t, std::uint32_t);
        HarnessPresentFn g_harnessPresent = nullptr;
        long __stdcall HookedHarnessPresent(void* a_swapChain, std::uint32_t a_sync, std::uint32_t a_flags)
        {
            // a console new game sends no load message, so the first in-cell frame outside main and loading menus stands in
            static bool s_loaded = false;
            if (!s_loaded) {
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* ui = RE::UI::GetSingleton();
                if (player && player->parentCell && ui && !menus::IsOpen(ui, RE::BSFixedString("MainMenu")) && !menus::IsOpen(ui, RE::BSFixedString("LoadingMenu"))) {
                    s_loaded = true;
                    REX::INFO("harness: the player is in a cell; the game counts as loaded");
                    DebugGameLoaded();
                }
            }
            DebugFrame();
            return g_harnessPresent(a_swapChain, a_sync, a_flags);
        }
    }

    bool InstallHarnessPresentHook()
    {
        auto* rd = RE::BSGraphics::GetRendererData();
        if (!rd || !rd->renderWindow[0].swapChain) { REX::ERROR("harness: no swap chain yet"); return false; }
        // slot 8 is Present: IUnknown 0-2, IDXGIObject 3-6, IDXGIDeviceSubObject 7, as InstallPresentHook
        auto** const vtable = *reinterpret_cast<void***>(rd->renderWindow[0].swapChain);
        std::uint32_t old = 0;
        if (!REX::W32::VirtualProtect(&vtable[8], sizeof(void*), 0x04 /*PAGE_READWRITE*/, &old)) { REX::ERROR("harness: VirtualProtect failed"); return false; }
        g_harnessPresent = reinterpret_cast<HarnessPresentFn>(vtable[8]);
        vtable[8] = reinterpret_cast<void*>(&HookedHarnessPresent);
        REX::W32::VirtualProtect(&vtable[8], sizeof(void*), old, &old);
        REX::INFO("harness: Present hooked; nothing else of NGVR is in");
        return true;
    }

    void DebugFrame()
    {
        const auto& s = GetSettings();
        auto* task = F4SE::GetTaskInterface();
        if (!task) return;
        if (const auto now = std::chrono::steady_clock::now(); now < g_hpWatchUntil) {
            static float s_was = -1;
            auto* const me = RE::PlayerCharacter::GetSingleton();
            const auto* const hp = RE::ActorValue::GetSingleton()->health;
            if (me && hp) {
                const float v = me->GetActorValue(*hp);
                if (s_was >= 0 && v < s_was - 0.01f)
                    REX::INFO("debug: hpwatch: health {:.1f} to {:.1f} (lost {:.1f}); NGVR's block {}, the player's blocking {}", s_was, v,
                        s_was - v, block::Raised() ? 1 : 0, me->GetBlocking() ? 1 : 0);
                s_was = v;
            }
        }
        if (const auto now = std::chrono::steady_clock::now(); now < g_actWatchUntil) {
            static std::chrono::steady_clock::time_point s_said{};
            if (now - s_said >= std::chrono::milliseconds(100)) {
                s_said = now;
                auto* const me = RE::PlayerCharacter::GetSingleton();
                REX::INFO("debug: act: {:.2f} s after, blocking {}, wants to block {}", std::chrono::duration<float>(now - g_actWatchFrom).count(), me && me->GetBlocking() ? 1 : 0,
                    me && me->wantBlocking ? 1 : 0);
            }
        }
        if (g_loadedPending && std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count() >= s.loadedDelaySeconds) {
            g_loadedPending = false;
            REX::INFO("debug: game loaded {} s ago; running [Debug] sLoadedCommands", s.loadedDelaySeconds);
            task->AddTask([cmds = s.loadedCommands] { RunCommands(cmds); });
        }
        static bool s_laterDone = false;
        if (!s_laterDone && !s.laterCommands.empty() && g_loadedEver && std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count() >= s.laterDelaySeconds) {
            s_laterDone = true;
            REX::INFO("debug: game loaded {} s ago; running [Debug] sLaterCommands", s.laterDelaySeconds);
            task->AddTask([cmds = s.laterCommands] { RunCommands(cmds); });
        }
        static std::size_t s_timedAt = 0;
        if (g_loadedEver && s_timedAt < s.timedCommands.size()) {
            const std::string_view rest = std::string_view{ s.timedCommands }.substr(s_timedAt);
            const auto colon = rest.find(':');
            if (colon == std::string_view::npos) s_timedAt = s.timedCommands.size();
            else {
                float when = 0;
                std::from_chars(rest.data(), rest.data() + colon, when);
                if (std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count() >= when) {
                    const auto bar = rest.find('|');
                    const std::string command{ rest.substr(colon + 1, bar == std::string_view::npos ? std::string_view::npos : bar - colon - 1) };
                    s_timedAt = bar == std::string_view::npos ? s.timedCommands.size() : s_timedAt + bar + 1;
                    REX::INFO("debug: at {} s, {}", when, command);
                    task->AddTask([command] { RunCommands(command); });
                }
            }
        }
        static std::size_t s_settingAt = 0;
        if (g_loadedEver && s_settingAt < s.timedSettings.size()) {
            const std::string_view rest = std::string_view{ s.timedSettings }.substr(s_settingAt);
            const auto colon = rest.find(':');
            if (colon == std::string_view::npos) s_settingAt = s.timedSettings.size();
            else {
                float when = 0;
                std::from_chars(rest.data(), rest.data() + colon, when);
                if (std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count() >= when) {
                    const auto bar = rest.find('|');
                    const std::string_view change = rest.substr(colon + 1, bar == std::string_view::npos ? std::string_view::npos : bar - colon - 1);
                    s_settingAt = bar == std::string_view::npos ? s.timedSettings.size() : s_settingAt + bar + 1;
                    const auto eq = change.find('='), dot = change.substr(0, eq).rfind('.');   // a section may hold dots (HandHud.Health)
                    REX::INFO("debug: at {} s, the setting {}", when, change);
                    if (dot != std::string_view::npos && eq != std::string_view::npos && dot < eq)
                        ApplySetting(change.substr(0, dot), change.substr(dot + 1, eq - dot - 1), change.substr(eq + 1));
                    else REX::WARN("debug: '{}' isn't Section.key=value", change);
                    if (s_settingAt >= s.timedSettings.size() && s.saveTimedSettings) SaveSettings();
                }
            }
        }
        if (s.startupCommands.empty() && s.quitAfterSeconds <= 0) return;
        if (!g_started) {
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !menus::IsOpen(ui, RE::BSFixedString("MainMenu"))) { g_menuFrames = 0; return; }
            if (++g_menuFrames < s.startupDelayFrames) return;
            g_started = true;
            g_startTime = std::chrono::steady_clock::now();
            REX::INFO("debug: main menu up for {} frames; running [Debug] sStartupCommands", s.startupDelayFrames);
            task->AddTask([cmds = s.startupCommands] { RunCommands(cmds); });
            return;
        }
        if (s.quitAfterSeconds > 0 && !g_quit) {
            const auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - g_startTime).count();
            if (elapsed >= s.quitAfterSeconds) {
                g_quit = true;
                REX::INFO("debug: {:.0f} s since the startup commands; quitting (qqq)", elapsed);
                task->AddTask([] { RE::Console::ExecuteCommand("qqq"); });
            }
        }
    }
}
