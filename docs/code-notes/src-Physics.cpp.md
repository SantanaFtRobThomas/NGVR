# Comments from src/Physics.cpp

Every comment taken out of `src/Physics.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Physics.h"`:

Physics.cpp - a keyframed capsule on each hand, in the player's physics world. They push loose things and stop at nothing, since a
keyframed body has no mass to be pushed back with. See HANDOFF, "Hands in the physics world".

What ROCK (GPL-3.0-only, Bruno Catani) does on FO4VR is the design: a layer of its own in the game's collision matrix, driven by velocity. The
addresses and code here are this game's: 1.11.240 through the Address Library. Body creation goes straight to hknpWorld, without ROCK's
wrapper of game objects, until something shows that's needed.

**Line 34**, before `std::uint64_t* LayerRows()`:

bhkCollisionFilter: 0x1430f83c0 (4797438) points at it, set by its constructor at 0x141887c10. Its layer rows are 64 masks at +0x1A0:
the object's names follow at +0x3B0, and ROCK has the same offset on FO4VR.

**Line 60**, before `bool StillOurs(RE::hknpWorld* a_world, const Body& a_body)`:

Whether that slot of the world's body array still holds what we made. A body id is only a slot: anything that emptied the world behind
our back would leave ours empty or someone else's, and driving it would throw a teddy bear about, or worse.

**Line 68**, before `bool DestroyBody(RE::hknpWorld* a_world, std::uint32_t a_id)`:

hknpWorld::destroyBodies has no Address Library ID. hknpPhysicsSystem::RemoveFromWorld (2255985) calls it, with the same arguments, at +0xBD.

**Line 82**, before `void TeleportBody(RE::hknpBSWorld* a_world, std::uint32_t a_id, const hands::Xform& a_to)`:

Moves a body at once: for a teleport, which a speed limit would otherwise leave it behind on. 2277668, which Havok's step can also call.

**Line 95**, before `Body CreateKeyframed(RE::hknpBSWorld* a_world, const hands::Xform& a_at, RE::hknpShape* a_shape, std::uint32_t a_filter)`:

A keyframed body of a shape we hold a reference to, which the body keeps.

**Line 111**, before `using CreateMotion_t = RE::hknpMotionId& (*)(RE::hknpWorld*, RE::hknpMotionId&, const RE::hknpMotionCinfo&);`:

The ones in CommonLib return a reference to their own local.

**Line 129**, before `Body CreateCapsule(RE::hknpBSWorld* a_world, const hands::Xform& a_at, const m::Vec3& a_from, const m::Vec3& a_to, float a_radius, std::uint32_t a_fil`:

A capsule along the hand from the wrist, keyframed.

**Line 139**, before `bool g_hullCode = false;`:

[Physics] bWeaponShape: a convex hull round some points (units, on the body's frame), by the game's own Havok builder: 2257122
(0x141335f20) takes a strided array of points, the hull's rounding and a build config, which 2257121 (0x141335e90) fills. ROCK found
the pair on FO4VR (its HavokConvexShapeBuilder); here they're found by the config's bytes, the same on both (a tolerance of 0.01,
shrinking on, at most 0xFC vertices), and InstallHooks checks them. The hull's vtable is checked on the first: hknpConvexPolytopeShape
(657806, whose RTTI is that name).

**Line 154**, after `static int s_checked = 0;`: 1 the vtable's as expected, -1 not

**Line 157**, after `const std::size_t step = a_points.size() / 20000 + 1;`: a mesh of more than 20000 points is read every so many

**Line 182**, after `std::mutex g_mutex;`: Update can run on the load thread, as can the messages below

**Line 185**, before `RE::hkRefPtr<RE::hknpBSWorld>& g_world = Forever<RE::hkRefPtr<RE::hknpBSWorld>>();`:

A world held by reference, so its bodies can be taken out of it after the player's left it. Interiors have their own.

**Line 189**, after `std::uint32_t                 g_weaponSerial = 0;`: the measuring of what's in the hand that its body was made from

**Line 190**, after `std::vector<Body>             g_weaponParts;`: [Physics] bWeaponShape: a hull's body for each of its parts, instead of g_body[kWeapon]

**Line 191**, before `std::vector<std::size_t>      g_buildQueue;`:

[Physics] iWeaponPartsPerFrame: the parts still to build for the measuring g_weaponSerial, a few a frame, and the points they're from.

**Line 205**, before `constexpr std::uint32_t kTouchesNothing = 1u << 14;`:

[Throw] fPastHandsSeconds: while a thrown thing leaves, the hands' and the weapon's bodies touch nothing (bit 14, as Anchor's).
A throwable with a small model is launched from inside them: a grenade that goes off as it hits went off 0.01 to 0.04 s out (the
user's weapon test of 12 December: the Baseball Grenade, launched 3 to 7 units from the hand bone, 4 tries of 4; Acidic Vapor's
milk bottle, launched 14 off it, flew).

**Line 210**, after `float g_pastLeft = 0;`: seconds of it left; above 0 the bodies are aside

**Line 238**, before `void Drive(RE::hknpBSWorld* a_world, const Body& a_body, const hands::Xform& a_wanted, float a_dt, bool a_aboutCentre = false)`:

A body goes where it's wanted by velocity, or at once if that's too far to go. a_aboutCentre: Havok's velocity is its centre of mass's,
so for a body whose centre is well off its origin (a hull round a rifle's stock) the linear one is the origin's plus the turn's at the centre.

**Line 271**, before `using TriggerPath_t = void(const void*, RE::NiPointer<RE::TESObjectREFR>*);`:

[Physics] bHandsSetOffTraps: a hand in a trap's trigger sets it off, as the player walking into it would (HIGGS row 9). Havok raises no
trigger event for a hand's keyframed body (HANDOFF, plate3), so NGVR looks for itself and calls the game's own trigger paths, enter
2208756 (0x1406b22c0) and leave 2208757 (0x1406b28a0), as the trigger event handler 2208739 does at +0xF8 and +0x132: the other body,
then a pointer to the trigger's reference. Of the body they read three things (text.asm): its user data, +0x88 (2277918), whose +0x10
is the scene object its reference is found by (FindReferenceFor3D, 2201082); its layer, +0x44 & 0x7F; and its id, +0x60, which
ActiveTriggers (0x1431f19e0) lists for each trigger and reference, the leave event going out when the last is taken off. So a hand goes
in as a body of NGVR's making: the hand body's own id, the character controller's layer (30: CommonLibF4's kCharController, and the
compares at 0x1406b2352 and 0x1406b2a3a; an actor's body on any other layer counts only dead or knocked down), and user data whose scene
object is the player's. hknpBody.h has the three offsets too. Only on the change: entering again re-sends the event after a while.

**Line 284**, after `constexpr float         kTrapScanUnits = 600;`: traps are looked for this far round the player, every kTrapScanFrames

**Line 286**, after `constexpr float         kTrapOutUnits = 1;`: and a hand is out a unit past fTrapReachUnits, so it doesn't flicker

**Line 287**, after `bool                    g_trapsCode = false;`: the trigger code is as expected (InstallHooks)

**Line 291**, after `std::vector<TrapIn>     g_trapsIn[2];`: what each hand is in, and the body id it went in as

**Line 294**, before `RE::NiAVObject* PlayersScene(RE::PlayerCharacter* a_me)`:

The scene object FindReferenceFor3D turns into the player: the first-person 3D, which it has a case of its own for, or the third's.

**Line 328**, before `float TrapGap(const hands::Xform& a_hand, RE::TESObjectREFR* a_trap)`:

How far a hand's capsule is from a trap's model bounds, in units.

**Line 372**, before `std::vector<RE::NiPointer<RE::TESObjectREFR>> found;`:

Under the cells' locks: nothing in here touches the world or the handles.

**Line 508**, before `constexpr int kBipedNoCC = 33;`:

[Melee] bTouch: the hands and the weapon touch layer 33 too, BipedNoCC, where a body near them is put (SoftBody.cpp).

**Line 524**, before `if (s.physicsLogForm != 0) {`:

A test's proof: where things of a form are in the player's cell, every two seconds.

**Line 550**, before `const std::uint32_t group = (me->GetCollisionFilter().GetSystemGroup() << 16) | (g_pastLeft > 0 ? kTouchesNothing : 0u);`:

A body made meanwhile is made aside, and put back with the rest.

**Line 571**, before `auto& weapon = g_body[kWeapon];`:

What's in the hand. Another weapon is another shape, so another body.

**Line 594**, after `if ((weapon.Valid() || !g_weaponParts.empty()) && s.physicsLog) {`: where the body or parts are wanted: their frame, every 90th

**Line 612**, before `if (!building) {`:

[Physics] iWeaponPartsPerFrame: a few hulls a frame. All in one, the 10mm's six took 12 ms (run drw3), a hitch as it's drawn.

**Line 625**, before `const auto thinned = ExtremePoints(parts[i], s.physicsWeaponHullDirections);`:

[Physics] iWeaponHullDirections: the points thinned to those on their hull's outside first (PhysicsLogic.h).

**Line 667**, before `void KeepCasingsFromShots()`:

[Hands] bCasingsPassShots. The game's own cases are made on the shell casing layer (25), which projectiles pass; Weaponsmith Extended
2's '308Casing', and others, on the projectile layer (6), which they strike. With the gun up at the eye, each shot struck the case
its own shot threw from the ejection port, 0.77 m behind the muzzle, and went no further (mke1, mke2; the user's weapon test of
8 December: the MK14 17 of 24, the Personal 128 of 216, the Avenger 113 of 124). Launched with ignoreNearCollisions (mke2) or
useOrigin (mke4) they struck it all the same. A case is a loose model with no reference whose name starts as the file its ammo gives
for its spent case (TESAmmo::shellCasing) or has a part of sCasingNames: its body's user data's scene object (+0x10, as Physics.cpp's
trigger code reads it). The name's needed: the shot's own bullet, 'Projectile308cal', is a loose layer-6 body too (mke5); and the
file's no help for the case that started it: Weapons\HuntingRifle\Casing308.nif's node is '308Casing' (mke6 moved nothing).

**Line 693**, before `const auto gun = equipped::InHand(me);`:

The spent case's model name: the file's name without its folder or .nif.

**Line 748**, before `struct ConstraintCinfo`:

hknpWorld::createConstraint (2255691, 0x141269ae0) and destroyConstraints (2255692, 0x141269c80). Read in re/text.asm: the first takes
(world, id out, const hknpConstraintCinfo&), gives the constraint a slot of 0x38 and fires the world's constraintCreated signal
(world +0x4B0 +0xA0, CommonLibF4's hknpWorldSignals) at +0xB6; its assert names hknpworld.cpp, "Unsupported constraint type.
Disabling the constraint.". The second takes (world, ids, count) and fires constraintDestroyed (+0x558) at +0x94. Each is checked
here by those instructions' bytes before it's called.
The cinfo, as the slot's set-up (0x1413ca4c0) reads it: the data at +0, body A at +8, body B at +0xC, flags at +0x10.

**Line 774**, before `using Construct_t = void* (*)(void*);`:

hkpBallAndSocketConstraintData's constructor (2261961, 0x1415044a0: the vtable from its RTTI, 4858075, at +0; the atoms local
translations (3) at +0x20, stabilisation (0x17) at +0x50 and ball-socket (5) at +0x60; 0x70 bytes, as its destructor frees) and
setInBodySpace (2261962, 0x141504540: the two pivots to +0x30 and +0x40).

**Line 780**, before `struct ConstraintSlot`:

The world's constraint slots: 0x38 bytes each from the pointer at world +0x128. destroyConstraints reads them there at +0x64 and writes
0x7FFFFFFF over body A at +0xB4; the slot's set-up (2258787, 0x1413ca4c0) writes the data at +8, body A at +0 and body B at +4 at +0x96.
The id allocator (2258794) keeps the highest id it's handed out at world +0x148. destroyBodies leaves a body's constraints alone, and a
destroyed id is handed out again later, so a slot is ours only while it still names our data and both our bodies.

**Line 841**, before `const auto u16 = [&](std::size_t a_at) { return *reinterpret_cast<const std::uint16_t*>(a_data.data + a_at); };`:

The atoms the constructor laid down, as read: if they're not there, it isn't the constructor it was taken for.

**Line 894**, before `using RefOfBody_t = RE::TESObjectREFR*(RE::hknpWorld*, std::uint32_t);`:

[Physics] bLog: the trigger volumes' events. One goes to 2208739 (0x1406b11f0), subscribed to each trigger body's signal (0x14050e97a),
which at +0x18 asks 2208693 for the trigger's own reference (bhkNPCollisionObject::Getbhk, 2277919, on the body's user data at +0x88,
then TESObjectREFR::FindReferenceFor3D, 2201082, as CommonLibF4 names both), then calls the enter path (2208756) or the leave path
(2208757) with the other body. [Physics] bHandsSetOffTraps calls those two itself: see Traps.
With bLog, every trigger event and the trigger it's for: the call at 2208739 +0x18.

**Line 913**, before `using TriggerSink_t = std::int32_t(void*, const void*, void*);`:

With bLog, what the scripts are told: the Papyrus VM's sink for TESTriggerEnterEvent, slot 1 of GameScript::BasicEventHandler's
vtable 51 (4826712, 0x1425da5c8; its RTTI says BasicEventHandler, and slot 1 is 0x141195ca0, which sends OnTriggerEnter). The event
is the trigger's reference, then the one that entered.

**Line 935**, before `REL::THookVFT<TriggerSink_t>* g_leaveSinkHook = nullptr;`:

And the leave: slot 1 of vtable 52 (4826713, 0x1425da5e0), whose 0x141195e20 sends OnTriggerLeave (the string at 0x1424c1d50).

**Line 958**, before `const auto calls = [](std::uint64_t a_id, std::size_t a_at, std::uint64_t a_to) { return callsite::CallsTo(a_id, static_cast<std::ptrdiff_t>(a_at), a_`:

Each call as text.asm has it: an E8 to the function named.

**Line 960**, before `const auto bytes = [](std::uint64_t a_id, std::size_t a_at, std::initializer_list<std::uint8_t> a_want) {`:

[Physics] bHandsSetOffTraps: the trigger paths as the comment at Traps reads them. Checked whatever the setting, as it can change.

**Line 972**, before `g_hullCode = bytes(2257121, 0x2E, { 0xC7, 0x01, 0x0A, 0xD7, 0x23, 0x3C, 0xC6, 0x41, 0x04, 0x01 }) &&   // a tolerance of 0.01, shrinking on`:

[Physics] bWeaponShape: the hull builder's config, as BuildHull reads it.
