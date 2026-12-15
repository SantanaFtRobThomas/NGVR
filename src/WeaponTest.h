#pragma once
#include "Headset.h"
#include "UiLogic.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::weapontest
{
    // render thread at each Present; key presses are handed to the game's main thread
    void PollKeys();

    // runs on the main thread, as the keys do, for ngvr.wt in [Debug] sTimedCommands (Debug.cpp)
    std::string Command(std::string_view a_args);

    // any thread may read it; the serial changes whenever the lines do
    struct Status
    {
        std::vector<std::string> lines;
        std::uint64_t            serial = 0;
    };
    bool Current(Status& a_out);

    // render thread, each eye; the frame lags the head's turn as the subtitles' does
    bool Pose(const Frame& a_frame, int a_eyeIndex, float a_width, float a_height, ui::PanelPose& a_out);
}
