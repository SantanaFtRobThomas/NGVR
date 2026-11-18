// PauseEntryLogic.h - [Menu] bPauseMenuEntry: an entry in the game's pause menu that opens NGVR's menu, for players who don't know the
// two-stick hold, or whose controllers have no stick clicks. PauseEntry.cpp puts it in the pause menu's list (MainMenu.swf's
// MainPanel_mc.List_mc, whose entries are { text, index }), and on its press resumes the game and opens NGVR's menu once the pause
// menu has gone. Here: where it goes in the list, and that wait.
#pragma once

#include <string>
#include <vector>

namespace ngvr::pauseentry
{
    // The entry's index in the list: none of the game's (MainMenu.onMainListItemPress switches on the index, and an index it doesn't
    // know only updates the buttons there).
    inline constexpr int kIndex = 9100;

    // Where the entry goes among the list's texts: after the game's settings, else before quit, else last. -1 while the list is empty
    // (the game fills it as the menu opens).
    inline int InsertAt(const std::vector<std::string>& a_texts)
    {
        if (a_texts.empty()) return -1;
        for (std::size_t i = 0; i < a_texts.size(); ++i)
            if (a_texts[i] == "$SETTINGS") return static_cast<int>(i) + 1;
        for (std::size_t i = 0; i < a_texts.size(); ++i)
            if (a_texts[i] == "$QUIT") return static_cast<int>(i);
        return static_cast<int>(a_texts.size());
    }

    // After the press, once a frame: NGVR's menu opens when no game menu is on the panel any more. It waits a_timeout seconds at most:
    // another menu may have come up instead.
    enum class Step { Wait, Open, Done, GiveUp };
    inline Step Next(double a_waited, bool a_ngvrMenuOpen, bool a_panelUp, double a_timeout)
    {
        if (a_ngvrMenuOpen) return Step::Done;
        if (!a_panelUp) return Step::Open;
        if (a_waited > a_timeout) return Step::GiveUp;
        return Step::Wait;
    }
}
