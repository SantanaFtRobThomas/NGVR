# Comments from src/RecoilLogic.h

The comments taken out of `src/RecoilLogic.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 26**, before `struct Seen`:

What a gun's WeaponType keywords (Fallout4.esm's, by editor ID) say it is, as they're seen one at a time.

**Line 37**, before `else if (a_editorID == "WeaponTypeRifle" || a_editorID == "WeaponTypeAssaultRifle" || a_editorID == "WeaponTypeGaussRifle" || a_editorID == "WeaponTyp`:

A gun whose own record has no WeaponTypeRifle but is one: Fallout4.esm's assault rifle, Gauss rifle and pipe bolt-action.

**Line 41**, before `Family Of() const`:

The most particular wins: a combat shotgun is a rifle and a shotgun, a laser musket a rifle and a laser, a gatling laser
heavy and a laser. A laser's beam kicks least whatever carries it, so it comes first.

**Line 62**, before `inline float ScaleFor(const Profiles& a_p, Family a_family, bool a_twoHands, bool a_powerArmor)`:

The kick's scale for a shot: a laser's own, else power armour's, else the family's for the hold.
