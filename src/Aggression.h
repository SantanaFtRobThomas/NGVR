#pragma once

namespace ngvr::aggression
{
    // on the game's update thread; each is counted at the next Update
    void Held(RE::Actor* a_actor);
    void Shoved(RE::Actor* a_actor);
    void KnockedDown(RE::Actor* a_actor);

    // each frame on the game's update thread, after Grab's, Melee's and SoftBody's
    void Update();

    void OnLoadStarting();
}
