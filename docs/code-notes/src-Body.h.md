# Comments from src/Body.h

Every comment taken out of `src/Body.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Body.h - the third-person model, your own body in VR.

**Line 6**, before `void Update();`:

Before the eyes, on the render thread: shows the model and puts it under the head.

**Line 8**, before `float Scale();`:

The model's size now: [Body] fScale, or as measured from the head at the last recentre. 0 before the body has been shown. Any thread.

**Line 10**, before `struct Anchors`:

[Holsters]: where the bones holster slots hang on (HolstersLogic.h's kBoneNames) were last drawn, in the world, and the body's
forward. False before the body's been shown, or if that was over a quarter of a second ago (not first person, power armor without
the body, a load). Any thread.
