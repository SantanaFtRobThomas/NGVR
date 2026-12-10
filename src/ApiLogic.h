#pragma once
// ApiLogic.h - the pure parts of NGVR's API for other plugins (api/NGVR_API.h, Api.cpp): which settings a compatibility patch may add
// guns to, how its entries join the INI's, and the store of what each patch gave. No game types; tested in ApiTests.cpp.
//
// The rule everywhere: the user's own files win. A patch's entry for a list is left out where the INI's value (or the code's default
// when the INI doesn't set it) has one for the same gun, whichever way that list's reader takes a gun listed twice (most take the
// first, sCovers and the numbers the last); the patches' entries go first. A gun only listed (sSingleWeapons) can't be taken off a
// patch's list from the INI: [Patches] sIgnore leaves that patch out. A patch's value for a weapon in NGVR-Weapons.ini's form is used
// only where the user's file has none for that weapon and key, and is never written into that file.
#include <algorithm>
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
    // What each entry of a list starts with: a form's key, plugin|id (a gun, or gun:data, an ammo, an aid item), or a label and '='
    // before one ([GunPalette] sButtons' Label=plugin|id[@plugin|id]).
    enum class EntryForm
    {
        Form,
        Button
    };

    // The settings whose value is a list of forms, each named plugin|id, comma-separated (sButtons, ';'): the ones a patch may add to.
    // A new per-gun list joins here. sGunSounds isn't one: its entries are split by '|', which plugin|id holds too.
    struct ListKey
    {
        std::string_view section, key;
        EntryForm        form = EntryForm::Form;
        char             separator = ',';
    };
    inline constexpr std::array<ListKey, 28> kListKeys{ {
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

    // "section.key" in lower case, as the INI reader's sections and keys are matched.
    inline std::string SettingName(std::string_view a_section, std::string_view a_key) { return Lower(Trim(a_section)) + "." + Lower(Trim(a_key)); }

    // The list a patch may add to, by name (case aside), or null.
    inline const ListKey* FindListKey(std::string_view a_section, std::string_view a_key)
    {
        const auto name = SettingName(a_section, a_key);
        for (const auto& k : kListKeys)
            if (SettingName(k.section, k.key) == name) return &k;
        return nullptr;
    }

    // The list a patch may add to by its SettingName, or null.
    inline const ListKey* ListKeyNamed(std::string_view a_setting)
    {
        for (const auto& k : kListKeys)
            if (SettingName(k.section, k.key) == a_setting) return &k;
        return nullptr;
    }

    // A list's entries, split at a_separator (a comma, or a list's own), trimmed, the empty ones left out.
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

    // A weapon's (or any form's) key as NGVR writes them (HandLogic.h WeaponKey): the plugin in lower case, '|', the id within it as
    // six hex digits. Accepts any case, leading zeros, a 0x and spaces. Empty when it isn't one.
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

    // Each entry of a list a patch adds must start with a form's key (plugin|id, then ':' or '+' or '-' and its data, or nothing):
    // the entry with its key written as NGVR writes them, or empty when it doesn't start with one.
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

    // A [GunPalette] sButtons entry, Label=plugin|id or Label=plugin|id@plugin|id, with its keys written as NGVR writes them; empty when
    // it isn't one. The label is kept as it is, trimmed; it can't hold ',' or ';'.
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

    // An entry for a_list in its form, its keys written as NGVR writes them, or empty when it isn't one.
    inline std::string NormalEntryOf(const ListKey& a_list, std::string_view a_entry) { return a_list.form == EntryForm::Button ? NormalButton(a_entry) : NormalEntry(a_entry); }

    // What an entry is for, to tell when two are about the same thing: its form's key; in [Game] sWeaponKeywords, whose entries are
    // gun+keyword or gun-keyword and a gun may have several, the gun's and the keyword's; in [GunPalette] sButtons, the item's. Empty
    // for an entry that isn't in its list's form.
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

    // Whether a list's value has an entry for a_weapon (plugin|id, any case, leading zeros or 0x): 1 or 0, or -1 when a_weapon isn't
    // one. The entry's form is what counts, whatever follows it: fallout4.esm|09983b:LaserRifleMicrofusionCell:x is the Laser Gun's.
    // a_setting (SettingName's) for a list of another form or separator: in [GunPalette] sButtons, a button's item.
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

    // The value NGVR reads for a list (a_setting is SettingName's): a_added's entries first, each left out where a_value (the INI's, or
    // the default) has one for the same thing (EntryFor) or a later patch entry does, then a_value's entries, separated as the list is.
    inline std::string Joined(std::string_view a_setting, const std::vector<std::string>& a_added, std::string_view a_value)
    {
        const auto* list = ListKeyNamed(a_setting);
        const char separator = list ? list->separator : ',';
        const std::string sep(1, separator);
        const auto own = Entries(a_value, separator);
        std::set<std::string> taken;
        for (const auto& e : own)
            if (auto f = EntryFor(a_setting, e); !f.empty()) taken.insert(std::move(f));
        std::vector<std::string> kept;   // the patches' last entry for each thing, in the order of their first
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

    // What the patches gave, as NGVR keeps it. Each patch by its name; a later call from the same patch for the same weapon and key
    // replaces its value. A list's entries are kept in the order given, patches in the order they first called.
    struct Store
    {
        struct Patch
        {
            std::string                                     name;
            std::map<std::string, std::vector<std::string>> lists;    // SettingName -> entries
            std::map<std::string, std::map<std::string, std::string>> weapons;   // FormKey -> lower-case key -> value
        };
        std::vector<Patch> patches;

        Patch& Of(std::string_view a_name)
        {
            for (auto& p : patches)
                if (Lower(p.name) == Lower(a_name)) return p;
            patches.push_back(Patch{ std::string(a_name), {}, {} });
            return patches.back();
        }

        // The entries every patch gave a list, in order; none ignored by a_ignored (patch names, lower case).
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

        // Every key the patches gave a weapon and its value, a later patch's over an earlier one's.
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

        // A weapon's value from the patches: the last patch's that has one, as patches load later to override earlier ones.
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

    // A key a weapon's section in NGVR-Weapons.ini holds that a patch may give: the file's own sGrip and sBreech; sMagazine and sRound
    // and magpose's others of theirs (sMagazineRight, sMagazineFingers, sRoundFingersRight..., each with a ".plugin|id" of a magazine
    // mod after it or not; HeldPoseLogic.h HoldsFromLines); sSwungHold; and the throw's sThrowHold, sThrowFingers and sThrowThumb.
    inline bool IsWeaponKey(std::string_view a_key)
    {
        const auto k = Lower(Trim(a_key));
        if (k.empty() || k.find_first_of("=;#[]\r\n") != std::string::npos) return false;
        const std::string_view name = std::string_view{ k }.substr(0, k.find('.'));
        if (name == "sgrip" || name == "sbreech" || name == "sswunghold" || name == "sthrowhold" || name == "sthrowfingers" || name == "sthrowthumb")
            return name.size() == k.size();
        return name.starts_with("smagazine") || name.starts_with("sround");
    }

    // A weapon section's kept lines (HandLogic.h KeptGripFileLines) with a patch's values for the keys among a_patch (lower-case key ->
    // value) the section has none of, as "key=value" lines after its own, for HoldsFromLines.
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

    // [Patches] sIgnore: patch names, comma-separated, case aside.
    inline std::set<std::string> IgnoredOf(std::string_view a_list)
    {
        std::set<std::string> out;
        for (const auto& e : Entries(a_list)) out.insert(Lower(e));
        return out;
    }
}
