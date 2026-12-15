# Comments from src/GunLaser.cpp

Every comment taken out of `src/GunLaser.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 36**, before `std::map<const RE::BGSKeyword*, std::vector<LaserMod>> g_byPoint;`:

Every weapon mod with "laser" or a torch's word in its name (IsSwitchName), by its attach point; only the points with an off
one and an on one are switches. Read once, the first time it's asked.

**Line 40**, before `std::map<std::pair<std::uint32_t, const RE::BGSKeyword*>, std::uint32_t> g_wasOn;`:

The on mod each gun's slot had when it was switched off, to go back to: (gun form, attach point) to mod.

**Line 43**, before `std::mutex            g_ownMutex;`:

[GunPalette] bLaserSwitchSight: the kinds of gun (plugin|id) NGVR's own sight is off for, kept in NGVR-LaserOff.txt, a line each.

**Line 96**, before `std::mutex g_readMutex;`:

Asked from the game's main thread (the actions) and F4SE's task threads (the act): the first read is behind a lock, and
g_byPoint isn't changed after it.

**Line 128**, before `struct Slot`:

The gun in hand's laser slots: each mod on it that's one of a switch's, with its point.

**Line 146**, before `const auto colour = [](const Slot& a_slot) { return IsColourName(a_slot.now.name); };`:

A laser's colour with no laser on the gun to colour is no laser: Wana's Operator with its 6x Telescopic Scope has its
"[Laser Colour] - Green" and no "[Laser Sight]", and NGVR's beam was hidden for it as if the gun had one of its own (the
user's weapon test of 8 December: "the laser (NGVR's laser) doesn't show"; ops2).

**Line 162**, before `std::atomic<std::uint32_t> g_modLaserGun{ 0 };`:

[GunPalette] bModLaserHidesOwn: the gun in hand has a laser of its own that bLaserSwitch switches, so NGVR's beam isn't drawn on
it (the user's play test of 30 November, 6: on the Elysium they couldn't tell NGVR's beam from the gun's). Set by the actions
as they're asked (the game's thread, every 0.2 s with the gun drawn), read by OwnSightOn (the hands' thread).

**Line 166**, before `std::atomic<std::uint32_t> g_beamGun{ 0 };`:

[GunPalette] sLaserBeamNodes: the gun in hand whose model has a laser's beam or dot nodes, set by Beams (the hands' thread), read
by the actions and the act (the game's).

**Line 169**, before `std::atomic<std::uint32_t> g_switchGun{ 0 };`:

The gun in hand when it has a laser with an off mod (bLaserSwitch's own way): its beam nodes, if its model names any, are the
on mod's, and switching the mod is the switch, so they're left alone. Set by the actions.

**Line 180**, before `bool Actions(std::uint32_t a_gun, gunpalette::GunActions& a_out)`:

Up, as the user asked (their play test of 30 November, new issue: "only up/left/right ... up turn laser/torch on/off"): down is
the hammer's thumb ([Reload] bHammerFlick).

**Line 185**, before `const bool switchLaser = std::ranges::any_of(slots, [](const Slot& s) { return !IsTorchSlot(s); });`:

A laser attachment with no off mod: its beam and dot nodes (sLaserBeamNodes), kept per kind of gun as NGVR's own beam is.

**Line 191**, after `static std::uint32_t s_said = 0;`: the gun this was last said for

**Line 203**, after `const bool laser = own || modLaser;`: beams among modLaser

**Line 210**, before `std::string Act(std::uint32_t a_gun, std::uint32_t a_key)`:

Every slot to off, or every one back on: Wana's SA58 has the sight's place and its colour, each with an off; a gun with a laser
and a torch both. And NGVR's own, unless the gun's own laser hides it (bModLaserHidesOwn).

**Line 244**, before `const auto& s = GetSettings();`:

With the stick menu, its laser switch or that switch's sight off, or its grip left to the game's grenade throw
(bStickMenuLeavesThrow), there's no way to turn a gun's beam back on: none is kept off then.

**Line 247**, before `const std::uint32_t hidden = g_modLaserGun.load();`:

bModLaserHidesOwn: the gun's own laser, not NGVR's beam.

**Line 268**, before `void WalkBeams(RE::NiAVObject* a_object, std::string_view a_list, bool a_off, int a_depth, int& a_found, std::vector<RE::NiPointer<RE::NiAVObject>>& a`:

The beam nodes under a_object: each named by sLaserBeamNodes counted, and culled or shown as a_off says. Only those this
culled are shown again (a_ours), so one the game or the model hides stays hidden.

**Line 288**, before `std::vector<RE::NiPointer<RE::NiAVObject>> g_alongBoards;   // the gun in hand's, as last walked (the hands' thread)`:

[GunPalette] bModLaserAlongGun: a billboard named by sLaserBeamNodes under a_object, which the game would turn to face the eye
(modes 0 to 5, 0x1416dbc80), set to mode 6, past the game's switch: its world turn is then its parent's times its own, the
gun's line. The beams seen (the Elysium's 'LaserSightBeam', WE2's P99 'Beam') are mode 1 over a tube 0.07 units across, the
same from any side, so nothing need turn it to the eye. The game's UpdateWorldData for a billboard (0x1416dbae0) moves it and
leaves its turn, which only a cull sets, so the turn the game gave it held
while the gun moves: Beams sets it from the parent each frame. Collects them (g_alongBoards) and counts those set.

**Line 294**, after `std::vector<RE::NiPointer<RE::NiAVObject>> g_alongBoards;`: the gun in hand's, as last walked (the hands' thread)

**Line 317**, before `if (s.gunPaletteModLaserAlongGun && a_weapon && a_gun && !s.gunPaletteBeamNodes.empty()) {`:

bModLaserAlongGun: walked twice a second and as the gun changes (a mod attached builds the model again, its beam turned to the
eye); turned each frame.

**Line 331**, before `for (auto& b : g_alongBoards) {`:

The billboard's world turn from its parent's and its own, and what's under it moved with it. Mode 6 alone left the beam
pointing at the view's middle as before (lzve, batch-1885); with this it runs along the barrel (lzvc against lzvd,
batch-1884, the beam drawn 30 times as thick to be seen).

**Line 345**, after `static std::vector<RE::NiPointer<RE::NiAVObject>> s_ours;`: the nodes culled here, to show again

**Line 362**, before `if (a_gun != s_gun || g_ownSerial.load() != s_serial) {`:

Off as the stick menu left it for this kind of gun, unless its grip's left to the game's grenade throw (no way back on then).

**Line 371**, before `const auto now = std::chrono::steady_clock::now();`:

Looked over every frame while the gun has beam nodes and its laser is off (a model built again, a mod attached, comes with them
drawn), else twice a second.
