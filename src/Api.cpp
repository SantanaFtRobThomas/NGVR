// Api.cpp - NGVR's interface for other F4SE plugins (api/NGVR_API.h): what compatibility patches give, kept in ApiLogic.h's Store.
// The user asked on 2026-11-29 for "an API for NGVR" that a separate DLL patching their weapon mods would use. A patch speaks the
// INI's own words: entries for the per-gun lists (joined before the INI's own, Config.cpp's reader) and NGVR-Weapons.ini values (used
// where the player's file has none, Hands.cpp LoadGrips). The player's files win, and [Patches] can turn patches off.
#include "Api.h"
#include "ApiLogic.h"
#include "Config.h"
#include "EquippedWeapon.h"
#include "GunMods.h"
#include "GunPalette.h"
#include "Quick.h"
#include "Reload.h"

#include "../api/NGVR_API.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cstring>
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

        // ---- From 30 November 2026: ammo switchers, gun actions, and the gun in hand ----

        // A patch's text into a buffer it gave, cut to fit and ended.
        void Say(const std::string& a_text, char* a_out, std::uint32_t a_size)
        {
            if (!a_out || a_size == 0) return;
            const std::size_t n = std::min<std::size_t>(a_text.size(), a_size - 1);
            std::memcpy(a_out, a_text.data(), n);
            a_out[n] = '\0';
        }
        std::string Heard(const char* a_text, std::size_t a_size) { return std::string(a_text, strnlen(a_text, a_size)); }

        bool AddAmmoSwitcher(const char* a_patch, NGVRAmmoOptions_t a_options, NGVRAmmoChoose_t a_choose, void* a_user)
        {
            const std::string patch = Text(a_patch);
            if (patch.empty() || !a_options || !a_choose) {
                REX::WARN("api: patch '{}' gave an ammo switcher without its callbacks: not taken", patch);
                return false;
            }
            quick::AmmoSwitcher sw;
            sw.id = patch;
            sw.patch = true;
            sw.off = [patch] { return Off(patch); };
            sw.options = [patch, a_options, a_user](std::uint32_t a_gun, std::vector<quick::Item>& a_out) {
                std::array<NGVRAmmoOption, 64> got{};
                const int n = std::min(a_options(a_user, a_gun, got.data(), static_cast<int>(got.size())), static_cast<int>(got.size()));
                for (int i = 0; i < n; ++i) {
                    const auto& o = got[static_cast<std::size_t>(i)];
                    auto* const ammo = RE::TESForm::GetFormByID(o.ammo);
                    quick::Item item;
                    item.name = o.name[0] ? Heard(o.name, sizeof o.name) : ammo ? std::string(RE::TESFullName::GetFullName(*ammo, false)) : std::format("{:08X}", o.ammo);
                    item.detail = o.current ? "in the gun" : "";
                    item.active = o.current != 0;
                    item.form = o.ammo;
                    item.key = std::to_string(o.key);
                    a_out.push_back(std::move(item));
                }
                return n > 0;
            };
            sw.choose = [patch, a_choose, a_user](std::uint32_t a_gun, const quick::Item& a_item) {
                std::uint32_t key = 0;
                std::from_chars(a_item.key.data(), a_item.key.data() + a_item.key.size(), key);
                char said[256]{};
                a_choose(a_user, a_gun, key, said, sizeof said);
                const std::string line = Heard(said, sizeof said);
                REX::INFO("api: patch '{}' switched {:08X} to '{}': {}", patch, a_gun, a_item.name, line.empty() ? std::string("said nothing") : line);
                return line;
            };
            quick::AddAmmoSwitcher(std::move(sw));
            const bool off = Off(patch);
            REX::INFO("api: patch '{}' gave an ammo switcher{}", patch, off ? "; patches are off or this one is ignored ([Patches]), so it isn't asked" : "");
            return !off;
        }

        bool AddGunActions(const char* a_patch, NGVRGunActions_t a_actions, NGVRGunAct_t a_act, void* a_user)
        {
            const std::string patch = Text(a_patch);
            if (patch.empty() || !a_actions || !a_act) {
                REX::WARN("api: patch '{}' gave gun actions without their callbacks: not taken", patch);
                return false;
            }
            gunpalette::ActionSource src;
            src.id = patch;
            src.off = [patch] { return Off(patch); };
            src.actions = [a_actions, a_user](std::uint32_t a_gun, gunpalette::GunActions& a_out) {
                NGVRGunAction got[4]{};
                if (!a_actions(a_user, a_gun, got)) return false;
                for (std::size_t i = 0; i < 4; ++i) a_out[i] = { Heard(got[i].label, sizeof got[i].label), got[i].key };
                return true;
            };
            src.act = [a_act, a_user](std::uint32_t a_gun, std::uint32_t a_key) {
                char said[256]{};
                a_act(a_user, a_gun, a_key, said, sizeof said);
                return Heard(said, sizeof said);
            };
            gunpalette::AddActionSource(std::move(src));
            const bool off = Off(patch);
            REX::INFO("api: patch '{}' gave gun actions{}", patch, off ? "; patches are off or this one is ignored ([Patches]), so they aren't asked" : "");
            return !off;
        }

        equipped::Weapon GunNow()
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            return player ? equipped::InHand(player) : equipped::Weapon{};
        }

        std::uint32_t GunInHand()
        {
            const auto gun = GunNow();
            return gun ? gun.form->GetFormID() : 0;
        }

        std::uint32_t GunAmmoInHand()
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const auto gun = GunNow();
            const auto* const ammo = player && gun ? player->GetCurrentAmmo(equipped::GunIndex()) : nullptr;
            return ammo ? ammo->GetFormID() : 0;
        }

        int GunHasKeyword(std::uint32_t a_keyword)
        {
            const auto gun = GunNow();
            auto* const form = RE::TESForm::GetFormByID(a_keyword);
            if (!gun || !form || (!form->As<RE::BGSKeyword>() && !form->As<RE::BGSListForm>())) return -1;
            return equipped::Has(gun, form) ? 1 : 0;
        }

        int GunModsInHand(std::uint32_t* a_out, int a_max)
        {
            if (!GunNow()) return -1;
            const auto mods = gunmods::ModsInHand();
            for (int i = 0; a_out && i < a_max && i < static_cast<int>(mods.size()); ++i) a_out[i] = mods[static_cast<std::size_t>(i)];
            return static_cast<int>(mods.size());
        }

        int ChangeGunMod(std::uint32_t a_mod, int a_attach, char* a_said, std::uint32_t a_saidSize)
        {
            auto* const form = RE::TESForm::GetFormByID(a_mod);
            const auto result = gunmods::Change(form ? form->As<RE::BGSMod::Attachment::Mod>() : nullptr, a_attach != 0);
            Say(result.why, a_said, a_saidSize);
            return result.done ? 1 : 0;
        }

        int QueueGunMod(std::uint32_t a_mod, int a_attach, char* a_said, std::uint32_t a_saidSize)
        {
            const auto& s = GetSettings();
            const auto gun = GunNow();
            if (!gun) {
                Say("no gun drawn", a_said, a_saidSize);
                return 0;
            }
            auto* const form = a_mod ? RE::TESForm::GetFormByID(a_mod) : nullptr;
            auto* const mod = form ? form->As<RE::BGSMod::Attachment::Mod>() : nullptr;
            if (a_mod && !mod) {
                Say(std::format("{:08X} isn't a weapon mod", a_mod), a_said, a_saidSize);
                return 0;
            }
            // With the hand reload off, or [Reload] bQueuedModsWait=0, made now, as ChangeGunMod makes it.
            if (mod && (!s.reloadEnabled || !s.reloadQueuedModsWait)) {
                const auto result = gunmods::Change(mod, a_attach != 0);
                Say(result.why, a_said, a_saidSize);
                return result.done ? 2 : 0;
            }
            std::string said;
            const int done = reload::QueueGunMod(gun.form->GetFormID(), a_mod, a_attach != 0, said);
            Say(said, a_said, a_saidSize);
            return done;
        }

        std::uint32_t QueuedGunMod()
        {
            const auto gun = GunNow();
            return gun ? reload::QueuedGunMod(gun.form->GetFormID()) : 0;
        }

        const NGVRApi g_api{
            NGVR_API_VERSION,
            static_cast<std::uint32_t>(sizeof(NGVRApi)),
            NGVR_VERSION_STRING,
            &AddToList,
            &SetWeaponValue,
            &PlayerListHas,
            &AddAmmoSwitcher,
            &AddGunActions,
            &GunInHand,
            &GunAmmoInHand,
            &GunHasKeyword,
            &GunModsInHand,
            &ChangeGunMod,
            &QueueGunMod,
            &QueuedGunMod,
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
