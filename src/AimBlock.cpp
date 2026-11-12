#include "AimBlock.h"
#include "AimBlockLogic.h"
#include "Config.h"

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
        Gate g_gate;
        int  g_logged = 0;

        // A gun in the player's hands and out: not fists, a melee weapon or a grenade.
        bool GunDrawn(RE::PlayerCharacter* a_player)
        {
            if (!a_player || !a_player->GetWeaponMagicDrawn()) return false;
            auto* const process = a_player->currentProcess;
            auto* const data = process ? process->middleHigh : nullptr;
            if (!data) return false;
            RE::BSAutoLock lock{ data->equippedItemsLock };
            for (auto& item : data->equippedItems) {
                auto* const form = item.item.object ? item.item.object->As<RE::TESObjectWEAP>() : nullptr;
                if (!form) continue;
                const auto* const instance = static_cast<const RE::TESObjectWEAP::InstanceData*>(item.item.instanceData.get());
                if ((instance ? instance->type.get() : form->weaponData.type.get()) == RE::WEAPON_TYPE::kGun) return true;
            }
            return false;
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
                const bool drawn = player && player->GetWeaponMagicDrawn();
                const bool swallow = Swallow(g_gate, down, fresh, gun ? set.blockAim : drawn && !set.meleeBlocks, true);
                // What the game makes of the hold half a second in: its gun state (6 sighted, 8 firing sighted) is the proof either way.
                static bool s_loggedThisHold = false;
                if (!down || fresh) s_loggedThisHold = false;
                if (down && a_event->heldDownSecs >= 0.5f && !s_loggedThisHold && g_logged < 8 && player) {
                    s_loggedThisHold = true;
                    ++g_logged;
                    // With fists or a melee weapon the game's wantBlocking (ActorState 0C:04, what the console's isblocking reports) is the proof.
                    REX::INFO("aim: SecondaryAttack held {:.2f} s, a gun {}, {}; the player's gun state {}, wants to block {}", a_event->heldDownSecs,
                        gun ? "drawn" : drawn ? "not drawn, fists or a melee weapon out" : "not drawn", swallow ? "kept from the game" : "passed to the game",
                        static_cast<int>(player->gunState), player->wantBlocking ? 1 : 0);
                }
                if (swallow) return;
            }
            (*g_hook)(a_this, a_event);
        }
    }

    void Install()
    {
        static REL::THookVFT<void(RE::AttackBlockHandler*, const RE::ButtonEvent*)> hook{ "AttackBlockHandler::OnButtonEvent",
            REL::Offset{ RE::VTABLE::AttackBlockHandler[0].offset() }, 8, &HookedButton };
        g_hook = &hook;
        hook.Init();
        const bool ok = hook.Enable();
        REX::INFO("aim: AttackBlockHandler::OnButtonEvent vtable hook {} (bBlockAim={}, [Melee] bBlocks={})", ok ? "installed" : "FAILED", GetSettings().blockAim ? 1 : 0,
            GetSettings().meleeBlocks ? 1 : 0);
    }
}
