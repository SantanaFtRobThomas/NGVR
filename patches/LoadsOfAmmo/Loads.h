#pragma once
// Loads.h - what NGVR-LoadsOfAmmo.dll knows of Loads of Ammo (Loads.esm): form ids of its records and NGVR's own labels and setting
// names, nothing of the mod itself. The ids are the forms' ids within Loads.esm, read from the plugin and used in the flat game on
// 29 and 30 November 2026 (batches 1796 to 1817 in NGVR's HANDOFF).
#include <array>
#include <cstdint>

namespace ngvr_loads
{
    inline constexpr const char* kPlugin = "Loads.esm";

    // The ammo it switches a gun between. Three form lists in step, an entry each: the ammo (a0aLOADS_FLST_Lookup_Equip_Ammo), the
    // weapon mod that loads it (..._OMOD; a0aLOADS_OMOD_Default for a calibre's own ammo), and the keyword that mod gives (..._Keyword).
    inline constexpr std::uint32_t kAmmoList = 0x821, kModList = 0x822, kKeywordList = 0x823;
    // The calibres, three lists in step: each one's form list of the ammo keywords above (a0aLOADS_FLST_Lookup_Calibre_Lists), its
    // own ammo (..._Calibre_Ammo), and the keyword a converted receiver gives a gun of that calibre (..._Calibre_Keyword).
    inline constexpr std::uint32_t kCalibreLists = 0x83B, kCalibreAmmo = 0x83C, kCalibreKeywords = 0x861;
    // The attach point the ammo mods go on (a0aLOADS_KYWD_Slot_Load): a gun without it, on its form or a mod on it, isn't switched.
    inline constexpr std::uint32_t kAmmoSlot = 0x800;
    // a0aLOADS_OMOD_Default: on the ammo slot, the gun's own ammo again.
    inline constexpr std::uint32_t kDefaultMod = 0x824;

    // The zoom steps, 2x, 4x, 6x and 10x: the scope's kinds (a0aLOADS_FLST_Scope_Lookup_KYWD: recon, night vision, normal) and each
    // kind's form list of four zoom mods (..._Lookup_LIST), the keywords for the most a scope zooms (a0aLOADS_FLST_Scope_KYWD), and
    // those the zoom mods give for the step now (..._Scope_Current_KYWD).
    inline constexpr std::uint32_t kScopeKinds = 0xB58, kScopeKindMods = 0xB57, kScopeMost = 0xB2B, kScopeNow = 0xB3F;
    inline constexpr std::array<const char*, 4> kZoom{ "2x", "4x", "6x", "10x" };

    // [Reload] sNoExtraRoundAmmo: Loads' kinds of the game's energy ammo, each given only where the player's own list has the game's
    // ammo it's a kind of (NGVR's default lists them all: no extra round in an energy weapon's chamber). Matched by editor id, as
    // Loads names them: AmmoFusionCell_*, AmmoPlasmaCartridge_*, Ammo2mmEC_*, AmmoAlienBlaster_*, AmmoGammaCell_*, AmmoFusionCore_*.
    struct Kind
    {
        const char* ammo;   // Loads' kind, plugin|id
        const char* like;   // the game's ammo it's a kind of, plugin|id
        const char* name;   // for the log
    };
    inline constexpr const char* kFusionCell = "fallout4.esm|0c1897";
    inline constexpr const char* kPlasmaCartridge = "fallout4.esm|01dbb7";
    inline constexpr const char* k2mmEC = "fallout4.esm|18abdf";
    inline constexpr const char* kAlienBlasterRound = "fallout4.esm|1025aa";
    inline constexpr const char* kGammaRound = "fallout4.esm|0df279";
    inline constexpr const char* kFusionCore = "fallout4.esm|075fe4";
    inline constexpr std::array<Kind, 20> kNoExtraRound{ {
        { "loads.esm|0008a2", kFusionCell, "Fusion High Voltage Cell" },
        { "loads.esm|0008a3", kFusionCell, "Fusion Breeder Cell" },
        { "loads.esm|0008b0", kFusionCell, "Fusion Superconductive Cell" },
        { "loads.esm|0008b7", kFusionCell, "Fusion Low Interference Cell" },
        { "loads.esm|0008fb", kPlasmaCartridge, "Plasma Cartridge, Heavy Ion" },
        { "loads.esm|0008fc", kPlasmaCartridge, "Plasma Cartridge, Light Ion" },
        { "loads.esm|0008fd", kPlasmaCartridge, "Plasma Cartridge, Radioactive" },
        { "loads.esm|0008fe", kPlasmaCartridge, "Plasma Cartridge (AmmoPlasmaCartridge_AP)" },
        { "loads.esm|000960", k2mmEC, "2mm Electromagnetic Cartridge, Charged" },
        { "loads.esm|000961", k2mmEC, "2mm Electromagnetic Cartridge, Light" },
        { "loads.esm|000962", k2mmEC, "Electromagnetic Capacitor Shock" },
        { "loads.esm|000a1f", k2mmEC, "2mm Electromagnetic Cartridge, Heavy" },
        { "loads.esm|000a3c", kAlienBlasterRound, "Alien Blaster Round (AmmoAlienBlaster_A)" },
        { "loads.esm|000a3d", kAlienBlasterRound, "Alien Blaster Round (AmmoAlienBlaster_B)" },
        { "loads.esm|000a3e", kAlienBlasterRound, "Alien Blaster Round (AmmoAlienBlaster_C)" },
        { "loads.esm|0008dc", kGammaRound, "Beta Round" },
        { "loads.esm|0008dd", kGammaRound, "Alpha Round" },
        { "loads.esm|000a3f", kFusionCore, "Fusion Core (AmmoFusionCore_A)" },
        { "loads.esm|000a40", kFusionCore, "Fusion Core (AmmoFusionCore_B)" },
        { "loads.esm|000a41", kFusionCore, "Fusion Core (AmmoFusionCore_C)" },
    } };
}
