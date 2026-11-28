# PLANCK: what NGVR takes from it

Status: inventory, 2026-11-28. The user (27c question 2): "Bring across what you can (it's GPL3)"; then, 28 November: "Bring the rest
across from PLANCK".

Source: adamhynek/activeragdoll at e5f62cc, Skyrim VR's PLANCK, in `refs/planck`. Its LICENSE is the GPL version 3 text; its files carry
no notice of their own and no "or later" grant, so it's treated as GPL-3.0-only, as HIGGS and DRS are. Code taken from it goes in
`src/PlanckLogic.h`, marked GPL-3.0-only, with no NGVR code in it, and gets a row in `docs/UPSTREAM.tsv`.

PLANCK is written against Skyrim VR's Havok 2010 (hkp bodies, hkpCharacterProxy, contact listeners) and its addresses. Fallout 4 runs
Havok 2014's hknp. So none of its game code or addresses carry over: each place in the game is found again in this game (`re/text.asm`,
the Address Library), and what's taken is its design, its formulas and its numbers.

## Its groups, against NGVR

| # | PLANCK | What it does | NGVR | Kind |
|---|---|---|---|---|
| 1 | Active ragdoll by distance (`ProcessHavokHitJobsHook`, `AddRagdollToWorld`, `PreDriveToPoseHook`) | Every actor within 50 Havok metres has its ragdoll in the world, driven to the animation by the powered and rigid-body controllers, so its body parts are solid and give when hit | `[Melee] bTouch` (off): a living human, ghoul or super mutant with a hand or the weapon within fTouchReachUnits of its body is enrolled by SoftBody's enrol (layer 33, driven to its animation at fTouchStiffness) and kept for fTouchSeconds after. Near the hands only, not every actor by distance | Built (idea) |
| 2 | Biped collision (`CollisionFilterComparisonCallback`, the layer bits) | Hands, weapon and clutter collide with live bodies, which are pushed | `[Melee] bTouch`: the hands' (43) and weapon's (44) rows meet 33, the touched body's layer. tqh1: the hand swept through the raider's head held it 11.2 units off at the least, the head pushed 3.4 units away, against 7.5 and no push with it off (tqh0); tqg1: the 10mm's sweep took the head 15 units along it, against 2.5 off (tqg0) | Built (idea) |
| 3 | Physical hits (`PhysicsListener::contactPointCallback`, `DoHit`, `SwingHandler`) | A contact of the weapon or hand at speed is a hit, stab or punch by direction | NGVR's melee (`[Melee]`): swings, stabs, fists, the gun bash, by speed along the swing | Has it |
| 4 | Hit impulse (`CalculateHitImpulse`, `ApplyHitImpulse`) | A hit pushes the body part, by mass and speed | `bSoftBody`'s push (DRS's falloff) | Has it |
| 5 | Thrown and dropped things hurt (`doClutterVsBipedCollisionDamage`, `ApplyPhysicsDamage`) | A thing the player threw hitting someone at 400 Skyrim units a second or more does the game's physics damage | Nothing: `[Grab]` says "Landing on someone does nothing". The game has fPhysicsDamage1Mass and the rest | To build |
| 6 | No get-up while held (`Actor_IsRagdollMovingSlowEnoughToGetUp_Hook`) | A knocked-down NPC held doesn't get up; its down timer starts again; its fall is forgotten | Built: `[Grab] bKnockedStaysDown` (on, with `bKnockedDown` off). The knock-state update 2232385 calls 2230116, "slow enough to get up?", at +0x295; held, it answers no and the down timer (+0x430 of the middle-high process, from fExplosionKnockStateExplodeDownTime) and the fall start again. kst0 (0) let go 2.9 s after the grab, the NPC getting up; kst1 (1, user INI) and kst2 (repo INI) lay held 13.4 s until the grip let go, then got up | Idea |
| 7 | Grabbing a standing NPC (`GetDesiredGrabbedActorAction`, `RagdollActor`) | A grip on a standing NPC's part holds it; a small or weak one is knocked down at once | `[Grab] bStanding` (off): with bTouch, a standing human's part is held as a dead one's, its ragdoll on the dead's layer (32) while held and 0.2 s after, as no controller meets 32: on 33 the player slid back from the part held at 75 units a second (std0). sta0 and sta1 (repo INI) held Head and SPINE2, the head following the sweep about 20 units, the player still. A small or weak one knocked down at once: not yet | Built (idea) |
| 8 | Yank (`ApplyYankImpulse`, `CalculateYankImpulse`) | A fast pull on a held NPC knocks it down and throws it along the pull; a foot pulled hard enough trips it | `[Grab] bYank` (off), as code in PlanckLogic.h: a standing one let go by a hand faster than 4 m/s in the room is knocked down (KnockExplosion) and each moving body given PLANCK's speed change once the engine's ragdoll has it. yk3 landed 116 units along the pull, yk6 (no speed change) 77; yk5 at 1.3 m/s stands. The foot yank: not yet | Built (code) |
| 9 | Grabbed-actor movement (`UpdateGrabbedActorMovementState`, `Character_ModifyMovementData_Hook`) | A held NPC is walked by the hand's pull | Nothing | To build, needs 7; movement hooks to find |
| 10 | Shove (`UpdateActorShove`, `StaggerActor`) | A fast push of an open hand into someone staggers them, with a line ("Watch it!"), for stamina | `[Melee] bShove` (off): a bare hand, no weapon drawn, into someone standing at 2.5 m/s performs ActionStaggerStart with PLANCK's staggerMagnitude and staggerDirection; fShoveActionPoints for its stamina cost (0). shv0 and shv2 staggered the raider back 10 to 11 units, shv1 (off) nothing. The unarmed raider steps straight back whatever the direction (sdx0, sdy0): its graph doesn't read staggerDirection, only the melee and Power Fist wrapping behaviours have it. No line: FO4's topics not found | Built (idea) |
| 11 | Bump (`BumpActor`, `QueueBumpActor`) | A hand or body touching someone plays the game's bump | Nothing. PLANCK rebuilds Skyrim's GetBumpedEx from about ten engine calls (a run-once package, a pathing request, the bump idle, the bump line); their FO4 places aren't found. bShove falls back to ActionBumpedInto when the stagger is refused | Not built |
| 12 | Aggression (`aggression*`) | Holding or shoving someone too long: lines, then they fight | Nothing: it needs row 11's bump and FO4's lines by dialogue subtype | Not built |
| 13 | Stamina and speed (`UpdateSpeedReductionAndStaminaDrain`, `GetSpeedReduction`, `GetGrabbedStaminaCost`) | Holding an NPC slows the player and drains stamina, by size and health | `[Grab] fLivingActionPoints`, `fLivingHostileActionPoints` (0): PLANCK's stamina drain as action points, by the held one's health, let go with none left (apg0: 70 points gone in 3.5 s at 20 a second, let go). The speed cut: `[Grab] bHeavySlows` by the mass held, the whole body's (63 % for the raider's 93.4 kg, apg0) | Built (idea) |
| 14 | Player against NPCs (`PlayerCharacterProxyListener`, the controller shrink) | The player's controller is shrunk to the body's width; walking into an NPC pushes them or passes through, fading them | Nothing | Last: the controller is hknp's here |
| 15 | Get-up, furniture and load fixes (`GetUpEnd_*`, `ActorProcess_*Furniture*`, `Character_InitLoadGame_Hook`) | Keep an always-enrolled ragdoll right through getting up, furniture and loads | Only what SoftBody's short enrol needs, and the game's own moves: SetPosition (Actor vfunc 0xCA) ends a touched or held one's reaction first and leaves it alone 2.5 s. The game moves an NPC with no navmesh under it onto the nearest (2229712 from 2230320), touched or not (tou3); before the guard, a held head was dragged 2,800 units with it (std0) | With 1, as needed |
| 16 | Behaviour fixes (`hkbStateMachine_*`, `BSCyclicBlendTransitionGenerator_*`, `BSLookAtModifier_*`) | Skyrim behaviour graph quirks under an always-active ragdoll | | Skyrim's graphs; not applicable unless 1 shows the same |
| 17 | API, Papyrus and debug drawing | Other mods' access; drawing the bodies | | Not applicable |

## The order

1. Row 6, alone: it fixes knd9.
2. Rows 1 and 2: one owner for enrolling a ragdoll (a blow, a hand near, a hold), the hands and the weapon touching layer 33.
3. Rows 7 and 8.
4. Rows 10 to 13.
5. Row 5.
6. Row 14.

Each is an INI key, off until proven, and proven on both INIs.
