// WorkshopTests.cpp - [Workshop]'s pure logic (WorkshopLogic.h).
#include "WorkshopLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::workshop;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {   // The names follow PlacementStatusValue's order.
        CHECK(StatusName(1) == "Valid");
        CHECK(StatusName(3) == "Intersecting");
        CHECK(StatusName(7) == "OutsideBuildArea");
        CHECK(StatusName(12) == "RadiusOverlap");
        CHECK(StatusName(13) == "Timer");
        CHECK(StatusName(14) == "unknown");
        CHECK(StatusName(-1) == "unknown");
    }
    {   // The list: case and spaces don't matter; what can't be let through is set aside.
        std::vector<std::string> ignored;
        const auto mask = ReasonsOf(" floating, Intersecting ,MUSTSNAP,,Timer,Valid,SplineTooLong,Wobbly", &ignored);
        CHECK(mask == ((1u << 2) | (1u << 3) | (1u << 11)));
        CHECK(ignored.size() == 4);
        CHECK(ignored[0] == "Timer" && ignored[1] == "Valid" && ignored[2] == "SplineTooLong" && ignored[3] == "Wobbly");
        CHECK(ReasonsOf("") == 0);
        CHECK(ReasonsOf("Floating,Intersecting,Unsupported,MustSnap,RadiusOverlap") == ((1u << 2) | (1u << 3) | (1u << 10) | (1u << 11) | (1u << 12)));
        CHECK(ReasonsOf("OutsideBuildArea,TerrainOnly,Water") == ((1u << 7) | (1u << 4) | (1u << 5)));
        CHECK(ReasonsOf("Floating,Floating") == (1u << 2));
    }
    {   // The solver's status at the end of its frame.
        const auto mask = ReasonsOf("Floating,Intersecting,Unsupported,MustSnap,RadiusOverlap");
        CHECK(StatusAfterSolver(3, true, mask) == kValid);
        CHECK(StatusAfterSolver(3, false, mask) == 3);
        CHECK(StatusAfterSolver(7, true, mask) == 7);       // outside the build area isn't in this list
        CHECK(StatusAfterSolver(13, true, ~0u) == 13);      // the timer never
        CHECK(StatusAfterSolver(6, true, ~0u) == 6);        // nor wires
        CHECK(StatusAfterSolver(0, true, ~0u) == 0);
        CHECK(StatusAfterSolver(1, true, mask) == 1);
        CHECK(StatusAfterSolver(-1, true, ~0u) == -1);
        CHECK(StatusAfterSolver(40, true, ~0u) == 40);
    }
    {   // PlaceCurrentReference's test: its own write first, then the solver's reason.
        CHECK(TestRefusal(1, 7, 3) == 7);       // it found the spot outside the build area
        CHECK(TestRefusal(1, 1, 3) == 3);       // the solver's intersecting
        CHECK(TestRefusal(1, 1, 2) == 2);       // the solver's floating
        CHECK(TestRefusal(1, 1, 1) == -1);      // the solver had it valid: no reason to let through
        CHECK(TestRefusal(1, 1, 0) == -1);
        CHECK(TestRefusal(1, 5, 1) == 5);
    }
    {   // One call of the game's rotate or push and pull, for a speed a second.
        const auto r = StepFor(1.0f, 90.0f, 0.01f, 5.0f, 1.0f);   // 0.9 degrees this frame, of the game's 5 a call
        CHECK(r.positive && std::fabs(r.amount - 0.18f) < 1e-5f);
        const auto l = StepFor(-0.5f, 90.0f, 0.01f, 5.0f, 1.0f);
        CHECK(!l.positive && std::fabs(l.amount - 0.09f) < 1e-5f);
        CHECK(StepFor(1.0f, 9000.0f, 0.01f, 5.0f, 1.0f).amount == 1.0f);   // the game's cap: 5 degrees a call at most
        CHECK(std::fabs(StepFor(1.0f, 200.0f, 0.02f, 10.0f, 0).amount - 0.4f) < 1e-5f);   // 4 units, no cap
        CHECK(StepFor(0, 90.0f, 0.01f, 5.0f, 1.0f).amount == 0);
        CHECK(StepFor(1.0f, 0, 0.01f, 5.0f, 1.0f).amount == 0);
        CHECK(StepFor(1.0f, 90.0f, 0, 5.0f, 1.0f).amount == 0);
        CHECK(StepFor(1.0f, 90.0f, 0.01f, 0, 1.0f).amount == 0);
        CHECK(TurnSpeed(false, 90, 15) == 90 && TurnSpeed(true, 90, 15) == 15 && TurnSpeed(false, 0, 15) == 0);
    }
    {   // The longer axis wins with push and pull; without it the stick's x always turns.
        CHECK(SplitStick(0.6f, 0.4f, true).turn == 0.6f && SplitStick(0.6f, 0.4f, true).push == 0);
        CHECK(SplitStick(0.3f, -0.8f, true).turn == 0 && SplitStick(0.3f, -0.8f, true).push == -0.8f);
        CHECK(SplitStick(0.3f, -0.8f, false).turn == 0.3f && SplitStick(0.3f, -0.8f, false).push == 0);
        CHECK(SplitStick(0.5f, 0.5f, true).turn == 0.5f);   // a tie turns
    }
    {   // Kept from the d-pad while it works what's held, and till it's back in the middle.
        bool kept = false;
        CHECK(StepStickKept(kept, true, 0.9f, 0, 0.25f) && kept);
        CHECK(StepStickKept(kept, false, 0.9f, 0, 0.25f));    // the grip let go, the stick still over
        CHECK(StepStickKept(kept, false, 0.3f, 0.1f, 0.25f));
        CHECK(!StepStickKept(kept, false, 0.1f, 0.1f, 0.25f) && !kept);   // back in the middle
        CHECK(!StepStickKept(kept, false, 0.9f, 0, 0.25f));   // a fresh push with nothing held is the d-pad's
        CHECK(StepStickKept(kept, true, 0, 0, 0.25f) && !kept);   // working what's held, centred
    }
    {   // The line averaged over a time; a frame's second caller adds nothing; a still hand adds each frame; a jump starts again.
        using ngvr::math::Vec3;
        LineSmoother m;
        const Vec3 o{ 0, 0, 0 }, ahead{ 0, 1, 0 };
        for (int k = 0; k < 10; ++k) m.Step(k + 1, o, ahead, 300, 0.011 * k, 0.1f, 6);   // held still
        CHECK(m.samples.size() == 10 && m.outAlong.y == 1);
        const float a = 0.5f * 3.14159265f / 180;   // half a degree right: 2.6 units at 300, under the restart
        const Vec3 right{ std::sin(a), std::cos(a), 0 };
        m.Step(11, o, right, 300, 0.11, 0.1f, 6);
        CHECK(m.restarts == 0);
        const std::size_t n = m.samples.size();
        CHECK(std::fabs(m.outAlong.x - std::sin(a) / static_cast<float>(n)) < 1e-4f);   // one sample of n in: eased in
        m.Step(11, o, ahead, 300, 0.111, 0.1f, 6);   // another caller, the same frame
        CHECK(m.samples.size() == n && std::fabs(m.outAlong.x - std::sin(a) / static_cast<float>(n)) < 1e-4f);
        for (int k = 12; k <= 30; ++k) m.Step(k, o, right, 300, 0.011 * (k - 1), 0.1f, 6);
        CHECK(m.samples.size() <= 11 && m.samples.size() >= 9);   // 0.1 s of 0.011 s frames
        CHECK(std::fabs(m.outAlong.x - std::sin(a)) < 1e-4f);     // caught up
        const Vec3 far{ std::sin(0.2f), std::cos(0.2f), 0 };       // 11 degrees: 60 units, a sweep
        m.Step(31, o, far, 300, 0.35, 0.1f, 6);
        CHECK(m.restarts == 1 && m.samples.size() == 1 && m.outAlong.x == far.x);
        const Vec3 moved{ 0, 0, 2 };                               // the hand moved up 2 units, the line kept
        m.Step(32, moved, far, 300, 0.361, 0.1f, 6);
        CHECK(m.restarts == 1 && std::fabs(m.outFrom.z - 1.0f) < 1e-5f);
        m.Clear();
        m.Step(32, o, ahead, 300, 1.0, 0.1f, 6);   // after a clear, even the same frame counts
        CHECK(m.samples.size() == 1 && m.outAlong.y == 1);
    }
    {   // Nudge steps: the list in its own order, spaces allowed, the bad ones left out, the fallback for nothing usable.
        const std::vector<float> fallback{ 1, 5, 10, 25, 50 };
        const auto steps = StepList(" 1, 5 ,10,25,50", fallback);
        CHECK(steps.size() == 5 && steps[0] == 1 && steps[2] == 10 && steps[4] == 50);
        const auto mixed = StepList("2.5,abc,-3,0,,7", fallback);
        CHECK(mixed.size() == 2 && mixed[0] == 2.5f && mixed[1] == 7);
        CHECK(StepList("", fallback) == fallback);
        CHECK(StepList("x,-1", fallback) == fallback);
        CHECK(StepList("90,15", fallback)[0] == 90);   // not sorted
        CHECK(NudgeStep("1,5,10,25,50", kNudgeStepsDefault, 2) == 10);
        CHECK(NudgeStep("1,5,10", kNudgeStepsDefault, 9) == 10);   // the last past the end
        CHECK(NudgeStep("1,5,10", kNudgeStepsDefault, -3) == 1);
        CHECK(NudgeStep("junk", kNudgeTurnStepsDefault, 4) == 90);   // the default list in its place
        CHECK(NextNudgeStep("1,5,10", kNudgeStepsDefault, 1) == 2);
        CHECK(NextNudgeStep("1,5,10", kNudgeStepsDefault, 2) == 0);
        CHECK(NextNudgeStep("1,5,10", kNudgeStepsDefault, 7) == 0);   // past the end counts as the last
    }
    {   // Nudge frames: by name in any case, and round in order.
        CHECK(NudgeFrameOf("world") == NudgeFrame::World && NudgeFrameOf("PLAYER") == NudgeFrame::Player && NudgeFrameOf("Object") == NudgeFrame::Object);
        CHECK(!NudgeFrameOf("room") && !NudgeFrameOf(""));
        CHECK(NextNudgeFrame(NudgeFrame::World) == NudgeFrame::Player && NextNudgeFrame(NudgeFrame::Object) == NudgeFrame::World);
        CHECK(NudgeFrameName(NudgeFrame::Player) == "Player");
    }
    {   // Nudge axes. World: its own. Player and Object: X right of the heading, Y along it; headings clockwise from north (+Y).
        using ngvr::math::Vec3;
        const auto near = [](Vec3 a, Vec3 b) { return std::fabs(a.x - b.x) < 1e-5f && std::fabs(a.y - b.y) < 1e-5f && std::fabs(a.z - b.z) < 1e-5f; };
        const float east = ngvr::math::kPi / 2;
        CHECK(near(NudgeAxis(NudgeFrame::World, 0, east, 0), Vec3{ 1, 0, 0 }));
        CHECK(near(NudgeAxis(NudgeFrame::World, 1, east, 0), Vec3{ 0, 1, 0 }));
        CHECK(near(NudgeAxis(NudgeFrame::Player, 1, 0, east), Vec3{ 0, 1, 0 }));    // facing north: Y is north
        CHECK(near(NudgeAxis(NudgeFrame::Player, 0, 0, east), Vec3{ 1, 0, 0 }));    // and X is east
        CHECK(near(NudgeAxis(NudgeFrame::Player, 1, east, 0), Vec3{ 1, 0, 0 }));    // facing east: Y is east
        CHECK(near(NudgeAxis(NudgeFrame::Player, 0, east, 0), Vec3{ 0, -1, 0 }));   // and X is south
        CHECK(near(NudgeAxis(NudgeFrame::Object, 1, 0, east), Vec3{ 1, 0, 0 }));    // the object's yaw, not the player's
        for (const auto f : { NudgeFrame::World, NudgeFrame::Player, NudgeFrame::Object }) CHECK(near(NudgeAxis(f, 2, 1.0f, 2.0f), Vec3{ 0, 0, 1 }));
        const float h = 0.7f;   // X and Y stay square to each other and level
        const auto x = NudgeAxis(NudgeFrame::Player, 0, h, 0), y = NudgeAxis(NudgeFrame::Player, 1, h, 0);
        CHECK(std::fabs(x.x * y.x + x.y * y.y) < 1e-6f && std::fabs(ngvr::math::Length(x) - 1) < 1e-6f && x.z == 0);
    }
    {   // Nudge actions by name.
        using K = NudgeAction::Kind;
        const auto px = NudgeActionOf("+x");
        CHECK(px && px->kind == K::Move && px->axis == 0 && px->sign == 1);
        const auto mz = NudgeActionOf("-Z");
        CHECK(mz && mz->kind == K::Move && mz->axis == 2 && mz->sign == -1);
        const auto roll = NudgeActionOf("-roll");
        CHECK(roll && roll->kind == K::Turn && roll->axis == 1 && roll->sign == -1);
        const auto yaw = NudgeActionOf("+yaw");
        CHECK(yaw && yaw->kind == K::Turn && yaw->axis == 2);
        CHECK(NudgeActionOf("drop")->kind == K::Drop && NudgeActionOf("Frame")->kind == K::Frame);
        CHECK(NudgeActionOf("step")->kind == K::Step && NudgeActionOf("turnstep")->kind == K::TurnStep);
        CHECK(!NudgeActionOf("x") && !NudgeActionOf("+w") && !NudgeActionOf("") && !NudgeActionOf("+"));
    }
    {   // The nudge wheel's buttons.
        std::vector<std::string> ignored;
        const auto b = NudgeButtons(" +X, drop ,Place,+x,bogus,-YAW", &ignored);
        CHECK((b == std::vector<std::string>{ "+x", "drop", "place", "-yaw" }));   // lower case, each once, order kept
        CHECK((ignored == std::vector<std::string>{ "bogus" }));
        CHECK(NudgeButtons("bogus").size() == 17 && NudgeButtons("")[0] == "+y");   // nothing usable: the default
        for (const auto& name : NudgeButtons(kNudgeButtonsDefault)) CHECK(name == "place" || NudgeActionOf(name));
        CHECK(NudgeButtonLabel("+x") == "+X" && NudgeButtonLabel("-yaw") == "-Yaw" && NudgeButtonLabel("+pitch") == "+Pitch");
        CHECK(NudgeButtonLabel("turnstep") == "Turn step" && NudgeButtonLabel("place") == "Place" && NudgeButtonLabel("drop") == "Drop");
    }
    {   // [Workshop] sPaletteButtons: switch keys in any case, with or without the b, each once, eight at most; the default when none.
        CHECK(SwitchNamed("BPLACEINRED") && SwitchNamed("nudge") && SwitchNamed("nudge")->key == "bNudge" && !SwitchNamed("bogus") && !SwitchNamed(""));
        std::vector<std::string> ignored;
        const auto b = PaletteButtons(" nudge ,bObjectSnap,bogus,BNUDGE,placeinred", &ignored);
        CHECK((b == std::vector<std::string_view>{ "bNudge", "bObjectSnap", "bPlaceInRed" }));
        CHECK((ignored == std::vector<std::string>{ "bogus" }));
        CHECK((PaletteButtons("bogus") == std::vector<std::string_view>{ "bPlaceInRed", "bRotateFine", "bObjectSnap", "bNudge" }));
        CHECK(PaletteButtons("").size() == 4);
        ignored.clear();
        CHECK(PaletteButtons("bPlaceInRed,bGridSnap,bObjectSnap,bGroundSnap,bOutlines,bRotateFine,bNudge", &ignored).size() == 7 && ignored.empty());
        for (const auto& s : kSwitchNames) CHECK(SwitchNamed(s.key) == &s && !s.label.empty());
    }
    {   // bPushAlongGround: gmr3's case, the line 20 degrees down from 87 above the Wall, the hold point 369 along it 39 under.
        const float down = std::asin(0.34f), lift = LiftToHold(87, 369, down, 10);
        CHECK(lift > 0 && std::fabs(87 - 369 * std::sin(down - lift) - 10) < 0.01f);
        CHECK(LiftToHold(87, 369, std::asin(77.0f / 369) - 0.01f, 10) == 0);   // above the margin already
        CHECK(LiftToHold(87, 0, down, 10) == 0);
        CHECK(LiftToHold(-20, 100, -0.1f, 10) > 0);                          // held higher than the line starts: the line goes up to it
        // The line 20 degrees down toward +x+y, lifted by that: its point 369 along is 10 over the Wall.
        const float level = std::sqrt(1 - 0.34f * 0.34f);
        const ngvr::math::Vec3 along{ level * 0.70710678f, level * 0.70710678f, -0.34f };
        const auto lifted = LiftedLine(along, lift, 1.4f);
        CHECK(std::fabs(87 + 369 * lifted.z - 10) < 0.05f);
        CHECK(std::fabs(lifted.x - lifted.y) < 1e-6f && std::fabs(std::hypot(std::hypot(lifted.x, lifted.y), lifted.z) - 1.0f) < 1e-5f);
        const auto capped = LiftedLine(along, 3.0f, 1.4f);
        CHECK(std::fabs(std::atan2(capped.z, std::hypot(capped.x, capped.y)) - 1.4f) < 1e-5f);
        CHECK(LiftedLine(along, 0, 1.4f).z == along.z && LiftedLine({ 0, 0, -1 }, 0.3f, 1.4f).z == -1);
    }
    {   // sFacing=pointer: the line's heading, clockwise from +y as the engine's, 0 to 2 pi, whatever its length or pitch.
        const auto near = [](std::optional<float> a, float b) { return a && std::fabs(*a - b) < 1e-5f; };
        CHECK(near(HeadingOfLine({ 0, 1, 0 }), 0));
        CHECK(near(HeadingOfLine({ 3, 0, -1 }), ngvr::math::kPi / 2));
        CHECK(near(HeadingOfLine({ 0, -0.2f, 0.1f }), ngvr::math::kPi));
        CHECK(near(HeadingOfLine({ -1, 0, 0 }), 1.5f * ngvr::math::kPi));
        CHECK(near(HeadingOfLine({ 0.5f, 0.5f, -0.7f }), ngvr::math::kPi / 4));
        CHECK(!HeadingOfLine({ 0.01f, 0, -1 }) && !HeadingOfLine({ 0, 0, 0 }));   // straight down, and no line: none
        CHECK(near(HeadingOfLine({ 0.06f, 0, -1 }), ngvr::math::kPi / 2));      // 3.4 degrees off straight down still has one
    }
    {   // bTwoModes: the menu wanted is Spawn; something held without it is Carry; else General.
        CHECK(TwoModeOf(true, false) == TwoMode::Spawn && TwoModeOf(true, true) == TwoMode::Spawn);
        CHECK(TwoModeOf(false, true) == TwoMode::Carry && TwoModeOf(false, false) == TwoMode::General);
        CHECK(TwoModeName(TwoMode::Carry) == "Carry");
    }
    {   // General: the pointing hand's trigger and A only with something pointed at; the sticks walk and turn; no menu.
        auto r = TwoModeRouteOf(TwoMode::General, false, false, true);
        CHECK(r.trigger == TriggerHand::Pointing && r.buttonA && !r.browse && !r.work && !r.menu);
        r = TwoModeRouteOf(TwoMode::General, false, false, false);
        CHECK(r.trigger == TriggerHand::None && !r.buttonA);
        // Spawn: the off hand's stick browses, the pointing hand's works what's held, the off trigger places, the menu shows.
        r = TwoModeRouteOf(TwoMode::Spawn, true, false, true);
        CHECK(r.browse && r.work && r.trigger == TriggerHand::Off && !r.buttonA && r.menu);
        r = TwoModeRouteOf(TwoMode::Spawn, false, false, false);
        CHECK(r.browse && !r.work && r.trigger == TriggerHand::Off);   // nothing held: the pointing stick turns you
        // A grip gives both sticks back; the trigger still places.
        r = TwoModeRouteOf(TwoMode::Spawn, true, true, false);
        CHECK(!r.browse && !r.work && r.trigger == TriggerHand::Off && r.menu);
        // Carry: Spawn's controls, no menu and no browsing.
        r = TwoModeRouteOf(TwoMode::Carry, true, false, true);
        CHECK(!r.browse && r.work && r.trigger == TriggerHand::Off && !r.menu && !r.buttonA);
        // bPlaceOnPointingTrigger: Spawn and Carry place with the pointing hand's trigger; General is as it was.
        r = TwoModeRouteOf(TwoMode::Spawn, true, false, true, true);
        CHECK(r.browse && r.work && r.trigger == TriggerHand::Pointing && r.menu);
        r = TwoModeRouteOf(TwoMode::Carry, true, true, false, true);
        CHECK(r.trigger == TriggerHand::Pointing && !r.work);
        r = TwoModeRouteOf(TwoMode::General, false, false, false, true);
        CHECK(r.trigger == TriggerHand::None);
    }
    {   // The tap: General to Spawn; Spawn to General, letting go of what's held; Carry to General, putting it back.
        auto t = TapTwoModes(false, false);
        CHECK(t.menuWanted && !t.pressB);
        t = TapTwoModes(true, true);
        CHECK(!t.menuWanted && t.pressB);
        t = TapTwoModes(true, false);
        CHECK(!t.menuWanted && !t.pressB);
        t = TapTwoModes(false, true);
        CHECK(!t.menuWanted && t.pressB);
    }
    {   // A tap as it's let go before the hold; a hold once as it passes; with no hold, a tap as it goes down.
        TapOrHold b;
        CHECK(b.Step(true, 0.0, 0.5f) == 0 && b.Step(true, 0.3, 0.5f) == 0 && b.Step(false, 0.4, 0.5f) == 1);
        CHECK(b.Step(true, 1.0, 0.5f) == 0 && b.Step(true, 1.5, 0.5f) == 2 && b.Step(true, 1.9, 0.5f) == 0 && b.Step(false, 2.0, 0.5f) == 0);
        CHECK(b.Step(false, 2.1, 0.5f) == 0);
        CHECK(b.Step(true, 3.0, 0) == 1 && b.Step(true, 3.5, 0) == 0 && b.Step(false, 3.6, 0) == 0);
    }
    {   // The pointed actions by name.
        CHECK(PointedActionOf("Scrap") == PointedAction::Scrap && PointedActionOf(" store ") == PointedAction::Store);
        CHECK(PointedActionOf("") == PointedAction::None && PointedActionOf("none") == PointedAction::None);
        CHECK(!PointedActionOf("drop").has_value());
        CHECK(PointedActionName(PointedAction::Store) == "store");
    }
    {   // A stick changes hands only near the middle; kept from both till then.
        bool ours = false;
        CHECK(!StickHandOver(ours, false, 0.9f, 0, 0.25f) && !ours);   // walking
        CHECK(StickHandOver(ours, true, 0.9f, 0, 0.25f) && !ours);     // the menu wants it, the push still on: kept
        CHECK(!StickHandOver(ours, true, 0.1f, 0.2f, 0.25f) && ours);  // back in the middle: the workshop's
        CHECK(StickHandOver(ours, false, 0, -0.8f, 0.25f) && ours);    // a grip held mid-step: kept from walking
        CHECK(!StickHandOver(ours, false, 0, 0, 0.25f) && !ours);
    }
    std::printf("WorkshopTests passed\n");
    return 0;
}
