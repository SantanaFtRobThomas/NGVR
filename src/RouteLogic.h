#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace ngvr::route
{
    // the pad's XInput bits, the triggers NGVR's own tags, as InputLogic.h PadBitOf has them
    inline constexpr std::uint32_t kA = 0x1000, kB = 0x2000, kX = 0x4000, kY = 0x8000, kLB = 0x0100, kRB = 0x0200, kLT = 0x10000, kRT = 0x20000;
    inline constexpr std::uint32_t kStart = 0x0010;
    inline constexpr int           kEnterKey = 0x0D;   // the looks menu's Done (VK_RETURN, its hint's PC key "Enter")
    inline constexpr int           kFaceKey = 0x46;    // 'F': the keyboard's FACE there

    // the twelve controls follow Settings::map's order
    enum class Kind : std::uint8_t { Trigger, Grip, A, B, StickClick, Menu };
    inline constexpr Kind kKinds[12]{ Kind::Trigger, Kind::Trigger, Kind::Grip, Kind::Grip, Kind::A, Kind::B, Kind::A, Kind::B, Kind::StickClick,
        Kind::StickClick, Kind::Menu, Kind::Menu };
    inline constexpr std::string_view kSlotNames[12]{ "RightTrigger", "LeftTrigger", "RightGrip", "LeftGrip", "RightA", "RightB", "LeftA", "LeftB",
        "RightStickClick", "LeftStickClick", "RightMenu", "LeftMenu" };
    // home hands as SideLogic.h kControlHand has them; a control on the other hand takes its twin's place
    inline constexpr int kHome[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };
    inline constexpr int kTwin[12]{ 1, 0, 3, 2, 6, 7, 4, 5, 9, 8, 11, 10 };
    inline int PlaceOf(int a_slot, int a_hand) { return a_slot < 0 || a_slot >= 12 || a_hand == kHome[a_slot] ? a_slot : kTwin[a_slot]; }

    // contexts are UserEvents::INPUT_CONTEXT_ID; which are menus was measured on the game's stack (ctk1 to ctk16)
    inline constexpr int kContexts = 33;
    inline constexpr bool IsMenuContext(int a_c)
    {
        switch (a_c) {
        case 1: case 3: case 4: case 5: case 6: case 8: case 12: case 15: case 19: case 21: case 22: case 23: case 24: case 30: case 31: case 32: return true;
        default: return false;
        }
    }
    using ContextPads = std::array<std::uint32_t, kContexts>;
    inline std::uint32_t MenuButtons(const ContextPads& a_pads, const int* a_stack, int a_n)
    {
        std::uint32_t b = 0;
        for (int i = 0; i < a_n; ++i)
            if (IsMenuContext(a_stack[i]) && a_stack[i] < kContexts) b |= a_pads[a_stack[i]];
        return b;
    }

    inline std::uint32_t MenuTakes(const std::array<std::uint32_t, 12>& a_layout, std::uint32_t a_menuButtons, int a_hand)
    {
        static constexpr std::uint32_t kVr[6]{ 8, 4, 1, 2, 16, 32 };   // trigger, grip, A, B, stick click, menu: Headset.h's bits
        static constexpr int kRight[6]{ 0, 2, 4, 5, 8, 10 }, kLeft[6]{ 1, 3, 6, 7, 9, 11 };
        std::uint32_t taken = 0;
        for (int k = 0; k < 6; ++k)
            if (const std::uint32_t pad = a_layout[a_hand == 1 ? kRight[k] : kLeft[k]]; pad != 0 && (a_menuButtons & pad) != 0) taken |= kVr[k];
        return taken;
    }

    // [Laser]'s sRightA, sRightB, sLeftA, sLeftB, sRightMenu, sLeftMenu controls, as Panel.cpp kKeyControl has them
    inline constexpr int kKeySlots[6]{ 4, 5, 6, 7, 10, 11 };

    enum class Via : std::uint8_t
    {
        None,
        Pad,
        Action,
        Key,
        Click,
        Ngvr,
    };
    inline constexpr std::string_view kViaNames[]{ "nothing", "pad", "action", "key", "click", "NGVR's" };

    enum class Why : std::uint8_t
    {
        Setting,
        WorkshopAccept,
        PipboyY,
        QuickMenu,
        TwoModes,
        WorkshopBack,
        ArmorExit,
        LaserClick,
        MouseKey,
        MenuLayout,
        NudgeLeave,
        VatsCrit,
        OffPicks,
        LockTurn,
        LooksDone,
        LooksNoFace,
        LooksNext,
        GripTriggers,
        TriggerPad,
        WorkshopWire,
        WorkshopSupply,
        ConversationA,
    };
    inline constexpr std::string_view kWhyNames[]{ "its setting", "bTriggerAccepts", "bPipboyYIsPadY or bSitYIsPadY", "the quick menu", "bTwoModes", "bOffHandBack",
        "bPowerArmorExitOffHand", "the laser's click", "the mouse mode", "bMenuLayout", "bNudgeBLeaves", "bFireCrit", "bEitherHand", "the lock (bVR)",
        "bDoneOnRightGrip", "bNoFaceScreen", "bNextOnLeftGrip", "sGripTriggerMenus", "sTriggerPadMenus", "bOffTriggerWires", "sSupplyLineControl", "bFlickSkipsLine" };

    struct Use
    {
        Via           via = Via::None;
        std::uint32_t pad = 0;
        std::uint32_t nominal = 0;
        int           key = 0;
        Why           why = Why::Setting;
        bool          nearHead = false;
        int           hand = -1;
        bool operator==(const Use&) const = default;
    };
    using Uses = std::array<Use, 12>;

    struct Now
    {
        std::array<std::uint32_t, 12> pad{};
        std::array<int, 12>           hand{};
        std::array<bool, 12>          takes{};
        std::array<bool, 12>          nearHead{};
        std::array<int, 6>            keys{};
        int  context = 0;
        bool mouse = false;
        int  gunHand = 1;
        int  quickHand = -1;
        int  acceptHand = -1;
        bool pipboyY = false;
        int  padYSlot = 7;
        bool looksDone = false;
        bool looksNoFace = false;
        bool looksNext = false;
        bool gripTriggers = false;
        std::uint32_t triggerPad = 0;
        bool twoModes = false;
        int  pointing = 1;
        int  twoTrigger = -1;
        std::uint32_t twoA = 0;
        bool offBack = false;
        bool offBackPutsBack = false;
        bool armorExit = false;
        bool offPicks = false;
        bool onActivateIdle = false;
        int  activateSlot = -1;
        int  laserHand = -1;
        int  nudgeLeaveHand = -1;
        int  wireHand = -1;
        int  rbSlot = -1;
        bool vatsCrit = false;
        int  vatsCritHands = 2;
        int  lockTurnHand = -1;
        bool conversationNoA = false;
        std::array<std::uint32_t, 12> layout{};
        std::uint32_t menuButtons = 0;
        std::array<int, 12> menuKeys{};
    };

    // the laser picks from XDI's list, so only the game's own wheel needs A, while its replies are up
    inline constexpr bool WheelTakesA(bool a_wanted, bool a_xdi, bool a_repliesUp) { return a_wanted && !a_xdi && a_repliesUp; }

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
                for (int j = 0; j < 6; ++j)
                    if (kKeySlots[j] == i && a_n.keys[j] != 0) { x.via = Via::Key; x.key = a_n.keys[j]; x.why = Why::MouseKey; }
                // not the stick clicks: both at once are NGVR's hold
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
            // either trigger: the panel has no laser in a video or the credits, so neither is a click
            if (k == Kind::Trigger && a_n.triggerPad != 0) { x.pad = a_n.triggerPad; x.why = Why::TriggerPad; x.nearHead = false; }
            else if (k == Kind::Trigger && h == a_n.acceptHand) { x.pad = kA; x.why = Why::WorkshopAccept; }
            // [Input] sPadYControl is a control, not a place: a Vive wand has no upper button, an Index's left is B
            else if (i == a_n.padYSlot && a_n.pipboyY) { x.pad = kY; x.why = Why::PipboyY; }
            else if (k == Kind::Grip && h == 1 && a_n.looksDone) { x.pad = kStart; x.why = Why::LooksDone; }
            else if (k == Kind::Grip && h == 0 && a_n.looksNext) { x.pad = kRT; x.why = Why::LooksNext; }
            // the non-laser trigger presses nothing so the hints show the grips, e.g. the robot workbench's Rotate
            else if (k == Kind::Grip && a_n.gripTriggers) { x.pad = h == 0 ? kLT : kRT; x.why = Why::GripTriggers; }
            else if (k == Kind::Trigger && a_n.gripTriggers && h != a_n.laserHand) { x.pad = 0; x.why = Why::GripTriggers; }
            // only buttons the menu's context has: a conversation has A, B, X and Y only, so the grips stay play's
            if (const std::uint32_t menu = a_n.layout[PlaceOf(i, h)]; x.why == Why::Setting && menu != 0 && (a_n.menuButtons & menu) != 0) {
                x.pad = menu;
                x.why = Why::MenuLayout;
                x.nearHead = false;   // the VATS gate is play's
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
            // the game's workshop bar shows the pad's Y as ATTACH WIRE; no VATS gate, workshop mode has no VATS
            if (k == Kind::Trigger && h == a_n.wireHand) { x.pad = kY; x.via = Via::Pad; x.why = Why::WorkshopWire; x.nearHead = false; }
            // the pad's RB is the workshop's SUPPLY LINE and TAG FOR SEARCH, which bTwoModes left on nothing
            if (i == a_n.rbSlot) { x.pad = kRB; x.via = Via::Pad; x.why = Why::WorkshopSupply; x.nearHead = false; }
            // the press arms the critical in Input.cpp, vats::CritPress
            if (crit) { x.pad = 0; x.via = Via::Ngvr; x.why = Why::VatsCrit; }
            // the pad bit stays: the press sets the trigger's byte and Input.cpp's post-pass clears it
            if (((i == 0 && x.nominal == kRT) || (i == 1 && x.nominal == kLT)) && h == a_n.laserHand && x.pad == x.nominal && x.why != Why::MenuLayout) {
                x.via = Via::Click; x.why = Why::LaserClick;
            }
            // also a click, and Input.cpp keeps it from the pad
            if (k == Kind::Trigger && h == a_n.laserHand && x.why == Why::MenuLayout && (x.pad == kRT || x.pad == kLT)) x.via = Via::Click;
            // read from the hand by Lockpick.cpp, so nothing on the pad
            if (k == Kind::Trigger && h == a_n.lockTurnHand) { x.pad = 0; x.via = Via::Ngvr; x.why = Why::LockTurn; }
            if (a_n.looksNoFace && x.pad == kA) { x.pad = 0; x.via = Via::None; x.why = Why::LooksNoFace; }
            // the game's skip and Activate are the pad's A, so a skip at the last line activated the speaker again
            if (a_n.conversationNoA && (x.pad == kA || (x.via == Via::Action && x.nominal == kA))) { x.pad = 0; x.via = Via::None; x.why = Why::ConversationA; x.nearHead = false; }
        }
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
        // the gun hand's line meets nothing while the off hand picks; Reload.cpp's eject takes that as nothing to activate
        if (a_n.onActivateIdle && !a_n.mouse && a_n.activateSlot >= 0 && a_n.activateSlot < 12 && a_n.hand[a_n.activateSlot] != off) {
            Use& x = u[a_n.activateSlot];
            x.via = Via::None;
            x.pad = 0;
            x.why = Why::OffPicks;
        }
        return u;
    }

    // the off hand's picking button comes first so the prompt on that hand shows its own button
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
    inline int SlotOfKey(const Uses& a_u, int a_vk)
    {
        if (a_vk == 0) return -1;
        for (int i = 0; i < 12; ++i)
            if (a_u[i].via == Via::Key && a_u[i].key == a_vk) return i;
        return -1;
    }
}
