#pragma once
// Api.h - NGVR's interface for other F4SE plugins (api/NGVR_API.h, the export NGVRAPI_GetApi): compatibility patches give NGVR
// entries for its per-gun lists and NGVR-Weapons.ini values for their guns. ApiLogic.h has the pure parts.
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::api
{
    // The entries the patches gave a list, for the INI reader (Config.cpp): none when a_enabled is off ([Patches] bEnabled), none from
    // a patch on a_ignored ([Patches] sIgnore, lower case). Any thread.
    std::vector<std::string> ListAdditions(std::string_view a_section, std::string_view a_key, bool a_enabled, const std::set<std::string>& a_ignored);

    // A weapon's value the patches gave, in NGVR-Weapons.ini's form, for Hands.cpp where the player's file has none; empty if none
    // did, or patches are off. Any thread.
    std::string WeaponValue(std::string_view a_weapon, std::string_view a_key);

    // A weapon section's kept lines from the player's file with the patches' values for the keys it has none of (ApiLogic.h LinesWith),
    // for magpose's holds. a_lines as they are when patches are off. Any thread.
    std::vector<std::string> WithPatchLines(std::string_view a_weapon, const std::vector<std::string>& a_lines);

    // F4SE's kPostPostLoad, every plugin's kPostLoad done: the settings read again if a patch gave a list anything, and a summary
    // logged. Later calls read them again at once.
    void OnPostPostLoad();

    // The player's own value for one of the lists (NGVR.ini's, or NGVR's default where the file has none), as the settings are read,
    // before any patch's entries: for PlayerListHas. Config.cpp's reader.
    void NotePlayerList(std::string_view a_section, std::string_view a_key, std::string_view a_value);
}
