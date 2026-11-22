#pragma once

// [Pipboy] bHideFlyingTape: a holotape played from the world. The flat game's first-person animation brings the tape into the Pip-Boy's
// deck from where its right hand would be; NGVR's hands are where yours are, so the tape flew through the air to the deck from there.
// [Pipboy] bTapeInHand: a holotape lying in the world taken in the hand without the Pip-Boy by its grip, and played as it's brought to the
// deck (the user's play test of 2026-11-22c, item 13: "It would be nice if you picked them up and brought them close to the pip-boy").
// Holotapes aren't loose things the grab can hold: their references have no physics.
namespace ngvr::holotape
{
    // Main thread, each frame after the camera's update: the tape hidden while it's further from the deck than [Pipboy] fTapeShowCm; with
    // bTapeInHand, the grip against the tapes near the hand, the held tape against the deck.
    void Update();
    // Whether a_side's grip is the tape's, so Input.cpp keeps it from the game: claimed ahead while the palm's within reach of a tape,
    // and from a press begun so to its let-go.
    bool OwnsGrip(int a_side);
}
