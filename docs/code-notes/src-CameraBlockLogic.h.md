# Comments from src/CameraBlockLogic.h

Every comment taken out of `src/CameraBlockLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

CameraBlockLogic.h - single-pass stereo's first piece: the right eye's per-frame camera block (the game's constant buffer 12) made
from the left eye's and the two eyes' differences, as NGVR places them. docs/SINGLE-PASS.md has the measurements.

The block's 47 rows, as float4s, as the game's G-buffer shaders read them:
  0-3 WorldToView (rotation only), 4-7 ViewToClip (row 4 = (sx, 0, ox, 0), row 5 = (0, sy, oy, 0)), 8-11 WorldToClip,
  12-15 ViewToWorld, 16-19 ClipToWorld, 20-23 ClipToView, 24-27 the first-person camera's ClipToView, 28-29 hair, 30 wetness,
  31-34 the previous frame's unjittered WorldToClip, 35 PosAdjust (the camera's place), 36 the previous frame's PosAdjust,
  37-40 the unjittered WorldToClip, 41-46 fog.

**Line 18**, before `inline constexpr int MadeColumns(int a_row, bool a_previous)`:

How many of a row's components are made: rows 0 to 23, 28, 29 and 37 to 46 whole, PosAdjust's xyz; with a_previous (the right
eye's block made last frame, MakeRight's a_lastRight) also the previous frame's rows 31 to 34 and 36's xyz. The rest keep the
game's own: rows 24 to 27 are the first-person camera's, which at the G-buffer still holds the other eye's (zqj3); row 30 is the
weather's wetness on the game's clock; 35's and 36's w aren't the camera's.

**Line 32**, before `inline std::vector<float> MakeRight(const std::vector<float>& a_left, float a_dOx, float a_dOy, const float a_dPos[3],`:

The right eye's block from the left eye's a_left: the projection's x and y offsets moved by a_dOx, a_dOy (ViewToClip rows 4 and
5's z), and what follows from them: WorldToClip rows 8 and 9 and their unjittered 37 and 38 (the offset times WorldToView's row
2; the jitter is the same in both eyes), ClipToView rows 20 and 21's w (less the offset over the scale), ClipToWorld rows 16 to
19's w (ViewToWorld's rows times that), and PosAdjust's xyz moved by a_dPos (the eyes' distance, in the world). The rotation,
scale and fog are the same in both eyes. With a_lastRight, the right eye's block made last frame for the same upload, the
previous frame's rows are its: 31 to 34 its unjittered WorldToClip (37 to 40), 36 its PosAdjust, as NGVR's per-eye camera
history gives each eye ([Stereo] bPerEyeTemporal). Only MadeColumns' parts change.

**Line 69**, before `inline void PutMade(const std::vector<float>& a_made, float* a_out, bool a_previous)`:

a_made's MadeColumns written over a_out (a block of kRows rows); the rest of a_out kept.
