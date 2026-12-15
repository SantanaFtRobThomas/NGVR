# Comments from src/HeldWalk.h

Every comment taken out of `src/HeldWalk.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

HeldWalk.h - [Grab] bHeldWalks: PLANCK's grabbed-actor movement. A standing NPC a hand holds (bStanding) walks to where the hand
pulls it, by the game's own movement planner, as PLANCK drives Skyrim's.

**Line 9**, before `void Held(RE::Actor* a_actor, int a_side, const math::Vec3& a_palm);`:

Each frame a hand holds a part of a living, standing a_actor, on the game's update thread: the palm, game units. With bHeldWalks
off and [Grab] bLog on, it's only watched.

**Line 13**, before `bool Walking(RE::Actor* a_actor);`:

Whether the held walk is walking a_actor now: its planner taken and pulled past fHeldWalkStartUnits. [Grab] bStretchLetGo
gives it fStretchWalkingUnits then. The game's update thread.

**Line 17**, before `void LetGo(RE::Actor* a_actor, int a_side);`:

The hand let go of a_actor.

**Line 20**, before `void Update();`:

Each frame, on the game's update thread, after Grab's.

**Line 23**, before `void OnLoadStarting();`:

A load is starting: every actor's planner given back.
