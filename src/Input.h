#pragma once
// Input.h - the motion controllers reach the game as an Xbox gamepad: the game's XInput import is hooked and answered
// with a state built from the latest controller frame ([Input] in NGVR.ini maps the buttons). VR-only actions (grip
// gestures, the laser) read the frame directly through Camera.h's GetLatestFrame.
#include "Headset.h"
#include "InputLogic.h"
#include "RouteLogic.h"

namespace ngvr
{
    namespace input
    {
        struct Axes { float x = 0, y = 0; };
        // The sticks doing a_role now ([Input] sLeftStick and sRightStick, bSticksSwap left-handed), added and kept within -1..1.
        Axes StickWith(const Frame& a_f, StickRole a_role);
        // As StickWith, but while the laser works a menu with [Laser] bHandStickSteps, the laser hand's stick is the moving one and the
        // other hand's the turning one (panel::StickHand).
        Axes MenuStickWith(const Frame& a_f, StickRole a_role);
        // [Reload] bHammerFlick: the gun hand's grip is the hammer's, held back from the game and from the carry since it was pressed with
        // a down hammer to thumb, until it's let go. Any thread.
        bool HammerHasGunGrip();
        // The moving stick as the pad last sent it to the game (after the dead zone and the head's turn), -1..1. Any thread.
        Axes LastMove();
        // Each VR control's route now (RouteLogic.h): how a press made now reaches the game in the context on top, as the pad's presses
        // go by it (without a press held from before keeping its part), or with a_mouse as the mouse mode sends its keys and click. For
        // the button hints. Main thread.
        route::Uses Route(bool a_mouse);
    }
    bool InstallInputHooks();   // at plugin load, before the game polls
    // How many times the game has read the pad: once a frame, on its update thread.
    std::uint64_t InputPollCount();
}
