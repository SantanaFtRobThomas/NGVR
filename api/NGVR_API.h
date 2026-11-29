#pragma once
// NGVR_API.h - NGVR's interface for other F4SE plugins: a weapon mod's compatibility patch tells NGVR how its guns work in VR (how a
// revolver opens, where a scope's eyepiece is, that a magazine with no P-Mag node is still a magazine), with the same words NGVR.ini
// and NGVR-Weapons.ini use, and the player's own files always win over it. Copy this file into your plugin as it is; it needs only
// Windows.h. patches/WeaponMods in NGVR's repository is a whole patch that uses it.
//
//     // in your F4SE listener, on kPostLoad (NGVR.dll is loaded by then) or later:
//     if (const NGVRApi* ngvr = NGVR_GetApi()) {
//         ngvr->AddToList("MyPatch", "Reload", "sBreechWeapons", "mymod.esp|000f99:y:100,mymod.esp|000fa0:x:55");
//         ngvr->SetWeaponValue("MyPatch", "mymod.esp|000f99", "sBreech", "opener WeaponMagazine|turn 0 1 0 100|shift 0 0 0|load Round:0");
//     }
//
// Every entry names a form as plugin|id: the plugin's file name and the form's id within it in hex, without the load order's index
// (an ESL's id is its own three digits): "weaponsmith extended 2.esp|09109a". Case doesn't matter. A plugin that isn't loaded just
// never matches, so a patch can give everything it knows without checking what's installed.
//
// What a patch gives is used from then on; NGVR reads its settings again after every plugin's kPostLoad, and at once for a call after
// that. The player can turn patches off in NGVR.ini: [Patches] bEnabled=0 for all, sIgnore=MyPatch for one; the calls then answer -1
// and false. NGVR.log says what each patch gave.
//
// This is version 1. A later NGVR only adds members at the end of NGVRApi, so a patch built against this header keeps working; check
// a member is there with NGVR_API_HAS(api, member) before calling one this header doesn't have.
#include <Windows.h>
#include <cstddef>
#include <cstdint>

#define NGVR_API_VERSION 1u

extern "C" {
    struct NGVRApi
    {
        std::uint32_t version;       // the API version of the NGVR that made it, NGVR_API_VERSION or later
        std::uint32_t size;          // sizeof(NGVRApi) as that NGVR has it
        const char*   ngvrVersion;   // NGVR's own version, "0.1.0"

        // Adds entries to one of NGVR.ini's lists of guns, as that setting's comment describes them, comma-separated: [Reload]
        // sBreechWeapons, sHammerWeapons, sSingleWeapons, sBoltFedWeapons, sCellWeapons, sCovers, sWellMouths, sCapacities,
        // sMagazineWays, sMagazineWithoutPlug, sGateNearGun, sGateShifts, sNearEnoughWeapons, sCrankWeapons, sAmmoModelWeapons,
        // sGameCountWeapons, sGraphEvents, sNoExtraRoundAmmo; [Scope] sEyepieces; [Hands] sTwoHandGrips; [Melee] sStabWeapons;
        // [Game] sWeaponKeywords; and, from 29 November 2026 (935cc17), [Quick] sAmmoItems (the aid items that switch the gun's ammo on the
        // quick menu's Ammo section, as Loads of Ammo's do) and [GunPalette] sButtons (Label=plugin|id or Label=plugin|id@plugin|id,
        // these entries separated by ';': an aid item poked on the palette by the gun, shown while the gun has the keyword or one of the
        // form list's). Where NGVR.ini (or NGVR's default) has an entry for the same gun, the patch's is left out, so the player's
        // counts; in sWeaponKeywords, for the same gun and keyword; in sButtons, for the same item. sWeaponKeywords is applied once, as
        // the game's data is ready, so give it at kPostLoad. Returns how many entries it took (one not in its list's form is left out
        // and logged), or -1 for a setting that isn't one of these lists (sAmmoItems and sButtons, on an NGVR older than they are) or a
        // patch the player turned off.
        int (*AddToList)(const char* a_patch, const char* a_section, const char* a_key, const char* a_entries);

        // A weapon's setting in NGVR-Weapons.ini's form: sGrip, sBreech, sSwungHold, sThrowHold, sThrowFingers, sThrowThumb, and
        // sMagazine and sRound with magpose's others of theirs (sMagazineRight, sMagazineFingers, sRoundFingersRight..., each with a
        // ".plugin|id" magazine mod after it or not). Used where the player's file has none for that weapon and key, and never written
        // into it: the player's adjust mode saves over it. An sBreech gives way to the gun's [Reload] sBreechWeapons entry. A later call
        // from the same patch replaces its value. Returns false for a key that isn't one of these, a weapon that isn't plugin|id, or a
        // patch the player turned off.
        bool (*SetWeaponValue)(const char* a_patch, const char* a_weapon, const char* a_key, const char* a_value);

        // Whether the player's own value of one of the lists above (NGVR.ini's, or NGVR's default where the file has none; no patch's
        // entries) has an entry for a_weapon, plugin|id: so a patch can follow the player's choice for a gun of the game's that its
        // mod's are like, as NGVR-WeaponMods gives the LAER's cell only where the Laser Gun's is in sCellWeapons. The answer is the
        // settings as read when it's asked: a later change in the menu isn't followed till the game starts again. Returns 1 or 0, or
        // -1 for a setting that isn't one of the lists, a weapon that isn't plugin|id, or settings not read yet. Added in version 1;
        // check NGVR_API_HAS(api, PlayerListHas) before calling it.
        int (*PlayerListHas)(const char* a_section, const char* a_key, const char* a_weapon);
    };

    // NGVR.dll's one export. Returns null when a_version is newer than this NGVR's.
    typedef const NGVRApi* (*NGVRAPI_GetApi_t)(std::uint32_t a_version);
}

#define NGVR_API_HAS(api, member) ((api)->size >= offsetof(NGVRApi, member) + sizeof(((NGVRApi*)nullptr)->member))

// NGVR's interface, or null without NGVR (not installed, or not loaded yet: call it at kPostLoad or later).
inline const NGVRApi* NGVR_GetApi()
{
    const HMODULE ngvr = GetModuleHandleW(L"NGVR.dll");
    if (!ngvr) return nullptr;
    const auto get = reinterpret_cast<NGVRAPI_GetApi_t>(reinterpret_cast<void*>(GetProcAddress(ngvr, "NGVRAPI_GetApi")));
    return get ? get(NGVR_API_VERSION) : nullptr;
}
