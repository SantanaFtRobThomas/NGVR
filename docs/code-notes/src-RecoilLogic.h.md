# Comments from src/RecoilLogic.h

Every comment taken out of `src/RecoilLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

RecoilLogic.h - how hard the gun kicks in the hand for each kind of gun and hold ([Hands] bRecoilProfiles). ROCK's recoil profiles
(GPL-3.0-only) are the idea: a strength for each family of gun, held in one hand or two, with lasers and power armour apart. None of
its code, and its numbers scale FO4VR's own recoil, not NGVR's kick, so the strengths here are NGVR's: 1 is the kick as it was.
Pure, tested in RecoilTests.cpp.

**Line 26**, before `struct Seen`:

What a gun's WeaponType keywords (Fallout4.esm's, by editor ID) say it is, as they're seen one at a time.

**Line 37**, before `else if (a_editorID == "WeaponTypeRifle" || a_editorID == "WeaponTypeAssaultRifle" || a_editorID == "WeaponTypeGaussRifle" || a_editorID == "WeaponTyp`:

A gun whose own record has no WeaponTypeRifle but is one: Fallout4.esm's assault rifle, Gauss rifle and pipe bolt-action.

**Line 41**, before `Family Of() const`:

The most particular wins: a combat shotgun is a rifle and a shotgun, a laser musket a rifle and a laser, a gatling laser
heavy and a laser. A laser's beam kicks least whatever carries it, so it comes first.

**Line 62**, before `inline float ScaleFor(const Profiles& a_p, Family a_family, bool a_twoHands, bool a_powerArmor)`:

The kick's scale for a shot: a laser's own, else power armour's, else the family's for the hold.
