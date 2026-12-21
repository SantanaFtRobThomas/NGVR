#pragma once
// Guns.h - what NGVR-WeaponMods gives NGVR (main.cpp): entries for NGVR.ini's lists of guns and values in NGVR-Weapons.ini's form, each
// gun as plugin|id (the plugin's file name, the form's id within it). Measured in the game on 2026-11-29: the sweep of the 140 guns
// of the weapon mods (wsw0-5: the nodes NGVR's reload finds on each, and whether it reloads it by hand) and the reload runs after it.
#include <array>

namespace ngvr_weaponmods
{
    struct ListEntry
    {
        const char* section;
        const char* key;
        const char* entry;
        const char* name;   // the gun's name in the game, for the reader
    };
    struct WeaponValue
    {
        const char* weapon;
        const char* key;
        const char* value;
        const char* name;
    };

    // [Reload] sMagazineWithoutPlug: a box magazine under WeaponMagazine, a bolt, and no P-Mag node; each reloads by its animations'
    // magazine (the Anims keyword in the comment), so NGVR leaves it to the game's reload without this. Each was ejected and a fresh
    // magazine taken from the shoulder (batch-1700 wnp0-2), its magazine 11.7 to 28.1 units across. Not here, though the same at a
    // glance: the Glock 20, FN Five-seveN, WWII Colt 1911, Nambu Type 14, M1014, Mauser 98 and Necromonger, whose WeaponMagazine is
    // empty or a round (0 to 2.3 units; the Glock's magazine is part of its receiver's mesh, wnt0's tree): the hand took a round.
    inline constexpr ListEntry kListEntries[] = {
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|087d1b", "M2216" },   // AnimsSubmachineGun
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|087e09", "MK14 EBR" },   // AnimsSubmachineGun
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|08aae5", "PTRS-41" },   // AnimsCombatRifle
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|08aae6", "Simonov Anti-Tank" },   // AnimsCombatRifle
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|08aae8", "QBU-76-20 Black Shark" },   // AnimsCombatRifle
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|08aae9", "Mk.76 mod.0" },   // AnimsCombatRifle
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|08aaec", "Mk.76 mod.1" },   // AnimsCombatRifle
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|08aaed", "Ol' Painless" },   // AnimsCombatRifle
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|09109d", "Atom's Glory" },   // AnimsAssaultCarbine
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|09109f", "Makeshift Gauss Rifle" },   // AnimsAssaultCarbine
        { "Reload", "sMagazineWithoutPlug", "weaponsmith extended 2.esp|0910a0", "Survivalist's Rifle" },   // AnimsAssaultCarbine
        { "Reload", "sMagazineWithoutPlug", "combinedarmsnv.esp|000fbf", "Steyr AUG" },   // AnimsAUGForegrip
        { "Reload", "sMagazineWithoutPlug", "combinedarmsnv.esp|00185c", "Steyr AUG - A3 Para Preset" },   // AnimsAUGForegrip
        { "Reload", "sMagazineWithoutPlug", "combinedarmsnv.esp|000f9c", "Desert Eagle" },   // AnimsDeagle
        // Combined Arms' own copies of those, each a record of its own: the one its leveled lists give NPCs, and the one its cheat chest
        // holds (batch-1742's second sweep, wsy0-1: the guns batch-1699 skipped by taking one per name).
        { "Reload", "sMagazineWithoutPlug", "combinedarmsnv.esp|01c619", "Steyr AUG (leveled list)" },
        { "Reload", "sMagazineWithoutPlug", "combinedarmsnv.esp|01c5ea", "Steyr AUG (cheat chest)" },
        { "Reload", "sMagazineWithoutPlug", "combinedarmsnv.esp|01c614", "Desert Eagle (leveled list)" },
        { "Reload", "sMagazineWithoutPlug", "combinedarmsnv.esp|01c5e5", "Desert Eagle (cheat chest)" },
        // [Reload] sPumpWeapons (bWorkPump): pump guns, a round at a time at WeaponExtra1 (the SPAS-12's feed, the China Lake's latch) and
        // the forend on WeaponBolt, which their own pump draws straight back after each shot, 5.87 units on the SPAS-12 and 6.68 on the
        // other two (batch-1777 pmp0, batch-1778 pmp3 and pmp4). The SPAS-12's four records: Combined Arms' own, its Vault 81 one, its
        // leveled lists' and its cheat chest's.
        { "Reload", "sPumpWeapons", "combinedarmsnv.esp|083528", "SPAS-12" },
        { "Reload", "sPumpWeapons", "combinedarmsnv.esp|01e4b0", "SPAS-12 (Vault 81)" },
        { "Reload", "sPumpWeapons", "combinedarmsnv.esp|01c618", "SPAS-12 (leveled list)" },
        { "Reload", "sPumpWeapons", "combinedarmsnv.esp|01c5e9", "SPAS-12 (cheat chest)" },
        { "Reload", "sPumpWeapons", "chinalakeandholorifle.esp|000f99", "China Lake" },
        { "Reload", "sPumpWeapons", "chinalakeandholorifle.esp|003d39", "Holorifle" },
        // [Reload] sBoltFedWeapons: WE2's Mauser 98 with no magazine is loaded a round at a time through its open bolt, as the Pipe
        // Bolt-Action is. Its receivers all have WeaponBolt, WeaponMagazine (the gate) and WeaponMagazineChild1 (the round); on no list
        // it was loaded all at once with its ammo's model (bHandReloadAll), which has no chamber, so the game's own fire animation worked
        // its bolt: "bolt works itsself" (the user's weapon test of 8 December, 15:41:47). With a clip it's a magazine gun, its bolt
        // worked by hand already.
        { "Reload", "sBoltFedWeapons", "weaponsmith extended 2.esp|08a712", "Mauser 98" },
        // [Scope] sEyepieces: two WE2 rail-mount scopes (the PTRS-41's and the Simonov Anti-Tank's) whose model carries the gun's backup
        // iron sights too, sight_B behind the scope and sight_F 55 units forward. The back of the model was the rear sight's, and its
        // ring (0.4 in radius, 2.6 under the tube) took the picture: "scope doesn't line up with scope image" (the user's weapon tests of
        // 29 November and 6 December, their F10 of 22:52 with the circle highlighted). The PK-AS's glass, Glass002:0, runs the tube's
        // length, too long for a lens shape; its back is the eyepiece. The Holo Sight names no glass: its window frame's back, round its
        // dot. Both on the P-Scope node, which sits at (0.10 4.00 4.10) on the Simonov (batch-2106 smk1, smh1). The Holo Sight's is a
        // window, 2.20 by 1.60, a little inside the opening (2.26 by 1.68 in smh1's left eye, from 19.3 units back): a round picture
        // left the window's sides unmagnified (the user, 7 December). Its middle 0.02 above the reticle: at the reticle's height and
        // 1.64 tall, the picture ran 1 to 2 pixels past the opening's bottom onto the frame (smh3, batch-2108), its top edge on the top.
        { "Scope", "sEyepieces", "weaponsmith extended 2.esp|08aaa3:0.00/-1.41/5.00/0.9", "PK-AS (for Rail Mount) (x4)" },
        { "Scope", "sEyepieces", "weaponsmith extended 2.esp|08aab4:0.00/3.48/4.90/1.10/0.80", "Holo Sight (for Rail Mount)" },
        // Combined Arms' LRTS Experimental Scope on the AS VAL: its mount and dust cover (mountreles_low) reach 0.14 units behind the
        // sight's eyecup and 4.7 under it, so the back of the scope's box took both, its middle 0.8 under the tube: "scope picture doesn't
        // line up" (the user's weapon test of 7 December, F10 22:55; kva1, the picture's middle 0.75 low and 0.14 left of the tube's ring
        // in the left eye). The sight's inner body (desert_tan_weapon_thermal_sight_001) is round about (0.20 8.31), its back 2.72 along;
        // P-Scope is at the gun's origin.
        { "Scope", "sEyepieces", "combinedarmsnv.esp|002976:0.20/2.72/8.31/1.2", "Scope - LRTS Experimental Scope [4x] (AS VAL)" },
        // WE2's M82a3 AMR has its scope in its receiver's own model (M82a2.nif, a 'WeaponBolt' shape on CombatShotgunReceiver), and its
        // three scope mods no model, so the game makes no P-Scope (m8t1) and NGVR found no scope: "no scope picture" (the user's weapon
        // test of 8 December, F10 15:31:37). With no scope node the eyepiece is on the gun's own node: the glass inside the tube has its
        // back at (0.40 1.50 8.39) there, 1.25 across its half.
        { "Scope", "sEyepieces", "weaponsmith extended 2.esp|087d99:0.40/1.50/8.39/1.2", "M82a3 AMR Long Scope" },
        { "Scope", "sEyepieces", "weaponsmith extended 2.esp|087d9a:0.40/1.50/8.39/1.2", "M82a3 AMR Long Night Vision Scope" },
        { "Scope", "sEyepieces", "weaponsmith extended 2.esp|087d9b:0.40/1.50/8.39/1.2", "M82a3 AMR Long Recon Scope" },
        // WE2's IF-88 Short Scope and Short Night Vision Scope (IF88Scope.nif) sit on a mount and rings, MachineGunScope:7, whose back
        // is 1.5 units behind the tube's and 6.3 under it: the back of the scope's box was the mount's, at (0.22 10.21 4.69) on the gun, and
        // no tube's ring was found there: "scope picture doesn't align with scope" (the user's weapon test of 10 December, 16:13:55). The
        // tube, MachineGunScope:6, ends behind in a ring round (0.09 4.02), its rim 1.39 out and an inner ring 1.1, at 1.03 along P-Scope.
        { "Scope", "sEyepieces", "weaponsmith extended 2.esp|088304:0.09/1.03/4.02/1.1", "IF-88 Short Scope" },
        { "Scope", "sEyepieces", "weaponsmith extended 2.esp|088305:0.09/1.03/4.02/1.1", "IF-88 Short Night Vision Scope" },
        // [Scope] sHideNodes: the MK14's EOTech XPS3 w/ Magnifier has its magnifier twice under 'Magnifier', 'deployed' behind the sight
        // and 'undeployed' folded to its right. The game draws the folded one, and of the other only its lens and the lens's reflection:
        // a dark disc over the back of the sight's window, "no sight, and the texture of black glass is not lined up" (the user's weapon
        // test of 8 December, F10 15:34:56; mky1). The flat game draws it the same (mkf1). With 'deployed' hidden the sight is the XPS3,
        // its own dot 41 units out, at 1.35x (no picture).
        { "Scope", "sHideNodes", "weaponsmith extended 2.esp|087e5a:deployed", "MK14 EOTech XPS3 w/ Magnifier" },
        // [Reload] sMagazineWays: the AS Vektor's magazines lean 18.5 degrees in WeaponMagazine's axes, their bottoms back, as its grip
        // does (the grip's front 20, the magazine's centre line 19.4 on the Standard Magazine, 17.5 to 19.3 on the others, from the meshes
        // in shots/work/magpose's cache), and the grip holds the whole magazine: up WeaponMagazine's -z it went "through the well wall"
        // (the user's weapon test of 7 December, 22:57).
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|08780f:0/-0.32/-0.95", "AS Vektor" },
        // The rest by the same measure, 8 December (the pass the user asked for: "ensure the mags slide along the well's axis"): each
        // gun's own model and its magazines in WeaponMagazine's axes; how deep the gun walls the magazine in (slices 0.5 units apart with
        // the gun's surface within 1.5 units of it on three or four sides); the centre line of each magazine over that depth; and how far
        // a slide up -z strays from it by the bottom of that depth. The AS Vektor's gives its way above to 0.005 (8.0 of its 10.6 units
        // walled in, 2.7 astray). Listed: straight magazines walled in over half their length and over 1.5 astray, each seen in a side
        // render (shots/work/magazine-ways-side-20261208.png). Left up -z: the AK and AS VAL magazines (walled in 1.5 to 5 units of 12
        // to 16; the user passed them), the BR55's (curved, passed), the Nail Gun's (1.3 astray, passed), the M1911A1, Glock P80 and PL-15
        // (1.0 to 1.4); the "PUNISHER" (its taped second magazine counted as gun), the Makarov (meshes round the slide) and the AUG A1
        // (curved, its top 5 to 7 degrees) by their renders; the P90 and Baseball Launcher aren't wells.
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|087dba:0/0.44/-0.90", "MAC-11" },   // 26.3 degrees, 9.5 of 16.7 walled in, 4.7 astray
        // The Mauser's Medium and Large Quick Eject magazines lean 23.0 and 24.7 in the housing before the trigger guard (9.0 walled in,
        // about 4 astray); its Standard magazine, inside the housing, measures 14.7 but is a short wide box.
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|08a804:0/0.405/-0.914", "Mauser" },
        // The PlasRail's battery lies along the top of the receiver, walled in below and in front: up -z it went into the well through the
        // middle of the gun and dropped out of it there (the user's weapon test of 8 December, 18:55: "cartridge drops from centre of gun,
        // can't reload"). Its reload animation, the Saw Blade Launcher's too, brings it in from the left and a little above: 9.85 units
        // out it's at (-9.27 1.46 3.00) from its seat (shots/work/magways/approach.py).
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|08a26d:-0.94/0.15/0.30", "PlasRail" },
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|08a26f:-0.94/0.15/0.30", "PlasRail (its second form)" },
        // Combined Arms' pistols: their magazines' centre lines over the grip's depth, the gun's presets and its leveled-list and cheat
        // copies alike. TT-33: 12.9 (9x19mm), 14.7 (7.62x25mm, 24), 18.3 (the 80); 9.0 walled in, 2.4 astray.
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|006c94:0/0.24/-0.97", "TT-33 Tokarev" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|01c5f0:0/0.24/-0.97", "TT-33 Tokarev (cheat chest)" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|01c61f:0/0.24/-0.97", "TT-33 Tokarev (leveled list)" },
        // M9A1: 12.0 to 13.6; 8.5 walled in, 1.9 astray.
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|00a94a:0/0.225/-0.974", "M9A1" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|01c5ec:0/0.225/-0.974", "M9A1 (cheat chest)" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|01c61b:0/0.225/-0.974", "M9A1 (leveled list)" },
        // M1911: 8.4 to 10.4; 9.5 walled in, 1.7 astray.
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|0477f0:0/0.17/-0.985", "M1911" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|01c5ef:0/0.17/-0.985", "M1911 (cheat chest)" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|01c61e:0/0.17/-0.985", "M1911 (leveled list)" },
        // The user's weapon test of 8 December: the FN P90's magazine "slides from the bottom, should come from the top". It lies along the
        // top of the receiver (shots/work/magways side.py), so it comes out up WeaponMagazine's z, which is the gun's.
        { "Reload", "sMagazineWays", "combinedarmsexpack.esp|001f8a:0/0/1", "FN P90" },
        { "Reload", "sMagazineWays", "combinedarmsexpack.esp|001f8b:0/0/1", "FN P90" },
        { "Reload", "sMagazineWays", "combinedarmsexpack.esp|007557:0/0/1", "FN P90" },
        // Combined Arms' M249: its box magazines and its Beta C drum go in at its left, their necks 36 degrees below level (the 30 and 60
        // round STANAG shapes' axes near the well, -0.81 0 -0.58 in WeaponMagazine's axes, which are the gun's); its belt boxes clip on
        // from below. By magazine mod, the mod's entry before the gun's: "should go in at 45 degrees, not straight from below" (the user's
        // weapon test of 8 December, 15:28:55, the drum).
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|01888e:-0.813/0/-0.582", "M249 Drum Magazine [100rnd]" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|018830:-0.813/0/-0.582", "M249 5.56x45mm Magazine [30rnd]" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|018832:-0.813/0/-0.582", "M249 5.56x45mm Magazine [60rnd]" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|01d574:-0.813/0/-0.582", "M249 5.56x45mm Magazine [200rnd]" },
        { "Reload", "sMagazineWays", "combinedarmsnv.esp|01f3f7:-0.813/0/-0.582", "M249 .300 Blackout Magazine [30rnd]" },
        // The same test: the Glock P80's magazine "doesn't load parallel to the well". Its two quick-eject magazines' top 11.5 units, the
        // part in the well, lean 6.4 and 6.9 degrees in WeaponMagazine's axes, their bottoms back (topway.py; the whole mesh 6.1), under
        // the 1.5 units off at their ends the pass of 7 December took as a lean: it went straight up the well's line. Their mean.
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|08a5a9:0/-0.115/-0.993", "Glock P80" },
        // The same test: the Avenger's magazine "slides in from the bottom but it should actually slide in from the back". It hangs under
        // the back of the receiver, open behind (avgrid.png); WeaponMagazine's axes are the gun's.
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|0903bb:0/-1/0", "Avenger" },
        // The weapon test of 10 December: the Avenger's three kin, "mag drops out from bottom but should slide in from back" (the
        // Vindicator, 11:49; the Shrike 11:52 and the Mk.22 11:53, "magazine from the bottom issue as before"), and the Personal's of
        // 8 December, 18:47 ("can't seat mag"). Each hangs its drum or box under the receiver with nothing behind it (the models with the
        // user's mods, gunpic renders vind, pers, shrk, mk22), and WeaponMagazine's axes are the gun's in all four (tre3-tre6).
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|0903bd:0/-1/0", "Vindicator" },
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|0903bc:0/-1/0", "Personal" },
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|0901e8:0/-1/0", "WH-Mk.19 Shrike" },
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|088407:0/-1/0", "WH-Mk.22" },
        // The same test, 11:51: the WH-77 LSW's straight magazine "loads in from the side, but have to place it under the gun for it [to]
        // take". MGMagStraight_1.nif, its Standard and Quick Eject magazines' model, sticks out level to the gun's left, 10.5 units from
        // x -3.0 to -13.5 (the lsw render); its well was taken to open downwards. By magazine mod: its drum and box magazines hang otherwise.
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|08834a:-1/0/0", "WH-77 LSW Standard Magazine" },
        { "Reload", "sMagazineWays", "weaponsmith extended 2.esp|08834b:-1/0/0", "WH-77 LSW Quick Eject Mag" },
        // The same test, 11:52 (F10 11:52:12): the Shrike "held in wrong place", the Mk.22 "same issues". Their node's origin, where the
        // gun hand holds, is under the back of the receiver with nothing there; each has a loop handle either side on top (bent tubes:
        // along the receiver, up a front post, back over the top). The user's answer: the gun hand on the right loop. Its front post's
        // middle, the upright stretch of the tube (loopview renders with the user's mods, shrk-loop and mk22-loop).
        { "Hands", "sGunHandPlaces", "weaponsmith extended 2.esp|0901e8:0.6 27.6 4.3", "WH-Mk.19 Shrike" },
        { "Hands", "sGunHandPlaces", "weaponsmith extended 2.esp|088407:1.2 27.6 2.2", "WH-Mk.22" },
        // [Scope] sEyepieces: Combined Arms' LRTS Experimental Scope on the G36 (its three forms share the mod) carries the carry handle's
        // rail (receiver_Sight meshes, 1.9 units behind the sight and 1 to 4 under it), so the back of the scope's box was the rail's
        // and the picture sat on the rear sight: "scope image does not line up with scope" (the user's weapon test of 8 December, F10
        // 12:34:30; sdz6). The sight is the AS VAL's (its inner body desert_tan_weapon_thermal_sight_001 the same size, its back 2.72
        // along), 0.12 right and 3.35 higher; P-Scope is at the gun's origin.
        { "Scope", "sEyepieces", "combinedarmsnv.esp|002a39:0.32/2.72/11.66/1.2", "Scope - LRTS Experimental Scope [4x] (G36)" },
        // [Reload] sNearEnoughWeapons: the Alien Assault Rifle's Nuka Cola Quantum Conversion is a bottle on the gun's left, 2.6 to 8.4 units
        // out from its node: held against the gun it was pushed 6.1 to 7.7 units off the well's line and taken once in 12 s, as the Heavy
        // Incinerator's tank was ("struggle to load this", the user's weapon test of 7 December, 22:58). Its other magazines seat the
        // same, near their place from any side.
        { "Reload", "sNearEnoughWeapons", "weaponsmith extended 2.esp|08a458", "Alien Assault Rifle" },
        // [Reload] sCovers: the LAER's cell cradle (WeaponMagazineChild2, its shapes Cradle:0 and CradleBrass:0) swings 90 degrees about its
        // own -y as its own reload opens it (LAERGripStraight\WPNReload.hkx, frames 15 to 103, after WeaponMagazine drops 3.4 units, which a
        // cover can't): "Works, but the chamber doesn't open on eject" (the user's weapon test of 7 December, 22:30; the LAER OK'd with it
        // on 8 December, 12:09). Every LAER's receiver mod (Standard, Tuned, Improved) is LAERreceiver_1.nif, so the other four have the
        // same cradle: the 29F2 Tempest's "well doesn't open when mag ejected" and the Institute one's "mag chamber doesn't open" (the
        // weapon test of 10 December, 16:05:47 and 16:16:23).
        { "Reload", "sCovers", "laer.esp|000f99:WeaponMagazineChild2:90:-y", "LAER" },
        { "Reload", "sCovers", "laer.esp|001f02:WeaponMagazineChild2:90:-y", "LAER (worn)" },
        { "Reload", "sCovers", "laer.esp|001f00:WeaponMagazineChild2:90:-y", "LAER (Institute unique)" },
        { "Reload", "sCovers", "laer.esp|001f01:WeaponMagazineChild2:90:-y", "LAER (Railroad unique)" },
        { "Reload", "sCovers", "laer.esp|0082e4:WeaponMagazineChild2:90:-y", "29F2 Tempest" },
        { "Reload", "sCovers", "laer.esp|00cf52:WeaponMagazineChild2:90:-y", "LAERiachi" },
        // [Reload] sCapacities: a revolver holds a round a chamber. WE2's rechambering mods scale a revolver's capacity (property 12,
        // times 1 + their number): the Colt Python's .38 Special 6 to 7 ("takes 7 when should take 6", the user's weapon test of 7 December,
        // 22:34 and 22:40), the .44's .45-70 6 to 4.8, the Pipe Revolver's .45-70, .444, .454 and .500 6 to 1.2. The model's cylinder
        // stays the same, and a load shows all its rounds. Each number is the rounds in the gun's load (the separate parts of its bullet
        // or case shapes, read from the meshes): six for the .44's family (Weapons\44\44.nif, DLC04's 44Western.nif, WE2's MM\44.nif)
        // and the Pipe Revolver's speedloader, the Colt Python's proyectiles and casings. Three, five and five by the data and the model
        // alike for the Rhino M1 (DOOM\Rhino), the M2019 PKD (DOOM\ThatGun); That Gun's model (skibs223Pistol) has five cases and the
        // Remington 1858's five bullets and cases where the data says six. The Colt 6520's cylinder has eight where the data says 12
        // (WeaponMagazineChild5, 4: eight bullets and eight cases). The Ranger Sequoia, which drew nothing in the game (wsw) until its
        // receiver went on (1210b-12), has the NCR .44's model: six.
        { "Reload", "sCapacities", "fallout4.esm|0ce97d:6", ".44 Pistol" },
        { "Reload", "sCapacities", "fallout4.esm|2492a8:6", ".44 Pistol (Kellogg's)" },
        { "Reload", "sCapacities", "fallout4.esm|14831b:6", "Pipe Revolver" },
        { "Reload", "sCapacities", "dlcnukaworld.esm|0415b3:6", "Western Revolver" },
        { "Reload", "sCapacities", "dlcnukaworld.esm|05221e:6", ".44 Pistol (the Disciples')" },
        { "Reload", "sCapacities", "weaponsmith extended 2.esp|087ffd:6", "Mysterious Magnum" },
        { "Reload", "sCapacities", "weaponsmith extended 2.esp|088059:3", "Rhino M1" },
        { "Reload", "sCapacities", "weaponsmith extended 2.esp|088116:5", "That Gun" },
        { "Reload", "sCapacities", "weaponsmith extended 2.esp|088454:5", "M2019 PKD Detective Special" },
        { "Reload", "sCapacities", "weaponsmith extended 2.esp|089d70:6", "Colt Python" },
        { "Reload", "sCapacities", "weaponsmith extended 2.esp|08ac53:5", "Remington 1858" },
        { "Reload", "sCapacities", "weaponsmith extended 2.esp|08b913:6", "Ranger Sequoia" },
        { "Reload", "sCapacities", "weaponsmith extended 2.esp|089dcd:8", "Colt 6520" },
        // its shot's animation takes the thumb to the hammer, which cocks itself (x19cr, x19cl; held x19c3, x19c4)
        { "Reload", "sThumbStillWeapons", "weaponsmith extended 2.esp|089dcd", "Colt 6520" },
    };

    // Entries given only where the player's own list has the game's gun these are like (NGVRApi::PlayerListHas), so the patch follows
    // the player's choice: NGVR's sCellWeapons is empty by default, the game's energy guns left to the game's reload, and these with
    // them. Each, with the player's sCellWeapons (the Laser Gun's in it), took its cell from the shoulder and seated it: the LAER (wcell2),
    // the LAERiachi, the Phase Pistol and the Assault Phaser (wcell3), the 29F2 Tempest (wtmp1). The three laer.esp guns' cell is the
    // shape FusionCell under WeaponMagazine; the two pistols' power pack the whole P-Mag under it (its Magazine:1 alone is a flat quad,
    // 0 units thick: wcell1).
    // WE2's Rockwell CZ53-V is the game's Minigun's model (Weapons\Minigun\Minigun.nif; its 20 nodes where the Minigun's are, wmg0), so
    // it follows the Minigun in each of its lists: its drum by hand with the way NGVR.ini gives the Minigun's (0.06 -0.86 0.51), seated
    // from behind 19.8 cm from its place as the Minigun's at 20.0 (wcz0), near enough from any side, and the rear grip for the off hand
    // at NGVR's numbers for the Minigun. WE2's Super Mutant Shishkebab is the game Shishkebab's model with two-handed animations: on
    // sStabWeapons a thrust stuck in the test cell's raider (wkb1). Of the mods' new weapons only these two and two dud grenades name a
    // game weapon's model (their records' MODL; most name a dummy receiver and take their model from a receiver mod).
    // Others are built on a game gun's nodes by their receiver: WE2's Atomic Annie on the Gamma Gun's (its WeaponMagazine's 66 nodes and
    // shapes where the Gamma Gun's are), the Kids Rocket Launcher and the Red Rocket Launcher on the Missile Launcher's, the Meloncider
    // on the Broadsider's (the same nodes; only where the round's shape sits under them differs), the L.A.E.P. on the Laser Gun's (its
    // cell straight under WeaponMagazine): wlt0 against wlg0. Each on its twin's entry took its round or cell from the shoulder to the
    // gate or the well and fired: Atomic Annie empty to 80 (:all) and 79 after the shot, the three launchers 1 then 0, the L.A.E.P.
    // seated 2.0 cm off with 30 (wtl0). The Bean Baller is on the Missile Launcher's nodes too, a four-tube MissileMag where the
    // Missile Launcher's rocket is, its round a baseball, 9 of them: on the Missile Launcher's entry a ball taken to the gate went in
    // 8.4 cm from it, count 1, and fired (wbb4); with :all the one load filled it to 9 (wbb5). One a load, as the Missile Launcher's
    // and the Broadsider's 5 are.
    // The six revolvers kWeaponValues opens use the .44's animations (Anims44), which thumb the hammer back after each shot as the .44's
    // do, and each has the .44's hammer node, WeaponExtra1 with a hammer under it (whm0): so they follow the .44 on sHammerWeapons. The
    // Colt Python on it: loaded by hand, a shot left the hammer down, the trigger then only clicked, the left grip took the hammer 1.2 cm
    // from it and cocked it, and it fired again, 6 to 5 (whm2).
    struct Following
    {
        ListEntry   entry;
        const char* likeSection;
        const char* likeKey;
        const char* like;       // the game's gun, plugin|id
        const char* likeName;
    };
    inline constexpr std::array<Following, 42> kFollowing{ {
        { { "Reload", "sCellWeapons", "laer.esp|000f99:FusionCell", "LAER" }, "Reload", "sCellWeapons", "fallout4.esm|09983b", "the Laser Gun" },
        { { "Reload", "sCellWeapons", "laer.esp|00cf52:FusionCell", "LAERiachi" }, "Reload", "sCellWeapons", "fallout4.esm|09983b", "the Laser Gun" },
        { { "Reload", "sCellWeapons", "laer.esp|001f00:FusionCell", "LAER (Institute unique)" }, "Reload", "sCellWeapons", "fallout4.esm|09983b", "the Laser Gun" },
        { { "Reload", "sCellWeapons", "laer.esp|001f01:FusionCell", "LAER (Railroad unique)" }, "Reload", "sCellWeapons", "fallout4.esm|09983b", "the Laser Gun" },
        { { "Reload", "sCellWeapons", "laer.esp|001f02:FusionCell", "LAER (worn)" }, "Reload", "sCellWeapons", "fallout4.esm|09983b", "the Laser Gun" },
        { { "Reload", "sCellWeapons", "laer.esp|0082e4:FusionCell", "29F2 Tempest" }, "Reload", "sCellWeapons", "fallout4.esm|09983b", "the Laser Gun" },
        // The phasers' Standard Power Pack (AssaultPhaser_Mag.nif) leans 17.4 degrees in its own axes, its bottom back: along its own -z it
        // slid in "through the well's walls" (the user's weapon test of 7 December, 22:30), 17.5 off the pack and 29 off the Phase Pistol's
        // grip (15). Its own line, from the mesh, is the way the pack seated fills.
        { { "Reload", "sCellWeapons", "weaponsmith extended 2.esp|090ce8:P-Mag:0/-0.30/-0.95", "Institute Phase Pistol" }, "Reload", "sCellWeapons", "fallout4.esm|09983b", "the Laser Gun" },
        { { "Reload", "sCellWeapons", "weaponsmith extended 2.esp|08acb3:P-Mag:0/-0.30/-0.95", "Assault Phaser" }, "Reload", "sCellWeapons", "fallout4.esm|09983b", "the Laser Gun" },
        { { "Reload", "sCellWeapons", "weaponsmith extended 2.esp|0909f0:Minigun_AmmoDrum:0.06 -0.86 0.51", "Rockwell CZ53-V" }, "Reload", "sCellWeapons", "fallout4.esm|01f669", "the Minigun" },
        { { "Reload", "sNearEnoughWeapons", "weaponsmith extended 2.esp|0909f0", "Rockwell CZ53-V" }, "Reload", "sNearEnoughWeapons", "fallout4.esm|01f669", "the Minigun" },
        { { "Hands", "sTwoHandGrips", "weaponsmith extended 2.esp|0909f0:-9.9 -6.0 6.5 -9.9 -1.0 5.0", "Rockwell CZ53-V" }, "Hands", "sTwoHandGrips", "fallout4.esm|01f669", "the Minigun" },
        // WE2's Gatling has its drum in its own model, a disc on the receiver's left (the shape LaserRifleMicrofusionCell:0 under
        // WeaponMagazine; its Drum Magazine mod has no model, so there's no P-Mag): with no list it loaded rounds near the gun and had
        // nothing to eject (the user's weapon test of 8 December: "can't eject the magazine"). Its drum by hand as the Minigun's, out to
        // the left, its own -x.
        { { "Reload", "sCellWeapons", "weaponsmith extended 2.esp|087ad6:LaserRifleMicrofusionCell:-x", "Gatling" }, "Reload", "sCellWeapons", "fallout4.esm|01f669", "the Minigun" },
        { { "Reload", "sNearEnoughWeapons", "weaponsmith extended 2.esp|087ad6", "Gatling" }, "Reload", "sNearEnoughWeapons", "fallout4.esm|01f669", "the Minigun" },
        // WE2's Avenger is a model of its own (skibsMiniguns\AvengerReciever.nif), with one rear handle, a rod on the gun's middle behind
        // the receiver, its top 26 degrees forward of upright: "same grip issue as other miniguns" (the same test). The rod's line from the mesh, not
        // from presses as the Minigun's was.
        { { "Hands", "sTwoHandGrips", "weaponsmith extended 2.esp|0903bb:-8.4 -5.5 5.7 -8.4 -2.7 11.5", "Avenger" }, "Hands", "sTwoHandGrips", "fallout4.esm|01f669", "the Minigun" },
        // The Vindicator ("same grab issue as other miniguns", the weapon test of 10 December, 11:49) and the Personal ("same grabbing
        // issue as miniguns", 8 December, 18:47) carry the Avenger's rear rod: the same 98 points above each receiver (rodfit), 0.8 units
        // higher on the Vindicator, 0.5 lower and 0.5 back on the Personal. The Avenger's line moved by as much.
        { { "Hands", "sTwoHandGrips", "weaponsmith extended 2.esp|0903bd:-8.5 -5.4 6.5 -8.5 -2.6 12.3", "Vindicator" }, "Hands", "sTwoHandGrips", "fallout4.esm|01f669", "the Minigun" },
        { { "Hands", "sTwoHandGrips", "weaponsmith extended 2.esp|0903bc:-8.5 -6.0 5.2 -8.5 -3.3 11.0", "Personal" }, "Hands", "sTwoHandGrips", "fallout4.esm|01f669", "the Minigun" },
        // the main hand's place, so left-handed the hands swap and the left takes the rear handle (bLeftHandedSwapsPlaces)
        { { "Hands", "sGunHandPlaces", "weaponsmith extended 2.esp|0909f0:0 0 0", "Rockwell CZ53-V" }, "Hands", "sGunHandPlaces", "fallout4.esm|01f669", "the Minigun" },
        { { "Hands", "sGunHandPlaces", "weaponsmith extended 2.esp|0903bb:0 0 0", "Avenger" }, "Hands", "sGunHandPlaces", "fallout4.esm|01f669", "the Minigun" },
        { { "Hands", "sGunHandPlaces", "weaponsmith extended 2.esp|0903bd:0 0 0", "Vindicator" }, "Hands", "sGunHandPlaces", "fallout4.esm|01f669", "the Minigun" },
        { { "Hands", "sGunHandPlaces", "weaponsmith extended 2.esp|0903bc:0 0 0", "Personal" }, "Hands", "sGunHandPlaces", "fallout4.esm|01f669", "the Minigun" },
        // The off hand on the left loop's front post, the right one's mirror across the receiver's middle (x -7.6 on the Shrike, -9.6 on the
        // Mk.22), along its upright stretch: the gun hand's on the right one (sGunHandPlaces above).
        { { "Hands", "sTwoHandGrips", "weaponsmith extended 2.esp|0901e8:-15.8 27.6 2.5 -15.8 27.6 6.3", "WH-Mk.19 Shrike" }, "Hands", "sTwoHandGrips", "fallout4.esm|01f669", "the Minigun" },
        { { "Hands", "sTwoHandGrips", "weaponsmith extended 2.esp|088407:-20.4 27.6 -0.8 -20.4 27.6 5.0", "WH-Mk.22" }, "Hands", "sTwoHandGrips", "fallout4.esm|01f669", "the Minigun" },
        { { "Melee", "sStabWeapons", "weaponsmith extended 2.esp|088ddf", "Super Mutant Shishkebab" }, "Melee", "sStabWeapons", "fallout4.esm|0fa2fb", "the Shishkebab" },
        { { "Reload", "sAmmoModelWeapons", "weaponsmith extended 2.esp|08b047:WeaponMagazineChild3:all", "Atomic Annie" }, "Reload", "sAmmoModelWeapons", "fallout4.esm|0ddb7c", "the Gamma Gun" },
        { { "Reload", "sAmmoModelWeapons", "weaponsmith extended 2.esp|087bd5:WeaponMagazineChild1", "Kids Rocket Launcher" }, "Reload", "sAmmoModelWeapons", "fallout4.esm|03f6f8", "the Missile Launcher" },
        // Its toy rocket's origin is at its base, 12 units below the middle the gate is at, and the held round is measured by its origin:
        // no try of the user's came within fGateCm of the gate (the play test of 3 December). The gate moved down onto the base.
        { { "Reload", "sGateShifts", "weaponsmith extended 2.esp|087bd5:0/0/-12", "Kids Rocket Launcher" }, "Reload", "sAmmoModelWeapons", "fallout4.esm|03f6f8", "the Missile Launcher" },
        // Even so two of three rockets went in after about 3 s of looking, held 15 to 22 cm from the gate meanwhile (the play test of
        // 5 December: "make the snap in area more forgiving").
        { { "Reload", "sGateCmWeapons", "weaponsmith extended 2.esp|087bd5:18", "Kids Rocket Launcher" }, "Reload", "sAmmoModelWeapons", "fallout4.esm|03f6f8", "the Missile Launcher" },
        { { "Reload", "sAmmoModelWeapons", "weaponsmith extended 2.esp|08a546:WeaponMagazineChild1", "Red Rocket Launcher" }, "Reload", "sAmmoModelWeapons", "fallout4.esm|03f6f8", "the Missile Launcher" },
        // Its rocket stands on its base, as the Kids Rocket Launcher's toy does: the gate is the loaded round's middle, 13 units over the
        // base the held round is measured by. None of the user's 22 tries came within their fGateCm (9.15) of the gate, the nearest 22 cm
        // (the weapon test of 8 December, 18:57: "can't reload"); the nearest to the base 18.4 cm. As the Kids Rocket Launcher: the gate
        // moved down onto the base, and 18 cm.
        { { "Reload", "sGateShifts", "weaponsmith extended 2.esp|08a546:0/0/-13", "Red Rocket Launcher" }, "Reload", "sAmmoModelWeapons", "fallout4.esm|03f6f8", "the Missile Launcher" },
        { { "Reload", "sGateCmWeapons", "weaponsmith extended 2.esp|08a546:18", "Red Rocket Launcher" }, "Reload", "sAmmoModelWeapons", "fallout4.esm|03f6f8", "the Missile Launcher" },
        { { "Reload", "sAmmoModelWeapons", "weaponsmith extended 2.esp|08804c:WeaponMagazineChild1", "Bean Baller" }, "Reload", "sAmmoModelWeapons", "fallout4.esm|03f6f8", "the Missile Launcher" },
        { { "Reload", "sAmmoModelWeapons", "weaponsmith extended 2.esp|08a53f:WeaponMagazineChild1", "Meloncider" }, "Reload", "sAmmoModelWeapons", "fallout4.esm|0fd11b", "the Broadsider" },
        { { "Reload", "sGateShifts", "weaponsmith extended 2.esp|08a53f:0/-12/9", "Meloncider" }, "Reload", "sGateShifts", "fallout4.esm|0fd11b", "the Broadsider" },
        { { "Reload", "sCellWeapons", "weaponsmith extended 2.esp|08abe9:LaserRifleMicrofusionCell:x", "L.A.E.P." }, "Reload", "sCellWeapons", "fallout4.esm|09983b", "the Laser Gun" },
        { { "Reload", "sHammerWeapons", "weaponsmith extended 2.esp|087ffd", "Mysterious Magnum" }, "Reload", "sHammerWeapons", "fallout4.esm|0ce97d", "the .44" },
        { { "Reload", "sHammerWeapons", "weaponsmith extended 2.esp|088059", "Rhino M1" }, "Reload", "sHammerWeapons", "fallout4.esm|0ce97d", "the .44" },
        { { "Reload", "sHammerWeapons", "weaponsmith extended 2.esp|088116", "That Gun" }, "Reload", "sHammerWeapons", "fallout4.esm|0ce97d", "the .44" },
        { { "Reload", "sHammerWeapons", "weaponsmith extended 2.esp|088454", "M2019 PKD Detective Special" }, "Reload", "sHammerWeapons", "fallout4.esm|0ce97d", "the .44" },
        { { "Reload", "sHammerWeapons", "weaponsmith extended 2.esp|089d70", "Colt Python" }, "Reload", "sHammerWeapons", "fallout4.esm|0ce97d", "the .44" },
        { { "Reload", "sHammerWeapons", "weaponsmith extended 2.esp|08ac53", "Remington 1858" }, "Reload", "sHammerWeapons", "fallout4.esm|0ce97d", "the .44" },
        // The Ranger Sequoia, drawn since its receiver went on (1210b-12), is the .44's too: Anims44, and on the NCR .44's model
        // (Weapons\NCR44\44.nif) WeaponExtra1 holds 44MagnumHammer:0. Its fire animation thumbed the hammer back: "the hammer works
        // itsself, add it to the ones that need the hammer flick" (the user's weapon test of 10 December, 16:03:19).
        { { "Reload", "sHammerWeapons", "weaponsmith extended 2.esp|08b913", "Ranger Sequoia" }, "Reload", "sHammerWeapons", "fallout4.esm|0ce97d", "the .44" },
        // WE2's XM73 Experimental Gauss Rifle has the Gauss Rifle's animations (AnimsGaussRifle) and its magazine on WeaponMagazine the
        // same way (GaussRifleMagSmall.nif, from 2.2 to 7.6 below the node), so as the Gauss Rifle's from above: from below it "slides
        // from the bottom through the gun body" (the user's weapon test of 10 December, 16:04:09). And as the Gauss Rifle's, no slide:
        // its WeaponBolt is the barrel shroud.
        { { "Reload", "sCellWeapons", "weaponsmith extended 2.esp|087b59:WeaponMagazine:z", "XM73 Experimental Gauss Rifle" }, "Reload", "sCellWeapons", "fallout4.esm|0d1eb0", "the Gauss Rifle" },
    } };

    // NGVR-Weapons.ini's sBreech: how each revolver opens, as [Reload] bLearnBreeches learned it from the game's own reload (batch-1700,
    // wrv0), so it opens by hand ([Reload] bBreeches) without that first reload. The player's own sBreech for the gun wins, and its
    // sBreechWeapons entry. WE2's Grenade Launcher and Pipe, single shots, learned a break action the same way (wlb0): WeaponMagazine turning
    // 55 degrees about its x, as the game's Double-Barrel Shotgun is on NGVR.ini's sBreechWeapons (x:55), the shell ShotgunShellL:1.
    inline constexpr std::array<WeaponValue, 11> kWeaponValues{ {
        { "weaponsmith extended 2.esp|087ffd", "sBreech", "opener WeaponMagazine|turn -0.001 1.000 -0.003 100.0|shift 0.00 0.00 -0.00|load 44MagnumBullets:0,44MagnumBulletCase:0,44MagnumMoonClip:0|ejector WeaponMagazineChild2|push -0.00 -1.41 -0.00", "Mysterious Magnum" },
        { "weaponsmith extended 2.esp|088059", "sBreech", "opener WeaponMagazine|turn -0.001 1.000 -0.003 100.0|shift 0.00 0.00 -0.00|load 44MagnumBullets:0,44MagnumBulletCase:0", "Rhino M1" },
        { "weaponsmith extended 2.esp|088116", "sBreech", "opener WeaponMagazine|turn -0.001 1.000 -0.003 100.0|shift 0.00 0.00 -0.00|load 44MagnumBulletCase:0,44MagnumMoonClip:0|ejector WeaponMagazineChild2|push -0.00 -1.40 -0.00", "That Gun" },
        { "weaponsmith extended 2.esp|088454", "sBreech", "opener WeaponMagazine|turn -0.001 1.000 -0.003 100.0|shift 0.00 0.00 -0.00|load 44MagnumBullets:0,44MagnumMoonClip:0|ejector WeaponMagazineChild2|push -0.00 -1.40 -0.00", "M2019 PKD Detective Special" },
        { "weaponsmith extended 2.esp|089d70", "sBreech", "opener WeaponMagazine|turn -0.001 1.000 -0.003 100.0|shift 0.00 0.00 -0.00|load proyectiles,casings,44MagnumMoonClip:0|ejector WeaponMagazineChild2|push -0.00 -1.41 -0.00", "Colt Python" },
        { "weaponsmith extended 2.esp|08ac53", "sBreech", "opener WeaponMagazine|turn -0.001 1.000 -0.003 100.0|shift 0.00 0.00 -0.00|load bullets,casing,44MagnumMoonClip:0", "Remington 1858" },
        // The Ranger Sequoia: the hammer cocked by hand is a breech gun's (bHammers), and its model, Weapons\NCR44\44.nif, has the
        // Mysterious Magnum's cylinder, load and ejector under the same names (44MagnumCylinder on WeaponMagazine, 44MagnumEjector on
        // WeaponMagazineChild2, the bullets, cases and moon clip on Child5, 4 and 3): its record, unlearned.
        { "weaponsmith extended 2.esp|08b913", "sBreech", "opener WeaponMagazine|turn -0.001 1.000 -0.003 100.0|shift 0.00 0.00 -0.00|load 44MagnumBullets:0,44MagnumBulletCase:0,44MagnumMoonClip:0|ejector WeaponMagazineChild2|push -0.00 -1.41 -0.00", "Ranger Sequoia" },
        { "weaponsmith extended 2.esp|08b334", "sBreech", "opener WeaponMagazine|turn 1.000 -0.000 -0.000 55.0|shift 0.00 0.00 -0.00|load ShotgunShellL:1", "Grenade Launcher" },
        { "weaponsmith extended 2.esp|088024", "sBreech", "opener WeaponMagazine|turn 1.000 -0.000 -0.000 55.0|shift 0.00 0.00 -0.00|load ShotgunShellL:1", "Pipe" },
        { "weaponsmith extended 2.esp|08b344", "sBreech", "opener WeaponMagazine|turn 1.000 -0.000 -0.000 55.0|shift 0.00 0.00 -0.00|load ShotgunShellL:1", "Grenade Launcher (legendary)" },
        // the colt 6520's cylinder and rounds share shape names, so its load is named by the nodes above them
        { "weaponsmith extended 2.esp|089dcd", "sBreech", "opener WeaponMagazine|turn -0.001 1.000 -0.003 100.0|shift 0.00 0.00 -0.00|load WeaponMagazineChild5,WeaponMagazineChild4,WeaponMagazineChild3|ejector WeaponMagazineChild2|push -0.00 -1.40 -0.00", "Colt 6520" },
    } };
}
