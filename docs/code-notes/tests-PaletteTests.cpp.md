# Comments from tests/PaletteTests.cpp

Every comment taken out of `tests/PaletteTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PaletteLogic.h"`:

PaletteTests.cpp - [Workshop] bPalette: where a point is on the palette, its buttons, and when a poke presses one.

**Line 19**, before `ui::PanelPose pose;`:

A panel 0.07 wide and 0.12 high, facing +x (its right along -z, its up along y), at (1, 2, 3).

**Line 26**, after `{`: Its middle is u 0.5, v 0.5; its top left corner u 0, v 0; in front is +x.

**Line 34**, after `{`: Four buttons, a tenth of a row between two: the rows' middles are buttons, the gaps and the edges aren't.

**Line 42**, after `{`: In from the front over button 1: pressed once as it crosses, not again while it rests or goes on through, again after backing out.

**Line 53**, after `{`: The crossing decides the button: from over button 0 in front to over button 1 behind, crossing at v 0.15, presses 0.

**Line 58**, after `{`: From behind, or a jump from far off, or across a gap or off the edge: nothing.

**Line 74**, after `{`: Pressed, then slid off the edge behind it: armed again, but coming back on behind and out to the front presses nothing.

**Line 84**, after `{`: The hover: over a button within a_hover in front, or just behind.

**Line 90**, after `{`: The fake poke's controller: its tip lands a_depth in front of the point, and it points into the panel.
