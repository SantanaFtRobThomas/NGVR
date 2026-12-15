# Comments from src/Melee.cpp

Every comment taken out of `src/Melee.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Melee.h"`:

Melee.cpp - a swing that lands where it touches. See HANDOFF, "Melee".

Each frame a weapon is out and moving fast enough, rays go from where its far end and its middle were to where they are now, and along it as it is
now. A ray that ends on a living actor lands a blow through the game's own function, the one its hit frame calls for each target it finds, so damage, perks, sneak attacks,
crimes, hit reactions and sound all stay the game's.

**Line 42**, before `void LandBlow(RE::Actor* a_me, RE::Actor* a_target)`:

Actor's melee hit on one target: (attacker, target, equip index, the projectile if a thrown thing). The hit frame's own target loop calls
it at 0x140cd5564 and 0x140cd55a7. It makes the HitData at 0x140e36ad0 and queues DoHitMe.

**Line 58**, after `Striker   g_heldStrikers[2];`: [Grab] bHeldHits: what each hand holds

**Line 59**, after `float     g_heldSince[2]{ -1, -1 };`: [Grab] bHeldHits: when each hand's held thing was first seen as held, -1 for none

**Line 60**, before `Striker   g_heldCarried[2];`:

[Grab] bHeldHits: the held line as the hand carries it, fixed in the hand's frame once the hold settles. A swing is the hand's as
well as the body's: someone walking into what's held pushes it about in the hand, which read as a 2.4 m/s swing (hhN3).

**Line 65**, before `float     g_handPeak[2]{};`:

The carried line's fastest in the last 0.1 s, and when: the body follows the hand a frame or more behind, so the two don't peak in
the same frame (hhN5: the hand 10.5 m/s, then the body 6.7 with the hand 1.6).

**Line 72**, after `Cooldowns g_shoves;`: [Melee] bShove's, by fShoveCooldownSeconds; a hand letting go of someone starts it too (LetGoOf)

**Line 73**, after `Cooldowns g_shoveLogs;`: bLog's "no shove" lines, one a target each fShoveCooldownSeconds

**Line 74**, after `Cooldowns g_thrustLogs;`: [Melee] bLogThrusts' lines of a touch too slow to hit, or within the cooldown, one a target at a time

**Line 76**, before `struct TipPlace`:

[Melee] bShove's speed: each hand's tip over the last kShoveWindowSeconds or a little more, its places carried along with the
camera root and its turns. One frame's can be a step of a centimetre in a frame of a millisecond or two, which reads as metres a
second: the harness's fake hand stepping without bHandDamping did it (swn0, 11.3 m/s from a hand moving at 0.2). The window
slides, so a push is measured as it meets someone, not a window late (apc4 missed with a window that only ended every 1/30 s).

**Line 86**, after `m::Vec3              g_pivotWas{};`: the places are carried by the camera root's moves, so the speed is the hand's in the room, as

**Line 87**, after `bool                 g_pivotHave = false;`: PLANCK's: the root's height jumped 8.5 units between frames in swn5, and shoved

**Line 91**, before `const auto g_start = std::chrono::steady_clock::now();`:

The cooldowns' clock: seconds since the plugin loaded.

**Line 95**, before `bool StaggerLikeGame(RE::Actor* a_target, int a_level, float a_direction, RE::BGSAction* a_action, bool& a_already)`:

[Melee] iShoveStagger: the game's own stagger, as its hits make one (ID 2230135, 0x140c92870 in 1.11.240). It takes a level, 1
(small) to 4 (extra large), the action and a hit, which may be null. It refuses an actor staggered already (ActorState +0x134
bit 9) or dead, sets staggerMagnitude in the graph and the high process (ID 2231846), performs the action, and marks the actor
staggered. FO4's staggerMagnitude is that level: PLANCK's 0.35, Skyrim's share of 1, was less than the smallest, and the user's
28 Nov shoves "staggered" with the settler not moving. The way is set first, as the game's own from a hit's source (ID 2231138):
the high process's (ID 2231844, which GetActorStaggerDirection reads), the graph's staggerDirection, and cHitReactionDir, the
quarter it's from (direction times 4 plus a half, mod 4).

**Line 123**, before `void Shove(RE::Actor* a_target, const m::Vec3& a_way, float a_speed)`:

[Melee] bShove: PLANCK's StaggerActor and UpdateActorShove. The game's stagger takes staggerDirection, a share of a turn from
where the actor faces (0 and 1 back, 0.5 forward), and staggerMagnitude, then the race's ActionStaggerStart; a refusal tries
ActionBumpedInto. a_way: the hand's way, in the world.

**Line 139**, before `const float way = s.meleeShoveStaggerMirrored && direction > 0 ? 1.0f - direction : direction;`:

bShoveStaggerMirrored: the game's stagger reads the way with its sides swapped. The raider facing south, pushed east
from its west: 0.25 took it 73 units west (shs2), 0.75 74 east (shs5); pushed north from its front, 0 took it 74 north
(shf0). So a turn the other way: 1 less the share.

**Line 158**, before `std::mutex g_gruntMutex;`:

[Melee] bPainGrunts: one a target each fPainGruntCooldownSeconds, from any thread that calls PainGrunt.

**Line 162**, after `std::vector<Said> g_saidLog;`: with bLog: each grunt's speaker is looked at again 0.5 s later, while its line plays; with

**Line 163**, before `float     g_scale = 1;     // during LandBlow`:

bPainGrunts off, the one handled, so a stagger's own voice shows

**Line 166**, after `bool      g_power = false;`: during LandBlow: [Melee] bTriggerPowerAttack, the striking hand's trigger held

**Line 167**, after `float     g_damage = 0;`: the last blow's, as LandBlow made it

**Line 168**, after `const RE::TESForm* g_blowWeapon = nullptr;`: the weapon the last blow's HitData was made with

**Line 169**, after `std::uint32_t g_blowsMade = 0;`: the HitData setup's calls: whether LandBlow made a blow at all (the game skips a ghost or a disabled target)

**Line 170**, after `bool      g_blowInstanceData = false;`: whether the last blow's weapon came with its own instance data

**Line 171**, after `float     g_blowFromGame = 0;`: the last blow's health damage as the game made it, before the swing's scale

**Line 172**, before `bool      g_heldPunch = false;`:

[Grab] bHeldHitsAsPunch: during a held thing's LandBlow, the blow made as the attacker's race's unarmed weapon, as the game makes it
with nothing equipped (UnarmedHuman 000C2C27 for the player, hhN1), whatever weapon's equipped or drawn.

**Line 175**, before `std::uint32_t g_stuckIn = 0;`:

[Melee] bStab: who the blade was last stuck in, and until when it's still coming out of them (-1 once it's out). A blade drawn
out strikes nothing it's still in: once it's let go, the one it was in can't be struck until the weapon's whole line doesn't
end on them, or for a second at most. Damage once (the user's decisions).

**Line 182**, before `struct Contact`:

Where and which way it landed, during LandBlow. The game's melee leaves these empty, and when a blow kills it looks for the body part nearest
the location, which for an empty one is whichever is nearest the world's origin. The normal goes against the swing: a ray's on a body reads
(0, 1, 0) however it arrives.

**Line 189**, after `bool    first = false;`: bLimbAtContact: the setup's limb finder looks along the swing (HookedEyeVector)

**Line 193**, before `struct PendingStab`:

[Melee] fStabDamageDepth: a stab's blow waits for the blade to get that far in (the user, 2026-11-17, item 63: "the hit is
counted before the knife plunges in"). Who, and the blow as it met them.

**Line 205**, before `using NativeHit_t = void(RE::Actor*, std::uint32_t, bool);`:

The game's own hit frame, for the player: nothing. Everyone else's goes on as it did.

**Line 218**, before `RE::BGSAttackData* PowerAttackData(RE::Actor* a_actor)`:

[Melee] bTriggerPowerAttack: the player's race's power attack, as the flat game's attack data has it (its flags' bit 2, not a
bash's bit 1). sPowerAttackEvent names one; empty or not the race's, the first by name. Read once per race; bLog lists them all.

**Line 232**, before `const RE::BGSAttackDataMap* map = race->attackDataMap.get();`:

A race without its own attack data has a default race's (BGSAttackDataMap::defaultDataRace).

**Line 264**, before `RE::BGSObjectInstance EquippedWeapon(RE::Actor* a_actor)`:

The equipped weapon as the hit has it (the first weapon among the equipped items); none for bare fists.

**Line 276**, before `bool PowerUp(RE::Actor* a_attacker, RE::HitData* a_hit, float& a_cost)`:

The blow a power attack if the player has the action points for it, as the game's attack does (0x140cec656: refused with fewer
than its cost, and the meter flashes). Its cost is the game's (GetAttackActionPointsCost, 0x1406cbca0): (fActionPointsAttackWeaponBase
+ the weapon's weight × fActionPointsAttackWeaponMult) × fPowerAttackActionPointsPenalty and the perks' entry point 0x1b.

**Line 302**, before `using InitMelee_t = void(RE::HitData*, RE::Actor*, RE::Actor*, void*, std::uint64_t, std::uint8_t);`:

HitData's melee setup, so the blow's damage can go by the swing's speed.

**Line 306**, before `void PutContact(RE::HitData* a_hit)`:

DamageImpactData at the start of HitData: location 00, normal 10, velocity 20, as three floats in each. Its members are private in the library.

**Line 316**, before `std::int32_t LimbOf(const RE::HitData* a_hit) { return *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::byte*>(a_hit) + 0xD0); }`:

The limb a blow damages and by how much, where the setup leaves them: the limb at +D0 (CommonLib's header has it at D4) and the limb's
damage at +9C (targetedLimbDamage), both from the setup's call at +0x677 to its limb finder (2236863). 0x140c92bd0, called by DoHitMe,
reads +D0 as a limb for the body part data's lookup 0x140617b40.

**Line 321**, before `bool g_eyeAtContact = false;`:

bLimbAtContact. A blow has no projectile, so for the player the limb finder looks along the player's eye: GetEyeVector (Actor's vfunc
0xE7, CommonLib) called at 2236863+0x51D, then a pick into the target's 3D (0x140e47570) up to 512 units, and the limb is the one of the
node the pick ends on. On every NPC tried that pick finds nothing, along the eye or along the swing (lc4k, lc5k), and the finder takes
the node nearest a point by the attacker instead (0x1406ad670 at +0x727, the point from 0x140cd0ad0 in Havok units): the left upper arm
of a raider facing the player, wherever the blow landed. The impact's location isn't read. So while the setup runs for a blow of
NGVR's, the eye is put kEyeBack units back along the swing, looking along it through the contact, and the point is the contact.

**Line 347**, before `using FinderPick_t = RE::NiAVObject*(RE::NiAVObject*, RE::NiPoint3*, RE::NiPoint3*, float*, bool);`:

What the limb finder's own path finds, at its calls: the pick along the eye into the target's 3D (0x140e47570, +0x54D), else the
node nearest a point by the attacker (0x1406ad670, +0x727; bLimbAtContact moves the point), and the limb of the node found
(0x140c87e40, +0x752). Logged with bLog.

**Line 401**, before `float powerCost = 0;`:

[Melee] bTriggerPowerAttack: given the power attack's data, the setup makes the blow one itself: it takes the data only if the hit
has none (0x140e36cee; else the attacker's current attack's), sets the power attack flag (+C4 bit 17, from the data's flags,
0x140e3708f), runs the perks' power attack damage entry point (0x1c, 0x140e370cb) and multiplies the damage by the data's
(0x140e370f8).

**Line 407**, before `RE::NiPointer<RE::BGSAttackData>* slot = nullptr;`:

Its stagger (ID 2209012, called at 0x140e3704f) reads the attacker's current attack data from its process, not the hit's
(pow4: +AC 0): the power attack's is put there for the setup, and what was there put back after. The game's own getter
(ID 2231102: the middle-high process's +0x320 in 1.11.240) gives the slot.

**Line 438**, before `if (a_target && a_target == RE::PlayerCharacter::GetSingleton()) {`:

[Melee] bRaiseToBlock: a blow the game made a blocked one (flag 1, set in the hit's block step 2236862 at 0x140e38eb5) on the player.

**Line 441**, after `else block::OnUnblockedHit(a_hit->totalDamage);`: and one that wasn't breaks the guard

**Line 447**, after `const auto atAC = *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::byte*>(a_hit) + 0xAC);`: with the target blocking, nonzero keeps the hit from being blocked (re/text.asm 0x140e38ea7)

**Line 448**, before `const auto* const attack = reinterpret_cast<const std::byte*>(a_hit->attackData.get());`:

The attack data the setup used (+50: its event at +10, the damage it multiplies by at +18, 0x140e3712d) and the ammo it took
from the equip index (+80, 0x140e36d81): what else of the equipped weapon goes into a blow.

**Line 460**, before `struct LimbWatch`:

bLog: a target's limbs' conditions at a blow and half a second later, when the game has applied it.

**Line 478**, before `void NearestNode(RE::NiAVObject* a_object, const m::Vec3& a_point, int a_depth, const RE::NiAVObject*& a_best, float& a_bestGap)`:

bLog: the target's node nearest where the blow landed, to compare with the limb the game picks.

**Line 490**, before `std::string KeyOf(const RE::TESForm* a_form) { return hands::FormKey(a_form); }`:

The drawn weapon is on a_list (sStabWeapons, sTriggerWeapons), by itself or by a keyword it or its mods carry, as plugin|id.

**Line 509**, before `std::string WeaponNamed(RE::Actor* a_me)`:

[Melee] bLogThrusts: the drawn weapon's name and plugin|id, for its lines.

**Line 517**, after `std::atomic<bool> g_triggerWeapon{ false };`: [Melee] sTriggerWeapons: the drawn weapon is on it, for the input thread

**Line 519**, before `RE::Actor* ActorHit(const rays::Hit& a_hit, RE::Actor* a_me)`:

Whoever that ray ended on, if it's someone living who isn't you.

**Line 539**, before `void HeldStrikes(RE::Actor* a_me, bool a_on, const m::Vec3& a_moved, const m::Vec3& a_pivot, float a_turned, float a_dt, float a_now, float a_slowest,`:

[Grab] bHeldHits: each hand's held thing, from its middle to its far side, swung into someone lands a blow as a fist's does: the
game's own blow (LandBlow), scaled by the swing's speed, once per [Melee] fCooldownSeconds on each. Not on what it holds.

**Line 560**, before `if (g_heldSince[i] < 0) g_heldSince[i] = a_now;`:

Not while it's coming into the hand: a caught thing's last stretch to the palm read as a swing of 27 m/s (hhI1).

**Line 618**, after `g_limbWatch = { target->GetFormID(), a_now + 0.5f };`: its health once the game's blow is in

**Line 642**, before `{`:

A throwable in the hand ([Throw]): the swing is a throw, and the gun's out of sight, so neither hand strikes.

**Line 644**, before `const bool on = s.meleeEnabled && !g_gameLoading && me && me->GetWeaponMagicDrawn() && WeaponOnList(me, s.meleeTriggerWeapons);`:

[Melee] sTriggerWeapons: read here, on the game's thread, for the input's (TriggerWeaponOut).

**Line 649**, before `if (me && (g_triggerWeapon || s.meleeLog)) {`:

The game's own melee attack state (ActorState), as it changes, with a weapon on sTriggerWeapons or [Melee] bLog: whether the
trigger the game has starts its attack (the Ripper's rev).

**Line 658**, before `const bool heldHits = s.grabHeldHits && !g_gameLoading && me && !throwing::Active() && (grab::Holding(0) || grab::Holding(1));`:

[Grab] bHeldHits: what a hand holds strikes too, with or without a weapon out.

**Line 661**, before `const bool shoves = s.meleeShove && s.meleeEnabled && !g_gameLoading && me && !me->GetWeaponMagicDrawn() && !throwing::Active();`:

[Melee] bShove: with no weapon drawn, a bare hand moving fast into someone shoves them (PLANCK's disableShoveWhileWeaponsDrawn).

**Line 681**, before `const float turn = PlayYaw() - PlayHeading();`:

Tracking space is turned into the game's by the anchor's yaw less the heading (HandLogic.h): a change in that is the stick or a snap turn taking
everything round the camera. Turning your head doesn't change it.

**Line 689**, before `const m::Vec3 pivot = m::Add({ root->world.translate.x, root->world.translate.y, root->world.translate.z }, hands::ViewShift());`:

With [Physics] bHandsAtView the segments are on the headset's root, which a turn takes them round, not the game's (hands::ViewShift).

**Line 695**, before `Segment now_[2];`:

What's striking: what's in the right hand, a gun if bashing is allowed, or both fists if nothing is.

**Line 698**, after `bool    fists = false;`: the strikers are bare fists, each its own hand's

**Line 699**, after `bool    shoving = false;`: [Melee] bShove: bare hands with no weapon drawn, which shove

**Line 707**, after `if (!hands::WorldHand(i, hand) || grab::Holding(i) || grab::Dragging(i)) continue;`: a hand that holds a thing or a body

**Line 728**, before `if (s.meleeLog && on[1]) {`:

With bLog, about once a second: the weapon's line in the world and the way it points, hilt to tip.

**Line 738**, before `static std::uint32_t s_serial = 0;`:

A line measured afresh jumps: that isn't a swing.

**Line 742**, before `if (g_pendingStab) {`:

[Melee] fStabDamageDepth: the stab's blow once the blade's in far enough; none if it came out first.

**Line 767**, before `if (const bool stuck = hands::BladeStuck(); stuck != g_stuckWas) {`:

[Melee] bStab: a blade let go of is coming out of whoever it was in until the weapon's whole line clears them.

**Line 786**, after `if (!on[i] || (i == 1 && hands::BladeStuck())) { striker.have = false; tips.clear(); continue; }`: [Melee] bStab: a stuck blade strikes nothing

**Line 788**, after `m::Vec3 shoveWay{};`: the window's move, room carried: the stagger's way, as PLANCK's averaged velocity is

**Line 810**, before `const bool gun = !fists && i == 1 && hands::GunOut();`:

[Melee] fGunBashSlowestMetresPerSecond: a gun's muzzle is far from the wrist, so a flick of it is past fSlowestMetresPerSecond
(the play test of 28 Nov: blows at 1.6 to 1.8 m/s as the barrel was moved slowly into someone).

**Line 814**, before `const bool logThrusts = s.stab && s.stabLogThrusts && i == 1 && !shoving && !fists && !gun && line.any;`:

[Melee] bLogThrusts: a blade touching someone too slowly to hit: the blade's own line, once a second a target, if it's on
sStabWeapons. A push of a blade into someone is no hit at all, stab or blow, under fSlowestMetresPerSecond.

**Line 840**, before `const char* const why = softbody::WhyNotShoved(target);`:

softbody::WhyNotShoved: a living human, ghoul or super mutant on its feet, not a child, not in power armor or furniture
(PLANCK's ShouldShoveActor goes by race size instead).

**Line 846**, before `auto* const avs = RE::ActorValue::GetSingleton();`:

[Melee] fShoveActionPoints: PLANCK's shoveStaminaCost; short of it, the hand meets them and nothing more.

**Line 859**, after `if (i == 1 && g_clearUntil >= 0 && target->GetFormID() == g_stuckIn) {`: [Melee] bStab: still coming out of them

**Line 860**, before `if (s.meleeLog || (logThrusts && g_thrustLogs.Take(target->GetFormID(), now, 1.0f)))`:

[Melee] bLogThrusts: a thrust here is refused too, once a second a target.

**Line 866**, before `if (logThrusts && g_thrustLogs.Take(target->GetFormID(), now, s.meleeCooldownSeconds)) {`:

[Melee] bLogThrusts: only a hit's first frame is judged; the frames after it, within the cooldown, are none.

**Line 875**, before `const float hiltSpeed = dt > 1e-5f ? m::Length(m::Sub(now_[i].a, carried.a)) / dt / 70.0f : 0;`:

[Melee] bStab: a thrust with a blade on the list goes in and stays (StabLogic.h).
[Melee] bStabByHilt: or the hilt's move. On a long blade a little turn of the wrist moves the tip across its way: the Super Mutant
Shishkebab is 137 units long, and its tip went down and back at 1.7 to 1.8 m/s on each thrust, three blows and no stab (the
user's play test of 4 December, 12:34:52 to 12:34:56).
[Melee] fStabHiltLeastMetresPerSecond: a hilt that hardly moves has no way to judge: the Chinese Greatsword's moved 29
degrees off its blade at 0.11 m/s while its tip swung across at 1.8 (the user's play test of 6 December, 15:18:55).

**Line 883**, before `constexpr float kTurnRadius = 30.0f;   // units along the blade the tip's turn is taken at (stab::TurnShare)`:

[Melee] fStabHiltConeDegrees, fStabHiltMostTurn: the hilt's move is a push, the whole blade going along point first, whichever
way it points (the user's play test of 6 December: "surely it should be any thrusting motion?"), and not a slash's swing
round a hand that moves a little along it: four of the Chinese Greatsword's slashes stuck in when only the hilt's way was judged.

**Line 886**, after `constexpr float kTurnRadius = 30.0f;`: units along the blade the tip's turn is taken at (stab::TurnShare)

**Line 892**, before `if (logThrusts) {`:

[Melee] bLogThrusts: each gate of the stab, as this hit met it.

**Line 919**, before `if (s.meleeTriggerPowerAttack && !s.meleeTrigger && !(!fists && g_triggerWeapon) && (fists || hands::SwungOut())) {`:

[Melee] bTriggerPowerAttack: the striking hand's trigger held, with a melee weapon (the weapon's hand) or bare fists (each
its own) out, not a gun's bash (its trigger fires it), and not while the trigger swings the game's own (bTriggerSwings),
nor with a weapon on sTriggerWeapons, whose trigger is the game's (the Ripper's rev): every touch while revving would be one.

**Line 940**, before `const bool waits = stabbing && s.stabDamageDepth > 0;`:

[Melee] fStabDamageDepth: a stab's blow waits till the blade's in (above, each frame).

**Line 948**, before `RE::NiAVObject* into = hit.object != target->Get3D() ? hit.object : nullptr;`:

What it went into: the part of the body the ray met, or the node nearest where it met it when that's none or the whole
of them (a living body's capsule is on its root, 'skeleton.nif', which a stagger moves while the chest stays: stb2).

**Line 959**, before `const m::Vec3 shift = hands::DrawnShift();`:

The weapon's frame now and its line on it, where it's drawn, which is the hold's place (Hands.cpp): without
[Physics] bHandsAtView, WorldWeapon's has the game's camera root in it, not the headset's (hands::DrawnShift).

**Line 988**, before `int failed = 0;`:

Hooks here are at a call, each checked to go where text.asm has it (1.11.240) before it goes in: a call that's moved is left
alone, with a warning, not hooked with the wrong signature.

**Line 996**, before `static REL::THook<NativeHit_t> native{ "the queue's melee hit frame", REL::ID{ 2229323 }, 0x7BA, &HookedNativeHit };`:

The hit frame (2231149) is called from one place, case 9 of the game's queue of deferred actor commands (2229323).

**Line 1000**, before `static REL::THook<InitMelee_t> init{ "the blow's HitData setup", REL::ID{ 2231181 }, 0x28B, &HookedInitMelee };`:

And HitData's melee setup (2236845) from the blow itself (2231181), for a blow of ours or of the game's.

**Line 1004**, before `static REL::THook<FinderNearest_t> nearest{ "the limb finder's nearest node", REL::ID{ 2236863 }, 0x727, &HookedFinderNearest };`:

The limb finder (2236863): its nearest node (2208700), and with bLog its pick (2237016) and node to limb (2230052).

**Line 1016**, before `const auto eyeAt = REL::ID{ 2236863 }.address() + 0x51D;`:

And the eye the setup's limb finder looks along (above): FF 90 38 07 00 00, call [rax+0x738]. THook knows only FF 15 and FF 25 calls;
FF 15 through a trampoline slot is as long, so it goes in place. Read in text.asm and against CommonLib's vfunc 0xE7.

**Line 1031**, before `std::uint32_t PainTopicOf(RE::Actor* a_actor, std::string_view a_list)`:

sPainTopics' topic for a_actor: its race's entry (the race's editor ID, a colon, the topic's form ID in hex), or the first
entry with no race. 0 for none.

**Line 1059**, before `void PainGrunt(RE::Actor* a_actor, const char* a_why)`:

[Melee] bPainGrunts: the one handled says its race's Hit topic, as a hit makes it: the game's ObjectReference.Say (its native,
ID 2253528, jumps to ID 2254291 with the speaker, the topic, null, whom it speaks as, a target and whether in the player's head).
The 28 Nov answer to "shoves and holds say nothing": "Pain grunts". Fallout4.esm's DialogueGeneric Hit topic (219CC) has six
lines with no conditions, each voiced by the generic voice types; the super mutants' and the feral ghouls' are their own.
