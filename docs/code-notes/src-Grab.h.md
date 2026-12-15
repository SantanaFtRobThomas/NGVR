# Comments from src/Grab.h

Every comment taken out of `src/Grab.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Grab.h - grip picks up a loose thing near the hand, and letting go throws it. See HANDOFF, "Grabbing".

**Line 16**, before `void Update();`:

Each frame, on the game's update thread, after the hands' bodies have moved.

**Line 19**, before `bool OwnsGrip(int a_side);`:

This hand's grip is taken: it holds something, or would pick it up. Any thread. The game doesn't get the press then.

**Line 22**, before `bool Marked(int a_side, math::Vec3& a_world);`:

Where the thing a press of this hand's grip would take is, in the game's world, in units: its centre of mass. Any thread. False for nothing, or with [Grab] bMarker off.

**Line 25**, before `float FingerHint(int a_side);`:

[Grab] bFingerHint: how far this hand's fingers curl before the grip, 0 open to 1 closed; 0 with nothing to hint at. Any thread.

**Line 28**, before `bool OwnsTrigger(int a_side);`:

[Grab] bTriggerEquips: this hand's trigger is taken, by a weapon or armour it holds, or by a press that just equipped one and is
still down. Any thread. The game doesn't get the trigger then.

**Line 32**, before `bool FingerBox(int a_side, hands::Xform& a_box, math::Vec3& a_min, math::Vec3& a_max);`:

[Grab] bFingersClose: the bounds of what this hand holds (a_min to a_max on a_box), in the hand's frame as hands::WorldHand has it, in
units, from the hold it's meant to be in. Any thread. False when it holds nothing, or with bFingersClose off.

**Line 36**, before `bool Holding(int a_side);`:

This hand holds something now. On the game's update thread.

**Line 38**, before `bool Dragging(int a_side);`:

This hand holds a part of a body ([Grab] bBodies, bKnockedDown, bStanding). On the game's update thread.

**Line 40**, before `bool HeldLine(int a_side, math::Vec3& a_from, math::Vec3& a_to, std::uint32_t& a_formId);`:

[Grab] bHeldHits: what this hand holds as a striking line in the game's world, in units, from its middle to its far side from the
palm, and its form id. On the game's update thread. False when it holds nothing, or is still pulling it in.

**Line 44**, before `bool BodyVelocity(RE::TESObjectREFR* a_ref, math::Vec3& a_out);`:

A reference's body in the player's physics world: its velocity, and setting it (woken), in units a second. On the game's update
thread. False if it has no body there ([Throw]: a grenade's flight is its body's, not its projectile's velocity).

**Line 48**, before `float WentThrough(const math::Vec3& a_at, const math::Vec3& a_nowAt, math::Vec3& a_point, math::Vec3& a_normal);`:

The fixed world between a_at, where a thrown thing's middle was last clear of it, and a_nowAt, where it is: how far through it is, in
units along the surface's normal, the place, and the unit normal, facing where it came from. 0 when its way is clear. On the game's
update thread.

**Line 52**, before `RE::NiPointer<RE::Actor> WhomItMet(RE::TESObjectREFR* a_thing, const math::Vec3& a_was, const math::Vec3& a_now, const math::Vec3& a_at,`:

Whom a thrown thing met since last frame, if anybody, by how its way changed, as [Grab] bThrownHurts finds them: from a_was to a_now
(units a second), its middle at a_at last frame and a_nowAt now. a_point is where on them (a_onWay: along its way; else it was off
its middle, and the point is their middle at its height). On the game's update thread.

**Line 57**, before `bool PlaceBody(RE::TESObjectREFR* a_ref, const hands::Xform& a_root, const math::Vec3& a_velocity, const math::Vec3& a_spin, std::uint32_t a_layer = 0`:

The same, with its model's root put at a_root (world, units) and a_spin (radians a second about the world's axes) as well;
a_layer over 0, its collision layer too (a COL_LAYER).

**Line 61**, before `int HoldingSide();`:

[Grab] bSavedHolds, for the adjust mode, on any thread. The hand that holds a thing now, the off hand first, or -1.

**Line 63**, before `bool BeginAdjust(int a_side, hands::Grip& a_grip, std::string& a_name);`:

Start adjusting that hand's thing's hold: the hold it has now, as a grip in that hand's controller's axes, and what it's called.
While adjusting, the hand keeps it with the grip let go. False if that hand holds nothing.

**Line 66**, after `void SetAdjust(const hands::Grip& a_grip);`: the hold it's shown in

**Line 67**, after `bool AdjustStillHeld();`: the thing being adjusted is still in the hand

**Line 68**, after `std::string SaveAdjust();`: kept for its base form, written to NGVR-Holds.ini, and the adjusting ends; the key

**Line 69**, after `void CancelAdjust();`: back as it was, and the adjusting ends

**Line 71**, before `void InstallHooks();`:

A load empties the worlds behind our back, so nothing is held across one.
At GameDataReady: [Grab] bKnockedStaysDown's hook on the knock-state update, with bKnockedDown on.

**Line 78**, before `void OnSaving(bool a_starting);`:

[Grab] bHeavySlows: the player's speed cut is taken off from PreSaveGame (true) to PostSaveGame (false), so no save keeps it, and
forgotten for a new game's player. On the main thread.
