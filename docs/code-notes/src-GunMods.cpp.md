# Comments from src/GunMods.cpp

Every comment taken out of `src/GunMods.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 12**, before `struct ModifyModData`:

BGSInventoryItem::ModifyModDataFunctor as the game's AttachModToInventoryItem (2254249, 0x141180de0) builds it on its stack:
its vtable (Address Library 1045422, 0x14252b690 in 1.11.240, the one CommonLibF4 names; the library has no body for its
WriteDataImpl, so the game's object is made here), split stacks 1, the mod at +0x10, +0x18 zero, the success flag's address at
+0x20 (set true before the write, as the game sets the flag it answers with; gmz0 left it false and read false from a write
that had changed the stack), the slot 0 to attach and 0xFF to take off at +0x28, attach at +0x29, and +0x2A, whether the
stack's equip was locked, which the writer sets and the equip after reads.

**Line 34**, before `struct Equipped`:

The equipped stack of the gun in hand: its index among the form's stacks, its count, and its mods.

**Line 40**, after `std::uint32_t              stacks = 0;`: the form's stacks

**Line 86**, before `ModifyModData write{ reinterpret_cast<const void*>(s_vtable.address()), true, before.count > 1, a_mod, nullptr, &success,`:

A copy among identical ones in one stack is split off to be changed; the equip goes with it so the gun in hand is the changed one.

**Line 100**, before `auto* const manager = RE::ActorEquipManager::GetSingleton();`:

Equipped again as the game's attach does after its write (2254271): unequip, then equip the stack, queued, with the lock it had.

**Line 104**, before `const bool off = manager->UnequipObject(player, &instance, 1, nullptr, 0xFFFFFFFF, false, false, true, false, nullptr);`:

The unequip names no stack (0xFFFFFFFF), as 2254271's does. It answers false here as with the stack named (gmz2 to gmz6), though
the equip after takes: the reload's line then has the new mod's ammo.
