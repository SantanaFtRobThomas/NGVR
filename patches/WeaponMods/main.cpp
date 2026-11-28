// NGVR-WeaponMods.dll - NGVR's compatibility patch for Weaponsmith Extended 2 and the weapon mods installed beside it, a plugin of
// its own that tells NGVR about their guns through NGVR's API (api/NGVR_API.h). The user asked on 2026-11-29 for their FO4VR weapon
// mods to be brought to NGVR and, where they need it, patched as a separate DLL. What it gives is in Guns.h: only form ids, NGVR's
// list names and node names, measured in the game (the 2026-11-29 sweep of 140 guns, wsw0-5), nothing of the mods themselves.
//
// It needs none of the mods: an entry for a plugin that isn't loaded never matches a gun. Without NGVR it does nothing. The player
// turns it off in NGVR.ini, [Patches] sIgnore=WeaponMods, or deletes the DLL.
#include <F4SE/F4SE.h>

#include "../../api/NGVR_API.h"
#include "Guns.h"

#include <map>
#include <string>

F4SE_PLUGIN_VERSION = []() noexcept {
    F4SE::PluginVersionData v{};
    v.PluginVersion({ NGVR_VERSION_MAJOR, NGVR_VERSION_MINOR, NGVR_VERSION_PATCH, 0 });
    v.PluginName("NGVR-WeaponMods");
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
    constexpr const char* kPatch = "WeaponMods";

    void Give()
    {
        const NGVRApi* const ngvr = NGVR_GetApi();
        if (!ngvr) {
            REX::INFO("NGVR isn't loaded, or is older than API version {}: nothing to give", NGVR_API_VERSION);
            return;
        }
        REX::INFO("NGVR {} (API version {})", ngvr->ngvrVersion ? ngvr->ngvrVersion : "?", ngvr->version);
        // One call per list, its entries comma-separated.
        std::map<std::pair<std::string, std::string>, std::string> lists;
        for (const auto& e : ngvr_weaponmods::kListEntries) {
            auto& into = lists[{ e.section, e.key }];
            into += (into.empty() ? "" : ",") + std::string(e.entry);
        }
        int taken = 0;
        for (const auto& [where, entries] : lists) {
            const int n = ngvr->AddToList(kPatch, where.first.c_str(), where.second.c_str(), entries.c_str());
            REX::INFO("[{}] {}: {}", where.first, where.second, n < 0 ? std::string("refused (NGVR.log says why)") : std::to_string(n) + " entries");
            if (n > 0) taken += n;
        }
        int values = 0;
        for (const auto& v : ngvr_weaponmods::kWeaponValues)
            if (ngvr->SetWeaponValue(kPatch, v.weapon, v.key, v.value)) ++values;
        REX::INFO("gave NGVR {} list entries and {} weapon values", taken, values);
    }
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* a_f4se)
{
    F4SE::Init(a_f4se, { .logName = "NGVR-WeaponMods" });
    REX::INFO("NGVR-WeaponMods {} loading", NGVR_VERSION_STRING);
    // NGVR's API is asked at PostLoad, every plugin loaded by then; NGVR reads what it was given at PostPostLoad.
    F4SE::GetMessagingInterface()->RegisterListener([](F4SE::MessagingInterface::Message* a_msg) {
        if (a_msg->type == F4SE::MessagingInterface::kPostLoad) Give();
    });
    return true;
}
