#pragma once

// [Pipboy] bHideFlyingTape: a holotape played from the world. The flat game's first-person animation brings the tape into the Pip-Boy's
// deck from where its right hand would be; NGVR's hands are where yours are, so the tape flew through the air to the deck from there.
namespace ngvr::holotape
{
    // Main thread, each frame after the camera's update: the tape hidden while it's further from the deck than [Pipboy] fTapeShowCm.
    void Update();
}
