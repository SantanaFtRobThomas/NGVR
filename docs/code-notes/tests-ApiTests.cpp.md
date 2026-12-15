# Comments from tests/ApiTests.cpp

Every comment taken out of `tests/ApiTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ApiLogic.h"`:

ApiTests.cpp - NGVR's API for compatibility patches (ApiLogic.h): which lists a patch may add to, how its entries join the INI's so
the player's own entry for a gun wins under every list's reader, and the store of what each patch gave.

**Line 19**, after `{`: The lists, by name, case aside.

**Line 31**, after `{`: Every list is in the shipped NGVR.ini under its section, and every entry shipped in one reads as a patch's entry would, unchanged.

**Line 45**, after `{`: A form's key as NGVR writes them: the same as HandLogic's WeaponKey.

**Line 56**, after `{`: Entries: plugin|id first, any data after it kept.

**Line 67**, after `{`: Joined: the player's entry for a gun wins whichever way the list's reader takes a gun listed twice.

**Line 69**, before `const auto shifts = Joined("reload.sgateshifts", { "fallout4.esm|0fd11b:1/1/1", "mod.esp|000801:2/2/2" }, "fallout4.esm|0fd11b:0/-12/9");`:

First match (GateShiftOf, as CellOf, MagazineWayOf, PlaceOf, GraphEventsOf, OpeningOf, AmmoModelOf, EyepieceOf).

**Line 75**, before `const auto wells = Joined("reload.swellmouths", { "fallout4.esm|0e5881:7" }, "fallout4.esm|0E5881:3");`:

Last match (the per-gun numbers, as sCovers).

**Line 78**, before `const auto single = Joined("reload.ssingleweapons", { "mod.esp|000801" }, "dlccoast.esm|02c8b0");`:

Membership: the patch's gun added; the player's own kept as written.

**Line 81**, before `CHECK(Joined("reload.scapacities", { "mod.esp|801:2", "mod.esp|802:5", "mod.esp|000801:3" }, "") == "mod.esp|000801:3,mod.esp|802:5");`:

The same gun from two patches: the later patch's, at the first's place.

**Line 83**, before `CHECK(Joined("reload.scapacities", { "802:5" }, "") == "");`:

An entry that isn't one is left out; an empty INI value leaves the patches' alone.

**Line 86**, before `const auto kw = Joined("game.sweaponkeywords", { "mod.esp|801+fallout4.esm|0b2bee", "mod.esp|801+fallout4.esm|10a2be" }, "mod.esp|000801-fallout4.esm|`:

sWeaponKeywords: a gun's entries are per keyword.

**Line 90**, after `{`: [GunPalette] sButtons: Label=item[@need], ';' between; a patch's button left out where the player's has the same item.

**Line 104**, before `CHECK(Joined("quick.sammoitems", { "loads.esm|000a5a", "loads.esm|000a66" }, "Loads.esm|A5A,loads.esm|a60") == "loads.esm|000a66,Loads.esm|A5A,loads.e`:

[Quick] sAmmoItems: aid items as plugin|id, one taken once.

**Line 106**, before `CHECK(Joined("reload.ssingleweapons", { "mod.esp|000801" }, "dlccoast.esm|02c8b0") == "mod.esp|000801,dlccoast.esm|02c8b0");`:

An existing gun list joins as it did.

**Line 109**, after `{`: The INI reader joins a list through listWith, and its record keeps the file's own text for the menu to show and save.

**Line 124**, after `{`: The store: patches by name, case aside; ignored ones left out; a later patch's weapon value over an earlier one's.

**Line 143**, after `{`: The weapon keys a patch may give: the weapon file's, magpose's and the throw's.

**Line 150**, after `{`: LinesWith: a patch's magpose keys after the section's own, none the section has; HoldsFromLines reads them.

**Line 158**, after `{`: ListHas: whether the player's list names a gun, whatever follows its form; the form as FormKey reads it.
