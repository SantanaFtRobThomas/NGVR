#pragma once
#include <cstdint>
#include <string_view>

namespace ngvr::actions
{
    // gameplay map's names (measured, [Debug] bLogInputEvents), pad ones first; order is the Controls page's
    inline constexpr std::string_view kGameplayActions[]{
        "Activate", "Jump", "Sneak", "Sprint", "ReadyWeapon", "PrimaryAttack", "SecondaryAttack", "Melee", "VATS", "Pipboy", "Pause",
        "TogglePOV", "QuickkeyUp", "QuickkeyDown", "QuickkeyLeft", "QuickkeyRight",
        "Run", "ToggleAlwaysRun", "AutoMove", "Quickkeys", "QuickInventory", "QuickData", "QuickStats", "QuickMap", "QuickRadio",
        "Quickkey1", "Quickkey2", "Quickkey3", "Quickkey4", "Quickkey5", "Quickkey6", "Quickkey7", "Quickkey8", "Quickkey9", "Quickkey10",
        "Quickkey11", "Quickkey12", "Quicksave", "Quickload",
    };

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

    // one event every frame it's down, as the pad's own (measured with [Debug] bLogInputEvents, HANDOFF "Actions")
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

    // the flight's context takes A (Land) and Y (BailOut); controls on those go on the pad so it hears them
    inline constexpr bool FlightSends(std::uint32_t a_pad, std::uint32_t a_flight) { return (a_pad & a_flight) == 0; }

    // jetpack starts only on a fresh Jump press while airborne (JetpackEffect handler 0x140b80500, id 2226248), so one re-press per hold
    struct Repress
    {
        bool done = false;
    };
    inline bool StepRepress(Repress& a_r, bool a_down, bool a_airborne)
    {
        if (!a_down) {
            a_r.done = false;
            return false;
        }
        if (!a_r.done && a_airborne) {
            a_r.done = true;
            return false;
        }
        return true;
    }

    // stepped per receiver because a shared step across a hitch showed one a press already held, or no let-go
    struct Seen
    {
        Track   track;
        Repress repress;
    };
    inline Step StepSeen(Seen& a_s, bool a_down, bool a_jetpack, bool a_airborne, double a_now, bool* a_upForJet = nullptr)
    {
        bool down = a_down;
        if (a_jetpack) down = StepRepress(a_s.repress, a_down, a_airborne);
        else a_s.repress = {};
        if (a_upForJet) *a_upForJet = a_down && !down;
        return StepTrack(a_s.track, down, a_now);
    }
}
