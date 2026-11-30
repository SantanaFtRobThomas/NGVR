#include "GunLaser.h"
#include "Config.h"
#include "ConfigLogic.h"
#include "EquippedWeapon.h"
#include "GunMods.h"
#include "GunPalette.h"
#include "GunPaletteLogic.h"
#include "Hands.h"

#include <algorithm>
#include <atomic>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace ngvr::laser
{
    namespace
    {
        using Mod = RE::BGSMod::Attachment::Mod;
        using gunpalette::IsLaserName;
        using gunpalette::IsOffName;
        using gunpalette::IsSwitchName;
        using gunpalette::IsTorchName;
        using gunpalette::LaserMod;

        // Every weapon mod with "laser" or a torch's word in its name (IsSwitchName), by its attach point; only the points with an off
        // one and an on one are switches. Read once, the first time it's asked.
        std::map<const RE::BGSKeyword*, std::vector<LaserMod>> g_byPoint;
        bool g_read = false;
        // The on mod each gun's slot had when it was switched off, to go back to: (gun form, attach point) to mod.
        std::map<std::pair<std::uint32_t, const RE::BGSKeyword*>, std::uint32_t> g_wasOn;

        // [GunPalette] bLaserSwitchSight: the kinds of gun (plugin|id) NGVR's own sight is off for, kept in NGVR-LaserOff.txt, a line each.
        std::mutex            g_ownMutex;
        std::set<std::string> g_ownOff;                 // under g_ownMutex
        std::atomic<bool>     g_anyOwnOff{ false };
        std::atomic<std::uint32_t> g_ownSerial{ 1 };    // changes with g_ownOff
        constexpr const wchar_t* kOwnFile = L"NGVR-LaserOff.txt";

        void LoadOwn()
        {
            std::ifstream in(PluginFile(kOwnFile));
            std::set<std::string> got;
            for (std::string line; std::getline(in, line);) {
                while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
                if (!line.empty() && line[0] != '#' && line.find('|') != std::string::npos) got.insert(config::lower(line));
            }
            std::scoped_lock l(g_ownMutex);
            g_ownOff = std::move(got);
            g_anyOwnOff = !g_ownOff.empty();
            if (!g_ownOff.empty()) REX::INFO("laser: NGVR's own sight off for {} kinds of gun (NGVR-LaserOff.txt)", g_ownOff.size());
        }

        void SaveOwn()   // under g_ownMutex
        {
            std::ostringstream out;
            out << "# The guns NGVR's own laser sight is off for, turned off on the gun stick menu ([GunPalette] bLaserSwitchSight). A line each.\n";
            for (const auto& k : g_ownOff) out << k << "\n";
            std::ofstream f(PluginFile(kOwnFile), std::ios::trunc);
            f << out.str();
            if (!f) REX::WARN("laser: couldn't write NGVR-LaserOff.txt");
        }

        bool OwnApplies() { const auto& s = GetSettings(); return s.sightEnabled && s.gunPaletteLaserSight; }
        bool OwnOffFor(const std::string& a_key)
        {
            std::scoped_lock l(g_ownMutex);
            return g_ownOff.contains(a_key);
        }
        void SetOwn(const std::string& a_key, bool a_on)
        {
            std::scoped_lock l(g_ownMutex);
            const bool changed = a_on ? g_ownOff.erase(a_key) > 0 : g_ownOff.insert(a_key).second;
            g_anyOwnOff = !g_ownOff.empty();
            ++g_ownSerial;
            if (changed) SaveOwn();
        }
        std::string GunKey(std::uint32_t a_gun) { return config::lower(hands::FormKey(RE::TESForm::GetFormByID(a_gun))); }

        const RE::BGSKeyword* PointOf(const Mod* a_mod)
        {
            return a_mod ? RE::detail::BGSKeywordGetTypedKeywordByIndex(RE::KeywordType::kAttachPoint, a_mod->attachPoint.keywordIndex) : nullptr;
        }

        // Asked from the game's main thread (the actions) and F4SE's task threads (the act): the first read is behind a lock, and
        // g_byPoint isn't changed after it.
        std::mutex g_readMutex;
        void Read()
        {
            std::scoped_lock lock(g_readMutex);
            if (g_read) return;
            auto* const handler = RE::TESDataHandler::GetSingleton();
            if (!handler) return;
            g_read = true;
            std::map<const RE::BGSKeyword*, std::vector<LaserMod>> all;
            for (auto* mod : handler->GetFormArray<Mod>()) {
                if (!mod || mod->targetFormType.get() != RE::ENUM_FORM_ID::kWEAP) continue;
                const std::string name(RE::TESFullName::GetFullName(*mod));
                const auto* point = PointOf(mod);
                if (point && IsSwitchName(name)) all[point].push_back({ mod->GetFormID(), name });
            }
            int switches = 0;
            for (auto& [point, mods] : all)
                if (std::ranges::any_of(mods, [](const LaserMod& m) { return IsOffName(m.name); }) &&
                    std::ranges::any_of(mods, [](const LaserMod& m) { return !IsOffName(m.name); })) {
                    g_byPoint[point] = std::move(mods);
                    ++switches;
                }
            REX::INFO("laser: {} attach points with a laser's or a torch's on and off mods ([GunPalette] bLaserSwitch)", switches);
            for (const auto& [point, mods] : g_byPoint) {
                std::string names;
                for (const auto& m : mods) names += std::format("{}{:08X} '{}'", names.empty() ? "" : ", ", m.id, m.name);
                REX::INFO("laser: {}: {}", point->GetFormEditorID() ? point->GetFormEditorID() : "?", names);
            }
        }

        // The gun in hand's laser slots: each mod on it that's one of a switch's, with its point.
        struct Slot
        {
            const RE::BGSKeyword* point;
            LaserMod              now;
        };
        std::vector<Slot> SlotsInHand()
        {
            Read();
            std::vector<Slot> out;
            for (const auto id : gunmods::ModsInHand()) {
                auto* const mod = RE::TESForm::GetFormByID<Mod>(id);
                const auto* point = PointOf(mod);
                const auto at = point ? g_byPoint.find(point) : g_byPoint.end();
                if (at == g_byPoint.end()) continue;
                for (const auto& m : at->second)
                    if (m.id == id) out.push_back({ point, m });
            }
            return out;
        }

        bool AnyOn(const std::vector<Slot>& a_slots)
        {
            return std::ranges::any_of(a_slots, [](const Slot& s) { return !IsOffName(s.now.name); });
        }

        constexpr std::uint32_t kOff = 0, kOn = 1;

        // [GunPalette] bModLaserHidesOwn: the gun in hand has a laser of its own that bLaserSwitch switches, so NGVR's beam isn't drawn on
        // it (the user's play test of 30 November, 6: on the Elysium they couldn't tell NGVR's beam from the gun's). Set by the actions
        // as they're asked (the game's thread, every 0.2 s with the gun drawn), read by OwnSightOn (the hands' thread).
        std::atomic<std::uint32_t> g_modLaserGun{ 0 };

        bool IsTorchSlot(const Slot& a_slot)
        {
            const auto at = g_byPoint.find(a_slot.point);
            return IsTorchName(a_slot.now.name) || (at != g_byPoint.end() && std::ranges::any_of(at->second, [](const LaserMod& m) { return IsTorchName(m.name); }));
        }

        // Up, as the user asked (their play test of 30 November, new issue: "only up/left/right ... up turn laser/torch on/off"): down is
        // the hammer's thumb ([Reload] bHammerFlick).
        bool Actions(std::uint32_t a_gun, gunpalette::GunActions& a_out)
        {
            const auto slots = SlotsInHand();
            const bool modLaser = std::ranges::any_of(slots, [](const Slot& s) { return !IsTorchSlot(s); });
            g_modLaserGun = modLaser && GetSettings().gunPaletteModLaserHidesOwn ? a_gun : 0;
            const bool own = OwnApplies() && a_gun && !(modLaser && GetSettings().gunPaletteModLaserHidesOwn);
            if (slots.empty() && !own) return false;
            const bool on = AnyOn(slots) || (own && !OwnOffFor(GunKey(a_gun)));
            const bool torch = std::ranges::any_of(slots, IsTorchSlot);
            const bool laser = own || modLaser;
            const char* const what = laser && torch ? "Laser and torch" : torch ? "Torch" : "Laser";
            gunpalette::GunAction& up = a_out[0];
            up = { std::format("{} {}", what, on ? "off" : "on"), on ? kOff : kOn };
            return true;
        }

        // Every slot to off, or every one back on: Wana's SA58 has the sight's place and its colour, each with an off; a gun with a laser
        // and a torch both. And NGVR's own, unless the gun's own laser hides it (bModLaserHidesOwn).
        std::string Act(std::uint32_t a_gun, std::uint32_t a_key)
        {
            const bool toOn = a_key == kOn;
            std::string said;
            if (OwnApplies() && a_gun && g_modLaserGun.load() != a_gun) {
                const auto key = GunKey(a_gun);
                SetOwn(key, toOn);
                said = std::format("NGVR's sight {} for {}", toOn ? "on" : "off", key);
            }
            for (const auto& s : SlotsInHand()) {
                if (IsOffName(s.now.name) != toOn) continue;
                const auto key = std::pair{ a_gun, s.point };
                const auto remembered = g_wasOn.contains(key) ? g_wasOn[key] : 0;
                const auto point = g_byPoint.find(s.point);
                if (point == g_byPoint.end()) continue;
                const auto to = gunpalette::LaserSwitchTo(s.now, point->second, remembered);
                auto* const mod = RE::TESForm::GetFormByID<Mod>(to);
                if (!mod) {
                    said += std::format("{}'{}': nothing to switch to", said.empty() ? "" : "; ", s.now.name);
                    continue;
                }
                if (!toOn) g_wasOn[key] = s.now.id;
                const auto result = gunmods::Change(mod, true);
                said += std::format("{}'{}' to '{}': {}", said.empty() ? "" : "; ", s.now.name, RE::TESFullName::GetFullName(*mod), result.why);
            }
            return said.empty() ? std::string("no laser or torch to switch") : said;
        }
    }

    bool OwnSightOn(RE::PlayerCharacter* a_player)
    {
        // With the stick menu, its laser switch or that switch's sight off, or its grip left to the game's grenade throw
        // (bStickMenuLeavesThrow), there's no way to turn a gun's beam back on: none is kept off then.
        const auto& s = GetSettings();
        // bModLaserHidesOwn: the gun's own laser, not NGVR's beam.
        const std::uint32_t hidden = g_modLaserGun.load();
        if (hidden && s.gunPaletteLaser && s.gunPaletteStickMenu) {
            const auto* drawn = equipped::InHand(a_player).form;
            if (drawn && drawn->GetFormID() == hidden) return false;
        }
        if (!g_anyOwnOff || !s.gunPaletteLaser || !s.gunPaletteLaserSight || !s.gunPaletteStickMenu || gunpalette::GripLeftToThrow()) return true;
        static std::uint32_t s_gun = 0, s_serial = 0;
        static bool s_on = true;
        const auto* gun = equipped::InHand(a_player).form;
        const std::uint32_t id = gun ? gun->GetFormID() : 0;
        if (id != s_gun || g_ownSerial != s_serial) {
            s_gun = id;
            s_serial = g_ownSerial;
            s_on = !id || !OwnOffFor(GunKey(id));
        }
        return s_on;
    }

    void Install()
    {
        LoadOwn();
        gunpalette::ActionSource src;
        src.id = "Laser";
        src.actions = Actions;
        src.act = Act;
        src.off = [] { return !GetSettings().gunPaletteLaser; };
        gunpalette::AddActionSource(std::move(src));
    }
}
