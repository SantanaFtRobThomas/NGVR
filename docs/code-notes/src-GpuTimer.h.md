# Comments from src/GpuTimer.h

Every comment taken out of `src/GpuTimer.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

GpuTimer.h - [Debug] bTraceGpu: GPU milliseconds for each stretch of a stereo frame, from D3D timestamps.

**Line 10**, before `enum Mark : int { kStart, kScope, kWorldL, kImageL, kDlssL, kCopyL, kWorldR, kImageR, kDlssR, kCopyR, kMarkCount };`:

kCopyL and kCopyR: after NGVR's copy of the eye into the texture SteamVR gets, with the sharpening and the HUD drawn into it.
kScope: after [Scope] bRender's third render, first in the frame, whether or not it ran.

**Line 16**, before `void StageStamp(int a_eye, const char* a_name);`:

With [Debug] bTraceStages too: a named mark inside an eye's world render, and the log gives the time from each mark to the next, in the order they came.

**Line 18**, before `bool PassTracing();`:

[Debug] bTraceGpuPasses: GPU time over the whole frame (start to the next start, the UI and the present's work too) split at
each mark: a change of render target or depth target, the first of a run of compute dispatches, and the marks above. A
segment is named by the mark that starts it; every 600 frames the log has the costliest names, ms a frame and marks a frame.

**Line 23**, before `float TakeSpanMs();`:

The span from kStart to kCopyR of the frame last read back, in ms, once: below 0 when none came back since the last call.

**Line 25**, before `float LastSpanMs();`:

The same span of the frame last read back, left for TakeSpanMs: below 0 before any came back. [PerfMeter] reads it.

**Line 27**, before `int Windows();`:

How many 600-frame windows have been logged. [Debug] fMaskRightEye uses it to switch its mask on in every other window.
