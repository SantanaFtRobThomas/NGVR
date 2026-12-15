# Comments from src/ShaderPatch.h

Every comment taken out of `src/ShaderPatch.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

ShaderPatch.h - [Stereo] bZPrePass=0: takes the forced early depth test off the pixel shaders that also discard, as the game creates them.
[Stereo] fNormalAwayLimit: raises the G-buffer shaders' clamp on normals leaning away from the view. See ShaderPatchLogic.h for why.
