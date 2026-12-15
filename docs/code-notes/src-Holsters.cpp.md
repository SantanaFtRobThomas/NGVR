# Comments from src/Holsters.cpp

Every comment taken out of `src/Holsters.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Holsters.h"`:

Holsters.cpp - [Holsters]: weapons put away on your body and drawn from it by hand. The design is VirtualHolsters' (CylonSurfer, MIT;
docs/UPSTREAM.tsv), its code not used: that one is FO4VR's, on FRIK's body and an esp. Here a slot is a sphere on one of the body's
bones as NGVR last drew it (Body.cpp's anchors), or on where they'd be under the headset without the body. The gun hand in a slot and
a press of [Holsters] sButton holsters the drawn weapon into an empty slot or draws the one a full slot holds (HolstersLogic.h's
table); the press is then the holsters', not the game's. A pulse as the hand comes into a slot that would act.

What a slot holds is the weapon's form, its instance's address (a key compared, never read through) and its name, in this game only:
a load or a new game empties them (nothing's kept in the save yet). The weapon stays in the inventory, unequipped. With bShow, a copy
of its model is drawn on the body at its slot (ShowOnBody). See HANDOFF, "Holsters".

**Line 43**, before `std::atomic<bool>        g_two{ false };`:

[Holsters] sLayout=Two: the side slot (0) and the chest (1); the names the logs give them.

**Line 50**, before `std::uint32_t  g_sideForm = 0;`:

sLayout=Two's side slot shows the equipped weapon while it's put away: the one whose model is posted for it, as its form and
instance's address (compared only), so a change of weapon posts the new one.

**Line 55**, before `struct SidePending`:

[Holsters] bSideShowWhenAway: the side's copy, made at the press, waiting for the game to have the weapon put away, and till when
[Holsters] bSideHideAtPress: the copy shown at the press already, with the first-person weapon culled there (hidGun), so it's
taken back, and the gun shown again, if the game never puts the weapon away.

**Line 67**, before `void UnhideSideGun(SidePending& a_p)`:

[Holsters] bSideHideAtPress: the gun in the hand shown again, if NGVR culled it and the game hasn't culled it since for itself.

**Line 73**, before `std::chrono::steady_clock::time_point g_sideRetryUntil{}, g_sideRetryNext{};`:

[Holsters] fSideRetrySeconds: till when the side's holster is asked again, the next ask, and how many there were

**Line 79**, after `int                      g_at = -1;`: the slot the hand's in

**Line 80**, after `Act                      g_act = Act::None;`: what a press there would do

**Line 81**, after `std::atomic<int>         g_readySide{ -1 };`: the side whose hand is at a slot that acts

**Line 82**, after `std::atomic<int>         g_ownsSide{ -1 };`: the side whose button is the holsters' now

**Line 87**, before `std::chrono::steady_clock::time_point g_sheatheFrom{}, g_sheatheUntil{};`:

[Holsters] bSheatheAfterHolster: from when the fists are put away after a holster, and till when it's tried

**Line 91**, before `struct Posted`:

[Holsters] bShow. The game's thread posts each slot's weapon as it's holstered, a copy of its model (Copy) attached to nothing,
with the slots as last read; the render thread (ShowOnBody) puts copies of that on the body's root and places them, so that
root's children have that thread alone to change them.

**Line 98**, after `float                         scale = 1;`: the weapon's size in the world as it was copied

**Line 103**, after `std::array<hands::Xform, kSlots> g_postedPlace{};`: sLayout=Two: each slot's place in the world, the weapon's turn in it

**Line 106**, after `std::mutex  g_shownMutex;`: [Holsters] iShowSlots

**Line 117**, before `RE::NiPointer<RE::NiAVObject> Copy(RE::PlayerCharacter* a_player, int a_slot, float& a_scale, bool a_firstPersonToo = false, bool a_quiet = false,`:

The drawn weapon's third-person model, with its mods, from under the skeleton's Weapon node, copied before the unequip takes
it away. Its collision taken off, and any skinned shape hidden: its bones could be in the model the unequip destroys. Null if
there's none.
a_firstPersonToo (sLayout=Two's side, a weapon equipped while put away): the first-person skeleton's WEAPON node if the body's is
empty, as it is after a load till the weapon's first drawn (hts8). a_quiet: nothing logged if there's none.
a_wantForm: only a model named for that form ("Weapon  (00004822)"), not one the node still has from the weapon before.

**Line 157**, before `struct Managed`:

A model animated by its own sequences (a NiControllerManager): the Tesla Cannon's. Copied with them, the game crashed as the
weapon was drawn, in its own 'SimpleIdle' sequence's NiControllerSequence::Update, writing through a null target (amg2,
tcn1, tcn3; never with bShow 0, tcn0). Taking the copy's controllers off after the copy didn't help (tcn2): the copy itself
does it. Each manager's sequences, their owners and its object palette, before the copy and after it, for the log.

**Line 195**, before `const bool lend = GetSettings().holstersCopyWithoutControllers;`:

[Holsters] bCopyWithoutControllers: the model's controllers, on its nodes, shapes and their properties, are lent for the
copy, which is made without them, and put back straight after. The copy's a still model; the weapon's keep animating.

**Line 246**, before `std::string sized;`:

[Holsters] fCopyMostScale: just after a load the body's world transforms aren't worked out yet (the user's 28 Nov 17:51 load
copied the side's 10mm at 97.62, a giant pistol round the view till it was drawn). Then the size is the nodes' own, up the tree.

**Line 256**, before `std::string parts;`:

Each shape's place from the copy's root as the copy's transforms put it, what's shown in the slot: the user's F10 of
2026-11-22c, 20:56:39, had the side's 10mm in pieces (its magazine upright beside the receiver), which no run has made.

**Line 273**, before `struct OnBody`:

The render thread's own: each slot's copies on the body's roots (one, unless that root's changed since: power armor), the post
they're of, and copies let go of, kept a second and a half before they're released.

**Line 279**, after `int                                        checkIn = 0;`: frames till the shown copy's shapes are checked, 0 = done

**Line 288**, before `std::mutex                                 g_copyMutex;`:

Every copy above while it's kept, for IsBodyCopy on the game's thread: hands' bStrayWeaponInHand took the side's copy of the
Chinese Greatsword, on the body's root and named as the weapon's own model, for a stray and hung it on the empty Weapon bone (the
user's play test of 5 December, 15:18:30). Compared, never followed; each one's held by g_onBody or g_retired while it's here.

**Line 304**, before `bool Under(RE::NiNode* a_root, const RE::NiAVObject* a_object)`:

Whether a_object is one of a_root's children. The copy's own parent isn't read: a root it was on may be gone.

**Line 327**, before `struct Weapon`:

The equipped weapon (not fists, which aren't carried), its stack and instance. Under the inventory's lock, which the equip
manager mustn't be called under.

**Line 350**, before `const auto type = static_cast<RE::TESObjectWEAP*>(entry.object)->weaponData.type.get();`:

A grenade or mine is equipped beside the gun in a slot of its own, not the weapon a holster holds. The first
equipped weapon in the inventory's order was the frag grenade where it had been picked up before the gun
(batch-1188: 'Fragmentation Grenade' put away at the side, the 10mm in the hand).

**Line 367**, before `std::optional<Weapon> Find(RE::PlayerCharacter* a_player, const Held& a_held)`:

The slot's weapon's stack now: the one with its instance first, then one by its name, then any of its form; equipped or not.

**Line 421**, before `const bool answered = manager->UnequipObject(a_player, &instance, 1, nullptr, a_w.stack, false, false, true, true, nullptr);`:

As Quick.cpp's: its answer isn't whether it happened; the next frames' equipped weapon says.

**Line 424**, before `if (GetSettings().holstersSheathe) {`:

The unequip leaves the fists up, drawn (hol3: weapon state 3, no weapon). Put away 3 updates on, the call was taken and nothing
changed (hol4): the equip's change seems to raise them again after. So from 0.3 s on, each update till they're down, for 2 s.

**Line 460**, before `void SideHolster(RE::PlayerCharacter* a_player, const Weapon& a_w)`:

sLayout=Two's side slot: the game's own holstering of what's equipped. With bShow, the weapon's model is copied as it goes
away, for the slot to show.

**Line 471**, before `static const RE::BSFixedString& kWeaponNode = Forever<RE::BSFixedString>("Weapon");`:

[Holsters] bSideHideAtPress: the gun out of the hand at once, not after the game's put-away of about a second (the
user's play test of 26 November, item 3), and so the copy at the side at once too: still one gun.

**Line 510**, before `bool IsPistol(const Weapon& a_w)`:

Whether a weapon is a pistol, by its WeaponTypePistol keyword as its mods leave it: the instance's when it has its own.

**Line 530**, before `static bool s_wasLoading = false;`:

A load or a new game: what the slots held was this game's.

**Line 542**, before `std::array<Slot, kSlots> slots{};`:

The slots, and the hand against them.

**Line 550**, before `if (const auto parsed = ParseEyesSlot(s.holstersSideSlot, s.holstersRadiusCm, side == 0)) slots[0] = *parsed;`:

[Holsters] sLayout=Two: the side slot, the chest; on the gun hand's side and across from it, mirrored left-handed.

**Line 563**, before `static int s_refused = 0, s_updates = 0;`:

bLog: updates the hand was tracked but not placed for the holsters, since the last line

**Line 590**, before `bool eyesOk = false;`:

sLayout=Two: from the eyes, the neck fNeckBackCm behind them along the way the head looks (the headset's forward, in the game's
axes as the hands turn it), so the slots stay put as the head pitches to look at them.

**Line 611**, before `const m::Mat3 body = m::FromColumns(facing.right, facing.forward, facing.up);`:

Where a weapon shown in a slot from the eyes goes (ShowOnBody): its middle, turned as the slot says from the body's facing.

**Line 624**, before `const auto weapon = Equipped(player);`:

What's equipped: a slot whose weapon was equipped another way, or is no longer carried, is emptied.

**Line 651**, before `if (g_sideRetryUntil != std::chrono::steady_clock::time_point{}) {`:

[Holsters] fSideRetrySeconds: the side's holster asked again while the game keeps the weapon drawn, its copy at the side kept
meanwhile (g_sideActedAt). Done once it starts going, or it's unequipped, or the time's up.

**Line 670**, before `const bool zones = two && s.holstersZones;`:

[Holsters] bZones (sLayout=Two): the hand's place from the eyes along the body's facing, the gun hand's side right; the zone
it's in; the drawn weapon's barrel (or the hand's line, with no muzzle seen) and how far below level it points.

**Line 702**, before `const bool sheathed = weapon && !player->GetWeaponMagicDrawn() && state == RE::WEAPON_STATE::kSheathed;`:

sLayout=Two: the side slot is the game's holstering of what's equipped, the chest a pistol's (HolstersLogic.h).

**Line 704**, before `if (g_sidePending.model) {`:

[Holsters] bSideShowWhenAway: the side's copy shown once the game has the weapon put away; dropped if it never does, or another
weapon's equipped meanwhile.

**Line 729**, before `m::Vec3 marked;`:

bZones: a drawn weapon goes in only pointing down; an empty hand draws only if the grab has nothing marked for it, as the grab
takes that press.

**Line 734**, before `bool farFromSlot = false;`:

[Holsters] bZoneDrawAtSlot: an empty hand draws only at the slot itself, within its radius (fMarginCm more once it's acted
there), not anywhere in the zone: a grip near the body for something the grab hadn't marked drew the gun (the user's play test
of 27 November, item 6).

**Line 745**, before `const bool throwsHere = act != Act::None && throwing::Claims(side);`:

[Throw] bBeforeHolsters: a hand where a throwable comes from, with one to take, is the throw's. The user's play test of
2026-11-24: the side zone has no limit behind, and reaching for the grenade put the rifle away.

**Line 750**, before `{`:

[Holsters] iShowSlots: which slots are drawn, and where.

**Line 760**, before `const bool handNear = zones ? at == i : handOk && distanceCm[i] <= slots[i].radius + s.holstersShowNearCm;`:

bZones: a square at the slot, near meaning the hand is in its zone.

**Line 778**, before `if (at != g_at || act != g_act) {`:

A pulse coming into a slot that acts.

**Line 790**, before `if (pressed && !g_wasDown && s.holstersLog)`:

The press: its start, at a slot that acts. bLog says whose each press is: Input.cpp keeps the holsters' from the game.

**Line 805**, before `if (two && s.holstersShow && std::chrono::steady_clock::now() - g_sideActedAt > std::chrono::seconds(1)) {`:

sLayout=Two, bShow: the side slot shows what's equipped while it's put away. Equipped another way while away (the Pip-Boy, a load),
its model's copied from the body's Weapon node if it's there, else loaded from its record. Drawn, or nothing equipped: none.
Not for a second after the side's own holster or draw: the weapon's still drawn for some frames after the holster, still put away
for some after the draw.

**Line 813**, before `static auto s_triedAt = std::chrono::steady_clock::time_point{};`:

Copied from the body's Weapon node, or the first person's; neither has it yet, tried again each second, said once.

**Line 840**, before `if (s.holstersLog) {`:

bLog: once a second, the hand's distance from each slot that's on.

**Line 845**, before `m::Vec3 eyes{};`:

and each slot's middle from the eyes, centimetres right, forward and up along the body's facing

**Line 906**, before `auto* const copy = static_cast<RE::NiAVObject*>(posted[i].model->Clone());`:

A root it isn't on yet: the body's first frame since the holster, or a new skeleton. The oldest copy left on a root
that's gone or not drawn is let go of past three.

**Line 923**, after `place = places[i];`: sLayout=Two: from the eyes, as the game's thread last placed it

**Line 934**, before `if (on.checkIn > 0 && --on.checkIn == 0) {`:

90 frames on (0.29 s in hpd5), each shape's place in the world against where the copy's transforms put it: a shape the update
passed over stays where the gun was as it was copied (the user's 2056 F10 had the side's 10mm in pieces).
