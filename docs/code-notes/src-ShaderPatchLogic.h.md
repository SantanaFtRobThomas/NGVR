# Comments from src/ShaderPatchLogic.h

Every comment taken out of `src/ShaderPatchLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

ShaderPatchLogic.h - reads and edits compiled D3D shaders (DXBC containers). Pure, so the tests can reach it.

Some of the game's G-buffer pixel shaders force the early depth test and also discard pixels. Depth is then written before the shader
decides to discard, so a test-only state is the only one they can safely run with. [Stereo] bZPrePass=0 needs them to write depth, so the
flag comes off. The container's checksum covers the bytes, so it's worked out again: a variant of MD5, as native D3D11 refuses a wrong one.

**Line 54**, before `inline std::array<std::uint8_t, 16> Checksum(const std::uint8_t* a_blob, std::size_t a_size)`:

The container's checksum: MD5's rounds over everything after the stored checksum, with its own padding.

**Line 87**, before `inline bool ClearForcedEarlyDepth(std::uint8_t* a_blob, std::size_t a_size)`:

Clears the forced early depth test from a pixel shader that also discards, and signs the result.
Returns whether it changed anything. Anything that doesn't read as a well-formed container is left alone.

**Line 132**, before `inline int LoosenNormalClamp(std::uint8_t* a_blob, std::size_t a_size, float a_limit)`:

The G-buffer pixel shaders pack each pixel's view-space normal as a sphere map, n.xy / sqrt(8 - 8 n.z), which can't hold a
normal pointing straight away from the view (n.z 1). Before packing, they clamp n.z to 0 ("min rA.z, rB.x, l(0)") and normalise
again: a normal that leans away from the view's centre line is laid square to it. Looking up, the ground and the roofs lean away,
so their normals tip toward the view: lit by a sun ahead, they go dark, and the further up the view goes the darker (ssh1). A level
road texel with the head 28 degrees up packed (0.02, 1.00, 0.00) and took 0.005 of the sun (rdt2); raised, (0.02, 0.86, 0.50),
world up as seen from 28 degrees up, and 0.34 (rdt1). FO4VR's shaders have the same clamp.
Raises that clamp's 0 to a_limit, in each clamp an encode follows (a "mad rC.?, rD.?, l(-8), l(8)" within 160 tokens), and signs
the result. Returns how many it raised: 0 leaves the blob as it was. The clamp comes before the normal is normalised again, so a
normal pointing almost straight away still comes out at n.z 1, and 8 - 8 n.z at 0 made 4 texels not-a-number in shm3 (none at the
game's 0, shm4). So the encode's 8 goes to 8.001 too: the packing stays finite, and other normals move by under 0.2%.

**Line 165**, after `std::size_t pending = 0;`: the token of a clamp waiting for its encode, or 0
