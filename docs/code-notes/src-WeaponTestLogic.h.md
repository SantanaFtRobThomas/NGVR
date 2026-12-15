# Comments from src/WeaponTestLogic.h

The comments taken out of `src/WeaponTestLogic.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "McmLogic.h"   // mcm::Json, mcm::ParseJson`:

WeaponTestLogic.h - [WeaponTest]'s pure parts: key names, the catalog's options and labels, the queue and results files (JSON),
what's next in the queue, and the status lines. WeaponTest.cpp has the game's side; tests/WeaponTestTests.cpp checks these.

**Line 20**, before `inline int VirtualKeyOf(std::string_view a_name)`:

A key's Windows virtual-key code by its name, as the INI gives it: Insert, Home, PageUp, PageDown, Delete, End, F1 to F24, A to
Z, 0 to 9, Numpad0 to Numpad9, or a number (decimal, or hex with 0x). 0 for a name it doesn't know.

**Line 62**, before `inline bool KeyAllowed(int a_vk) { return a_vk != 0 && a_vk != 0x74 && a_vk != 0x78; }`:

The game's own keys a weapon-test key mustn't be: F5 quicksave, F9 quickload. True for a key that's safe to take.

**Line 65**, before `inline bool PressEdge(bool a_down, bool& a_was)`:

A press: down now and not before. a_was holds the last reading.

**Line 75**, before `struct Option`:

A part for one slot (a scope, a magazine): its form as the INIs name forms (plugin|id), its name in the game and its editor ID.
An empty key is "none": the slot is left as the stock gun has it, or the gun has no such slot.

**Line 86**, after `std::string         kind = "gun";`: gun, melee or explosive (a grenade or a mine)

**Line 97**, before `inline std::string Label(const Option& a_option, const std::vector<Option>& a_all)`:

An option's label: its name, with its editor ID (or, as the game keeps few editor IDs, its key) when another option of the same
slot has that name too; the editor ID or key when it has no name.

**Line 109**, before `inline int IndexOf(const std::vector<Option>& a_all, std::string_view a_key)`:

The index of the option with a_key in a_all, or -1.

**Line 117**, before `inline int Next(int a_at, std::size_t a_count) { return a_count == 0 ? 0 : static_cast<int>((static_cast<std::size_t>(std::max(a_at, -1) + 1)) % a_cou`:

The next index round a_count, from a_at.

**Line 153**, before `inline std::string CatalogJson(const std::vector<Gun>& a_guns, std::string_view a_made, std::string_view a_scopeSlot, std::string_view a_magazineSlot)`:

The catalog file: every gun, its stock mods, scopes and magazines, one gun to a block.

**Line 179**, before `struct Result`:

One verdict. mods: the equipped copy's mods as read back from the game; capacity: its magazine as the game has it (-1 unknown);
asked: the queued config's other mods (Queued::mods), written only when it had some.

**Line 214**, before `inline std::vector<Result> ParseResults(std::string_view a_text, std::string& a_why, int& a_skipped)`:

The results file read back. Entries it can't read are counted in a_skipped and left out (the file is only ever written whole).

**Line 256**, before `inline std::vector<Result> MergeResults(const std::vector<Result>& a_mine, const std::vector<Result>& a_file, int& a_added)`:

The results file as another wrote it (the desktop tool with the game shut, or a hand) since the game last read or wrote it, put
together with the game's: the file's entries in its order, the game's own in place of any with the same id (a note the NOK window
gave since), then the game's that aren't in it. a_added: how many of the file's the game didn't have.

**Line 277**, before `inline std::string NormalKey(std::string_view a_key)`:

A form's key as NGVR writes it (HandLogic.h WeaponKey): the plugin in lower case, then | and the id within it as six hex digits.
A key written by hand may differ in case, leading zeros or a 0x. Returned as given when it isn't a key.

**Line 305**, before `struct Queued`:

A config to test, written by hand (or by Claude, or the desktop tool) into the queue file: {"configs": [{"id", "weapon", "scope",
"magazine", "mods", "why"}]} or a bare list of them, the forms' keys made as NGVR's (NormalKey). An empty or missing scope or
magazine is the stock part. mods: other weapon mods, each put on its own attach point in place of the stock part there (a muzzle,
a barrel, a stock); none left out, the stock gun's. Done once a result has its id.

**Line 316**, before `inline std::vector<Queued> ParseQueue(std::string_view a_text, std::string& a_why, std::vector<std::string>& a_problems)`:

The queue file read. Entries without an id or a weapon, and ids seen before, are named in a_problems and left out.

**Line 356**, before `inline std::set<std::string> DoneIds(const std::vector<Result>& a_results)`:

The queue's ids that have a result.

**Line 365**, before `inline bool HasVerdict(const std::vector<Result>& a_results, std::string_view a_weapon, std::string_view a_scope, std::string_view a_magazine,`:

Whether a config already has a verdict, so the next-gun key ([WeaponTest] sNextMarksOk) leaves it be. A queued one (a_queue its
id) has one when a result carries that id, as DoneIds counts it done; any other when a result has its gun, scope and magazine.
A queue asks again on purpose about builds judged before: matched by parts, the key OK'd none of the 11 such configs in the
user's play test of 2026-11-23 and the queue came round to them again.

**Line 377**, before `inline int NextPending(const std::vector<Queued>& a_queue, const std::set<std::string>& a_done, std::string_view a_after)`:

The first entry not done after a_after (its id; empty: from the start), wrapping round to the ones before it. -1 when all are done.

**Line 391**, before `inline int ResumeGun(const std::vector<Gun>& a_guns, const std::vector<Result>& a_results)`:

[WeaponTest] bResume: where the next-gun key starts in a new session once the queue's done. After the gun of the last verdict given
by name (not from the queue; the file keeps them in the order given), the first gun with no verdict on any config, wrapping round.
-1 when there's no verdict by name or every gun has one. The place was kept only in memory: on 2026-11-27 the key built the Acid
Soaker, the gun after the 10mm in hand, when the user's last verdict by name was the Junk Jet's, 28 of 57.

**Line 410**, before `inline int NextGunByName(const std::vector<Gun>& a_guns, int a_at)`:

The weapon key's walk by name: the next gun after a_at, past the melee weapons and explosives (the desktop tool puts those in
hand; the user's play test of 29 November, 8, asked for them there). a_at itself if nothing else is a gun.

**Line 462**, before `struct Command`:

What the tool asks: the command file, written whole, {"ping": ms, "serial": ms, "do": verb, "id", "weapon", "verdict", "note",
"ammo"}.
Times are the tool's clock in ms since 1970. ping: when it last said it's there (it writes the file again every 2 s); serial: when
it asked what "do" says, kept by the pings after, so each command is done once. The verbs: build (the queue's config "id", the
gun's ammo topped up to "ammo"), next (the queue's next config not judged), verdict ("OK" or "NOK" with a "note", on the config
"id" and gun "weapon", which must be what's in hand: an empty id for a gun the keys put there), ammo (that many rounds of the
held gun's ammo, or of "ammoForm", plugin|id, one of the kinds the status offers), again (the config in hand built again), close
(the panel put away, as [WeaponTest] sKeyClose).

**Line 501**, before `inline bool CommandIsNew(const Command& a_c, double a_started, double a_done)`:

A command to do: asked once the game had started (one left from a session before isn't, as the build it asked for would be made at
the load) and after the last one done.

**Line 508**, before `inline bool ToolPresent(double a_ping, double a_now, double a_started, double a_within = 6000)`:

The tool's there: it said so within a_within ms, since the game started. Only then is the status file written.

**Line 514**, before `struct DeskAmmoKind`:

An ammo kind the desk can give for the gun in hand: its own, and those an ammo switcher offers for it (the quick menu's Ammo
section's, such as NGVR-LoadsOfAmmo's), the user's weapon test of 30 November, 7: "The desk can't give me other kinds of ammo".

**Line 524**, before `struct DeskStatus`:

What the game tells the tool: the status file, written whole while the tool's there, when what's in hand or an answer changes and
every 2 s. features: what this NGVR.dll does, so the tool offers only that.
