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
    // An ammo kind an ammo switcher offers for the gun in hand (AddAmmoSwitcher).
    struct NGVRAmmoOption
    {
        std::uint32_t ammo;        // the ammo's form id in the game now (the load order's): NGVR shows its name and how many you carry
        std::uint32_t key;         // the patch's own, handed back to its choose
        char          name[64];    // shown instead of the ammo's own name; empty, the ammo's
        std::uint8_t  current;     // 1: the gun's ammo now, drawn lit
        std::uint8_t  reserved[3];
    };
    // Up to a_max kinds for a_gun (the gun in hand's form id) into a_out; returns how many. 0 or less: this switcher doesn't switch
    // this gun, and the next one is asked.
    typedef int (*NGVRAmmoOptions_t)(void* a_user, std::uint32_t a_gun, NGVRAmmoOption* a_out, int a_max);
    // a_key's kind was chosen for a_gun: switch to it. A short line for the player, shown as the quick menu's other notes are and
    // logged, may go in a_said (a_saidSize bytes, empty as it comes).
    typedef void (*NGVRAmmoChoose_t)(void* a_user, std::uint32_t a_gun, std::uint32_t a_key, char* a_said, std::uint32_t a_saidSize);

    // An action for the gun stick menu (AddGunActions): with the gun drawn, hold the gun hand's grip, and push the stick up, right,
    // down or left for the action on that side.
    struct NGVRGunAction
    {
        char          label[48];   // shown on that side; empty, nothing there
        std::uint32_t key;         // the patch's own, handed back to its act
    };
    // a_gun's actions into a_out[0] to a_out[3], up, right, down and left, which come zeroed; returns false for none.
    typedef bool (*NGVRGunActions_t)(void* a_user, std::uint32_t a_gun, NGVRGunAction* a_out);
    // a_key's action was picked for a_gun: do it. A line for NGVR's log may go in a_said (a_saidSize bytes).
    typedef void (*NGVRGunAct_t)(void* a_user, std::uint32_t a_gun, std::uint32_t a_key, char* a_said, std::uint32_t a_saidSize);

    struct NGVRApi
    {
        std::uint32_t version;       // the API version of the NGVR that made it, NGVR_API_VERSION or later
        std::uint32_t size;          // sizeof(NGVRApi) as that NGVR has it
        const char*   ngvrVersion;   // NGVR's own version, "0.1.0"

        // Adds entries to one of NGVR.ini's lists of guns, as that setting's comment describes them, comma-separated: [Reload]
        // sBreechWeapons, sHammerWeapons, sThumbStillWeapons, sSingleWeapons, sBoltFedWeapons, sCellWeapons, sCovers, sWellMouths, sCapacities,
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

        // ---- Added in version 1 on 30 November 2026: check NGVR_API_HAS(api, AddAmmoSwitcher) before calling these. ----
        // NGVR asks the options and actions callbacks on the game's main thread, and calls choose and act from F4SE's task queue
        // (AddTask), as NGVR's own inventory changes are made; its tasks ran on another thread than the main one in NGVR's logs. The calls after them are for those
        // two: from the callbacks, or a task of the patch's own. A patch's data shared between them is its own to guard.

        // An ammo switcher for the quick menu's Ammo section: asked for the gun in hand's kinds as the section opens, and told the one
        // chosen. A patch's switcher is tried before those [Quick] sAmmoSwitchers names, unless that names the patch, which puts it
        // there; one per patch, a later call replacing it. Returns false for null callbacks or a patch the player turned off.
        bool (*AddAmmoSwitcher)(const char* a_patch, NGVRAmmoOptions_t a_options, NGVRAmmoChoose_t a_choose, void* a_user);

        // Actions for the gun stick menu ([GunPalette] bStickMenu): asked for the gun in hand's as it's drawn, and now and then while
        // it is, and told the one picked. Each side shows the first source's action there, NGVR's own (its laser and torch switch, up)
        // first, then the patches' in the order they came. Down is left empty for the hammer's thumb ([Reload] bHammerFlick): an action
        // there shows, but a push down cocks the hammer instead on a gun with one to thumb. The menu takes the grip only for a gun
        // that has actions, and not while that grip's hold is the game's grenade throw ([GunPalette] bStickMenuLeavesThrow; on NGVR's
        // default INI the grip's Melee is kept from the game with a gun out, [Melee] bGunGripBash=0, so there's no throw to leave it
        // to). One per patch, a later call replacing it. Returns false for null callbacks or a patch the player turned off.
        bool (*AddGunActions)(const char* a_patch, NGVRGunActions_t a_actions, NGVRGunAct_t a_act, void* a_user);

        // The gun in the player's hand: its form id, or 0 with none drawn.
        std::uint32_t (*GunInHand)();
        // The ammo the gun in hand fires now, as its mods make it: a form id, or 0.
        std::uint32_t (*GunAmmoInHand)();
        // Whether the gun in hand has a_keyword, as its instance has its keywords (its mods' with its own); a_keyword may be a form
        // list of keywords, any of which will do. 1 or 0, or -1 with no gun drawn or a_keyword no keyword or list.
        int (*GunHasKeyword)(std::uint32_t a_keyword);
        // The mods on the equipped copy of the gun in hand: up to a_max form ids into a_out. Returns how many there are, or -1 with
        // no gun drawn.
        int (*GunModsInHand)(std::uint32_t* a_out, int a_max);
        // Attaches the weapon mod a_mod (a form id), or takes it off with a_attach 0, on the equipped copy of the gun in hand however
        // many copies are carried, and equips that copy again as the game does after its own attach, so its ammo, magazine and scope
        // follow. A mod on the same attach point is replaced. Returns 1 done, 0 not (with a_said, a_saidSize bytes, saying why).
        int (*ChangeGunMod)(std::uint32_t a_mod, int a_attach, char* a_said, std::uint32_t a_saidSize);

        // ---- Added in version 1 on 30 November 2026, evening: check NGVR_API_HAS(api, QueueGunMod) before calling these. ----
        // As ChangeGunMod, but made as the gun in hand's load allows, so the rounds in it fire as the kind they are ([Reload]
        // bQueuedModsWait): on a magazine gun once its magazine's out of it and in neither hand (stowed or dropped), so the next
        // magazine drawn is of the new kind; on a gun loaded a round at a time (a gate, a breech, a crank) once it's empty; on a gun the
        // game reloads itself, or with NGVR's hand reload or that setting off, at once. The gun keeps its load through the change's
        // re-equip: a magazine gun stays with its magazine out and its round chambered if it had one (a gun holds one kind, so that
        // round is the new kind then, the old one back in the inventory). One change waits per kind of gun, a later call replacing it;
        // a_mod 0 takes it back. Returns 2 made now, 1 queued or taken back (a_said, a_saidSize bytes, says when it'll be made), 0 not.
        int (*QueueGunMod)(std::uint32_t a_mod, int a_attach, char* a_said, std::uint32_t a_saidSize);
        // The mod queued for the gun in hand (QueueGunMod) and not yet made: its form id, or 0.
        std::uint32_t (*QueuedGunMod)();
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
