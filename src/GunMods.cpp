#include "GunMods.h"
#include "EquippedWeapon.h"

#include <algorithm>
#include <cstddef>
#include <format>

namespace ngvr::gunmods
{
    namespace
    {
        // BGSInventoryItem::ModifyModDataFunctor as the game's AttachModToInventoryItem (2254249, 0x141180de0) builds it on its stack:
        // its vtable (Address Library 1045422, 0x14252b690 in 1.11.240, the one CommonLibF4 names; the library has no body for its
        // WriteDataImpl, so the game's object is made here), split stacks 1, the mod at +0x10, +0x18 zero, the success flag's address at
        // +0x20 (set true before the write, as the game sets the flag it answers with; gmz0 left it false and read false from a write
        // that had changed the stack), the slot 0 to attach and 0xFF to take off at +0x28, attach at +0x29, and +0x2A, whether the
        // stack's equip was locked, which the writer sets and the equip after reads.
        struct ModifyModData
        {
            const void*                  vtable;                         // 00
            bool                         shouldSplitStacks;              // 08
            bool                         transferEquippedToSplitStack;   // 09
            RE::BGSMod::Attachment::Mod* mod;                            // 10
            void*                        unknown18;                      // 18
            bool*                        success;                        // 20
            std::int8_t                  slotIndex;                      // 28
            bool                         attach;                         // 29
            bool                         equipLocked;                    // 2A
        };
        static_assert(offsetof(ModifyModData, mod) == 0x10 && offsetof(ModifyModData, success) == 0x20 && offsetof(ModifyModData, slotIndex) == 0x28 &&
                      offsetof(ModifyModData, equipLocked) == 0x2A && sizeof(ModifyModData) == 0x30);
        static_assert(sizeof(ModifyModData) == sizeof(RE::BGSInventoryItem::ModifyModDataFunctor));

        // The equipped stack of the gun in hand: its index among the form's stacks, its count, and its mods.
        struct Equipped
        {
            RE::TESBoundObject*        object = nullptr;
            std::uint32_t              index = 0;
            std::uint32_t              count = 0;
            std::uint32_t              stacks = 0;   // the form's stacks
            std::vector<std::uint32_t> mods;
        };

        bool FindEquipped(RE::PlayerCharacter* a_player, RE::TESObjectWEAP* a_gun, Equipped& a_out)
        {
            if (!a_player || !a_gun || !a_player->inventoryList) return false;
            const RE::BSAutoReadLock lock{ a_player->inventoryList->rwLock };
            for (auto& entry : a_player->inventoryList->data) {
                if (entry.object != a_gun) continue;
                std::uint32_t index = 0;
                bool found = false;
                for (auto* stack = entry.stackData.get(); stack && index < 4096; stack = stack->nextStack.get(), ++index) {
                    if (found || !stack->GetCount() || !stack->IsEquipped()) continue;
                    found = true;
                    a_out = { entry.object, index, stack->GetCount(), 0, {} };
                    if (auto* const mods = stack->extra ? stack->extra->GetByType<RE::BGSObjectInstanceExtra>() : nullptr)
                        for (const auto& i : mods->GetIndexData()) a_out.mods.push_back(i.objectID);
                }
                a_out.stacks = index;
                return found;
            }
            return false;
        }

        std::string ModName(const RE::BGSMod::Attachment::Mod* a_mod)
        {
            const char* const id = a_mod ? a_mod->GetFormEditorID() : nullptr;
            return std::format("{:08X}{}", a_mod ? a_mod->GetFormID() : 0, id && *id ? std::format(" '{}'", id) : std::string{});
        }
    }

    Result Change(RE::BGSMod::Attachment::Mod* a_mod, bool a_attach)
    {
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const gun = equipped::InHand(player).form;
        if (!a_mod) return { false, "no such mod" };
        if (!gun) return { false, "no gun in hand" };
        Equipped before;
        if (!FindEquipped(player, gun, before)) return { false, std::format("the gun in hand, {:08X}, has no equipped copy carried", gun->GetFormID()) };
        const bool had = std::ranges::find(before.mods, a_mod->GetFormID()) != before.mods.end();
        if (a_attach == had) return { true, std::format("{} {} on the gun already", ModName(a_mod), had ? "is" : "isn't") };

        static REL::Relocation<std::uintptr_t> s_vtable{ REL::ID(1045422) };
        static REL::Relocation<bool (*)(RE::TESBoundObject*, RE::TESBoundObject*)> s_sameObject{ REL::ID(2715647) };
        bool success = true;   // as the game's: set before the write
        // A copy among identical ones in one stack is split off to be changed; the equip goes with it so the gun in hand is the changed one.
        ModifyModData write{ reinterpret_cast<const void*>(s_vtable.address()), true, before.count > 1, a_mod, nullptr, &success,
            static_cast<std::int8_t>(a_attach ? 0 : -1), a_attach, false };
        RE::BGSInventoryItem::FindEquippedStackFunctor equippedOne;
        player->FindAndWriteStackDataForInventoryItem(gun, equippedOne, *reinterpret_cast<RE::BGSInventoryItem::StackDataWriteFunctor*>(&write), s_sameObject.get());

        Equipped after;
        const bool still = FindEquipped(player, gun, after);
        const bool now = still && std::ranges::find(after.mods, a_mod->GetFormID()) != after.mods.end();
        const std::string said = std::format("{} {} the equipped copy of {:08X} (stack {} of {}, {} in it; after: stack {} of {}){}; written {}", ModName(a_mod),
            a_attach ? "attached to" : "taken off", gun->GetFormID(), before.index, before.stacks, before.count, after.index, after.stacks,
            write.equipLocked ? ", its equip locked" : "", success ? "yes" : "no");
        if (!success || !still || now != a_attach) return { false, said + (still ? "" : ": no copy equipped after") };

        // Equipped again as the game's attach does after its write (2254271): unequip, then equip the stack, queued, with the lock it had.
        auto* const manager = RE::ActorEquipManager::GetSingleton();
        if (!manager) return { false, said + ": no equip manager to equip it again" };
        const RE::BGSObjectInstance instance(gun, nullptr);
        // The unequip names no stack (0xFFFFFFFF), as 2254271's does. It answers false here as with the stack named (gmz2 to gmz6), though
        // the equip after takes: the reload's line then has the new mod's ammo.
        const bool off = manager->UnequipObject(player, &instance, 1, nullptr, 0xFFFFFFFF, false, false, true, false, nullptr);
        const bool on = manager->EquipObject(player, instance, after.index, 1, nullptr, true, false, true, false, write.equipLocked);
        return { true, std::format("{}; unequipped {}, equipped again {}", said, off ? "yes" : "no", on ? "yes" : "no") };
    }

    std::string StacksInHand()
    {
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const gun = equipped::InHand(player).form;
        if (!player || !gun || !player->inventoryList) return "no gun in hand";
        std::string out = std::format("{:08X}:", gun->GetFormID());
        const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
        for (auto& entry : player->inventoryList->data) {
            if (entry.object != gun) continue;
            std::uint32_t index = 0;
            for (auto* stack = entry.stackData.get(); stack && index < 64; stack = stack->nextStack.get(), ++index) {
                out += std::format(" [stack {}, {} of it{}, mods", index, stack->GetCount(), stack->IsEquipped() ? ", equipped" : "");
                if (auto* const mods = stack->extra ? stack->extra->GetByType<RE::BGSObjectInstanceExtra>() : nullptr)
                    for (const auto& i : mods->GetIndexData()) out += std::format(" {:08X}", i.objectID);
                out += "]";
            }
        }
        return out;
    }

    std::vector<std::uint32_t> ModsInHand()
    {
        auto* const player = RE::PlayerCharacter::GetSingleton();
        Equipped e;
        return FindEquipped(player, equipped::InHand(player).form, e) ? e.mods : std::vector<std::uint32_t>{};
    }
}
