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
        // The route the workshop's own controls have under a game box over it (its first-time tutorial): as Route(false) would be in
        // workshop mode with no box. For that box's glyphs. Main thread.
        route::Uses WorkshopRoute();
        // The mouse mode's route alone (Route(true)): the keys and the click each control sends there. Any thread.
        route::Uses MouseRoute();
        // [Input] bMenuLayout: a_buttons (a_hand's, Headset.h's bits) without those whose press went down where a menu has that control
        // (RouteLogic.h MenuTakes), till each is let go: what NGVR's own uses of the buttons (the grab, throwing, the holsters, the
        // reload, the barrel's hold) go by, so a press made for a menu starts none of them. A press begun in play keeps them. Any thread.
        std::uint32_t PlayButtons(int a_hand, std::uint32_t a_buttons);
        // Where the game doesn't poll the pad (the mouse mode), each frame: the controllers as they are, so PlayButtons knows which presses
        // a menu took there. Any thread.
        void NoteMenuPresses(const Frame& a_f);
        // [Input] sTriggerPadMenus: the pad button both triggers press now, with one of those menus open (a video, the credits); 0 for
        // none. The panel has no laser meanwhile. Any thread.
        std::uint32_t TriggerPadMenuButton();
        // [Input] sTriggerPadMenus: a_hand's trigger press went down as such a menu's and isn't let go yet. The credits close on the
        // press, so the laser comes back with it still held: the panel doesn't take it for a click. Any thread.
        bool TriggerPadSqueeze(int a_hand);
    }
    bool InstallInputHooks();   // at plugin load, before the game polls
    // How many times the game has read the pad: once a frame, on its update thread.
    std::uint64_t InputPollCount();
}
