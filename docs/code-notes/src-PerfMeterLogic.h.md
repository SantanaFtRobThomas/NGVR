# Comments from src/PerfMeterLogic.h

Every comment taken out of `src/PerfMeterLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

PerfMeterLogic.h - [PerfMeter] bEnabled: the figures the meter on the off hand shows. No game or graphics types.

CPU: the render thread's time a frame less its waits for the headset (the pose wait, wherever it's made), so what it spent on the
frame. GPU: the GPU's span over the stereo frame, from D3D timestamps (GpuTimer.h): its work and any gaps where it waited on the CPU
inside the frame. Each as milliseconds and as a share of the headset's period, the time a frame has. Reprojected: the headset's
refreshes over the last 30 s that had no new frame, from the presents' times (refreshes in the span less frames): a runtime that
shows each late frame later rather than at a missed vsync (ALVR) has no count of its own. [PerfMeter] bMenusApart: those at a menu's
opening or closing, or at a loading screen, are counted apart, so a menu's stall doesn't read as the play's (the user's play test of
26 November: the line went amber after menus).

**Line 21**, before `class Presents`:

The presents' times, in seconds, over the last a_keep seconds, each with the menus' state as it ended (any number that changes as a
menu opens or closes) and whether it drew the world.

**Line 34**, before `int Reprojected(double a_periodMs) const`:

Refreshes in the span with no new frame: the span over the period, less the frames that ended in it.

**Line 42**, before `int AtMenus(double a_periodMs, double a_seconds) const`:

Of those, the ones at menus: in a frame that ended on a loading screen (no world drawn), or that ran within a_seconds of a
menu opening or closing. Each frame's share is its time over the period, less the one refresh it had.

**Line 61**, after `std::deque<double>  m_changes;`: when the menus' state changed

**Line 64**, before `class Recent`:

A mean over the last kCount values given.

**Line 89**, before `inline float Fill(float a_ms, float a_periodMs, float a_most = 1.25f)`:

A meter's fill, the time over the period, 0 to a_most.

**Line 95**, before `enum class Band { kGood, kTight, kOver };`:

What the meter shows: under 85% of the period green, to 100% amber, over it red.
