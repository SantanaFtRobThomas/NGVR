#include "InputLogic.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    using namespace ngvr::input;
    constexpr float kDt = 0.01f, kWait = 0.15f;

    void Run(Sticks& a_s, bool a_left, bool a_right, int a_frames, int a_passed[2], float a_wait = kWait)
    {
        for (int f = 0; f < a_frames; ++f) {
            const auto out = StepSticks(a_s, a_left, a_right, kDt, a_wait);
            for (int h = 0; h < 2; ++h) a_passed[h] += out.pass[h] ? 1 : 0;
        }
    }
}

int main()
{
    {
        float held = 0;
        int counted = 0;
        for (int f = 0; f < 30; ++f) counted += HeldFor(held, true, kDt, 0.4f) ? 1 : 0;
        CHECK(counted == 0);
        CHECK(!HeldFor(held, false, kDt, 0.4f) && held == 0);
        int first = -1;
        for (int f = 0; f < 50; ++f)
            if (HeldFor(held, true, kDt, 0.4f) && first < 0) first = f;
        CHECK(first >= 38 && first <= 40);
        held = 0;
        CHECK(HeldFor(held, true, kDt, 0.0f));
    }
    {
        CHECK(MenuStickHand(StickRole::Move, 1) == 1 && MenuStickHand(StickRole::Turn, 1) == 0);
        CHECK(MenuStickHand(StickRole::Move, 0) == 0 && MenuStickHand(StickRole::Turn, 0) == 1);
        CHECK(MenuStickHand(StickRole::Move, -1) == -1 && MenuStickHand(StickRole::None, 1) == -1);
    }
    {
        Sticks s;
        int passed[2]{};
        Run(s, true, false, 10, passed);
        Run(s, true, true, 200, passed);
        Run(s, true, false, 30, passed);
        Run(s, false, false, 50, passed);
        CHECK(passed[0] == 0 && passed[1] == 0);
    }
    {
        Sticks s;
        int passed[2]{};
        Run(s, true, false, 50, passed);
        CHECK(passed[0] >= 35 && passed[0] <= 37 && passed[1] == 0);
        int after[2]{};
        Run(s, false, false, 30, after);
        CHECK(after[0] == 0);
    }
    {
        Sticks s;
        int during[2]{}, after[2]{}, later[2]{};
        Run(s, false, true, 5, during);
        CHECK(during[1] == 0);
        Run(s, false, false, 15, after);
        CHECK(after[1] >= 14 && after[1] <= 16);
        Run(s, false, false, 20, later);
        CHECK(later[1] == 0);
    }
    {   // a tap's showing stops if the other joins: the pair is the hold
        Sticks s;
        int passed[2]{};
        Run(s, true, false, 5, passed);
        Run(s, false, false, 3, passed);
        CHECK(passed[0] == 3);
        Run(s, false, true, 1, passed);   // the right goes down while the left's tap is shown: not both down, so the right only waits
        Run(s, true, true, 100, passed);
        Run(s, false, false, 30, passed);
        CHECK(passed[0] == 3 + 1 && passed[1] == 0);   // the tap's frames, and its frame before the hold; nothing of the hold
    }
    {
        Sticks s;
        int passed[2]{};
        Run(s, true, false, 5, passed, 0);
        CHECK(passed[0] == 5);
        Run(s, true, true, 20, passed, 0);
        Run(s, false, true, 5, passed, 0);
        Run(s, false, false, 5, passed, 0);
        CHECK(passed[0] == 5 && passed[1] == 0);
    }
    {
        CHECK(StickRoleOf("Move") == StickRole::Move && StickRoleOf("turn") == StickRole::Turn);
        CHECK(StickRoleOf("None") == StickRole::None && StickRoleOf("") == StickRole::None && StickRoleOf("moves") == StickRole::None);
    }
    {
        Flick f;
        StepFlick(f, 0, 0.5f, 0.7f);
        CHECK(!f.up && !f.down);
        StepFlick(f, 0.1f, 0.8f, 0.7f);
        CHECK(f.up && !f.down);
        StepFlick(f, 0.1f, 0.4f, 0.7f);
        CHECK(f.up);
        StepFlick(f, 0, 0.3f, 0.7f);
        CHECK(!f.up);
        StepFlick(f, 0, -0.9f, 0.7f);
        CHECK(f.down && !f.up);
        StepFlick(f, 0, 0.9f, 0.7f);   // straight across in one poll: down lets go, and up waits for the next
        CHECK(!f.down);
    }
    {   // a turn pushed up a little isn't a flick; a flick pushed a little sideways isn't a snap
        Flick f;
        StepFlick(f, 0.85f, 0.75f, 0.7f);
        CHECK(!f.up);
        bool armed = true;
        CHECK(StepSnap(armed, 0.75f, 0.85f, 0.6f) == 0 && armed);
        CHECK(StepSnap(armed, 0.9f, 0.3f, 0.6f) == 1 && !armed);
        CHECK(StepSnap(armed, 0.95f, 0.1f, 0.6f) == 0);   // once a push
        CHECK(StepSnap(armed, 0.2f, 0, 0.6f) == 0 && armed);
        CHECK(StepSnap(armed, -0.7f, 0, 0.6f) == -1);
    }
    {   // bHammerFlickMoveStick: walking on as the grip's taken, the stick thumbs nothing till it has been to the middle
        ThumbStick t;
        CHECK(!StepThumbStick(t, false, 0, -1, 0.7f) && !t.ours);
        CHECK(!StepThumbStick(t, true, 0, -1, 0.7f) && !t.ours);
        CHECK(!StepThumbStick(t, true, 0, -0.1f, 0.7f) && t.ours);
        CHECK(!StepThumbStick(t, true, 0, -0.5f, 0.7f) && t.ours);
        CHECK(StepThumbStick(t, true, 0, -0.9f, 0.7f));    // the flick, once
        CHECK(!StepThumbStick(t, true, 0, -1, 0.7f) && t.ours);
        CHECK(!StepThumbStick(t, false, 0, -1, 0.7f) && t.ours);   // the grip let go with the stick still back: no walk yet
        CHECK(!StepThumbStick(t, false, 0, -0.2f, 0.7f) && !t.ours);
        CHECK(!StepThumbStick(t, false, 0, -1, 0.7f) && !t.ours);  // and now it's the walk's
        ThumbStick u;
        CHECK(!StepThumbStick(u, true, 0, 0, 0.7f) && !StepThumbStick(u, true, 1, -0.75f, 0.7f));   // across isn't back
    }
    {
        CHECK(PadBitOf("y") == 0x8000 && PadBitOf("a") == 0x1000 && PadBitOf("rs") == 0x0080 && PadBitOf("dpadleft") == 0x0004);
        CHECK(PadBitOf("lt") == 0x10000 && PadBitOf("rt") == 0x20000);
        CHECK(PadBitOf("none") == 0 && PadBitOf("jump") == 0 && PadBitOf("") == 0);
        CHECK(GameCodeOf(0x10000) == 0x9 && GameCodeOf(0x20000) == 0xa && GameCodeOf(0x8000) == 0x8000);
        for (const char* n : { "a", "b", "x", "y", "lb", "rb", "start", "back", "ls", "rs", "dpadup", "dpaddown", "dpadleft", "dpadright", "lt", "rt" })
            CHECK(PadBitOfGameCode(GameCodeOf(PadBitOf(n))) == PadBitOf(n) && PadNameOf(PadBitOf(n)) == n);
        CHECK(PadNameOf(0).empty() && PadNameOf(0x0400).empty() && PadNameOf(0x9).empty());
        CHECK(PadBitOfGameCode(0xb) == 0 && PadBitOfGameCode(0xc) == 0 && PadBitOfGameCode(0xff) == 0 && PadBitOfGameCode(0) == 0);
    }
    {
        NearGate g;
        CHECK(StepNearGate(g, true, 0.2f, 0.3f));
        CHECK(StepNearGate(g, true, 0.9f, 0.3f));    // still held, the hand moved off: still VATS's
        CHECK(!StepNearGate(g, false, 0.9f, 0.3f));
        CHECK(!StepNearGate(g, true, 0.5f, 0.3f));
        CHECK(!StepNearGate(g, true, 0.1f, 0.3f));   // moved to the head while held: still nothing
        CHECK(!StepNearGate(g, false, 0.1f, 0.3f));
        CHECK(StepNearGate(g, true, 0.3f, 0.3f));    // at the edge counts as near
        CHECK(!StepNearGate(g, false, 0.3f, 0.3f));
        CHECK(!StepNearGate(g, true, -1.0f, 0.3f));  // no pose: far
        CHECK(!StepNearGate(g, false, -1.0f, 0.3f));
        CHECK(StepNearGate(g, true, 5.0f, 0.0f));    // 0 lets every press through
        CHECK(StepNearGate(g, true, -1.0f, 0.0f));
    }
    {
        HoldOrTap g;
        int toGame = 0, fired = 0;
        for (int f = 0; f < 20; ++f) { const auto st = StepHoldOrTap(g, true, true, kDt, 0.5f, 0.1f); toGame += st.toGame; fired += st.fire; }
        CHECK(toGame == 0 && fired == 0);
        for (int f = 0; f < 30; ++f) { const auto st = StepHoldOrTap(g, false, true, kDt, 0.5f, 0.1f); toGame += st.toGame; fired += st.fire; }
        CHECK(toGame == 10 && fired == 0);   // 0.1 s after the release
        toGame = fired = 0;
        for (int f = 0; f < 200; ++f) { const auto st = StepHoldOrTap(g, true, f == 0, kDt, 0.5f, 0.1f); toGame += st.toGame; fired += st.fire; }
        CHECK(toGame == 0 && fired == 1);
        for (int f = 0; f < 30; ++f) { const auto st = StepHoldOrTap(g, false, true, kDt, 0.5f, 0.1f); toGame += st.toGame; fired += st.fire; }
        CHECK(toGame == 0 && fired == 1);    // no tap after a hold
        toGame = fired = 0;
        for (int f = 0; f < 50; ++f) { const auto st = StepHoldOrTap(g, true, false, kDt, 0.5f, 0.1f); toGame += st.toGame; fired += st.fire; }   // not gated
        CHECK(toGame == 50 && fired == 0);
        CHECK(!StepHoldOrTap(g, false, true, kDt, 0.5f, 0.1f).toGame);
    }
    {
        TapCap t;
        int passed = 0;
        for (int f = 0; f < 100; ++f) passed += StepTapCap(t, true, true, kDt, 0.2f) ? 1 : 0;   // held 1 s in armor
        CHECK(passed == 20);
        CHECK(!StepTapCap(t, false, true, kDt, 0.2f));
        passed = 0;
        for (int f = 0; f < 10; ++f) passed += StepTapCap(t, true, true, kDt, 0.2f) ? 1 : 0;    // a 0.1 s tap: all of it
        CHECK(passed == 10);
        CHECK(!StepTapCap(t, false, false, kDt, 0.2f));
        passed = 0;
        for (int f = 0; f < 100; ++f) passed += StepTapCap(t, true, f > 0, kDt, 0.2f) ? 1 : 0;  // begun out of armor: never capped
        CHECK(passed == 100);
        CHECK(!StepTapCap(t, false, true, kDt, 0.2f));
        passed = 0;
        for (int f = 0; f < 100; ++f) passed += StepTapCap(t, true, true, kDt, 0.0f) ? 1 : 0;   // 0: off
        CHECK(passed == 100);
    }
    {   // [Input] sTriggerPadMenus' entries: names trimmed, buttons in any case, an unknown button or no colon left out
        const auto e = TriggerPadEntries(" PlayBinkMenu:Y , CreditsMenu: b,Bad:Q,NoColon,:A ");
        CHECK(e.size() == 2);
        CHECK(e[0].menu == "PlayBinkMenu" && e[0].pad == 0x8000);
        CHECK(e[1].menu == "CreditsMenu" && e[1].pad == 0x2000);
        CHECK(TriggerPadEntries("").empty());
    }
    std::printf("InputTests: all passed\n");
    return 0;
}
