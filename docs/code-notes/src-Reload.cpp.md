# Comments from src/Reload.cpp

The comments taken out of `src/Reload.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Reload.h"`:

Reload.cpp - magazines and slides by hand. See HANDOFF, "Manual reloads".

The rules are ReloadLogic.h. How this reads them follows VRReload (the same author's FO4VR mod), with ROCK's weapon parts replaced by the scene graph. There's no animation to fight here:
with the game's reload stopped, nothing else moves a magazine.

Threads, as Physics does it: the rules, the count and the sounds run on the game's update thread, from where the controllers have the hands. The nodes are written on the render thread once the hands are
placed, from what's published here, so what's in the left hand follows it exactly.

**Line 50**, after `std::atomic<bool> g_holdingRound{ false };`: HoldingRound

**Line 51**, after `std::atomic<bool> g_withholdTrigger{ false };`: WithholdsTrigger

**Line 52**, after `std::atomic<bool> g_ejectLive{ false };`: Update reached the eject this frame: a gun out with its parts (OwnsEjectPress)

**Line 53**, after `std::atomic<bool> g_ownsTrigger{ false };`: OwnsOffTrigger: [Reload] bOffTriggerWorks, the off hand's trigger on a slide or bolt

**Line 54**, before `std::atomic<std::int64_t> g_hammerThumbableAt{ 0 };`:

[Reload] bHammerFlick: when the hammer last could be thumbed (steady clock, ms; 0 never), so a frame Update skips lets it lapse; and a
thumb asked for by Input, for the next Update.

**Line 57**, after `std::atomic<std::int64_t> g_hammerDownAt{ 0 };`: HammerDownByHand

**Line 58**, after `std::atomic<std::int64_t> g_hammerFellAt{ 0 };`: SinceHammerFell

**Line 59**, before `std::atomic<bool>         g_thumbHoldsFire{ false };`:

[Reload] fHammerThumbStillSeconds: the gun in the hand is cocked by hand and its thumb is held (bHammerThumbStill), and when the
player's graph last said WeaponFire (steady clock, ms; 0 none): HammerFireThumbHeld.

**Line 65**, before `std::atomic<std::int64_t> g_thumbStrokeAt{ 0 };`:

bHammerThumbStroke: when the last flick cocked the hammer (steady clock, ms; 0 none), and the hammer's spur on the gun's node as
last drawn by hand (render thread, under g_spurMutex).

**Line 75**, before `std::atomic<bool> g_holdShot{ false }, g_shotDone{ false };`:

[Reload] bBoltHoldsShot: the game's own bolt cycle after a shot, on a gun whose bolt the hand works, held back. g_holdShot: this
gun's is (Update). g_shotAt: the steady clock (ns) of its last shot's weaponFire graph event, g_shotDone its cycle's reloadEnd (the
thread the graph's events come on). g_spentCase: a shot's case still in the chamber, thrown as the hand draws the bolt back.

**Line 83**, before `bool HoldingShotCycle()`:

bBoltHoldsShot: the game's bolt cycle after the last shot may still be playing ([Reload] fBoltHeldSeconds from its weaponFire).

**Line 90**, before `struct BoltMotion { float lift = 0, travel = 0; };`:

bWorkBolt: how far each gun's bolt turns (signed, the game's way round) and comes back (units), from the game's own animation of it
after a shot (PoseParts reads it before drawing the bolt where the hand has it). Per form, for the session.

**Line 96**, before `struct HammerFall { m::Vec3 axis{ 1, 0, 0 }; float degrees = 0; std::uint32_t serial = 0; };`:

bHammers: a gun cocked by hand's hammer, where the hand took it (in the gun's axes), and the shots it's fallen for. How far each gun's
falls is the game's own, from its fire animation: the render thread's widest since the gun appeared (g_hammerSeen, under g_mutex),
kept per form for the session.

**Line 103**, before `bool          g_crank = false;`:

[Reload] sCrankWeapons: charged by a crank turned by the left hand.

**Line 118**, after `constexpr int   kMaxChambers = 8;`: bBreeches: a load in more chambers than this is taken as one     // the parts are measured this long after the gun appears, by when it's been placed

**Line 120**, before `constexpr int kActionFireEmpty = 0x75;`:

PlayerControls::DoAction's actions, from DEFAULT_OBJECT.

**Line 125**, before `struct Parts`:

What the render thread found.

**Line 131**, before `bool          boltHandleKnown = false;`:

[Reload] bBoltGrabAtHandle: the bolt's handle, its knob (BoltHandle), in the bolt's own axes, if its shapes could be read.

**Line 134**, before `bool          slideReachKnown = false;`:

[Reload] fSlideOffShapesUnits: where the hand reaches for the slide, on the gun, when its node's origin is off its shapes.

**Line 137**, before `bool          handleKnown = false;`:

[Reload] sBoltHandleShapes: a charging handle apart from the bolt, reached for at its shapes' middle on the gun, at its rest.

**Line 148**, before `bool          single = false;`:

[Reload] bSingleRounds: a gun with a loading gate, a lever, a bolt and a round, by their node names. On the same frame.

**Line 154**, before `bool          boltFed = false;`:

[Reload] sBoltFedWeapons: a bolt action loaded a round at a time through its open bolt: the gate (sBoltFedGateNode), the round
and the bolt, no lever. gate and round as above.

**Line 157**, before `bool          pump = false;`:

[Reload] bWorkPump: a gun on sPumpWeapons: single, its gate (sPumpGateNode) and round (sPumpRoundNode) as above, no lever,
and leverGrab the middle of its bolt node, which carries the forend.

**Line 160**, before `bool          breech = false;`:

[Reload] bBreeches: a gun opened to load, a revolver's crane: the opener (sBreechOpenerNode) on the gun, the middle of the load
on it (the shapes sBreechLoadShapes names) on the opener's frame, and how long the load is along the barrel's line.

**Line 166**, before `int           chambers = 1;`:

Its chambers (ChambersOf): 1 for a load of them all, the .44's moon clip; the double-barrel's 2 shells, loaded one a push. Each
chamber's middle on the opener.

**Line 170**, before `bool          hammer = false;`:

[Reload] bHammers: a single-action revolver's hammer (sHammerNode), its node's place on the gun: its pivot.

**Line 173**, before `bool          crank = false;`:

[Reload] sCrankWeapons: the crank's node on the gun, its origin the pivot, and the axis it turns about, in its own axes.

**Line 177**, before `bool          latch = false;`:

[Reload] sLatches: the latch's node on the gun, its origin the hinge, the axis it turns about in its own axes, and how far.

**Line 185**, before `enum class Shown { kInPlace, kHidden, kHeld, kFalling };`:

Where the render thread is to put them.

**Line 188**, before `Xform HeldInGrip(const Xform& a_hand, const Xform& a_onGun)`:

A magazine held in the left hand's grip ([Reload] bHeldInGrip): turned as the right hand holds the gun by its grip, mirrored, so
it's upright, its rounds up and forward, and its origin fHeldDownUnits below and fHeldForwardUnits ahead of where the gun's frame
would be in that hand, then moved by the hold learned for the weapon, if any. a_onGun: its place on the gun. Any frame, the hand's and the result alike. Its origin is its middle:
the 10mm's runs 8 units down and 7.7 up from it (run shp6), so it's held there.

**Line 198**, before `const Xform learned = hands::MagazineHold();`:

bLearnedHolds: the hold saved for this weapon, a turn about the magazine's top and a move, in the hand's axes.

**Line 202**, before `if (s.reloadLog) {`:

bLog: where it's held, in the holding hand's axes, every 300th frame it's held: which hold took it is in the hands log.

**Line 218**, before `Xform HoldFor(const Xform& a_hand, const Xform& a_onGun, Xform a_want)`:

HeldInGrip backwards, for [Reload] bLearnByHand: the move from where bHeldInGrip puts it, as MagazineHold gives it, that puts the
magazine at a_want. a_hand and a_want in one frame; a_onGun its place on the gun.

**Line 234**, before `Xform LearnByHand(const Xform& a_left, const Xform& a_gunHand, const Xform& a_onGun, const Xform& a_where)`:

[Reload] bLearnByHand with the gun hidden: the gun's hand takes the held magazine with its grip, within fLearnGrabCm of it, and
carries it, the hold following, so letting go leaves it where it was put. a_where: where the hold puts it now. Render thread.

**Line 244**, before `if (s_check && !s_carrying) {`:

bLog: the frame after it's let go, where the hold now puts it against where it was put, in the hand's axes. Should be 0.

**Line 271**, before `struct GunHide { RE::NiPointer<RE::NiAVObject> root; std::vector<RE::NiPointer<RE::NiAVObject>> culled; };`:

[Reload] bLearnByHand: the gun hidden but for its magazine, by the app-culled flag on each branch that doesn't hold it. The parts'
locals are written every frame here; the flag isn't. Only flags this set are cleared again. Render thread.

**Line 280**, before `bool HoldsShapes(RE::NiAVObject* a_object)`:

Whether anything under a node is drawn: a shape, not only empty nodes.

**Line 288**, before `RE::NiAVObject* BoltByShapeName(RE::NiAVObject* a_object, const RE::NiAVObject* a_skip)`:

[Reload] bBoltByShapeName: the first node of the gun's, not under a_skip, whose children are all shapes named as a bolt's
("bolt" in the name, any case), at least one; null for none.

**Line 305**, before `bool CompanionShape(std::string_view a_name, std::string_view a_words)`:

[Reload] sBoltCompanionShapes: a shape's name has one of the words and none of the -words (any case).

**Line 325**, before `void BoltCompanions(RE::NiAVObject* a_object, const RE::NiAVObject* a_bolt, const RE::NiAVObject* a_magazine, std::string_view a_words,`:

[Reload] iBoltCompanions: the nodes named WeaponExtra... (the bones the gun's animations move) under a_object whose children are
all shapes named as sBoltCompanionShapes says, at least one, neither the bolt or the magazine nor holding or under either.

**Line 368**, before `Xform HeldRound(const Xform& a_hand, const Xform& a_onGun)`:

[Reload] bSingleRounds: a round in the hand that isn't the gun's, turned as it would sit in a gun held by that hand, so it points
ahead of it, its origin on the palm (fPalmUnits along the hand). a_onGun: its place on the gun.

**Line 375**, before `const Xform learned = hands::RoundHold();`:

bLearnedHolds: the round's hold saved for this weapon, a turn about the round's origin and a move, in the hand's axes.

**Line 382**, before `Xform TurnOf(const m::Vec3& a_axis, float a_degrees, const m::Vec3& a_shift = {})`:

bBreeches: an opener's turn about an axis of its own, as the game's own reload turns it: a_degrees as the node log's rows read it
(AxisTurn), and its origin moved a_shift in its own axes, as the .44's crane drifts.

**Line 392**, before `Xform HeldLoad(const Xform& a_hand, const Xform& a_openerOnGun)`:

bBreeches: a load in the hand, as a round is held (HeldRound), then fBreechHeldUnits ahead along its rounds: at the palm the closed
hand hid it all but a bullet's tip (bx2). a_openerOnGun: the opener's place on the gun, whose turn it takes.

**Line 401**, before `bool LearnedBreech(const std::string& a_key, BreechRecord& a_out)`:

[Reload] bLearnBreeches: the gun's sBreech from NGVR-Weapons.ini, if it has one that reads, and how it opens from it.

**Line 407**, before `if (Opening listed; fromPatch && OpeningOf(GetSettings().reloadBreechWeapons, a_key, listed)) return false;`:

A compatibility patch's sBreech gives way to the gun's sBreechWeapons entry, as the player's files win over a patch (Api.cpp).

**Line 424**, before `Xform ChainTo(const RE::NiAVObject* a_node, const RE::NiAVObject* a_stop)`:

The transform from a_node's frame into a_stop's, a_stop being one of its parents.

**Line 432**, before `struct RoundShape`:

A shape drawn as part of a held round: it, its local as the gun has it, and where it sits on the round's frame.

**Line 445**, before `void CollectShapes(RE::NiAVObject* a_node, const RE::NiAVObject* a_top, std::vector<RoundShape>& a_out, int a_depth = 0)`:

Every shape under a_node, a few levels down, each on a_top's frame.

**Line 457**, before `shape::Box ShapeBox(RE::BSTriShape* a_shape)`:

A tri shape's box in its own frame, from its vertices as the game keeps them on the CPU (ShapeLogic.h). Empty if they aren't
there.

**Line 467**, before `struct Geometry`:

[Reload] bMeasureShapes: the gun's parts as boxes in its frame, the held magazine's box in its own, from their meshes.

**Line 475**, before `void MeasureParts(RE::NiAVObject* a_root, const RE::NiAVObject* a_frame, const RE::NiAVObject* a_skip, Geometry& a_out,`:

Each part under a_root, a_skip's left out, as a box in a_frame's axes: round its shape's points in that shape's own axes, or, if
they can't be read, round its world bound.
a_also: more to leave out (bHideMagazineCopies' copies, gone with the magazine).

**Line 504**, before `void MeasureMagazine(RE::NiAVObject* a_root, const RE::NiAVObject* a_magazine, shape::Box& a_out, int a_depth = 0)`:

The box round every point of the shapes under a_magazine, in its axes.

**Line 520**, before `const auto& s = GetSettings();`:

[Reload] fMagazineShapeReachUnits: a shape wholly far from the magazine's node isn't the magazine (Combined Arms' M249's spent
belt links, 60 and 240 units away, m249w).

**Line 535**, before `template <class Points>`:

Every point of the shapes under a_root, in a_part's axes, to a_out (Farthest: bHammerThumbStroke's spur).

**Line 553**, before `void MeasureBoltHandle(RE::NiAVObject* a_root, const RE::NiAVObject* a_bolt, BoltHandle& a_out, int a_depth = 0)`:

[Reload] bBoltGrabAtHandle: every point of the shapes under a_root, in a_bolt's axes, for the one farthest from its line.

**Line 570**, before `m::Vec3 MiddleOnGun(RE::NiAVObject* a_node, const Xform& a_chain, shape::Box* a_box = nullptr)`:

The middle of the shapes under a_node, on the frame a_chain carries a_node's into; its origin if they can't be read.

**Line 580**, before `std::shared_ptr<const Geometry> Measure(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode, RE::NiAVObject* a_magazine, const Xform& a_seated, bool `:

Both, or none if either can't be had.

**Line 588**, before `if (GetSettings().reloadSeatClearsParts && a_cell && !mg.Empty()) {`:

bSeatClearsParts: on a cell's gun, the parts it overlaps seated go. A box magazine's seat is inside the grip and receiver, so
it would leave the 10mm 3 of its 7 parts (seatc3): those stay.

**Line 615**, before `struct BoxIn`:

[Reload] bHideMagazineCopies: the parts of the gun, not its magazine or under it and not its bolt, that are copies of the magazine
where it sits (well::CopyOf), each the highest node all of whose shapes are, or a shape. a_toMagazine takes a_frame's axes into
the magazine's, and a_seated is the magazine's box in its axes.

**Line 643**, before `Xform BoltDrawn(Xform a_rest, float a_pull, float a_degrees)`:

[Reload] bWorkBolt: the bolt drawn back a_pull units and turned a_degrees, from a_rest, its place on the gun, in the gun's frame.
Turned about its own y as the game turns it: rows (c 0 -s) (0 1 0) (s 0 c), measured on the Hunting Rifle (bm1).

**Line 647**, after `a_rest.t.y -= a_pull;`: +y is towards the muzzle

**Line 659**, before `Xform HeldBy(const Xform& a_left, const Xform& a_right, const Xform& a_gun, const Xform& a_onGun)`:

Where a held magazine goes for these hands and this gun, all in one frame. a_onGun: its place on the gun.

**Line 664**, before `Xform where = hands::Compose(a_left, hands::Compose(hands::Inverse(a_right), hands::Compose(a_gun, a_onGun)));`:

The old way: the gun's turn against the right hand, which a mirrored hand turns over, and its origin, its top, on the palm.

**Line 671**, before `float WellLength(float a_bound, const Geometry* a_geometry, const m::Vec3& a_ownDown)`:

How far a magazine goes from seated until it's clear of the well's mouth: fMagazineLengthUnits, or measured, its whole length
along a_ownDown, the way it runs out (its origin can be anywhere in it), or from its bound. One answer for the collision and
the eject.

**Line 683**, before `Xform PulledBack(const Xform& a_held, const Xform& a_gun, const Xform& a_onGun, const m::Vec3& a_ownDown, float a_offset, float a_length)`:

[Reload] bPullOut: a magazine being pulled out of the well, put back up the line from where the hand would hold it by
well::PullBack, so it comes out from where it sat. a_held and a_gun in one frame, a_onGun on the gun's, a_ownDown in its own.

**Line 695**, before `std::atomic<bool> g_cellGun{ false };`:

sCellWeapons: the gun in hand is loaded with a cell, for AgainstGun on either thread (set by Discover).

**Line 699**, before `struct Against`:

[Reload] bCollide: a held magazine against the gun (WellLogic.h). a_held and a_gun in one frame, a_onGun and a_line on the gun's.

**Line 733**, before `g.length = WellLength(a_length, a_geometry, a_ownDown);`:

From seated to its top out of the mouth: its whole length, origin anywhere in it.

**Line 738**, before `if (s.reloadWellMouthAtParts && !mg.Empty()) {`:

[Reload] bWellMouthAtParts: taken in from where the parts round its seat end, not from its whole length down.

**Line 748**, before `if (const float mouth = g_wellMouth.load(); mouth > 0) {`:

[Reload] sWellMouths: this gun's well taken in from that far down its line (CollideTurned's cameUp): the Flamer's tank, on
the gun's side, is lowered onto the line 2.6 in front of its clip and slid back (its WPNReload.hkx), inside its length.

**Line 759**, before `if (cell && s.reloadCellEitherEnd && !out.placed.inWell && m::Dot(m::Mul(inGun.r, a_ownDown), g.down) < 0) {`:

bCellEitherEnd: held end for end, a cell is tried turned about its middle, and taken that way if that goes in.

**Line 771**, before `static std::atomic<int> s_rolled{ 0 };`:

bCellAnyRoll: a round cell (a tank or a core, sCellWeapons) looks the same at any roll about its length. Held at another,
it's tried at the well's roll, and with bCellEitherEnd either end of its length to the muzzle, and taken that way if that
goes in. The user's Flamer tank was turned 77 to 113 degrees from the well's line on every try (2026-11-22 23:35).

**Line 824**, before `std::uint8_t  chambersIn = 0xFF, chambersFalling = 0, chambersSpent = 0;`:

bBreeches, the load's shapes by their chamber (bit N for chamber N): which are in place in the gun, which falling, and which
one is in the hand (-1: the whole load, when magazine is kHeld). A load of them all sets every bit or none, as magazine has it.
fallingFromHand: the falling chamber is a shell let go of, framed by its own middle as it was held; else they fall together,
framed by the load's middle. chambersSpent: the chambers whose cases are spent, in place or thrown out, whose bullets
(sBreechBulletShapes) aren't drawn.

**Line 833**, before `bool          hammerByHand = false;`:

bHammers: the hammer drawn every frame, turned hammerDegrees x (1 - hammerShare) about hammerAxis (AxisTurn's) from its rest, so
the game's own thumbing of it after a shot doesn't show. hammerShots counts the shots: the render thread watches the game's fall
after each.

**Line 841**, before `float         crankDegrees = 0;`:

sCrankWeapons: the crank drawn turned crankDegrees about crankAxis of its own from its rest, every frame, over the game's.

**Line 844**, before `bool          coverOnEject = false;`:

[Reload] bCoverOnEject: the cover drawn open as the eject button has it, not by the magazine.

**Line 847**, before `bool          latchOn = false;`:

[Reload] sLatches: the latch drawn turned latchAngle (CrankTurn's) from its rest, as the off hand has it.

**Line 861**, before `struct KeptGun`:

The game thread's.

**Line 866**, before `BreechPhase  breechPhase = BreechPhase::Closed;`:

bBreeches: how it was left: open or shut (a load in the hand goes back), its load in or out or about to fall, and the count
when it was last closed, which says what's spent in its chambers. -1: not a breech.

**Line 872**, before `using KeptKey = std::tuple<std::uint32_t, std::uint32_t, int>;`:

Kept per kind of gun, its ammo and its capacity: two copies of one gun built differently (the user's two Colt N99s, 30 November,
14: a 12-round .40 S&W and a 24-round .357 SIG) each keep their own. Keyed by the gun alone, each put away took the other's place,
and the game filled the one drawn (22 to 24, 3 to 24).

**Line 883**, before `float         g_dropFloor = 0;`:

[Reload] bDropLands: the floor under the falling magazine, by a ray from its top down, and its turn as it landed and lying flat.

**Line 896**, before `bool          g_coverOnEject = false;`:

[Reload] bCoverOnEject: this one-round gun's cover (sCovers) is opened and shut by the eject button, and is open now.

**Line 899**, before `std::atomic<bool> g_coverSeen{ false };`:

bCoverOnEject: the cover listed was found on the gun's model (the render thread's measure), so a misnamed one can't keep a round out.

**Line 901**, before `struct LatchState { bool held = false; float angle = 0, prev = 0; std::uint32_t serial = 0; };`:

[Reload] sLatches: the latch in the off hand or not, how far it's turned from shut (CrankTurn's sense about its axis), and the hand's
angle round its hinge last frame.

**Line 916**, before `std::atomic<bool> g_pumpGunNow{ false };`:

bWorkPump: the pump gun in the hand, for the graph's thread, and its pump sounds' names (sPumpHeldSounds) as its own graph plays them,
the first heard first: back, then forward. Under g_pumpMutex.

**Line 922**, before `bool          g_breech = false;`:

bBreeches: this gun opens to load (sBreechWeapons), how, and where it is.

**Line 934**, before `bool          g_perChamber = false;`:

bBreechChambers: this gun's load is in separate chambers, one a round, loaded one a push (ChambersNow); the count when it was last
closed; and what's falling: the chambers thrown out together as it opened, their cases, or the one shell let go of from the hand.

**Line 951**, before `struct Equipped`:

The gun in the hand, as the player's process has it.

**Line 963**, before `std::string KeyOf(const RE::TESObjectWEAP* a_form) { return hands::FormKey(a_form); }`:

The equipped gun as plugin|id, as NGVR-Weapons.ini and the [Reload] lists of guns name it; empty if there's none.

**Line 966**, before `void Play(RE::BGSSoundDescriptorForm* a_sound)`:

As the game plays a weapon's dry fire: 0x1408288e0.

**Line 976**, before `void EjectCasing(RE::PlayerCharacter* a_player)`:

[Reload] bBoltHoldsShot: the game's own casing for the gun in the hand, as its EjectShellCasing animation event throws one. The
event's handler (0x140e01390) reads the equipped instance and calls this (0x140476060, ID 2198917) with the actor, that instance
and the equip index: the ammo's casing model (AMMO NAM1, the .308's Casing308.nif) thrown from the gun.

**Line 990**, before `std::uint32_t LookupSound(std::string_view a_plugin, std::uint32_t a_id, void*)`:

[Reload] sSounds and sGunSounds: a sound named plugin|id, as the game has it in this load order.

**Line 1007**, before `void Pulse(int a_role, float a_share)`:

a_role: 1 the gun's hand, 0 the one that takes magazines; left-handed ([Hands] bLeftHanded) they're the other way round.

**Line 1015**, before `void TakeRounds(RE::PlayerCharacter* a_player, int a_count)`:

There's something for the activate button to do: what the game's own activate reads (0x1409942b0, in DoAction and ReadyWeaponHandler).
[Reload] bLoseDropped: a magazine's rounds out of the inventory as it leaves the gun or the shoulder, and back as it's seated,
stowed or put away with the gun. Through the player's own RemoveItem and AddObjectToContainer, TESObjectREFR's slots 0x6D and
0x7A: 0x140500ba0 (ID 2200919, and that slot of TESObjectREFR's vtable 0x1424a4c28 in the exe) and 0x140509580 (that slot), each
overridden by PlayerCharacter (vtable 0x14256c938): 0x140c9acd0 reads the items at +0x18 and the form at +0x20 of the data, as
CommonLibF4's RemoveItemData has them; 0x140c7aa20 takes the form, the extra data, the count and the old container, and for the
equipped gun's ammo calls on with the equip index (decompiled).
[Reload] bQuietRounds: no "removed" or "added" on the HUD. The game's own scope for it, PlayerCharacter::
ScopedInventoryChangeMessageContext (ID 2233292, 0x140d80440, and 2233293 to end it; CommonLibF4 has both): it counts up a
thread-local at +0x8d4 that the HUD's handler of the change (ID 2220747, 0x1409d8940) reads first and returns on (decompiled).
The game wraps its own quiet changes the same way, the message silenced and the sound not.

**Line 1039**, before `void ReturnRounds(const char* a_why)`:

A gun leaving the hand with its magazine out: what was taken for it goes back, as if stowed, in the gun's own ammo. Not while a
save loads: the inventory is the save's then.

**Line 1064**, before `if (GetSettings().reloadEjectAtEnemies && ref->IsActor() && !ref->IsDead(false)) {`:

[Reload] bEjectAtEnemies: a living enemy isn't something to activate: the game's activate does nothing there (ejh2: two
presses on a hostile raider, nothing). The AUG's eject went to the game twice, aimed at the test cell's raider 60 units off,
and the third press ejected only once the line was off it (the user's play test of 4 December, 12:36:13.985 to 12:36:15.346);
that raider is neutral, so the game offered Talk and still has the press. Sneaking it's left to the game, for a pocket to pick.

**Line 1095**, before `bool KeptNow(KeptGun& a_out)`:

What the gun in hand holds now, as it's kept as it's put away: false for a gun the game reloads itself, or one not yet known.

**Line 1129**, before `struct QueuedMod`:

The API's QueueGunMod (Loads of Ammo's ammo kinds): a weapon mod waiting for its gun's load, one per kind of gun; and the one
sent to be made, with what the gun held, put back as the re-equip that makes it brings the gun back (the user's play test of
30 November, 8: "eject and stow the magazine, the next one drawn holds the new ammo"). Made at once, a mod change re-equips the
gun and the game loads it full of the new kind, the magazine back in (b47p1: the 10mm's count 0 to 12 as it came back).

**Line 1138**, before `struct KeptFall`:

A magazine dropped from the gun as the change is made: still drawn falling or lying where it fell, through the re-equip.

**Line 1173**, before `void SendQueuedMod(std::uint32_t a_form, QueuedMod a_mod, const KeptGun* a_kept, const char* a_why)`:

The game thread's: a_mod sent to be made on a_form, the gun in hand, from F4SE's task queue as NGVR's other mod changes are.

**Line 1179**, after `if (a_kept) g_sentMod = { a_form, a_mod.mod, true, false, *a_kept, { g_fall, g_fallTurn, g_landFrom, g_landTo, g_dropFloor, g_dropLayer }, 0 };`: its load put back as it comes again (TakeSentKept)

**Line 1203**, before `void UpdateQueuedMod(RE::PlayerCharacter* a_player, float a_dt)`:

The game thread's, each frame with a gun out and measured: a queued mod for it made once the gun's as it waits for.

**Line 1228**, before `if (!can || (waits == ModWaits::Empty && g_queueReadyFor < kQueuedModStill)) return;`:

An empty gun waits a moment (a round may be on its way in); a magazine out of the gun and the hands is made at once, as the
hand's next take at the shoulder waits for it (QueuedModHoldsTake).

**Line 1238**, before `bool QueuedModHoldsTake()`:

The game thread's: a magazine gun with its magazine out whose queued mod is still to be made, or made and not yet back as a new
gun. The left grip is kept from its take at the shoulder meanwhile, so the magazine it takes is the new kind's: a grip still
held as the gun comes back takes then (a few frames on).

**Line 1250**, before `void AgeSentMod(float a_dt)`:

Each frame: a sent mod's wait for its gun to come back, given up after a while or as the change fails.

**Line 1262**, before `void UnmeasuredQueuedMod(RE::PlayerCharacter* a_player, float a_dt)`:

A queued mod for a gun drawn whose parts aren't measured (so NGVR doesn't know how it loads): made after a while, as for a gun the
game reloads itself.

**Line 1282**, before `bool TakeSentKept(std::uint32_t a_form, KeptGun& a_out, KeptFall* a_fall = nullptr)`:

A gun back as a new one, drawn after its queued mod was made: what it held then, to put back whatever its ammo now.

**Line 1376**, before `if (const int listed = CapacityOf(s.reloadCapacities, key); listed > 0) {`:

[Reload] sCapacities: the Flare Gun holds 0 by the game's data, which leaves it to the game's own reload. A revolver holds
a round a chamber, where WE2's rechambering scales its capacity (the Colt Python's .38 Special 6 to 7). Not over the 0 a mod
gives (the legendary Never Ending: CapacityWith).

**Line 1389**, before `const bool boltListed = OnKeys(s.reloadBoltFedWeapons, key);`:

sBoltFedWeapons: the bolt is how they're opened to load, so they need bWorkBolt too.

**Line 1392**, before `g_ammoModel = s.reloadSingleRounds && a_parts.ammoModel && !a_parts.complete && !g_boltFed;`:

sAmmoModelWeapons: single rounds with no lever, listed there rather than on sSingleWeapons.

**Line 1395**, before `g_pump = a_parts.pump && !a_parts.complete && s.twoHand;`:

bWorkPump: a pump gun's parts were found only with it on and the gun on sPumpWeapons; bSingleRounds needn't be on. The
stroke is two hands' ([Hands] bTwoHand): without them the gun keeps the game's reload, else it'd fire once and only click.

**Line 1399**, before `Opening opening;`:

A learned sBreech, or sBreechWeapons: opened to load, by how its opener turns.

**Line 1402**, before `const bool learnedAny = LearnedBreech(key, record);`:

A gun listed on sAmmoModelWeapons keeps that way over a learned sBreech: the listing is the user's, the learning NGVR's own.
The Prototype Railway Rifle, off the user's list, was watched through the game's reload and learned its lid as an opener;
listed after, the learned breech still took it (prt1, batch-1895; the user's play test of 30 November, answer 45).

**Line 1413**, before `g_crank = a_parts.crank && !a_parts.complete && !g_single && !g_breech;`:

sCrankWeapons: charged by its crank, with nothing to load.

**Line 1424**, before `{`:

[Reload] bCoverOnEject: the Prototype Railway Rifle's lid, opened by the eject button before a spike goes in (the user's weapon
test of 27 November: "the top doesn't open on A"). Not a bolt-fed gun's: its bolt is the way in.

**Line 1433**, before `g_gateCm = g_single ? PerGunNumber(s.reloadGateCmWeapons, key) : 0;`:

[Reload] sGateCmWeapons: two of the user's three Kids Rocket Launcher rockets went in after about 3 s of looking, held 15 to
22 cm from the gate meanwhile (the play test of 5 December: "make the snap in area more forgiving").

**Line 1437**, before `const std::string ammoKey = g_ammo ? hands::FormKey(g_ammo) : std::string();`:

[Reload] sNoExtraRoundAmmo: no round past the magazine's capacity for the energy weapons (the user's answer, 23 Nov: the
Gauss Rifle held 8 of its 7 after a reload with a round left).

**Line 1448**, before `g_gameCount = g_cell && OnKeys(s.reloadGameCountWeapons, key);`:

sGameCountWeapons: the Gatling Laser's fusion core counts charge, not cores, so the rules' rounds aren't items: the game's own
reload fills it, and nothing goes in or out of the inventory by the rules.

**Line 1453**, before `g_perChamber = g_breech && s.reloadBreechChambers && a_parts.chambers >= 2 && a_parts.chambers == g_capacity;`:

bBreechChambers: a chamber a push only where there's a chamber for each round the gun holds.

**Line 1458**, before `g_nearEnough = OnKeys(s.reloadNearEnoughWeapons, key);`:

[Reload] sNearEnoughWeapons: its magazine or cell seats near its place from any side, as with bCollide off, though it's on.

**Line 1462**, before `const bool hammerListed = s.reloadHammers && OnKeys(s.reloadHammerWeapons, key);`:

bHammers: a single-action revolver on sHammerWeapons, its hammer found: it falls with each shot and is cocked by hand.

**Line 1477**, before `const std::uint32_t flags = equipped.instance ? equipped.instance->flags.underlying() : 0;`:

The instance's flags: WEAPON_FLAGS, the DNAM flags as xEdit lists them (bit 15 Automatic, bit 22 Bolt Action).

**Line 1481**, before `g_bolting = s.reloadWorkBolt && g_manual && ((a_parts.complete && !g_single) || g_boltFed) && (flags & 0x400000) != 0;`:

bWorkBolt: a gun with its magazine and bolt, flagged a bolt action. The lever-action rifle has the flag too, and keeps to its lever.

**Line 1504**, before `g_learnable = (s.reloadEnabled && s.reloadLearnBreeches && !g_manual && !a_parts.complete && !a_parts.single && !a_parts.boltFed && !learned && g_capa`:

bLearnBreeches: the game's reload of a gun with nothing known about how it loads is watched, to learn its breech.

**Line 1516**, before `void TellGunGraph(std::vector<std::string> a_events)`:

[Reload] sGraphEvents: the events to the gun's own animation graph, the one its biped slot's WeaponAnimationGraphManagerHolder
forwards the player's graph's events to, on the main thread. Both the first-person and the third-person gun, every weapon slot
that has one.

**Line 1544**, before `std::string GunGraphStateOf(RE::IAnimationGraphManagerHolder* a_holder)`:

The Laser Musket's effect graph (LaserMusketWeaponFXHKB): its GunFrontPartsSM states set fTarget (0 in FrontLowPowerState, 1 in
FrontMidPowerState and FrontIdleState), and in its ChargingState a BSInterpValueModifier carries fPercent to fTarget, so these
two say which state it's in and whether it charges.

**Line 1559**, before `void TellGunGraphCharge(int a_charge, std::vector<std::string> a_events)`:

[Reload] bCrankTellsGraph: the gun's own graph told its charge, then a_events, on the main thread as TellGunGraph. The Laser Musket's
graph (Effects\EffectBehaviors\LaserMusketWeaponFXHKB) turns iWeaponCharge into its model's sequences with an
EventsFromRangeModifier: MusketFXOff with none, MusketFXLowPower from 1 (lmv3, the game's own reload), then Mid and High. It refuses
ReloadComplete outside the game's reload state.

**Line 1590**, before `using DoActionFn = bool(void*, int, int);`:

---- The game's reload ----
Each of the places that starts one calls PlayerControls::DoAction (0x140dda940) with the reload action. See HANDOFF for which is which.

**Line 1609**, before `using RunActionFn = bool(void*);`:

The last round's gone, and the game reloads by itself: straight away, or after a delay on a timer. These two go straight to the action (0x140dc0250), not through DoAction.

**Line 1627**, before `REL::THook<DoActionFn>* g_dry = nullptr;`:

The trigger on a gun with nothing in it. The game would reload: here it's the empty gun's click, as it is with no ammo at all.

**Line 1719**, after `g_kept.clear();`: what guns hold is now the save's; before the flag drops, as Update (the camera's thread) uses it once it has

**Line 1753**, before `const bool pumpGun = g_pumpGunNow.load(std::memory_order_relaxed);`:

bWorkPump: the pump gun's own pump sounds by name, whenever its graph plays them (drawn, it pumps too), for the hand's stroke.

**Line 1783**, before `s_taken = g_ejectLive && !actions::Flying() && !(SomethingToActivate() && !(hands::PickFound() && hands::PickHand() != s.gunHand));`:

As Update's target: the game's activate target, unless the other hand's line has the pick ([Activate] bEitherHand).
While a vertibird flies you it's the game's: right A is Land there, and it never landed (vbro).

**Line 1834**, before `std::string model;`:

What the graph drives on the model (the Laser Musket's NiControllerManager sequences MusketFXOff, MusketFXLowPower, Mid and
High, and its core light): the sequences not inactive, with their time, and each light's dimmer.

**Line 1869**, before `g_thumbHoldsFire = g_hammerGun && s.reloadHammerThumbStill && s.reloadHammerThumbStillSeconds > 0;`:

[Reload] fHammerThumbStillSeconds: the gun's own WeaponFire, for the thumb. NGVR's count can miss the shot that lets the hammer
fall (the user's weapon test of 27 November: the Pipe Revolver read 0 loaded for its first three shots), and the game's fire
animation then thumbed the hammer back with no hand doing it.

**Line 1874**, before `if ((s.logGraphEvents || s.skipEquipAnimation || s.equipAnimationSpeed > 1.0f || g_holdShot || g_thumbHoldsFire || (g_hammerGun && (s.reloadLog || s.r`:

[Hands] fEquipAnimationSpeed reads the draw's events too, with the skip off.

**Line 1875**, after `if ((s.logGraphEvents || s.skipEquipAnimation || s.equipAnimationSpeed > 1.0f || g_holdShot || g_thumbHoldsFire || (g_hammerGun && (s.reloadLog || s.r`: [Debug] bLogGraphEvents; [Reload] bBoltHoldsShot

**Line 1882**, before `if (throwing::Active()) {`:

[Throw]: a throwable in the gun hand, the gun out of sight. The reload waits as it is, and leaves the off-hand's grip to the pin.

**Line 1904**, before `if (s.reloadLog && g_ammo) {`:

[Reload] bLog: a gun left to the game, its count and what's carried as the game changes them (the Flare Gun's capacity 0).

**Line 1918**, before `Xform gunFrame, left, right;`:

The gun or a hand is between frames: everything stays as it is until they're back.

**Line 1922**, before `const int gunSide = s.gunHand, offSide = 1 - gunSide;`:

left: the hand that takes magazines, the one that isn't the gun's; right: the gun's. Left-handed ([Hands] bLeftHanded) they change places.

**Line 1925**, before `if (float off[3]; !s.handsAtView && HeadsetRootOffPlayer(off)) {`:

Those have the camera root in them as the game left it, since this runs from the camera's update before the headset places it
(Camera.cpp AfterUpdate), and the arms and the gun are drawn from where the headset put it: measured 8.5 units apart in height
with the fake headset (ej2, ej3), and on the move the game's root trails the player. Only a magazine let go is drawn in the
world rather than on the gun or in the hand, so they go onto the headset's root here, as it sat off the player at the last update.
With [Physics] bHandsAtView, WorldHand and WorldWeapon have the shift in them already (hands::ViewShift).

**Line 1941**, after `g_ejectLive = true;`: OwnsEjectPress: from here a press of the eject button with nothing to activate ejects

**Line 1945**, before `const bool learning = hands::LearningByHand();`:

Adjusting its hold, it stays in the hand. Taught by hand ([Reload] bLearnByHand) it goes in and out of the gun as in play, so only
while it's in the hand: the grip has to be pressed again to take it out of the gun.

**Line 1953**, before `static bool s_offTriggerWas = false;`:

[Reload] bOffTriggerWorks: the off hand's trigger takes slides and bolts, and its grip only holds the gun and magazines.

**Line 1960**, before `const bool carried = hands::Carried();`:

[Hands] bOffHandCarries: while the other hand carries the gun, the gun's hand works the bolt with its grip, though not with a press
at the gun's grip, which takes the gun back.

**Line 1967**, before `const bool target = button && (actions::Flying() || (SomethingToActivate() && !(hands::PickFound() && hands::PickHand() != gunSide)));`:

[Activate] bEitherHand: what the off hand's line meets isn't the gun hand's to activate.
While a vertibird flies you it's the game's: Land, as in OwnsEjectPress.

**Line 1972**, before `m::Vec3 heldPoint = hands::Apply(left, { s.reloadPalm, 0, 0 });`:

Where things are.
The held magazine's top, which goes into the well: where it's drawn.

**Line 1976**, before `const bool collide = s.reloadCollide && parts.complete && !gunHidden && !g_nearEnough;`:

[Reload] sNearEnoughWeapons: not for a listed gun. The Heavy Incinerator's tank sits on the gun's right side, open above; held
against the gun from that side it was pushed 4.4 to 6.0 units off the well's line and not taken, as it's taken only by the
mouth, along the gun, and the user wanted it "accepted like the laser rifle, just from the side" (the weapon test of 27 November,
23:35:03 to 23:35:05).

**Line 2005**, before `s_well = collide && g_gun.phase == Phase::Held ? well::Remember(placed)`:

Held, as the collision left it; loose in the gun, as it sits there, so the hand that takes it takes it up the well.

**Line 2009**, before `const float insertUnits = (g_nearEnough ? std::max(s.reloadInsertCm, s.reloadNearEnoughCm) : s.reloadInsertCm) * kUnitsPerCm;`:

[Reload] fNearEnoughCm: a gun on sNearEnoughWeapons seats a magazine this near, fInsertCm if that's further. The 28 Nov weapon test
let the Minigun's 32 cm drum go at 13.1, 13.8 and 26.5 cm, seated at 10.8 under fInsertCm 11: "it needs to be FAR more forgiving".

**Line 2014**, before `const m::Vec3 gateWorld = hands::Apply(gunFrame, parts.gate);`:

bSingleRounds: the gate stands for the well, and the lever for the slide: taken at its middle, swung down by the hand going down.

**Line 2017**, before `float toNear = toWell;`:

[Reload] sGateNearGun: the round goes in near anywhere on the gun, its box from its meshes standing for the gate: the Broadsider's
barrel end was out of reach with the other hand on the grip, even with its place moved back (the user's weapon test, 23 Nov).

**Line 2029**, before `const bool handleGun = parts.handleKnown && !leverGun && !g_pump && !g_single;`:

[Reload] sBoltHandleShapes: a charging handle apart from the bolt is what the hand takes, where it is at rest; the bolt locked
back waits for it there.

**Line 2034**, before `const float pumpTravel = s.reloadPumpTravelCm * kUnitsPerCm;`:

bWorkPump: the forend's travel, which the off hand draws back with it.

**Line 2040**, before `m::Mat3 hmd;`:

The left controller from the headset, in centimetres.

**Line 2048**, before `if (g_crank) {`:

[Reload] sCrankWeapons, the Laser Musket's way: the left grip takes the crank near its pivot and the hand going round its axis turns
it, a whole turn a charge, from what's carried, up to the capacity. Nothing goes in or out, and the game's reload never runs.

**Line 2082**, before `if (count == 0 && g_crankLast > 0 && g_zeroed < kZeroedSeconds) {`:

Put away, it's emptied a frame or so before it's gone; a shot empties it too, all its charges at once. Waited out, it's a shot.

**Line 2094**, before `const m::Vec3 palm = hands::Apply(left, { s.reloadPalm, 0, 0 });`:

Round the crank on the gun, so the gun moving or turning doesn't turn it.

**Line 2123**, before `std::vector<std::string> events;`:

As the game's own reload: ReloadComplete with each charge the crank adds (its graph event after each turn, lmv1).

**Line 2140**, before `hands::FromHead toPivot;`:

Where the left controller would put the palm on the pivot, as the head has it: a fake hand's place for tests.

**Line 2152**, before `if (g_breech) {`:

[Reload] bBreeches, the user's NVVR way for revolvers: the eject button opens it and what's in it falls out; a load from over the
shoulder goes into the open cylinder; a flick of the muzzle up, or the button again, closes it. The trigger waits while it's open.

**Line 2183**, before `g_breechState.phase = keptFrom->breechPhase;`:

As it was put away: open, its load out or about to fall, the cases still in their chambers.

**Line 2192**, before `REX::INFO("reload: the game gave it {}, more than the {} it holds: {}", count, g_capacity, g_capacity);`:

A gun new to NGVR comes filled to the game's capacity: That Gun's 6 in its 5 chambers (sCapacities). The rest stay
carried: what's loaded is counted in the inventory too.

**Line 2211**, before `if (count == 0 && (g_breechLast > 1 || (g_breechLast > 0 && g_breechState.phase != BreechPhase::Closed)) && !newGun && g_zeroed < kZeroedSeconds) {`:

Put away, it's emptied a frame or so before it's gone. That isn't a shot: from more than one, or from any while it's open, which
can't fire (run ch9 put away the double-barrel open with one live shell). Shut with one, a shot can't be told from it.

**Line 2219**, before `if (g_hammerGun && count < g_said && g_breechState.phase == BreechPhase::Closed) {`:

bHammers: a shot, fewer loaded with it shut, lets the hammer fall. setCount's changes aren't shots: they set g_said too.

**Line 2232**, before `const m::Vec3 muzzle = m::Normalized(m::Mul(gunFrame.r, m::Vec3{ 0, 1, 0 }));`:

The muzzle's elevation, for the flick. The gun's frame has +y to the muzzle.

**Line 2236**, before `const ChamberSets sets = g_perChamber ? ChambersNow(count, g_loadedAtClose, parts.chambers) : ChamberSets{};`:

bBreechChambers: which chambers have a live round and which a spent case, and the one the next push fills.

**Line 2239**, before `const auto onOpenerAt = [&](const m::Vec3& a_on, float a_share) {`:

Where the load sits in the gun as it's open now, and where the hand holds one: by its middle, both. With chambers loaded one a
push, the hand holds the next one's shell by that shell's middle, and it goes in at that chamber.

**Line 2268**, before `g_fallChambers = sets.spent;`:

Only the spent cases come out, together; the live rounds stay in their chambers and in the count.

**Line 2274**, before `const int live = count;`:

A load of them all comes out whole, as the game's own reload has it, live rounds and all.

**Line 2324**, before `const Xform loadNow = loadAt(g_breechShare);`:

What was in it comes out once it's all the way open, back along the opener's own line (the barrels', tipped with them) and then
falling; shut first, it falls from there.

**Line 2341**, before `HammerFall fall;`:

[Reload] bHammers, the user's NVVR design (Cock in nvvr-hands/src/Magazine.cpp): after a shot the hammer's down and the trigger
only clicks; the left grip within fHammerReachCm of its pivot takes it, and drawn fHammerPullCm back or down, it's cocked. Not
while it's open. How far it falls is the game's own, once its fire animation has shown it; sHammerTurn until then.

**Line 2363**, before `{`:

[Reload] bHammerFallsOnFire: the gun's own WeaponFire lets the hammer fall when the count wasn't seen to drop with it within
0.3 s. In the user's weapon test of 27 November the Pipe Revolver read 0 loaded through its first three shots, so its
hammer stayed cocked by hand and the game's animation thumbed it back after each.

**Line 2382**, before `if (g_hammerThumbAsked.exchange(false) && s.reloadHammerFlick && g_breechState.phase == BreechPhase::Closed && ThumbHammer(g_hammer)) {`:

bHammerFlick: the gun hand's thumb (its grip and a flick back of its stick, Input.cpp) cocks it at once.

**Line 2411**, after `{`: The trigger while it's open, or the hammer's down: the game's own click for a gun with nothing to fire. Not the press that

**Line 2412**, before `static bool s_was = false, s_withheldWas = false;`:

fired the shot that let the hammer fall.

**Line 2423**, before `float ejector = 0;`:

A learned ejector pushes out and back as the load's thrown out, over fBreechEjectorSeconds: out in the first half, back in the second.

**Line 2450**, before `const ChamberSets inGun = ChambersNow(count, g_loadedAtClose, parts.chambers);`:

Each chamber: in place with a round or a case in it (the cases thrown out stay until they fall), the next in the hand.

**Line 2456**, before `out.chambersSpent = static_cast<std::uint8_t>(inGun.spent | (g_ejectPending || (g_fall.active && g_fallChamber < 0) ? g_fallChambers : 0));`:

Spent: the cases in the gun, and those thrown out, not a shell let go of from the hand.

**Line 2463**, before `const bool spent = out.magazine == Shown::kInPlace ? (g_breechState.phase == BreechPhase::Closed ? count == 0 : g_ejectPending && g_openedSpent)`:

A load of them all is spent shut with nothing left to fire, or opened with nothing live in it until it's thrown out.

**Line 2483**, before `hands::FromHead toPlace;`:

Where the left controller would put a held load on its place in the open gun, as the head has it: a fake hand's place for tests.

**Line 2487**, before `if (g_hammerGun) {`:

And where it would put the palm on the hammer.

**Line 2518**, before `if (count == 0 && g_gun.last > 1 && !newGun && g_zeroed < kZeroedSeconds) {`:

Putting a gun away empties it a frame or so before it's gone. That isn't a shot: the rules wait a moment, and if the gun goes, it's kept as it was.

**Line 2532**, before `const bool cocking = leverGun && (g_pump || s.reloadWorkLever);`:

[Reload] bWorkLever: each shot leaves the lever to be worked, by the wrist, not the left hand. bWorkPump: the pump, by the off hand.

**Line 2537**, before `bool latchShut = false, atLatch = false;`:

[Reload] sLatches: the off hand's grip near the latch's hinge takes it, and the hand going round the hinge's axis turns it, from shut
to its open, and back; let go, it stays. With it short of fLatchOpenShare open the magazine doesn't come out or go in. The user's
weapon test of 27 November: "It would be nice if the player had to move the 'latch' out of the way of the fusion core slot when
reloading. Same goes for the baseball gun".

**Line 2547**, before `Xform turned = parts.latchOn;`:

From the hinge along the handle to its far end, turned as it's drawn: the grip's nearest point on that.

**Line 2589**, before `static float s_latchClock = 0;`:

Where the left controller would put the palm on the hinge, as the head has it: a fake hand's place for tests.

**Line 2604**, before `if (Eject(g_tap, button, target, dt, s.reloadTapSeconds) && g_coverOnEject && g_coverSeen) {`:

The eject button does nothing on these, but open and shut a cover ([Reload] bCoverOnEject).

**Line 2611**, before `if (g_coverOnEject && g_coverSeen && g_coverOpen && s.reloadCoverFlickShuts && s.reloadFlickDegrees > 0) {`:

[Reload] bCoverFlickShuts: an open cover shuts with a flick of the muzzle up too, as a breech does (fFlickDegrees within
fFlickSeconds). "It should close with an upwards wrist flick" (the user's weapon test of 28 November, the Railway Rifle).

**Line 2635**, before `static bool s_heldSaid = false;`:

A queued mod (bQueuedModsWait) to be made with the magazine out: the take waits for it.

**Line 2642**, before `if (latchShut && (in.eject || in.ejectHeld)) {`:

sLatches: with the latch shut the magazine stays in.

**Line 2652**, before `const bool boltShut = s.reloadTakeWithBoltOpen && g_boltFed && !g_bolt.back;`:

bTakeWithBoltOpen: a bolt-fed gun's round goes in only through the open bolt, so none is taken while it's shut.

**Line 2655**, before `{`:

[Reload] bBoltShutCue: the grip pressed over the shoulder then, with room in the gun, is answered: a long pulse in that hand and a
line in the log. In the user's weapon test of 27 November (the Pipe Bolt-Action, 23:39:44 to 23:39:54) the bolt was worked, let go
shut, and the grip pressed over the shoulder again and again, each refused with nothing to say so: "Nothing comes from over my
shoulder".

**Line 2669**, before `{`:

[Reload] bMagazineInCue: on a magazine gun, the grip over the shoulder with the magazine still in is answered the same way. The
user's play test of 2 December (the Remington Model 700, 18:29:20 to 18:29:39): eleven presses there, nine with the bolt left
open, the empty magazine never ejected, each refused (Phase::In) with nothing to say so.

**Line 2682**, before `in.atWell = g_single ? toNear <= (g_gateCm > 0 ? g_gateCm : s.reloadGateCm) * kUnitsPerCm && (!g_boltFed || g_bolt.back) && (!g_coverOnEject || !g_cov`:

bCollide: only up the well, and nearly home. Otherwise near enough is in.
sBoltFedWeapons: the way in is open only with the bolt back.

**Line 2686**, before `{`:

sLatches: a magazine that would have gone in but for the shut latch is answered, once a time it's there.

**Line 2717**, before `if (g_gameCount && (step.eject || step.loose)) g_gameKept = count;`:

sGameCountWeapons: the count the core had as it came out is kept, and as one's seated it's given back and the game's own reload
(PlayerCharacter::ReloadWeapon, ID 2232907) loads the fullest core it carries, as its reload would: what the item's charge says.

**Line 2738**, before `KeptGun sent;`:

As it was before its queued mod was made (QueueGunMod), whatever its ammo now; else as it was put away, in the same ammo.

**Line 2757**, before `if (wasSent) g_gun.gripWas = false;`:

A grip held through the change, the take at the shoulder that waited for it (QueuedModHoldsTake), takes on the next frame:
a new gun's first frame counts a grip already held as no press.

**Line 2768**, before `const auto carriedNow = [&] { return g_ammo ? static_cast<int>(player->GetInventoryObjectCount(g_ammo)) : 0; };`:

bLoseDropped: the rounds of a magazine out of the gun, out of the inventory and back.

**Line 2779**, before `const float ejectSpeed = s.reloadEjectSpeed * 100.0f * kUnitsPerCm;`:

The magazine leaves the gun, or the hand. Out of the gun it slides out along the well first (fEjectSpeed), with the gun.

**Line 2837**, before `const shape::Box* const dropBox = s.reloadDropLands && !g_single && !g_ammoModel && parts.geometry && !parts.geometry->magazine.Empty()`:

[Reload] bDropLands: a magazine with a measured box (not a round, nor an ammo model) stops on what's under it and tips flat.

**Line 2873**, before `const bool wanted = !cocking && !bolting && SlideWanted(g_gun);`:

The slide; a lever action's lever, swung down by the left hand, unless the wrist works it (bWorkLever).

**Line 2876**, before `if (worksPressed) { g_gripAge = 0; g_gripFromHeld = g_gun.phase == Phase::Held || (!s.reloadOffTriggerWorks && step.take); }`:

A grip pressed a moment before the hand reaches the slide still takes it, within the grace.

**Line 2882**, before `const SlideStep slid = StepSlide(g_slide, tryTake, works, atSlide, wanted, g_slideGrabAt - handOnGun, travel, g_gun.locked && !g_single && !handleGun,`:

A lever isn't held open by the last shot as a slide is: it hangs shut until it's worked.
A charging handle starts forward though the bolt's locked: its pull is the handle's, from its rest.

**Line 2897**, before `float wrist = 0, pumpBack = 0;`:

[Reload] bWorkLever, the user's NVVR design: both hands on the gun, the gun hand's wrist turned down fLeverWristDegrees and back up
works the lever, after each shot and to bring up rounds fed into an empty gun. Until it's worked the trigger doesn't reach the game.
[Reload] bWorkPump: the same stroke from the off hand drawn back fPumpTravelCm towards the gun hand and pushed home.

**Line 2902**, before `const auto pumpSound = [&](std::size_t a_which, std::uint32_t a_otherwise) {`:

The pump gun's own sounds (sPumpHeldSounds) as its graph has played them: back, then forward, by name as the graph's SoundPlay
names them (BSAudioManager::GetSoundHandleByName; the forms keep no editor ids to look up). Until it has, sGunSounds' or sSounds'.

**Line 2948**, before `BoltMotion motion{ s.reloadBoltLiftDegrees, s.reloadBoltTravelCm * kUnitsPerCm };`:

[Reload] bWorkBolt, the user's NVVR design: the left grip at the bolt takes it; turned up about the barrel's line, drawn back, pushed
home and turned down, it's worked. How far it turns and comes back is the game's own, once its animation has shown this gun's.

**Line 2966**, before `const Xform& boltHand = carried ? right : left;`:

The hand that works it: the one that isn't the gun's, or the gun's while the other carries the gun.

**Line 2972**, before `const m::Vec3 off = m::Sub(boltHandInGun, parts.bolt.t);`:

The hand about the bolt's line, in the gun's axes: its angle up from the side it took hold on, and how far back it is.

**Line 2977**, before `if (g_bolt.lift < 0.1f * std::fabs(motion.lift)) s_side = off.x >= 0 ? 1.0f : -1.0f;`:

The handle's side, from a hand that takes it shut; a bolt left turned up keeps the side it was turned from.

**Line 2987**, before `const m::Vec3 grabOnGun = s.reloadBoltGrabAtHandle && parts.boltHandleKnown`:

Within reach of the bolt where it is now, drawn back or not.
[Reload] bBoltGrabAtHandle: at its handle's knob, turned and drawn back as the bolt's drawn; else at its origin.

**Line 3027**, after `{`: The trigger pulled before the lever's worked: the game's own click for a gun with nothing to fire.

**Line 3038**, before `if (g_gun.phase == Phase::Held && s.reloadGuideCm > 0) {`:

A guide for finding the well: ticks in the hand, quicker as it nears.

**Line 3044**, before `Wanted out;`:

What's drawn where.

**Line 3063**, before `out.lever = cocking ? g_lever.share : travel > 0 ? std::clamp(g_slide.pull / travel, 0.0f, 1.0f) : 0;`:

The bolt goes back with the lever, as far as a slide would.

**Line 3069**, before `out.pull = g_lever.share * pumpTravel;`:

bWorkPump: the forend (the bolt node) back as far as the hand's drawn it, and no lever, nor the gun hand going with it.

**Line 3082**, before `out.fallingOnGun = true;`:

Still in the well: on the gun, so it goes with it as it's drawn.

**Line 3094**, before `const int spareFrom = g_gun.chambered ? 1 : 0;`:

Whose grip it is. Something already in the hand stays there. A bolt the gun's hand works while the other carries the gun
([Hands] bOffHandCarries) is that hand's, not this one's.

**Line 3097**, before `const bool onTrigger = s.reloadOffTriggerWorks;`:

bOffTriggerWorks: the slide and bolt are the trigger's, from a press made at them, till it's let go; the grip's left to hold the gun.

**Line 3129**, before `const m::Vec3 on = hands::Apply(hands::Inverse(gunFrame), heldPoint);`:

The held round's place on the gun, against the gate's: for a test's left hand to bring it there.

**Line 3133**, before `static int s_fakeSaid = 0;`:

Where the left controller would put the palm on the gate and on the bolt, as the head has them: a fake hand's place for tests.

**Line 3137**, before `const m::Vec3 boltHere = g_pump ? hands::Apply(gunFrame, parts.leverGrab) : boltWorld.t;`:

A pump gun's forend (bWorkPump) for its bolt: the bolt node's middle.

**Line 3145**, before `static int s_handleSaid = 0;`:

[Reload] sBoltHandleShapes: where the left controller would put the palm on the charging handle, for tests.

**Line 3150**, before `static int s_magazineSaid = 0;`:

A held magazine: where the left controller would have it seated, and lined up on the well's line its whole length below
(the mouth bWellMouthAtParts doesn't use), as the head has them. For a test's left hand.

**Line 3163**, before `if (bolting && carried && s_fakeSaid % 4 == 1) {`:

[Hands] bOffHandCarries: the same for the gun's controller, while the other hand carries the gun.

**Line 3177**, before `if (collide && g_gun.phase == Phase::Held && g_cell && parts.complete && parts.geometry && !parts.geometry->magazine.Empty()) {`:

bCellAnyRoll: a round cell's length against its length seated. Under 20 degrees or so, only its roll keeps it out of the
well, which bCellAnyRoll takes away: for a test's hand to turn it about its length only.

**Line 3200**, before `struct BoltCompanion { RE::NiPointer<RE::NiAVObject> node; RE::NiTransform rest; Xform onGun; bool handle = false; bool moved = false; };`:

[Reload] iBoltCompanions: the gun's other parts that go back with the bolt, each with its rest and its place on the gun.

**Line 3204**, before `struct MagazineCopy { RE::NiPointer<RE::NiAVObject> node; float scale = 1; };`:

[Reload] bHideMagazineCopies: copies of the magazine where it sits, hidden while it's out, each with the scale it had.

**Line 3229**, before `static bool s_breech = false, s_breechMoved = false;`:

bBreeches: the opener, the shapes on it that turn with it, and the load's, each on the load's frame (the opener's, from its middle)

**Line 3236**, before `static RE::NiAVObject* s_hammer = nullptr;`:

bHammers: the hammer's node and its rest, cocked; what this last wrote to it; and the game's fall watched after each shot, its widest.

**Line 3251**, before `struct Watched`:

bLearnBreeches: the gun's plugin|id and name, and each node under it as the game's reload moves it, from the reload's start.

**Line 3271**, before `if (s_cover && s_coverShare > 0 && s_held) s_cover->local = s_coverRest;`:

sCovers: a cover left open is shut on the gun it's on, which s_held still keeps, so a model drawn again doesn't measure its
open turn as its rest.

**Line 3322**, before `if (s_frames > 0) {`:

Measured at rest: not while the gun's being drawn or put away, nor while an animation moves WeaponMagazine. Equipped again from the
console with the weapon out, the double-barrel was measured 0.08 s in, its barrels at (-5.7 4.5 3.0) on the gun and its shells on
one spot (runs ch9, ch10), as the .44's equip animation has its crane (rm3), with the weapon state drawn all along. The frames
count again from when the state's settled and that node has stopped. With bHammers, a listed gun's hammer node too: its rest is taken then,
and the .44's was still a degree short of it at the end of the equip animation (run cm2).

**Line 3334**, before `if (s.reloadMeasureAfterDraw && aimblock::Drawing()) moving = true;`:

[Reload] bMeasureAfterDraw: nor inside a draw, BeginWeaponDraw till initiateStart. With [Hands] bSkipEquipAnimation the weapon
state is drawn at once while the draw's animation plays on, and Combined Arms' AUG's starts with WeaponMagazine 115 units
below the gun, held there long enough to be measured: its well was there, and no magazine seated (the user's weapon test of
10 December, 11:38: "mag won't seat in well"; tre7 measured 0.05 s into the draw; up to 8 December, before the skip, its well
was at (0 4.2 -4.5), as the tree has it once the draw's done).

**Line 3340**, before `auto* const ui = RE::UI::GetSingleton();`:

Equipped in the Pip-Boy, the game's paused and the equip animation waits for it to close, so WeaponMagazine holds still in
the equip pose: every gun's cell and gate were measured at (-5.7 4.5 3.0) and missed (the user's play test, 2026-11-09).
Nothing counts as still till the game runs.

**Line 3347**, before `const auto* const gunForm = player ? EquippedGun(player).form : nullptr;`:

Only a gun on sHammerWeapons: WeaponExtra1 is any gun's spare node, and one that moves all the time would never be measured.

**Line 3351**, before `static int s_gateFrames = 0;`:

[Reload] bWatchAmmoGate: a gun on sAmmoModelWeapons waits till its gate node is still too. The Harpoon Gun's WeaponExtra1, where
the harpoon sits, slides 33 units along the gun over 0.17 s after its model's put on with the weapon drawn, and was measured part
way (wth5; the user's weapon test, 2026-11-22 23:41:11). For kGateWaitFrames at most, so a gate an animation keeps moving is
measured anyway.

**Line 3381**, before `if (s.reloadLog && !s.reloadLogGunNode.empty()) {`:

[Reload] sLogGunNode with bLog: that node of the gun, each time it moves (the Acid Soaker's LowerBone, its jar's level, for sGraphEvents).

**Line 3402**, before `if (s.reloadMagazineOnPlug && magazine && plug && !Holds(magazine, plug) && !HoldsShapes(magazine) && HoldsShapes(plug)) {`:

[Reload] bMagazineOnPlug: the magazine mod hung on P-Mag away from a WeaponMagazine with nothing to see, as on the Pipe guns (P-Mag
on WeaponExtra3, run pp1 and magpose's pmag-facts.txt): P-Mag is what's moved. The Gauss, with its own magazine under
WeaponMagazine, and the Harpoon Gun, with no WeaponMagazine, stay as they were.

**Line 3410**, before `if (s.reloadBoltByShapeName && bolt && !HoldsShapes(bolt))`:

[Reload] bBoltByShapeName: nothing to see under WeaponBolt, and a node of the gun's whose shapes are all named as a bolt's: that
node is the bolt worked and locked back. Weaponsmith Extended 2's All American hangs its 'TGunBolt:0' and 'M4Bolt' on
WeaponExtra2 and leaves WeaponBolt empty (kam3), the Survivalist's Rifle too (bze1); with this both show their side handles
locked back after the last shot (bze1, bze2). Before, the lock moved nothing to see (the weapon test of 8 December, 18:45: "if you
work it, it acts properly, it's just visual").

**Line 3421**, before `CellEntry cellEntry;`:

[Reload] sCellWeapons: a gun listed with its cell's shape under WeaponMagazine has that shape moved as its magazine. The rest of
WeaponMagazine stays: the Gatling Laser's arms and claws. A gun with no WeaponBolt (the Plasma) has no slide to work, nor needs one.

**Line 3453**, before `bool ammoListed = false;`:

[Reload] sAmmoModelWeapons wins over a magazine: the Broadsider with its Multi Shot Canister has all three nodes, but what
they'd move as its magazine is the barrels (run bdr5).

**Line 3462**, before `bool withoutPlug = false;`:

[Reload] sMagazineWithoutPlug: a gun listed has WeaponMagazine taken out as its magazine with no P-Mag, as some mods' pistols
and rifles with a box magazine have none (Weaponsmith Extended 2's Glock 20 and FN Five-seveN; the 2026-11-29 sweep, wsw).

**Line 3488**, before `if (s.reloadBoltCompanions > 0) {`:

[Reload] iBoltCompanions: what else goes back with the bolt (Weaponsmith Extended 2's Patriot: its WeaponBolt is the charging
handle, and M4Bolt on WeaponExtra2 stayed shut on the lock, the weapon test of 10 December, 11:36: "no"; the FAL's left handle
on WeaponExtra3 stayed put, 11:46-11:52).

**Line 3495**, before `bool handle = !s.reloadBoltHandleShapes.empty();`:

[Reload] sBoltHandleShapes: a charging handle, every shape of it so named, which doesn't ride with the bolt (the
FAL's left handle, the user's answer of 10 December: the real way). Reached for where it is at rest.

**Line 3524**, before `if (s.reloadSlideOffShapes > 0) {`:

[Reload] fSlideOffShapesUnits: a slide whose node's origin is that far off its shapes is reached for at their box's middle.
Weaponsmith Extended 2's Survivalist's Rifle has its bolt on WeaponExtra2 (bBoltByShapeName), whose origin is 16.1 units off
its shapes' box, 8 under the gun: "it's visually right, but the place where I have to put my hand is below where it is
visually" (the user's weapon test of 10 December, 11:40). Reached for at (-0.8 22.1 4.7) on the gun since (svx1).

**Line 3542**, before `s_length = parts.length = magazine->worldBound.fRadius > 1 ? magazine->worldBound.fRadius : 8.0f;`:

Its bound is a sphere on its origin, its top, so the radius is about its length: 8 units on the 10mm (run mg2).

**Line 3544**, before `std::vector<RE::NiAVObject*> copies;`:

Measured for bLog too, so the log can say whether the capsules let it into the gun.
[Reload] bHideMagazineCopies: a second magazine where the magazine sits, which the game's own reload swaps in.

**Line 3563**, before `parts.heldAt = parts.geometry && !parts.geometry->magazine.Empty()`:

fHeldAtMiddleUnits: an origin well outside the magazine's box (Combined Arms' AUG's, 15.6 units in front of it) is no place
to hold it, turn it about or run it up the well from. Its box's middle stands in: the frame the reload keeps for it moves
there and its box with it, and the node is put back by as much where it's drawn (PoseParts).

**Line 3580**, before `if (cell && cellEntry.way) parts.ownDown = cellEntry.down;`:

bMagazineOnPlug: P-Mag's magazine may load from the side, as the Pipe's does: it runs out to its box's farthest face. Any other
magazine runs down -z, as every gun's proven so far does.
sCellWeapons: a cell runs out the way listed, or to its box's farthest face as P-Mag's does.

**Line 3586**, before `else if (magazine != plug && !cell && !s.reloadMagazineWays.empty()) {`:

sMagazineWays: WeaponMagazine itself in another way, as listed. The Assault Rifle's goes in from its left: its standard
magazine's box reaches 13.2 units out along its -x and 1.1 down its -z, and in up -z it slid up into the gun from below
(the user's weapon test, 2026-11-22 23:06 and 23:07, the drum and the quick eject magazine: "it slides up rather than
clicks in horizontally").
An entry may name a magazine mod as well as a gun, and the mod's comes first: Combined Arms' M249 takes its box magazines and
drum in from its left, 36 degrees below level, and its belt boxes from below (the user's weapon test of 8 December, 15:28:55,
the drum: "should go in at 45 degrees, not straight from below").

**Line 3622**, before `std::string key;`:

The [Reload] lists of guns name them plugin|id: the gun in the hand's. Only for a gun without a magazine.

**Line 3640**, before `const bool learned = !parts.complete && !ammoListed && LearnedBreech(key, record);`:

On sAmmoModelWeapons, a learned sBreech is left aside here as in Discover: the gun's loaded a round at a time (prt1, prt2).

**Line 3643**, before `const RE::BSFixedString openerName{ learned ? record.opener.c_str() : s.reloadBreechOpenerNode.c_str() };`:

A learned sBreech, or sBreechWeapons, found with bBreeches off too, so Discover can say why it's the game's reload: the opener
by name, and on it the load: the record's shapes by name, or sBreechWeapons' by parts of their names. The rest turn with it.

**Line 3656**, before `for (auto& r : s_loadShapes) {`:

A load the gun keeps hidden by scale, as it might a speedloader it shows only in its own reload, is held and falls at full size.

**Line 3667**, before `s_ejectorPush = {};`:

A learned ejector: the shapes turning with the opener that are under it, pushed along record.push (on the opener's frame).

**Line 3680**, before `if (s.reloadHammers && OnKeys(s.reloadHammerWeapons, key)) {`:

bHammers: a gun on sHammerWeapons, its hammer: sHammerNode, or the node holding a shape with "Hammer" in its name. As it
sits now, at rest, it's cocked (runs cm1, cm2).

**Line 3719**, before `shape::Box box;`:

Held, and found in the gun, by its middle; and in chambers, by where each shape's box is on the opener.

**Line 3733**, before `std::vector<int> chamber = ChambersOf(boxes, s.reloadBreechChamberGap);`:

Chambers in the order of their shapes' names (ShotgunShellL before ShotgunShellR), as NVVR orders them by number.

**Line 3779**, before `if (!parts.complete && !parts.breech && s.reloadWorkPump && s.twoHand && !ammoListed && OnKeys(s.reloadPumpWeapons, key)) {`:

[Reload] bWorkPump: a gun on sPumpWeapons, its gate (sPumpGateNode), the round its own reload shows (sPumpRoundNode) and its bolt,
which carries the forend: the SPAS-12's Pump_Mesh and the China Lake's and Holorifle's pump are on WeaponBolt, which the game's
own pump draws 5.87 and 6.68 units straight back (pmp0, pmp3, pmp4). No lever: the off hand draws the forend.

**Line 3795**, before `s_roundShapes.clear();`:

The round in the hand by its shapes' middle, as a bolt-fed gun's: the SPAS-12's shell is under WeaponMagazineChild1, 18
units back from WeaponMagazine's origin; the China Lake's grenade and the Holorifle's cell are straight under it.

**Line 3821**, before `if (!parts.complete && !parts.single && !parts.breech && s.reloadSingleRounds && !ammoListed) {`:

sAmmoModelWeapons wins over a lever gun's parts too: the Salvaged Assaultron Head has nodes by those names (run cse3).

**Line 3823**, before `const RE::BSFixedString gateName{ s.reloadGateNode.c_str() }, leverName{ s.reloadLeverNode.c_str() }, roundName{ s.reloadRoundNode.c_str() };`:

A gun loaded a round at a time: its gate, its lever and the round its own reload shows, by name, and its bolt.

**Line 3855**, before `const RE::BSFixedString gateName{ s.reloadBoltFedGateNode.c_str() }, roundName{ s.reloadRoundNode.c_str() };`:

sBoltFedWeapons: loaded through the open bolt, no lever: where the round goes in, the round its own reload shows, the bolt.

**Line 3865**, before `s_round = round;`:

The round in the hand is the cartridge the gun shows in its chamber: every shape under the gate, its case and its bullet
(the Pipe Bolt-Action's PipeRifleCasing:0 and, under WeaponMagazineChild1, PipeRifleBullet:0). The bullet alone is 1.8 units
long and sat inside the palm, out of sight (runs br6 to br9; drawn six times its size in bs1, it was in the palm). The shapes
are moved, not their nodes: the game puts WeaponMagazineChild1 back at its rest every frame before this draws (br5), and
the shapes it leaves alone, as it does the bolt.

**Line 3877**, before `shape::Box all;`:

Held by its middle: the gate's origin is the case's mouth (the case runs 3.66 units back from it, the bullet 0.9 ahead,
run bc1), so the round sat mostly back inside the hand.

**Line 3903**, before `std::string ammoGate;`:

[Reload] sAmmoModelWeapons: what's loaded isn't in the gun's model, so the round in the hand is the ammo's own (its MODL), loaded
once and copied onto the gate, where it sits when it goes in. There's no lever: each round is ready as it goes in. The bolt, if
there is one, stays as it is.

**Line 3910**, before `bool ammoAny = false;`:

[Reload] bHandReloadAll: a gun on no list that lacks what a reload by hand needs is loaded as an "all" entry is, at the first of
sHandReloadAllGates it has, its ammo's model taken anywhere near the gun (as sGateNearGun). The user's play test of 4 December:
"Everything that can use a hand reload, should"; five guns in the play logs had the game's reload.
Never a gun on sCrankWeapons, read below: from 4 to 14 December this took the Laser Musket, whose crank then did nothing.

**Line 3943**, before `auto* const holder = a_held->IsNode();`:

Hung on the gun's root, at the gate: the game hides the gate's own node once it's fired (the Fat Man's
WeaponMagazineChild2), and a child of a hidden node isn't drawn (the user, 2026-11-09: the Fat Man's hand empty, run fm3).

**Line 3959**, before `auto* const copy = ammoFromGun ? static_cast<RE::NiAVObject*>(gate->Clone()) : loaded ? static_cast<RE::NiAVObject*>(loaded->Clone()) : nullptr;`:

The model database keeps the one it loaded for everyone: the round is a copy of it. With "gun", a copy of the gate
and what it holds: the Fat Man's WeaponMagazineChild2 has the MIRV's pack of nukes in it, where its ammo's model is
one mini nuke (the user's play test, 2026-11-11; run mv1's tree).

**Line 3963**, before `m::Vec3 middle{};`:

With "gun", the copy's origin is the gate's, its shapes off it along the gun: the MIRV's pack 9 to 39 units ahead (mvg5),
where an ammo's model has its origin in its middle. A round's held by its origin (HeldRound), so the pack in the hand
was out past the fingers and not seen in mvg5's still, the hand empty. Its children move so the middle of its shapes is
its origin, and the copy moves back by as much, so on the gun it's where it was (mvg6: the pack in the hand).

**Line 3983**, before `copy->local = {};`:

CommonLibF4's NiMatrix3 starts all zeros: {} alone made the round a point, measured (0 0 0) and drawn in the hand
as nothing (the user's play test, 2026-11-09: the Broadsider's hand empty; run bsr5's rows all 0).

**Line 3990**, before `int bodies = 0;`:

Without its collision: the round in the hand is only drawn, and the Fat Man's nuke has a body (run fm8).

**Line 4027**, before `const bool roundCulled = round->GetAppCulled();`:

Measured shown: MeasureMagazine skips what's culled, and the round's culled till it's held, so it measured (0 0 0).

**Line 4036**, before `if (m::Vec3 shift; GateShiftOf(s.reloadGateShifts, key, shift)) {`:

[Reload] sGateShifts: where the round goes in, away from where it sits: the Broadsider's ball sits inside the barrel,
and the user's had to be pushed through the gun to reach it; the Harpoon's goes in where the game's own reload brings it.

**Line 4045**, before `s_cover = nullptr;`:

[Reload] sCovers: a cover by its node's name, opened about its own origin and the axis listed while the magazine's out.

**Line 4049**, after `std::string coverKey = key;`: key is only a gun's without a magazine; a cover is on one with

**Line 4064**, before `if (CoverEntry latchEntry; !s_cover && CoverOf(s.reloadLatches, coverKey, latchEntry)) {`:

[Reload] sLatches: a cover the off hand moves, found as sCovers' are; its place on the gun for the hand.

**Line 4075**, before `if (latch->worldBound.fRadius > 0) {`:

The handle's length: its bound's centre in its own axes, and as far again from the hinge. The 28 Nov weapon test's
grip on the Gatling Laser's handle was 17.4 cm from the hinge.

**Line 4092**, before `s_crank = nullptr;`:

[Reload] sCrankWeapons: the crank by its node's name, turned about its own origin and the axis listed.

**Line 4109**, before `if (s.reloadBoltGrabAtHandle && ((parts.complete && !parts.cell) || parts.boltFed) && s_bolt && s_bolt != s_magazine) {`:

[Reload] bBoltGrabAtHandle: the bolt's handle, where the grip takes it.

**Line 4126**, before `if (const std::uint32_t ask = g_learnAsk; ask != s_learnAsk) {`:

bLearnBreeches: the game's own reload of this gun has begun (g_learnAsk). Every node under it is watched for fLearnSeconds against
where it was then, and what turned and what travelled out and back (LearnBreech) is kept as its sBreech. Then the gun is found
again, as if just drawn, so the breech is used from now on.

**Line 4184**, before `int said = 0;`:

Watched only: each node that turned 5 degrees or moved 0.2 units, the axis of its widest turn in its own frame and where
it went then, on its parent.

**Line 4216**, before `int said = 0;`:

What moved, for a gun that didn't learn and for anyone checking one that did.

**Line 4259**, before `const auto DrawBolt = [&](const Wanted& wanted, const Xform& gun, RE::NiUpdateData& data) {`:

The bolt where Update says, turned as bWorkBolt has it; and what the game's own animation does to it, learned. Both paths.

**Line 4261**, before `static RE::NiTransform s_boltWritten;`:

bWorkBolt: the game's own fire animation still turns the bolt and draws it back after each shot. What it has written since this drew
the bolt last is how far this gun's bolt goes: the turn about the barrel's line (+y) against its rest, signed, and how far back.

**Line 4265**, before `static std::uint32_t s_boltShotsSeen = 0, s_boltShotsFor = 0;`:

[Reload] fBoltLearnSeconds: only for a while after a shot. The game writes it at other times too: closing the Pip-Boy or taking a
Stealth Boy put the Hunting Rifle's bolt in a pose read as -180 degrees and 17.7 cm (the user's play test, 2026-11-16; sbw1).

**Line 4293**, before `const auto restCompanions = [&] {`:

[Reload] iBoltCompanions: put back at their rests, or carried as the bolt is (its move on the gun, about its own origin).

**Line 4303**, before `const auto carry = [&](BoltCompanion& c, const Xform* a_target) {`:

One companion carried by a move of the bolt on the gun (target against its rest), or put back with no move.

**Line 4325**, before `const bool ride = s.reloadBoltCompanions >= 2 || (s.reloadBoltCompanions == 1 && (wanted.byHand || wanted.slideHeld));`:

[Reload] iBoltCompanions: the bolt's companions as it moves (1: only in the hand); a charging handle (sBoltHandleShapes)
as far back as its own pull, which a locked bolt doesn't have.

**Line 4338**, before `if (!wanted.byHand && s.reloadLog && !s_lockSaid) {`:

bLog: the slide held back for the lock, once as it starts, with what's drawn under the bolt's node and how far it went.

**Line 4359**, after `const m::Vec3 palm = hands::Apply(hands::Inverse(hands::Compose(gun, target)), hands::Apply(a_leftHand, { s.reloadPalm, 0, 0 }));`: bHandOnBolt keeps it still

**Line 4366**, before `if (s_cover && s_cover->parent) {`:

[Reload] sCovers: the cover drawn open while the magazine's out of the gun (held, falling or gone), shut as it's seated, each over
fCoverSeconds. The Alien Blaster's side cover swings out on its hinge as the game's reload opens it, so the cell isn't drawn
through it (the user's weapon test, 23 Nov).

**Line 4373**, before `if (wanted.serial == s_serial && wanted.latchOn) {`:

sLatches: where the off hand has it, every frame it's off its rest.

**Line 4400**, before `const Xform onGun = hands::Compose(hands::Inverse(hands::ToXform(s_cover->parent->world)), hands::ToXform(s_cover->world));`:

Where a point a little behind the hinge (the Alien Blaster's cover's middle in its rest is 1.8 behind it) is drawn on the gun.

**Line 4408**, before `if (s_crank) {`:

sCrankWeapons: the crank drawn as far round as the hand's turned it, every frame, so the game's own turning of it doesn't show.

**Line 4428**, before `if (s_hammer && s_hammer->parent) {`:

bHammers: the hammer as the game thread has it, drawn every frame while it's cocked by hand, over the game's own thumbing of it.
And how far the game's fire animation drops it: its widest turn from rest in the second after each shot, read in a frame the game
wrote it (it differs from what this wrote last), as bWorkBolt learns the bolt's. Given to the game thread as that second ends.

**Line 4460**, before `g_spurOnGun = hands::Apply(chainOf(s_hammer), s_hammerSpur.at);`:

On the gun's node, from the locals just written: the nodes' worlds are the game's last pose of the gun, not where
NGVR draws it (the thumb's tip was 58 units from a spur placed by them, trx1).

**Line 4485**, before `const Xform turn = TurnOf(wanted.breechAxis, wanted.breech, wanted.breechShift);`:

The shapes are moved, not the opener: the game may put its animated nodes back after this, as it did the Pipe Bolt-Action's
round (br5), and it leaves shapes alone. Each turns about the opener's origin, from where the nodes between have it now (the
cylinder turns a chamber a shot).

**Line 4489**, before `Xform push;`:

A learned ejector's shapes are pushed along the crane before it's turned, so a cylinder turned by a shot doesn't change the push.

**Line 4500**, before `Xform heldWhere, fallWhere;`:

Each of the load's shapes by its chamber: in the hand (by the load's middle, or by its own chamber's), falling, in place turned
with the opener, or hidden.

**Line 4530**, after `{`: The ejector as drawn, on the opener, as its push passes half way out and as it's back.

**Line 4545**, before `const auto& r = s_openerShapes.front();`:

As the node log has the game's own: the turn's rows, of the first shape turning with the opener, against the opener.

**Line 4565**, before `if (s_boltGate && !s_lever && s_boltGate->parent && HoldingShotCycle() && std::memcmp(&s_boltGate->local, &s_boltGateRest, sizeof s_boltGateRest) != 0`:

[Reload] bBoltHoldsShot: the game's bolt cycle after a shot throws the cartridge shown at the gate (sBoltFedGateNode) out of the
gun and back by moving the gate node: the Pipe Bolt-Action's WPNBoltChargeReady and Sighted take WeaponMagazine 41 units out at
1.27 s and back by their end, 2.7 s. Held, it stays at its rest through the cycle; the hand drawing the bolt back throws the
case (EjectCasing). Before the round's shapes are drawn, which are placed through the gate's frame.

**Line 4574**, before `if (s_ammoModel) s_round->SetAppCulled(wanted.magazine != Shown::kHeld && wanted.magazine != Shown::kFalling);`:

The round: where the gun's own reload keeps it, in the hand, or falling in the world.

**Line 4576**, before `if (s_ammoModel && s_gate && wanted.serial) {`:

bShowGunRound: the game hides the gate as the gun fires and shows it in its own reload only. A round in by hand shows it.

**Line 4587**, before `if (s_ammoModel && s_gate && wanted.serial && s.reloadHideEmptyGate) {`:

[Reload] bHideEmptyGate: the game shows the gate (the round in the gun) till its own reload, unless the gun's fire hides it as the
Fat Man's does. The Kids Rocket Launcher's doesn't: it still had its rocket in after the shot (the user's play test of 4 December).
Hidden while the gun's empty; shown again as a round goes in, if hidden here.

**Line 4603**, before `if (s_pump && wanted.magazine == Shown::kHeld && s_round->GetAppCulled()) {`:

bWorkPump: the round in the hand is shown though the game has it hidden: 1.2 to 1.3 s after each shot the China Lake's and
Holorifle's graph culls WeaponMagazine for 0.4 s (CullBone, UncullBone), and a round taken then was nothing in the hand (pne1,
pnf1, png1). Left shown after: the game's UncullBone comes at the end anyway, whether or not the round goes in.

**Line 4658**, before `if (!s_lever && !s_pump) {`:

sBoltFedWeapons: no lever; the bolt as a bolt action's. A pump gun (bWorkPump) has none either: its bolt, the forend, comes
straight back as the lever gun's does.

**Line 4664**, before `if (s_lever && (wanted.lever > 0 || wanted.byHand)) {`:

The lever turned down about its origin, the rear going down; the bolt back with it.

**Line 4689**, before `if (s_pump && s.reloadLog) {`:

bLog: a pump gun as drawn, twice a second: its forend's place on the gun against its rest, and the round in the hand and what
above it is hidden (the game culls WeaponMagazine as it fires).

**Line 4699**, before `RE::NiAVObject* const shown = s_roundShapes.empty() ? s_round : s_roundShapes.front().node;`:

The round's middle as drawn: its first shape's box, in that shape's frame, carried by the shape's world.

**Line 4720**, before `if (!s_magazineCopies.empty()) {`:

[Reload] bHideMagazineCopies: hidden while the magazine's anywhere but in the gun, every frame, as the magazine is.

**Line 4767**, before `auto* const player = RE::PlayerCharacter::GetSingleton();`:

The world, into first-person space, where this skeleton lives.

**Line 4775**, before `static int s_fallFrames = 0;`:

bLog: a falling magazine against the gun's parts, drawn, each frame of its first 60: it should be in none once it's out of the
well (in it, it's in the well's hole, which the boxes don't have).

**Line 4791**, before `static int s_said = 0;`:

Where it's drawn, read back from its node after the update: against the well's line, as the collision sees it.

**Line 4797**, before `int in = -1;`:

And how many of the gun's parts its box, as drawn, is in.

**Line 4804**, before `const m::Mat3 by = m::Mul(m::Transpose(s_magazineOnGun.r), drawn.r);`:

And how far it's turned from how it sits seated.
