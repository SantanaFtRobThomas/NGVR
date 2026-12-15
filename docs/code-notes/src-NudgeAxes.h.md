# Comments from src/NudgeAxes.h

Every comment taken out of `src/NudgeAxes.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

NudgeAxes.h - nudge mode's X, Y and Z ([Workshop] fNudgeAxisMetres): three beams from what's held along the frame's axes, red, green
and blue as the nudge wheel's buttons, so you can see which way a nudge goes.

**Line 12**, before `void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);`:

Over an eye's picture, with the HUD and the sight, while something's held to nudge (Workshop.h NudgeAxes).

**Line 14**, before `void DrawPointer(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, const sight::EyeDepth& a_depth = {});`:

[Workshop] bPointerBeam: a beam along the hand's line, from the hand to what it meets (Workshop.h PointerBeam), and a dot at its end.
a_depth: the eye's, for [Workshop] bPointerBeamDepth.
