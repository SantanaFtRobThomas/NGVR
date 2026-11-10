#pragma once

namespace ngvr::workshop
{
    // Applies [Workshop]'s load-time patches. Call once, at plugin load.
    void InstallPatches();
    // Once the game's data is loaded: the log's event sinks, with [Workshop] bLog=1.
    void OnGameData();
    // Each frame on the game's update thread: [Workshop] bGridSnap and bOutlines onto the game's settings, and the log's look at the
    // budget meter.
    void Update();
    // Whether workshop mode is on, from the game's WorkshopModeEvent; any thread.
    bool InMode();
    // [Workshop] bStickRotates is on, workshop mode is, and something's held to place: the turning stick rotates it (Input.cpp) and
    // doesn't turn the player (Camera.cpp). From the last Update; any thread.
    bool StickRotates();
    // [Workshop] bStickBrowses is on and workshop mode is: the turning stick is the menu's d-pad (Input.cpp) and doesn't turn the player
    // (Camera.cpp). Any thread.
    bool StickBrowses();
    // With bStickBrowses: the grip of the turning stick's hand is held, so the stick's x rotates what's held (bStickRotates) instead of
    // stepping the row. Input.cpp sets it each poll.
    void SetBrowseGripHeld(bool a_held);
    // What the stick asks of what's held this poll (Input.cpp): a_turn, -1 to 1, stick right as the right trigger turns it; a_push, up
    // is further off. Update turns it with the game's rotate when TurnsByStep, and pushes or pulls it with bStickPushPull.
    void SetStick(float a_turn, float a_push);
    // fRotateSpeed (or fRotateFineSpeed, with bRotateFine) isn't 0 and the game's rotate was found: Update turns what's held, not the
    // pad's triggers.
    bool TurnsByStep();
}
