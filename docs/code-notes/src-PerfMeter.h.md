# Comments from src/PerfMeter.h

Every comment taken out of `src/PerfMeter.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

PerfMeter.h - [PerfMeter] bEnabled: a meter beside the off hand with the frame's CPU and GPU time, each as milliseconds and as a bar
of the headset's period, the DLSS mode (the drawn share's nearest with [DLSS] bDynamic), where the pose wait is made, and the refreshes
the headset showed again over the last 30 s (PerfMeterLogic.h). Menu.cpp draws it into a band of its picture; this file has the
figures and where it is. Hidden while NGVR's settings menu, a game menu or the workshop's palette (which sits there) is up.

**Line 15**, before `struct FrameFacts`:

One frame's facts, at its present, on the render thread.

**Line 18**, after `double           frameMs = 0;`: present to present

**Line 19**, after `double           waitMs = 0;`: the render thread's waits for the headset this frame

**Line 20**, after `float            periodMs = 0;`: the headset's

**Line 22**, after `bool             world = false;`: the frame drew the world in stereo

**Line 23**, after `bool             dlss = false;`: DLSS made the eyes

**Line 24**, after `bool             dynamic = false;`: with [DLSS] bDynamic choosing the drawn share

**Line 27**, after `std::string_view model;`: and its model

**Line 33**, before `struct Shown`:

What it shows now. serial changes as the figures are taken again ([PerfMeter] fUpdateSeconds).

**Line 42**, before `bool Current(Shown& a_out, bool a_hidden);`:

False while it's off or hidden. a_hidden: NGVR's settings menu, the palette or a game menu has the hand.

**Line 45**, before `bool PoseOf(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_pose);`:

Where it is for a_frame's hands, a_width by a_height metres; false when its hand isn't tracked.
