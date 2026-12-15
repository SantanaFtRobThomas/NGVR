# Comments from src/Grab.cpp

Every comment taken out of `src/Grab.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Grab.h"`:

Grab.cpp - grip picks up a loose thing near the hand, and letting go throws it, or puts it away behind the shoulder. See HANDOFF, "Grabbing".

The thing stays the dynamic body it is, and each frame it's given the velocity that takes it to where the hand wants it. So it still stops at
walls and still pushes what it meets, which a keyframed body wouldn't. ROCK (GPL-3.0-only, Bruno Catani) holds things with a motor constraint on a
proxy body; nothing of that is used here. The offsets into hknpMotion are as ROCK reads them from the FO4VR binary's reflection table; this
game's own code gives the stride of 0x80 (0x141872c40), and each is checked in a running game by what it reads.

**Line 104**, before `bool IsAsleep(std::uint32_t a_preset)`:

There are more presets than CommonLib names: loose clutter here is 5. What isn't static and isn't one of these two is moving already.

**Line 110**, before `m::Vec3 VelocityOf(const std::byte* a_motion)`:

In kilograms, as Havok has it: a teddy bear reads 1, a 36-unit box 45. Something with no inverse mass is reported as too heavy to lift.

**Line 123**, before `bool Pocketable(RE::TESBoundObject* a_base)`:

What can be carried off, so that what isn't moving yet may be woken: things that can go in a pocket. Anything else already has to be dynamic.

**Line 135**, before `RE::bhkNPCollisionObject* CollisionOf(RE::NiAVObject* a_object, int a_depth)`:

The collision object nearest the top of what the thing's made of.

**Line 151**, before `std::uint32_t BodyIdOf(RE::hknpWorld* a_world, RE::TESObjectREFR* a_ref, RE::bhkNPCollisionObject** a_collision = nullptr)`:

What a reference's body is in this world, or none.

**Line 156**, before `const auto* const system = reinterpret_cast<const std::byte*>(collision->system.get());`:

A body id is only a slot of its own world, and another cell's reference can be in another: bhkPhysicsSystem +0x18 is its hknpPhysicsSystem, whose +0x18 is the world (0x141883ec0).

**Line 168**, before `struct Candidate`:

Its reference is held while the candidate lives, a frame at most: the list it came from is gone by then (LooseAbout).

**Line 176**, after `const char*        part = "";`: and its bone's name

**Line 179**, before `struct Found`:

What's about, from the scene alone. This runs under each cell's lock and the world has a lock of its own, which a cell being attached may hold while it wants the
cell's: so nothing in the callback touches the world. A coc into Vault 81 hung once before this was split.

**Line 187**, before `std::vector<Found> LooseAbout(RE::hknpBSWorld* a_world, const m::Vec3& a_at, float a_radius, const m::Vec3* a_from = nullptr, const m::Vec3* a_along =`:

The list is the caller's, gone when its loop ends. It was a static, cleared at the next call, so it kept its references
between frames, and the last ones until NGVR.dll unloaded: after the game's own exit had torn the world down, where letting
them go raised the runtime's error box and the exit hung (batch-652 to 654, Diamond City, loose things in reach).

**Line 213**, before `bool Takeable(RE::hknpBSWorld* a_world, const Found& a_found)`:

Whether a loose thing can be taken. Actors have already stayed out of it, dead or alive.

**Line 222**, before `Candidate Pointed(RE::hknpBSWorld* a_world, const m::Vec3& a_from, const m::Vec3& a_along, bool a_say)`:

What the hand points at: nearest the line, with nothing solid in the way. Nearest its way (the angle), or with [Grab]
fPullRadiusUnits, nearest the line itself.

**Line 248**, before `const auto hit = rays::Cast(a_from, centre, rays::kSight);`:

It's in the way of itself, if a ray can see it: what counts is something stopping the ray well short of the thing.

**Line 284**, before `struct Sibling`:

[Grab] bGroupWholeModel: another body of a held or flicked thing's model, given the player's group with it, and what it had.

**Line 299**, after `std::vector<Sibling> siblings;`: [Grab] bGroupWholeModel: its model's other bodies, ours with it

**Line 306**, after `bool                catching = false;`: the pull is iPullMode 3's catch, the last stretch in fPullCatchSeconds

**Line 307**, after `float               arrivedAt = -1;`: when a pull reached the hand ([Grab] bPullForgetsSpeed)

**Line 312**, before `bool                hasLong = false, presenting = false;`:

A pulled thing's long side, in its own axes, when it has one; and with bPullPresents, its turn in the hand from as it was to
presented, over pullSeconds of the pull.

**Line 320**, before `std::string         key, name;`:

[Grab] bSavedHolds: its base form's key and name, and the way over to its saved hold, from easeFrom to easeTo in the hand.

**Line 323**, after `const char*         easeTo_ = "its saved hold";`: what it's going over to, for the log

**Line 326**, before `bool                sticky = false;`:

After its hold is adjusted, it stays in the hand with the grip let go, till the grip is pressed again; then it's held as ever.

**Line 328**, before `float               mouthFor = 0;`:

bMouthUse: how long it's been at the mouth, and its middle against the mouth last frame, for how fast it moves against it.

**Line 332**, before `float               aidFor = 0;`:

bAidInjects: how long an injector's been against the body, the part it's against, and whether the parts were logged.

**Line 336**, after `bool                drawTold = false;`: told to draw a weapon to use it (NeedsDrawn)

**Line 337**, before `bool                modelKnown = false;`:

bFingersClose: its model's bounds and their frame on the body, in units, as it was taken.

**Line 342**, before `bool                driven = false;`:

bCarryContents: the linear velocity Drive gave it last frame, in Havok's metres a second, and its change this frame, in units a second.

**Line 349**, before `std::map<std::string, hands::HoldSet>  g_objectHolds;`:

[Grab] bSavedHolds: the saved holds, by base form, as NGVR-Holds.ini has them, and what each is called.

**Line 354**, before `struct Adjust`:

The adjust mode's hold, while it's adjusted: the hand, the body, its hold before, the grip it's shown in now.

**Line 366**, before `struct TwoHeld`:

bTwoHands: both hands on one thing. The first hand to hold it drives it, to where the two holds together put it; the second only says
where it is, and lets go if it's pulled off its place.

**Line 378**, before `struct FingerBoxNow { bool on = false; Xform inHand; m::Vec3 lo, hi; };`:

bFingersClose: each held thing's bounds in its hand, for the fingers on the render thread.

**Line 385**, before `void Tell(std::string a_text)`:

A line on the HUD, as Hands.cpp's TellPlayer puts one, and in the log.

**Line 412**, before `std::string KeyOf(RE::TESForm* a_base, std::string& a_name)`:

A base form's key in NGVR-Holds.ini, plugin|id as a weapon's is in NGVR-Weapons.ini, and what it's called.

**Line 420**, before `Xform InHandOf(int a_side, const hands::Grip& a_grip)`:

A hold kept as a grip in the hand's controller's axes, as the hand's hold of the body's origin in Havok's metres, and back.

**Line 434**, before `struct Locked`:

iPullMode 2: what a press locked onto, waiting for the flick. The hand's places are in tracking space, in metres.

**Line 441**, after `float               fastest = -1e9f;`: the fastest toward the head while locked, for the log

**Line 442**, after `float               fastestUp = -1e9f;`: and up

**Line 443**, after `float               fastestAway = -1e9f;`: and away from the thing

**Line 448**, before `struct Launched`:

iPullMode 3: what a flick sent flying at a hand, on its own, as Alyx's gravity gloves do. HIGGS's pull is the idea (its
State::Pulled, widePullGrabRadius and triggerPressedLeewayTime in src/hand.cpp, GPL-3.0): given the velocity that brings it to the
palm, then flying under gravity, the grip or no, and a press with a hand near it catches it.

**Line 456**, after `float               at = 0;`: when it was flicked

**Line 457**, after `float               seconds = 0;`: its flight to the palm

**Line 464**, before `struct Leaving`:

A thing just let go keeps out of the player's way for a moment, so that it doesn't start inside the hand and get batted away.

**Line 474**, after `std::mutex             g_mutex;`: Update can run on the load thread, as can the messages below

**Line 479**, before `struct OutOf`:

[Grab] bOutOfFurniture: someone a press found held by its furniture, freed by the game's quick stop, and taken while the grip
stays held, up to fOutOfFurnitureSeconds.

**Line 489**, after `float                  g_pressAt[2]{ -1e9f, -1e9f };`: when each grip was last pressed, for fPullCatchLeewaySeconds

**Line 491**, before `PlayerMotion           g_player;`:

[Grab] bKeepUpWithPlayer: the player's own movement, in units (bCarryContents logs it). More than this in a frame is a jump (a door, setpos).

**Line 496**, before `struct Landing`:

[Grab] bThrownNoise: a thing let go, watched for its landing. Its velocity and centre are last frame's, in Havok's metres.

**Line 502**, after `std::uint32_t        layer = 0;`: its own, for the ray to what it lands on

**Line 506**, after `float                from = 0, until = 0, quietUntil = 0;`: from: the let-go

**Line 508**, after `bool                 pushed = false;`: [Grab] bThrownPushes: it's pushed someone's body part

**Line 509**, after `bool                 byWeight = false;`: [Grab] bThrownByWeight: it hurts by its weight, the player's Strength and the share paid

**Line 514**, before `std::array<std::atomic<const void*>, 8> g_weighed{};`:

[Grab] bThrownByWeight: the game's own physics damage (the character controller's collision handler, 2230727, its damage by mass and
speed, 2208698) leaves a weighed throw to this. The handler's mass of the thing (2277946, from its collision object) is 0 for one in
flight, under fPhysicsDamage1Mass, so the game's damage is 0 and it makes no hit. Without it the typewriter (70 kg to Havok, 5
pounds) hit the raider eight times in 20 ms for 5.5 each beside the weight's 12.5 (twt3). The handler runs on Havok's threads.

**Line 519**, after `std::atomic<int>       g_weighedHeld{ 0 };`: its hits held off, for the log

**Line 547**, before `struct Damaged { RE::ObjectRefHandle ref; float at = 0; const void* model = nullptr; float damage = 0; };`:

[Grab] bThrownBreaks, for the log: what was damaged, looked at again a second later.

**Line 551**, after `std::atomic<bool>      g_ownsTrigger[2]{ false, false };`: bTriggerEquips

**Line 553**, after `bool                   g_triggerKept[2]{ false, false };`: the press that equipped, kept from the game till it's let go

**Line 556**, before `float HealthOf(RE::PlayerCharacter* a_me, bool a_most = false)`:

The player's health now and at most, for the log of a use: a Stimpak's is what it's for. -1 when it can't be read.

**Line 563**, after `EquipCheck             g_equipCheck;`: read back a moment after an equip, for the log

**Line 566**, after `bool                   g_atStash[2]{ false, false };`: held behind the shoulder, where letting go puts it away

**Line 569**, after `bool                   g_markPulled[2]{ false, false };`: what's marked would be pulled, not taken from reach

**Line 574**, before `void Mark(RE::hknpBSWorld* a_world, int a_side, const Candidate& a_what)`:

What a press would take, for the marker; nothing when a_what has no reference.

**Line 594**, after `bool                   g_hinted[2]{ false, false };`: for the log

**Line 596**, before `struct Seen`:

[Grab] fPullLeewaySeconds: what each hand last pointed at, and when.

**Line 611**, before `Candidate LookFor(RE::hknpBSWorld* a_world, int a_side, const m::Vec3& a_palm, const Xform& a_hand, bool a_say)`:

What a press would take: what's in reach, or else what the hand points at: along the controller, or with [Grab] sPullFrom=palm,
out of the palm. With fPullLeewaySeconds, what it pointed at a moment ago, if it points at nothing now.

**Line 621**, before `const float tilt = s.grabPullPalmTilt * 0.017453292f;`:

[Grab] fPullPalmTiltDegrees: turned toward the fingertips, the hand bone's x (the user, 2026-11-17: "I have to tilt my
wrist further back than I want to").

**Line 653**, before `bool StillThere(RE::hknpWorld* a_world, std::uint32_t a_body, const RE::hknpShape* a_shape, std::uint32_t a_filter)`:

The body is still in its slot, as it was when taken: a slot can be given to something else.

**Line 660**, before `struct Drag`:

---- [Grab] bBodies: a dead body held by a limb, HIGGS's way (docs/HIGGS.md, row 1) ----

HIGGS holds a loose thing by moving it, as the hold above does, and an actor or anything with constraints of its own by a constraint
from its hand body to the part taken (ShouldUsePhysicsBasedGrab, TransitionHeld): a ragdoll's parts are joined to each other, and
moving one by velocity fights the joints. Here: a ball-and-socket from an anchor body of NGVR's own (physics::MakeAnchor, driven to
the palm) to the point on the limb nearest the palm; the rest follows by its own joints. HIGGS's design (GPL-3.0), none of its code.

**Line 669**, after `std::uint32_t        body = kNoBody;`: the limb's

**Line 678**, before `bool                 easing = false;`:

[Grab] fKnockedPullUnitsPerSecond: a live ragdoll's anchor starts at the part and goes to the palm at that speed.

**Line 681**, after `bool                 standing = false;`: [Grab] bStanding: a live one on its feet, its body held solid by SoftBody

**Line 684**, after `std::string          bone;`: [Grab] bStretchLetGo: the bone held, of a live one

**Line 685**, after `std::string          tripBone;`: [Grab] bFootTrip: the bone held, if it's one of sFootTripBones

**Line 686**, after `float                stretchSaidAt = -1, stretchMost = 0;`: and bLog's line, and the furthest it's been pulled

**Line 687**, after `bool                 stretchHasBase = false;`: and its displacement at the take, as if at the palm

**Line 688**, after `float                stretchSettleUntil = -1;`: [Grab] fOutOfFurnitureSettleSeconds: till then the take's displacement follows it

**Line 690**, before `struct Moment { float at = 0, speed = 0; m::Vec3 pull{}; };`:

[Grab] fYankLookBackSeconds: each frame's speed of the hand in the room and the palm's velocity, the last few tenths of a
second, so a pull that's over as the grip opens still counts; and the fastest of the hold, for the log.

**Line 698**, after `melee::Cooldowns g_footTrips;`: [Grab] bFootTrip: by fFootTripCooldownSeconds

**Line 700**, before `struct Slow`:

[Grab] bHeavySlows: the player's speed cut by what's held. HIGGS (UpdateSpeedReduction, ModSpeedMult) and ROCK
(applyPlayerSpeedReduction, for FO4) do it the same way: a temporary modifier on SpeedMult, then the carry weight nudged up and back
so the game takes the new speed. `applied` is what's on the player now, so each change is the difference and is undone exactly.
Neither takes it off for a save; here PreSaveGame and PreLoadGame do. Under g_mutex.

**Line 707**, after `float start = 0;`: the cut when the last thing was let go, fading from there

**Line 708**, after `float since = 0;`: seconds since then

**Line 709**, after `float kg = 0;`: held last frame

**Line 710**, after `float saidAt = -1;`: when the log last said it

**Line 711**, after `bool  saving = false;`: PreSaveGame to PostSaveGame: none on the player

**Line 715**, before `float PickUpStrength(float a_kg)`:

The pulse when a_kg is picked up: [Grab] fHapticStrength, or with bHapticByMass HIGGS's from the mass.

**Line 728**, before `void SetSlow(float a_percent, const std::string& a_why)`:

a_why for the log, or empty for none.

**Line 744**, before `void UpdateSlow(RE::hknpBSWorld* a_world, float a_now, float a_dt)`:

Each frame: what both hands hold, a thing in both hands or a body dragged by both counted once, and the cut from it.

**Line 780**, before `if (!newKg && (target > 0) == (g_slow.applied > 0) && std::fabs(target - g_slow.applied) < 0.25f) return;`:

Every quarter of a percent, so a fade isn't a change each frame; all the way to none, and back on after a save.

**Line 791**, before `std::atomic<std::uint32_t> g_heldDown[2]{};   // the live form each hand holds a part of; 0 none. The hook runs on AI threads`:

The constraint goes before its data or the anchor does. a_world is the one they're in, which g_world keeps alive.
[Grab] bKnockedStaysDown: a knocked-down NPC a hand holds doesn't get up. PLANCK's preventGetUpWhenRagdollIsGrabbed,
resetKnockedDownTimerWhenRagdollIsGrabbed and resetFallStateWhenRagdollIsGrabbed (docs/PLANCK.md row 6), their design; the
places are this game's. The knock-state update (2232385) gets an NPC lying in knock state 1 or 3 up when 2230116 says its
torso is slow enough (squared speed under 0.025 Havok units), or when its down timer runs out: the middle-high process's float
at +0x430 (CommonLib's bleedoutTimer), set from fExplosionKnockStateExplodeDownTime (15 s) as it goes down and counted down
each update. Its call at +0x295 answers "not slow enough" for an NPC a hand holds, the timer starts again, and so does its
fall, as the update does going down (the controller's fall start, from 2226260, and its fall time): carried down a slope
and let go, it isn't hurt as if it had fallen.

**Line 845**, before `template <class F>`:

Each body under a 3D in this world: an actor's ragdoll has one for each part.

**Line 866**, before `bool KnockedDown(RE::Actor* a_actor)`:

The part of a dead actor nearest the palm, in reach. Under the cell's lock only the actors are gathered (LooseAbout's reason);
their 3D and bodies are read after. Parts with no mass to move (fixed, or keyframed) don't count. A part's bounding sphere can be
far bigger than it (55 units on a 6.5 kg part, drg2), so it's taken as a line: from its bone's joint through its centre of mass to
as far again. Its point nearest the palm is what's held, and the palm's distance from it, less kLimbUnits, is its gap.
[Grab] bKnockedDown: a live actor the engine has as a ragdoll now, knocked down: its bodies move by physics as a dead one's do
(PLANCK's and HIGGS's grab of a live NPC lying down; the user's answer to 27c question 2). Not knock state 7, a feral ghoul's
legless crawl, which is animated (SoftBody.cpp's EnginesRagdoll), nor a downed essential NPC. Nor 5 and 6, queued to get up and
getting up: there the engine brings the body back to its feet, and a raider held in 5 rose 49 units and pulled 90 off the palm
(knd9).

**Line 884**, before `RE::Actor* HeldByFurnitureNear(RE::hknpBSWorld* a_world, const m::Vec3& a_palm, float& a_gap)`:

[Grab] bOutOfFurniture: the nearest within fReachUnits of the palm of those only their furniture keeps from being held (sitting,
leaning, reading at a marker; softbody::HeldByFurniture), by its bodies, whatever their mass: in furniture they're keyframed.

**Line 932**, before `int solid = 0;`:

[Grab] bStanding: a living one on its feet counts once its body's solid ([Melee] bTouch makes it so with a hand near). Read
out of the cell's lock, as the rest are.

**Line 972**, after `const m::Vec3 point = a_what.point;`: on the part's line, nearest the palm (NearestLimb)

**Line 973**, before `drag.easing = false;`:

[Grab] fKnockedPullUnitsPerSecond: a knocked-down live one is taken where its part is, and the anchor brought to the palm at
that speed: joined at the palm from the start, the constraint snapped the head of a raider 119 units off to the hand in 0.13 s
and it flew off as it was let go (knd6, with fReachUnits 300).

**Line 1000**, after `if (a_what.part) drag.bone = a_what.part;`: [Grab] bStretchLetGo

**Line 1001**, after `if (a_what.part && softbody::IsTripBone(a_what.part)) drag.tripBone = a_what.part;`: [Grab] bFootTrip

**Line 1002**, before `melee::PainGrunt(static_cast<RE::Actor*>(a_what.ref.get()), "taken hold of");`:

[Melee] bPainGrunts: taken hold of, they grunt.

**Line 1013**, before `void KeepLimb(RE::hknpBSWorld* a_world, int a_side, const Xform& a_hand, float a_dt)`:

Each frame a limb's held: the anchor to the palm; let go if the limb's gone, or kept off the palm.

**Line 1023**, before `if (drag.standing && ref->IsActor() && !ref->IsDead(false) && static_cast<RE::Actor*>(ref.get())->knockState == 0) {`:

bStanding: a live one on its feet stays solid while it's held; let go if it can't be (it went into furniture, a paired
animation, ...). Knocked down, it's the engine's ragdoll now, held as bKnockedDown holds one.

**Line 1029**, before `else if (ref->IsActor() && !ref->IsDead(false) && !KnockedDown(static_cast<RE::Actor*>(ref.get()))) {`:

bKnockedDown: a live one getting up is the animation's again, its bodies keyframed: let go before the engine takes them back.

**Line 1034**, before `const bool trips = s.grabFootTrip && !drag.tripBone.empty();`:

[Grab] bFootTrip: PLANCK's foot yank. A foot (sFootTripBones) of a standing one pulled further than fFootTripUnits from
where its animation has it (PLANCK's GetBoneDisplacement: the held point on the body against the same point on the bone's
animated place) trips them: let go, knocked down, the foot given the hand's velocity as a yank's part is. Once each
fFootTripCooldownSeconds a one, started before the cost is asked, as PLANCK's is; with fewer than fFootTripActionPoints,
nothing. HIGGS holds a part where the hand met it; here it's brought to the palm first (fKnockedPullUnitsPerSecond), up to
fReachUnits and a limb's thickness, which isn't a pull: ftr6's take read 7.7 before any, from a palm 8.7 off. So the pull is
the change from the take's displacement moved to the palm (the palm against the held point's animated place). On its way
there, the palm's is read for the body's, so a pull that starts with the grip counts from the grip (a hand faster than the
ease would otherwise keep it on its way to the end).

[Grab] bStretchLetGo: any other part (a foot or calf too without bFootTrip) is measured the same way, against fStretchUnits: past
it the hold lets go, and with the hand at fStretchYankMetresPerSecond or faster in the room (the fastest of fYankLookBackSeconds,
as bYank's) it's a yank along the pull. A settler held by an arm walked off and the arm stayed at the hand, 1.4 m (the user's
play test of 28 November, Q7; of 29 November, Q2).

**Line 1053**, before `const bool walked = stretches && heldwalk::Walking(static_cast<RE::Actor*>(ref.get()));`:

[Grab] fStretchWalkingUnits: while the held walk walks them, the hand leads them, by the walk's speed over
fHeldWalkInfluence once they walk and by up to 250 units in the two seconds they take to start (hws2), so fStretchUnits
let go as the walk started (the user's play test of 29 November, 9 and 11; hws0 at 60 units let go too).
A fast pull past fStretchUnits still knocks them over (StretchActionWalked).

**Line 1075**, before `if (!drag.stretchHasBase || now < drag.stretchSettleUntil) {`:

[Grab] fOutOfFurnitureSettleSeconds: someone just let out of their seat by the game's quick stop stands up in their
animation over the next frames, so how far the held part is from it at the take keeps moving: the chair sitter was let
go 0.03 s after the take, 23.6 units "pulled" by nobody (the user's play test of 6 December, 27).

**Line 1086**, before `const m::Mat3 diff = m::Mul(m::Transpose(turn), limb.r);`:

The body's frame is taken for its bone's, as PLANCK's are: how far apart they are at the take.

**Line 1134**, before `if (ref->IsActor() && !ref->IsDead(false)) aggression::Held(static_cast<RE::Actor*>(ref.get()));`:

[Grab] bAggression: a living one held, this frame.

**Line 1136**, before `if (ref->IsActor() && !ref->IsDead(false) && !(a_side == 1 && g_drag[0].Any() && g_drag[0].ref.get() == ref)) {`:

[Grab] fLivingActionPoints: PLANCK's grabbedActorStaminaCost. Holding a living one costs action points a second (a hostile one
fLivingHostileActionPoints), 0.2 of it whatever its health and 0.8 by its share of its health (PLANCK's health influence);
with none left it's let go. Counted once for a body both hands hold.

**Line 1158**, before `if (drag.standing && ref->IsActor() && !ref->IsDead(false) && static_cast<RE::Actor*>(ref.get())->knockState == 0) heldwalk::Held(static_cast<RE::Acto`:

[Grab] bHeldWalks: a standing one walks to where the hand pulls it.

**Line 1183**, before `void ForgetAll()`:

With the world still there, things get back the filter they came with: one let go just before a door would otherwise keep the player's group until it's rebuilt.

**Line 1223**, before `bool HandBusy(int a_side, bool a_adjustOk = false)`:

With a_adjustOk, the adjust mode doesn't make it busy: the hand whose thing's hold is adjusted, or was till a moment ago.

**Line 1230**, before `const char* Unstashable(RE::TESObjectREFR* a_ref)`:

Why it can't go into the inventory, or nullptr if it can. What can't drops as before: things that move but can't be carried, a book that can't be taken.

**Line 1247**, before `bool AtStash(const Frame& a_frame, int a_side)`:

Is the hand behind the shoulder? Measured from the headset, so it moves with the head.

**Line 1259**, before `std::int32_t CountOf(RE::TESObjectREFR* a_ref)`:

How many the reference stands for: one, or a stack's count. The game's own reader (0x1402800f0) is what its activation passes on (0x140e00974):
extra data 0x24, a 16-bit count at +0x18, as ROCK also reads it, and 1 without one.

**Line 1269**, before `bool Stash(RE::hknpBSWorld* a_world, int a_side, const char* a_why = "at the shoulder")`:

Into the inventory through the game's own activation, as a press on it would: the message, the sound, scripts and stealing are the game's.
Its filter goes back first, since once it's taken its body goes with its 3D. True if it was taken; if not, it's still held, with our filter.

**Line 1297**, before `bool Equippable(RE::TESObjectREFR* a_ref)`:

[Grab] bTriggerEquips: a weapon or armour the stash would take. ROCK's trigger equip of a held loose weapon (GPL-3.0-only) is the
idea; none of its code.

**Line 1306**, before `struct StackSeen { const void* stack = nullptr; std::uint32_t count = 0; bool equipped = false; RE::BSTSmartPointer<RE::TBO_InstanceData> instance; };`:

The player's stacks of a_base, as they are: which stack, how many in it, whether it's on. Under the inventory's lock; the equip
manager mustn't be called under it.

**Line 1328**, before `bool EquipHeld(RE::hknpBSWorld* a_world, int a_side, float a_now)`:

Into the inventory as the stash puts it, then equipped as the quick menu equips (Quick.cpp's Toggle): the stack it went to, one
that wasn't there before or else one that grew. What the equip answers isn't whether it happened (Quick.cpp), so it's read back
a moment later. True if it was taken.

**Line 1355**, before `bool Usable(RE::TESObjectREFR* a_ref)`:

Food, drink or a chem, the stash would take.

**Line 1360**, before `bool Injectable(RE::TESObjectREFR* a_ref, const std::string& a_key) { return GetSettings().grabAidInjects && Usable(a_ref) && IsInjector(a_key); }`:

bAidInjects: one of the injectors, which is injected and not drunk.

**Line 1362**, before `bool Edible(RE::TESObjectREFR* a_ref, const std::string& a_key) { return Usable(a_ref) && !Injectable(a_ref, a_key); }`:

bMouthUse: the rest.

**Line 1365**, before `struct ModelBox`:

A held thing's model bounds on its 3D's world transform, as BoxGap takes them, its bounds' middle and its long side in the world.

**Line 1372**, before `constexpr std::size_t kMostPoints = 4096;`:

[Grab] bSeatByMesh, bTakeDrawsIn: the points of every shape under a_object whose points are on the CPU (not skinned), on a_top's frame,
a_top's own place left out, every so many for a big mesh so there are about kMostPoints. Culled shapes are left out.

**Line 1418**, before `bool MouthGap(RE::TESObjectREFR* a_ref, const m::Vec3& a_mouth, float& a_gap, m::Vec3& a_middle)`:

How far the held thing's model bounds are from the mouth, in units, and its bounds' middle in the world. False without its 3D.

**Line 1428**, before `bool ReadyToUse(RE::PlayerCharacter* a_me, Held& a_held)`:

A Stimpak's use answered false and did nothing with no weapon or fists out (aid4 to aid6), and worked with the 10mm or the fists drawn
(aid7, aid8, aid14); Med-X and RadAway were used with neither (aid15, aid16). So a Stimpak then stays in the hand, and the player's told once.

**Line 1440**, before `bool UseHeld(RE::hknpBSWorld* a_world, int a_side, float a_now, const char* a_where)`:

Into the inventory as the stash puts it, then used as the quick menu uses it (Quick.cpp's Use: not applied at once, and what it
answers isn't whether it was used), on the stack it went to. The count's read back 1.5 s later. True if it was taken.

**Line 1458**, before `const float health = HealthOf(me);`:

From a task on the main thread, as the quick menu's is (Quick.cpp's Choose). A Stimpak's use answered false and wasn't used from
here or from the task (aid4 to aid6); what it wanted was a weapon or the fists out (aid7), which ReadyToUse checks for.

**Line 1475**, before `void KeepAlone(RE::hknpBSWorld* a_world, int a_keeper, const char* a_why)`:

bTwoHands: one of two hands let go, or lost it; the other keeps it alone, its hold read again from where the thing is now, so it doesn't jump.

**Line 1490**, before `void Join(RE::hknpBSWorld* a_world, int a_side, const Xform& a_hand)`:

bTwoHands: a press in reach of what the other hand holds puts this hand on it too. Each hand's hold is read from where the thing is
now, so the two together put it where it is.

**Line 1527**, before `std::vector<Sibling> GroupWholeModel(RE::hknpBSWorld* a_world, RE::TESObjectREFR* a_ref, std::uint32_t a_body, std::uint32_t a_group)`:

[Grab] bGroupWholeModel: the other bodies of a_ref's model (a weapon's mod parts: the 28 Nov pipe pistol's magazine, receiver, grip
and scope, five bodies on one motion) take a_group with a_body. With a_body alone in the player's group it met its own parts: caught,
it hung 17 to 19 units off the palm for 2 s and was given up (pps3), and the user's 17:46 one juddered and landed on its own
receiver. Each one's own filter comes back from g_leaving first, as a_body's does. Not an actor's: its limbs are dragged, not taken.

**Line 1555**, before `void LeaveSiblings(const std::vector<Sibling>& a_siblings, float a_until, bool a_letGo)`:

Each of a_siblings' filters back after a_until, by g_leaving.

**Line 1567**, before `auto& other = g_held[1 - a_side];`:

In the other hand already: with bTwoHands, and in reach, both hold it; otherwise it changes hands. Just let go: what it had
before stays what it goes back to.

**Line 1595**, after `if (ModelBox box; BoxOf(a_what.ref.get(), box)) {`: bFingersClose: the model's bounds, kept on the body

**Line 1614**, before `const float span = m::Length(m::Sub(HeldAt(InHavok(a_hand), held.inHand).t, thing.t));`:

How far it comes, in Havok's metres; with [Grab] bPullTimeByDistance, HIGGS's time for that, and the top speed that flies it
in that time (along the arc, its length over the time). A caught thing (iPullMode 3) comes in a_inSeconds.

**Line 1634**, before `held.inside = inside;`:

Its long side, from its base form's bounds turned as its model is in the world, then into the body's own axes.

**Line 1656**, before `held.key = KeyOf(a_what.ref->GetObjectReference(), held.name);`:

bSavedHolds: over to the hold saved for its base form, in fHoldEaseSeconds, or on the way when it's pulled, instead of being presented.

**Line 1676**, before `if (s.grabAidInjects && !held.easing && !held.presenting && IsInjector(held.key)) {`:

bAidInjects: an injector with no saved hold, and not presented by the pull, turns its long side along the grip line, its centre of
mass kept where it is: a syringe's grip, whichever end down it comes. A saved hold chooses the end.

**Line 1701**, before `if (s.grabPullSeats && a_what.pulled && !saved && held.modelKnown) {`:

bPullSeats: a thing pulled, with no saved hold, is brought in front of the palm instead of through it, so the fingers can close round
it: its bounds, as they'll end up in the hand, moved along the way the palm faces till all of them are fSeatUnits off the hand's bone.

**Line 1711**, after `const bool byMesh = s.grabSeatByMesh && !held.modelPoints.empty();`: [Grab] bSeatByMesh

**Line 1713**, before `int slabPoints = 0;`:

[Grab] fSeatSlabUnits: the points where the hand closes, not a wider part past it.

**Line 1728**, before `if (s.grabTakeDrawsIn && !a_what.pulled && !saved && !held.easing && !held.modelPoints.empty()) {`:

[Grab] bTakeDrawsIn: a thing taken in reach, with no saved hold, comes over fHoldEaseSeconds till the point of its model nearest the
palm is fSeatUnits in front of it, as HIGGS brings what's grabbed to the palm, instead of being held where it was met, which could
be a hand's width off, the fingers closing on nothing (the user's play test of 2026-11-27, F10 18:44:03: "stops at the second stage
of the grab, rather than being gripped by the player's hand").

**Line 1753**, before `std::string bodies;`:

Every body of what's taken: its collision objects' under its model, and the physics system's own list (hknpPhysicsSystem
+0x20 the body ids, +0x30 the constraints, after the world at +0x18 that BodyIdOf reads). The 28 Nov play: a pipe pistol
held by one body juddered, and the body it landed on later was another of its own.

**Line 1781**, before `float ThrownWeight(RE::TESObjectREFR* a_ref, float a_kg, const char*& a_what)`:

[Grab] bThrownNoise: a thing let go is watched till it lands. Its velocity to start with is what Let has just set, so the jump from
the hold's to the throw's isn't taken for a landing.
[Grab] bThrownByWeight: a thing's weight, the game's (TESWeightForm::GetFormWeight, what the Pip-Boy shows) for an item a
base of which can be carried, else its physics mass, fThrownWeightPerKg a kilogram (a movable static's). a_what says which.

**Line 1821**, before `void ChargeThrow(Landing& a_l, float a_speed)`:

[Grab] bThrownByWeight: a throw of the hand's, fast enough to hurt (fHurtLeastSpeed), hurts by the thing's weight and the player's
Strength, and costs action points by them (fThrownActionPointsPerWeight). Short of them, it takes what's left and hurts by their
share of the cost. A slower let-go (a put-down) costs nothing and hurts as bThrownHurts does alone, as does a body or part of
someone (no weight of the game's; its parts' masses are Havok's).

**Line 1852**, before `rays::Hit LandedOn(const Landing& a_l, float a_dt)`:

What it landed on: a ray from its centre last frame along the way it was going, as far as it went in the frame twice over and
its own size. The ray may start inside the thing itself; then it goes again from past that.

**Line 1866**, before `void Damage(RE::TESObjectREFR* a_ref, float a_damage, float a_now)`:

[Grab] bThrownBreaks: damage to a reference's destruction, queued for the game's main thread to apply. The game's own function
(2229197, 0x140c461e0) on the TaskQueueInterface (2698331, CommonLibF4's singleton): (queue, ref, damage, attacker, bool). Its two
callers in the exe, the Papyrus DamageObject functor (0x1411503b0) and 0x1406a66b3, pass no attacker; the functor's bool is
true, as here. HIGGS passes the player as the attacker, which may matter for ownership and crime: not done.

**Line 1883**, before `RE::TESForm* FormFrom(const std::string& a_text)`:

[Grab] bSmashGlass: a form from "plugin|id" (hex), or none.

**Line 1893**, before `struct SelfRef`:

[Grab] bSmashGlass: Papyrus's ObjectReference.PlaceAtMe (2253499): (vm, stack, self, form, count, persist, disabled, delete when
able), self as GameScript's RefrOrInventoryObj (the reference first). The VM is for its errors; it makes the reference by
2254270, called 0x229 in, and gives it back. An explosion's base placed so goes off there, as a script's does.

**Line 1917**, before `struct PiecesWatch`:

[Grab] bLog: the last smash's pieces, their 3D's scale logged once it's there (fSmashPiecesScale), within 3 s.

**Line 1940**, before `std::string WhyNoSmash(RE::TESObjectREFR* a_ref)`:

[Grab] bSmashGlass: whether a reference smashes, by its base's model (sSmashModels, sSmashNotModels). Not a persistent one
a master made, nor one in a quest's alias, which a quest or a script may still want, nor gear: clothes and armour (the eyeglasses' models are
GlassesGO.nif), weapons, ammo (the Thirst Zapper's Nuka-Cola bottles), books (the bottled messages) and keys.
Why not, or empty if it smashes: [Grab] bLog says it when one lands fast enough and stays whole.

**Line 1948**, before `const auto* const made = a_ref->GetFile(0);`:

The game makes every reference a plugin without the master flag made persistent, whatever its record says: NGVR's test
cell's (rfl2: 95 of 95, its plugin's records not persistent) and Weaponsmith Extended 2's in Sanctuary (rfl3: 6 of 6), while
Fallout4.esm's there are 35 of 216 and its loose things 0 of 7. So the flag says something only for a master's reference;
one in a quest's alias never smashes, whoever made it.

**Line 1968**, before `void Smash(RE::TESObjectREFR* a_ref, const m::Vec3& a_at, float a_speed)`:

[Grab] bSmashGlass: the glass sound at a_at (sSmashSound), the pieces there (sSmashPieces, an explosion), and the thing gone:
disabled, and one the game made (an FF form, dropped or placed) deleted once it can be, as a script's Delete. On the game's
main thread, from the landing watch.

**Line 1986**, before `float scaled = 1.0f;`:

[Grab] fSmashPiecesScale: VertibirdGlassExplosion's pieces are a vertibird's windows, about five times a bottle's (the user's
play test of 30 November, 14). Its reference made smaller before its 3D comes, the explosion's own scale with it.

**Line 2007**, before `void LookAtDamaged(float a_now)`:

For the log: a second after the damage, whether the reference is still there and has the same 3D.

**Line 2020**, before `struct HurtLog final : RE::BSTEventSink<RE::TESHitEvent>`:

[Grab] bThrownHurts with bLog: the game's own hit event for the hit made, so the log shows whom the game takes as the hitter
(its cause, the HitData's aggressor) at the consumer, not only what was written.

**Line 2040**, before `RE::NiPointer<RE::Actor> Struck(RE::PlayerCharacter* a_me, const Landing& a_l, const m::Vec3& a_v, const m::Vec3& a_at, bool a_over = false, m::Vec3* `:

[Grab] bThrownHurts and bThrownPushes: whom a landing the ray didn't name struck. The ray goes from the thing's centre, and a typewriter strikes a
capsule with a corner its centre passes by (trs2: the raider pushed 57 units back, no landing on him), or meets the head
(lpt5: at z 122, its way changed 0.93 across and 0.92 up). Someone living whose upright body the thing's centre is within its
size of, and whom its change of way across the ground points away from. Low by their feet, at least as much across as up: the
floor turns a thing more up than across (trf2: 1.33 across, 1.10 up, the thing against the raider's legs). And touching them:
a ray from its centre to their middle at its height meets them first, within its size, so a wall or a counter beside someone
that the thing hit doesn't name them.
a_over (a throwable's, [Throw] bThrownAsObjects): one that isn't touching them level is looked for toward their chest too, so one that
glances off the top of a head counts: a ray level from there passes over them (objd). a_point: where toward them it was found.

**Line 2102**, before `bool Hurt(RE::PlayerCharacter* a_me, RE::Actor* a_target, RE::TESObjectREFR* a_thing, const Landing& a_l, const rays::Hit& a_hit, float a_speed, const`:

[Grab] bThrownHurts: PLANCK's ApplyPhysicsDamage in the game's own steps, as the character controller's collision handler (2230727)
takes them for a thing that hits someone: HitData's constructor (2236839), its fill from a physical hit (2236850: the hit's place,
the thing's normal and velocity in units, its collision object, as DamageImpactData lays them out), the target's hit (2231111,
when there's health damage) and the destructor (2236841). The handler's damage (2208698) is a step by mass, 0 under
fPhysicsDamage1Mass (20 in Fallout4.esm), times 1 + fPhysicsDamageSpeedMult a unit a second past fPhysicsDamageSpeedMin (500), else
0. It leaves the aggressor unset (bar Skyrim's telekinesis property, 0xcb2f): PLANCK makes it the player, so does this. Where the
handler hits on its own this adds nothing: whether it's this or the game's, the throw's hurt someone. True once it's done.

**Line 2131**, before `const float ownUnits = std::max(units, m::Length(a_l.v) / kHavokPerUnit);`:

The game's own goes by its own reading of the hit: its speed against them or its own, whichever is more, so as never to
hurt twice (trf1: 448 against the falling raider, 585 its own, and the game's own had hit).

**Line 2141**, before `float damage = 0;`:

[Grab] bThrownByWeight: by its weight and the thrower's Strength, times the share of the throw's cost paid, less what the game's
own physics damage does where it hurts too (by the physics mass, so the two add up to the weight's).

**Line 2146**, before `const float own = gameOwn && !g_massHookOn ? planck::ThrownDamage(a_l.kg, ownUnits, mass1, damage1, heavy, speedBase, speedMult, least) : 0.0f;`:

Without the hook on the game's own (above), it hurts too, a hit at least this much each frame they touch.

**Line 2185**, before `static_assert(offsetof(RE::HitData, aggressor) == 0x40);`:

The aggressor's handle is the player's reference handle: one handle space, and the library's ActorHandle from a pointer
doesn't build. HitData's +40 is the handle's 32 bits alone.

**Line 2208**, before `void WatchLandings(RE::hknpBSWorld* a_world, RE::PlayerCharacter* a_me, float a_now, float a_dt)`:

Each frame: a frame's change in velocity of fLandChange or more is a landing. The speed it's taken at is last frame's against
what the ray finds it landed on (nothing found is the ground, still). On someone, nothing: HIGGS leaves actors out too.
SetActorsDetectionEvent (2231738) is what Papyrus's CreateDetectionEvent calls, from a VM thread; this is the game's main thread.

**Line 2217**, before `const auto self = l.ref.get();`:

Still its reference's own body. A freed slot can keep its id and shape: a lunch box's destruction swapped its body out
and the watcher read a freed motion (brk1, a crash 1.5 s after the damage).

**Line 2235**, before `const bool quiet = a_now < l.quietUntil;`:

bThrownHurts and bThrownPushes look at every landing till the throw's met someone: let go, the palm kicks a thing as it
parts, a landing that would keep the one on someone 0.05 to 0.19 s later quiet (trl3, trf1).

**Line 2241**, before `const bool parting = changed && !hit.hit && a_now - l.from < s.grabLandPartingSeconds;`:

[Grab] fLandPartingSeconds: the palm kicks a thing as it parts, 3 to 28 ms after the let-go in mid-air with nothing under
the ray. Taken as a landing, bThrownBreaks damaged the thing as it left the hand and ended the watch, so its real landing
made no noise and broke nothing (trs9, the user's INI).

**Line 2257**, before `const auto struck = forSomeone && !onHand && !onSomeone ? Struck(a_me, l, v, at) : RE::NiPointer<RE::Actor>{};`:

bThrownHurts: whom the ray missed but the thing struck, as someone for the noise and the breaking too (lpt3 made both).

**Line 2287**, before `if (s.grabThrownPushes && !l.pushed && !onHand && (onSomeone || struck)) {`:

[Grab] bThrownPushes: the body part it met is pushed along its way, as a blow's is with [Melee] bSoftBody, by its momentum:
fPushMomentum kilograms metres a second pushes as a blow of fSoftBodyDamageRef. Once a throw.

**Line 2301**, before `const bool fastGlass = !quiet && s.grabSmashGlass && !onHand && speed >= s.grabSmashLeastSpeed;`:

[Grab] bSmashGlass: glass by its model's name that lands this fast smashes, on someone too (after the hurt), not on a
hand (the user's play test of 29 November, Q1: a glass sound, pieces, and the bottle gone). Not damaged by bThrownBreaks
first, which ends the watch.

**Line 2309**, before `if (!quiet && s.grabThrownBreaks && !bySomeone && !onHand && speed >= s.grabBreakLeastSpeed) {`:

bThrownBreaks: HIGGS's rule. What it lands on is damaged if this is at least as heavy (a static reads as too heavy to
lift), and this always is. What it lands on isn't this: the ray started past it.

**Line 2330**, before `constexpr float kHavokGravity = 9.81f * m::kUnitsPerMetre * kHavokPerUnit;`:

iPullMode 3. Havok's gravity, its metres a second squared (Throw.cpp's thr4 flight fits 9.3 to 10).

**Line 2333**, before `void Aim(RE::hknpBSWorld* a_world, const Launched& a_l, float a_now)`:

Within fPullAimSeconds of the flick it's given the velocity that brings it to its target in what's left of its flight
(HiggsLogic.h PullVelocity), with no spin. After that it flies on its own.

**Line 2348**, before `void Launch(RE::hknpBSWorld* a_world, int a_side, RE::TESObjectREFR* a_ref, std::uint32_t a_body, const m::Vec3& a_palm, std::uint32_t a_group, float `:

The flick sends it: woken, kept out of the player's way for its flight and the catch after (g_leaving gives its filter back, or a
catch takes it from there), and aimed at a_palm (units). Its flight takes HIGGS's time for the distance.

**Line 2381**, before `void StepLaunched(RE::hknpBSWorld* a_world, float a_now)`:

Each frame: the flicked things aimed, followed, and left alone once they're gone or fPullCatchAfterSeconds past their flight.

**Line 2418**, before `Candidate Catchable(RE::hknpBSWorld* a_world, const m::Vec3& a_palm, int& a_from)`:

A flicked thing within fPullCatchUnits of a_palm (units), the nearest; a_from says which hand flicked it.

**Line 2444**, before `if (auto& other = g_held[1 - a_side]; g_two.on && other.Any() && other.body == held.body) {`:

bTwoHands: the other hand still has it. It isn't thrown or given its filter back; the other keeps it, with how it's been moving.

**Line 2455**, after `bool handThrow = false;`: [Grab] bThrownByWeight: the hand's own throw, which may cost action points

**Line 2456**, before `m::Vec3 spin{};`:

Either way it's set: what it's been told last may be the top speed, pressing it into the floor, and that would go with it.

**Line 2458**, before `const bool justArrived = a_throw && !held.pulling && s.grabPullForgetsSpeed && held.arrivedAt >= 0 && a_now - held.arrivedAt < s.grabThrowSeconds;`:

[Grab] bPullForgetsSpeed: let go within fThrowSeconds of a pull reaching the hand, it drops beside the player. A throw reads
the body's last fThrowSeconds (0.1), and a pull "arrives" a few units short and closes them fast, so a grip opened just
after a catch threw it at the pull's speed from a still hand: 848 a second 0.03 s after (ppl2), 814 with that reading
started over at the arrival (ppl4); the user's pipe pistol flew off past them.

**Line 2468**, before `const m::Vec3 moving = held.recent.Velocity(s.grabThrowSeconds);`:

[Grab] bThrowLikeGrenades: [Throw] fStrength, the grenades' multiplier, in place of fThrowScale. bThrowEased: less of it
below [Throw] fFullSpeed, as a grenade's (0.1 of it at rest), so a gentle let-go isn't three times the hand's speed.
bThrowFromPlayer: the multiplier on the hand's speed beside the player's, the player's own added back as it is, so a
thing let go running isn't thrown at three times the run.

**Line 2485**, before `const float turn = m::Length(held.spin);`:

HIGGS's spin (row 13): a share of it, cut so the centre of mass goes round the palm no faster than fThrowSpinMost.

**Line 2497**, before `if (g_player.Known()) v = m::Scale(g_player.velocity, kHavokPerUnit);`:

bPullCatchLetDrops: let go in the catch's last stretch, it goes as the player does, and drops beside them. The 28 Nov
play: a pipe pistol caught 61 units off came at 715 a second, the grip opened 0.04 s later, and it flew on past.

**Line 2501**, before `const auto* const motion = MotionOf(a_world, *BodyOf(a_world, held.body));`:

bPullLetKeepsSpeed: let go on its way to the hand, it goes on as it was going.

**Line 2539**, before `if (g_two.on && a_side != g_two.first && !(g_held[g_two.first].Any() && g_held[g_two.first].body == held.body))`:

bTwoHands: the second hand doesn't drive it. It lets go if it's pulled further than fTwoHandsBreakUnits off its place for fBreakSeconds.

**Line 2554**, before `if (held.pulling) held.pullFor += a_dt;`:

bPullPresents: turned on the way, from as it was in the hand to presented, its centre of mass kept at the palm.

**Line 2562**, before `const auto ease = [&](float a_share) {`:

bSavedHolds: over to its saved hold.

**Line 2576**, before `if (auto& second = g_held[1 - a_side]; g_two.on && a_side == g_two.first && second.Any() && second.body == held.body) {`:

bTwoHands: where the two holds together put it.

**Line 2586**, before `const m::Vec3 pA = hands::Inverse(held.inHand).t, pB = hands::Inverse(second.inHand).t;`:

The thing's line between the two places against the line between the hands, and how far each hand is from its place.

**Line 2603**, after `held.arrivedAt = a_now;`: [Grab] bPullForgetsSpeed

**Line 2621**, before `Xform target = wanted;`:

A flick's pull goes by way of the arc: the place on it for now, where the hand wants it at the end. The servo can go twice the
arc's own speed, so it keeps up with a hand that moves.

**Line 2629**, before `const m::Vec3 span = m::Sub(wanted.t, held.arcFrom), off = m::Sub(now.t, held.arcFrom);`:

How far above the straight line from where it set off to the hand it is, where it is along that line.

**Line 2640**, before `const float share = held.pulling ? 1.0f : HeavyShare(MassOf(MotionOf(a_world, body)), s.grabLightKg, s.grabHeavyLeast);`:

Heavy things lag: less of the top speed, and less of the turn each frame. A pull keeps its own speed, or a heavy one would run out of time.

**Line 2642**, before `const bool keepUp = ((s.grabKeepUp && !held.pulling) || (s.grabPullKeepsUp && held.pulling && !arcing)) && g_player.Known();`:

bKeepUpWithPlayer: the top speed is how fast it goes beside the player, not over the ground. Not for a pull.
bPullKeepsUp: a pull that isn't an arc, too: its speed is beside the player, so it arrives while they run.

**Line 2645**, before `const bool lead = s.grabLead && !held.pulling && g_player.Known();`:

bLeadWithPlayer: the player's own velocity on top, so it moves with the player in the step that moves the player, not a step
behind; toward the hand at no more than the top speed beside the player, as bKeepUpWithPlayer has it.

**Line 2656**, before `held.drivenChange = held.driven && !held.pulling ? m::Scale(m::Sub(v.linear, held.drivenLinear), 1.0f / kHavokPerUnit) : m::Vec3{};`:

bCarryContents passes this frame's change on to what rests on it: the same change, in the same physics step.

**Line 2673**, before `if (s.grabSavedHolds) REX::INFO("grab: hand {} holds {} as {}, wanted as {}", a_side, held.key, hands::GripText(GripOf(a_side, HeldIn(InHavok(a_hand),`:

Where the body is in the hand, as the adjust mode and NGVR-Holds.ini have a hold: what its saved hold is checked against.

**Line 2679**, before `void CarryContents(RE::hknpBSWorld* a_world, const m::Vec3& a_room, const m::Vec3& a_playerAt, float a_now)`:

[Grab] bCarryContents: loose things resting on or in a held thing (RestsIn, against its model's bounds as it is now) are given the
held thing's own change of speed this frame, as Drive sets it for the same physics step, so they go along with it as the player
moves. HIGGS's container physics (GetContainedRigidBodies and its player-space bodies, GPL-3.0) is the idea; none of its code. Its
test casts each body's shape down onto the container; the bounds here need no new game function. Only the linear velocity is
changed: SetBodyLinearVelocity (2277671, 0x141872860) calls 0x14125f060, which compares the new one against the motion's +0x40, the
linear velocity NGVR reads (kMotionLinear), and leaves the spin alone.

**Line 2688**, before `const auto driver = [](int a_side) {`:

The hand that drives a held side's body: with both hands on one thing, the first.

**Line 2693**, before `const auto kickOf = [&](int a_side, m::Vec3& a_change) {`:

Its change this frame, in units a second; fCarryMostChange: a frame whose change is a spike passes on no more than this.

**Line 2699**, before `struct Carried { std::uint32_t body; int side; float seen; RE::ObjectRefHandle ref; };`:

A thing stays carried kCarryLinger after it was last seen resting, so a change and the one that takes it back both reach it
even if the first moves it out of the bounds: as HIGGS's player-space bodies get last frame's added velocity taken off.

**Line 2710**, after `if (side == 1 && g_held[0].Any() && g_held[0].body == held.body) continue;`: both hands on one thing: once

**Line 2742**, before `static int s_lines = 0;`:

The log's proof: each frame with a change of speed to pass on, where each carried thing is on the held thing's own axes and
how fast it's going beside it, up to 400 lines a time things are carried.

**Line 2834**, before `m::Vec3 from = a_at;`:

As the pathing's rays go: they meet the world and nothing that moves, the thing itself among them (as its own layer goes, the ray
began inside it, and starting again past it skipped the floor just under it: objs).
Water and boxes only the pathing minds are gone through.

**Line 2871**, before `const bool landed = Landed(l.v, now, GetSettings().grabLandChange);`:

A fast one can be through them between two physics steps, its way unchanged: then whom its middle passed.

**Line 2896**, before `auto at = BodyOf(world, id)->m_transform;`:

The body needn't be its root's: it's moved by what the root has to be.

**Line 3002**, before `if (!callsite::CallsTo(2230727, 0x155, 2277946)) {`:

bThrownByWeight: the collision handler's mass of the thing it's met, before its physics damage (above HookedPhysicsMass).

**Line 3013**, before `static REL::Relocation<const char* const*> downTimeName{ REL::ID{ 620845 }, 0x10 };`:

bKnockedStaysDown: the knock-state update's call to its "slow enough to get up?", and the down time's setting, by its name.

**Line 3073**, before `static const RE::BSFixedString& s_loading = Forever<RE::BSFixedString>("LoadingMenu");`:

Through a door or a coc there's no PreLoadGame, and references are being made and freed all the while, so their 3D isn't to be read.

**Line 3090**, before `bool clear = false, over = false;`:

[Grab] fLeaveClearUnits: clear of the player, it's solid at once. Held things are in the player's group too (Take), so one
let go over another still in hand fell through it (item 31).

**Line 3100**, before `for (const auto& h : g_held) {`:

[Grab] bLeaveOverHeld: or over what a hand still holds, within the two's sizes across the floor and above its middle. A
plate is held close, inside fLeaveClearUnits, and a can let go onto it still fell through (the user's play test,
2026-11-19, item 13).

**Line 3126**, before `m::Vec3 roomAt{ me->data.location.x, me->data.location.y, me->data.location.z };`:

bKeepUpWithPlayer: the player's movement this frame, as the camera root's place, which the hands are placed from
(hands::WorldHand), as HIGGS takes the room node's. This early in the frame it isn't the player's place: the game has the root
behind the player at a run, swaying, till Camera.cpp's ApplyHeadset sets it after. Stepped whether they're on or not.

**Line 3139**, after `const bool pressedDown = (buttons & kGrip) != 0 && !throwing::OwnsGrip(side);`: [Throw]'s grip isn't a grab

**Line 3142**, before `const bool adjusting = g_adjust.active && g_adjust.side == side && held.Any() && held.body == g_adjust.body;`:

bSavedHolds' adjust mode: the thing whose hold is adjusted stays in the hand with the grip let go, and after, till the grip's
pressed again. The adjust mode doesn't make that hand busy, as it does the hands otherwise.

**Line 3152**, before `const bool alone = held.Any() && !g_two.on;`:

Held behind the shoulder, a tap says letting go would put it away; and letting go there does.
bTwoHands: with both hands on it, it isn't put away, equipped or used.

**Line 3163**, before `const bool trigger = (buttons & kTrigger) != 0;`:

bTriggerEquips: the trigger takes a weapon or armour held and equips it. The press stays from the game till it's let go.

**Line 3172**, before `if (s.grabMouthUse && alone && !held.pulling && tracked && !busy && Edible(held.ref.get().get(), held.key)) {`:

bMouthUse: food, drink or a chem held at the mouth, steadily, a moment, is used.

**Line 3197**, before `if (alone && !held.pulling && tracked && !busy && Injectable(held.ref.get().get(), held.key)) {`:

bAidInjects: an injector held against the torso or the other forearm, pointing into it, a moment, is used.

**Line 3203**, before `m::Vec3 back = m::Column(head.r, 2);`:

The torso hangs straight down from behind the eyes. Looking straight down there's no telling behind, so it hangs from them.

**Line 3246**, after `if (tracked) {`: [Grab] bYank: the hand's speed in the room, and the palm's velocity in the world for the pull's way

**Line 3247**, before `const auto& raw = frame.hand[side].rawPos;`:

bYankUndamped: the controller as it is, as the flick reads it, not as [Hands] bHandDamping steadies it, which lags a
quick pull and takes off its peak. A frame SteadyHands hasn't seen has none.

**Line 3262**, before `RE::NiPointer<RE::TESObjectREFR> yanked;`:

PLANCK's GetDesiredGrabbedActorAction, the let-go case: a standing one let go by a hand moving faster than
fYankMetresPerSecond in the room is yanked, after the grip's constraint is gone.

**Line 3273**, before `for (const auto& mo : d.moments)`:

fYankLookBackSeconds: the fastest of the last moments counts, with the palm's way then. 0: the let-go's alone, PLANCK's.

**Line 3300**, before `const auto& raw = frame.hand[side].rawPos;`:

[Grab] bFlickUndamped: the flick reads the controller as it is, not as [Hands] bHandDamping steadies it, which lags a quick
move and takes off its peak. A frame SteadyHands hasn't seen has none.

**Line 3307**, before `if (s.grabPullMode == 3 && down) {`:

iPullMode 3: a press, or one up to fPullCatchLeewaySeconds before, with a flicked thing within fPullCatchUnits of the palm
catches it, pulled the rest of the way into the hand; with bPullCatchHeld, so does the flicking hand's grip held from the flick.

**Line 3331**, before `const m::Vec3 velocity = pending.hand.Velocity(s.grabFlickSeconds);`:

bFlickUp: up is the tracking space's y. bFlickAway: the hand's velocity turned into the game's axes, along the line from the
thing's centre to the palm.

**Line 3376**, before `const Candidate what = LookFor(world, side, palm, hand, true);`:

Looked at afresh on the press, whatever the last look said, since that may be a few frames old.

**Line 3378**, before `if (s.grabPullMode == 3) {`:

iPullMode 3: a press while this hand's flicked thing is still on its way, or on any flicked thing on its way, isn't a new
lock: it catches the thing if it comes within fPullCatchUnits in fPullCatchLeewaySeconds. Once its flight's time is up,
a press locks as ever.

**Line 3395**, before `if (s.grabBodies) {`:

[Grab] bBodies: a dead body's part in reach, unless something loose is nearer.

**Line 3404**, before `if (s.grabStanding && s.grabOutOfFurniture && (!what.ref || what.pulled)) {`:

[Grab] bOutOfFurniture: someone in reach that only its furniture keeps from being held is let out of it at once, by the
game's own quick stop (Actor::StopInteractingQuick, as for an actor whose chair unloads), on the game's thread; the grip
held takes them as they come free.

**Line 3433**, before `auto& pending = g_locked[side];`:

Locked: the dot stays on it, and a flick pulls it.

**Line 3453**, before `if (auto& out = g_outOf[side]; out.form) {`:

[Grab] bOutOfFurniture: the one this press let out of its furniture, taken once its body's solid.

**Line 3477**, before `if (++g_scan[side] >= s.grabScanFrames) {`:

While it's up, whether a press would pick something up, so that the game doesn't see that press at all.

**Line 3481**, before `if (s.grabPullMode == 3) {`:

iPullMode 3: a flicked thing near enough to catch has the dot.

**Line 3493**, before `for (int side = 0; side < 2; ++side) {`:

[Grab] bFingerHint: the curl each hand's fingers are given before the grip, and just after a let-go.

**Line 3509**, before `const RE::NiPointer<RE::TESObjectREFR> left = g_markRef[0].get(), right = g_markRef[1].get();`:

[Grab] bHighlight: what each hand's dot is on, lit by the game's own highlight; a hand with nothing of the grab's lights the
holotape its grip would take ([Pipboy] bTapeLit), which the grab doesn't hold, having no physics.

**Line 3528**, before `{`:

bFingersClose: where each held thing's bounds are in its hand, from the hold it's meant to be in, which doesn't lag as the thing
does and is already where a pull will bring it.

**Line 3538**, before `if (Xform hand; g_two.on && g_two.known && hands::WorldHand(side, hand)) out.inHand = Compose(HeldIn(hand, InUnits(g_two.target)), held.modelInBody);`:

bTwoHands: where the two holds together put it, which is neither hand's own hold.
