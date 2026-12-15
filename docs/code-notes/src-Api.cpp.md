# Comments from src/Api.cpp

Every comment taken out of `src/Api.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Api.h"`:

Api.cpp - NGVR's interface for other F4SE plugins (api/NGVR_API.h): what compatibility patches give, kept in ApiLogic.h's Store.
The user asked on 2026-11-29 for "an API for NGVR" that a separate DLL patching their weapon mods would use. A patch speaks the
INI's own words: entries for the per-gun lists (joined before the INI's own, Config.cpp's reader) and NGVR-Weapons.ini values (used
where the player's file has none, Hands.cpp LoadGrips). The player's files win, and [Patches] can turn patches off.

**Line 32**, after `std::map<std::string, std::string> g_playerLists;`: under g_mutex: SettingName -> the player's value, NotePlayerList

**Line 69**, after `if (g_postPostLoad && !off) RereadSettings();`: late: the lists read again now

**Line 113**, before `void Say(const std::string& a_text, char* a_out, std::uint32_t a_size)`:

---- From 30 November 2026: ammo switchers, gun actions, and the gun in hand ----

**Line 115**, before `void Say(const std::string& a_text, char* a_out, std::uint32_t a_size)`:

A patch's text into a buffer it gave, cut to fit and ended.

**Line 252**, before `if (mod && (!s.reloadEnabled || !s.reloadQueuedModsWait)) {`:

With the hand reload off, or [Reload] bQueuedModsWait=0, made now, as ChangeGunMod makes it.
