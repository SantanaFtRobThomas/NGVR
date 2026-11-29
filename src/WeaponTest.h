#pragma once
// WeaponTest.h - [WeaponTest] (developers'): every gun's scopes and magazines, built part by part and put in the player's hand by keys on
// the keyboard, each judged OK or NOK into a results file, a NOK with a note typed into a window on the desktop; a queue file of configs
// to test, written by hand or by Claude, that the weapon key and the verdicts step through. WeaponTestLogic.h has the pure parts.
#include "Headset.h"
#include "UiLogic.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::weapontest
{
    // The render thread, at each Present: the keys' presses, each handed to the game's main thread; and the read-back of a gun just
    // put in hand, once it's had time to be equipped. The first call starts the desktop tool's link ([WeaponTest] bDesktop).
    void PollKeys();

    // "ngvr.wt ACTION" from [Debug] sTimedCommands (Debug.cpp), on the main thread, as the keys do: scope, magazine, weapon, ok,
    // nok NOTE (no window), window (NOK with the window, as the key), fill NOTE (the open window given that note and its OK pressed,
    // as typing and Enter would), start (the gun in hand, nothing changed but the panel), close (the panel put away), again
    // (the same config built again), gun KEY (that gun, plugin|id or its form ID in hex, at its stock parts), queue (the queue file read again). What it
    // did, for the log.
    std::string Command(std::string_view a_args);

    // The panel's lines while the test is going (after its first key), with a serial that changes as they do. Any thread.
    struct Status
    {
        std::vector<std::string> lines;
        std::uint64_t            serial = 0;
    };
    bool Current(Status& a_out);

    // The panel's place this frame: a_width by a_height metres at sMount, in a frame that lags the head's turn as the subtitles' does.
    // Render thread, each eye.
    bool Pose(const Frame& a_frame, int a_eyeIndex, float a_width, float a_height, ui::PanelPose& a_out);
}
