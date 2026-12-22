// expected values are the hint audit's measured presses of 19 November (aud1 to aud19): HANDOFF "The hint audit"
#include "RouteLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::route;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    constexpr std::uint32_t kLS = 0x0040, kRS = 0x0080;   // kStart is RouteLogic.h's
    enum Slot { RT, LT, RG, LG, RA, RB_, LA, LB_, RS, LS, RM, LM };

    // the user's [Input] map, as the gameplay map's pad buttons
    Now User()
    {
        Now n;
        n.pad = { kRT, kLB, kRB, 0, kA, kB, kX, kStart, kRS, kLS, 0, kStart };
        n.hand = { 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };
        n.nearHead[LT] = true;
        n.keys = { 0x45 /* E */, 0x09 /* Tab */, 0x52 /* R */, 0x54 /* T */, 0, 0x1B /* Esc */ };
        n.gunHand = 1;
        n.quickHand = 1;
        n.activateSlot = RA;
        return n;
    }
    Now InPlay()
    {
        Now n = User();
        for (int i = 0; i < 12; ++i) n.takes[i] = n.pad[i] != 0;
        return n;
    }
}

int main()
{
    {
        const auto u = RouteOf(InPlay());
        CHECK(u[RT].via == Via::Action && u[RT].pad == kRT);
        CHECK(u[LT].via == Via::Action && u[LT].pad == kLB && u[LT].nearHead);
        CHECK(u[LG].via == Via::None);
        CHECK(u[RS].via == Via::Ngvr && u[RS].pad == 0 && u[RS].why == Why::QuickMenu);
        CHECK(u[LS].via == Via::Action && u[LS].pad == kLS);
        CHECK(SlotOfPad(u, kA) == RA && SlotOfPad(u, kX) == LA && SlotOfPad(u, kRS) == -1);
        CHECK(SlotOfPad(u, kLB) == LT);   // only the gated one presses it
    }
    // a pad menu, as aud2, aud4 and aud6 measured it
    {
        Now n = User();
        n.laserHand = 1;
        const auto u = RouteOf(n);
        CHECK(u[RT].via == Via::Click && u[RT].pad == kRT && u[RT].nominal == kRT);
        CHECK(u[LT].via == Via::Pad && u[LT].pad == kLB && u[LT].nearHead);
        CHECK(u[RG].via == Via::Pad && u[RG].pad == kRB);
        CHECK(u[RA].pad == kA && u[LA].pad == kX && u[RB_].pad == kB && u[LB_].pad == kStart && u[LM].pad == kStart);
        CHECK(u[LS].via == Via::Pad && u[LS].pad == kLS);
        CHECK(SlotOfPad(u, kY) == -1);   // the conversation's Y (aud9): nothing presses it
        CHECK(SlotOfPad(u, kRT) == -1);
    }
    // the Pip-Boy, as aud2 measured it
    {
        Now n = User();
        n.laserHand = 1;
        n.pipboyY = true;
        const auto u = RouteOf(n);
        CHECK(u[LB_].via == Via::Pad && u[LB_].pad == kY && u[LB_].why == Why::PipboyY && u[LB_].nominal == kStart);
        CHECK(SlotOfPad(u, kY) == LB_ && SlotOfPad(u, kStart) == LM);
        Now l = n;
        l.hand[5] = 0;
        l.hand[7] = 1;
        const auto lu = RouteOf(l);
        CHECK(lu[LB_].pad == kY && lu[LB_].why == Why::PipboyY && lu[RB_].why != Why::PipboyY);
        l = n;
        l.padYSlot = LM;
        CHECK(RouteOf(l)[LM].pad == kY && RouteOf(l)[LB_].why != Why::PipboyY && SlotOfPad(RouteOf(l), kY) == LM);
        l.padYSlot = -1;
        CHECK(SlotOfPad(RouteOf(l), kY) == -1);
    }
    // the mouse mode, as aud3 and aud16 measured it
    {
        Now n = User();
        n.mouse = true;
        n.laserHand = 1;
        const auto u = RouteOf(n);
        CHECK(u[RA].via == Via::Key && u[RA].key == 0x45 && u[RA].pad == 0);
        CHECK(u[RB_].key == 0x09 && u[LA].key == 0x52 && u[LB_].key == 0x54 && u[LM].key == 0x1B);
        CHECK(u[RM].via == Via::None);
        CHECK(u[RT].via == Via::Click && u[LT].via == Via::None);
        CHECK(u[RS].via == Via::Ngvr);
        CHECK(SlotOfKey(u, 0x52) == LA && SlotOfKey(u, 0x0D) == -1);   // the perk chart's Enter: nothing sends it
        CHECK(SlotOfPad(u, kA) == -1);
    }
    {
        Now n = User();
        n.acceptHand = 1;
        n.pointing = 1;
        n.offBack = true;
        const auto u = RouteOf(n);
        CHECK(u[RT].via == Via::Pad && u[RT].pad == kA && u[RT].why == Why::WorkshopAccept);
        CHECK(u[LB_].via == Via::Ngvr && u[LB_].pad == 0 && u[LB_].why == Why::WorkshopBack);
        n.offBackPutsBack = true;
        CHECK(RouteOf(n)[LB_].via == Via::Pad && RouteOf(n)[LB_].pad == kB);
        // a menu over the workshop: Input.cpp's laserClicks keeps acceptHand -1 there
        n.acceptHand = -1;
        n.laserHand = 1;
        CHECK(RouteOf(n)[RT].via == Via::Click);
    }
    {
        Now n = User();
        n.twoModes = true;
        n.pointing = 1;
        n.twoTrigger = 1;
        n.twoA = kX;
        n.offBack = true;
        auto u = RouteOf(n);
        CHECK(u[RT].via == Via::Pad && u[RT].pad == kA && u[RT].why == Why::TwoModes);
        CHECK(u[LT].via == Via::None && u[LT].pad == 0);
        CHECK(u[RG].via == Via::Ngvr && u[LG].via == Via::Ngvr);
        CHECK(u[RA].via == Via::Pad && u[RA].pad == kX);
        CHECK(u[LA].pad == kX && u[LA].why == Why::Setting);
        n.twoTrigger = 0;   // in Spawn the off hand's trigger places
        n.twoA = 0;
        u = RouteOf(n);
        CHECK(u[LT].pad == kA && u[RT].via == Via::None && u[RA].via == Via::None);
    }
    {
        Now n = User();
        n.twoModes = true;
        n.pointing = 1;
        n.twoTrigger = 1;
        n.twoA = kX;
        n.offBack = true;
        n.wireHand = 0;
        auto u = RouteOf(n);
        CHECK(u[LT].via == Via::Pad && u[LT].pad == kY && u[LT].why == Why::WorkshopWire && !u[LT].nearHead);
        CHECK(u[RT].via == Via::Pad && u[RT].pad == kA && u[RT].why == Why::TwoModes);
        CHECK(SlotOfPad(u, kY) == LT);
        CHECK(std::string_view(kWhyNames[static_cast<int>(Why::WorkshopWire)]) == "bOffTriggerWires");
        n.wireHand = -1;
        u = RouteOf(n);
        CHECK(u[LT].via == Via::None && SlotOfPad(u, kY) < 0);
    }
    {
        Now n = User();
        n.twoModes = true;
        n.pointing = 1;
        n.twoTrigger = 1;
        n.twoA = kX;
        n.offBack = true;
        n.rbSlot = LA;
        auto u = RouteOf(n);
        CHECK(u[LA].via == Via::Pad && u[LA].pad == kRB && u[LA].why == Why::WorkshopSupply);
        CHECK(SlotOfPad(u, kRB) == LA);
        CHECK(SlotOfPad(u, kX) == RA);
        CHECK(std::string_view(kWhyNames[static_cast<int>(Why::WorkshopSupply)]) == "sSupplyLineControl");
        n.rbSlot = 9;
        u = RouteOf(n);
        CHECK(u[9].pad == kRB && u[9].why == Why::WorkshopSupply && u[LA].pad == kX && SlotOfPad(u, kRB) == 9);
        CHECK(u[8].why == Why::QuickMenu);
        n.rbSlot = -1;
        u = RouteOf(n);
        CHECK(SlotOfPad(u, kRB) < 0);
    }
    {
        Now n = InPlay();
        n.armorExit = true;
        auto u = RouteOf(n);
        CHECK(u[LA].via == Via::Action && u[LA].pad == kA && u[LA].why == Why::ArmorExit && u[LA].nominal == kX);
        CHECK(u[RA].via == Via::Action && u[RA].why == Why::Setting);
        n.activateSlot = -1;
        u = RouteOf(n);
        CHECK(u[LA].via == Via::Pad && u[LA].pad == kA);
        n.activateSlot = LA;
        u = RouteOf(n);
        CHECK(u[LA].via == Via::Action && u[LA].pad == kX && u[LA].why == Why::ArmorExit);
    }
    {
        Now n = InPlay();
        n.offPicks = true;
        auto u = RouteOf(n);
        CHECK(u[LA].via == Via::Action && u[LA].pad == kA && u[LA].why == Why::OffPicks && u[LA].nominal == kX);
        CHECK(u[RA].why == Why::Setting);
        CHECK(SlotOfPad(u, kA) == LA);   // the prompt on the off hand shows its X, not the right A
        n.onActivateIdle = true;
        u = RouteOf(n);
        CHECK(u[RA].via == Via::None && u[RA].why == Why::OffPicks && u[LA].pad == kA && SlotOfPad(u, kA) == LA);
        n.onActivateIdle = false;
        n.offPicks = false;
        CHECK(SlotOfPad(RouteOf(n), kA) == RA);
        u = RouteOf(n);
        CHECK(u[LA].why == Why::Setting);
        n.offPicks = true;
        n.mouse = true;
        u = RouteOf(n);
        CHECK(u[LA].why != Why::OffPicks);
    }
    {
        Now n = User();
        n.hand[RT] = 0;
        n.hand[LT] = 1;
        n.laserHand = 0;
        const auto u = RouteOf(n);
        CHECK(u[RT].via == Via::Click && u[LT].via == Via::Pad);
        n.laserHand = 1;   // control 1 is the pad's LB, not LT: Input.cpp clears no trigger for it
        CHECK(RouteOf(n)[LT].via == Via::Pad && RouteOf(n)[RT].via == Via::Pad);
    }
    // contexts' pad buttons as the game's maps have them (aud1's log): 1 BasicMenuNav, 2 ThumbNav, 3 VirtualController, 15 conversation
    {
        ContextPads pads{};
        pads[0] = 0xFFFFFFFF;
        pads[1] = 0x1 | 0x2 | 0x4 | 0x8 | kA | kB;
        pads[3] = kLT | kRT | 0x20 | kLS | kRS | kLB | kRB | kX | kY;
        pads[15] = kA | kB | kX | kY;
        const int pipboy[]{ 0, 1, 2, 3 }, talk[]{ 0, 15 }, play[]{ 0 };
        CHECK(MenuButtons(pads, play, 1) == 0);
        CHECK(MenuButtons(pads, talk, 2) == (kA | kB | kX | kY));
        Now n = User();
        n.laserHand = 1;
        n.layout = { kRT, kLT, kRB, kLB, kA, kB, kX, kY, kRS, kLS, 0x20, kStart };
        n.menuButtons = MenuButtons(pads, pipboy, 4);
        auto u = RouteOf(n);
        CHECK(u[LT].via == Via::Pad && u[LT].pad == kLT && !u[LT].nearHead && u[LT].why == Why::MenuLayout);
        CHECK(u[LG].via == Via::Pad && u[LG].pad == kLB && u[RG].pad == kRB);
        CHECK(u[LB_].pad == kY && u[LA].pad == kX && u[RA].pad == kA && u[RB_].pad == kB);
        CHECK(u[RT].via == Via::Click && u[RT].why == Why::MenuLayout);
        CHECK(u[RS].via == Via::Ngvr);
        CHECK(u[LM].via == Via::Pad && u[LM].pad == kStart && u[LM].why == Why::Setting);   // no menu context there has Start: as play has it
        CHECK(SlotOfPad(u, kY) == LB_ && SlotOfPad(u, kLB) == LG);
        n.menuButtons = MenuButtons(pads, talk, 2);
        u = RouteOf(n);
        CHECK(u[LB_].pad == kY && u[LB_].why == Why::MenuLayout);
        CHECK(u[LG].via == Via::None && u[LT].pad == kLB && u[LT].nearHead && u[LT].why == Why::Setting);
        n.menuButtons = 0;
        CHECK(RouteOf(n)[LB_].pad == kStart && RouteOf(n)[LB_].why == Why::Setting);
        // control 4 on the left hand takes the left A's place, so X
        n.menuButtons = MenuButtons(pads, pipboy, 4);
        n.hand[RA] = 0;
        n.hand[LA] = 1;
        u = RouteOf(n);
        CHECK(u[RA].pad == kX && u[LA].pad == kA);
        CHECK(PlaceOf(RA, 0) == LA && PlaceOf(RA, 1) == RA && PlaceOf(LG, 1) == RG);
        // the Pip-Boy takes the right menu button (its Back) but not the left: Start isn't its
        CHECK(MenuTakes(n.layout, MenuButtons(pads, pipboy, 4), 1) == (8u | 4u | 1u | 2u | 16u | 32u));
        CHECK(MenuTakes(n.layout, MenuButtons(pads, pipboy, 4), 0) == (8u | 4u | 1u | 2u | 16u));
        CHECK(MenuTakes(n.layout, MenuButtons(pads, talk, 2), 0) == (1u | 2u));
        CHECK(MenuTakes(n.layout, 0, 1) == 0);
    }
    // the perk chart's keys from the game's maps (lse3on): Alt and Ctrl for ranks, Enter Accept, V Select
    {
        Now n = User();
        n.mouse = true;
        n.laserHand = 1;
        n.menuKeys = { 0, 0, 0x12, 0x11, 0x0D, 0x09, 0x52, 0x54, 0x58, 0x5A, 0x56, 0 };
        const auto u = RouteOf(n);
        CHECK(u[RG].via == Via::Key && u[RG].key == 0x12 && u[RG].why == Why::MenuLayout);
        CHECK(u[LG].key == 0x11 && u[RA].key == 0x0D && u[RM].via == Via::Key && u[RM].key == 0x56);
        CHECK(u[LM].key == 0x1B && u[LM].why == Why::MouseKey);
        CHECK(u[RT].via == Via::Click && u[LT].via == Via::None);
        CHECK(u[LS].via == Via::None && u[RS].via == Via::Ngvr);
        CHECK(SlotOfKey(u, 0x11) == LG && SlotOfKey(u, 0x0D) == RA);
    }
    {
        Now n = User();
        n.nudgeLeaveHand = 1;
        const auto u = RouteOf(n);
        CHECK(u[RB_].via == Via::Ngvr && u[RB_].pad == 0 && u[RB_].why == Why::NudgeLeave);
        CHECK(u[LB_].why == Why::Setting && u[LB_].pad == kStart);
    }
    {
        Now n = User();
        n.vatsCrit = true;
        n.vatsCritHands = 3;   // sCritHand=both
        const auto u = RouteOf(n);
        CHECK(u[RA].via == Via::Ngvr && u[RA].pad == 0 && u[RA].why == Why::VatsCrit);
        CHECK(u[LA].via == Via::Ngvr && u[LA].why == Why::VatsCrit);
        CHECK(u[RB_].why == Why::Setting);
        n.mouse = true;
        CHECK(RouteOf(n)[LA].why == Why::VatsCrit);
    }
    // sCritHand=off, the default: only the off hand's X arms it
    {
        Now n = User();
        n.vatsCrit = true;
        n.vatsCritHands = 2;
        const auto u = RouteOf(n);
        CHECK(u[LA].via == Via::Ngvr && u[LA].why == Why::VatsCrit);
        CHECK(u[RA].why != Why::VatsCrit && u[RA].pad == RouteOf(User())[RA].pad);
        n.gunHand = 0;   // left-handed: the off hand is the right, its A
        n.hand = User().hand;
        const auto l = RouteOf(n);
        CHECK(l[RA].why == Why::VatsCrit && l[LA].why != Why::VatsCrit);
        n = User();
        n.vatsCrit = true;
        n.vatsCritHands = 1;   // sCritHand=on
        CHECK(RouteOf(n)[RA].why == Why::VatsCrit && RouteOf(n)[LA].why != Why::VatsCrit);
    }
    {
        Now n = User();
        n.lockTurnHand = 1;
        const auto u = RouteOf(n);
        CHECK(u[RT].via == Via::Ngvr && u[RT].pad == 0 && u[RT].why == Why::LockTurn);
        CHECK(u[LT].why != Why::LockTurn && u[LT].pad == kLB);
        CHECK(SlotOfPad(u, kRT) == -1);
        n.mouse = true;
        CHECK(RouteOf(n)[RT].via == Via::Ngvr && RouteOf(n)[RT].why == Why::LockTurn);
    }
    {
        Now n = User();
        n.looksDone = true;
        const auto u = RouteOf(n);
        CHECK(u[RG].via == Via::Pad && u[RG].pad == kStart && u[RG].why == Why::LooksDone);
        CHECK(u[LG].why != Why::LooksDone);
        n.mouse = true;
        CHECK(RouteOf(n)[RG].via == Via::Key && RouteOf(n)[RG].key == kEnterKey && RouteOf(n)[RG].why == Why::LooksDone);
        n.mouse = false;
        n.layout[PlaceOf(RG, 1)] = kRB;
        n.menuButtons = kRB | kStart;
        CHECK(RouteOf(n)[RG].pad == kStart && RouteOf(n)[RG].why == Why::LooksDone);
    }
    {
        Now n = User();
        n.looksNoFace = true;
        const auto u = RouteOf(n);
        CHECK(u[RA].pad == 0 && u[RA].via == Via::None && u[RA].why == Why::LooksNoFace);
        CHECK(WheelTakesA(true, false, true));
        CHECK(!WheelTakesA(true, false, false) && !WheelTakesA(true, true, true) && !WheelTakesA(false, false, true));
        CHECK(u[LA].pad == kX && u[RB_].pad == kB);
        CHECK(SlotOfPad(u, kA) == -1);
    }
    {
        Now n = User();
        n.looksNext = true;
        n.looksDone = true;
        n.laserHand = 1;
        const auto u = RouteOf(n);
        CHECK(u[LG].via == Via::Pad && u[LG].pad == kRT && u[LG].why == Why::LooksNext);
        CHECK(u[RG].pad == kStart && u[RG].why == Why::LooksDone);
        CHECK(u[RT].via == Via::Click);
        CHECK(SlotOfPad(u, kRT) == LG);
        n.layout[PlaceOf(LG, 0)] = kLB;
        n.menuButtons = kLB | kRT;
        CHECK(RouteOf(n)[LG].pad == kRT && RouteOf(n)[LG].why == Why::LooksNext);
        n.mouse = true;
        CHECK(RouteOf(n)[LG].why != Why::LooksNext);
    }
    {
        Now n = User();
        n.gripTriggers = true;
        n.laserHand = 1;
        n.layout[PlaceOf(LG, 0)] = kLB;
        n.layout[PlaceOf(RG, 1)] = kRB;
        n.layout[PlaceOf(LT, 0)] = kLT;
        n.menuButtons = kLB | kRB | kLT | kRT;
        const auto u = RouteOf(n);
        CHECK(u[LG].via == Via::Pad && u[LG].pad == kLT && u[LG].why == Why::GripTriggers);
        CHECK(u[RG].via == Via::Pad && u[RG].pad == kRT && u[RG].why == Why::GripTriggers);
        CHECK(u[RT].via == Via::Click);
        CHECK(u[LT].via == Via::None && u[LT].pad == 0 && u[LT].why == Why::GripTriggers);
        CHECK(SlotOfPad(u, kLT) == LG && SlotOfPad(u, kRT) == RG);
        n.laserHand = 0;
        const auto v = RouteOf(n);
        CHECK(v[LT].via == Via::Click && v[RT].via == Via::None && SlotOfPad(v, kRT) == RG && SlotOfPad(v, kLT) == LG);
    }
    // context 30 is PlayBinkMenu's, whose map has Start alone
    {
        Now n = User();
        n.context = 30;
        n.layout[PlaceOf(LM, 0)] = kStart;
        n.layout[PlaceOf(RT, 1)] = kRT;
        n.menuButtons = kStart;
        n.triggerPad = kY;
        const auto u = RouteOf(n);
        CHECK(u[RT].via == Via::Pad && u[RT].pad == kY && u[RT].why == Why::TriggerPad);
        CHECK(u[LT].via == Via::Pad && u[LT].pad == kY && u[LT].why == Why::TriggerPad && !u[LT].nearHead);
        CHECK(SlotOfPad(u, kY) == RT);
        CHECK(u[LM].pad == kStart && u[LM].why == Why::MenuLayout);
        n.laserHand = 1;
        CHECK(RouteOf(n)[RT].via == Via::Pad && RouteOf(n)[RT].pad == kY);
        n.triggerPad = kB;
        const auto c = RouteOf(n);
        CHECK(c[RT].pad == kB && c[LT].pad == kB && SlotOfPad(c, kB) == RT);
        n.triggerPad = 0;
        CHECK(RouteOf(n)[RT].why != Why::TriggerPad && RouteOf(n)[LT].why != Why::TriggerPad);
    }
    std::printf("RouteTests: all passed\n");
    return 0;
}
