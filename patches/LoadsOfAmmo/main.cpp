// NGVR-LoadsOfAmmo.dll - NGVR's compatibility patch for Loads of Ammo (Loads.esm), a plugin of its own that tells NGVR about the mod
// through NGVR's API (api/NGVR_API.h), as NGVR-WeaponMods does for Weaponsmith Extended 2. The user asked on 29 November 2026 for Loads
// of Ammo's ammo kinds on the quick menu (PALM) and its zoom on the gun, with none of Loads' own items carried, as Fallout 4 VR's
// patch did (their play test of 29 November, 19, 22 and 23). It gives NGVR:
//   an ammo switcher for the quick menu's Ammo section: every kind of the gun's calibre, by Loads' own lists, switched by attaching
//   that kind's mod on the gun's equipped copy (NGVR's ChangeGunMod, however many copies are carried), queued with an NGVR that has
//   QueueGunMod till the gun's load allows ([Reload] bQueuedModsWait): the next magazine, or once the rounds in it are fired;
//   the gun stick menu's zoom: with a scope Loads steps, up zooms in a step and down out, by its zoom mods;
//   its kinds of the game's energy ammo to [Reload] sNoExtraRoundAmmo where the player's list has the game's.
// It reads Loads' lists by form id (Loads.h) as the game has them, so a newer Loads with more kinds needs nothing here.
//
// It needs neither Loads of Ammo nor NGVR: without Loads.esm it offers nothing, and without NGVR it does nothing. The player turns it
// off in NGVR.ini, [Patches] sIgnore=LoadsOfAmmo, or deletes the DLL.
#include <F4SE/F4SE.h>
#include <RE/Fallout.h>

#include "../../api/NGVR_API.h"
#include "Loads.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <mutex>
#include <set>
#include <string>
#include <vector>

F4SE_PLUGIN_VERSION = []() noexcept {
    F4SE::PluginVersionData v{};
    v.PluginVersion({ NGVR_VERSION_MAJOR, NGVR_VERSION_MINOR, NGVR_VERSION_PATCH, 0 });
    v.PluginName("NGVR-LoadsOfAmmo");
    v.AuthorName("NGVR contributors");
    v.UsesAddressLibrary(true);
    v.UsesAddressLibraryNG(true);
    v.IsLayoutDependent(false);
    v.IsLayoutDependentNG(false);
    v.CompatibleVersions({ F4SE::RUNTIME_LATEST });
    return v;
}();

namespace
{
    constexpr const char* kPatch = "LoadsOfAmmo";
    const NGVRApi*        g_ngvr = nullptr;

    using Mod = RE::BGSMod::Attachment::Mod;

    // Loads' lists as the game has them, read once the first time NGVR asks.
    struct Calibre
    {
        std::vector<std::size_t> kinds;   // indexes into Lists' ammo, mods and keywords
        RE::TESAmmo*             own = nullptr;
        RE::BGSKeyword*          keyword = nullptr;
        std::string              name;
    };
    struct Lists
    {
        bool                         read = false, ok = false;
        std::vector<RE::TESAmmo*>    ammo;
        std::vector<Mod*>            mods;
        std::vector<RE::BGSKeyword*> keywords;
        std::vector<Calibre>         calibres;
        RE::BGSKeyword*              ammoSlot = nullptr;
        Mod*                         defaultMod = nullptr;
        std::vector<RE::BGSKeyword*>      scopeKinds;
        std::vector<std::array<Mod*, 4>> scopeMods;   // per kind, 2x to 10x
        std::array<RE::BGSKeyword*, 4>   scopeMost{}, scopeNow{};
    };
    Lists g_lists;

    template <class T>
    T* Loads(std::uint32_t a_id)
    {
        auto* const handler = RE::TESDataHandler::GetSingleton();
        return handler ? handler->LookupForm<T>(a_id, ngvr_loads::kPlugin) : nullptr;
    }

    template <class T>
    std::vector<T*> Members(const RE::BGSListForm* a_list)
    {
        std::vector<T*> out;
        if (a_list)
            for (auto* form : a_list->arrayOfForms) out.push_back(form ? form->As<T>() : nullptr);
        return out;
    }

    // NGVR asks for the options and actions on the game's main thread and hands the choose and the act to F4SE's tasks, which run on
    // the game's worker threads: the first read is behind a lock, and the lists aren't changed after it.
    std::mutex g_readMutex;

    const Lists& Read()
    {
        std::scoped_lock lock(g_readMutex);
        auto& l = g_lists;
        if (l.read) return l;
        l.read = true;
        auto* const handler = RE::TESDataHandler::GetSingleton();
        if (!handler || !handler->LookupModByName(ngvr_loads::kPlugin)) {
            REX::INFO("{} isn't loaded: nothing to switch", ngvr_loads::kPlugin);
            return l;
        }
        using namespace ngvr_loads;
        l.ammo = Members<RE::TESAmmo>(Loads<RE::BGSListForm>(kAmmoList));
        l.mods = Members<Mod>(Loads<RE::BGSListForm>(kModList));
        l.keywords = Members<RE::BGSKeyword>(Loads<RE::BGSListForm>(kKeywordList));
        const auto lists = Members<RE::BGSListForm>(Loads<RE::BGSListForm>(kCalibreLists));
        const auto own = Members<RE::TESAmmo>(Loads<RE::BGSListForm>(kCalibreAmmo));
        const auto calibreKeywords = Members<RE::BGSKeyword>(Loads<RE::BGSListForm>(kCalibreKeywords));
        l.ammoSlot = Loads<RE::BGSKeyword>(kAmmoSlot);
        l.defaultMod = Loads<Mod>(kDefaultMod);
        if (l.ammo.empty() || l.ammo.size() != l.mods.size() || l.ammo.size() != l.keywords.size() || !l.ammoSlot || !l.defaultMod) {
            REX::WARN("Loads' ammo lists aren't as this patch knows them ({} ammo, {} mods, {} keywords; the slot {}, the default mod {}): no "
                      "ammo switching",
                l.ammo.size(), l.mods.size(), l.keywords.size(), l.ammoSlot ? "found" : "missing", l.defaultMod ? "found" : "missing");
        } else {
            for (std::size_t c = 0; c < lists.size(); ++c) {
                Calibre cal;
                cal.own = c < own.size() ? own[c] : nullptr;
                cal.keyword = c < calibreKeywords.size() ? calibreKeywords[c] : nullptr;
                const char* const id = lists[c] ? lists[c]->GetFormEditorID() : nullptr;
                cal.name = id && *id ? id : std::format("calibre {}", c);
                for (auto* kw : Members<RE::BGSKeyword>(lists[c]))
                    for (std::size_t i = 0; kw && i < l.keywords.size(); ++i)
                        if (l.keywords[i] == kw && l.ammo[i] && l.mods[i]) cal.kinds.push_back(i);
                l.calibres.push_back(std::move(cal));
            }
            l.ok = true;
        }
        l.scopeKinds = Members<RE::BGSKeyword>(Loads<RE::BGSListForm>(kScopeKinds));
        for (auto* list : Members<RE::BGSListForm>(Loads<RE::BGSListForm>(kScopeKindMods))) {
            std::array<Mod*, 4> steps{};
            const auto m = Members<Mod>(list);
            for (std::size_t i = 0; i < steps.size() && i < m.size(); ++i) steps[i] = m[i];
            l.scopeMods.push_back(steps);
        }
        const auto most = Members<RE::BGSKeyword>(Loads<RE::BGSListForm>(kScopeMost));
        const auto now = Members<RE::BGSKeyword>(Loads<RE::BGSListForm>(kScopeNow));
        for (std::size_t i = 0; i < 4; ++i) {
            l.scopeMost[i] = i < most.size() ? most[i] : nullptr;
            l.scopeNow[i] = i < now.size() ? now[i] : nullptr;
        }
        REX::INFO("Loads' lists: {} kinds of ammo in {} calibres; {} kinds of scope with {} zoom steps each", l.ammo.size(), l.calibres.size(), l.scopeKinds.size(), 4);
        return l;
    }

    bool Has(RE::BGSKeyword* a_keyword) { return a_keyword && g_ngvr->GunHasKeyword(a_keyword->GetFormID()) == 1; }

    std::vector<std::uint32_t> ModsOnGun()
    {
        std::vector<std::uint32_t> mods(64);
        const int n = g_ngvr->GunModsInHand(mods.data(), static_cast<int>(mods.size()));
        mods.resize(static_cast<std::size_t>(std::clamp(n, 0, static_cast<int>(mods.size()))));
        return mods;
    }

    bool On(const std::vector<std::uint32_t>& a_mods, const Mod* a_mod) { return a_mod && std::ranges::find(a_mods, a_mod->GetFormID()) != a_mods.end(); }

    // Whether the gun has Loads' ammo slot, on its form or a mod on it; without it Loads' own switch says the gun needs a patch.
    bool HasAmmoSlot(RE::TESObjectWEAP* a_gun, const std::vector<std::uint32_t>& a_mods)
    {
        const auto& l = g_lists;
        if (a_gun && a_gun->attachParents.HasKeyword(l.ammoSlot)) return true;
        for (const auto id : a_mods)
            if (auto* const mod = RE::TESForm::GetFormByID<Mod>(id); mod && mod->attachParents.HasKeyword(l.ammoSlot)) return true;
        return false;
    }

    // The gun's calibre: the one whose keyword a converted receiver gave it; else that of the Loads ammo mod on it; else the one
    // whose kinds have the ammo it fires, its own first.
    int CalibreOf(std::uint32_t a_ammo, const std::vector<std::uint32_t>& a_mods)
    {
        const auto& l = g_lists;
        for (std::size_t c = 0; c < l.calibres.size(); ++c)
            if (Has(l.calibres[c].keyword)) return static_cast<int>(c);
        for (std::size_t c = 0; c < l.calibres.size(); ++c)
            for (const auto i : l.calibres[c].kinds)
                if (l.mods[i] != l.defaultMod && On(a_mods, l.mods[i])) return static_cast<int>(c);
        for (std::size_t c = 0; c < l.calibres.size(); ++c)
            if (l.calibres[c].own && l.calibres[c].own->GetFormID() == a_ammo) return static_cast<int>(c);
        for (std::size_t c = 0; c < l.calibres.size(); ++c)
            for (const auto i : l.calibres[c].kinds)
                if (l.ammo[i]->GetFormID() == a_ammo) return static_cast<int>(c);
        return -1;
    }

    // The kind loaded now: the one whose mod is on the gun, else the calibre's own (the default mod's).
    std::size_t NowOf(const Calibre& a_calibre, const std::vector<std::uint32_t>& a_mods)
    {
        const auto& l = g_lists;
        for (const auto i : a_calibre.kinds)
            if (l.mods[i] != l.defaultMod && On(a_mods, l.mods[i])) return i;
        for (const auto i : a_calibre.kinds)
            if (l.mods[i] == l.defaultMod) return i;
        return a_calibre.kinds.empty() ? 0 : a_calibre.kinds.front();
    }

    std::set<std::uint32_t> g_toldNoSlot;

    int AmmoOptions(void*, std::uint32_t a_gun, NGVRAmmoOption* a_out, int a_max)
    {
        const auto& l = Read();
        if (!l.ok || !a_out || a_max <= 0) return 0;
        auto* const gun = RE::TESForm::GetFormByID<RE::TESObjectWEAP>(a_gun);
        const auto mods = ModsOnGun();
        if (!HasAmmoSlot(gun, mods)) {
            if (g_toldNoSlot.insert(a_gun).second) REX::INFO("{:08X}: no Loads ammo slot on the gun or its mods: not switched here", a_gun);
            return 0;
        }
        const std::uint32_t ammo = g_ngvr->GunAmmoInHand();
        const int c = CalibreOf(ammo, mods);
        if (c < 0) {
            if (g_toldNoSlot.insert(a_gun).second) REX::INFO("{:08X}: its ammo {:08X} is in none of Loads' calibres: not switched here", a_gun, ammo);
            return 0;
        }
        const auto& cal = l.calibres[static_cast<std::size_t>(c)];
        const auto now = NowOf(cal, mods);
        // The kind queued to come once the gun's load allows (NGVR's QueueGunMod) says so.
        const std::uint32_t next = NGVR_API_HAS(g_ngvr, QueuedGunMod) ? g_ngvr->QueuedGunMod() : 0;
        int n = 0;
        for (const auto i : cal.kinds) {
            if (n >= a_max) break;
            auto& o = a_out[n++];
            o = {};
            o.ammo = l.ammo[i]->GetFormID();
            o.key = static_cast<std::uint32_t>(i);
            o.current = i == now ? 1 : 0;
            if (next && l.mods[i]->GetFormID() == next) {
                const std::string name = std::format("{} (next)", RE::TESFullName::GetFullName(*l.ammo[i], false));
                const std::size_t len = std::min(name.size(), sizeof o.name - 1);
                std::memcpy(o.name, name.data(), len);
                o.name[len] = '\0';
                REX::INFO("{:08X}: '{}' offered, its mod {:08X} queued", a_gun, o.name, next);
            }
        }
        return n;
    }

    void Say(const std::string& a_text, char* a_out, std::uint32_t a_size)
    {
        if (!a_out || a_size == 0) return;
        const std::size_t n = std::min<std::size_t>(a_text.size(), a_size - 1);
        std::memcpy(a_out, a_text.data(), n);
        a_out[n] = '\0';
    }

    void AmmoChoose(void*, std::uint32_t a_gun, std::uint32_t a_key, char* a_said, std::uint32_t a_saidSize)
    {
        const auto& l = Read();
        if (!l.ok || a_key >= l.ammo.size()) return Say("That ammo isn't Loads of Ammo's", a_said, a_saidSize);
        const auto name = std::string(RE::TESFullName::GetFullName(*l.ammo[a_key], false));
        char why[256]{};
        // With an NGVR that queues it (QueueGunMod), the kind comes as the gun's load allows: the next magazine, or once the rounds in
        // it are fired (the user's play test of 30 November, 8); the gun's kind now, chosen again, takes back what was queued.
        if (NGVR_API_HAS(g_ngvr, QueueGunMod)) {
            const auto mods = ModsOnGun();
            const int c = CalibreOf(g_ngvr->GunAmmoInHand(), mods);
            const bool current = c >= 0 && NowOf(l.calibres[static_cast<std::size_t>(c)], mods) == a_key;
            const int done = g_ngvr->QueueGunMod(current ? 0 : l.mods[a_key]->GetFormID(), 1, why, sizeof why);
            REX::INFO("{:08X}: {} ({:08X}) {} {:08X}: {}: {}", a_gun, name, l.ammo[a_key]->GetFormID(), current ? "kept: the queued kind taken back instead of" : "queued with",
                l.mods[a_key]->GetFormID(), done == 2 ? "done now" : done == 1 ? "queued" : "not done", why);
            Say(current ? name : done == 2 ? name : done == 1 ? std::format("{} next, {}", name, why) : std::format("{}: not switched", name), a_said, a_saidSize);
            return;
        }
        const int done = g_ngvr->ChangeGunMod(l.mods[a_key]->GetFormID(), 1, why, sizeof why);
        REX::INFO("{:08X}: {} ({:08X}) loaded with {:08X}: {}: {}", a_gun, name, l.ammo[a_key]->GetFormID(), l.mods[a_key]->GetFormID(), done ? "done" : "not done", why);
        Say(done ? name : std::format("{}: not switched", name), a_said, a_saidSize);
    }

    // The scope's zoom: its kind (recon, night vision, else normal), the most it zooms, and the step now: the zoom mod's on the gun's
    // copy (its mods change as they're attached, its keywords only as it's equipped again), else the step its keywords say, else the most.
    struct Zoom
    {
        int kind = -1, most = -1, now = -1;
    };
    Zoom ZoomOf()
    {
        const auto& l = g_lists;
        Zoom z;
        for (int i = 3; i >= 0 && z.most < 0; --i)
            if (Has(l.scopeMost[static_cast<std::size_t>(i)])) z.most = i;
        if (z.most < 0 || l.scopeMods.empty()) return {};
        for (std::size_t k = 0; k < l.scopeKinds.size() && z.kind < 0; ++k)
            if (Has(l.scopeKinds[k])) z.kind = static_cast<int>(k);
        if (z.kind < 0 || static_cast<std::size_t>(z.kind) >= l.scopeMods.size()) z.kind = static_cast<int>(l.scopeMods.size()) - 1;   // normal
        const auto mods = ModsOnGun();
        for (int i = 0; i < 4 && z.now < 0; ++i)
            if (On(mods, l.scopeMods[static_cast<std::size_t>(z.kind)][static_cast<std::size_t>(i)])) z.now = i;
        for (int i = 0; i < 4 && z.now < 0; ++i)
            if (Has(l.scopeNow[static_cast<std::size_t>(i)])) z.now = i;
        if (z.now < 0) z.now = z.most;
        return z;
    }
    constexpr std::uint32_t kIn = 1, kOut = 2;

    bool GunActions(void*, std::uint32_t, NGVRGunAction* a_out)
    {
        Read();
        const auto z = ZoomOf();
        if (z.most < 1 || !a_out) return false;
        // Right zooms in and left out, as the user asked (their play test of 30 November: "only up/left/right ... left reduce zoom, right
        // increase zoom"; down is the hammer's thumb, up NGVR's laser and torch); a side shows only while there's a step that way.
        const auto put = [&](NGVRGunAction& a_slot, const char* a_what, int a_step, std::uint32_t a_key) {
            Say(std::format("{} {}", a_what, ngvr_loads::kZoom[static_cast<std::size_t>(a_step)]), a_slot.label, sizeof a_slot.label);
            a_slot.key = a_key;
        };
        if (z.now < z.most) put(a_out[1], "Zoom in", z.now + 1, kIn);
        if (z.now > 0) put(a_out[3], "Zoom out", z.now - 1, kOut);
        return true;
    }

    // A step in or out from the step now as the act comes, so pushes quicker than the menu's labels still step one at a time.
    void GunAct(void*, std::uint32_t a_gun, std::uint32_t a_key, char* a_said, std::uint32_t a_saidSize)
    {
        const auto& l = Read();
        const auto z = ZoomOf();
        const int to = z.now + (a_key == kIn ? 1 : a_key == kOut ? -1 : 0);
        if (z.most < 0 || to == z.now || to < 0 || to > z.most)
            return Say(std::format("{:08X}'s scope, at {} of {}, doesn't zoom {} from there", a_gun, z.now < 0 ? "?" : ngvr_loads::kZoom[static_cast<std::size_t>(z.now)],
                           z.most < 0 ? "?" : ngvr_loads::kZoom[static_cast<std::size_t>(z.most)], a_key == kIn ? "in" : "out"),
                a_said, a_saidSize);
        const auto step = static_cast<std::size_t>(to);
        Mod* const mod = l.scopeMods[static_cast<std::size_t>(z.kind)][step];
        if (!mod) return Say("no zoom mod for that step", a_said, a_saidSize);
        char why[256]{};
        const int done = g_ngvr->ChangeGunMod(mod->GetFormID(), 1, why, sizeof why);
        Say(std::format("zoom {} ({:08X}) from {}: {}: {}", ngvr_loads::kZoom[step], mod->GetFormID(), ngvr_loads::kZoom[static_cast<std::size_t>(z.now)], done ? "done" : "not done", why),
            a_said, a_saidSize);
    }

    void Give()
    {
        const NGVRApi* const ngvr = NGVR_GetApi();
        if (!ngvr) {
            REX::INFO("NGVR isn't loaded, or is older than API version {}: nothing to give", NGVR_API_VERSION);
            return;
        }
        REX::INFO("NGVR {} (API version {})", ngvr->ngvrVersion ? ngvr->ngvrVersion : "?", ngvr->version);
        if (!NGVR_API_HAS(ngvr, ChangeGunMod)) {
            REX::INFO("this NGVR has no ammo switchers or gun actions (no ChangeGunMod): no ammo switching or zoom");
        } else {
            g_ngvr = ngvr;
            REX::INFO("the ammo switcher: {}", ngvr->AddAmmoSwitcher(kPatch, &AmmoOptions, &AmmoChoose, nullptr) ? "given" : "refused (NGVR.log says why)");
            REX::INFO("the zoom on the gun stick menu: {}", ngvr->AddGunActions(kPatch, &GunActions, &GunAct, nullptr) ? "given" : "refused (NGVR.log says why)");
        }

        // The energy ammo kinds follow the player's choice for the game's ammo, asked of NGVR one at a time.
        if (!NGVR_API_HAS(ngvr, PlayerListHas)) {
            REX::INFO("this NGVR can't say what the player's lists hold (no PlayerListHas): Loads' energy ammo left off sNoExtraRoundAmmo");
            return;
        }
        std::string kinds;
        for (const auto& k : ngvr_loads::kNoExtraRound) {
            const int has = ngvr->PlayerListHas("Reload", "sNoExtraRoundAmmo", k.like);
            REX::INFO("{} ({}): the player's sNoExtraRoundAmmo {} {}: {}", k.name, k.ammo, has == 1 ? "has" : has == 0 ? "hasn't" : "can't say whether it has", k.like,
                has == 1 ? "given" : "left out");
            if (has == 1) kinds += (kinds.empty() ? "" : ",") + std::string(k.ammo);
        }
        if (!kinds.empty()) {
            const int taken = ngvr->AddToList(kPatch, "Reload", "sNoExtraRoundAmmo", kinds.c_str());
            if (taken < 0) REX::INFO("[Reload] sNoExtraRoundAmmo: refused (NGVR.log says why: an NGVR older than this list, or the patch turned off)");
            else REX::INFO("[Reload] sNoExtraRoundAmmo: {} entries", taken);
        }
    }
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* a_f4se)
{
    F4SE::Init(a_f4se, { .logName = "NGVR-LoadsOfAmmo" });
    REX::INFO("NGVR-LoadsOfAmmo {} loading", NGVR_VERSION_STRING);
    // NGVR's API is asked at PostLoad, every plugin loaded by then; NGVR reads what it was given at PostPostLoad. Loads' lists are read
    // the first time NGVR asks, on the game's thread with the game's data loaded.
    F4SE::GetMessagingInterface()->RegisterListener([](F4SE::MessagingInterface::Message* a_msg) {
        if (a_msg->type == F4SE::MessagingInterface::kPostLoad) Give();
    });
    return true;
}
