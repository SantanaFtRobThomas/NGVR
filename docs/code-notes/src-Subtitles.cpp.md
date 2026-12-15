# Comments from src/Subtitles.cpp

Every comment taken out of `src/Subtitles.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Subtitles.h"`:

Subtitles.cpp - the game's subtitles in VR.

[Subtitles] iDialogue and iGeneral: the game's own switches, Settings > Interface > Dialogue Subtitles and General Subtitles, are the
prefs bDialogueSubtitles:Interface and bGeneralSubtitles:Interface (their names in Fallout4.exe's strings). -1 leaves each as the game
has it; 0 or 1 sets it at load, kept out of Fallout4Prefs.ini (hands::KeepOutOfPrefs), so the flat game keeps the player's own. With
Dialogue Subtitles off the game hands the HUD no line and keeps none in its own list (SubtitleManager stayed empty, skp3; it held
each line with it on, skp4).

[Subtitles] bOwn: FO4VR hangs its subtitles low in front of you, on a panel that turns with the head but lags behind it (its
world_HMD_info's subtitle strip, 24 to 50 degrees below the eyes, on UprightHmdLagNode). Flat, the line is in the HUD with the rest,
and in a conversation it sits where XDI's choices do: in the HUD's layer the two overlap (the line 364 534 552 53 in stage units, the
choices 277 483 721 175) and cross-fade for 0.4 s (skp1, skp2), so it can't be cut out on its own as the hand HUD's pieces are. So NGVR
draws it itself (Menu.cpp's picture, the game's own font, the HUD's colour), with the speaker's name over it and, while the line can be
skipped, SKIP with the glyph of the control that presses the pad's A (Prompts' route, NVVR's glyphs) under it. The game's line is read
from the HUD as each of its advances ends (its text, speaker and fade, as FallUI's HUD has them too), then kept out of the HUD's
picture: hidden and the movie captured again, and shown again before the next advance, so the HUD's own code always sees it as it
left it.

[Subtitles] bLog: as each changes, a conversation's state as MenuTopicManager has it (CommonLibF4's names: menuOpen +0x4C, canSkip
+0x4E, allowInput +0x55, buttonShowTimer +0x38, the speaker's handle +0x14; the singleton is Address Library 4796064, 0x1430e6e50,
whose +0x4C and +0x4E the game reads together at 0x1404ff05a), DialogueMenu's choices (XDI's List_mc, the game's Menu_mc), the HUD's
line (BottomCenterGroup_mc.SubtitleText_mc), the game's list of lines being said, and NGVR's panel.

**Line 56**, after `Clock::time_point g_lineAt{};`: as the HUD last advanced: a line it hasn't advanced over for kStale isn't shown

**Line 92**, before `std::string Shape(Scaleform::GFx::Movie* a_movie, const char* a_path)`:

An element's showing (visible, alpha) and bounds in its root's stage units, or "-" if the movie hasn't it.

**Line 100**, before `std::string out = vis.IsBoolean() && vis.GetBoolean() && Num(alpha, 1) > 0 ? "shown" : "hidden";`:

Shown is visible and not faded right out: the log changes as it comes and goes, not at each step of a fade.

**Line 115**, before `std::string Translated(const std::string& a_label)`:

sSkipLabel: a $ name is looked up in the game's translations ($SKIP is the game's own, "SKIP" in English), else shown as it is.

**Line 142**, before `bool Conversation(std::uint8_t& a_choices)`:

The conversation: open (+0x4C), and the choices' flag (+0x4E, 0 while a line plays).

**Line 152**, before `void AfterHudAdvance(RE::IMenu* a_menu)`:

As HUDMenu's advance ends: the line it shows, for NGVR's panel; then the HUD's own kept out of its picture.

**Line 178**, before `now.mark = {};`:

[Input] bFlickSkipsLine: the flick down of the turning stick skips, and no control is the pad's A: its glyph, and DOWN.

**Line 204**, before `void BeforeHudAdvance(RE::IMenu* a_menu)`:

Before HUDMenu's advance: the line shown again where bOwn hid it, so the HUD's code sees what it left.

**Line 253**, before `if (auto* lines = RE::SubtitleManager::GetSingleton()) {`:

The game's own list of lines being said (SubtitleManager, Address Library 4796374; its lock 2701704, 0x143313598, which
the manager's functions take, as 0x14107e1b0 does at +0x2f): each line's speaker, text, priority and topic.

**Line 332**, before `if (g_lag.set && now - g_lagAt > std::chrono::seconds(1)) g_lag.set = false;`:

A panel that's been away a while starts where you look.

**Line 342**, after `frameRot.m[0][0] = c;   frameRot.m[2][0] = sn;`: right

**Line 343**, after `frameRot.m[1][1] = 1;`: up

**Line 344**, after `frameRot.m[0][2] = -sn; frameRot.m[2][2] = c;`: back
