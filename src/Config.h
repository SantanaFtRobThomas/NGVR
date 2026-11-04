#pragma once
// Config.h - NGVR's settings. Every tunable in the mod lives here with its code default; NGVR.ini overrides.
#include "ConfigLogic.h"

namespace ngvr
{
    struct Settings
    {
        // [General]
        bool        enabled = true;
        int         logLevel = 1;          // 0 trace, 1 debug, 2 info, 3 warn, 4 error
        // [VR]
        bool        vrEnabled = true;      // open a headset session at all (0 = plain flat game with the plugin loaded)
        std::string backend = "openvr";    // openvr | none
        bool        requireHeadset = false; // 1 = refuse to run without a headset; 0 = carry on flat if the runtime fails
        // [Camera]
        bool        headTracking = true;
        float       heightOffset = 0.0f;   // metres added to the headset's height (seated play)
        float       worldScale = 1.0f;     // metres per 70 game units, 1.0 = the game's own scale
        int         cameraForwardAxis = 2; // which local axis of the camera root node looks forward: 1 x, 2 y, 3 z, negative for the opposite
        int         cameraUpAxis = 3;      // (measured in the game: forward +y, up +z, right -x)
        int         cameraRightAxis = -1;
        // [Debug]
        bool        fakeHeadset = false;   // no runtime: a fixed pose, for unattended runs
        bool        logCamera = false;     // log the camera node tree and matrices on a few frames
        std::string startupCommands;       // console commands, ';' separated, run once the main menu has been up
        int         startupDelayFrames = 120;
        float       quitAfterSeconds = 0;  // quit this long after the startup commands ran (0 = never)
    };

    // Loads Data/F4SE/Plugins/NGVR.ini (next to the DLL). Missing file or keys keep the defaults.
    // Logs every value, where it came from, and any line it couldn't read.
    Settings LoadSettings();
    const Settings& GetSettings();
    const std::vector<config::Record>& GetSettingRecords();
}
