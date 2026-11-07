#pragma once
// AimBlockLogic.h - which of the game's SecondaryAttack button events [Input] bBlockAim keeps from it. Tested in tests/AimBlockTests.cpp.
//
// A press is kept or passed whole: once a press is swallowed, everything up to its release is too, so the game never sees half of one
// (a release with no press, or a hold that starts mid-way). A fresh press always starts again, in case a menu ate a release.

namespace ngvr::aimblock
{
    struct Gate
    {
        enum class State { kIdle, kPassing, kBlocking };
        State state = State::kIdle;
    };

    // a_down: the button's value isn't 0. a_fresh: it went down this event (held for 0 s). a_gun: a gun is drawn. a_enabled: the setting.
    // True: the game mustn't see this event.
    inline bool Swallow(Gate& a_gate, bool a_down, bool a_fresh, bool a_gun, bool a_enabled)
    {
        using S = Gate::State;
        if (a_down && a_fresh) a_gate.state = S::kIdle;
        switch (a_gate.state) {
            case S::kBlocking:
                if (!a_down) a_gate.state = S::kIdle;
                return true;
            case S::kPassing:
                if (!a_down) a_gate.state = S::kIdle;
                return false;
            case S::kIdle:
            default:
                if (!a_down) return false;
                a_gate.state = a_gun && a_enabled ? S::kBlocking : S::kPassing;
                return a_gate.state == S::kBlocking;
        }
    }
}
