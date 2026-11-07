#pragma once
// ActionsLogic.h - [Input] bSendActions: a control held, as the game's own devices report a button (measured with [Debug]
// bLogInputEvents, HANDOFF "Actions"). No game types; tested in tests/ActionsTests.cpp.
#include <cstdint>

namespace ngvr::actions
{
    // What one frame sends for a button: nothing, or one event with its value and the seconds it's been held.
    struct Step
    {
        bool  emit = false;
        float value = 0;
        float held = 0;
    };

    struct Track
    {
        bool   was = false;
        double since = 0;
    };

    // The pad's own events: one each frame the button is down, the first with 0 held and each after with the time since it went down;
    // as it's let go, one with value 0 and the whole time held; nothing while it stays up.
    inline Step StepTrack(Track& a_t, bool a_down, double a_now)
    {
        Step out;
        if (a_down) {
            if (!a_t.was) a_t.since = a_now;
            out = { true, 1.0f, static_cast<float>(a_now - a_t.since) };
        } else if (a_t.was) {
            out = { true, 0.0f, static_cast<float>(a_now - a_t.since) };
        }
        a_t.was = a_down;
        return out;
    }
}
