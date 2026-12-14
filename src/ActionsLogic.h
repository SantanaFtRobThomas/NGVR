#pragma once
// ActionsLogic.h - [Input] bSendActions: a control held, as the game's own devices report a button (measured with [Debug]
// bLogInputEvents, HANDOFF "Actions"). No game types; tested in tests/ActionsTests.cpp.
#include <cstdint>
#include <string_view>

namespace ngvr::actions
{
    // The game's actions in play that a VR control can be, as its gameplay map names them (measured, [Debug] bLogInputEvents, evl2): those
    // on the pad, then those only on the keyboard. Left out: Move and Look (sticks), Forward, Back, StrafeLeft and StrafeRight (the moving
    // stick does them), ZoomIn and ZoomOut (the mouse wheel), and Screenshot, Console, ConsoleToggles and CameraPath. Their order is the
    // Controls page's.
    inline constexpr std::string_view kGameplayActions[]{
        "Activate", "Jump", "Sneak", "Sprint", "ReadyWeapon", "PrimaryAttack", "SecondaryAttack", "Melee", "VATS", "Pipboy", "Pause",
        "TogglePOV", "QuickkeyUp", "QuickkeyDown", "QuickkeyLeft", "QuickkeyRight",
        "Run", "ToggleAlwaysRun", "AutoMove", "Quickkeys", "QuickInventory", "QuickData", "QuickStats", "QuickMap", "QuickRadio",
        "Quickkey1", "Quickkey2", "Quickkey3", "Quickkey4", "Quickkey5", "Quickkey6", "Quickkey7", "Quickkey8", "Quickkey9", "Quickkey10",
        "Quickkey11", "Quickkey12", "Quicksave", "Quickload",
    };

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

    // [Input] bFlightActions: whether a control goes as its action while a vertibird flies you, as it does in play. The flight's context
    // sits on play's and takes two buttons of the pad (a_flight: A, its Land, and Y, its BailOut); a control whose action is on one of
    // those (a_pad, the gameplay map's pad button for it, 0 for none) goes on the pad, so the flight's menu hears it.
    inline constexpr bool FlightSends(std::uint32_t a_pad, std::uint32_t a_flight) { return (a_pad & a_flight) == 0; }

    // [Input] bJetpackOnHold: the game's jetpack starts only on a fresh press of Jump, 0 held, while the player is already jumping or in
    // the air (JetpackEffect's handler 0x140b80500, ID 2226248, decompiled); a press held from the ground only jumps. So a held Jump
    // shows let go for one frame once the player is off the ground, then down again, a fresh press; once a hold. Its real let-go still
    // reaches the game, which is what stops the thrust. Whether Jump shows down this frame:
    struct Repress
    {
        bool done = false;   // this hold has had its fresh press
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

    // [Input] bStepEachReceiver: one receiver's own view of a control (PlayerControls, MenuControls, the jetpack's), stepped when that
    // receiver takes its turn, not once a headset frame for all. A frame stepped once and shared reaches only the receivers that run before
    // the next headset frame begins; across a hitch the headset's frame can turn over between PlayerControls and MenuControls, and the one
    // left out then first sees a press already held (jp20: MenuControls 0 held, PlayerControls 0.006, and the game didn't jump), or never
    // sees a let-go. Stepped at each receiver's own turn, each gets every press first at 0 held and every let-go, and its own frame up
    // for bJetpackOnHold (a_jetpack: this control is Jump with it on). a_upForJet: set when this step is that frame up. A tap begun and
    // ended between two of a receiver's turns is still not seen by it.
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
