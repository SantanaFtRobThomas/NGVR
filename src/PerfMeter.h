#pragma once
// drawn by Menu.cpp into a band of its picture; this file has the figures and placement
#include "Headset.h"
#include "UiLogic.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace ngvr::perfmeter
{
    // taken at each present, on the render thread
    struct FrameFacts
    {
        double           frameMs = 0;
        double           waitMs = 0;
        float            periodMs = 0;
        float            gpuMs = -1;     // the GPU's span over the last stereo frame read back; below 0: none
        bool             world = false;
        bool             dlss = false;
        bool             dynamic = false;
        float            share = 0;      // each side's input share of the output DLSS took (the drawn share times the targets')
        std::string_view mode;           // the mode DLSS ran: [DLSS] sMode, or bDynamic's ladder's (fixed strings)
        std::string_view model;
        int              wait = 0;       // 0 no late wait, 1 at the world's render, 2 at the left eye's G-buffer
        std::uint32_t    menus = 0;      // changes as a menu opens or closes: the menu stack's size, and the paused menus' count above it
    };
    void AddFrame(const FrameFacts& a_facts);

    // its serial changes each time the figures are taken again ([PerfMeter] fUpdateSeconds)
    struct Shown
    {
        float         cpuMs = 0, gpuMs = -1, frameMs = 0, periodMs = 0, seconds = 0;
        int           reprojected = 0;
        int           atMenus = 0;   // [PerfMeter] bMenusApart: those at menus and loading screens, not in reprojected
        std::string   dlss, wait;
        std::uint64_t serial = 0;
    };
    bool Current(Shown& a_out, bool a_hidden);

    bool PoseOf(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_pose);
}
