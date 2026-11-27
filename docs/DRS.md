# Dynamic Ragdoll System: what NGVR can take from it for melee

Status: report, 2026-11-11. The user: "Softbody physics for melee: if dismemberment/locational melee damage mods exist, build off those. If not, investigate, plan, and execute how to implement it here." Everything about DRS below was **read** in its source and its notes. The NGVR rows say which were built and run.

Source: 80x08/DynamicRagdollSystem-F4 at 820f5ce (2026-11-09), an F4SE plugin built on CommonLibF4. Its licence file is GPL v3 with no "or later" grant, so it's treated as GPL-3.0-only, as HIGGS is: code taken from it goes in `src/DrsLogic.h`, marked GPL-3.0-only, with no NGVR code in it, and gets a row in `docs/UPSTREAM.tsv`. `tools/upstream.sh drs` keeps the clone in `refs/drs`. It targets OG 1.10.163 and maps every address it uses to 1.11.240 in `RE_NOTES_AE.md`; NG is left out.

## What was looked for

| Looked for | Found | Source and licence | Use |
|---|---|---|---|
| Locational damage mods for FO4 | Better Locational Damage (Nexus 101805 and 74413), Locational Damage Overhaul, DirectHit, Locational Damage Improvements (62687), Live Dismemberment (40095), ParrySystem (104757) | No source found: Nexus pages refuse a fetch, and a GitHub search for "locational damage fallout" finds nothing | None |
| Dismemberment on GitHub | LZB7/Fallout-4-High-Poly-Dismemberment-Fix | MIT | A shader fix for dismembered high-poly heads, not a mechanic. Not needed |
| Physical hits on FO4 ragdolls | **80x08/DynamicRagdollSystem-F4** | GPL-3.0 | The base for the "softbody" part, below |
| VR melee in Skyrim | PLANCK (physical hits, active ragdoll) | adamhynek/activeragdoll, GPL-3.0 (the user's link of 27 November; this line said none was found) | `[Grab] bKnockedDown` (off): its idea of taking a knocked-down NPC's ragdoll as a dead one's, none of its code |
| VR melee in Skyrim | SamuelJohnBrown/Biting-Axes (weapons bite into a body on a hard swing and stick until pulled free) | MIT | An idea for later, with HIGGS-style grabbing |
| FO4 melee on GitHub | ReidenXerx/fo4-finishers (more kill moves) | MIT | Not physics |

So the locational part is the game's own, and the soft body comes from DRS.

## The game's own locational damage for a blow (built: `[Melee] bLimbAtContact`)

A blow's HitData is set up by 2236845 (0x140e36ad0), the call NGVR hooks at 2231181+0x28B. At +0x677 it calls its limb finder, 2236863 (0x140e393c0), which writes the limb at HitData+0xD0 (the chosen body part's byte +0x115) and its limb damage at +0x9C (from 0x1406cc660). DoHitMe reads +0x9C. A projectile's hit takes the limb from the projectile. A blow has none, and for the player as attacker the finder:

1. asks the player's eye: GetEyeVector, Actor vfunc 0xE7 (CommonLib), called as `call [rax+0x738]` at +0x51D;
2. picks into the target's 3D along it, up to 512 units (0x140e47570 at +0x54D);
3. if that finds nothing, takes the node nearest a point by the attacker (0x1406ad670 at +0x727; the point from 0x140cd0ad0, scaled by 0.0142875 into Havok units);
4. turns the node into a limb (0x140c87e40 at +0x752).

The impact's location isn't read. In every run (lc4k, lc5k) the pick found nothing, with the eye or along the swing, so step 3 decided: the left upper arm of a raider facing the player, wherever the blow landed. With `bLimbAtContact`, while the setup runs for a blow of NGVR's, the eye is put 24 units back along the swing looking through the contact (in case a pick does hit), and step 3's point is the contact.

CommonLib's `HitData` has `damageLimb` at +0xD4. text.asm says the limb is at +0xD0: 0x140c92bd0, called by DoHitMe, passes +0xD0 to 0x140617b40, which takes a limb up to 0x19 and returns the body part at +0x58 + 8·limb; the code that marks a HitData empty writes -1 there, and every run logged +0xD4 as 0. DRS reads `damageLimb` at +0xD4 for its logs and for its head-loss check, so that check may never see a head. Worth telling its author.

Proof: HANDOFF, Melee, "Locational damage".

## What DRS does

| # | What | DRS | Hooks and addresses (1.11.240) | Settings |
|---|---|---|---|---|
| 1 | **Hit reaction.** A living NPC that's hit goes soft where it's struck and is pulled back to its animation over about a second. The body part hit is pushed along the shot, its neighbours less | `Reaction.cpp` `QueueReaction` 115, `ProcessPending` 570, `InjectRigidBodyControls` 239, `Hook_DriveToPose` 321, `ApplyHitPush` 718, `EndStumble` 849 | DoHitMe call 2229323+0x8F7; driveToPose call 2256836+0x144 (target 2258034); graph slot 19 (2256904) with return addresses 2256850+0x6F and 2229934+0x4F3; AddRagdollToWorld 2230588, register 2230583, remove 2230587; SetMotionType 2277723; set layer on a tree 2278105; linear impulse 2721630 | `[Reaction]` fReactionTime 1.5, fHitSoftness 0.1, fRecoverTime 0.8, fBlendOut 0.3, fHitPush 8, fBodyPush 5.5, fPushDamageRef 25, fMaxCatchUpSpeed 7 |
| 2 | Resized skeletons keep their proportions in any ragdoll | `Hook_PostPhysics` 496 | postPhysics call 2256837+0x1DC (target 2258035) | none |
| 3 | Death: the body stumbles, a hand clutches the wound, it twitches, braces and rolls | `Death.cpp` | Actor vtable slot 0x117 KillImpl (2230339) and the above | `[Death]` |
| 4 | Burning: flailing, staggering, a fall | `Reaction.cpp` 975-1240 | `KnockExplosion` and the above | `[Burning]` |
| 5 | Knocked-down NPCs brace and flail | `ScanForKnockdowns` 946 | the above | none |

How row 1 works, from the source and `RE_NOTES.md`: on a hit (DoHitMe, before the game applies it) the NPC is queued. On the next update the graph is enrolled (AddRagdollToWorld, then register: what a knockdown does), the ragdoll's bodies are made dynamic on layer 33 (BipedNoCC, so the NPC's own controller doesn't climb onto them), and for fReactionTime the generator output's track 13 (rigid-body controls) is written in the driveToPose hook: every gain scaled by a stiffness that starts at fHitSoftness and rises to 1 over fRecoverTime, so the engine's own controller pulls the bodies to the animation, weakly at first. The postPhysics blend then shows the bodies on the skeleton. Once the bodies are dynamic, one linear impulse per body: fHitPush on the body hit, fBodyPush halved per joint for up to three joints, all scaled by damage over fPushDamageRef. A melee hit carries no body, so DRS pushes the whole upper body. Slot 19 answers "not ragdolled" to the movement update and the graph's root motion, so the NPC keeps walking. At the end: keyframed again, layer 8, the registration removed (without it the NPC never moves again).

## What NGVR should take, ranked

| # | What the player gets | From | Kind | Cost | Proof in game |
|---|---|---|---|---|---|
| A | The struck limb takes the blow: an arm or leg crippled where it was hit, a head blow counts as one, and a killing blow takes that part off | The game (above) | NGVR's own | Built | Limb conditions before and after, on and off: lc6k, lc6r on, lc5k, lc7k off (HANDOFF, Melee, "Locational damage") |
| B | The struck body part gives: row 1 for NGVR's blows, the push on the body the weapon touched (NGVR's ray knows it) along the swing, scaled by the swing's speed | DRS row 1 | idea, plus `DrsLogic.h` code for the push falloff and the gain scaling | Built: `[Melee] bSoftBody`, `SoftBody.cpp`. Two hooks (driveToPose, slot 19), the enrol and the undo, the world lock | A raider struck on the arm: the arm's body moves off its animation and comes back within fReactionTime; the NPC still walks; off, nothing. HANDOFF, Melee, "Soft body" |
| C | A killing blow makes the body stumble and fall, not play a death animation | DRS row 3 | idea | Large | |
| D | Resized NPCs keep their size when ragdolled | DRS row 2 | idea | Small, once B's hooks exist | |

**Conflict.** A player who installs DRS beside NGVR gets two hooks at the DoHitMe call, the driveToPose call and slot 19. NGVR hooks none of them today: its melee hooks are 2229323+0x7BA (the hit frame, a different call in the same function) and 2231181+0x28B, and its physics step patches bytes inside 2277710 while DRS hooks the vtable slot that points at it. So DRS and NGVR as they are can both run, and DRS would react to NGVR's blows as to any hit, though without a body hit, as for any melee. If B is built, NGVR must look for `DynamicRagdollSystem.dll` in `Data/F4SE/Plugins` and leave the reaction to it. DRS can't be installed here to test that: it's a downloaded DLL.

**Making DRS react to the right body without porting anything.** DRS reads the hit body from the impact's collision object at +0x30 and the direction from +0x20. NGVR already writes the swing's velocity at +0x20. The body NGVR's ray ends on is not a ragdoll body (sbc1: the ray's 3452, the ragdoll's nearest 3463, which stayed on layer 8 while the ragdoll went to 33), so +0x30 would have to be the collision object of the ragdoll body nearest the contact, as `SoftBody.cpp` picks it. +0x30 may be a counted pointer: check before writing a raw one. Not done.

**Joint fitting, worth telling DRS's author.** `FitJointsToSkeleton` moves one pivot onto the other where the bodies are at the hit. The ragdoll has no clavicle, so a shoulder's pivots are apart with the pose: 13 to 29 % of the pivot on a raider of size 1 (NGVR's sbj1 to sbj3, sbj9). So it fits size-1 adults too, keeps that one pose's shoulder for the NPC's life, and fits its own copy again at the next hit, the old copy's reference kept. On sbj9's raider a later pose had the fitted shoulder 57 % apart. The copy's destructor releases the motors at +0x100, +0x108 and +0x110 (a hinge's at +0xD0), which the copy doesn't add a reference to. NGVR's `bSoftBodyFitJoints` multiplies both pivots by the skeleton's size instead, where the middle joint shows the size (HANDOFF, Melee, "Joints sized to the skeleton").

## Verifying DRS's addresses

DRS checks every call site's bytes before it patches (an `E8` whose target is the expected function, or `FF 90 98 00 00 00` for slot 19) and refuses on a mismatch. NGVR would do the same, and also read each site in `re/text.asm` before building, which is the second source for each address (the first is DRS's map). The impulse wrappers are checked by DRS against 40 exact bytes.
