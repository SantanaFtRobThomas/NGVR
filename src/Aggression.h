// Aggression.h - [Grab] bAggression: PLANCK's aggression without its lines. Someone held, shoved or knocked down by the player too long
// is bumped now and then, then assaulted (the game's SendAssaultAlarm) and fights; far enough away, it's forgiven.
#pragma once

namespace ngvr::aggression
{
    // What the player did to a_actor, on the game's update thread: a hand holds them this frame (bStanding or bKnockedDown), a shove of
    // bShove's landed, a yank of bYank's knocked them down. Each is counted at the next Update.
    void Held(RE::Actor* a_actor);
    void Shoved(RE::Actor* a_actor);
    void KnockedDown(RE::Actor* a_actor);

    // Each frame, on the game's update thread, after Grab's, Melee's and SoftBody's.
    void Update();

    // A load is starting: everyone's forgotten.
    void OnLoadStarting();
}
