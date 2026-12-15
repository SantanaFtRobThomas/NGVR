// port of PLANCK's grabbed-actor movement: the game's own movement planner walks the held NPC, as PLANCK drives Skyrim's
#pragma once

#include "MathLogic.h"

namespace ngvr::heldwalk
{
    // each frame a hand holds a living, standing actor, on the game's update thread; palm in game units
    void Held(RE::Actor* a_actor, int a_side, const math::Vec3& a_palm);

    // game's update thread; [Grab] bStretchLetGo uses fStretchWalkingUnits while this is true
    bool Walking(RE::Actor* a_actor);

    void LetGo(RE::Actor* a_actor, int a_side);

    // each frame on the game's update thread, after Grab's
    void Update();

    void OnLoadStarting();
}
