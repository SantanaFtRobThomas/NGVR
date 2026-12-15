# Comments from src/Aggression.cpp

Every comment taken out of `src/Aggression.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Aggression.h"`:

Aggression.cpp - [Grab] bAggression: PLANCK's NPCData::StateUpdate, its states and times (planck::StepAggression), without its lines:
Fallout 4 has none for it (docs/PLANCK.md, row 12). PLANCK's bump rebuilds Skyrim's GetBumpedEx; here it's the game's own
ActionBumpedInto, as bShove's fallback. The assault is the game's: Papyrus's Actor.SendAssaultAlarm, called as PLANCK calls Skyrim's,
and the forgiving Actor.StopCombatAlarm on the player.

Who's counted: a living human, ghoul or synth (the race's ActorTypeNPC, PLANCK's test), not a child, not the player's teammate
(PLANCK's followersSkipAggression). Not ported: PLANCK's relationship rank, calmed and in-a-vehicle tests, the player swimming or
staggered, and its hand touches (bTouch's pushes count nothing).

**Line 30**, after `bool                held = false, shoved = false, knocked = false;`: since the last Update

**Line 34**, after `std::unordered_map<std::uint32_t, Tracked> g_tracked;`: by form id; the game's update thread only

**Line 35**, after `std::unordered_set<std::uint32_t>          g_teammatesSaid;`: logged once each

**Line 53**, before `constexpr RE::TESFormID kNpc = 0x00013794, kChild = 0x001157E8;`:

Fallout4.esm's ActorTypeNPC (HumanRace, GhoulRace, the Gen 2 synths) and ActorTypeChild.

**Line 62**, before `using Native_t = void(void*, std::uint32_t, RE::Actor*);`:

The game's Papyrus natives, (vm, stack, self): neither of these reads the first two. Each is checked against what was read in
1.11.240 before it's called.

**Line 68**, before `static Native_t* const fn = [] {`:

Actor.SendAssaultAlarm (2251635): 2229832 (self, the player, 0), then the process's 2231840.

**Line 79**, before `static Native_t* const fn = [] {`:

Actor.StopCombatAlarm (2251667): 2234049 (the crime's singleton, self, 0), then self's virtual, then 2229876.

**Line 88**, before `bool Teammate(const RE::Actor* a_actor)`:

Actor.IsPlayerTeammate (2251864) reads bit 26 of the actor's flags at +0x2D0.

**Line 149**, before `const bool canAggress = ui && !ui->GameIsPaused() && player->knockState == 0;`:

PLANCK's canPlayerAggress: a hold counts only while no menu has the game paused and the player is on their feet.

**Line 183**, after `in.exempt = in.distance < 2;`: PLANCK's closeActorMinDistance: one sharing the player's place is in a scene

**Line 195**, after `if (bumped) melee::PainGrunt(actor, "bumped");`: [Melee] bPainGrunts

**Line 200**, after `if (out.assault && now - t.alarmAt >= 1) {`: NGVR's: once a second at most while the alarm doesn't take, where PLANCK sends it each frame

**Line 217**, before `if (t.state.mood == planck::Mood::kNormal && t.state.accumulated <= 0 && now - t.state.lastInteraction > set.stopDelay) {`:

Back to nothing and left alone a while: forgotten, counted again from the next.
