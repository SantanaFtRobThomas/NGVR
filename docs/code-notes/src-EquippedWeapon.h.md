# Comments from src/EquippedWeapon.h

Every comment taken out of `src/EquippedWeapon.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::equipped`:

EquippedWeapon.h - the weapons in an actor's equipped items (its process's middle-high data), read under the game's equip lock:
Scope, Reload, Quick, AimBlock, Where, Throw and Melee.

**Line 15**, before `template <class F>`:

The first equipped weapon a_wanted(Weapon) takes, under the equip lock; none if there's no process or nothing's taken.

**Line 32**, before `inline Weapon First(const RE::Actor* a_actor) { return Find(a_actor, [](const Weapon&) { return true; }); }`:

The first equipped weapon, whatever it is.

**Line 35**, before `inline RE::BGSEquipIndex GunIndex()`:

The equip index the game's own fire and reload paths pass (ID 4797725, 0x1430f9f80 in 1.11.240).

**Line 44**, before `inline Weapon InHand(const RE::Actor* a_actor)`:

The weapon at that index: the gun in the hand.

**Line 51**, before `inline bool KeywordsHave(const RE::BGSKeywordForm* a_form, const RE::TESForm* a_keyword)`:

Whether it has a_need, a keyword, or a form list of keywords any of which will do, as its instance has its keywords (its mods'
with its own; Loads of Ammo's scripts ask WornHasKeyword, which reads them); without an instance, its form's. [GunPalette]'s
sButtons and NGVR's API (GunHasKeyword).

**Line 72**, before `inline RE::WEAPON_TYPE TypeOf(const Weapon& a_w)`:

Its type, as its instance has it, else its form's.
