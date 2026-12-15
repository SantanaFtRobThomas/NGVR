#pragma once

#include <string>
#include <vector>

namespace ngvr::pauseentry
{
    // none of the game's: onMainListItemPress switches on the index, and an unknown one only updates the buttons
    inline constexpr int kIndex = 9100;

    // -1 while empty: the game fills the list as the menu opens
    inline int InsertAt(const std::vector<std::string>& a_texts)
    {
        if (a_texts.empty()) return -1;
        for (std::size_t i = 0; i < a_texts.size(); ++i)
            if (a_texts[i] == "$SETTINGS") return static_cast<int>(i) + 1;
        for (std::size_t i = 0; i < a_texts.size(); ++i)
            if (a_texts[i] == "$QUIT") return static_cast<int>(i);
        return static_cast<int>(a_texts.size());
    }

    enum class Step { Wait, Open, Done, GiveUp };
    // gives up after a_timeout seconds: another menu may have come up instead
    inline Step Next(double a_waited, bool a_ngvrMenuOpen, bool a_panelUp, double a_timeout)
    {
        if (a_ngvrMenuOpen) return Step::Done;
        if (!a_panelUp) return Step::Open;
        if (a_waited > a_timeout) return Step::GiveUp;
        return Step::Wait;
    }
}
