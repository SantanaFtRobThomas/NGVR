#pragma once
// RouteLogic.h - what a press of each VR control does now, in one place: how it reaches the game (the pad, an action, a key, the
// laser's click, NGVR's own, or not at all) and with what. Input.cpp presses the pad by it; the button hints are to be drawn from the
// same route, so a hint names the control that does its job. No game types; tested in tests/RouteTests.cpp.
//
// The decisions here hold for a context: the workshop's two modes, the Pip-Boy, power armor, the mouse mode, the quick menu's click.
// What takes a control for a moment (a grab, a holster's press, the reload's hand) stays in Input.cpp: the hints don't change with it.
#include <array>
#include <cstdint>
#include <string_view>

namespace ngvr::route
{
    // The pad's buttons as Input.cpp presses them: XInput's bits, and NGVR's own tags for the triggers (InputLogic.h PadBitOf).
    inline constexpr std::uint32_t kA = 0x1000, kB = 0x2000, kX = 0x4000, kY = 0x8000, kLB = 0x0100, kRB = 0x0200, kLT = 0x10000, kRT = 0x20000;

    // The twelve controls in Settings::map's order, by what they are.
    enum class Kind : std::uint8_t { Trigger, Grip, A, B, StickClick, Menu };
    inline constexpr Kind kKinds[12]{ Kind::Trigger, Kind::Trigger, Kind::Grip, Kind::Grip, Kind::A, Kind::B, Kind::A, Kind::B, Kind::StickClick,
        Kind::StickClick, Kind::Menu, Kind::Menu };
    inline constexpr std::string_view kSlotNames[12]{ "RightTrigger", "LeftTrigger", "RightGrip", "LeftGrip", "RightA", "RightB", "LeftA", "LeftB",
        "RightStickClick", "LeftStickClick", "RightMenu", "LeftMenu" };
    // [Laser]'s mouse-mode keys (sRightA, sRightB, sLeftA, sLeftB, sRightMenu, sLeftMenu) by the control each is for (Panel.cpp kKeyControl).
    inline constexpr int kKeySlots[6]{ 4, 5, 6, 7, 10, 11 };

    // How a press reaches the game.
    enum class Via : std::uint8_t
    {
        None,     // it doesn't
        Pad,      // the pad's button (pad)
        Action,   // [Input] bSendActions, in play: as its action (Actions.cpp), which the game shows as the gameplay map's pad button (pad)
        Key,      // the mouse mode: [Laser]'s key (key, a virtual key)
        Click,    // the laser's click where it points
        Ngvr,     // NGVR's own: the quick menu, the workshop's modes, the sticks given back
    };
    inline constexpr std::string_view kViaNames[]{ "nothing", "pad", "action", "key", "click", "NGVR's" };

    // Why a control isn't its setting's.
    enum class Why : std::uint8_t
    {
        Setting,          // as [Input] has it
        WorkshopAccept,   // [Workshop] bTriggerAccepts: the pointing hand's trigger is the pad's A
        PipboyY,          // [Input] bPipboyYIsPadY: in the Pip-Boy the left B is the pad's Y
        QuickMenu,        // [Quick] sOpen: that stick's click opens the quick menu, never the game's
        TwoModes,         // [Workshop] bTwoModes: the grips give the sticks back, the triggers and the pointing A tap the pad
        WorkshopBack,     // [Workshop] bOffHandBack: the off hand's upper button puts back what's held; held, it leaves
        ArmorExit,        // [Input] bPowerArmorExitOffHand: in power armor, in play, the off hand's lower button is Activate
        LaserClick,       // the laser's trigger clicks where it points
        MouseKey,         // the mouse mode: [Laser]'s keys
    };
    inline constexpr std::string_view kWhyNames[]{ "its setting", "bTriggerAccepts", "bPipboyYIsPadY", "the quick menu", "bTwoModes", "bOffHandBack",
        "bPowerArmorExitOffHand", "the laser's click", "the mouse mode" };

    // What a press does. pad: the pad button a press sets (Input.cpp's bit): for an action, the pad button the game shows for it; for
    // the laser's click, the trigger whose byte Input.cpp then clears. nominal: the one its setting names. nearHead: [Input] fVatsNearHeadMetres, only for a press begun
    // by the head.
    struct Use
    {
        Via           via = Via::None;
        std::uint32_t pad = 0;
        std::uint32_t nominal = 0;
        int           key = 0;
        Why           why = Why::Setting;
        bool          nearHead = false;
        int           hand = -1;   // the hand the control is on now (Settings::controlHand)
        bool operator==(const Use&) const = default;
    };
    using Uses = std::array<Use, 12>;

    // What the route is decided by. A hand of -1: none.
    struct Now
    {
        std::array<std::uint32_t, 12> pad{};      // each control's pad button by [Input] (Input.cpp PadFor: an action's is the gameplay map's)
        std::array<int, 12>           hand{};     // the hand each control is on now (Settings::controlHand)
        std::array<bool, 12>          takes{};    // [Input] bSendActions, in play: the control goes as its action (Actions.cpp Takes)
        std::array<bool, 12>          nearHead{}; // [Input] fVatsNearHeadMetres: the control is set to VATS
        std::array<int, 6>            keys{};     // [Laser]'s keys as virtual keys, kKeySlots' order
        int  context = 0;          // the game's input context on top (UserEvents::INPUT_CONTEXT_ID), 0 play
        bool mouse = false;        // [Laser] sMouseMenus: the pad's not connected, the controls send keys and the laser clicks
        int  gunHand = 1;
        int  quickHand = -1;       // [Quick] sOpen's stick
        int  acceptHand = -1;      // [Workshop] bTriggerAccepts
        bool pipboyY = false;      // [Input] bPipboyYIsPadY with the Pip-Boy open
        bool twoModes = false;     // [Workshop] bTwoModes, no game menu over it
        int  pointing = 1;         // the workshop's pointing hand
        int  twoTrigger = -1;      // bTwoModes: the hand whose trigger taps A in the mode it's in
        std::uint32_t twoA = 0;    // bTwoModes: what the pointing hand's A taps (X scrap, B store), 0 nothing
        bool offBack = false;      // [Workshop] bOffHandBack or bTwoModes, in workshop mode
        bool offBackPutsBack = false;   // and something held, so a tap is the pad's B
        bool armorExit = false;    // [Input] bPowerArmorExitOffHand, in power armor, in play
        int  activateSlot = -1;    // the control set to Activate (-1: the pad's A)
        int  laserHand = -1;       // the laser's trigger is a click (panel::ClickHand, else terminal::ClickHand)
    };

    inline Uses RouteOf(const Now& a_n)
    {
        Uses u;
        const int off = 1 - a_n.gunHand;
        for (int i = 0; i < 12; ++i) {
            const Kind k = kKinds[i];
            const int  h = a_n.hand[i];
            Use& x = u[i];
            x.nominal = a_n.pad[i];
            x.nearHead = a_n.nearHead[i];
            x.hand = h;
            if (a_n.mouse) {
                // Input.cpp's pad isn't connected: the face and menu buttons send their keys, the laser's trigger clicks (Panel.cpp).
                for (int j = 0; j < 6; ++j)
                    if (kKeySlots[j] == i && a_n.keys[j] != 0) { x.via = Via::Key; x.key = a_n.keys[j]; x.why = Why::MouseKey; }
                if (k == Kind::Trigger && h == a_n.laserHand) { x.via = Via::Click; x.why = Why::LaserClick; }
                if (k == Kind::StickClick && h == a_n.quickHand) { x.via = Via::Ngvr; x.why = Why::QuickMenu; }
                continue;
            }
            x.pad = a_n.pad[i];
            if (k == Kind::Trigger && h == a_n.acceptHand) { x.pad = kA; x.why = Why::WorkshopAccept; }
            else if (k == Kind::B && h == 0 && a_n.pipboyY) { x.pad = kY; x.why = Why::PipboyY; }
            x.via = x.pad == 0 ? Via::None : a_n.takes[i] && x.why == Why::Setting ? Via::Action : Via::Pad;
            if (k == Kind::StickClick && h == a_n.quickHand) { x.pad = 0; x.via = Via::Ngvr; x.why = Why::QuickMenu; }
            if (a_n.twoModes && (k == Kind::Grip || k == Kind::Trigger)) {
                const bool taps = k == Kind::Trigger && h == a_n.twoTrigger;
                x.pad = taps ? kA : 0;
                x.via = taps ? Via::Pad : k == Kind::Grip ? Via::Ngvr : Via::None;
                x.why = Why::TwoModes;
            }
            if (a_n.twoModes && k == Kind::A && h == a_n.pointing) { x.pad = a_n.twoA; x.via = a_n.twoA ? Via::Pad : Via::None; x.why = Why::TwoModes; }
            if (a_n.offBack && k == Kind::B && h == off) { x.pad = a_n.offBackPutsBack ? kB : 0; x.via = a_n.offBackPutsBack ? Via::Pad : Via::Ngvr; x.why = Why::WorkshopBack; }
            // Input.cpp's post-pass: the trigger's byte is cleared when control 0 is the pad's RT, or control 1 its LT, on the laser's hand.
            // pad stays: the press sets the byte, and the post-pass clears it.
            if (((i == 0 && x.nominal == kRT) || (i == 1 && x.nominal == kLT)) && h == a_n.laserHand && x.pad == x.nominal) {
                x.via = Via::Click; x.why = Why::LaserClick;
            }
        }
        // bPowerArmorExitOffHand: the off hand's lower button presses what the control set to Activate does (Input.cpp activateSlot), or
        // the pad's A with none.
        if (a_n.armorExit && !a_n.mouse)
            for (int i = 0; i < 12; ++i)
                if (kKinds[i] == Kind::A && a_n.hand[i] == off) {
                    const int s = a_n.activateSlot;
                    Use x = s >= 0 && s < 12 ? u[s] : Use{ Via::Pad, kA, kA };
                    x.nominal = u[i].nominal;
                    x.hand = u[i].hand;
                    x.nearHead = false;
                    x.why = Why::ArmorExit;
                    u[i] = x;
                }
        return u;
    }

    // The control whose press reaches the game as this pad button now, in play's order of preference: through the pad or as an action,
    // not one held back by the head (fVatsNearHeadMetres) if another does it. -1 for none.
    inline int SlotOfPad(const Uses& a_u, std::uint32_t a_pad)
    {
        if (a_pad == 0) return -1;
        int gated = -1;
        for (int i = 0; i < 12; ++i) {
            const auto& x = a_u[i];
            if ((x.via != Via::Pad && x.via != Via::Action) || x.pad != a_pad) continue;
            if (!x.nearHead) return i;
            if (gated < 0) gated = i;
        }
        return gated;
    }
    // The control that sends this key in the mouse mode. -1 for none.
    inline int SlotOfKey(const Uses& a_u, int a_vk)
    {
        if (a_vk == 0) return -1;
        for (int i = 0; i < 12; ++i)
            if (a_u[i].via == Via::Key && a_u[i].key == a_vk) return i;
        return -1;
    }
}
