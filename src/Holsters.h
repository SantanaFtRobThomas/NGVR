// Holsters.h - [Holsters]: weapons put away on your body and drawn from it by hand (HolstersLogic.h; VirtualHolsters' design).
#pragma once

namespace ngvr::holsters
{
    // The camera's update, on the game's thread: the gun hand against the slots, the button's press, the equip.
    void Update();
    // Whether a_side's holster button is the holsters' and not the game's: from a press begun in a slot that acts, to its let-go.
    bool OwnsButton(int a_side, unsigned a_bit);
    // Whether a_side's hand is in a slot that would act on a press now (Throw leaves such a press alone).
    bool AtSlotThatActs(int a_side);
}
