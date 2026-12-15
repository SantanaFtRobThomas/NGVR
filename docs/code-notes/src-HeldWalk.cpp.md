# Comments from src/HeldWalk.cpp

Every comment taken out of `src/HeldWalk.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "HeldWalk.h"`:

HeldWalk.cpp - [Grab] bHeldWalks: PLANCK's UpdateGrabbedActorMovementState and its Actor_CheckAndHandleMotionOrAnimationDrivenChange,
the part that can strafe, on Fallout 4's movement controller, which has Skyrim's interfaces: IMovementPlannerDirectControl at +0x140
of MovementControllerNPC (its five calls, read again in 1.11.240: 0x140dc9a40 to 0x140dc9be0) and the controller at Actor +0x318
(the console's ToggleMotionDriven reads it there, 0x140c9ab20).

Where PLANCK fits the held ragdoll to its animation (a Kabsch fit), here it's the hand against where it took hold: the palm's place
from the actor's root, in the actor's own turn, kept at the take. Pulled past fHeldWalkStartUnits from there (two hands
fHeldWalkStartUnitsTwoHanded) they walk, the pull times fHeldWalkInfluence a second, till it's under fHeldWalkStopUnits; under
fHeldWalkLeastUnitsPerSecond they stand. They keep their facing, and standing they're sent the way they face. Let go, the planner is
cleared and their package evaluated again (Papyrus's Actor.EvaluatePackage), as PLANCK does.

[Grab] bHeldWalkThroughClips: PLANCK's hook keeps a held one motion-driven, the walk's, unless its graph wants it animation-driven
and it isn't about to start moving. Fallout 4's graph wants that for its start and turn clips, which walk it the way it faces, away
from a hand pulling it sideways (hwg0, hwg1, 3 December). Here the controller's own switches to animation-driven are hooked and
skipped for one NGVR walks, unless it attacks, staggers, is knocked down, sits or is in a paired animation, which play as PLANCK lets
an attack. NGVR's own rule, not PLANCK's.

[Grab] bLog: what drives a held one is logged as it changes (the controller's movement type, the planner's flag, the graph's
bAnimationDriven), its animation graph's events, its travel against where it's sent and its facing, and PLANCK's whole-body fit beside
the pull. With bHeldWalks off it's only watched: logged, its planner never taken.

**Line 51**, after `bool                has[2]{};`: a hand's take is kept

**Line 52**, after `m::Vec3             local[2]{};`: the palm from the root at the take, in the actor's turn (x right, y forward)

**Line 53**, after `m::Vec3             palm[2]{};`: this frame's

**Line 54**, after `bool                held[2]{};`: this frame

**Line 56**, after `bool                planner = false;`: ours now

**Line 58**, after `std::array<float, 4> speeds{};`: its forward stand, walk, run and sprint, read at the take

**Line 60**, after `void*               kept = nullptr;`: [Grab] bHeldWalkThroughClips: its motion interface, its switches skipped

**Line 62**, after `bool                turning = false;`: [Grab] bHeldWalkTurns: standing, turning to face the pull

**Line 65**, after `bool                halted = false;`: [Grab] bHeldWalkTurns: the pull behind it, so the hook keeps it where it stands

**Line 66**, before `std::string                             drive;`:

[Grab] bLog: what its controller and graph say, logged when it changes; its root and the time at the last line; the
parts its ragdoll has bodies for, found once, for the whole-body fit logged beside the pull.

**Line 77**, before `using GraphEvent_t = std::uint32_t(void*, const RE::BSAnimationGraphEvent&, void*);`:

[Grab] bLog: the held actors' animation graph events, logged as they come (on the animation's threads). Their sink is the
reference's BSTEventSink<BSAnimationGraphEvent> at +0x38, slot 1, ProcessEvent, as AimBlock's for the player; every Character
shares its vtable, so the held ones are picked out by form id.

**Line 126**, before `RE::IMovementPlannerDirectControl* PlannerOf(RE::Actor* a_actor)`:

The controller's planner interface, if it's the one read in 1.11.240: MovementControllerNPC's vtable (1428146) at +0, the
planner's (1321193) at +0x140.

**Line 138**, before `void* MotionOf(RE::Actor* a_actor)`:

The controller's IMovementMotionDrivenControl, at +0x128 when its vtable there is MovementControllerNPC's third (630620). Its slots
read in 1.11.240 (0x14256fbb0): 1 0x140dc82f0 and 2 0x140dc80f0 and 3 0x140dc8360 each either change the movement type at the
controller's +0x198 or, mid-update, leave a request of 2, 1 or 3 at +0x19c; 2 picks flight (3) or land by the actor, so it's
SetMotionDriven, and PLANCK says that reads the direct control. 4 0x140dc8450 is IsMotionDriven (types 1, 2, 3, 7, 8, 10, 11,
12, 15), 5 IsAnimationDriven (0, 4, 5, 9). Skyrim's order is different: PLANCK's misc.h has SetMotionDriven at 4.

**Line 152**, before `using Switch_t = void(void*);`:

[Grab] bHeldWalkThroughClips: the motion interface's two switches to animation-driven, slot 1 (0x140dc82f0, movement type 0)
and slot 3 (0x140dc8360, type 4), hooked in its vtable (630620), which every NPC's controller shares. In 1.11.240 nothing calls
either but through it, the controller's own deferred request (0x140dca4d0) too. The graph's events call them, through the
actor's table of animation event handlers (0x140cc87b3), not the reference's sink, which never sees these: slot 1 from
AnimationDrivenHandler (0x140dfee80, StartAnimationDriven), slot 3 from AllowRotationHandler (0x140dfef40, StartAllowRotation),
as the callers logged in batch-2017 show. For an interface kept here they're skipped unless WhyClipsPlay gave a reason on the
update thread. The game's animation threads call them, so what's kept is in atomics, and the hook reads no actor.

**Line 170**, after `std::atomic<std::uint32_t>                  g_skips{ 0 };`: switches skipped, for the log's travel lines

**Line 171**, after `std::array<std::atomic<std::uintptr_t>, 16> g_skipCallers{};`: each caller logged once ([Grab] bLog)

**Line 179**, before `std::uintptr_t AsGame(const void* a_at)`:

An address as re/text.asm has it (the game's preferred base), or 0 if it isn't the game's.

**Line 186**, before `const char* WhyClipsPlay(RE::Actor* a_actor)`:

Why its clips are let take the walk over, or nullptr: its attack (as PLANCK lets an attack play), a stagger, a knockdown,
furniture, a paired animation the game is running (a placed actor's inSyncAnim can stay set; hwn0 skipped nothing, likely that,
not logged then), a kill move. Worked out once an update: the switches are one-shot events, so one that comes before the gate
opens is skipped for its whole clip and not sent again. None of these came up in a test run.

**Line 236**, before `bool HookSwitches()`:

Both slots patched once, if they hold 1.11.240's switches; otherwise neither, and it's said once.

**Line 257**, before `using Modify_t = void(RE::Actor*, float, RE::NiPoint3&, RE::NiPoint3&);`:

[Grab] bHeldWalkTurns: an NPC that can't strafe (a settler's left, right and back walks are 0) turns to face a pull from one side
before it walks, as PLANCK's walk for one turns it (refs/planck, Character_ModifyMovementData_Hook, GPL-3.0): the turn is set in
Actor::ModifyMovementData's angle delta (the Actor vtable's slot 0x125, which NPCs use), after the game's own, so the angle
controller doesn't hold back a small turn a frame (the planner's target angle moved a little each frame stalled it: hwj0-2,
3 December). The turning actor and its target heading are kept in atomics: the hook may run on the game's movement threads, and
it compares the actor's address only.

**Line 268**, after `std::atomic<float>          to{ 0 };`: the heading it turns to

**Line 272**, after `std::atomic<std::uint32_t> g_turnFrames{ 0 };`: frames the hook turned one, for the log's travel lines

**Line 274**, before `void HookedModify(RE::Actor* a_this, float a_delta, RE::NiPoint3& a_move, RE::NiPoint3& a_angle)`:

A rate of 0 is a halt: no turn and no step, so a walk given speed 0 stops where it is instead of coasting on (hwq4-6).

**Line 307**, before `bool SetTurn(RE::Actor* a_actor, bool a_on, float a_to, float a_rate)`:

a_actor turned to a_to (radians) at a_rate a second, or not turned (a_on false). False if it can't be (four at once, no hook).

**Line 330**, before `void* Keep(RE::Actor* a_actor, bool a_letPlay)`:

Its motion interface kept, a_letPlay as WhyClipsPlay has it now; the interface, or nullptr if it can't be (four at once).

**Line 356**, before `bool ForwardSpeeds(RE::Actor* a_actor, std::array<float, 4>& a_out)`:

Its forward speeds (stand, walk, run, sprint) as its movement type has them now: IMovementState's DoGetCurrentMaxSpeeds, by
ActorState.

**Line 382**, before `std::string DriveOf(RE::Actor* a_actor)`:

[Grab] bLog: what drives it now. The controller's movement type (+0x198) and pending request (+0x19c); the planner's own flag,
the byte SetPlannerDirectControl sets and ClearPlannerDirectControl clears (its interface's +0x63, 0x140dc9a40 and 0x140dc9be0,
read in 1.11.240); the motion interface's slots 4 and 5 (motion-driven, animation-driven); and the behaviour graph's
bAnimationDriven and bAllowRotation, which PLANCK's ShouldDoMotionDriven reads (-1: not found).

**Line 407**, before `void FindFitBones(RE::NiAVObject* a_object, int a_depth, Walker& a_w)`:

[Grab] bLog: the parts of its 3D with a ragdoll body (a bhkNPCollisionObject), as PLANCK fits each of the ragdoll's bodies.

**Line 420**, before `bool BodyFit(RE::Actor* a_actor, Walker& a_w, const m::Vec3& a_root, planck::PlanarFit& a_fit, int& a_parts)`:

[Grab] bLog: PLANCK's whole-body fit (SolvePlanarYaw) of where the ragdoll's parts are against where the animation has them,
both from the root: its move in the plane and its turn. False if the animation's pose isn't known.

**Line 444**, before `std::string WalkSpeedsOf(RE::Actor* a_actor)`:

[Grab] bLog, at the take: its walk speed each way (left, right, forward, back). One that can't sidestep has none to the sides:
NGVR's stand-in for PLANCK's IMovementState_CanStrafe, whose Fallout 4 address isn't known.

**Line 456**, before `void EvaluatePackage(RE::Actor* a_actor)`:

Papyrus's Actor.EvaluatePackage (2251587): (vm, stack, self, reset AI), its body 2229805 unless self is deleted or disabled.

**Line 461**, after `const bool ok = callsite::CallsTo(2251587, 0x16, 2229805, 0xE9);`: 0x13 before 30 Nov: never matched, never called

**Line 496**, before `if ((!GetSettings().grabHeldWalks && !GetSettings().grabLog) || !a_actor || a_side < 0 || a_side > 1) return;`:

With bHeldWalks off and [Grab] bLog on, it's only watched: what drives it logged, its planner never taken.

**Line 539**, after `const bool watchOnly = !s.grabHeldWalks;`: with [Grab] bLog: watched, not walked

**Line 596**, before `void* const motion = s.grabHeldWalkMotionDriven ? MotionOf(actor) : nullptr;`:

[Grab] bHeldWalkMotionDriven: PLANCK's StartMotionDriven, after the planner's direct control, which it reads.

**Line 605**, before `if (s.grabHeldWalkNormalised && !w.speedsRead) {`:

[Grab] bHeldWalkNormalised: the planner takes its speed as PLANCK gives it, against the NPC's own walk, run and sprint.

**Line 624**, before `const float pullHeading = std::atan2(pull.x, pull.y);`:

[Grab] bHeldWalkTurns: pulled more than fHeldWalkTurnStartDegrees off the way it faces, by fHeldWalkTurnStartUnits or more, it
stands and turns to face the pull, and walks once it faces it within fHeldWalkTurnStopDegrees. With the pull behind it, it
never walks: it can't step back, so it walked on forward, away from the hand, after overshooting a sideways pull (hwq0, hwq3:
the pull swung behind it, 28 units, and the arm was let go 3.4 s after the take). The units keep a small overshoot from
turning it round. The heading it turns to is the pull's when the turn began: the held part moves as the body turns, so the
pull swung after it, and the turn stopped 13 deg short of a pull that had moved 70 deg (hwq0).

**Line 643**, before `const bool halt = s.grabHeldWalkTurns && !w.turning && offDeg > (w.halted ? 60.0f : 95.0f) && far >= (w.halted ? stop * 0.5f : stop);`:

Behind it and short of a turn, the pull halts it: given speed 0, its walk coasted on some 20 units past the hand stopped
beside it, which put the pull behind it, turned it round, and it rocked back and forth (hwq4-6). From 95 deg off and the
walk's stop distance, kept to 60 deg and half that: kept to 85, it went on and off every few frames (hwq8, hwr2).

**Line 658**, before `if (w.turning || w.halted || (s.grabHeldWalkTurns && offDeg > s.grabHeldWalkTurnStartDegrees)) speed = 0;`:

More than fHeldWalkTurnStartDegrees off, short of a turn, it stands: walking on along its facing took it sideways past the
hand (hwr2, 85 deg off at 7 units).

**Line 661**, before `const float set = (s.grabHeldWalkNormalised ? grab::PlannerSpeed(speed, w.speeds) : speed) * s.grabHeldWalkSpeedScale;`:

Standing, it's sent the way it faces: never given a direction, a taken settler turned in place for 3 s, animation-driven,
its held part left behind (hwe1, hwe2, 3 December).

**Line 676**, before `const double now = Seconds();`:

Where it went since the last line, against where it was sent and where it faces; and the whole-body fit beside the pull.
