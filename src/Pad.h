#pragma once
// Pad.h - [Input] sPadRegions: each frame's touchpads counted by region (PadLogic.h), before anything reads the frame.
#include "Headset.h"
#include "PadLogic.h"

namespace ngvr::pad
{
    // Rewrites a_frame's sticks and clickAs for the pads; nothing where sPadRegions doesn't apply. Once a frame, after the fake input.
    void Apply(Frame& a_frame);
    // sPadRegions applies to the controllers in hand: auto, the Vive's wands ([Prompts] sController's kind, or the runtime's name).
    bool On();
    // Each hand's pad's regions now (0 left): the turning stick's [Input] sTurnPad, the other's sMovePad. Any thread.
    void HandMaps(Map (&a_out)[2]);
}
