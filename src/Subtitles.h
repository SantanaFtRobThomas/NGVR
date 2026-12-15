#pragma once
#include "Headset.h"
#include "Prompts.h"
#include "UiLogic.h"

#include <cstdint>
#include <string>

namespace ngvr::subtitles
{
    void OnGameData();
    void Install();
    void Update();       // once a frame, on the render thread

    struct Line
    {
        std::string      speaker;   // empty for the player's own line
        std::string      text;
        float            alpha = 0;
        bool             skip = false;
        prompts::PadMark mark;
        std::string      skipLabel;
        std::uint64_t    serial = 0;     // changes as any of the above does
    };
    bool Current(Line& a_out);   // any thread
    // any thread; reads MenuTopicManager +0x4C (conversation open) and +0x4E (0 while a line plays, not the choices)
    bool InConversation(bool& a_linePlays);

    // width and height in metres
    bool Pose(const Frame& a_frame, int a_eyeIndex, float a_width, float a_height, ui::PanelPose& a_out);
}
