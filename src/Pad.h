#pragma once
#include "Headset.h"
#include "PadLogic.h"

namespace ngvr::pad
{
    // once a frame, after the fake input and before anything reads the frame
    void Apply(Frame& a_frame);
    bool On();
    // any thread; index 0 is the left hand
    void HandMaps(Map (&a_out)[2]);
}
