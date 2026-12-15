# Comments from src/WeaponTest.cpp

Every comment taken out of `src/WeaponTest.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "WeaponTest.h"`:

WeaponTest.cpp - [WeaponTest] (developers'): the user asked on 2026-11-22 for "a debug mod which enumerates every possible scope and
magazine combination for each weapon base", keys to step through scopes and magazines with the gun replaced in hand, the config on
screen, OK and NOK keys, a window for what's NOK, all saved to JSON, and a queue Claude can fill as they iterate.

The catalog: every gun the player can hold (a playable WEAP with a name and ammo, and with parts.json only those it lists), and every
playable named melee weapon, grenade and mine (the user's play test of 29 November, 8: "Add explosives and melee weapons"), its default
template's mods, and for the scope and magazine attach points (sScopeSlot, sMagazineSlot) the stock part first, then every mod
parts.json names for it there (tools/magpose/wtparts.py, from the ESMs as range.py builds the test cell's lockers: the workbench's and
the templates'), every one kept, not one per name. A slot nothing brings has one choice, none.

A build: the earlier test guns (stacks named "[WT] ...") taken back, a new copy made from the default template on a list of the
game's own (the template's mods and instance data, BGSMod::Template::Items::CreateInstanceDataForObjectAndExtra), the scope and
magazine swapped in on that list and its instance data made again from them: the template's dropped, then
ExtraDataList::CreateInstanceData (the 10mm's Large Magazine holds 24, run wtx8; the template call again, or CreateInstanceData over
the template's, kept 12, and the template call with none left none, wtx4 to wtx7), named, given to the player and equipped. A queued
config's other mods ("mods": a muzzle, a barrel) are swapped in the same way, each on its own attach point. The player's own copies
are never touched: only a stack with the name is taken back. 0.6 s later the equipped
copy is read back: its mods and magazine size, and whether they're what was asked. The game's own attach to a carried copy
(BGSInventoryItem::ModifyModDataFunctor, the console's AttachModToInventoryItem) can't be used from here: CommonLibF4 has only the
pre-1.11 vtable ID for it and no body for its WriteDataImpl.

The files, in sFolder: catalog.json and results.json written by the game (results whole, through a temporary file, put together first
with what another wrote there since), queue.json read (written by hand, by Claude or by the desktop tool) whenever it's changed.

The desktop tool (tools/wtdesk, [WeaponTest] bDesktop), asked for by the user on 2026-11-29: a page beside the game to pick a gun and
its parts, put it in hand with ammo, and judge each queued config OK or NOK. It writes command.json; a thread of the game's own reads
it four times a second and hands each new command to the main thread, and while the tool's there writes status.json: what's in hand,
what the read-back found, the panel's lines and the answer to the last command. The game stays the only one to build and to judge.

**Line 70**, before `std::mutex          g_statusMutex;`:

---- State: the main thread's, but for the panel's lines (g_statusMutex) and the flags the render thread reads ------------

**Line 74**, after `std::atomic<bool>   g_engaged{ false };`: a key has been used: the panel shows

**Line 75**, after `std::atomic<bool>   g_noteOpen{ false };`: the NOK window is up: the keys do nothing

**Line 76**, after `std::atomic<HWND>   g_noteWnd{ nullptr };`: that window, for `ngvr.wt fill`

**Line 77**, after `std::atomic<std::int64_t> g_readBackAt{ 0 };`: steady-clock ms when the gun just put in hand is read back; 0 none

**Line 78**, after `std::atomic<std::int64_t> g_redrawSince{ 0 };`: [WeaponTest] bRedraw: steady-clock ms the built gun was sent away to be drawn again; 0 none

**Line 79**, after `std::atomic<bool>   g_buildPending{ false };`: a build refused while a menu was open or a reload held: made once play's back

**Line 84**, after `std::map<std::string, RE::BGSMod::Attachment::Mod*> g_modByKey;`: every weapon mod, by plugin|id: a queued config's other mods

**Line 88**, after `std::string         g_queueId;`: the queue entry what's in hand came from

**Line 89**, after `int                 g_byNameAt = -1;`: [WeaponTest] bResume: the gun the next-gun key or `gun` last put in hand by name this session

**Line 91**, after `std::set<std::string> g_queueBad;`: queued configs whose gun, scope or magazine isn't in the catalog: passed over

**Line 98**, before `std::vector<std::string> g_readMods;`:

What the read-back found, for the next verdict.

**Line 104**, before `struct Seen`:

[WeaponTest] sNextMarksOk: the configs built since the last next-gun key, each with what its read-back found and whether it
has a verdict yet.

**Line 113**, after `bool                     built = true;`: false: sNextMarksOk=all's pairing never put in hand

**Line 116**, after `bool                g_builtNow = false;`: what's in hand is a copy BuildNow made, not the gun taken from the hand

**Line 117**, after `bool                g_byTool = false;`: the desktop tool put it in hand: judged there, never OK'd by the next-gun key

**Line 118**, after `int                 g_topUp = -1;`: the desktop tool's ammo for the next build: carried topped up to this; -1 iAmmo

**Line 119**, after `int                 g_count = -1;`: the desktop tool's stack for the next explosive built; -1 10

**Line 120**, after `std::filesystem::file_time_type g_resultsTime{};`: results.json's time when the game last read or wrote it

**Line 122**, before `L::DeskStatus       g_desk;`:

The desktop tool's status (g_statusMutex), and a serial that changes with it, for the thread that writes it.

**Line 126**, before `std::filesystem::path Folder()`:

---- Paths and time ----------------------------------------------------------------------------------------------------

**Line 133**, after `if (!p.is_absolute()) p = PluginFile(L"NGVR.ini").parent_path() / p;`: beside the DLL

**Line 149**, before `std::string Build()`:

The DLL's own write time, as the build a verdict was made with.

**Line 180**, before `bool WriteText(const std::filesystem::path& a_path, const std::string& a_text)`:

Written whole: to a temporary file beside it, then over it.

**Line 201**, before `RE::BGSKeyword* KeywordByEditorID(std::string_view a_edid)`:

---- The catalog -------------------------------------------------------------------------------------------------------

**Line 215**, before `enum class Kind { None, Gun, Melee, Explosive };`:

What the catalog takes: a gun (it has ammo), a melee weapon (hand to hand to a two-handed axe), or an explosive (a grenade or
a mine, thrown or placed from its own stack).

**Line 251**, before `struct StockMod`:

The default template's mods, as the game gives a new copy them: (mod, index, rank).

**Line 280**, before `std::vector<RE::BGSMod::Attachment::Mod*> scopes, mags;`:

Every weapon mod on either attach point.

**Line 289**, before `struct Parts`:

parts.json (tools/magpose/wtparts.py): each gun's scope and magazine mods, from the ESMs. The game can't say: the OMOD's
target keywords (MNAM), which the workbench matches against the gun's, aren't in CommonLibF4's Mod, and the array it has
there is the filter keywords (FNAM: if_ScopeAny if_ScopeRecon on a recon scope, run wtx2).

**Line 318**, before `std::map<std::string, RE::BGSMod::Attachment::Mod*> byKey[2];`:

The parts named there, found among the game's mods on each attach point.

**Line 339**, before `const auto listed = parts.find(key);`:

With parts.json, its guns only: range.py's rules leave out the turrets', the vertibird's and the like. It lists no melee
weapons or explosives, which have no scope or magazine to pick.

**Line 362**, before `const auto options = [&](bool a_slot, const RE::BGSMod::Attachment::Mod* a_stock, const std::vector<L::Option>* a_listed) {`:

The stock part first (none when the stock gun leaves the slot empty), then parts.json's others, by name.

**Line 390**, before `std::set<std::string> Settled()`:

---- The files ---------------------------------------------------------------------------------------------------------

**Line 392**, before `std::set<std::string> Settled()`:

The queue's ids judged, or passed over as they can't be built.

**Line 413**, before `auto aside = path;`:

Kept aside, so it isn't written over: the next verdict starts a new file.

**Line 422**, before `bool SaveResults()`:

Written whole. Changed since the game last read or wrote it (the desktop tool with no game answering, or a hand), it's read
first and its entries kept: the game holds the file's entries in memory from its first read, and writing them alone would
drop the others'.

**Line 451**, before `void ReadQueue(bool a_force = false)`:

The queue file read again when it's changed. Each entry whose gun, scope or magazine isn't in the catalog is said.

**Line 483**, before `bool IsTestStack(const RE::BGSInventoryItem::Stack* a_stack)`:

---- The gun in the player's inventory ---------------------------------------------------------------------------------

**Line 493**, before `int TakeBackTestGuns(RE::PlayerCharacter* a_player)`:

Every test gun carried taken back; the player's own copies left as they are.

**Line 496**, before `struct Found`:

Each test stack whole: an explosive's is a stack of them (wtk0 took one of ten grenades back and left nine).

**Line 513**, before `std::ranges::sort(found, [](const Found& a, const Found& b) { return a.index > b.index; });`:

The last stack first, so the ones before it keep their places.

**Line 532**, before `std::optional<Carried> FindTestGun(RE::PlayerCharacter* a_player, const RE::TESBoundObject* a_gun)`:

The test gun of a_gun carried now: its stack, instance data and mods.

**Line 556**, before `std::vector<std::string> EquippedModKeys(RE::PlayerCharacter* a_player, const RE::TESBoundObject* a_form)`:

The mods on the player's equipped copy of a_form, plugin|id.

**Line 575**, before `std::optional<StockMod> StockOn(RE::BGSObjectInstanceExtra* a_inst, const RE::BGSKeyword* a_slot)`:

The stock part on a_slot in a new copy's mods, and where it sits.

**Line 585**, before `const L::Queued* QueuedById(const std::string& a_id)`:

The queue's config with this id, if it's in the queue file.

**Line 593**, before `std::vector<RE::BGSMod::Attachment::Mod*> Extras(const std::string& a_id)`:

The other mods (L::Queued::mods) of the queued config a_id, as the game has them; those it hasn't are left out (LoadQueued
passes such a config over).

**Line 604**, before `std::vector<RE::TESAmmo*> AmmoKinds(RE::PlayerCharacter* a_player)`:

---- Building and showing ----------------------------------------------------------------------------------------------

**Line 606**, before `std::vector<RE::TESAmmo*> AmmoKinds(RE::PlayerCharacter* a_player)`:

The kinds of ammo the desk can give the held gun: its own first, then those an ammo switcher offers it (the quick menu's Ammo
section's, NGVR-LoadsOfAmmo's say), each once. Main thread.

**Line 619**, before `struct BuiltAmmo`:

A built copy whose ammo changes after it's built, as the game equips it: the new kind topped up as the build topped up its own,
within 20 s. The user's weapon test of 30 November, 18:22: the Remington read .308 as it was built and New Calibers' 0C000808
eight seconds later, none of it carried: "I can't load this gun". Main thread.

**Line 649**, before `void CountAmmo()`:

The held gun's ammo and how many are carried, and the other kinds it can be given, for the desktop tool. Main thread.

**Line 736**, before `std::string Close(std::string_view a_by)`:

The panel put away ([WeaponTest] sKeyClose, or the desktop tool): nothing judged, a build waiting for play dropped. Any of
the test's keys brings it back.

**Line 748**, before `void ReadBack()`:

What's in hand read back from the game: its mods against what was asked.

**Line 795**, before `if (!actions::InPlay()) { g_buildPending = true; Busy("built once the menu closes"); return false; }`:

Refused in a menu or mid-reload, it's made once play's back (PollKeys): a verdict given in a container menu moved the queue
on to a gun never built, and the user's verdict went on it while the gun before was in hand (2026-11-23, 13:48:20).

**Line 803**, before `RE::BSTSmartPointer<RE::ExtraDataList> list{ new RE::ExtraDataList() };`:

The new copy: the default template's mods and instance data, on a list of the game's own.

**Line 807**, before `struct Swap`:

The scope, the magazine, then the queued config's other mods, each in place of the stock part on its attach point.

**Line 830**, before `const auto capacityOf = [&]() {`:

The instance data made again from the mods now on it, then the name.

**Line 846**, before `const int count = Explosive(g) ? std::clamp(g_count > 0 ? g_count : 10, 1, 100) : 1;`:

An explosive comes as a stack to throw or place: as many as the desktop tool's count asked, else 10, at most 100.

**Line 852**, before `const auto* wi = static_cast<const RE::TESObjectWEAP::InstanceData*>(carried->instance.get());`:

Its ammo, topped up: to iAmmo, or to what the desktop tool asked with the build. Before it's equipped, so the game loads it
from what's carried: given after, the copy came empty when none of its ammo was carried (the user's weapon test of 30
November, 18:22: the Remington's New Calibers receiver took ammo they had none of, "I can't load this gun").

**Line 868**, before `if (const auto* q = QueuedById(g_queueId))`:

What the queue gives with it: one, if none's carried (a charge's detonator: the user's weapon test of 13 December, "I don't know
how to make it go off").

**Line 883**, before `reload::ForgetKept(gun->GetFormID());`:

And whatever an earlier copy held as it was put away isn't this one's ([Reload] bKeepCount): it comes as the game loads it.

**Line 887**, before `if (s.weaponTestRedraw && wasDrawn && answered) {`:

[WeaponTest] bRedraw: put in hand with a gun drawn, the Chinese Grenade Launcher's parts were left in a pose of the gun before:
its magazine 69 units ahead of the grip and 22 below, its pieces round the view, till the user put it away and drew it again
(their play test of 2026-11-22, 23:25:37 and the F10 at 23:25:47; drawn again at 23:25:55, 17 ahead and 0.3 up, as a harness
run that equipped it at the load had it). So the new copy's put away and drawn again, as they did.

**Line 904**, before `bool LoadQueued(int a_index)`:

The gun from the queue entry at a_index, at its scope and magazine. One whose gun, scope or magazine isn't in the catalog is
passed over from then on (till the file changes), said on the panel and in the log, never built with the stock part instead.

**Line 934**, before `bool LoadNextQueued(const std::string& a_after)`:

The next queued config after a_after (an id; empty from the start) not judged or passed over, loaded. False when there's none.

**Line 945**, before `bool TakeFromHand()`:

The gun in hand, if it's in the catalog, at the scope and magazine it has.

**Line 993**, before `Seen* NoteSeen()`:

The config in hand, if BuildNow made it, among those seen since the last next-gun key, with its read-back.

**Line 996**, before `if (g_gun < 0 || !g_builtNow || g_byTool) return nullptr;`:

One the desktop tool put in hand is judged there: the next-gun key's sNextMarksOk OK'd every config shown since the last
press, 32 of the PTRS-41's at 13:12:45 on 2026-11-29, and the tool's would go the same way unseen.

**Line 1011**, before `int MarkOnNext()`:

[WeaponTest] sNextMarksOk, as the next-gun key moves on: shown = each config built since the last such key with no verdict
in the results file, this session's or an earlier one's, is OK; all = every scope and magazine pairing of those configs' guns
with no verdict too (those never built with no mods read back); none = nothing. Returns how many. A config with a verdict
keeps it: the first build OK'd guns the user had NOK'd an hour before as they passed them (2026-11-22, 23:25). A queued
config's verdict is the one with its queue id (L::HasVerdict).

**Line 1059**, before `void QueueOn()`:

After a verdict on a queued config: the next one not judged, if any.

**Line 1069**, before `constexpr int kEditId = 1001;`:

---- The NOK window ----------------------------------------------------------------------------------------------------

**Line 1128**, before `void OpenNoteWindow(std::string a_context, std::string a_id, HWND a_game)`:

On a thread of its own, with its own message loop: the game's threads never wait on it. The note goes to the main thread to
be saved with the verdict a_id; the keyboard goes back to a_game.

**Line 1141**, after `wc.hCursor = ::LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));`: IDC_ARROW: its macro is the ANSI one in this build

**Line 1202**, before `std::string GiveAmmo(int a_rounds = -1, const std::string& a_kind = {})`:

---- The actions -------------------------------------------------------------------------------------------------------

**Line 1204**, before `std::string GiveAmmo(int a_rounds = -1, const std::string& a_kind = {})`:

[WeaponTest] sKeyAmmo: iAmmoKey rounds of the ammo the gun in hand takes, as its mods make it (a receiver that changes the
calibre, say), any gun, the test's or your own. a_kind (plugin|id): another kind the desk offers for it (AmmoKinds) instead.

**Line 1270**, before `g_queueId.clear();`:

[WeaponTest] bQueueEndStops: the last queued config judged, the gun stays and the panel says so; the key again steps on by
name. Going straight on put the Assault Rifle in hand after the Animatronic Alien Blaster (the user's test, 2026-11-23 16:43).

**Line 1276**, before `const bool resumeOn = GetSettings().weaponTestResume;`:

[WeaponTest] bResume: by name, on from the last gun put in hand by name, not from a queued one; the session's first
goes on from the results file, not from the gun in hand.

**Line 1319**, before `double WallMs() { return std::chrono::duration<double, std::milli>(std::chrono::system_clock::now().time_since_epoch()).count(); }`:

---- The desktop tool ------------------------------------------------------------------------------------------------------

**Line 1323**, before `void DeskAct(const L::Command& a_c)`:

A command from the desktop tool, on the main thread, answered in the status file.

**Line 1387**, before `std::optional<std::string> ReadSmall(const std::filesystem::path& a_path)`:

Read and written with Windows' own calls, not the C runtime's streams: this thread is ended where it stands as the game quits,
and a stream's lock it held would stop the runtime's flush of every stream at the exit.

**Line 1413**, before `void DeskLoop()`:

The desktop tool's link, on a thread of its own: command.json looked at four times a second (once a second while the test or
the link is off), each new command handed to the main thread; status.json written while the tool's there, as it changes and
every 2 s, with the held gun's ammo counted again on the main thread as often. Nothing's written while the tool isn't there.

**Line 1488**, before `struct Key`:

---- Keys --------------------------------------------------------------------------------------------------------------

**Line 1513**, before `if (const auto since = g_redrawSince.load(); since) {`:

[WeaponTest] bRedraw: once the built gun's away, it's drawn again; given up after 5 s.

**Line 1528**, before `if (static std::int64_t s_triedAt = 0; g_buildPending.load() && nowMs - s_triedAt >= 250) {`:

A build refused in a menu or mid-reload, made once play's been back a second; looked at every quarter second. Built as the
Pip-Boy shut, its lowering still playing, the gun was never put away for bRedraw (wqn1).

**Line 1557**, before `HWND fg = ::GetForegroundWindow();`:

Only while the game's own window has the keyboard, the NOK window's shut and the console isn't up: typing elsewhere is left
alone.

**Line 1563**, before `static int s_wasForeground = -1;`:

Said each time the game's window becomes, or stops being, Windows' foreground window: the keys are read only while it is.
Under Wine that isn't proof of the desktop's focus: run wtk1 (2026-11-22) had it foreground from the start, and five keys
sent by ydotool never reached it.

**Line 1596**, after `if (verb == "again") {`: what's in hand built again, the same config: a new copy each time

**Line 1603**, after `if (verb == "window") return Act(Action::Nok, rest, true, ::GetForegroundWindow());`: NOK with the window, as the key

**Line 1604**, after `if (verb == "fill") {`: the open NOK window's box given this text and its OK pressed, as typing and Enter would: a harness has no keyboard

**Line 1624**, before `int found = -1;`:

plugin|id, or the form ID in hex: [Debug] sTimedCommands splits at |.

**Line 1658**, before `static subtitles::Lag s_lag;`:

As subtitles::Pose, with a lag of its own: the subtitles' is stepped once a frame by theirs.
