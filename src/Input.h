#pragma once
// Input.h - the motion controllers reach the game as an Xbox gamepad: the game's XInput import is hooked and answered
// with a state built from the latest controller frame ([Input] in NGVR.ini maps the buttons). VR-only actions (grip
// gestures, the laser) read the frame directly through Camera.h's GetLatestFrame.
namespace ngvr
{
    bool InstallInputHooks();   // at plugin load, before the game polls
    // How many times the game has read the pad: once a frame, on its update thread.
    std::uint64_t InputPollCount();
}
