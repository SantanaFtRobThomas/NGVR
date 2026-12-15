# Comments from tests/DlssTests.cpp

Every comment taken out of `tests/DlssTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "DlssLogic.h"`:

DlssTests.cpp - the temporal jitter.

**Line 21**, before `const auto a = JitterFor(0, 32, 1000, 2000);`:

The first phase: the pixel's centre in x, a sixth up in y, and the clip offset agreeing with it.

**Line 28**, before `const auto b = JitterFor(1, 32, 1000, 2000);`:

x keeps its sign into clip space, y flips: clip space's y points up, pixels' down.

**Line 33**, before `CHECK(Near(JitterFor(32, 32, 1000, 2000).pixelY, a.pixelY));`:

It wraps, and stays inside the pixel on every phase, with a mean near the pixel's centre.

**Line 43**, before `CHECK(Near(RenderFraction("DLAA", 0), 1.0f));`:

Each mode's share of the output, as NVIDIA's numbers have it for a 2144 wide eye, and the override.

**Line 49**, before `CHECK(Near(RenderFraction("Quality", 1.0f), 1.0f));`:

The override kept to what each mode takes: an input outside it fails every evaluate.

**Line 57**, before `CHECK(Near(TargetShare("Performance", 0.67f, 0), 0.67f));`:

[DLSS] fRenderFractionMax: the targets made at the start's share, or the key's; never under what the start's mode takes, nor over 1.

**Line 64**, before `CHECK(Near(FrameShare("Performance", 0.5f, 0.67f), 0.5f));`:

A frame's share, live: what sMode and fRenderFraction ask, kept under the targets; 0 for a mode that can't run on them.

**Line 72**, before `for (const float share : { 0.5f, 1.0f / 3.0f, 0.6f, 0.55f }) {`:

The corner's ratio: at least the share's pixels on both sides once the game drops the part pixel (floor).

**Line 84**, before `CHECK(WholeRung("Performance", 0.67f) == 0);`:

A whole-size guard's rung: the mode's own where it takes the targets, Quality's where only it does, none under half.

**Line 93**, before `CHECK(Near(MipBias(1.0f, 0), -1.0f));`:

NVIDIA's mip bias: one level sharper than the render fraction alone, DLAA included, and the override.

**Line 100**, before `CHECK(JitterFor(5, 32, 0, 0).clipX == 0);`:

Nothing to divide by gives no jitter.
