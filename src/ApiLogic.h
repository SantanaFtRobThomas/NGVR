#pragma once
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::api
{
    enum class EntryForm
    {
        Form,
        Button
    };

    struct ListKey
    {
        std::string_view section, key;
        EntryForm        form = EntryForm::Form;
        char             separator = ',';
    };
    // sGunSounds can't join kListKeys: its entries split at '|', which plugin|id holds too
    inline constexpr std::array<ListKey, 29> kListKeys{ {
        { "Melee", "sStabWeapons" },
        { "Reload", "sNoExtraRoundAmmo" },
        { "Reload", "sCellWeapons" },
        { "Reload", "sGraphEvents" },
        { "Reload", "sGateShifts" },
        { "Reload", "sGateNearGun" },
        { "Reload", "sGateCmWeapons" },
        { "Reload", "sMagazineWays" },
        { "Reload", "sGameCountWeapons" },
        { "Reload", "sAmmoModelWeapons" },
        { "Reload", "sSingleWeapons" },
        { "Reload", "sBoltFedWeapons" },
        { "Reload", "sPumpWeapons" },
        { "Reload", "sBreechWeapons" },
        { "Reload", "sNearEnoughWeapons" },
        { "Reload", "sHammerWeapons" },
        { "Reload", "sThumbStillWeapons" },
        { "Reload", "sCrankWeapons" },
        { "Reload", "sCovers" },
        { "Reload", "sWellMouths" },
        { "Reload", "sCapacities" },
        { "Reload", "sMagazineWithoutPlug" },
        { "Scope", "sEyepieces" },
        { "Scope", "sHideNodes" },
        { "Hands", "sTwoHandGrips" },
        { "Hands", "sGunHandPlaces" },
        { "Game", "sWeaponKeywords" },
        { "Quick", "sAmmoItems" },
        { "GunPalette", "sButtons", EntryForm::Button, ';' },
    } };

    inline std::string Lower(std::string_view a_s)
    {
        std::string out(a_s);
        for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    }

    inline std::string_view Trim(std::string_view a_s)
    {
        while (!a_s.empty() && std::isspace(static_cast<unsigned char>(a_s.front()))) a_s.remove_prefix(1);
        while (!a_s.empty() && std::isspace(static_cast<unsigned char>(a_s.back()))) a_s.remove_suffix(1);
        return a_s;
    }

    // matches the INI reader, which compares sections and keys in lower case
    inline std::string SettingName(std::string_view a_section, std::string_view a_key) { return Lower(Trim(a_section)) + "." + Lower(Trim(a_key)); }

    inline const ListKey* ListKeyNamed(std::string_view a_setting)
    {
        for (const auto& k : kListKeys)
            if (SettingName(k.section, k.key) == a_setting) return &k;
        return nullptr;
    }

    inline const ListKey* FindListKey(std::string_view a_section, std::string_view a_key) { return ListKeyNamed(SettingName(a_section, a_key)); }

    inline std::vector<std::string> Entries(std::string_view a_list, char a_separator = ',')
    {
        std::vector<std::string> out;
        std::size_t at = 0;
        while (at <= a_list.size()) {
            const auto comma = a_list.find(a_separator, at);
            const auto part = Trim(a_list.substr(at, comma == std::string_view::npos ? std::string_view::npos : comma - at));
            if (!part.empty()) out.emplace_back(part);
            if (comma == std::string_view::npos) break;
            at = comma + 1;
        }
        return out;
    }

    // must match HandLogic.h WeaponKey: lower-case plugin, '|', six hex digits
    inline std::string FormKey(std::string_view a_key)
    {
        const auto bar = a_key.rfind('|');
        if (bar == std::string_view::npos) return {};
        const auto plugin = Trim(a_key.substr(0, bar));
        auto id = Trim(a_key.substr(bar + 1));
        if (id.size() > 2 && id[0] == '0' && (id[1] == 'x' || id[1] == 'X')) id.remove_prefix(2);
        if (plugin.empty() || id.empty() || id.size() > 8) return {};
        std::uint32_t v = 0;
        for (const char c : id) {
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return {};
            v = v * 16 + static_cast<std::uint32_t>(d);
        }
        if (v > 0xFFFFFF) return {};
        char buf[16];
        std::snprintf(buf, sizeof buf, "|%06x", v);
        return Lower(plugin) + buf;
    }

    inline std::string NormalEntry(std::string_view a_entry)
    {
        a_entry = Trim(a_entry);
        const auto bar = a_entry.find('|');
        if (bar == std::string_view::npos) return {};
        auto end = a_entry.find_first_of(":+-", bar);
        if (end == std::string_view::npos) end = a_entry.size();
        const auto key = FormKey(a_entry.substr(0, end));
        if (key.empty()) return {};
        return key + std::string(a_entry.substr(end));
    }

    inline std::string NormalButton(std::string_view a_entry)
    {
        a_entry = Trim(a_entry);
        const auto equals = a_entry.find('=');
        if (equals == std::string_view::npos) return {};
        const auto label = Trim(a_entry.substr(0, equals));
        if (label.empty() || label.find_first_of(",;") != std::string_view::npos) return {};
        const auto rest = a_entry.substr(equals + 1);
        const auto at = rest.find('@');
        const auto item = FormKey(rest.substr(0, at));
        if (item.empty()) return {};
        std::string out = std::string(label) + "=" + item;
        if (at != std::string_view::npos) {
            const auto need = FormKey(rest.substr(at + 1));
            if (need.empty()) return {};
            out += "@" + need;
        }
        return out;
    }

    inline std::string NormalEntryOf(const ListKey& a_list, std::string_view a_entry) { return a_list.form == EntryForm::Button ? NormalButton(a_entry) : NormalEntry(a_entry); }

    // in sWeaponKeywords a gun may have several entries, so the keyword counts too
    inline std::string EntryFor(std::string_view a_setting, std::string_view a_entry)
    {
        if (const auto* list = ListKeyNamed(a_setting); list && list->form == EntryForm::Button) {
            const auto button = NormalButton(a_entry);
            if (button.empty()) return {};
            const auto equals = button.find('=');
            return button.substr(equals + 1, button.find('@', equals) - equals - 1);
        }
        const auto normal = NormalEntry(a_entry);
        if (normal.empty()) return {};
        const auto bar = normal.find('|');
        const auto end = normal.find_first_of(":+-", bar);
        std::string out = normal.substr(0, end);
        if (a_setting == "game.sweaponkeywords" && end != std::string::npos && (normal[end] == '+' || normal[end] == '-'))
            out += "&" + FormKey(normal.substr(end + 1));
        return out;
    }

    inline int ListHas(std::string_view a_list, std::string_view a_weapon, std::string_view a_setting = {})
    {
        const auto want = FormKey(a_weapon);
        if (want.empty()) return -1;
        if (const auto* list = ListKeyNamed(a_setting); list && list->form == EntryForm::Button) {
            for (const auto& e : Entries(a_list, list->separator))
                if (EntryFor(a_setting, e) == want) return 1;
            return 0;
        }
        for (const auto& e : Entries(a_list)) {
            const auto normal = NormalEntry(e);
            if (normal.empty()) continue;
            if (normal.substr(0, normal.find_first_of(":+-", normal.find('|'))) == want) return 1;
        }
        return 0;
    }

    // dropping covered patch entries lets the player's value win whether a list's reader takes a gun's first or last entry
    inline std::string Joined(std::string_view a_setting, const std::vector<std::string>& a_added, std::string_view a_value)
    {
        const auto* list = ListKeyNamed(a_setting);
        const char separator = list ? list->separator : ',';
        const std::string sep(1, separator);
        const auto own = Entries(a_value, separator);
        std::set<std::string> taken;
        for (const auto& e : own)
            if (auto f = EntryFor(a_setting, e); !f.empty()) taken.insert(std::move(f));
        std::vector<std::string> kept;
        std::map<std::string, std::size_t> at;
        for (const auto& e : a_added) {
            const auto f = EntryFor(a_setting, e);
            if (f.empty() || taken.contains(f)) continue;
            if (const auto i = at.find(f); i != at.end()) { kept[i->second] = e; continue; }
            at[f] = kept.size();
            kept.push_back(e);
        }
        std::string out;
        for (const auto& e : kept) out += (out.empty() ? "" : sep) + e;
        for (const auto& e : own) out += (out.empty() ? "" : sep) + e;
        return out;
    }

    struct Store
    {
        struct Patch
        {
            std::string                                     name;
            std::map<std::string, std::vector<std::string>> lists;
            std::map<std::string, std::map<std::string, std::string>> weapons;
        };
        std::vector<Patch> patches;

        Patch& Of(std::string_view a_name)
        {
            for (auto& p : patches)
                if (Lower(p.name) == Lower(a_name)) return p;
            patches.push_back(Patch{ std::string(a_name), {}, {} });
            return patches.back();
        }

        // patch names in a_ignored must be lower case
        std::vector<std::string> ListOf(std::string_view a_section, std::string_view a_key, const std::set<std::string>& a_ignored = {}) const
        {
            std::vector<std::string> out;
            const auto name = SettingName(a_section, a_key);
            for (const auto& p : patches) {
                if (a_ignored.contains(Lower(p.name))) continue;
                if (const auto at = p.lists.find(name); at != p.lists.end()) out.insert(out.end(), at->second.begin(), at->second.end());
            }
            return out;
        }

        std::map<std::string, std::string> WeaponValues(std::string_view a_weapon, const std::set<std::string>& a_ignored = {}) const
        {
            std::map<std::string, std::string> out;
            const auto weapon = FormKey(a_weapon);
            for (const auto& p : patches) {
                if (a_ignored.contains(Lower(p.name))) continue;
                if (const auto w = p.weapons.find(weapon); w != p.weapons.end())
                    for (const auto& [key, value] : w->second) out[key] = value;
            }
            return out;
        }

        // the last patch wins, as patches load later to override earlier ones
        const std::string* WeaponValue(std::string_view a_weapon, std::string_view a_key, const std::set<std::string>& a_ignored = {}) const
        {
            const auto weapon = FormKey(a_weapon);
            const auto key = Lower(Trim(a_key));
            const std::string* found = nullptr;
            for (const auto& p : patches) {
                if (a_ignored.contains(Lower(p.name))) continue;
                if (const auto w = p.weapons.find(weapon); w != p.weapons.end())
                    if (const auto v = w->second.find(key); v != w->second.end()) found = &v->second;
            }
            return found;
        }
    };

    // prefixes cover magpose's sMagazineRight, sRoundFingersRight and others, each optionally with a magazine mod's ".plugin|id"
    inline bool IsWeaponKey(std::string_view a_key)
    {
        const auto k = Lower(Trim(a_key));
        if (k.empty() || k.find_first_of("=;#[]\r\n") != std::string::npos) return false;
        const std::string_view name = std::string_view{ k }.substr(0, k.find('.'));
        if (name == "sgrip" || name == "sbreech" || name == "sswunghold" || name == "sthrowhold" || name == "sthrowfingers" || name == "sthrowthumb")
            return name.size() == k.size();
        return name.starts_with("smagazine") || name.starts_with("sround");
    }

    inline std::vector<std::string> LinesWith(const std::vector<std::string>& a_lines, const std::map<std::string, std::string>& a_patch)
    {
        std::set<std::string> own;
        for (const auto& line : a_lines) {
            const auto content = line.substr(0, line.find_first_of(";#"));
            if (const auto eq = content.find('='); eq != std::string::npos) own.insert(Lower(Trim(std::string_view{ content }.substr(0, eq))));
        }
        std::vector<std::string> out = a_lines;
        for (const auto& [key, value] : a_patch)
            if (!own.contains(key)) out.push_back(key + "=" + value);
        return out;
    }

    inline std::set<std::string> IgnoredOf(std::string_view a_list)
    {
        std::set<std::string> out;
        for (const auto& e : Entries(a_list)) out.insert(Lower(e));
        return out;
    }
}
