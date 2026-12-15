# Comments from src/Pad.h

The comments taken out of `src/Pad.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

Pad.h - [Input] sPadRegions: each frame's touchpads counted by region (PadLogic.h), before anything reads the frame.

**Line 8**, before `void Apply(Frame& a_frame);`:

Rewrites a_frame's sticks and clickAs for the pads; nothing where sPadRegions doesn't apply. Once a frame, after the fake input.

**Line 10**, before `bool On();`:

sPadRegions applies to the controllers in hand: auto, the Vive's wands ([Prompts] sController's kind, or the runtime's name).

**Line 12**, before `void HandMaps(Map (&a_out)[2]);`:

Each hand's pad's regions now (0 left): the turning stick's [Input] sTurnPad, the other's sMovePad. Any thread.
