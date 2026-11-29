#pragma once
// Loads.h - what NGVR-LoadsOfAmmo.dll gives NGVR: form ids of Loads of Ammo's (Loads.esm) records and NGVR's own labels and setting
// names, nothing of the mod itself. The ids are the forms' ids within Loads.esm, read from the plugin and used in the flat game on
// 29 and 30 November 2026 (batches 1796 to 1807 in NGVR's HANDOFF).
#include <array>

namespace ngvr_loads
{
    // [GunPalette] sButtons: Loads' [Scope - Zoom In] (B42) and [Scope - Zoom Out] (B51), shown while the gun has one of the scope
    // keywords in its form list B2B (2x, 4x, 6x, 10x most), so only on a scope Loads can step.
    inline constexpr const char* kButtons = "Zoom in=loads.esm|000b42@loads.esm|000b2b;Zoom out=loads.esm|000b51@loads.esm|000b2b";

    // [Quick] sAmmoItems: the aid items the quick menu's Ammo section offers for the gun in hand, in this order: [Ammunition - Next
    // Type] (A5A), Previous (A60), Default (A61), Anti-Armour (A62), Anti-Personnel (A63), Long Ranged (A64), Short Ranged (A65) and
    // Superior (A66). Each one's script swaps the gun's ammo mod; NGVR only uses the item.
    inline constexpr const char* kAmmoItems =
        "loads.esm|000a5a,loads.esm|000a60,loads.esm|000a61,loads.esm|000a62,loads.esm|000a63,loads.esm|000a64,loads.esm|000a65,loads.esm|000a66";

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
