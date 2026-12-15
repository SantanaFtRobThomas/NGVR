# Comments from tests/ShaderPatchTests.cpp

Every comment taken out of `tests/ShaderPatchTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ShaderPatchLogic.h"`:

ShaderPatchTests.cpp - taking the forced early depth test off a compiled pixel shader.

**Line 53**, before `{`:

The checksum's own padding, on message lengths either side of its 56-byte turn. Worked out by a script that reproduces every
stored checksum in the game's own shader archive.

**Line 70**, before `{`:

Forced early depth and a discard: the flag comes off and the checksum follows.

**Line 81**, before `{`:

No discard: the early test costs nothing, so it stays. No flag, or not a pixel shader: nothing to do.

**Line 92**, before `{`:

Damaged containers are left alone.

**Line 113**, before `{`:

The normal clamp: "min r0.z, r0.x, l(0)" then, 78 tokens on in the game's shader, "mad r0.w, r1.z, l(-8), l(8)". Tokens copied from
the game's G-buffer shaders (Shaders011.fxp blob 2607 and 2605).

**Line 146**, before `auto alone = Blob(program(true, 15, false));`:

No encode after it, or one too far on: a clamp to 0 for something else, left alone.

**Line 153**, before `auto bare = Blob(program(false, 3, true));`:

An encode with no clamp, a limit of 0 or out of range, a vertex shader: nothing.

**Line 161**, before `auto damaged = Blob(program(true, 3, true));`:

Damaged: an instruction longer than the program is refused whole.
