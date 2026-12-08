#include "GunLaser.h"
#include "Config.h"
#include "ConfigLogic.h"
#include "EquippedWeapon.h"
#include "GunMods.h"
#include "GunPalette.h"
#include "GunPaletteLogic.h"
#include "BoneTree.h"
#include "Hands.h"

#include <algorithm>
#include <atomic>
#include <chrono>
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
        using gunpalette::IsBeamNode;
        using gunpalette::IsTorchName;
        using gunpalette::IsColourName;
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
            out << "# The guns whose laser is off, turned off on the gun stick menu: NGVR's own sight ([GunPalette] bLaserSwitchSight) and a laser\n"
                   "# attachment's beam with no off mod (sLaserBeamNodes). A line each.\n";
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
            // A laser's colour with no laser on the gun to colour is no laser: Wana's Operator with its 6x Telescopic Scope has its
            // "[Laser Colour] - Green" and no "[Laser Sight]", and NGVR's beam was hidden for it as if the gun had one of its own (the
            // user's weapon test of 8 December: "the laser (NGVR's laser) doesn't show"; ops2).
            const auto colour = [](const Slot& a_slot) { return IsColourName(a_slot.now.name); };
            const bool coloured = std::ranges::any_of(out, [&](const Slot& a_slot) { return !colour(a_slot) && IsLaserName(a_slot.now.name); });
            if (!coloured) std::erase_if(out, colour);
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
        // [GunPalette] sLaserBeamNodes: the gun in hand whose model has a laser's beam or dot nodes, set by Beams (the hands' thread), read
        // by the actions and the act (the game's).
        std::atomic<std::uint32_t> g_beamGun{ 0 };
        // The gun in hand when it has a laser with an off mod (bLaserSwitch's own way): its beam nodes, if its model names any, are the
        // on mod's, and switching the mod is the switch, so they're left alone. Set by the actions.
        std::atomic<std::uint32_t> g_switchGun{ 0 };
        bool BeamsApply() { const auto& s = GetSettings(); return s.gunPaletteLaser && s.gunPaletteStickMenu && !s.gunPaletteBeamNodes.empty(); }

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
            // A laser attachment with no off mod: its beam and dot nodes (sLaserBeamNodes), kept per kind of gun as NGVR's own beam is.
            const bool switchLaser = std::ranges::any_of(slots, [](const Slot& s) { return !IsTorchSlot(s); });
            g_switchGun = switchLaser ? a_gun : 0;
            const bool beams = a_gun && g_beamGun.load() == a_gun && !switchLaser;
            const bool modLaser = beams || switchLaser;
            g_modLaserGun = modLaser && GetSettings().gunPaletteModLaserHidesOwn ? a_gun : 0;
            static std::uint32_t s_said = 0;   // the gun this was last said for
            if (a_gun && a_gun != s_said && modLaser && GetSettings().gunPaletteModLaserHidesOwn) {
                std::string mods;
                for (const auto& slot : slots) mods += std::format("{}'{}'", mods.empty() ? "" : ", ", slot.now.name);
                REX::INFO("laser: {:08X} has a laser of its own ({}){}: NGVR's beam isn't drawn on it ([GunPalette] bModLaserHidesOwn)", a_gun,
                    mods.empty() ? std::string("beam nodes in its model") : mods, AnyOn(slots) ? ", on" : ", off");
            }
            if (a_gun) s_said = a_gun;
            const bool own = OwnApplies() && a_gun && !(modLaser && GetSettings().gunPaletteModLaserHidesOwn);
            if (slots.empty() && !own && !beams) return false;
            const bool on = AnyOn(slots) || ((own || beams) && !OwnOffFor(GunKey(a_gun)));
            const bool torch = std::ranges::any_of(slots, IsTorchSlot);
            const bool laser = own || modLaser;   // beams among modLaser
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
            const bool beams = a_gun && g_beamGun.load() == a_gun && g_switchGun.load() != a_gun;
            if (a_gun && ((OwnApplies() && g_modLaserGun.load() != a_gun) || beams)) {
                const auto key = GunKey(a_gun);
                SetOwn(key, toOn);
                said = std::format("{} {} for {}", beams ? "the attachment's beam (sLaserBeamNodes)" : "NGVR's sight", toOn ? "on" : "off", key);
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

    namespace
    {
        // The beam nodes under a_object: each named by sLaserBeamNodes counted, and culled or shown as a_off says. Only those this
        // culled are shown again (a_ours), so one the game or the model hides stays hidden.
        void WalkBeams(RE::NiAVObject* a_object, std::string_view a_list, bool a_off, int a_depth, int& a_found, std::vector<RE::NiPointer<RE::NiAVObject>>& a_ours)
        {
            if (!a_object || a_depth > 40) return;
            if (IsBeamNode(a_object->name.c_str(), a_list)) {
                ++a_found;
                if (a_off && !a_object->GetAppCulled()) {
                    a_object->SetAppCulled(true);
                    a_ours.emplace_back(a_object);
                }
                return;   // what's under a beam node goes with it
            }
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children) WalkBeams(child.get(), a_list, a_off, a_depth + 1, a_found, a_ours);
        }
    }

    namespace
    {
        // [GunPalette] bModLaserAlongGun: a billboard named by sLaserBeamNodes under a_object, which the game would turn to face the eye
        // (modes 0 to 5, 0x1416dbc80), set to mode 6, past the game's switch: its world turn is then its parent's times its own, the
        // gun's line. The beams seen (the Elysium's 'LaserSightBeam', WE2's P99 'Beam') are mode 1 over a tube 0.07 units across, the
        // same from any side, so nothing need turn it to the eye. The game's UpdateWorldData for a billboard (0x1416dbae0) moves it and
        // leaves its turn, which only a cull sets, so the turn the game gave it held
        // while the gun moves: Beams sets it from the parent each frame. Collects them (g_alongBoards) and counts those set.
        std::vector<RE::NiPointer<RE::NiAVObject>> g_alongBoards;   // the gun in hand's, as last walked (the hands' thread)

        void LaserAlongGun(RE::NiAVObject* a_object, std::string_view a_list, int a_depth, int& a_found, int& a_set, std::string& a_said)
        {
            if (!a_object || a_depth > 40) return;
            if (const auto* rtti = a_object->GetRTTI(); rtti && std::string_view(rtti->GetName()) == "NiBillboardNode" && IsBeamNode(a_object->name.c_str(), a_list)) {
                ++a_found;
                if (g_alongBoards.size() < 8) g_alongBoards.emplace_back(a_object);
                auto& mode = static_cast<RE::NiBillboardNode*>(a_object)->flags.flags;
                if ((mode & 7) <= 5) {
                    if (a_said.size() < 200) a_said += std::format("{}'{}' (mode {})", a_said.empty() ? "" : ", ", a_object->name.c_str(), mode & 7);
                    mode = static_cast<std::uint16_t>((mode & ~7) | 6);
                    ++a_set;
                }
            }
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children) LaserAlongGun(child.get(), a_list, a_depth + 1, a_found, a_set, a_said);
        }
    }

    void Beams(RE::NiAVObject* a_weapon, std::uint32_t a_gun)
    {
        const auto& s = GetSettings();
        // bModLaserAlongGun: walked twice a second and as the gun changes (a mod attached builds the model again, its beam turned to the
        // eye); turned each frame.
        if (s.gunPaletteModLaserAlongGun && a_weapon && a_gun && !s.gunPaletteBeamNodes.empty()) {
            static std::uint32_t s_alongGun = 0;
            static auto s_alongAt = std::chrono::steady_clock::time_point{};
            if (const auto now = std::chrono::steady_clock::now(); a_gun != s_alongGun || now - s_alongAt > std::chrono::milliseconds(500)) {
                s_alongGun = a_gun;
                s_alongAt = now;
                g_alongBoards.clear();
                int found = 0, set = 0;
                std::string said;
                LaserAlongGun(a_weapon, s.gunPaletteBeamNodes, 0, found, set, said);
                if (set) REX::INFO("laser: {:08X}: its own beam {} turned to the eye by the game, left on the gun's line ([GunPalette] bModLaserAlongGun)", a_gun, said);
            }
            // The billboard's world turn from its parent's and its own, and what's under it moved with it. Mode 6 alone left the beam
            // pointing at the view's middle as before (lzve, batch-1885); with this it runs along the barrel (lzvc against lzvd,
            // batch-1884, the beam drawn 30 times as thick to be seen).
            for (auto& b : g_alongBoards) {
                if (!b || !b->parent) continue;
                hands::FromXform(hands::Compose(hands::ToXform(b->parent->world), hands::ToXform(b->local)), b->world);
                RE::NiUpdateData data;
                if (auto* const node = b->IsNode())
                    for (auto& c : node->children)
                        if (c) c->UpdateDownwardPass(data, 0);
            }
        } else if (!g_alongBoards.empty()) {
            g_alongBoards.clear();
        }
        static std::vector<RE::NiPointer<RE::NiAVObject>> s_ours;   // the nodes culled here, to show again
        static std::uint32_t s_gun = 0, s_serial = 0;
        static bool s_off = false;
        static int s_found = -1;
        static auto s_walked = std::chrono::steady_clock::time_point{};
        const auto showOurs = [] {
            for (auto& n : s_ours)
                if (n && n->GetAppCulled()) n->SetAppCulled(false);
            s_ours.clear();
        };
        if (!a_weapon || !a_gun || !BeamsApply()) {
            showOurs();
            g_beamGun = 0;
            s_gun = 0;
            s_found = -1;
            return;
        }
        // Off as the stick menu left it for this kind of gun, unless its grip's left to the game's grenade throw (no way back on then).
        if (a_gun != s_gun || g_ownSerial.load() != s_serial) {
            if (a_gun != s_gun) s_found = -1;
            s_gun = a_gun;
            s_serial = g_ownSerial.load();
            s_off = OwnOffFor(GunKey(a_gun));
        }
        const bool off = s_off && !gunpalette::GripLeftToThrow() && g_switchGun.load() != a_gun;
        if (!off && !s_ours.empty()) showOurs();
        // Looked over every frame while the gun has beam nodes and its laser is off (a model built again, a mod attached, comes with them
        // drawn), else twice a second.
        const auto now = std::chrono::steady_clock::now();
        if (!(off && s_found > 0) && s_found >= 0 && now - s_walked < std::chrono::milliseconds(500)) return;
        s_walked = now;
        int found = 0;
        const std::size_t before = s_ours.size();
        WalkBeams(a_weapon, s.gunPaletteBeamNodes, off, 0, found, s_ours);
        if (found != s_found || s_ours.size() != before)
            REX::INFO("laser: {:08X}: {} beam nodes in its model (sLaserBeamNodes){}", a_gun, found,
                s_ours.size() != before ? std::format(", {} left undrawn: its laser is off", s_ours.size() - before) : std::string{});
        s_found = found;
        g_beamGun = found > 0 ? a_gun : 0;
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
