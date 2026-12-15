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

    // only a press's first event reads a_block, so a hold is never half kept and half passed
    inline bool Swallow(Gate& a_gate, bool a_down, bool a_fresh, bool a_block)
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
                a_gate.state = a_block ? S::kBlocking : S::kPassing;
                return a_gate.state == S::kBlocking;
        }
    }
}
