# Comments from src/Aggression.h

The comments taken out of `src/Aggression.h` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Aggression.h - [Grab] bAggression: PLANCK's aggression without its lines. Someone held, shoved or knocked down by the player too long
is bumped now and then, then assaulted (the game's SendAssaultAlarm) and fights; far enough away, it's forgiven.

**Line 7**, before `void Held(RE::Actor* a_actor);`:

What the player did to a_actor, on the game's update thread: a hand holds them this frame (bStanding or bKnockedDown), a shove of
bShove's landed, a yank of bYank's knocked them down. Each is counted at the next Update.

**Line 13**, before `void Update();`:

Each frame, on the game's update thread, after Grab's, Melee's and SoftBody's.

**Line 16**, before `void OnLoadStarting();`:

A load is starting: everyone's forgotten.
