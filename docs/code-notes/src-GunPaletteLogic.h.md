# Comments from src/GunPaletteLogic.h

Every comment taken out of `src/GunPaletteLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "QuickLogic.h"`:

GunPaletteLogic.h - [GunPalette]'s pure logic: its buttons as sButtons names them, and its mount on either hand. No game types;
tests/GunPaletteTests.cpp.

**Line 14**, before `struct Button`:

A button: its label, the aid item it uses, and what the drawn gun must have for it to show: a keyword, or a form list of keywords.

**Line 32**, before `inline bool OneKey(std::string_view a_s, quick::FormKey& a_key)`:

One plugin|id, alone; false if it isn't one.

**Line 44**, before `inline std::vector<Button> ButtonsOf(std::string_view a_list, std::vector<std::string>* a_bad = nullptr)`:

sButtons: entries separated by ';', each "Label=plugin|id" or "Label=plugin|id@plugin|id" (the item, then what the gun needs), at
most kMostButtons. An entry that doesn't parse, or one past the last, is left out and named in a_bad.

**Line 70**, before `struct MountValues { float x = 0, y = 0, z = 0, pitch = 0, yaw = 0, roll = 0; };`:

[GunPalette] sMount is given for a gun in the right hand: on the left hand, mirrored (x, yaw and roll), as HandHud mirrors its pieces.
In the order the INI has it: x, y, z, pitch, yaw, roll.

**Line 80**, before `struct StickPick`:

[GunPalette] bStickMenu: a push of the stick to a side, once, as the gun stick menu takes it. 0 up, 1 right, 2 down, 3 left, the
longer axis winning, as the stick goes past a_threshold; -1 otherwise. It must be back under half of a_threshold first: as the
menu opens (a stick pushed as the grip was held, to turn, picks nothing) and between pushes, as Input.cpp's flicks are.

**Line 85**, after `bool centred = false;`: been near the middle since the menu opened or the last push

**Line 86**, after `bool pushed = false;`: past a_threshold now

**Line 102**, before `inline int StickLean(float a_x, float a_y, float a_threshold)`:

The side the stick leans to now, for the menu to light it: as StepStickPick's sides, past half of a_threshold; -1 nearer the middle.

**Line 110**, before `inline char LowerAscii(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }`:

---- [GunPalette] bLaserSwitch: a laser sight's or a torch's on and off, as weapon mods on one attach point ----
Mods name them so: Weaponsmith Extended 2's Elysium "[Laser Sight] OFF" and "ON", MK18's "[Rail Left] Laser Sight: OFF", "ON",
"ON - Dot" and "ON - Beam", Wana's SA58 "[Laser Sight] - Off", "- Right" and "- Top", and "[Laser Colour] - Off" and its colours;
Weaponsmith Extended 2's torches "Flashlight (Off)" and "Flashlight (On)", "Flashlight Off" and "Flashlight On".

**Line 129**, before `inline bool IsLaserName(std::string_view a_name) { return FindNoCase(a_name, "laser") != std::string_view::npos; }`:

A laser's mod: "laser" in its name.

**Line 131**, before `inline bool IsTorchName(std::string_view a_name)`:

A torch's: "flashlight", "flash light", "torch", or "tactical light" in its name ("Flash Hider" isn't one).

**Line 138**, before `inline bool IsColourName(std::string_view a_name) { return FindNoCase(a_name, "colour") != std::string_view::npos || FindNoCase(a_name, "color") != st`:

A laser's colour: "colour" or "color" in its name (Wana's SA58: "[Laser Colour] - Green"). It colours the laser another mod puts on
the gun, and is no laser by itself.

**Line 141**, before `inline bool IsSwitchName(std::string_view a_name) { return IsLaserName(a_name) || IsTorchName(a_name); }`:

What the stick menu's up switches: a laser's or a torch's.

**Line 143**, before `inline bool IsBeamNode(std::string_view a_name, std::string_view a_list)`:

[GunPalette] sLaserBeamNodes: a node of a laser attachment's beam or dot, by any of a_list's names (',' between, spaces around
each ignored) in its name, any letter case; one written "=Name" is the whole name, or the name before a ':' (WE2's P99 lasers
have a "Beam" and a "Beam:0", which a part of a name would find in far more than lasers).

**Line 162**, after `for (std::size_t i = 0; !part.empty() && i + part.size() <= a_name.size(); ++i) {`: FindNoCase wants a lower-case a_what

**Line 170**, before `inline bool IsOffName(std::string_view a_name)`:

The off one: "off" as a word in its name.

**Line 182**, before `inline std::uint32_t LaserSwitchTo(const LaserMod& a_now, const std::vector<LaserMod>& a_choices, std::uint32_t a_remembered = 0)`:

The mod to switch a_now to on its attach point, from a_choices there (laser mods; a_now among them or not): off to on, on to off.
To on, a_remembered (the on one it last had) if it's there, else the on one whose name starts most like a_now's, the shortest of
those ("ON" before "ON - Dot"); to off, the off one whose name starts most like a_now's. 0: no such one, so it doesn't switch.

**Line 198**, after `if (c.id == a_now.id || IsOffName(c.name) == toOn) continue;`: to on, an on one; to off, an off one
