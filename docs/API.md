# NGVR's API for compatibility patches

Other F4SE plugins can tell NGVR how a mod's guns work in VR. A weapon mod's patch uses the same words as NGVR.ini and
NGVR-Weapons.ini. The player's own files always win over a patch.

- Header: `api/NGVR_API.h`. Copy it into your plugin as it is. It needs only `Windows.h`.
- Export: `NGVRAPI_GetApi(version)` in NGVR.dll. The header's `NGVR_GetApi()` finds it.
- Example patch: `patches/WeaponMods` (NGVR-WeaponMods.dll), for Weaponsmith Extended 2 and the mods installed beside it.

## When to call

Call it at F4SE's `kPostLoad` message. Every plugin is loaded by then. NGVR reads what it was given at `kPostPostLoad`. A later
call works too: NGVR reads its settings again at once, from memory, keeping any menu change not yet saved.

## What a patch can give

| Call | What it does | The player's files |
|---|---|---|
| `AddToList(patch, section, key, entries)` | Adds comma-separated entries to one of NGVR.ini's lists of guns. | Where NGVR.ini (or the default) has an entry for the same gun, the patch's is left out. Most list readers take a gun's first entry, `sCovers` and the per-gun numbers its last; leaving it out makes the player's win under both. |
| `SetWeaponValue(patch, weapon, key, value)` | A weapon's value in NGVR-Weapons.ini's form. | Used only where that file has no such key for the weapon. Never written into it; the player's adjust mode saves over it. A patch's sBreech gives way to the gun's [Reload] sBreechWeapons entry. |
| `PlayerListHas(section, key, weapon)` | Whether the player's own list (NGVR.ini's, or the default; no patch's entries) has an entry for a gun: 1, 0, or -1. | Lets a patch follow the player's choice for a game gun its mod's guns are like. Answered as the settings are when asked; a later menu change isn't followed till the game starts again. Check `NGVR_API_HAS(api, PlayerListHas)` first. |
| `AddAmmoSwitcher(patch, options, choose, user)` | The quick menu's Ammo section for the gun in hand: `options` fills the kinds it offers (`NGVRAmmoOption`: the ammo's form id, the patch's key, a name or none, whether it's loaded now) and `choose` is told the one picked, with room for a line the player sees. | Tried before the switchers [Quick] sAmmoSwitchers names, unless it names the patch. NGVR counts what's carried and, with [Quick] bAmmoNoneCarried=0, leaves out kinds the player has none of. |
| `AddGunActions(patch, actions, act, user)` | The gun stick menu ([GunPalette] bStickMenu): `actions` fills up to four (up, right, down, left; a label and the patch's key) for the gun in hand, and `act` does the one picked. | Each side is the first source's that has one there: NGVR's own laser switch first, then the patches in the order they came. |
| `GunInHand()`, `GunAmmoInHand()`, `GunHasKeyword(keyword)`, `GunModsInHand(out, max)` | The gun drawn: its form id, the ammo it fires as its mods make it, whether its instance has a keyword (or one of a form list's), and the mods on its equipped copy. | |
| `ChangeGunMod(mod, attach, said, size)` | Attaches a weapon mod to (or takes it off) the equipped copy of the gun in hand, however many copies are carried, and equips that copy again as the game's own attach does. | |

The last seven were added to version 1 on 30 November 2026 (23fe3f5): check `NGVR_API_HAS(api, AddAmmoSwitcher)` first. NGVR asks
the options and actions on the game's main thread and calls choose and act from F4SE's task queue, which ran on another thread in
NGVR's logs; the gun calls are for those two. Data a patch shares between them is its own to guard.

The lists a patch may add to (`src/ApiLogic.h` kListKeys):

- [Reload] sMagazineWithoutPlug, sBreechWeapons, sHammerWeapons, sThumbStillWeapons, sSingleWeapons, sBoltFedWeapons, sCellWeapons, sCovers, sWellMouths,
  sCapacities, sMagazineWays, sGateNearGun, sGateShifts, sNearEnoughWeapons, sCrankWeapons, sAmmoModelWeapons, sGameCountWeapons,
  sGraphEvents, sNoExtraRoundAmmo
- [Scope] sEyepieces
- [Hands] sTwoHandGrips
- [Melee] sStabWeapons
- [Game] sWeaponKeywords: an entry is per gun and keyword, so a patch's `gun+keyword` is left out only where the player has an
  entry for that gun and that keyword. NGVR applies this list once, as the game's data is ready: give it at kPostLoad, not later.
- [Quick] sAmmoItems (from 935cc17, 29 November 2026): aid items, `plugin|id`, that switch the gun's ammo from the quick menu's Ammo section
  when used, as Loads of Ammo's do. The player's entry for the same item wins.
- [GunPalette] sButtons (from 935cc17, 29 November 2026): `Label=plugin|id` or `Label=plugin|id@plugin|id`, these entries separated by `;`
  in the call as in the INI: an aid item poked on the palette beside the drawn gun, shown while the gun has the keyword, or one of
  the form list's keywords, after `@`. The player's button for the same item wins.

An NGVR from before 935cc17 answers -1 for the last two. `patches/WeaponMods` gives the gun lists. `patches/LoadsOfAmmo` gave
the last two until 90c858f (30 November 2026); it now gives an ammo switcher and stick menu actions, with none of Loads' items.

[Reload] sGunSounds isn't one: its entries are split by `|`, which `plugin|id` holds too.

The weapon keys a patch may give: sGrip, sBreech, sSwungHold, sThrowHold, sThrowFingers, sThrowThumb, and sMagazine and sRound with
magpose's others of theirs (sMagazineRight, sMagazineFingers, sRoundFingersRight, each with a `.plugin|id` magazine mod after it or
not).

## Naming a gun

Every entry starts with the form as `plugin|id`: the plugin's file name, `|`, the form's id within it in hex, without the load
order's index. An ESL's id is its own three digits: `ccbgsfo4046-tescan.esl|000f99`. Case, leading zeros and `0x` don't matter. A
plugin that isn't loaded never matches, so a patch can give everything it knows without checking what's installed.

## What the player controls

- `[Patches] bEnabled=0`: nothing any patch gives is used.
- `[Patches] sIgnore=Name,Other`: those patches' entries and values aren't used. A gun a patch only lists (sSingleWeapons) can't be
  taken off its list from NGVR.ini; sIgnore is the way.
- NGVR.log says what each patch gave (`api: patch`). A patch's own log says what it asked for.

## Versions

This is version 1. A later NGVR only adds members at the end of `NGVRApi`, so a patch built against an older header keeps working.
Check a member is there with `NGVR_API_HAS(api, member)` before calling one your header doesn't have. `NGVR_GetApi` returns null
from an NGVR older than the version asked for.
