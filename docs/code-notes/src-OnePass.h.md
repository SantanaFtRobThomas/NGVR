# Comments from src/OnePass.h

Every comment taken out of `src/OnePass.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

OnePass.h - [Stereo] bSinglePass: the world's G-buffer drawn once for both eyes. docs/SINGLE-PASS.md has the measurements.

The left eye's G-buffer stage draws into NGVR's targets twice an eye's width in place of the game's: each of the game's binds of
its G-buffer targets is swapped for NGVR's, and the left eye draws in the left half as the game asks. Right after each of its
draws the same draw is made again for the right eye, with the vertex stage's buffer 12 set to the right eye's camera block (made
from the left eye's as the game uploads it, ShaderSwap.cpp) and the viewport and scissor moved into the right half, then all put
back. At the stage's end the game's own targets are bound again and the left half copied into them, for the left eye's lights
and the rest. When the right eye reaches its G-buffer stage it's skipped: the right half is copied into the game's targets, and
the block the right eye's last upload would have left is written into buffer 12. The main thread never submits the right eye's
G-buffer draws. Colours copy by region, depth and stencil by SinglePassCopy.cpp's draws.

On any frame where something doesn't fit (a bind of other targets, a draw into them, a draw with another buffer 12, a failed copy)
the right eye draws its own G-buffer as the game would. The left eye's is right either way.

**Line 24**, after `void Hooked();`: the draw and bind hooks are in (only at the start: off until then)

**Line 26**, after `void LeftEnd(ID3D11DeviceContext* a_ctx);`: it ends, the G-buffer's depth state put back

**Line 27**, before `bool Substitute(ID3D11DeviceContext* a_ctx, unsigned a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv,`:

The game's OMSetRenderTargets: true, with what to bind instead in a_outRtvs (8 of them) and a_outDsv, while the left eye's
G-buffer draws into NGVR's targets.

**Line 31**, after `bool Drawing();`: the left eye's G-buffer is drawing into NGVR's targets: each draw goes to AfterDraw

**Line 33**, before `bool SkipRight(ID3D11DeviceContext* a_ctx);`:

The right eye's G-buffer stage is about to run: true when its G-buffer has been put in from the left eye's pass, and the stage
is to be left out.

**Line 36**, after `void RightEnd(ID3D11DeviceContext* a_ctx);`: the right eye's G-buffer stage ran (a check frame's, or one that couldn't be left out)
