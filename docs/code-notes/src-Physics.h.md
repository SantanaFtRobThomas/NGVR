# Comments from src/Physics.h

Every comment taken out of `src/Physics.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Physics.h - bodies in the game's physics world that follow your hands.

**Line 13**, before `void Update();`:

Each frame, on the game's update thread.

**Line 16**, before `const char* NameOfOurs(std::uint32_t a_body);`:

What of NGVR's a body of the player's world is, for a log: "the right hand's body", "a part of the weapon in hand"; null if none of
them. Never waits: null too while the bodies are being updated.

**Line 20**, before `void LetThrowPast(float a_seconds);`:

[Throw] fPastHandsSeconds: for that long, from a throw's launch, the bodies of both hands and of the weapon in hand touch nothing, so
the throwable leaves without striking them. On the game's update thread, before the launch.

**Line 24**, before `void KeepCasingsFromShots();`:

[Hands] bCasingsPassShots: for kCasingFrames after each of the player's shots, a body near the player on the projectile layer with no
reference, named as a spent case (sCasingNames, or the file its ammo names: '308Casing'), goes onto the shell casing layer. Each
frame, on the game's update thread, whether or not [Physics] is on.

**Line 29**, before `void LogHandsAgainstDrawn();`:

[Physics] bLog: each hand's body against where the hand is drawn, every 30th frame. Called once the headset has placed the camera,
when hands::WorldHand gives where the arms are drawn whatever bHandsAtView is.

**Line 33**, before `void InstallHooks();`:

[Physics] bLog: every trigger volume's event, and what the scripts are told entered and left, logged; and bHandsSetOffTraps's check of the
game's trigger code. At GameDataReady, with the settings read.

**Line 37**, before `void OnLoadStarting();`:

A load empties the worlds behind our back, so the bodies go first and none come back until it's over.

**Line 41**, before `struct Anchor`:

---- For a constraint to hang from ([Grab] bBodies) ----

A keyframed body of NGVR's own that touches nothing (bit 14 of its filter), driven to the hand as the hand bodies are. Whoever makes one
owns it and its world: no locks here. HIGGS holds a ragdoll by a constraint from its hand body; this is that body, kept apart from the
hand capsules above so neither's life depends on the other's.

**Line 58**, before `struct BallSocket`:

The game's hkpBallAndSocketConstraintData, in storage the caller keeps for as long as the constraint lives. Havok neither counts nor frees it
(its memory size is 0, as a packfile object's is).

**Line 64**, before `std::uint32_t Join(RE::hknpWorld* a_world, BallSocket& a_data, std::uint32_t a_bodyA, const math::Vec3& a_pivotA, std::uint32_t a_bodyB, const math::V`:

A ball-and-socket constraint joining a point on body A to a point on body B, each in its body's own frame, in Havok's metres. The constraint's
id, or 0x7FFFFFFF if the game's functions weren't as expected (logged once).

**Line 67**, before `bool          StillJoined(RE::hknpWorld* a_world, std::uint32_t a_constraint, const BallSocket& a_data, std::uint32_t a_bodyA, std::uint32_t a_bodyB);`:

Whether the world's slot a_constraint still joins these two bodies with this data. The game's destroyBodies leaves a body's constraints in
place, and a destroyed id is handed out again, so this is checked before the constraint is destroyed and each frame it's held.

**Line 70**, before `void          Unjoin(RE::hknpWorld* a_world, std::uint32_t a_constraint, const BallSocket& a_data, std::uint32_t a_bodyA, std::uint32_t a_bodyB);`:

Destroys it only if it's still ours.
