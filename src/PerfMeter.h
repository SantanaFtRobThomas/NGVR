#pragma once
// PerfMeter.h - [PerfMeter] bEnabled: a meter beside the off hand with the frame's CPU and GPU time, each as milliseconds and as a bar
// of the headset's period, the DLSS mode (the drawn share's nearest with [DLSS] bDynamic), where the pose wait is made, and the refreshes
// the headset showed again over the last 30 s (PerfMeterLogic.h). Menu.cpp draws it into a band of its picture; this file has the
// figures and where it is. Hidden while NGVR's settings menu, a game menu or the workshop's palette (which sits there) is up.
#include "Headset.h"
#include "UiLogic.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace ngvr::perfmeter
{
    // One frame's facts, at its present, on the render thread.
    struct FrameFacts
    {
        double           frameMs = 0;    // present to present
        double           waitMs = 0;     // the render thread's waits for the headset this frame
        float            periodMs = 0;   // the headset's
        float            gpuMs = -1;     // the GPU's span over the last stereo frame read back; below 0: none
        bool             world = false;  // the frame drew the world in stereo
        bool             dlss = false;   // DLSS made the eyes
        bool             dynamic = false;   // with [DLSS] bDynamic choosing the drawn share
        float            share = 0;      // each side's input share of the output DLSS took (the drawn share times the targets')
        std::string_view mode;           // the mode DLSS ran: [DLSS] sMode, or bDynamic's ladder's (fixed strings)
        std::string_view model;          // and its model
        int              wait = 0;       // 0 no late wait, 1 at the world's render, 2 at the left eye's G-buffer
        std::uint32_t    menus = 0;      // changes as a menu opens or closes: the menu stack's size, and the paused menus' count above it
    };
    void AddFrame(const FrameFacts& a_facts);

    // What it shows now. serial changes as the figures are taken again ([PerfMeter] fUpdateSeconds).
    struct Shown
    {
        float         cpuMs = 0, gpuMs = -1, frameMs = 0, periodMs = 0, seconds = 0;
        int           reprojected = 0;
        int           atMenus = 0;   // [PerfMeter] bMenusApart: those at menus and loading screens, not in reprojected
        std::string   dlss, wait;
        std::uint64_t serial = 0;
    };
    // False while it's off or hidden. a_hidden: NGVR's settings menu, the palette or a game menu has the hand.
    bool Current(Shown& a_out, bool a_hidden);

    // Where it is for a_frame's hands, a_width by a_height metres; false when its hand isn't tracked.
    bool PoseOf(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_pose);
}
