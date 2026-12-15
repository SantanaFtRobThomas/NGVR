#include "AimBlock.h"
#include "AimBlockLogic.h"
#include "ArmorSpeed.h"
#include "CallSite.h"
#include "EquippedWeapon.h"
#include "Config.h"
#include "Reload.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string_view>

// in VR the gun is in the hand, so raising it to sights is wrong; FO4VR has no aim button
namespace ngvr::aimblock
{
    namespace
    {
        REL::THookVFT<void(RE::AttackBlockHandler*, const RE::ButtonEvent*)>* g_hook = nullptr;
        std::atomic<std::int64_t> g_drawSince{ 0 };

        // the player's action call (id 2234796) takes the singleton, a default object index (id 4796209, forms from +0x20) and 2
        using PerformAction_t = bool(void*, std::uint32_t, std::uint32_t);
        REL::THook<PerformAction_t>* g_actHook[3]{};
        int g_actLogged = 0;

        bool LoggedAction(int a_which, void* a_this, std::uint32_t a_index, std::uint32_t a_how)
        {
            const bool ok = (*g_actHook[a_which])(a_this, a_index, a_how);
            if (g_actLogged < 40) {
                ++g_actLogged;
                auto* const objects = reinterpret_cast<RE::TESForm* const*>(REL::ID{ 4796209 }.address() + 0x20);
                RE::TESForm* const form = a_index < 0x400 ? objects[a_index] : nullptr;
                auto* const player = RE::PlayerCharacter::GetSingleton();
                REX::INFO("aim: bLogBlock: the {} asks for default object {:#x} ({} {:08X}), mode {}: {}; the player wants to block {}", a_which == 2 ? "hold" : a_which ? "release" : "press",
                    a_index, form ? form->GetFormEditorID() : "none", form ? form->GetFormID() : 0, a_how, ok ? "performed" : "refused", player && player->wantBlocking ? 1 : 0);
            }
            return ok;
        }
        // the game sets wantBlocking only on blockStart and clears it on blockStop (re/text.asm 0x140cecc82 to 0x140cecd98)
        using GraphEvent_t = std::uint32_t(void*, const RE::BSAnimationGraphEvent&, void*);
        GraphEvent_t* g_graphEventOld = nullptr;
        std::chrono::steady_clock::time_point g_graphLogUntil{}, g_graphLogFrom{};
        int g_graphLogged = 0;

        std::uint32_t HookedGraphEvent(void* a_this, const RE::BSAnimationGraphEvent& a_event, void* a_source)
        {
            const auto now = std::chrono::steady_clock::now();
            if (now < g_graphLogUntil && g_graphLogged < 60) {
                ++g_graphLogged;
                auto* const player = RE::PlayerCharacter::GetSingleton();
                REX::INFO("aim: bLogBlock: {:.2f} s after the press, the player's graph event '{}' ('{}'); the graph's blocking {}, wants to block {}",
                    std::chrono::duration<float>(now - g_graphLogFrom).count(), a_event.tag.c_str(), a_event.payload.c_str(), player && player->GetBlocking() ? 1 : 0,
                    player && player->wantBlocking ? 1 : 0);
            }
            static int s_logged = 0;
            if (GetSettings().logGraphEvents && s_logged < 3000) {
                ++s_logged;
                const auto gun = reload::GunGraphState();
                REX::INFO("graph: '{}' ('{}'){} ([Debug] bLogGraphEvents)", a_event.tag.c_str(), a_event.payload.c_str(), gun.empty() ? std::string() : "; the gun's graph: " + gun);
            }
            // the game's own instant-equip event, sent on the main thread after this event's handling
            if (GetSettings().skipEquipAnimation && std::string_view(a_event.tag.c_str()) == "BeginWeaponDraw")
                if (auto* const task = F4SE::GetTaskInterface())
                    task->AddTask([] {
                        auto* const player = RE::PlayerCharacter::GetSingleton();
                        if (!player) return;
                        const bool ok = static_cast<RE::IAnimationGraphManagerHolder*>(player)->NotifyAnimationGraphImpl(RE::BSFixedString("g_weapForceEquipInstant"));
                        static int s_said = 0;
                        if (s_said < 20) {
                            ++s_said;
                            REX::INFO("hands: the draw's equip animation skipped: g_weapForceEquipInstant {} ([Hands] bSkipEquipAnimation)", ok ? "taken" : "refused");
                        }
                    });
            // initiateStart ends a draw with or without the equip skip, so the faster draw ends there
            {
                const std::string_view tag(a_event.tag.c_str());
                if (tag == "BeginWeaponDraw") armorspeed::DrawFaster(true, "a draw begins");
                else if (tag == "initiateStart") armorspeed::DrawFaster(false, "the draw is done ('initiateStart')");
                else if (tag == "BeginWeaponSheathe") armorspeed::DrawFaster(false, "the weapon is being put away");
                if (tag == "BeginWeaponDraw") g_drawSince = std::chrono::steady_clock::now().time_since_epoch().count();
                else if (tag == "initiateStart" || tag == "BeginWeaponSheathe") g_drawSince = 0;
            }
            // this sink is the game's own handling (0x140cab9a0, SoundPlay via 0x140528200): a held event goes no further; 0 is kContinue
            if (reload::HoldsGraphEvent(a_event.tag.c_str(), a_event.payload.c_str())) return 0;
            return g_graphEventOld(a_this, a_event, a_source);
        }

        // the BSTEventSink<BSAnimationGraphEvent> at +0x38, ProcessEvent slot 1; hooked once the player exists
        void HookGraphEventsOf(RE::PlayerCharacter* a_player)
        {
            static bool s_tried = false;
            if (s_tried || !a_player) return;
            s_tried = true;
            auto** const vtable = *reinterpret_cast<void***>(reinterpret_cast<std::uintptr_t>(a_player) + 0x38);
            std::uint32_t old = 0;
            if (!REX::W32::VirtualProtect(&vtable[1], sizeof(void*), 0x04, &old)) { REX::WARN("aim: couldn't hook the player's graph events ([Melee] bLogBlock, [Debug] bLogGraphEvents)"); return; }
            g_graphEventOld = reinterpret_cast<GraphEvent_t*>(vtable[1]);
            vtable[1] = reinterpret_cast<void*>(&HookedGraphEvent);
            REX::W32::VirtualProtect(&vtable[1], sizeof(void*), old, &old);
            REX::INFO("aim: the player's graph events hooked (vtable {:#x}) ([Melee] bLogBlock, [Debug] bLogGraphEvents)", reinterpret_cast<std::uintptr_t>(vtable) - REX::FModule::GetExecutingModule().GetBaseAddress());
        }

        bool ActionPress(void* a_this, std::uint32_t a_index, std::uint32_t a_how) { return LoggedAction(0, a_this, a_index, a_how); }
        bool ActionRelease(void* a_this, std::uint32_t a_index, std::uint32_t a_how) { return LoggedAction(1, a_this, a_index, a_how); }
        // held past fInitialPowerAttackDelay:Controls (0.3 s), the hold step asks for a power attack
        bool ActionHold(void* a_this, std::uint32_t a_index, std::uint32_t a_how) { return LoggedAction(2, a_this, a_index, a_how); }
        Gate g_gate;
        int  g_logged = 0;

        bool GunDrawn(RE::PlayerCharacter* a_player)
        {
            if (!a_player || !a_player->GetWeaponMagicDrawn()) return false;
            return static_cast<bool>(equipped::Find(a_player, [](const equipped::Weapon& a_w) { return equipped::TypeOf(a_w) == RE::WEAPON_TYPE::kGun; }));
        }

        void HookedButton(RE::AttackBlockHandler* a_this, const RE::ButtonEvent* a_event)
        {
            if (a_event && std::string_view(a_event->QUserEvent().c_str()) == "SecondaryAttack") {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                const bool down = a_event->value != 0.0f;
                const bool fresh = down && a_event->heldDownSecs == 0.0f;
                const bool gun = GunDrawn(player);
                const auto& set = GetSettings();
                if (set.meleeLogBlock && fresh) {
                    HookGraphEventsOf(player);
                    g_actLogged = g_graphLogged = 0;   // the caps are each press's
                    g_graphLogFrom = std::chrono::steady_clock::now();
                    g_graphLogUntil = g_graphLogFrom + std::chrono::seconds(4);
                }
                const bool drawn = player && player->GetWeaponMagicDrawn();
                const bool swallow = Swallow(g_gate, down, fresh, gun ? set.blockAim : drawn && !set.meleeBlocks);
                // gun state 6 is sighted, 8 firing sighted: proof whether the game raised the gun
                static bool s_loggedThisHold = false;
                if (!down || fresh) s_loggedThisHold = false;
                if (down && a_event->heldDownSecs >= 0.5f && !s_loggedThisHold && g_logged < 8 && player) {
                    s_loggedThisHold = true;
                    ++g_logged;
                    // the game's block is a one-shot of about 0.72 s: wantBlocking follows only blockStart, which the player's graph never sends
                    REX::INFO("aim: SecondaryAttack held {:.2f} s, a gun {}, {}; the player's gun state {}, wants to block {}", a_event->heldDownSecs,
                        gun ? "drawn" : drawn ? "not drawn, fists or a melee weapon out" : "not drawn", swallow ? "kept from the game" : "passed to the game",
                        static_cast<int>(player->gunState), player->wantBlocking ? 1 : 0);
                }
                static float s_blockSaidAt = -1;
                if (fresh) s_blockSaidAt = -1;
                if (set.meleeLogBlock && player && down && a_event->heldDownSecs - s_blockSaidAt >= 0.25f && g_actLogged < 40) {
                    s_blockSaidAt = a_event->heldDownSecs;
                    ++g_actLogged;
                    REX::INFO("aim: bLogBlock: held {:.2f} s, the graph's blocking {}, wants to block {}", a_event->heldDownSecs, player->GetBlocking() ? 1 : 0,
                        player->wantBlocking ? 1 : 0);
                }
                if (swallow) return;
            }
            (*g_hook)(a_this, a_event);
        }
    }

    void HookGraphEvents() { HookGraphEventsOf(RE::PlayerCharacter::GetSingleton()); }

    bool Drawing()
    {
        const std::int64_t since = g_drawSince.load();
        if (since == 0) return false;
        // capped at 2 s, as a draw whose graph never sends initiateStart would otherwise last forever
        const auto age = std::chrono::steady_clock::now().time_since_epoch() - std::chrono::steady_clock::duration(since);
        return age < std::chrono::seconds(2);
    }

    void Install()
    {
        static REL::THookVFT<void(RE::AttackBlockHandler*, const RE::ButtonEvent*)> hook{ "AttackBlockHandler::OnButtonEvent",
            REL::Offset{ RE::VTABLE::AttackBlockHandler[0].offset() }, 8, &HookedButton };
        g_hook = &hook;
        hook.Init();
        const bool ok = hook.Enable();
        if (GetSettings().meleeLogBlock) {
            static REL::THook<PerformAction_t> press{ "the aim press's action", REL::ID{ 2234843 }, 0xAB, &ActionPress };
            static REL::THook<PerformAction_t> release{ "the aim release's action", REL::ID{ 2234892 }, 0x208, &ActionRelease };
            g_actHook[0] = &press;
            static REL::THook<PerformAction_t> hold{ "the aim hold's action", REL::ID{ 2234895 }, 0x89, &ActionHold };
            g_actHook[1] = &release;
            g_actHook[2] = &hold;
            for (auto* h : { &press, &release, &hold }) {
                const bool where = h == &press ? callsite::CallsTo(2234843, 0xAB, 2234796) : h == &release ? callsite::CallsTo(2234892, 0x208, 2234796) :
                    callsite::CallsTo(2234895, 0x89, 2234796);
                REX::INFO("aim: bLogBlock: {} {}", h == &press ? "the press's action call" : h == &release ? "the release's action call" : "the hold's action call",
                    !where ? "isn't where expected; not hooked" : h->Init() && h->Enable() ? "hooked" : "not hooked");
            }
        }
        REX::INFO("aim: AttackBlockHandler::OnButtonEvent vtable hook {} (bBlockAim={}, [Melee] bBlocks={})", ok ? "installed" : "FAILED", GetSettings().blockAim ? 1 : 0,
            GetSettings().meleeBlocks ? 1 : 0);
    }
}
