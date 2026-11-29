// Api.cpp - NGVR's interface for other F4SE plugins (api/NGVR_API.h): what compatibility patches give, kept in ApiLogic.h's Store.
// The user asked on 2026-11-29 for "an API for NGVR" that a separate DLL patching their weapon mods would use. A patch speaks the
// INI's own words: entries for the per-gun lists (joined before the INI's own, Config.cpp's reader) and NGVR-Weapons.ini values (used
// where the player's file has none, Hands.cpp LoadGrips). The player's files win, and [Patches] can turn patches off.
#include "Api.h"
#include "ApiLogic.h"
#include "Config.h"

#include "../api/NGVR_API.h"

#include <atomic>
#include <map>
#include <mutex>

namespace ngvr::api
{
    namespace
    {
        std::mutex        g_mutex;
        Store             g_store;                 // under g_mutex
        std::atomic<bool> g_postPostLoad{ false };  // kPostPostLoad has come: a list added to after it reads the settings again at once
        std::atomic<bool> g_listsAdded{ false };
        std::map<std::string, std::string> g_playerLists;   // under g_mutex: SettingName -> the player's value, NotePlayerList

        bool Off(std::string_view a_patch)
        {
            const auto& s = GetSettings();
            return !s.patchesEnabled || IgnoredOf(s.patchesIgnore).contains(Lower(Trim(a_patch)));
        }

        std::string Text(const char* a_s) { return a_s ? std::string(a_s) : std::string(); }

        int AddToList(const char* a_patch, const char* a_section, const char* a_key, const char* a_entries)
        {
            const std::string patch = Text(a_patch), section = Text(a_section), key = Text(a_key);
            const auto* list = FindListKey(section, key);
            if (patch.empty() || !list) {
                REX::WARN("api: patch '{}' asked to add to [{}] {}, which isn't one of the lists a patch may add to: nothing taken", patch, section, key);
                return -1;
            }
            std::vector<std::string> taken;
            for (const auto& e : Entries(Text(a_entries), list->separator)) {
                auto normal = NormalEntryOf(*list, e);
                if (normal.empty()) {
                    REX::WARN("api: patch '{}', [{}] {}: '{}' {}: left out", patch, list->section, list->key, e,
                        list->form == EntryForm::Button ? "isn't Label=plugin|id or Label=plugin|id@plugin|id" : "doesn't start with plugin|id");
                    continue;
                }
                taken.push_back(std::move(normal));
            }
            {
                std::scoped_lock l(g_mutex);
                auto& into = g_store.Of(patch).lists[SettingName(list->section, list->key)];
                into.insert(into.end(), taken.begin(), taken.end());
            }
            const bool off = Off(patch);
            REX::INFO("api: patch '{}' added {} entries to [{}] {}{}", patch, taken.size(), list->section, list->key,
                off ? "; patches are off or this one is ignored ([Patches] bEnabled, sIgnore), so they aren't used" : "");
            g_listsAdded = true;
            if (g_postPostLoad && !off) RereadSettings();   // late: the lists read again now
            return off ? -1 : static_cast<int>(taken.size());
        }

        bool SetWeaponValue(const char* a_patch, const char* a_weapon, const char* a_key, const char* a_value)
        {
            const std::string patch = Text(a_patch), weapon = FormKey(Text(a_weapon)), key = Lower(Trim(Text(a_key)));
            if (patch.empty() || weapon.empty() || !IsWeaponKey(key)) {
                REX::WARN("api: patch '{}' gave '{}' {} = '{}': {}", patch, Text(a_weapon), Text(a_key), Text(a_value),
                    weapon.empty() ? "not a weapon as plugin|id" : "not a setting NGVR-Weapons.ini holds for a weapon");
                return false;
            }
            {
                std::scoped_lock l(g_mutex);
                g_store.Of(patch).weapons[weapon][key] = std::string(Trim(Text(a_value)));
            }
            const bool off = Off(patch);
            REX::INFO("api: patch '{}' gave [{}] {} = {}{}", patch, weapon, Text(a_key), Trim(Text(a_value)), off ? " (patches off or this one ignored: not used)" : "");
            return !off;
        }

        int PlayerListHas(const char* a_section, const char* a_key, const char* a_weapon)
        {
            const std::string section = Text(a_section), key = Text(a_key), weapon = Text(a_weapon);
            const auto* list = FindListKey(section, key);
            if (!list) {
                REX::WARN("api: asked whether the player's [{}] {} has {}: that isn't one of the lists a patch may add to", section, key, weapon);
                return -1;
            }
            std::string value;
            bool read = false;
            {
                std::scoped_lock l(g_mutex);
                if (const auto it = g_playerLists.find(SettingName(list->section, list->key)); it != g_playerLists.end()) {
                    value = it->second;
                    read = true;
                }
            }
            const int has = read ? ListHas(value, weapon, SettingName(list->section, list->key)) : -1;
            REX::INFO("api: asked whether the player's [{}] {} has {}: {}", list->section, list->key, weapon,
                !read ? "not read yet" : has == 1 ? "yes" : has == 0 ? "no" : "not a weapon as plugin|id");
            return has;
        }

        const NGVRApi g_api{
            NGVR_API_VERSION,
            static_cast<std::uint32_t>(sizeof(NGVRApi)),
            NGVR_VERSION_STRING,
            &AddToList,
            &SetWeaponValue,
            &PlayerListHas,
        };
    }

    std::vector<std::string> ListAdditions(std::string_view a_section, std::string_view a_key, bool a_enabled, const std::set<std::string>& a_ignored)
    {
        if (!a_enabled || !g_listsAdded) return {};
        std::scoped_lock l(g_mutex);
        return g_store.ListOf(a_section, a_key, a_ignored);
    }

    std::string WeaponValue(std::string_view a_weapon, std::string_view a_key)
    {
        const auto& s = GetSettings();
        if (!s.patchesEnabled) return {};
        std::scoped_lock l(g_mutex);
        const auto* v = g_store.WeaponValue(a_weapon, a_key, IgnoredOf(s.patchesIgnore));
        return v ? *v : std::string();
    }

    std::vector<std::string> WithPatchLines(std::string_view a_weapon, const std::vector<std::string>& a_lines)
    {
        const auto& s = GetSettings();
        if (!s.patchesEnabled) return a_lines;
        std::map<std::string, std::string> values;
        {
            std::scoped_lock l(g_mutex);
            if (g_store.patches.empty()) return a_lines;
            values = g_store.WeaponValues(a_weapon, IgnoredOf(s.patchesIgnore));
        }
        return values.empty() ? a_lines : LinesWith(a_lines, values);
    }

    void NotePlayerList(std::string_view a_section, std::string_view a_key, std::string_view a_value)
    {
        std::scoped_lock l(g_mutex);
        g_playerLists[SettingName(a_section, a_key)] = std::string(a_value);
    }

    void OnPostPostLoad()
    {
        g_postPostLoad = true;
        std::size_t patches = 0, entries = 0, values = 0;
        {
            std::scoped_lock l(g_mutex);
            patches = g_store.patches.size();
            for (const auto& p : g_store.patches) {
                for (const auto& [name, list] : p.lists) entries += list.size();
                for (const auto& [weapon, keys] : p.weapons) values += keys.size();
            }
        }
        if (!patches) return;
        const bool on = GetSettings().patchesEnabled;
        REX::INFO("api: {} patches gave {} list entries and {} weapon values{}", patches, entries, values,
            !on ? "; patches are off ([Patches] bEnabled): none used" : g_listsAdded ? "; the settings read again with them" : "");
        if (on && g_listsAdded) RereadSettings();
    }
}

extern "C" __declspec(dllexport) const NGVRApi* NGVRAPI_GetApi(std::uint32_t a_version)
{
    if (a_version > NGVR_API_VERSION) {
        REX::WARN("api: a plugin asked for API version {}; this NGVR has {}", a_version, NGVR_API_VERSION);
        return nullptr;
    }
    return &ngvr::api::g_api;
}
