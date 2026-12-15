# Comments from src/HeldPoseLogic.h

Every comment taken out of `src/HeldPoseLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "SideLogic.h"`:

HeldPoseLogic.h - magpose's holds for a held magazine or round (tools/magpose/README.md, "The keys, for NGVR"): a right hand's own hold,
the fingers' curls, and a magazine mod's own set. Pure, tested in HeldPoseTests.cpp.

**Line 15**, before `struct HeldPose`:

One hand's hold and its fingers. The hold is a Grip in that hand's controller's axes. The fingers are 15 curls, thumb to little
finger, each finger's joints base to tip ({L,R}Arm_Finger{1-5}{1-3}): 0 is HandPoseData.h's open hand, 1 its fist, as PoseFingers turns them.

**Line 25**, before `struct HoldSet`:

A set: [0] the left hand (sMagazine, sMagazineFingers), [1] the right (sMagazineRight, sMagazineFingersRight). The same for a round.

**Line 32**, before `struct WeaponHolds`:

What a weapon's section holds beyond sMagazine and sRound, which LoadGrips reads itself: the gun's right holds and fingers, and each
magazine mod's four keys, by the mod's plugin|id in lower case.

**Line 40**, before `inline bool FingersFromText(std::string_view a_text, std::array<float, 15>& a_out)`:

15 numbers, comma-separated, each held to 0 to 1. False unless there are exactly 15.

**Line 61**, before `inline bool SplitKeptLine(std::string_view a_line, std::string& a_key, std::string& a_value)`:

A kept line's key in lower case and its value, the comment left out, as config::Values reads a line.

**Line 72**, before `inline WeaponHolds HoldsFromLines(const std::vector<std::string>& a_lines)`:

The holds in a weapon section's kept lines (KeptGripFileLines). A key that doesn't read is left out, so its fallback stands.

**Line 79**, before `const auto dot = key.find('.');`:

The name before any '.', and the mod after it: "smagazinefingersright.fallout4.esm|18896f".

**Line 98**, before `for (auto it = out.magazineByMod.begin(); it != out.magazineByMod.end();) it = it->second.Any() ? std::next(it) : out.magazineByMod.erase(it);`:

A mod with nothing that read isn't a set: the gun's keys stand for it.

**Line 103**, before `inline const HoldSet& MagazineSetFor(const WeaponHolds& a_holds, const std::vector<std::string>& a_fittedMods, std::string& a_modOut)`:

The magazine set in use: the first of a_fittedMods (the equipped gun's mods, plugin|id) that has a set of its own, else the gun's.
a_modOut gets that mod, or nothing for the gun's.

**Line 116**, before `enum class HoldFrom { kNone, kLeft, kLeftMirrored, kRight };`:

Where a hand's hold comes from: the right hand's own, as it is, or else the left's mirrored (SideLogic.h).

**Line 131**, before `inline void PutShownHold(HoldSet& a_set, int a_side, const Grip& a_grip)`:

HoldFor backwards, for the adjust mode: a_grip, in a_side's axes, put where that hand's hold comes from. The right hand's own when it
has one; else the left's, mirrored back for the right hand, as a hold saved left-handed has always been.

**Line 140**, before `inline const Grip& StoredHold(const HoldSet& a_set, int a_side)`:

The grip the adjust mode's sticks change for a_side's hold, as it's kept: the right hand's own when it has one, else the left's, whichever
hand holds. The sticks turn and move it in its own axes, so left-handed with no right hold they act mirrored, as the gun's grip does.

**Line 153**, before `inline std::string ShownHoldKey(const HoldSet& a_set, int a_side, bool a_round, std::string_view a_mod)`:

The key PutShownHold's or SetStoredHold's change is saved to: "sMagazine" or "sRound", "Right" when it went to the right hand's own, then ".<mod>".

**Line 162**, before `inline const std::array<float, 15>* FingersFor(const HoldSet& a_set, int a_side)`:

A hand's finger curls while it holds: its own, else the left's as they are (curls don't mirror), else none.

**Line 170**, before `inline float JointCurl(const std::array<float, 15>& a_fingers, int a_finger, int a_joint) { return a_fingers[a_finger * 3 + a_joint]; }`:

A joint's curl in magpose's 15: a_finger thumb (0) to little finger (4), a_joint base (0) to tip (2).

**Line 173**, before `inline std::string FingersKey(const HoldSet& a_set, int a_side, bool a_round, std::string_view a_mod)`:

The key FingersFor's curls came from: "sMagazineFingers" or "sRoundFingers", "Right" when they're the right hand's own, then ".<mod>".

**Line 182**, before `inline std::map<std::string, HoldSet> ObjectHoldsFromText(std::string_view a_text, std::map<std::string, std::string>& a_names)`:

[Grab] bSavedHolds: a thing picked up has a hold of its own, made by the adjust mode and kept in NGVR-Holds.ini, one section per
base form (plugin|id, WeaponKey's form): sHold the left hand's, sHoldRight the right's, Grips in that hand's controller's axes as a
magazine's are, for the body's origin; sName what it's called. The right hand without its own takes the left's mirrored (HoldFor).
ROCK's saved grab offsets (GPL-3.0-only) are the idea; none of its code.

**Line 220**, before `inline bool SetKeptLine(std::vector<std::string>& a_lines, std::string_view a_key, const std::string& a_value, bool a_append)`:

a_key's line in a section's kept lines set to a_value, its key spelled as it was. With a_append, a line is added when there's none.
False when there was none and nothing was added.
