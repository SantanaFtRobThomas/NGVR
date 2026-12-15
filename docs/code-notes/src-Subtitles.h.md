# Comments from src/Subtitles.h

Every comment taken out of `src/Subtitles.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

Subtitles.h - the game's subtitles in VR: turned on or off over the game's own settings, drawn by NGVR on a panel of its own below
your view as FO4VR hangs them, with a SKIP prompt under a line the right A can skip, and logged.

**Line 13**, after `void OnGameData();`: [Subtitles] iDialogue and iGeneral over the game's bDialogueSubtitles and bGeneralSubtitles

**Line 14**, after `void Install();`: at plugin load: HUDMenu's AdvanceMovie hooked, for bOwn and bLog (each read as it runs)

**Line 17**, before `struct Line`:

[Subtitles] bOwn: the line the HUD shows now, as the game has it, for NGVR's panel.

**Line 22**, after `float            alpha = 0;`: the HUD's fade

**Line 23**, after `bool             skip = false;`: a press of the pad's A skips it (SubtitlesLogic.h Skippable), and bSkipPrompt

**Line 24**, after `prompts::PadMark mark;`: the control that presses the pad's A here

**Line 25**, after `std::string      skipLabel;`: sSkipLabel, translated

**Line 28**, after `bool Current(Line& a_out);`: any thread: false while there's no line to show

**Line 29**, before `bool InConversation(bool& a_linePlays);`:

Any thread: a conversation is open (MenuTopicManager +0x4C), and a_linePlays whether a line is being spoken, not the choices up
(+0x4E 0), so the game's skip (the pad's A) skips it rather than picking the bottom choice.

**Line 33**, before `bool Pose(const Frame& a_frame, int a_eyeIndex, float a_width, float a_height, ui::PanelPose& a_out);`:

The panel's place this frame: sMount in the lagging upright frame at the eyes. a_width and a_height in metres.
