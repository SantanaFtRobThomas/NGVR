# Comments from src/PauseEntryLogic.h

Every comment taken out of `src/PauseEntryLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

PauseEntryLogic.h - [Menu] bPauseMenuEntry: an entry in the game's pause menu that opens NGVR's menu, for players who don't know the
two-stick hold, or whose controllers have no stick clicks. PauseEntry.cpp puts it in the pause menu's list (MainMenu.swf's
MainPanel_mc.List_mc, whose entries are { text, index }), and on its press resumes the game and opens NGVR's menu once the pause
menu has gone. Here: where it goes in the list, and that wait.

**Line 12**, before `inline constexpr int kIndex = 9100;`:

The entry's index in the list: none of the game's (MainMenu.onMainListItemPress switches on the index, and an index it doesn't
know only updates the buttons there).

**Line 16**, before `inline int InsertAt(const std::vector<std::string>& a_texts)`:

Where the entry goes among the list's texts: after the game's settings, else before quit, else last. -1 while the list is empty
(the game fills it as the menu opens).

**Line 28**, before `enum class Step { Wait, Open, Done, GiveUp };`:

After the press, once a frame: NGVR's menu opens when no game menu is on the panel any more. It waits a_timeout seconds at most:
another menu may have come up instead.
