# Comments from tests/HolstersTests.cpp

Every comment taken out of `tests/HolstersTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "HolstersLogic.h"`:

HolstersTests.cpp - [Holsters]: slots parsed from the INI, the holster-or-draw table, the hand in a slot with its margin, the slot's
centre on the body's facing, the button named, and whose a press is.

**Line 21**, after `s = ParseSlot(" chest,-10,+12,-5, 9.5 ", 12);`: the bone's name in any case, a sign, a radius

**Line 24**, after `CHECK(s && !s->on);`: empty: off

**Line 25**, after `CHECK(!ParseSlot("Knee, 0, 0, 0", 12));`: no such bone

**Line 26**, after `CHECK(!ParseSlot("Chest, 0, 0", 12));`: too few

**Line 28**, after `CHECK(!ParseSlot("Chest, 0, 0, 0, 5, 6, 7, 8, 9", 12));`: too many

**Line 49**, after `CHECK(!Inside(12.5f, 12, false, 3));`: not in yet

**Line 50**, after `CHECK(Inside(14.5f, 12, true, 3));`: in, and stays in up to the margin

**Line 82**, before `const ngvr::math::Vec3 eyes{ 0, 0, 160 };`:

the estimate without the body: the thighs at the same height, either side of the pelvis, under and behind the eyes

**Line 99**, after `Own(o, true, true);`: pressed: ours to its let-go

**Line 113**, before `void ClearOfTheThrow()`:

The default slots' centres and their front, sides, top and bottom stay out of [Throw]'s place over the shoulder. Where a slot
would reach into it, a slot that acts is the holsters', Throw.cpp.

**Line 124**, after `const auto c = Centre(BoneFromHead(s->bone, eyes, 160, f), f, *s, 1.0f);`: a unit a centimetre here

**Line 125**, before `for (int i = 0; i < 6; ++i) {`:

the slot's sphere, sampled: none of it behind the back

**Line 137**, after `{`: the defaults parse, with their own radii

**Line 140**, before `const auto in = [](const Slot& a_s, float a_r, float a_f, float a_u) {`:

the user's hand resting in front, seated, on 2026-11-21 (right -20 to 10, forward 5 to 35, up -37 from the eyes) is in neither;
a hand let down beside the body is in the side slot

**Line 150**, after `{`: sLayout=Two's slots: from the eyes, mirrored for a left gun hand.

**Line 162**, after `{`: From the eyes: with the head level, the offsets from the eyes; looking down, the slot stays nearer where it was than the eyes'

**Line 163**, before `const Facing f = FacingOf(0.0f);   // forward +y`:

own offsets would leave it.

**Line 164**, after `const Facing f = FacingOf(0.0f);`: forward +y

**Line 170**, before `const float c = std::cos(60.0f * 3.14159265f / 180.0f), sn = std::sin(60.0f * 3.14159265f / 180.0f);`:

the head pitched 60 degrees down about a neck 8 behind the eyes: the eyes go forward and down, the slot stays put

**Line 177**, before `CHECK(DecideSide(true, false) == Act::Holster);`:

The side slot: the game's own holstering of what's equipped.

**Line 181**, before `CHECK(DecideChest(true, true, true, false) == Act::Holster);`:

The chest: a pistol in, anything drawn with pistols only off, a full one drawn with nothing drawn.

**Line 190**, before `void Zoned()`:

bZones: the user's play test of 2026-11-22. The hand's places at the grip presses the old rings refused (12:28:14 to 12:28:24, the
side) and in front of the chest (12:28:05 to 12:28:09), from the eyes along the body's facing, all fall in their zones.

**Line 198**, before `CHECK(ZoneAt(18, 24, -22, z, -1, 3) == -1);`:

Held out to aim (the harness's hand, 18 right 24 ahead 22 below, was in the side's zone before fZoneFrontCm): in neither.

**Line 204**, after `CHECK(ZoneAt(20, 14, 2, z, -1, 3) == -1);`: raised above the eyes' line less 10: neither

**Line 205**, after `CHECK(ZoneAt(0, -20, -30, z, -1, 3) == -1);`: behind the chest

**Line 206**, after `CHECK(ZoneAt(-40, 10, -30, z, -1, 3) == -1);`: far across

**Line 207**, after `CHECK(ZoneAt(0, 10, -70, z, -1, 3) == -1);`: under the chest

**Line 216**, before `CHECK(Near(DownDegrees(-1), 90, 0.01f) && Near(DownDegrees(0), 0, 0.01f) && Near(DownDegrees(0.5f), -30, 0.01f));`:

the barrel's angle below level

**Line 218**, after `CHECK(PointsDown(DownDegrees(-0.6f), 30, false, 5));`: 37 degrees down

**Line 219**, after `CHECK(!PointsDown(DownDegrees(-0.45f), 30, false, 5));`: 27

**Line 224**, before `void ClearOfTheUsersGrips()`:

[Throw]'s place over the shoulder and sLayout=Two's zones (their defaults). The side zone has no limit behind, so its top reaches
into the throw's place: there [Throw] bBeforeHolsters gives the grip to the throw while one is equipped (Holsters.cpp). Every
grip that holstered or drew in the user's logs to 2026-11-24 (the wrist from the game's eyes, as [Holsters] measures it; the
controller [Throw] measures is lower with the gun pointing down) is outside the throw's place, the three behind the hip among them.
