# Comments from src/Melee.h

Every comment taken out of `src/Melee.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Melee.h - a swing that lands where it touches, not where the game's animation says.

**Line 6**, before `void Update();`:

Each frame, on the game's update thread.

**Line 9**, before `void LetGoOf(RE::Actor* a_actor);`:

[Melee] bShove: a hand has let go of a_actor, so it isn't shoved for fShoveCooldownSeconds (PLANCK stamps the let-go as a shove).
The game's update thread, as Update.

**Line 13**, before `void InstallHooks();`:

Stops the game's own melee hit, whose reach and cone have nothing to do with where your hand went. Call when the game's data is ready.

**Line 16**, before `bool TriggerWeaponOut();`:

[Melee] sTriggerWeapons: the drawn melee weapon's trigger still goes to the game (the Ripper's rev). Any thread.

**Line 19**, before `void PainGrunt(RE::Actor* a_actor, const char* a_why);`:

[Melee] bPainGrunts: a_actor says its race's Hit topic (sPainTopics), once each fPainGruntCooldownSeconds; a_why for the log. Any
thread the game's own say can run on: the update thread, as a shove, a take or a bump.
