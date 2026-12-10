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

// The game's aim is its SecondaryAttack user event (ControlMap: right mouse button, the pad's left trigger), handled by
// AttackBlockHandler: with a gun out it raises the gun to its sights and narrows the view, with fists or a melee weapon it blocks.
// In VR the gun is where the controller is, so raising it is wrong, and the narrower view also narrows the cull for a moment.
// FO4VR has no aim button: its sights come from looking down the gun (bDoVrIronSightsCheck:VRInput and the
// fHmdToWeaponAngleEnter...ConeDegrees settings in Fallout4VR.exe). So the event is kept from the handler while a gun is drawn.
// [Melee] bBlocks=0 keeps it with fists or a melee weapon out too: the block raises the weapon, plays a sound and moves the view
// (the user's play test, 2026-11-12).
//
// AttackBlockHandler's vtable in 1.11.240: 0x142571c50, from the address library (ID 1001789) and, independently, from its own RTTI
// (the complete object locator before it names .?AUAttackBlockHandler@@, type descriptor 0x14300c640, RTTI ID 4849136). Its slots
// follow BSInputEventUser (RE/B/BSInputEventUser.h): 8 is OnButtonEvent, 0x140ddf5a0.
namespace ngvr::aimblock
{
    namespace
    {
        REL::THookVFT<void(RE::AttackBlockHandler*, const RE::ButtonEvent*)>* g_hook = nullptr;
        // Drawing(): the steady clock's count at the player's last BeginWeaponDraw, 0 once its initiateStart (or a sheathe) comes.
        std::atomic<std::int64_t> g_drawSince{ 0 };

        // [Melee] bLogBlock: the action AttackBlockHandler's SecondaryAttack step (2234892) asks the player to perform as the button goes down
        // (its press step, 2234843, +0xAB: default object 0x21) and up (+0x208: 0x23), through the player's action call (2234796: the
        // singleton, a default object's index, 2), and the answer.
        // The index is into the game's default objects (4796209, a form each from +0x20), the action's form (re/text.asm 0x140308100).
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
        // [Melee] bLogBlock: the player's animation graph events (its BSTEventSink<BSAnimationGraphEvent> at +0x38, slot 1, ProcessEvent),
        // logged for 4 s from each SecondaryAttack press: which event the block's action brought, and which ended it. The game sets
        // wantBlocking only for ActionLeftAttack's "blockStart" and clears it for ActionLeftRelease's "blockStop" (re/text.asm 0x140cecc82 to
        // 0x140cecd98, the strings at 0x14256a3b0 and 0x14256a3c0).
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
                // With the gun's own graph's state where it has one (the Laser Musket's charge, reload::GunGraphState).
                const auto gun = reload::GunGraphState();
                REX::INFO("graph: '{}' ('{}'){} ([Debug] bLogGraphEvents)", a_event.tag.c_str(), a_event.payload.c_str(), gun.empty() ? std::string() : "; the gun's graph: " + gun);
            }
            // [Hands] bSkipEquipAnimation: as a draw begins, the game's own instant-equip event to the player's graph, on the main thread
            // after this event's handling (the console's "player.sae g_weapForceEquipInstant" 0.1 s into the draw: ready 6 ms after it, eqd1).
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
            // [Hands] fEquipAnimationSpeed: the draw's animation faster from its start till the graph's 'initiateStart', which ends a draw
            // with or without the skip (the M249's 1.53 s after BeginWeaponDraw either way, eqm1 and eqm2; the SG550's 0.52 s, eqg1).
            {
                const std::string_view tag(a_event.tag.c_str());
                if (tag == "BeginWeaponDraw") armorspeed::DrawFaster(true, "a draw begins");
                else if (tag == "initiateStart") armorspeed::DrawFaster(false, "the draw is done ('initiateStart')");
                else if (tag == "BeginWeaponSheathe") armorspeed::DrawFaster(false, "the weapon is being put away");
                // Drawing(): the same window, for [Reload] bMeasureAfterDraw.
                if (tag == "BeginWeaponDraw") g_drawSince = std::chrono::steady_clock::now().time_since_epoch().count();
                else if (tag == "initiateStart" || tag == "BeginWeaponSheathe") g_drawSince = 0;
            }
            // [Reload] bBoltHoldsShot: the game's bolt cycle's sounds and casing after a shot wait for the hand. This sink is the game's
            // handling of the event for the player (0x140cab9a0: the reference's part first, 0x140528200, whose 0x140323090 plays a
            // SoundPlay; then the actor's own), so a held event goes no further. 0: kContinue.
            if (reload::HoldsGraphEvent(a_event.tag.c_str(), a_event.payload.c_str())) return 0;
            return g_graphEventOld(a_this, a_event, a_source);
        }

        // Once, at the first press: the player exists by then. Its vtable for that base is read off the object.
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
        // And the hold's (2234895 +0x89): held past fInitialPowerAttackDelay:Controls (0.3 s) it asks for a power attack.
        bool ActionHold(void* a_this, std::uint32_t a_index, std::uint32_t a_how) { return LoggedAction(2, a_this, a_index, a_how); }
        Gate g_gate;
        int  g_logged = 0;

        // A gun in the player's hands and out: not fists, a melee weapon or a grenade.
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
                // [Melee] bBlocks=0: with fists or a melee weapon out the event is the block, kept from the game as a gun's aim is.
                const auto& set = GetSettings();
                if (set.meleeLogBlock && fresh) {
                    HookGraphEventsOf(player);
                    g_actLogged = g_graphLogged = 0;   // the caps are each press's
                    g_graphLogFrom = std::chrono::steady_clock::now();
                    g_graphLogUntil = g_graphLogFrom + std::chrono::seconds(4);
                }
                const bool drawn = player && player->GetWeaponMagicDrawn();
                const bool swallow = Swallow(g_gate, down, fresh, gun ? set.blockAim : drawn && !set.meleeBlocks, true);
                // What the game makes of the hold half a second in: its gun state (6 sighted, 8 firing sighted) is the proof either way.
                static bool s_loggedThisHold = false;
                if (!down || fresh) s_loggedThisHold = false;
                if (down && a_event->heldDownSecs >= 0.5f && !s_loggedThisHold && g_logged < 8 && player) {
                    s_loggedThisHold = true;
                    ++g_logged;
                    // With fists or a melee weapon wantBlocking (ActorState 0C:04) is the console's "wants to block"; whether the player is
                    // blocking is Actor::GetBlocking, the graph's IsBlocking, which [Melee] bLogBlock logs through the hold. The game's block
                    // is a one-shot of about 0.72 s whatever is held (bks9 to bks12, and flat, bkf1): wantBlocking only follows a
                    // "blockStart" event, which the player's graph never sends.
                    REX::INFO("aim: SecondaryAttack held {:.2f} s, a gun {}, {}; the player's gun state {}, wants to block {}", a_event->heldDownSecs,
                        gun ? "drawn" : drawn ? "not drawn, fists or a melee weapon out" : "not drawn", swallow ? "kept from the game" : "passed to the game",
                        static_cast<int>(player->gunState), player->wantBlocking ? 1 : 0);
                }
                // [Melee] bLogBlock: the player's animation graph's blocking (Actor::GetBlocking, its graph variable) through the hold.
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
        // At most 2 s: a draw whose graph never sends initiateStart isn't held to be one for ever.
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
