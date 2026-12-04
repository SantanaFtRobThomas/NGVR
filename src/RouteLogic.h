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
    inline constexpr std::uint32_t kStart = 0x0010;
    inline constexpr int           kEnterKey = 0x0D;   // VK_RETURN: the keyboard's Done in the looks menu (its hint's PC key, "Enter")
    inline constexpr int           kFaceKey = 0x46;    // 'F': the keyboard's FACE there

    // The twelve controls in Settings::map's order, by what they are.
    enum class Kind : std::uint8_t { Trigger, Grip, A, B, StickClick, Menu };
    inline constexpr Kind kKinds[12]{ Kind::Trigger, Kind::Trigger, Kind::Grip, Kind::Grip, Kind::A, Kind::B, Kind::A, Kind::B, Kind::StickClick,
        Kind::StickClick, Kind::Menu, Kind::Menu };
    inline constexpr std::string_view kSlotNames[12]{ "RightTrigger", "LeftTrigger", "RightGrip", "LeftGrip", "RightA", "RightB", "LeftA", "LeftB",
        "RightStickClick", "LeftStickClick", "RightMenu", "LeftMenu" };
    // Each control's place, by Settings::map's order: the hand it's on with no switch (SideLogic.h kControlHand), and the control in the
    // same place on the other hand. A control moved to the other hand (left-handed) is in its twin's place there.
    inline constexpr int kHome[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };
    inline constexpr int kTwin[12]{ 1, 0, 3, 2, 6, 7, 4, 5, 9, 8, 11, 10 };
    inline int PlaceOf(int a_slot, int a_hand) { return a_slot < 0 || a_slot >= 12 || a_hand == kHome[a_slot] ? a_slot : kTwin[a_slot]; }

    // The game's input contexts (UserEvents::INPUT_CONTEXT_ID) in which a menu has the controls: BasicMenuNav, the VirtualController
    // (the Pip-Boy, containers, terminals, the pause menu), the two cursors, the console, books, lockpicking, conversations, the looks
    // menu, the pause menu, the perk chart's two, the main menu, Bink's, the robot workbench's, Creation Club's. Not play's own: play,
    // ThumbNav (the sticks), VATS and its playback, the workshop, scopes, sitting, the loot list and the rollovers, the vertibird. Each
    // as measured on the game's stack (ctk1 to ctk16).
    inline constexpr int kContexts = 33;
    inline constexpr bool IsMenuContext(int a_c)
    {
        switch (a_c) {
        case 1: case 3: case 4: case 5: case 6: case 8: case 12: case 15: case 19: case 21: case 22: case 23: case 24: case 30: case 31: case 32: return true;
        default: return false;
        }
    }
    // The pad buttons each context's map has (an XInput bit each, the triggers by NGVR's tags), by context.
    using ContextPads = std::array<std::uint32_t, kContexts>;
    // The pad buttons a menu's context on the game's stack (a_stack, a_n of them) has: the menu layout's buttons that go to it.
    inline std::uint32_t MenuButtons(const ContextPads& a_pads, const int* a_stack, int a_n)
    {
        std::uint32_t b = 0;
        for (int i = 0; i < a_n; ++i)
            if (IsMenuContext(a_stack[i]) && a_stack[i] < kContexts) b |= a_pads[a_stack[i]];
        return b;
    }

    // [Input] bMenuLayout: the VR buttons of a_hand (Headset.h's bits: A 1, B 2, grip 4, trigger 8, stick click 16, menu 32) whose place
    // has a menu button (a_layout, by place) that a menu's context on the stack has (a_menuButtons): a press of one begun now is the
    // menu's, and NGVR's own uses of it (the grab, throwing, the holsters, the reload, the barrel's hold) stand aside till it's let go.
    inline std::uint32_t MenuTakes(const std::array<std::uint32_t, 12>& a_layout, std::uint32_t a_menuButtons, int a_hand)
    {
        static constexpr std::uint32_t kVr[6]{ 8, 4, 1, 2, 16, 32 };   // trigger, grip, A, B, stick click, menu
        static constexpr int kRight[6]{ 0, 2, 4, 5, 8, 10 }, kLeft[6]{ 1, 3, 6, 7, 9, 11 };
        std::uint32_t taken = 0;
        for (int k = 0; k < 6; ++k)
            if (const std::uint32_t pad = a_layout[a_hand == 1 ? kRight[k] : kLeft[k]]; pad != 0 && (a_menuButtons & pad) != 0) taken |= kVr[k];
        return taken;
    }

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
        PipboyY,          // [Input] bPipboyYIsPadY: in the Pip-Boy the left B is the pad's Y; bSitYIsPadY: so too while you sit
        QuickMenu,        // [Quick] sOpen: that stick's click opens the quick menu, never the game's
        TwoModes,         // [Workshop] bTwoModes: the grips give the sticks back, the triggers and the pointing A tap the pad
        WorkshopBack,     // [Workshop] bOffHandBack: the off hand's upper button puts back what's held; held, it leaves
        ArmorExit,        // [Input] bPowerArmorExitOffHand: in power armor, in play, the off hand's lower button is Activate
        LaserClick,       // the laser's trigger clicks where it points
        MouseKey,         // the mouse mode: [Laser]'s keys
        MenuLayout,       // [Input] bMenuLayout: in a menu, the control's own pad button (sMenuRightTrigger and the rest)
        NudgeLeave,       // [Workshop] bNudgeBLeaves: in nudge mode the on hand's B switches it off
        VatsCrit,         // [VATS] bFireCrit: in VATS with bFire and the meter full, either lower button arms a critical
        OffPicks,         // [Activate] bEitherHand: in play, the off hand's line has the pick, so its lower button is Activate
        LockTurn,         // [Lockpick] bVR: in the lockpicking menu the lock's hand's trigger turns the lock (Lockpick.cpp reads it)
        LooksDone,        // [Looks] bDoneOnRightGrip: in the looks menu the right grip is the pad's Start, its Done
        LooksNoFace,      // [Looks] bNoFaceScreen: on the looks menu's first screen A, its FACE, presses nothing
        LooksNext,        // [Looks] bNextOnLeftGrip: in the looks menu the left grip is the pad's RT, the next preset
        GripTriggers,     // [Input] sGripTriggerMenus: in those menus the grips are the pad's LT and RT, the triggers off the pad
        TriggerPad,       // [Input] sTriggerPadMenus: in those menus (a video, the credits) both triggers press the menu's one button
        WorkshopWire,     // [Workshop] bOffTriggerWires: with bTwoModes the off hand's trigger is the pad's Y, the game's Attach Wire
        WorkshopSupply,   // [Workshop] sSupplyLineControl: with bTwoModes an off hand's control is the pad's RB, Supply Line
        ConversationA,    // [Input] bFlickSkipsLine: in a conversation (and fConversationGraceSeconds after) the pad's A is nobody's: a flick skips
    };
    inline constexpr std::string_view kWhyNames[]{ "its setting", "bTriggerAccepts", "bPipboyYIsPadY or bSitYIsPadY", "the quick menu", "bTwoModes", "bOffHandBack",
        "bPowerArmorExitOffHand", "the laser's click", "the mouse mode", "bMenuLayout", "bNudgeBLeaves", "bFireCrit", "bEitherHand", "the lock (bVR)",
        "bDoneOnRightGrip", "bNoFaceScreen", "bNextOnLeftGrip", "sGripTriggerMenus", "sTriggerPadMenus", "bOffTriggerWires", "sSupplyLineControl", "bFlickSkipsLine" };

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
        bool pipboyY = false;      // [Input] bPipboyYIsPadY with the Pip-Boy open, or bSitYIsPadY while you sit
        int  padYSlot = 7;         // [Input] sPadYControl: the control that's the pad's Y then (Settings::map's order, LeftB), -1 none
        bool looksDone = false;    // [Looks] bDoneOnRightGrip with LooksMenu up
        bool looksNoFace = false;  // [Looks] bNoFaceScreen with LooksMenu on its first screen (prompts::LooksFaceUp)
        bool looksNext = false;    // [Looks] bNextOnLeftGrip with LooksMenu up
        bool gripTriggers = false; // [Input] sGripTriggerMenus: one of those menus is up
        std::uint32_t triggerPad = 0;   // [Input] sTriggerPadMenus: one of those menus is up, and both triggers press this pad button
        bool twoModes = false;     // [Workshop] bTwoModes, no game menu over it
        int  pointing = 1;         // the workshop's pointing hand
        int  twoTrigger = -1;      // bTwoModes: the hand whose trigger taps A in the mode it's in
        std::uint32_t twoA = 0;    // bTwoModes: what the pointing hand's A taps (X scrap, B store), 0 nothing
        bool offBack = false;      // [Workshop] bOffHandBack or bTwoModes, in workshop mode
        bool offBackPutsBack = false;   // and something held, so a tap is the pad's B
        bool armorExit = false;    // [Input] bPowerArmorExitOffHand, in power armor, in play
        bool offPicks = false;     // [Activate] bEitherHand, in play, the off hand's line meeting something to activate
        bool onActivateIdle = false;   // and so the gun hand's control set to Activate presses nothing: its own line meets nothing
        int  activateSlot = -1;    // the control set to Activate (-1: the pad's A)
        int  laserHand = -1;       // the laser's trigger is a click (panel::ClickHand, else terminal::ClickHand)
        int  nudgeLeaveHand = -1;  // [Workshop] bNudgeBLeaves: in workshop mode with nudge mode on, this hand's B switches it off
        int  wireHand = -1;        // [Workshop] bOffTriggerWires: this hand's trigger is the pad's Y (the game's Attach Wire), -1 none
        int  rbSlot = -1;          // [Workshop] sSupplyLineControl: this control is the pad's RB (Supply Line, Tag for Search), -1 none
        bool vatsCrit = false;     // [VATS] bFireCrit: a lower button's press now arms a critical (vats::CritTakes)
        int  vatsCritHands = 2;    // [VATS] sCritHand: whose lower button that is, 1 the on hand's, 2 the off hand's, 3 both
        int  lockTurnHand = -1;    // [Lockpick] bVR with the lockpicking menu up: this hand's trigger turns the lock, -1 none
        bool conversationNoA = false;   // [Input] bFlickSkipsLine in a conversation, or just after one: no control is the pad's A
        std::array<std::uint32_t, 12> layout{};   // [Input] bMenuLayout: each control's pad button in a menu, by place (PlaceOf); 0 none
        std::uint32_t menuButtons = 0;   // the pad buttons a menu's context on the game's stack has (MenuButtons)
        std::array<int, 12> menuKeys{};  // bMenuLayout in the mouse mode: each place's key, the one the game's keyboard map puts on its
                                         // button's event in a menu's context (actions::MenuKey); 0 none, [Laser]'s key then
    };

    inline Uses RouteOf(const Now& a_n)
    {
        Uses u;
        const int off = 1 - a_n.gunHand;
        for (int i = 0; i < 12; ++i) {
            const Kind k = kKinds[i];
            const int  h = a_n.hand[i];
            const bool crit = k == Kind::A && a_n.vatsCrit && (a_n.vatsCritHands & (h == a_n.gunHand ? 1 : 2)) != 0;
            Use& x = u[i];
            x.nominal = a_n.pad[i];
            x.nearHead = a_n.nearHead[i];
            x.hand = h;
            if (a_n.mouse) {
                // Input.cpp's pad isn't connected: the face and menu buttons send their keys, the laser's trigger clicks (Panel.cpp).
                for (int j = 0; j < 6; ++j)
                    if (kKeySlots[j] == i && a_n.keys[j] != 0) { x.via = Via::Key; x.key = a_n.keys[j]; x.why = Why::MouseKey; }
                // [Input] bMenuLayout: the key the game puts on the same job as the control's menu button: the perk chart's ranks on Ctrl
                // and Alt for the grips, its Accept on Enter for the right A. Not the stick clicks: both at once are NGVR's hold.
                if (const int key = a_n.menuKeys[PlaceOf(i, h)]; key != 0 && k != Kind::StickClick) { x.via = Via::Key; x.key = key; x.why = Why::MenuLayout; }
                if (k == Kind::Trigger && h == a_n.laserHand) { x.via = Via::Click; x.why = Why::LaserClick; }
                if (k == Kind::StickClick && h == a_n.quickHand) { x.via = Via::Ngvr; x.why = Why::QuickMenu; }
                if (crit) { x.via = Via::Ngvr; x.key = 0; x.why = Why::VatsCrit; }
                if (k == Kind::Trigger && h == a_n.lockTurnHand) { x.via = Via::Ngvr; x.key = 0; x.why = Why::LockTurn; }
                if (k == Kind::Grip && h == 1 && a_n.looksDone) { x.via = Via::Key; x.key = kEnterKey; x.why = Why::LooksDone; }
                if (a_n.looksNoFace && x.via == Via::Key && x.key == kFaceKey) { x.via = Via::None; x.key = 0; x.why = Why::LooksNoFace; }
                continue;
            }
            x.pad = a_n.pad[i];
            // [Input] sTriggerPadMenus: a video's skip (PlayBinkMenu, the pad's Y) or the credits' back (CreditsMenu, B), by either
            // trigger; the panel has no laser there, so neither is a click (the user, 26 November: "trigger squeeze to skip").
            if (k == Kind::Trigger && a_n.triggerPad != 0) { x.pad = a_n.triggerPad; x.why = Why::TriggerPad; x.nearHead = false; }
            else if (k == Kind::Trigger && h == a_n.acceptHand) { x.pad = kA; x.why = Why::WorkshopAccept; }
            // [Input] sPadYControl: a control, not a place, so it's on whichever hand its own left-handed switch puts it, and any
            // controller's: a Vive wand has no upper button, an Index's left one is B.
            else if (i == a_n.padYSlot && a_n.pipboyY) { x.pad = kY; x.why = Why::PipboyY; }
            else if (k == Kind::Grip && h == 1 && a_n.looksDone) { x.pad = kStart; x.why = Why::LooksDone; }
            else if (k == Kind::Grip && h == 0 && a_n.looksNext) { x.pad = kRT; x.why = Why::LooksNext; }
            // [Input] sGripTriggerMenus: the left grip the pad's LT, the right its RT; the trigger that isn't the laser's presses nothing,
            // so the hints show the grips (the robot workbench's Rotate, the user's play test of 2026-11-22).
            else if (k == Kind::Grip && a_n.gripTriggers) { x.pad = h == 0 ? kLT : kRT; x.why = Why::GripTriggers; }
            else if (k == Kind::Trigger && a_n.gripTriggers && h != a_n.laserHand) { x.pad = 0; x.why = Why::GripTriggers; }
            // [Input] bMenuLayout: the control's own button, where a menu's context on the stack has it; elsewhere, as play has it (a
            // conversation has A, B, X and Y only, so the grips stay play's there).
            if (const std::uint32_t menu = a_n.layout[PlaceOf(i, h)]; x.why == Why::Setting && menu != 0 && (a_n.menuButtons & menu) != 0) {
                x.pad = menu;
                x.why = Why::MenuLayout;
                x.nearHead = false;   // VATS's gate is play's
            }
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
            if (k == Kind::B && h == a_n.nudgeLeaveHand) { x.pad = 0; x.via = Via::Ngvr; x.why = Why::NudgeLeave; }
            // [Workshop] bOffTriggerWires: the pad's Y, which the game's workshop bar shows as ATTACH WIRE, where bTwoModes leaves that
            // trigger nothing and has the button play gives Y. Not the VATS gate's: workshop mode has no VATS.
            if (k == Kind::Trigger && h == a_n.wireHand) { x.pad = kY; x.via = Via::Pad; x.why = Why::WorkshopWire; x.nearHead = false; }
            // [Workshop] sSupplyLineControl: the pad's RB, the workshop's SUPPLY LINE and TAG FOR SEARCH, which bTwoModes left on nothing.
            if (i == a_n.rbSlot) { x.pad = kRB; x.via = Via::Pad; x.why = Why::WorkshopSupply; x.nearHead = false; }
            // [VATS] bFireCrit: the lower button of the hand sCritHand names (the off hand's, X for the right-handed) arms the critical
            // (Input.cpp, vats::CritPress); the other's press is its own, as with the meter not full.
            if (crit) { x.pad = 0; x.via = Via::Ngvr; x.why = Why::VatsCrit; }
            // Input.cpp's post-pass: the trigger's byte is cleared when control 0 is the pad's RT, or control 1 its LT, on the laser's hand.
            // pad stays: the press sets the byte, and the post-pass clears it.
            if (((i == 0 && x.nominal == kRT) || (i == 1 && x.nominal == kLT)) && h == a_n.laserHand && x.pad == x.nominal && x.why != Why::MenuLayout) {
                x.via = Via::Click; x.why = Why::LaserClick;
            }
            // The menu layout's trigger on the laser's hand clicks too, and presses nothing (Input.cpp keeps it from the pad).
            if (k == Kind::Trigger && h == a_n.laserHand && x.why == Why::MenuLayout && (x.pad == kRT || x.pad == kLT)) x.via = Via::Click;
            // [Lockpick] bVR: the lock's hand's trigger turns the lock, read from the hand by Lockpick.cpp; nothing on the pad.
            if (k == Kind::Trigger && h == a_n.lockTurnHand) { x.pad = 0; x.via = Via::Ngvr; x.why = Why::LockTurn; }
            // [Looks] bNoFaceScreen: the first screen's A is its FACE only.
            if (a_n.looksNoFace && x.pad == kA) { x.pad = 0; x.via = Via::None; x.why = Why::LooksNoFace; }
            // [Input] bFlickSkipsLine: the game's skip is the pad's A, and so is its Activate once the conversation ends: a skip pressed
            // as the last line ended activated the speaker again (the user, 1 December: "A also activates things which made the
            // conversation restart at V118"). The flick down skips (Input.cpp); the replies are the laser's.
            if (a_n.conversationNoA && (x.pad == kA || (x.via == Via::Action && x.nominal == kA))) { x.pad = 0; x.via = Via::None; x.why = Why::ConversationA; x.nearHead = false; }
        }
        // bPowerArmorExitOffHand: the off hand's lower button presses what the control set to Activate does (Input.cpp activateSlot), or
        // the pad's A with none.
        // [Activate] bEitherHand: the same while the off hand's line has the pick.
        if ((a_n.armorExit || a_n.offPicks) && !a_n.mouse)
            for (int i = 0; i < 12; ++i)
                if (kKinds[i] == Kind::A && a_n.hand[i] == off) {
                    const int s = a_n.activateSlot;
                    Use x = s >= 0 && s < 12 ? u[s] : Use{ Via::Pad, kA, kA };
                    x.nominal = u[i].nominal;
                    x.hand = u[i].hand;
                    x.nearHead = false;
                    x.why = a_n.armorExit ? Why::ArmorExit : Why::OffPicks;
                    u[i] = x;
                }
        // [Activate] bEitherHand: the gun hand's control set to Activate activates only what its own line meets, and while the off
        // hand has the pick its line meets nothing, so it presses nothing (Reload.cpp's eject takes it as nothing to activate).
        if (a_n.onActivateIdle && !a_n.mouse && a_n.activateSlot >= 0 && a_n.activateSlot < 12 && a_n.hand[a_n.activateSlot] != off) {
            Use& x = u[a_n.activateSlot];
            x.via = Via::None;
            x.pad = 0;
            x.why = Why::OffPicks;
        }
        return u;
    }

    // The control whose press reaches the game as this pad button now, in play's order of preference: through the pad or as an action,
    // not one held back by the head (fVatsNearHeadMetres) if another does it. -1 for none. The off hand's lower button while its line
    // has the pick ([Activate] bEitherHand) comes first, so the prompt on that hand shows its own button.
    inline int SlotOfPad(const Uses& a_u, std::uint32_t a_pad)
    {
        if (a_pad == 0) return -1;
        for (int i = 0; i < 12; ++i)
            if (a_u[i].why == Why::OffPicks && (a_u[i].via == Via::Pad || a_u[i].via == Via::Action) && a_u[i].pad == a_pad) return i;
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
