// NGVR-LoadsOfAmmo.dll - NGVR's compatibility patch for Loads of Ammo (Loads.esm), a plugin of its own that tells NGVR about the mod
// through NGVR's API (api/NGVR_API.h), as NGVR-WeaponMods does for Weaponsmith Extended 2. The user asked on 29 November 2026 for Loads
// of Ammo to have "zoom change on the palette, and the ammo selector on PALM" as a compatibility patch like Weaponsmith's. It gives:
// the gun palette's Zoom in and Zoom out buttons ([GunPalette] sButtons), the quick menu's Ammo section its eight ammo items ([Quick]
// sAmmoItems), and its kinds of the game's energy ammo to [Reload] sNoExtraRoundAmmo where the player's list has the game's. What it
// gives is in Loads.h: only form ids and NGVR's own words.
//
// It needs neither Loads of Ammo nor NGVR: an entry for a plugin that isn't loaded never matches, and without NGVR it does nothing. The
// player turns it off in NGVR.ini, [Patches] sIgnore=LoadsOfAmmo, or deletes the DLL.
#include <F4SE/F4SE.h>

#include "../../api/NGVR_API.h"
#include "Loads.h"

#include <string>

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

    void Log(const char* a_section, const char* a_key, int a_taken)
    {
        if (a_taken < 0) REX::INFO("[{}] {}: refused (NGVR.log says why: an NGVR older than this list, or the patch turned off)", a_section, a_key);
        else REX::INFO("[{}] {}: {} entries", a_section, a_key, a_taken);
    }

    void Give()
    {
        const NGVRApi* const ngvr = NGVR_GetApi();
        if (!ngvr) {
            REX::INFO("NGVR isn't loaded, or is older than API version {}: nothing to give", NGVR_API_VERSION);
            return;
        }
        REX::INFO("NGVR {} (API version {})", ngvr->ngvrVersion ? ngvr->ngvrVersion : "?", ngvr->version);
        Log("GunPalette", "sButtons", ngvr->AddToList(kPatch, "GunPalette", "sButtons", ngvr_loads::kButtons));
        Log("Quick", "sAmmoItems", ngvr->AddToList(kPatch, "Quick", "sAmmoItems", ngvr_loads::kAmmoItems));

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
        if (!kinds.empty()) Log("Reload", "sNoExtraRoundAmmo", ngvr->AddToList(kPatch, "Reload", "sNoExtraRoundAmmo", kinds.c_str()));
    }
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* a_f4se)
{
    F4SE::Init(a_f4se, { .logName = "NGVR-LoadsOfAmmo" });
    REX::INFO("NGVR-LoadsOfAmmo {} loading", NGVR_VERSION_STRING);
    // NGVR's API is asked at PostLoad, every plugin loaded by then; NGVR reads what it was given at PostPostLoad.
    F4SE::GetMessagingInterface()->RegisterListener([](F4SE::MessagingInterface::Message* a_msg) {
        if (a_msg->type == F4SE::MessagingInterface::kPostLoad) Give();
    });
    return true;
}
