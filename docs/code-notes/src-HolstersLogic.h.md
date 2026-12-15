# Comments from src/HolstersLogic.h

Every comment taken out of `src/HolstersLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

HolstersLogic.h - [Holsters]: weapons put away on your body and drawn from it by hand. The design is VirtualHolsters' (CylonSurfer,
MIT, docs/UPSTREAM.tsv), no code of it: a slot is a sphere on a bone of the body; the gun hand in it and a press holsters the drawn
weapon into an empty slot, or draws the one a full slot holds when nothing's drawn. A drawn weapon at a full slot, or an empty hand at
an empty one, does nothing, and the press goes on to the game.

**Line 21**, before `inline constexpr int kBones = 6;`:

The bones a slot can hang on, as the body's skeleton names them.

**Line 36**, before `inline constexpr int kSlots = 5;`:

The slots, in the order their [Holsters] keys are read.

**Line 47**, after `bool  fromEyes = false;`: [Holsters] sLayout=Two: from the eyes (FromEyes), not a bone; bone is -1

**Line 67**, before `inline std::optional<Slot> ParseSlot(std::string_view a_text, float a_radius)`:

"Bone, right, forward, up[, radius[, pitch, yaw, roll]]": the bone's name, then centimetres along the body's facing, then the
sphere's radius (a_radius when left out or 0), then how the weapon shown there is turned, in degrees (HandLogic.h's
FromEulerDegrees, on the body's right, forward and up). Empty is a slot that's off. Anything else malformed is nullopt.

**Line 100**, before `inline std::optional<Slot> ParseEyesSlot(std::string_view a_text, float a_radius, bool a_mirror)`:

[Holsters] sLayout=Two's slots: "right, forward, up[, radius[, pitch, yaw, roll]]", centimetres from the eyes with the head level,
along the body's facing, then as ParseSlot. a_mirror (a left gun hand): right and the yaw and roll turns the other way.

**Line 119**, before `inline Act Decide(bool a_weaponDrawn, bool a_slotFull)`:

VirtualHolsters' table: a drawn weapon into an empty slot is holstered; with nothing drawn, a full slot's is drawn.

**Line 127**, before `inline Act DecideSide(bool a_drawn, bool a_sheathed)`:

[Holsters] sLayout=Two. The side slot is the equipped weapon's, by the game's own holstering: drawn, it's put away; put away, it's
drawn. Nothing equipped, or neither drawn nor put away (on its way), nothing.

**Line 135**, before `inline Act DecideChest(bool a_drawn, bool a_pistol, bool a_pistolsOnly, bool a_full)`:

The chest slot is VirtualHolsters' for a one-handed gun: a drawn pistol into it empty (a_pistolsOnly: anything else drawn does
nothing there); with nothing drawn, a full one's drawn.

**Line 143**, before `struct Zones`:

[Holsters] bZones (sLayout=Two): each slot a large zone the hand is in, not a sphere round a point; nothing else the gun hand's
grip does there, so it can be big (the user's play test of 2026-11-22, item 7). The hand's place is from the eyes along the body's
facing, in centimetres, right being the gun hand's side (a left gun hand's mirrored). The side's zone: sideFrom or more that way,
and top or lower. The chest's: short of sideFrom, no further than chestAcross the other way, from top down to chestBottom, and
chestBack or more ahead of the eyes.

**Line 159**, before `inline int ZoneAt(float a_right, float a_forward, float a_up, const Zones& a_z, int a_was, float a_margin)`:

Which zone the hand is in, 0 the side, 1 the chest, -1 neither: the one it was in (a_was) while it's within a_margin of it, so an
edge doesn't flicker, else the first it's in.

**Line 169**, before `inline float DownDegrees(float a_alongUp)`:

How far the barrel points below level, in degrees, from its world direction's up part (a unit vector's z).

**Line 175**, before `inline bool PointsDown(float a_downDegrees, float a_degrees, bool a_was, float a_margin)`:

Pointing down enough to holster: a_degrees below level or more, or a_margin less while it already was.

**Line 181**, before `inline bool Inside(float a_distanceCm, float a_radiusCm, bool a_wasInside, float a_marginCm)`:

In a slot from within its radius; out again only beyond the radius and a_margin, so a hand on the edge doesn't flicker.

**Line 188**, before `struct Facing`:

The body's facing: right, forward and up, unit vectors in the world (z up).

**Line 193**, before `inline Facing FacingOf(float a_heading)`:

From the game's heading (clockwise from north, +y).

**Line 198**, before `inline Facing FacingOf(const Vec3& a_forward, float a_fallback)`:

From a forward that may lean: flattened onto the ground. Straight up or down, the heading a_fallback.

**Line 206**, before `inline Vec3 Centre(const Vec3& a_bone, const Facing& a_f, const Slot& a_s, float a_unitsPerCm)`:

A slot's centre in the world: its bone's place, then its offset along the body's facing, a_unitsPerCm game units a centimetre.

**Line 216**, before `inline Vec3 FromEyes(const Vec3& a_eyes, const Vec3& a_look, const Facing& a_f, const Slot& a_s, float a_backCm, float a_unitsPerCm)`:

Where sLayout=Two's slots hang from: the neck, a_backCm behind the eyes along the way the head looks (a_look, a unit vector), so
looking down at a slot doesn't move it; a slot's offsets are from the eyes with the head level, a_backCm further forward.

**Line 226**, before `inline Vec3 BoneFromHead(int a_bone, const Vec3& a_eyes, float a_eyeHeight, const Facing& a_f)`:

Without the body shown, where its bones would be: from the eyes at a_eyes (world) a_eyeHeight units above the feet, along the
head's facing. A grown body's proportions (the eyes at 0.94 of the height); not measured on the game's skeleton.

**Line 230**, before `constexpr float kUp[kBones] = { 0.55f, 0.60f, 0.67f, 0.76f, 0.53f, 0.53f };`:

height above the feet and side, as shares of the eye height; behind the eyes by a share too (the head sits ahead of the hips)

**Line 240**, before `inline int SlotAt(const std::array<float, kSlots>& a_distanceCm, const std::array<Slot, kSlots>& a_slots, std::array<bool, kSlots>& a_inside, float a_`:

Which slot the hand is in: the nearest one it's inside, -1 if none. a_inside carries each slot's last answer for the margin.

**Line 251**, before `inline unsigned ButtonBit(std::string_view a_name)`:

[Holsters] sButton's name to the controller's button bit (Headset.h's kA, kB, kGrip, kTrigger); 0 if it's none of those.

**Line 268**, before `struct Owner`:

Whose the button is, as Throw's grips: a press is the holsters' from its start to its let-go if the hand was in a slot that acts
as it began (a_ready, last frame's answer, as the game's input is read before this runs); while it's up, the next press is claimed
ahead when the hand's at such a slot.
