#pragma once
// Hands.h - the first-person arms and weapon on the controllers, and shots from the muzzle.
#include "Headset.h"

namespace ngvr::hands
{
    // Hooks the weapon's launch. Before the game's first frame.
    void InstallHooks();

    // When the game's forms have loaded: [Hands] bViewRecoil.
    void OnGameData();

    // Adjusting a weapon's grip with the sticks: the game gets nothing from the controllers meanwhile.
    bool Adjusting();

    // Lays the first-person skeleton under the head and the hands on the controllers, for this frame's picture. Call before the eyes are rendered.
    void Update(const Frame& a_frame);

    // True when Update has posed the skeleton this frame: the first-person camera then belongs at the head, in a_out (first-person space).
    bool FirstPersonHead(float a_out[3]);
}
