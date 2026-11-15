#pragma once
// EquippedWeapon.h - the weapons in an actor's equipped items (its process's middle-high data), read under the game's equip lock:
// Scope, Reload, Quick, AimBlock, Where, Throw and Melee.

namespace ngvr::equipped
{
    struct Weapon
    {
        RE::TESObjectWEAP*               form = nullptr;
        RE::TESObjectWEAP::InstanceData* instance = nullptr;
        RE::BGSEquipIndex                index{};
        explicit operator bool() const { return form != nullptr; }
    };

    // The first equipped weapon a_wanted(Weapon) takes, under the equip lock; none if there's no process or nothing's taken.
    template <class F>
    Weapon Find(const RE::Actor* a_actor, F&& a_wanted)
    {
        auto* const process = a_actor ? a_actor->currentProcess : nullptr;
        auto* const data = process ? process->middleHigh : nullptr;
        if (!data) return {};
        RE::BSAutoLock lock{ data->equippedItemsLock };
        for (auto& item : data->equippedItems) {
            auto* const form = item.item.object ? item.item.object->As<RE::TESObjectWEAP>() : nullptr;
            if (!form) continue;
            const Weapon w{ form, static_cast<RE::TESObjectWEAP::InstanceData*>(item.item.instanceData.get()), item.equipIndex };
            if (a_wanted(w)) return w;
        }
        return {};
    }

    // The first equipped weapon, whatever it is.
    inline Weapon First(const RE::Actor* a_actor) { return Find(a_actor, [](const Weapon&) { return true; }); }

    // The equip index the game's own fire and reload paths pass (ID 4797725, 0x1430f9f80 in 1.11.240).
    inline RE::BGSEquipIndex GunIndex()
    {
        static REL::Relocation<std::uint32_t*> s_index{ REL::ID{ 4797725 } };
        RE::BGSEquipIndex out;
        out.index = *s_index;
        return out;
    }

    // The weapon at that index: the gun in the hand.
    inline Weapon InHand(const RE::Actor* a_actor)
    {
        const auto index = GunIndex().index;
        return Find(a_actor, [&](const Weapon& a_w) { return a_w.index.index == index; });
    }

    // Its type, as its instance has it, else its form's.
    inline RE::WEAPON_TYPE TypeOf(const Weapon& a_w)
    {
        return a_w.instance ? a_w.instance->type.get() : a_w.form->weaponData.type.get();
    }
}
