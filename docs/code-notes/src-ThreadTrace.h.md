# Comments from src/ThreadTrace.h

Every comment taken out of `src/ThreadTrace.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

ThreadTrace.h - [Debug] bTraceWaits, bTraceD3dCalls and bTraceDepth: what the render thread blocks on, how many D3D calls it makes a frame, and each stage's depth states.
They answer whether the render thread's work could move to other cores. Slow enough to skew timing, so off to play and to measure.

**Line 9**, after `void Install(ID3D11DeviceContext* a_context);`: reads the settings; nothing happens unless one is on

**Line 10**, after `void FrameDone();`: on the render thread, once a stereo frame; logs every 600 frames

**Line 11**, after `const char* EnterStage(const char* a_name);`: names the stage for bTraceDepth's counts; returns the one it replaces

**Line 14**, after `void SetPath(bool a_on);`: the render thread: the frame's path, the pose wait's end to the right eye's last copy, begins (true) or ends
