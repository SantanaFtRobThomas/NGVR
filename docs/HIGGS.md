# HIGGS: what NGVR can take from it

Status: report only, 2026-11-10. Nothing here has been built or run. Every HIGGS behaviour below was **read** in its source. Every NGVR claim was read in this repo's source and INI, and NGVR's grab, pull and stash have also run in game with faked controllers (HANDOFF, "Grabbing"). The user asked to "investigate what can be brought over" from https://github.com/adamhynek/higgs.

Source: adamhynek/higgs at 93bf67b (2026-05-15), GPL-3.0, for Skyrim VR. NGVR is GPL-3.0-or-later, so code can be taken with attribution. The clone is only in the session's scratchpad. To keep it, add `[higgs]=https://github.com/adamhynek/higgs` to `tools/upstream.sh`, the same way as ROCK, and give anything taken a row in `docs/UPSTREAM.tsv`. Line numbers below are at that commit.

## Brought over

The user's decision on row 1 (2026-11-10): follow HIGGS, a constraint for actors and constrained things, NGVR's hold kept for loose clutter. HIGGS's licence file is GPL v3 with no "or later", so its code goes in `src/HiggsLogic.h`, GPL-3.0-only, as ArmLogic.h is for FRIK. `tools/upstream.sh higgs` keeps the clone in `refs/higgs`.

| Row | Setting | Commit | Proof |
|---|---|---|---|
| Pull time from distance | `[Grab] bPullTimeByDistance` | f88f435 | gbh4 to gbh7 |
| 1, dead bodies held by a constraint and dragged | `[Grab] bBodies`, `fBodyBreakUnits` | 43b9d11 | drg2 to drg7 |
| 5, what's held slows the player | `[Grab] bHeavySlows`, `fHeavySlowPercentPerKg`, `fHeavySlowExponent`, `fHeavySlowMostPercent`, `fHeavySlowFadeSeconds` | b7f7787 | hs1 to hs17 |
| 3, in part: the pick-up pulse by mass | `[Grab] bHapticByMass`, `fHapticBase`, `fHapticPerKg`, `fHapticMassExponent` | f6cf23b | hp1, hp2 |
| 6, a pile spilling: measured, no spill seen, not built | | | pile1, pile2 |
| 11, the fingers' hint before the grip and after a let-go | `[Grab] bFingerHint`, `fFingerHintCurl`, `fFingerHintMostSpeed`, `fFingerHintSpeedSeconds`, `fFingerHintAfterLetSeconds` | ae2bd5c | fh1, fh0, fh2, fhv1, fhv0 |
| 9, hands setting off traps: a hand's capsule against the traps' bounds, the game's trigger code told a body of the player's entered and left; traps only, no hooks | `[Physics] bHandsSetOffTraps`, `sTrapTriggers`, `fTrapReachUnits` | 1dcdd9a | trap1, trap0, trapmix1 |
| 14, the Havok step measured: substeps and step length over each 600 frames in the `timing:` line; nothing changed | (the `timing:` line, always on) | 39f18c0 | plate3 |
| 13, the throw's spin: a share kept, cut so the centre of mass goes round the palm at most so fast; defaults throw as before | `[Grab] fThrowSpinScale`, `fThrowSpinMostMetresPerSecond` | 8e256af | spin1, spin0 |
| 17, checked: FO4 has no stuck projectile to pull out; not built | | | Fallout4.esm's PROJ records |
| 8, measured: a held thing pressed into the player doesn't move them; not built | | | push1, push2 |
| 14, follow-up: the step from the frame's real length, not whole ms | `[Game] bPhysicsStepFractional`, `fPhysicsStepFractionalWithinMs` | 074081c | frac1, frac0 |
| The pulled flight and its catch, Alyx's way: the thing flies to the palm on its own with HIGGS's velocity, a press near it (`widePullGrabRadius`) or a little before (`triggerPressedLeewayTime`) catches it; and the flick away from the thing (`controllerSpeedTowardsHand`) | `[Grab] iPullMode=3`, `fPullCatch*`, `fPullAim*`, `bPullCatchHeld`, `bFlickAway` | 3a2a2ed, a250863 | alx1 to alx10, alxf2 to alxf4, apl1 to apl5, lhc1, apf1 |
| 4, thrown things make a noise by their mass; the game stores the event, no NPC seen reacting yet | `[Grab] bThrownNoise`, `fNoiseLeastSpeed`, `fNoiseSilentKg`, `fNoiseNormalKg`, `fNoiseLoudKg`, `fLandChange`, `fLandWatchSeconds`, `fLandEverySeconds` | a000da2 | land1, lnd1, lnd0 |
| 4, and they break: themselves, and what they land on if no lighter | `[Grab] bThrownBreaks`, `fBreakLeastSpeed`, `fBreakDamage`, `fBreakSelfDamage` | efa9e87 | brk2, brk3, brk0 |
| 16, the weapon's own shape: a convex hull round each of its meshes by the game's Havok builder, ROCK's way, since the held weapon has no collision shape to copy | `[Physics] bWeaponShape`, `iWeaponShapeMostParts`, `fWeaponShapeLeastUnits`, `fWeaponShapeRadiusUnits` | bdabaec | wsh5, wsh6, wsh4, wsh0 |
| 7, two hands on something swung: the left grip on its line turns it about the right hand, as a gun's two-handed hold does; the drawn weapon and its physics body both turn | `[Hands] bTwoHandMelee`, `fTwoHandMeleeLeastUnits` | 171962c | wtm1, wtm2, wtm3 |
| 10, things on or in a held thing go with it: each is given the held thing's own change of speed; the held thing keeps up at a run; the hands placed from the view | `[Grab] bCarryContents`, `fCarryAboveUnits`, `fCarryMostChange`, `bKeepUpWithPlayer`, `fPlayerSpeedSeconds`, `[Physics] bHandsAtView` | a56e901 | ct20, ct24, ct21, ct23, ct22 |

## What decides most of it

HIGGS runs on Skyrim VR's Havok 2010 (`hkp`: `hkpWorld`, `hkpRigidBody`, constraints, phantoms, collectors, contact listeners). Fallout 4 uses the newer `hknp`, a different API with different memory layouts. **So any HIGGS code that touches a body, constraint, collector or listener can only come over as an idea** (kind `idea` in UPSTREAM.tsv). ROCK (`refs/rock`, bd9c3ca) is the worked `hknp` example. ROCK's author calls HIGGS ROCK's "original inspiration", and NGVR's hands, grab, pull and stash already took their ideas from it.

Pure logic with no Havok in it can come over as `code`:

| What | HIGGS | Notes |
|---|---|---|
| Pull time from distance, `A + B·e^(−C·d)` | `hand.cpp` `SetPulledDuration` 2063, constants `config.h` 85-87 (0.716, −0.416, 0.656, d in metres) | NGVR pulls at a fixed top speed for at most `fPullSeconds`. A short pull would take about 0.3 s and a long one up to about 0.72 s. Worth a try for the feel |
| Haptic queue: events with a start and end strength, faded over their length, the strongest one winning | `haptics.h` 9-33, `haptics.cpp` | NGVR sends single fixed pulses (`[Grab] fHapticSeconds`, `fHapticStrength`). Its use needs a design decision, below |
| Strength from mass: `base + k·mass^0.6`, capped at 1 | `hand.cpp` 1320, 1727, 3133, 3155; `config.h` 96-98 | Same |
| Collision haptics from speed and mass | `physics.cpp` `TriggerCollisionHaptics` 556, `hand.cpp` 53; `config.h` 104-107 | The formula is plain code, but the contact events behind it would be new `hknp` work (ROCK `feedback/FeedbackHaptics`) |
| Sound level from mass (0 / 50 / 100 / 200) | `physics.cpp` `GetSoundLevelByMass` 447 | Only matters if dropped things make noise (item 4) |
| How fingers find a surface: each finger's tip path sampled along a curve, against the triangles near the hand | `math_utils.cpp` `GetIntersections` 1989, `hand.cpp` 1487-1512 | **The curves won't transfer.** `finger_curves.cpp` holds 201 samples per finger for VRIK's Skyrim hand at scale 0.85. NGVR would sample its own from FRIK's open and closed poses, which `tools/magpose` already reads |

## Ranked shortlist

Two rows need a measurement in the headset before deciding: row 14 (the length of a Havok step at 90 Hz) and the snap-turn note under the table.

Ordered by what a player would notice, then by cost. Each row is `idea` unless marked. "FO4 lead" is where the `hknp` or game side would come from. None of these leads has been tried.

| # | What it gives the player | HIGGS | NGVR today | FO4 lead | Proof in game |
|---|---|---|---|---|---|
| 1 | **Grab corpses and ragdolls by a limb and drag them.** Pull worn armour, weapons and items off a body into the hand | `hand.cpp` `ShouldUsePhysicsBasedGrab` 1145 (actors and constrained things are held by a constraint, not moved), `TransitionHeld` 1301, worn items on dead actors about 2505-2590, `SpawnEquippedSelectedObject` 1980, `LootOtherHand` about 3317, `PrePullItem` about 3402 | Grab skips actors (`src/Grab.cpp` 174). Holds by steering a body's velocity, which can't hold a chain of bodies joined by constraints | ROCK `grab/GrabConstraint`, `grab/SkinnedBoneOwner.h`, `native/NativeRagdollSafety`, `object/RagdollBodyScope`. Dynamic Ragdoll System (PLAN.md) | Drag a dead raider by the wrist. Its ragdoll follows without blowing up, and letting go drops it |
| 2 | **The hand grips the surface it touches**, not the middle of the box, and the fingers stop on the mesh | `hand.cpp` `GetRigidBodyToGrabBasedOnGeometry` 1160 (the render or skinned triangles, a bone chosen by skin weights), `GetClosestPointOnGraphicsGeometryToLine` 1212/1432/1754, `math_utils.cpp` `GetSkinnedTriangles` 1791 | `[Grab] bFingersClose` closes the fingers on the body's bounds, a box or a rod | ROCK `grab/MeshGrab.h`, `grab/SurfaceMeshGrabPolicy.h` show FO4's triangles can be read | A bottle grabbed by its neck hangs from the neck, and the fingers rest on the glass |
| 3 | **Feel what you touch and hold.** Bumps scaled by speed and mass, a heavier pulse for heavier things, a fade-in while a thing is selected | Haptics rows above. `config.h` 89-117 (selection, grab, collision, shoulder and mouth strengths) | Fixed pulses on grab, release, stash and the marker (`src/Grab.cpp` 559, 762, 910, 1229, 1255) | Code from HIGGS for the queue and the formulas. Contacts from ROCK `feedback/FeedbackHaptics` | A can buzzes less than a fire extinguisher, and slapping a wall buzzes in proportion |
| 4 | **Dropped and thrown things make noise NPCs hear, and break what they hit** | `physics.cpp` `HeldObjectCollisionListener` 464 (a detection event when a dropped thing hits at 3 m/s or more: silent under 5 kg, then louder at 5, 10 and 50 kg; damage to destructibles at 5 m/s or more, if the dropped thing is at least as heavy) and `AddHiggsDroppedTrackingInfo` 362 | The noise: `[Grab] bThrownNoise` (off), a thing let go watched by its velocity; the game stores the event, no NPC seen reacting yet (HANDOFF). Breaking: `[Grab] bThrownBreaks` (off), the game's own destruction damage | Still to find: CommonLibF4's `SCRIPT_OUTPUT.h` `kScript_CreateDetectionEvent` (104), `GameScript.h` DelayFunctor `kDamageObject` (0x2), and ROCK `collision/ImpactAudioPolicy.h`, `native/NativeImpactAudio` | Throw a can past a sneaking raider: they turn to the noise. Throw a brick at a hanging light: it breaks |
| 5 | **Carrying something heavy slows you and shortens your jumps** | `main.cpp` `UpdateSpeedReduction` 249, `RegisterObjectMass` 232; `hooks.cpp` jump hook 761; `config.h` 164-172 (0.675 % per kg, up to 75 %, fading over 5 s after letting go; jumps cut by up to 65 %) | Weight only slows the thing in the hand (`[Grab] fLightKg`, `fHeavyLeast`, `GrabLogic.h` `HeavyShare`). The player is untouched | ROCK `grab/HeldMassMovement.h`. FO4's own `SpeedMult` actor value | Hold a 40 kg thing: you walk slower until 5 s after you put it down |
| 6 | **Grabbing one thing from a pile doesn't spill the rest** | `hand.cpp` `StartNearbyDamping` 155; `main.cpp` `AddDampedBody` 290; `config.h` 30, 80-83 | Nothing | Changing a nearby body's damping for a moment is ordinary `hknp`, the same calls NGVR's hands already use | Take one can from a shelf of cans without knocking the others off |
| 7 | **Two-handed melee weapons and large objects held in both hands** | `hand.cpp` `TransitionHeldTwoHanded` 1712, and the hand-to-hand alignment factors at 3534 | `[Hands] bTwoHand` is for guns, `[Hands] bTwoHandMelee` (off) for something swung: the left grip on its line turns it about the right hand (HANDOFF, "Two hands on something swung"). `[Grab] bTwoHands` keeps a loose thing in two hands | HIGGS's idea, none of its code: NGVR's own gun hold, on the line `[Physics]` makes the weapon's body round | Swing a sledgehammer with both hands, with the weight between them |
| 8 | **What you hold doesn't push you around**, and the player's capsule ignores small clutter | `main.cpp` `ProcessPlayerProxyCastCollector` 839; `physics.cpp` `PlayerCharacterProxyListener` 534; `hooks.cpp` the proxy cast hooks 797/822 | Hand and weapon bodies are filtered against the player (`[Physics] sCollidesWith`). A held loose thing pressed into the player doesn't move them, measured 2026-11-11 (HANDOFF, push2): a held thing takes the player's collision group (filter 0x80004), so the two don't collide. Not built. The capsule ignoring small clutter as you walk isn't checked. A dragged body (`bBodies`) didn't shove the player: hs7 walked backwards at 341 to 363 units a second dragging a brahmin and 346 to 355 after letting go (measured, HANDOFF) | ROCK `collision/NativePlayerCollisionPolicy.h`, `native/NativePlayerCollisionFilter` | Hold a board against your own legs and walk: you don't get shoved |
| 9 | **Hands set off pressure plates and tripwires** and count as the player | `hooks.cpp` the trigger-entry hook 196 and the `GetRefFromCollidable` hook | `[Physics] bHandsSetOffTraps` (off), traps only: NGVR tests the hand capsules against the traps' bounds and calls the game's enter and leave paths (2208756, 2208757) itself, with no hooks; a pressure plate's events proven (HANDOFF, "Hands setting off traps") | Havok raises no trigger event for a hand's body, so NGVR's own test; tripwires and bear traps not run | Press a pressure plate by hand and the trap fires |
| 10 | **Items inside a held container move with it** | `hand.cpp` container physics, about 3847 | `[Grab] bCarryContents` (off): what rests on or in a held thing is given the held thing's own change of speed each frame; with `bKeepUpWithPlayer` and `[Physics] bHandsAtView` (both off) | Ordinary `hknp`, once 1 holds things by constraint | Lift a box with a can in it: the can stays inside |
| 11 | **A hint before the grip:** the fingers curl a little (HIGGS's 0.9 open) on what the hand would take | `hand.cpp` about 2719/2810 (`selectedCloseFingerAnimValue` 0.9, only below 0.9 m/s hand speed) | A marker and an optional highlight (`[Grab] bMarker`, `bHighlight`) | NGVR's own finger code (`bFingersClose`) | Reaching for a can, the fingers start to curl before the grip is pressed |
| 12 | **Things not worth grabbing are left alone**: hair, blood decals, see-through cards | `math_utils.cpp` `IsHairGeometry` 1511, `ShouldIgnoreBasedOnVertexAlpha` 1570 | Grab picks bodies, not meshes, so this only matters once 2 is in | FO4's own meshes | Matters only with 2 |
| 13 | **Throws take the controller's spin into account** | `hand.cpp` about 2975-3006: the player's velocity, plus the hand's (boosted above 1 m/s), plus ω×r at the centre of mass clamped to 5 m/s; spin ×0.6; the hand ignores the object for 0.1 s | Already mostly there. The thrown velocity is the held thing's own over the last `fThrowSeconds`, which includes the player's motion and the swing, and it keeps its spin (`src/Grab.cpp` 929-931) | Code from HIGGS for the clamp if wanted | A flick of the wrist throws further. Only worth doing if throws feel weak in the headset |
| 14 | **A Havok step that keeps up with the headset**: physics at 70 Hz or faster, up to 3 steps a frame | `hooks.cpp` `UpdatePhysicsTimesHook` 607; `config.h` 174-178 (one step of the frame's length, split in 2 or 3 when the frame is longer than 1/70 s) | `[Game] bPhysicsStepPerFrame` (on) already takes one step of the frame's length, never split: the same as HIGGS's up to 14.3 ms frames, one long step past that. `[Game] bUntieSpeedFromFPS` removes the 8 ms frame clamp. The timing log line now counts every frame's substeps and step length (below) | **Measure first:** log the step length at 90 Hz in the headset. Jitter in held things is the symptom | Held things don't stutter at 90 or 120 Hz |
| 15 | **An API for other mods**: callbacks for pulled, grabbed, dropped, stashed and consumed, plus calls to force a grab or turn a hand off | `include/higgsinterface001.h`, `papyrusapi.h` | None | NGVR's own messaging | Matters once other mods want it |
| 16 | **The gun collides with its own shape**, not a capsule | `hand.cpp` `CreateWeaponCollision` 720 (copies the weapon's collision shape) | `[Physics] bWeaponShape` (off): a hull round each of the weapon's meshes, made with the game's own Havok builder; a sledgehammer's head pushes a can the capsule misses (HANDOFF, "The weapon's own shape"). Off, one capsule (`[Physics] fWeaponRadiusUnits`) plus the wall stop | ROCK's idea, not its code: FO4's held weapon has no shape to copy, as HIGGS's does | A rifle stock knocks a bottle off a table where the capsule would miss it |
| 17 | **Arrows and darts stuck in things can be pulled out** | `hand.cpp` `TransitionHeld` 1301 (embedded projectiles) | Checked 2026-11-11 in Fallout4.esm's PROJ records (DNAM flags): one sticks, the Railway Rifle's spike (`RailwayRifleProjectile` FE26A, arrow type, pins limbs), and it isn't flagged to be picked up, so the game has no item to give for it. Those flagged to be picked up are mines, flares, the Junk Jet's shots, a deathclaw's rock and the homing beacon, none stuck in anything. Nothing like Skyrim's arrows to pull out: not built | **Check first:** whether FO4 has any (Railway Rifle spikes?) | Probably low value |

Not ranked: HIGGS `main.cpp` `SimulatePlayerSpace` 371 carries held and nearby bodies along when the player turns or moves, so they don't trail behind. NGVR's held thing catches up by velocity (`[Grab] fMostUnitsPerSecond=1000`, and it lets go after `fBreakUnits=70` for `fBreakSeconds=0.4`). Try a snap turn and a fast run in the headset before porting this.

The one decision for the user is in row 1. HIGGS holds plain objects by keyframing them, and actors and constrained objects by a constraint. NGVR steers a single body's velocity, which works for loose clutter but can't hold a ragdoll. PLAN.md 4.6 already plans "grab by constraint". Doing that opens rows 1 and 10 and makes 7 easier, at the cost of redoing the hold NGVR has tested. The other choice is a constraint path only for actors, with the velocity hold kept for clutter, as HIGGS itself splits them.

## Already in NGVR (by way of ROCK)

| HIGGS | NGVR |
|---|---|
| Pull from a distance (`FindFarObject` 425) | `[Grab] bPull`. `iPullMode=2` is a flick, with an arc (`fPullArcShare`) |
| Pull to the hand facing you | `bPullPresents` |
| Grab nodes for how a thing sits in the hand (`GetInitialObjectTransformBasedOnGrabNodes` 1110) | `bSavedHolds`, and magpose for magazines and rounds |
| Eat or drink at the mouth (`IsObjectConsumable` 1945) | `bMouthUse` |
| Put away behind the shoulder (`IsObjectDepositable` 1908) | `bStash` |
| Fingers close on what's held | `bFingersClose` (the bounds, see row 2) |
| Two hands on one object | `bTwoHands` |
| Selection shader | `bHighlight`, `bMarker` |
| Hand and weapon collision | `[Physics] bHands`, `bWeapon`, `bGunStopsAtWalls`, `bBipod` |

## Leave out

- **Projectile hits on the held weapon counted as a shield block** (`hooks.cpp` `Projectile_UpdateImpactFromCollector_Hook` 109): FO4 has no shields, and bullets aren't arrows you can parry.
- **Spells, bows and crossbows, beast forms, horses, books and spell tomes**: Skyrim only.
- **VRIK offsets and VRIK finger data**: NGVR's body is FRIK's.
- **The shadow update fix** (`physics.cpp` `ShadowUpdateFix` 309): a Skyrim VR rendering bug. Only revisit if held things' shadows lag in FO4.
- **The activate rollover and button text** (`hooks.cpp`): NGVR has its own hand HUD and prompts.

## Also by adamhynek

PLANCK (Skyrim VR) is HIGGS's companion for melee and hits on ragdolls. NGVR's `[Melee]` (the game's own hit where the weapon touches, `bFists`, `bGunBash`) covers the same ground with ROCK's design. Read it before starting row 1, since the hits on ragdolls there are what a held corpse would need.
