# Comments from src/SoftBody.h

Every comment taken out of `src/SoftBody.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

SoftBody.h - [Melee] bSoftBody: the body part a blow of NGVR's lands on gives, and is pulled back to its animation.

**Line 13**, before `void Struck(RE::Actor* a_actor, std::uint32_t a_body, const math::Vec3& a_point, const math::Vec3& a_along, float a_damage, float a_scale = -1);`:

After a blow of NGVR's, on the game thread: the Havok body the weapon touched (0x7FFFFFFF: not known) and where, in game units, the
swing's direction, and the blow's damage. The reaction starts on the next Update. With [Melee] bLog, the body is logged for two
seconds whether bSoftBody is on or not, so the two can be compared. a_scale, 0 or more: the push's scale given, not the damage's
([Grab] bThrownPushes, by a thrown thing's momentum).

**Line 19**, before `void Update();`:

Each frame, on the game thread.

**Line 22**, before `const char* WhyNotShoved(RE::Actor* a_actor);`:

[Melee] bShove: why a_actor can't be shoved, or nothing: a living human, ghoul or super mutant (not a child) on its feet, not in
power armor, furniture, a paired animation, a kill move or interacting. NGVR's own set, bTouch's; PLANCK's ShouldShoveActor
refuses a ghost, a ragdoll, one in furniture, a child and a large race.

**Line 27**, before `bool HeldByFurniture(RE::Actor* a_actor);`:

[Grab] bOutOfFurniture: a_actor is a living human, ghoul or super mutant that bTouch and bStanding refuse only for its furniture
(sitting, sleeping, leaning or reading at a marker), not in power armor: the game's quick stop of the furniture would free it.

**Line 31**, before `bool Solid(RE::Actor* a_actor);`:

[Grab] bStanding: a living actor's ragdoll is in the world now, its bodies moved by physics, by [Melee] bTouch or a blow, so a hand
can hold a part of it.

**Line 35**, before `bool AnimatedBone(RE::Actor* a_actor, std::string_view a_bone, math::Vec3& a_at, math::Mat3& a_turn, float a_newerThan = 0.25f);`:

[Grab] bFootTrip and bStretchLetGo: where a_actor's animation has bone a_bone (any of its animation skeleton's) this frame while a hand holds it solid, in the
world, game units: its origin and its turn. False if it isn't known, or older than a_newerThan seconds. From the pose its graph
hands the ragdoll driver: its bones themselves follow the ragdoll's bodies.

**Line 40**, before `bool AnimatedBones(RE::Actor* a_actor, std::span<const std::string> a_bones, std::vector<math::Vec3>& a_at, std::vector<std::uint8_t>& a_known,`:

[Grab] bHeldWalks: AnimatedBone's origin for each of a_bones at once, from one pose: a_known[i] says whether a_at[i] was found. False
if the pose isn't known or is older than a_newerThan seconds.

**Line 45**, before `bool InPairedAnimation(RE::Actor* a_actor);`:

[Grab] bHeldWalkThroughClips: whether a_actor is in a paired animation the game is running, its inSyncAnim bit confirmed with the
game's sync manager (the bit can stay set, as on an actor just placed). The game's update thread.

**Line 49**, before `bool IsTripBone(std::string_view a_bone);`:

[Grab] bFootTrip: a_bone is one of sFootTripBones.

**Line 52**, before `void Hold(RE::Actor* a_actor);`:

[Grab] bStanding: a hand holds a part of it: it stays in the world, at fTouchStiffness, for fTouchSeconds more. Each frame it's held,
on the game thread.

**Line 56**, before `void Yank(RE::Actor* a_actor, std::uint32_t a_held, const math::Vec3& a_handUnits, float a_roomSpeed, std::string_view a_past);`:

[Grab] bYank: a hand let go of a part of it moving faster than fYankMetresPerSecond in the room (bStretchLetGo: stretched with the hand
at fStretchYankMetresPerSecond): its ragdoll's bodies are given the hand's velocity (a_handUnits, game units a second), scaled for
their joints from body a_held, and it's knocked down. a_past names the speed it was past, for the log. Game thread, after the let go.

**Line 61**, before `void Trip(RE::Actor* a_actor, std::uint32_t a_held, const math::Vec3& a_handUnits, float a_pulled);`:

[Grab] bFootTrip: a held foot of it was pulled a_pulled units from where its animation has it: it's knocked down with no push of the
knock-down's own (PLANCK's RagdollActor), and its bodies given the hand's velocity (a_handUnits) from body a_held as a yank's are.
Game thread, after the grip's let go.

**Line 66**, before `void InstallHooks();`:

At GameDataReady, with bSoftBody on. Nothing when DynamicRagdollSystem.dll is loaded: DRS reacts to NGVR's blows as to any hit.

**Line 69**, before `void OnLoadStarting();`:

A load is starting: every reaction is ended.
