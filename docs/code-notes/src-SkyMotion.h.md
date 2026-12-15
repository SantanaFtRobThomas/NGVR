# Comments from src/SkyMotion.h

Every comment taken out of `src/SkyMotion.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `struct ID3D11Device;`:

SkyMotion.h - [DLSS] bSkyCameraMotion: before DLSS reads the game's motion vectors, every pixel the sky covers (the far plane's
depth) is given the camera's own move, what any point at infinity has.

Parts of the sky's meshes write motion vectors twice the camera's move, nearly three times near the horizon, while the rest of the
sky and every world surface match the camera to a hundredth of a pixel (ngD1, 2026-11-27, a head turn at Sanctuary at night). The
game's own: the same with the sky left on the head ([Stereo] bSkyOnEye=0, ngK0). DLSS then drags its history of those parts across the sky: stars smeared into streaks
in patches with straight edges, which moved with the head (the user's play test of 27 November, F10s 15:11 and 15:13). The sky is at
infinity whatever draws it, so the camera's move is right for every pixel of it. Plain D3D11; it saves and restores the context state
it touches.

**Line 17**, before `bool Apply(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_motion, ID3D11Texture2D* a_depth, const float* a_clipToPrev,`:

a_motion: the game's motion vectors (R16G16 float, previous less current, in fractions of the drawn picture); a_depth: the eye's
depth; a_clipToPrev: this eye's clip space to its clip space a frame ago, 16 floats row major for row vectors (Streamline's
clipToPrevClip); a_drawnW, a_drawnH: the drawn top-left corner, 0 for the whole; a_depthInverted: the far plane at depth 0.
False, with a log line the first time, if it can't.
