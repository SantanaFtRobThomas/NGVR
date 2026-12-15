# Comments from src/SoftBody.cpp

Every comment taken out of `src/SoftBody.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SoftBody.h"`:

SoftBody.cpp - [Melee] bSoftBody: the body part a blow of NGVR's lands on gives, and is pulled back to its animation while the one
struck carries on. It's Dynamic Ragdoll System's hit reaction (docs/DRS.md, row 1), written for NGVR from DRS's notes and its map of
the game's addresses, with each call site read again in text.asm; the formulas are DrsLogic.h's, from DRS.

On a blow, on the next frame and under the world's write lock:
  the actor's graph is enrolled with the world as a knockdown does it: AddRagdollToWorld (2230588), then the register visitor (2230583);
  its ragdoll's bodies go on layer 33, BipedNoCC (2278105), or its own character controller climbs them, and are made dynamic
  (2277723, CommonLib's bhkUtilFunctions SetMotion).
Once they're dynamic, each is pushed along the swing, the one struck most and those joined to it less (drs::PushSpeed), as a change
of velocity. For fSoftBodySeconds, at the behaviour graph's call to driveToPose (2256836+0x144, to 2258034), the generator output's
track 13, the rigid-body controls, is written, so the engine's own controller pulls the bodies to the animation, softly at first
(drs::Stiffness), the feet at full strength. Track 15, the powered controls, is off, and track 16's mode is USE_INPUT, so the root
keeps coming from the animation. The graph's "is the ragdoll active?" (its vtable slot 19, 2256904) answers no to the graph's own
update (2256850+0x6F) and to the movement update (2229934+0x4F3), so the NPC walks on.
At the end: keyframed, layer 8 (Biped), and the remove visitor (2230587). Without that the NPC never moves again.
bSoftBodyFitJoints: once enrolled, a skeleton sized away from 1 has its ragdoll's joints sized to it (SizeJoints below).

**Line 53**, before `constexpr std::uint32_t kDeadBip = 32;`:

[Grab] bStanding: a held one's ragdoll goes on the dead's layer, which the game's table has no character controller meet: on 33 a
part held at the palm pushed the player's own controller, and the player slid back from it at 75 units a second, the palm
following (std0, 2026-11-28). PLANCK has the player's capsule ignore the held actor's group. The hands don't meet 32 either.

**Line 66**, before `template <class T>`:

The ragdoll's layout is DRS's reading, not CommonLib's, so it's read without faulting.

**Line 74**, before `template <class T>`:

An hkArray: its data, then a 32-bit size.

**Line 87**, before `std::uintptr_t DriverOf(RE::Actor* a_actor)`:

The ragdoll driver of the actor's graph that has one: graph+0x208 the driver, +0x210 its ragdoll interface, which the driver holds at +0x70.

**Line 101**, before `struct Ragdoll`:

The ragdoll's bones: each one's body (kNoBody if none) and the nearest bone above it with a body (-1 if none). The interface at
driver+0x70 holds the ragdoll at +0x18; the ragdoll its body ids at +0x20, each bone's index into them at +0x48 (-1 none), and its
skeleton at +0x40, whose bones' parents (16-bit) are at +0x18.

**Line 138**, before `RE::hknpBody* BodyOf(RE::hknpWorld* a_world, std::uint32_t a_id)`:

The body at a_id, if it's the one at that index: a freed slot's id isn't its index.

**Line 151**, before `bool Moving(RE::hknpBSWorld* a_world, const RE::hknpBody& a_body)`:

Moved by the simulation: it has mass. A keyframed body carries hknp's dynamic flag too, with no mass (an inverse mass of 0 at +0x26).

**Line 204**, before `constexpr RE::TESFormID kHuman = 0x0002CB72, kGhoul = 0x000EAFB7, kFeral = 0x0006B4F2, kMutant = 0x0006D7B6, kRobot = 0x0002CB73, kChild = 0x001157E8;`:

Fallout4.esm's ActorTypeHuman, ActorTypeGhoul, ActorTypeFeralGhoul, ActorTypeSuperMutant, ActorTypeRobot and ActorTypeChild.

**Line 210**, before `bool InRunningSync(RE::Actor* a_actor)`:

Whether the actor is in a paired animation the game is running. Its inSyncAnim bit can stay set after one ends badly, as on an
actor just placed, so the game's sync manager is asked, as DRS does: the manager (CommonLib's singleton 4798289) holds its
instances at +0x18 and their count at +0x28; 2214404 (instance, &handle, false) looks under the instance's lock without changing it.

**Line 229**, before `const char* WhyNotLiving(RE::Actor* a_actor, bool a_furniture = true)`:

Why a living actor isn't to be moved, or nothing: what the reaction and [Melee] bShove both ask. Where its animation is locked
(furniture, a paired animation, a kill move) the engine snaps it out of any ragdoll. Without a_furniture, its furniture isn't asked.

**Line 246**, before `const char* WhyNot(RE::Actor* a_actor)`:

Why an actor isn't to react, or nothing.

**Line 261**, after `float         scale = -1;`: the push's, given; below 0 from the damage

**Line 266**, before `struct Qs`:

[Grab] bFootTrip: a bone's place from its parent in an animation pose, Havok's hkQsTransform: its offset, its turn (x y z w)
and its scale.

**Line 281**, after `float                  scale = 1;`: the skeleton's

**Line 284**, after `bool                   touch = false;`: [Melee] bTouch's: held solid while a hand is near, at fTouchStiffness, no push

**Line 285**, after `float                  heldUntil = -1;`: [Grab] bStanding: a hand holds a part of it till then

**Line 286**, after `bool                   heldLayer = false;`: its bodies are on kDeadBip

**Line 290**, after `std::vector<Span>      spans;`: bLog: each joint's two bodies apart at the blow, and their bones

**Line 292**, before `std::vector<Qs>        animated;`:

[Grab] bFootTrip and bStretchLetGo: while it's held, where the last driveToPose's animation has each bone of its animation
skeleton, in the actor's own frame (game units), as of animatedAt.

**Line 296**, after `std::uintptr_t         animSkeleton = 0;`: its animation skeleton, found once

**Line 303**, before `struct YankLeft { std::uint32_t form, held; m::Vec3 hand; float until; };`:

[Grab] bYank: a yanked one's speed change, given once, on the first frame the engine's own ragdoll has it: given at the let-go
too, the knock-down that followed took the held part from 360 units a second to 184 within 4 ms, and the second gave it 272 (yk0).
At `until` it's given to whatever has the bodies. Game thread only.

**Line 309**, before `struct Aside { std::uint32_t form; float until; };`:

[Melee] bTouch: actors the game has just moved elsewhere (SetPosition) aren't touched again until then. Under g_mutex.

**Line 320**, before `struct Watch`:

bLog: a struck body's place against its actor's, at these seconds after the blow, on or off.

**Line 326**, after `m::Vec3       last{}, atMark{};`: from its feet, in game units

**Line 327**, after `float         path = 0;`: how far it went, frame by frame, since the last mark

**Line 330**, before `constexpr float    kMarks[]{ 0.0f, 0.05f, 0.1f, 0.15f, 0.25f, 0.35f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };`:

Finer in the first half second, with the actor's own place on each: whether the actor steps away and comes back (the user's
play test of 6 December: a struck guard "stagger then snap back to their original position, like they are made out of rubber").

**Line 335**, before `struct After`:

bLog: where an actor is every 2 s for 30 s from a blow, and for 20 s from when its reaction ends, to see that it still moves.

**Line 350**, before `struct Track`:

The generator output's tracks: their count at +4, then from +0x10 a 16-byte header each.

**Line 359**, before `Qs Compose(const Qs& a_parent, const Qs& a_child)`:

[Grab] bFootTrip: where the animation has a held one's feet. Its bones can't say: with its ragdoll solid they follow the
bodies (fpr4, 2026-11-28: a held head's node went 31 units with its body). So it's read from the pose the graph hands
driveToPose, before the driver has it: track 2, each bone's hkQsTransform from its parent, in game units, in the actor's own
frame (track 0, the world from the model, is the identity: fpr6). The bones are the hkbCharacter's (the context's first word)
setup's (+0x78) animation skeleton (+0x20), an hkaSkeleton: its parents (16-bit) at +0x18, its bones (a name first, 16 bytes
each) at +0x28. Each is checked by its vtable.

**Line 394**, before `std::vector<std::string> TripBones()`:

sFootTripBones, split at its commas; the game thread's settings, read on any thread as the rest are.

**Line 412**, before `struct AnimSkeleton`:

An animation skeleton: each bone's parent and name. Under g_mutex.

**Line 458**, before `void Animate(Reaction& a_r, void* a_context, void* a_output, float a_now)`:

Under g_mutex, before the driver has the pose: every bone's place in the actor's own frame, into a_r.

**Line 490**, before `bool Inject(void* a_output, float a_stiffness, float a_weight, float a_dt, float a_catchUp, float a_damping, const std::bitset<kMaxBones>& a_feet)`:

Track 13's data: its palette of controls, then from the next 16 bytes each bone's index into it.

**Line 527**, before `struct PoseScale`:

driveToPose's targets come from track 2, the local pose (a 0x30-byte hkQsTransform a bone, its translation first), which doesn't
have the skeleton's scale: a smaller NPC was pulled to a grown-up's size. So for the call each bone's offset is scaled by it, as DRS
does, and put back after. Not when track 2's flags have 0x10, which DRS leaves alone.

**Line 567**, after `const float stiffness = r.most * drs::Stiffness(now - r.start, r.softness / r.most, r.recover);`: from the softness up to r.most

**Line 568**, before `if ((GetSettings().grabFootTrip || GetSettings().grabStretchLetGo) && now < r.heldUntil) Animate(r, a_context, a_output, now);`:

[Grab] bFootTrip and bStretchLetGo: before the driver has the pose (and before PoseScale's sizing).

**Line 600**, before `constexpr std::int32_t kRagdollJointSize = 0x1A0, kHingeJointSize = 0x130;`:

bSoftBodyFitJoints, and its measure under bLog. The measure is DRS's FitJointsToSkeleton (drs::JointGap), written for NGVR from
DRS's notes with each part read again in the decompile. The ragdoll (the interface's +0x18) holds its joints' constraint ids at
+0x30. The world's constraints are 0x38-byte entries (CommonLib's m_constraintManager): +0 and +4 the two bodies, +8 the joint's
data, +0x10 its id. Both kinds of joint a ragdoll has, hkpRagdollConstraintData (0x1A0 bytes) and hkpLimitedHingeConstraintData
(0x130), hold the two pivots, each in its own body's space, at +0x60 and +0xA0 (their isValid, 0x141506FF0 and 0x141502660).
The fit isn't DRS's. DRS moves one pivot onto the other where the bodies are at the blow, but a ragdoll has no clavicle, so a
shoulder's pivots are apart with the pose, 13 to 29 % on a raider of size 1 (sbj9); DRS's fit kept that pose's shoulder for the
NPC's life, and in a later pose it was 57 % apart. Here, where melee::JointsWantSizing says so, both pivots of every joint are
multiplied by the skeleton's size, which holds in any pose: each pivot is held from its body's origin, the bone, and the bones are
that much nearer each other.
A sized joint gets a copy of its data from Havok's heap: its size in the high 16 bits of +8 and one reference, so the deleter frees
it as the size says (0x1415071D0, 0x141502880). The copy's destructor releases the motors it points to (+0x100, +0x108 and +0x110
of a ragdoll joint, 0x141506760; +0xD0 of a hinge, 0x141502100), so each motor gets a reference (hkReferencedObject::addReference,
2259213), which DRS doesn't take. Every pointer of the entry into the data, the atoms' at +0x18 among them, is moved to the copy.
The original keeps the reference the entry held, as DRS leaves it: other NPCs share it. Each copy is remembered with its original
and the pivots written, so a copy is never sized twice; if the skeleton's size changes, the original is sized afresh and the old
copy let go (hkReferencedObject::removeReference, 2195747).

**Line 618**, after `constexpr float        kSpansAt = 0.3f;`: bLog: the joints' spans are measured again this long after the blow

**Line 639**, before `const Copy* CopyAt(std::uintptr_t a_data)`:

The copy NGVR made that's at a_data now, if it's one: at that address, with the pivots NGVR wrote.

**Line 660**, after `int                unknown = 0;`: of a kind that can't be copied

**Line 661**, after `float              worst = 0;`: the widest gap, of the longer pivot

**Line 662**, after `std::vector<Joint> known;`: the two kinds that can be

**Line 663**, after `std::vector<float> gaps;`: every read joint's

**Line 664**, after `std::vector<std::pair<std::uint32_t, std::uint32_t>> bodies;`: each read joint's two

**Line 677**, before `bool MeasureJoints(std::uintptr_t a_driver, RE::hknpBSWorld* a_world, Joints& a_out)`:

Its joints' gaps, under the world's lock. False: its joints couldn't be found.

**Line 698**, before `if (!entry || !Read(at, first) || !Read(at + 4, second) || !Read(at + 8, data) || !Read(at + 0x10, entryId) || entryId != id || !ours(first) ||`:

Another kind of joint is measured as DRS does, at the same places.

**Line 717**, before `struct Sized`:

What SizeJoints did.

**Line 720**, after `int  sized = 0, kept = 0;`: copies made now; joints sized to this size already

**Line 721**, after `int  motors = 0, counted = 0, up = 0;`: motors referenced; those with a count (a size); those whose count went up one

**Line 722**, after `int  heldOnce = 0;`: of those kept, the ones whose count is 1, the entry's

**Line 723**, after `bool failed = false;`: the heap gave no copies: none made

**Line 726**, before `Sized SizeJoints(const Joints& a_joints, float a_size, bool a_want)`:

Under the world's lock: every joint of a known kind gets its pivots times a_size, from its original, where a_want says the joints
show the ragdoll's own size, or where a copy of NGVR's is at another size. All or none.

**Line 798**, before `std::vector<Reaction::Span> SpansOf(RE::hknpBSWorld* a_world, const std::vector<std::pair<std::uint32_t, std::uint32_t>>& a_bodies)`:

bLog: how far apart each joint's two bodies are, and the bones they're drawn as, in units.

**Line 815**, before `bool LogSpans(RE::Actor* a_actor, const Reaction& a_r, float a_now)`:

bLog, kSpansAt into a reaction: each joint's span against the blow's, and its gap now. False: the world's lock was busy.

**Line 864**, before `bool Start(const Pending& a_blow, float a_now, bool a_touch = false)`:

Starts a reaction, or begins one again. False: try again next frame (the world's lock was busy). a_touch: [Melee] bTouch's, a
hand near: held at fTouchStiffness, no push, for fTouchSeconds from the last frame a hand was near; a blow during it is a blow's.

**Line 885**, after `if (r.touch) {`: a blow on a body held by a touch: the blow's softness, recovery and damping from now

**Line 908**, before `if (s.softBodyFitJoints || s.meleeLog) measured = MeasureJoints(driver, world, joints);`:

The joints, as DRS does it: once enrolled, while the bodies still follow the animation. A joint of a kind with no copy
leaves them all as they are, and the NPC reacts with them.

**Line 987**, before `bool Push(RE::Actor* a_actor, const Pending& a_blow)`:

The push along the swing, once the bodies are dynamic. False: not yet.

**Line 1013**, before `const m::Vec3 point = m::Scale(a_blow.point, kHavokPerUnit);`:

The body struck: the one the weapon's ray ended on, if it's the ragdoll's, or else the one nearest where it landed.

**Line 1050**, before `constexpr std::uint32_t kLeglessCrawl = 7;`:

Whether the engine has the ragdoll now: dead, or knocked down. Not a downed essential NPC, nor knock state 7, the legless crawl of
a feral ghoul that's lost a leg: both are animated, and DRS found each fell through the floor when left dynamic.

**Line 1063**, before `bool End(const Reaction& a_r)`:

Back to following the animation. Not when the engine has the ragdoll now, nor with the 3D gone.
False: try again next frame (the world's lock was busy).

**Line 1128**, before `struct TouchSaid { std::uint32_t form = 0; float at = 0; };`:

[Melee] bTouch: PLANCK's active ragdoll (docs/PLANCK.md rows 1 and 2), for the bodies near a hand. PLANCK keeps every actor within
50 m in the world, driven to its animation; here one is, while a hand or the weapon in it is within fTouchReachUnits of one of
its ragdoll's bodies, and fTouchSeconds after. The hands' and the weapon's layers touch layer 33 then (Physics.cpp), so a part
they meet is pushed, and the engine's controller pulls it back at fTouchStiffness. Each frame, on the game thread.

**Line 1134**, after `float                  g_scanSaid = 0;`: bLog: the nearest body to a hand, every kScanEvery, on or off

**Line 1182**, before `if (scanSay && nearest <= 3 * reach && nearestId != kNoBody) {`:

bLog, with bTouch on or off: the body nearest a hand, where it is against its actor and against the hand.

**Line 1215**, before `constexpr float kAsideSeconds = 2.5f;`:

PLANCK's Actor_SetPosition_Hook (docs/PLANCK.md row 15): an actor the game moves through Actor's slot 0xCA (CommonLib) while its
ragdoll is in the world has the reaction ended first, so its bodies don't stay behind, and is left alone for kAsideSeconds
(PLANCK's disableActorOnSetPositionTime); a hand holding it lets go (Solid). Seen: the game's own move of an NPC with no navmesh
under it onto the nearest navmesh, a queued move (2229712 called from 2230320), which in the test cell's yard put a raider at the
arena's corner (3291 -948) about 12 s after the load whether touched or not (tou3, touch off); held then, its head was dragged
2,800 units before this (std0). The console's setpos doesn't come this way (arn2). Slot 0xCA on Actor's own table: NPCs are Actors.

**Line 1271**, before `std::uint32_t watched = kNoBody;`:

The ragdoll's body nearest where it landed, which a reaction moves; the ray's can be another.

**Line 1368**, before `int GiveYank(RE::Actor* a_actor, std::uint32_t a_held, const m::Vec3& a_hand, bool a_log)`:

[Grab] bYank: each moving body of a_actor's ragdoll given PLANCK's speed change for its joints from the part held (PlanckLogic.h
YankSpeedChange), a_hand the hand's velocity at the let-go in Havok's metres a second. The count of bodies changed, or -1 with
the world's lock busy.

**Line 1411**, before `a_actor->currentProcess->KnockExplosion(a_actor, player->data.location, s.grabYankKnock);`:

PLANCK's RagdollActor: PushActorAway from the player with no force, the push being the yank's. Fallout 4's is the process's KnockExplosion.

**Line 1463**, before `const auto frame = hands::ToXform(root->world);`:

The actor's own frame is its 3D's: the pose is in game units, without the skeleton's size (PoseScale).

**Line 1530**, before `const auto driveAt = REL::ID{ 2256836 }.address() + 0x144;`:

Every site as DRS's map has it and text.asm reads it: the driveToPose call, and the two calls to slot 19 whose answer is changed.
