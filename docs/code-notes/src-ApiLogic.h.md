# Comments from src/ApiLogic.h

Every comment taken out of `src/ApiLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <array>`:

ApiLogic.h - the pure parts of NGVR's API for other plugins (api/NGVR_API.h, Api.cpp): which settings a compatibility patch may add
guns to, how its entries join the INI's, and the store of what each patch gave. No game types; tested in ApiTests.cpp.

The rule everywhere: the user's own files win. A patch's entry for a list is left out where the INI's value (or the code's default
when the INI doesn't set it) has one for the same gun, whichever way that list's reader takes a gun listed twice (most take the
first, sCovers and the numbers the last); the patches' entries go first. A gun only listed (sSingleWeapons) can't be taken off a
patch's list from the INI: [Patches] sIgnore leaves that patch out. A patch's value for a weapon in NGVR-Weapons.ini's form is used
only where the user's file has none for that weapon and key, and is never written into that file.

**Line 22**, before `enum class EntryForm`:

What each entry of a list starts with: a form's key, plugin|id (a gun, or gun:data, an ammo, an aid item), or a label and '='
before one ([GunPalette] sButtons' Label=plugin|id[@plugin|id]).

**Line 30**, before `struct ListKey`:

The settings whose value is a list of forms, each named plugin|id, comma-separated (sButtons, ';'): the ones a patch may add to.
A new per-gun list joins here. sGunSounds isn't one: its entries are split by '|', which plugin|id holds too.

**Line 83**, before `inline std::string SettingName(std::string_view a_section, std::string_view a_key) { return Lower(Trim(a_section)) + "." + Lower(Trim(a_key)); }`:

"section.key" in lower case, as the INI reader's sections and keys are matched.

**Line 86**, before `inline const ListKey* ListKeyNamed(std::string_view a_setting)`:

The list a patch may add to by its SettingName, or null.

**Line 94**, before `inline const ListKey* FindListKey(std::string_view a_section, std::string_view a_key) { return ListKeyNamed(SettingName(a_section, a_key)); }`:

The list a patch may add to, by name (case aside), or null.

**Line 97**, before `inline std::vector<std::string> Entries(std::string_view a_list, char a_separator = ',')`:

A list's entries, split at a_separator (a comma, or a list's own), trimmed, the empty ones left out.

**Line 112**, before `inline std::string FormKey(std::string_view a_key)`:

A weapon's (or any form's) key as NGVR writes them (HandLogic.h WeaponKey): the plugin in lower case, '|', the id within it as
six hex digits. Accepts any case, leading zeros, a 0x and spaces. Empty when it isn't one.

**Line 134**, before `inline std::string NormalEntry(std::string_view a_entry)`:

Each entry of a list a patch adds must start with a form's key (plugin|id, then ':' or '+' or '-' and its data, or nothing):
the entry with its key written as NGVR writes them, or empty when it doesn't start with one.

**Line 148**, before `inline std::string NormalButton(std::string_view a_entry)`:

A [GunPalette] sButtons entry, Label=plugin|id or Label=plugin|id@plugin|id, with its keys written as NGVR writes them; empty when
it isn't one. The label is kept as it is, trimmed; it can't hold ',' or ';'.

**Line 170**, before `inline std::string NormalEntryOf(const ListKey& a_list, std::string_view a_entry) { return a_list.form == EntryForm::Button ? NormalButton(a_entry) : `:

An entry for a_list in its form, its keys written as NGVR writes them, or empty when it isn't one.

**Line 173**, before `inline std::string EntryFor(std::string_view a_setting, std::string_view a_entry)`:

What an entry is for, to tell when two are about the same thing: its form's key; in [Game] sWeaponKeywords, whose entries are
gun+keyword or gun-keyword and a gun may have several, the gun's and the keyword's; in [GunPalette] sButtons, the item's. Empty
for an entry that isn't in its list's form.

**Line 194**, before `inline int ListHas(std::string_view a_list, std::string_view a_weapon, std::string_view a_setting = {})`:

Whether a list's value has an entry for a_weapon (plugin|id, any case, leading zeros or 0x): 1 or 0, or -1 when a_weapon isn't
one. The entry's form is what counts, whatever follows it: fallout4.esm|09983b:LaserRifleMicrofusionCell:x is the Laser Gun's.
a_setting (SettingName's) for a list of another form or separator: in [GunPalette] sButtons, a button's item.

**Line 214**, before `inline std::string Joined(std::string_view a_setting, const std::vector<std::string>& a_added, std::string_view a_value)`:

The value NGVR reads for a list (a_setting is SettingName's): a_added's entries first, each left out where a_value (the INI's, or
the default) has one for the same thing (EntryFor) or a later patch entry does, then a_value's entries, separated as the list is.

**Line 225**, after `std::vector<std::string> kept;`: the patches' last entry for each thing, in the order of their first

**Line 240**, before `struct Store`:

What the patches gave, as NGVR keeps it. Each patch by its name; a later call from the same patch for the same weapon and key
replaces its value. A list's entries are kept in the order given, patches in the order they first called.

**Line 247**, after `std::map<std::string, std::vector<std::string>> lists;`: SettingName -> entries

**Line 248**, after `std::map<std::string, std::map<std::string, std::string>> weapons;`: FormKey -> lower-case key -> value

**Line 260**, before `std::vector<std::string> ListOf(std::string_view a_section, std::string_view a_key, const std::set<std::string>& a_ignored = {}) const`:

The entries every patch gave a list, in order; none ignored by a_ignored (patch names, lower case).

**Line 272**, before `std::map<std::string, std::string> WeaponValues(std::string_view a_weapon, const std::set<std::string>& a_ignored = {}) const`:

Every key the patches gave a weapon and its value, a later patch's over an earlier one's.

**Line 285**, before `const std::string* WeaponValue(std::string_view a_weapon, std::string_view a_key, const std::set<std::string>& a_ignored = {}) const`:

A weapon's value from the patches: the last patch's that has one, as patches load later to override earlier ones.

**Line 300**, before `inline bool IsWeaponKey(std::string_view a_key)`:

A key a weapon's section in NGVR-Weapons.ini holds that a patch may give: the file's own sGrip and sBreech; sMagazine and sRound
and magpose's others of theirs (sMagazineRight, sMagazineFingers, sRoundFingersRight..., each with a ".plugin|id" of a magazine
mod after it or not; HeldPoseLogic.h HoldsFromLines); sSwungHold; and the throw's sThrowHold, sThrowFingers and sThrowThumb.

**Line 313**, before `inline std::vector<std::string> LinesWith(const std::vector<std::string>& a_lines, const std::map<std::string, std::string>& a_patch)`:

A weapon section's kept lines (HandLogic.h KeptGripFileLines) with a patch's values for the keys among a_patch (lower-case key ->
value) the section has none of, as "key=value" lines after its own, for HoldsFromLines.

**Line 328**, before `inline std::set<std::string> IgnoredOf(std::string_view a_list)`:

[Patches] sIgnore: patch names, comma-separated, case aside.
