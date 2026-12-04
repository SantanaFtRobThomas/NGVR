// RouteTests.cpp - RouteLogic.h: what each VR control does in each context. The expected values are the hint audit's measured dry
// presses of 19 November (runs aud1 to aud19, the user's INI): HANDOFF "The hint audit".
#include "RouteLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::route;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    constexpr std::uint32_t kLS = 0x0040, kRS = 0x0080;   // kStart is RouteLogic.h's
    enum Slot { RT, LT, RG, LG, RA, RB_, LA, LB_, RS, LS, RM, LM };

    // The user's [Input] map: PrimaryAttack, VATS, Melee, None, Activate, Pipboy, ReadyWeapon, Pause, Sneak, Sprint, None, Pause, as the
    // gameplay map's pad buttons; right-handed, bSendActions, the quick menu on the right stick's click, VATS by the head.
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
    // Play: every control as its action, the quick menu's click NGVR's, VATS held back by the head.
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
    // A pad menu (aud2, aud4, aud6): the pad's buttons, the laser's trigger a click.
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
    // The Pip-Boy (aud2): the left B is the pad's Y.
    {
        Now n = User();
        n.laserHand = 1;
        n.pipboyY = true;
        const auto u = RouteOf(n);
        CHECK(u[LB_].via == Via::Pad && u[LB_].pad == kY && u[LB_].why == Why::PipboyY && u[LB_].nominal == kStart);
        CHECK(SlotOfPad(u, kY) == LB_ && SlotOfPad(u, kStart) == LM);
        // [Input] sPadYControl: a control, so left-handed it goes where its own switch puts it, the right hand here; the B now on the
        // left stays as play maps it.
        Now l = n;
        l.hand[5] = 0;
        l.hand[7] = 1;
        const auto lu = RouteOf(l);
        CHECK(lu[LB_].pad == kY && lu[LB_].why == Why::PipboyY && lu[RB_].why != Why::PipboyY);
        // Another control (a Vive wand's left menu button), or none.
        l = n;
        l.padYSlot = LM;
        CHECK(RouteOf(l)[LM].pad == kY && RouteOf(l)[LB_].why != Why::PipboyY && SlotOfPad(RouteOf(l), kY) == LM);
        l.padYSlot = -1;
        CHECK(SlotOfPad(RouteOf(l), kY) == -1);
    }
    // The mouse mode (aud3, aud16): keys and the click; nothing through the pad.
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
    // Workshop mode, bTriggerAccepts: the pointing hand's trigger is the pad's A; the off hand's upper button the workshop's.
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
        // The laser on a menu over it: not the accept (Input.cpp's laserClicks keeps acceptHand -1), the click.
        n.acceptHand = -1;
        n.laserHand = 1;
        CHECK(RouteOf(n)[RT].via == Via::Click);
    }
    // bTwoModes: General with something pointed at, then Spawn.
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
        CHECK(u[LA].pad == kX && u[LA].why == Why::Setting);   // the off hand's A is its own
        n.twoTrigger = 0;   // Spawn: the off hand's trigger places
        n.twoA = 0;
        u = RouteOf(n);
        CHECK(u[LT].pad == kA && u[RT].via == Via::None && u[RA].via == Via::None);
    }
    // [Workshop] bOffTriggerWires: in General the off hand's trigger is the pad's Y, the game's Attach Wire, not the VATS gate's.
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
        CHECK(u[RT].via == Via::Pad && u[RT].pad == kA && u[RT].why == Why::TwoModes);   // the pointing hand's take-up stays
        CHECK(SlotOfPad(u, kY) == LT);   // the hint's ATTACH WIRE finds the trigger
        CHECK(std::string_view(kWhyNames[static_cast<int>(Why::WorkshopWire)]) == "bOffTriggerWires");
        n.wireHand = -1;   // the setting off: nothing
        u = RouteOf(n);
        CHECK(u[LT].via == Via::None && SlotOfPad(u, kY) < 0);
    }
    // [Workshop] sSupplyLineControl: an off hand's control is the pad's RB, the workshop's Supply Line and Tag for Search.
    {
        Now n = User();
        n.twoModes = true;
        n.pointing = 1;
        n.twoTrigger = 1;
        n.twoA = kX;
        n.offBack = true;
        n.rbSlot = LA;   // lower: the off hand's lower button
        auto u = RouteOf(n);
        CHECK(u[LA].via == Via::Pad && u[LA].pad == kRB && u[LA].why == Why::WorkshopSupply);
        CHECK(SlotOfPad(u, kRB) == LA);   // the hint finds it (the grips are the modes')
        CHECK(SlotOfPad(u, kX) == RA);    // SCRAP stays the pointing hand's A
        CHECK(std::string_view(kWhyNames[static_cast<int>(Why::WorkshopSupply)]) == "sSupplyLineControl");
        n.rbSlot = 9;    // click: the off hand's stick click
        u = RouteOf(n);
        CHECK(u[9].pad == kRB && u[9].why == Why::WorkshopSupply && u[LA].pad == kX && SlotOfPad(u, kRB) == 9);
        CHECK(u[8].why == Why::QuickMenu);   // the quick menu keeps the other click
        n.rbSlot = -1;   // none
        u = RouteOf(n);
        CHECK(SlotOfPad(u, kRB) < 0);
    }
    // Power armor, in play: the off hand's lower button is Activate's, as an action.
    {
        Now n = InPlay();
        n.armorExit = true;
        auto u = RouteOf(n);
        CHECK(u[LA].via == Via::Action && u[LA].pad == kA && u[LA].why == Why::ArmorExit && u[LA].nominal == kX);
        CHECK(u[RA].via == Via::Action && u[RA].why == Why::Setting);
        n.activateSlot = -1;   // nothing set to Activate: the pad's A
        u = RouteOf(n);
        CHECK(u[LA].via == Via::Pad && u[LA].pad == kA);
        n.activateSlot = LA;   // the off hand's own button set to Activate
        u = RouteOf(n);
        CHECK(u[LA].via == Via::Action && u[LA].pad == kX && u[LA].why == Why::ArmorExit);
    }
    // [Activate] bEitherHand: the off hand's line has the pick, so its lower button is Activate's, as in power armor.
    {
        Now n = InPlay();
        n.offPicks = true;
        auto u = RouteOf(n);
        CHECK(u[LA].via == Via::Action && u[LA].pad == kA && u[LA].why == Why::OffPicks && u[LA].nominal == kX);
        CHECK(u[RA].why == Why::Setting);
        CHECK(SlotOfPad(u, kA) == LA);   // the prompt on the off hand shows its X, not the right A
        n.onActivateIdle = true;   // and the gun hand's Activate presses nothing
        u = RouteOf(n);
        CHECK(u[RA].via == Via::None && u[RA].why == Why::OffPicks && u[LA].pad == kA && SlotOfPad(u, kA) == LA);
        n.onActivateIdle = false;
        n.offPicks = false;
        CHECK(SlotOfPad(RouteOf(n), kA) == RA);
        u = RouteOf(n);
        CHECK(u[LA].why == Why::Setting);
        n.offPicks = true;
        n.mouse = true;   // not in the mouse mode's menus
        u = RouteOf(n);
        CHECK(u[LA].why != Why::OffPicks);
    }
    // Left-handed: the laser's click follows the hand the trigger is on, not the slot.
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
    // [Input] bMenuLayout, with the contexts' pad buttons as the game's maps have them (aud1's log): 1 BasicMenuNav the d-pad, A and
    // B; 2 ThumbNav the sticks only; 3 the VirtualController LT, RT, Back, the stick clicks, LB, RB, X and Y; 15 a conversation A, B,
    // X and Y; 0 play everything (not a menu's).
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
        // The Pip-Boy: every control its own button; the left trigger LT, not VATS's gated LB; the laser's trigger clicks.
        n.menuButtons = MenuButtons(pads, pipboy, 4);
        auto u = RouteOf(n);
        CHECK(u[LT].via == Via::Pad && u[LT].pad == kLT && !u[LT].nearHead && u[LT].why == Why::MenuLayout);
        CHECK(u[LG].via == Via::Pad && u[LG].pad == kLB && u[RG].pad == kRB);
        CHECK(u[LB_].pad == kY && u[LA].pad == kX && u[RA].pad == kA && u[RB_].pad == kB);
        CHECK(u[RT].via == Via::Click && u[RT].why == Why::MenuLayout);
        CHECK(u[RS].via == Via::Ngvr);   // the quick menu's click stays
        CHECK(u[LM].via == Via::Pad && u[LM].pad == kStart && u[LM].why == Why::Setting);   // no menu context there has Start: as play has it
        CHECK(SlotOfPad(u, kY) == LB_ && SlotOfPad(u, kLB) == LG);
        // A conversation: A, B, X and Y the layout's; the grips and the left trigger as play has them.
        n.menuButtons = MenuButtons(pads, talk, 2);
        u = RouteOf(n);
        CHECK(u[LB_].pad == kY && u[LB_].why == Why::MenuLayout);
        CHECK(u[LG].via == Via::None && u[LT].pad == kLB && u[LT].nearHead && u[LT].why == Why::Setting);
        // Play: none of it.
        n.menuButtons = 0;
        CHECK(RouteOf(n)[LB_].pad == kStart && RouteOf(n)[LB_].why == Why::Setting);
        // Left-handed, the A buttons switched: control 4 on the left hand is in the left A's place, so X.
        n.menuButtons = MenuButtons(pads, pipboy, 4);
        n.hand[RA] = 0;
        n.hand[LA] = 1;
        u = RouteOf(n);
        CHECK(u[RA].pad == kX && u[LA].pad == kA);
        CHECK(PlaceOf(RA, 0) == LA && PlaceOf(RA, 1) == RA && PlaceOf(LG, 1) == RG);
        // What the menu takes from NGVR's own uses: in the Pip-Boy every right button (its Back too), the left menu button not (Start
        // isn't its); in a conversation the A and B buttons only; in play nothing.
        CHECK(MenuTakes(n.layout, MenuButtons(pads, pipboy, 4), 1) == (8u | 4u | 1u | 2u | 16u | 32u));
        CHECK(MenuTakes(n.layout, MenuButtons(pads, pipboy, 4), 0) == (8u | 4u | 1u | 2u | 16u));
        CHECK(MenuTakes(n.layout, MenuButtons(pads, talk, 2), 0) == (1u | 2u));
        CHECK(MenuTakes(n.layout, 0, 1) == 0);
    }
    // bMenuLayout in the mouse mode: the perk chart's keys (lse3on, the game's maps): the grips its ranks' Ctrl and Alt, the right A
    // Accept's Enter, the right menu button Select's V; a place with no key keeps [Laser]'s; the laser's trigger clicks; the stick
    // clicks send none, the quick menu's is NGVR's.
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
    // [Workshop] bNudgeBLeaves: in nudge mode the on hand's B is NGVR's (nudge mode off), the off hand's as before.
    {
        Now n = User();
        n.nudgeLeaveHand = 1;
        const auto u = RouteOf(n);
        CHECK(u[RB_].via == Via::Ngvr && u[RB_].pad == 0 && u[RB_].why == Why::NudgeLeave);
        CHECK(u[LB_].why == Why::Setting && u[LB_].pad == kStart);
    }
    // [VATS] bFireCrit: with the meter full in VATS both lower buttons are NGVR's, the critical; the upper ones as before.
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
    // [VATS] sCritHand=off (the default): only the off hand's X arms it; the gun hand's A is its own, as with the meter not full.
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
    // [Lockpick] bVR: the lock's hand's trigger turns the lock, nothing on the pad; the other trigger as before.
    {
        Now n = User();
        n.lockTurnHand = 1;
        const auto u = RouteOf(n);
        CHECK(u[RT].via == Via::Ngvr && u[RT].pad == 0 && u[RT].why == Why::LockTurn);
        CHECK(u[LT].why != Why::LockTurn && u[LT].pad == kLB);
        CHECK(SlotOfPad(u, kRT) == -1);
        n.mouse = true;   // the mouse mode too: no click
        CHECK(RouteOf(n)[RT].via == Via::Ngvr && RouteOf(n)[RT].why == Why::LockTurn);
    }
    // [Looks] bDoneOnRightGrip: the right grip is the pad's Start, Done; the left grip as before. In the mouse mode, Enter.
    {
        Now n = User();
        n.looksDone = true;
        const auto u = RouteOf(n);
        CHECK(u[RG].via == Via::Pad && u[RG].pad == kStart && u[RG].why == Why::LooksDone);
        CHECK(u[LG].why != Why::LooksDone);
        n.mouse = true;
        CHECK(RouteOf(n)[RG].via == Via::Key && RouteOf(n)[RG].key == kEnterKey && RouteOf(n)[RG].why == Why::LooksDone);
        n.mouse = false;
        n.layout[PlaceOf(RG, 1)] = kRB;   // bMenuLayout: the grip's own RB in a menu doesn't win over Done
        n.menuButtons = kRB | kStart;
        CHECK(RouteOf(n)[RG].pad == kStart && RouteOf(n)[RG].why == Why::LooksDone);
    }
    // [Looks] bNoFaceScreen: on the looks menu's first screen nothing presses the pad's A; the rest as before.
    {
        Now n = User();
        n.looksNoFace = true;
        const auto u = RouteOf(n);
        CHECK(u[RA].pad == 0 && u[RA].via == Via::None && u[RA].why == Why::LooksNoFace);
        CHECK(u[LA].pad == kX && u[RB_].pad == kB);
        CHECK(SlotOfPad(u, kA) == -1);
    }
    // [Looks] bNextOnLeftGrip: the left grip is the pad's RT, the right grip still Done; not in the mouse mode.
    {
        Now n = User();
        n.looksNext = true;
        n.looksDone = true;
        n.laserHand = 1;   // the right trigger is the laser's click there
        const auto u = RouteOf(n);
        CHECK(u[LG].via == Via::Pad && u[LG].pad == kRT && u[LG].why == Why::LooksNext);
        CHECK(u[RG].pad == kStart && u[RG].why == Why::LooksDone);
        CHECK(u[RT].via == Via::Click);
        CHECK(SlotOfPad(u, kRT) == LG);   // the hint's RT shows the left grip
        n.layout[PlaceOf(LG, 0)] = kLB;   // bMenuLayout: the grip's own LB in a menu doesn't win over it
        n.menuButtons = kLB | kRT;
        CHECK(RouteOf(n)[LG].pad == kRT && RouteOf(n)[LG].why == Why::LooksNext);
        n.mouse = true;
        CHECK(RouteOf(n)[LG].why != Why::LooksNext);
    }
    // [Input] sGripTriggerMenus: the grips are LT and RT, the laser's trigger still clicks, the other trigger presses nothing, and the
    // hints' LT and RT show the grips; on either hand alike, and not over the menu layout's LB and RB.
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
        n.laserHand = 0;   // left-handed: the left trigger's the click, the right one off
        const auto v = RouteOf(n);
        CHECK(v[LT].via == Via::Click && v[RT].via == Via::None && SlotOfPad(v, kRT) == RG && SlotOfPad(v, kLT) == LG);
    }
    // [Input] sTriggerPadMenus: a video (PlayBinkMenu, its context's map has Start alone) takes the pad's Y from either trigger, and the
    // hint's Y shows the right trigger; the credits take B. The rest are as the menu has them. A laser hand doesn't make it a click.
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
        n.triggerPad = 0;   // none up: the right trigger is the laser's click again
        CHECK(RouteOf(n)[RT].why != Why::TriggerPad && RouteOf(n)[LT].why != Why::TriggerPad);
    }
    std::printf("RouteTests: all passed\n");
    return 0;
}
