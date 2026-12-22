#pragma once
#include "Headset.h"
#include "InputLogic.h"
#include "RouteLogic.h"

namespace ngvr
{
    namespace input
    {
        struct Axes { float x = 0, y = 0; };
        Axes StickWith(const Frame& a_f, StickRole a_role);
        Axes MenuStickWith(const Frame& a_f, StickRole a_role);
        // any thread
        bool HammerHasGunGrip();
        // after the dead zone and the head's turn, -1..1; any thread
        Axes LastMove();
        // furthest push since the last call, so a stick lost on the way to the game shows
        struct MovePeak { float raw, pad; };
        MovePeak TakeMovePeak();
        // main thread; for the button hints
        route::Uses Route(bool a_mouse);
        // main thread; for the workshop tutorial box's glyphs, as Route(false) would be with no box
        route::Uses WorkshopRoute();
        // any thread
        route::Uses MouseRoute();
        // so a press made for a menu starts none of NGVR's own button uses; any thread
        std::uint32_t PlayButtons(int a_hand, std::uint32_t a_buttons);
        // the game doesn't poll the pad in the mouse mode, so PlayButtons learns menu presses here; any thread
        void NoteMenuPresses(const Frame& a_f);
        // any thread; 0 for none
        std::uint32_t TriggerPadMenuButton();
        // any thread; credits close on the press, so the laser returns mid-hold, not to be taken as a click
        bool TriggerPadSqueeze(int a_hand);
    }
    bool InstallInputHooks();   // at plugin load, before the game polls
    // the game reads the pad once a frame, on its update thread
    std::uint64_t InputPollCount();
}
