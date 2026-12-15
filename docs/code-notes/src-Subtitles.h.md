# Comments from src/Subtitles.h

The comments taken out of `src/Subtitles.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

Subtitles.h - the game's subtitles in VR: turned on or off over the game's own settings, drawn by NGVR on a panel of its own below
your view as FO4VR hangs them, with a SKIP prompt under a line the right A can skip, and logged.

**Line 17**, before `struct Line`:

[Subtitles] bOwn: the line the HUD shows now, as the game has it, for NGVR's panel.

**Line 29**, before `bool InConversation(bool& a_linePlays);`:

Any thread: a conversation is open (MenuTopicManager +0x4C), and a_linePlays whether a line is being spoken, not the choices up
(+0x4E 0), so the game's skip (the pad's A) skips it rather than picking the bottom choice.

**Line 33**, before `bool Pose(const Frame& a_frame, int a_eyeIndex, float a_width, float a_height, ui::PanelPose& a_out);`:

The panel's place this frame: sMount in the lagging upright frame at the eyes. a_width and a_height in metres.
