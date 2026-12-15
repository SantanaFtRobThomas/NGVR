# Comments from src/WaitLogic.h

The comments taken out of `src/WaitLogic.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

WaitLogic.h - [VR] bWaitWhenLate: with bWaitAtGBuffer, which frames make their pose wait at the left eye's G-buffer.

The wait made as the world's render starts draws the head as the wait returns; made at the left eye's G-buffer, the render thread's
setup and culls run while the GPU finishes the frame before, so the frame is shorter (Diamond City on the headset, 25 November:
14.23 to 14.46 ms against 13.89, batch-1305), but the head is drawn from before them, and a warp to the newest head turns the
picture further on quick turns. So the wait is made at the world's render while the frames hold the headset's period that way, and
at the G-buffer only while they don't.

Off (the wait at the world's render): the frames are judged in windows. A window's mean, its longest few left out (a hitch or two),
over the period by more than lateShare is late; two late windows in a row turn the G-buffer wait on.
On: after a while it's tried off again (a probe). A probe holds when its first probeWindows windows all hold; one late window turns
it back on, and the next probe waits twice as long (to maxProbeSeconds). Turned on again within recentSeconds of a probe that held
counts as a failed probe too: a probe's first windows can hold where the frames run late a second later (Diamond City after a load,
hgT1, batch-1306) or ten seconds later (hjD1, batch-1308). A frame over four periods drops the window it's in. A new place (a load: NewPlace) brings the next probe forward to
firstProbeSeconds.

**Line 52**, before `Step Add(float a_frameMs, float a_periodMs)`:

One world frame: its time frame to frame and the headset's period, in ms. What changed; kNone when nothing.

**Line 93**, before `void NewPlace()`:

A load: the place may be lighter, so the next probe comes after firstProbeSeconds.
