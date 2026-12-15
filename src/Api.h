#pragma once
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::api
{
    // any thread; a_ignored holds lower-case patch names ([Patches] sIgnore)
    std::vector<std::string> ListAdditions(std::string_view a_section, std::string_view a_key, bool a_enabled, const std::set<std::string>& a_ignored);

    // any thread
    std::string WeaponValue(std::string_view a_weapon, std::string_view a_key);

    // any thread
    std::vector<std::string> WithPatchLines(std::string_view a_weapon, const std::vector<std::string>& a_lines);

    // call at F4SE's kPostPostLoad, once every plugin's kPostLoad is done
    void OnPostPostLoad();

    // call before joining any patch's entries: PlayerListHas reads the player's own value
    void NotePlayerList(std::string_view a_section, std::string_view a_key, std::string_view a_value);
}
