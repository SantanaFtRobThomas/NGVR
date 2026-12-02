// HeldWalk.h - [Grab] bHeldWalks: PLANCK's grabbed-actor movement. A standing NPC a hand holds (bStanding) walks to where the hand
// pulls it, by the game's own movement planner, as PLANCK drives Skyrim's.
#pragma once

#include "MathLogic.h"

namespace ngvr::heldwalk
{
    // Each frame a hand holds a part of a living, standing a_actor, on the game's update thread: the palm, game units. With bHeldWalks
    // off and [Grab] bLog on, it's only watched.
    void Held(RE::Actor* a_actor, int a_side, const math::Vec3& a_palm);

    // Whether the held walk is walking a_actor now: its planner taken and pulled past fHeldWalkStartUnits. [Grab] bStretchLetGo
    // gives it fStretchWalkingUnits then. The game's update thread.
    bool Walking(RE::Actor* a_actor);

    // The hand let go of a_actor.
    void LetGo(RE::Actor* a_actor, int a_side);

    // Each frame, on the game's update thread, after Grab's.
    void Update();

    // A load is starting: every actor's planner given back.
    void OnLoadStarting();
}
