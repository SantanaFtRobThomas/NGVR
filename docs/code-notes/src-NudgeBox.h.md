# Comments from src/NudgeBox.h

Every comment taken out of `src/NudgeBox.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

NudgeBox.h - [Workshop] bNudgeBox: while nudge mode is on in workshop mode, a box by the pointing hand that says so, and what to do:
"Nudge Mode: Nothing Selected." over "Squeeze [the trigger's glyph] to select an item", or the name of what's taken to nudge (the play
test of 2026-11-19, item 2, and the user's words of 2026-11-20). Not while a new thing from the build menu is held that nudge mode
leaves to the pointer. Menu.cpp draws it into the strip of its picture beside the menu's,
below [Workshop] bPalette's, and onto the eyes; this file has whether it's up, what it says, and where.

**Line 14**, before `void Update(bool a_hidden);`:

On the render thread, each frame before the menu's picture: whether it's up now. a_hidden: NGVR's settings menu is open.

**Line 18**, before `float PixelsHigh(float a_w);`:

Its picture's height for a_w pixels wide, keeping fNudgeBoxWidth by its height in metres.

**Line 21**, before `ui::Rect Build(float a_x, float a_y, float a_w, float a_h, std::uint64_t a_glyphs);`:

Draws it into ImGui's background draw list, inside an ImGui frame, a_w by a_h pixels from a_x, a_y. a_glyphs: the glyph atlas
(GlyphLogic.h) as an ImGui texture, or 0 for the trigger's name in words.

**Line 25**, before `bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose);`:

Where it is for a_frame's hands; false when it isn't up or the pointing hand isn't tracked.
