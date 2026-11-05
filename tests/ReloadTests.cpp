// ReloadTests.cpp - the rules of a manual reload. The first part is VRReload's own tests, as they were (../fo4-vr-plus/mods/VRReload/tests/logic_tests.cpp).
#include "ReloadLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::reload;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static Frame base(int count) { Frame f; f.weapon = 7; f.manual = true; f.count = count; f.carried = 100; f.capacity = 12; return f; }

int main() {
    {   // A tap: only with no target, and only if short.
        Tap t;
        CHECK(!Eject(t, true, false, 0.016f, 0.4f));
        CHECK(Eject(t, false, false, 0.016f, 0.4f));
        CHECK(!Eject(t, true, true, 0.016f, 0.4f));
        CHECK(!Eject(t, false, true, 0.016f, 0.4f));
        CHECK(!Eject(t, true, false, 0.016f, 0.4f));
        CHECK(!Eject(t, true, false, 0.5f, 0.4f));
        CHECK(!Eject(t, false, false, 0.016f, 0.4f));
    }
    {   // A partly used pistol: the chambered round stays, and the new magazine doesn't need racking.
        Gun g; Frame f = base(7);
        Update(g, f);
        CHECK(g.chambered && !g.locked);
        f.eject = true;
        Step s = Update(g, f);
        CHECK(s.eject && s.setCount == 1 && g.phase == Phase::Out);
        f = base(1);
        CHECK(Update(g, f).setCount == -1);
        f.grip = true;                       // Not at the shoulder: nothing.
        Update(g, f);
        CHECK(g.phase == Phase::Out);
        f.grip = false; Update(g, f);
        f.grip = true; f.atShoulder = true;
        CHECK(Update(g, f).take && g.phase == Phase::Held);
        f.atShoulder = false; f.atWell = true;
        s = Update(g, f);
        CHECK(s.insert && s.setCount == 13 && g.phase == Phase::In && !SlideWanted(g));
        f = base(13);
        s = Update(g, f);
        CHECK(!s.gameReload && g.last == 13);
    }
    {   // Fired dry: the slide locks, the new magazine waits for the slide, and the count stays 0 till then.
        Gun g; Frame f = base(1);
        Update(g, f);
        f.count = 0;
        Update(g, f);
        CHECK(g.locked && !g.chambered);
        f.eject = true;
        Step s = Update(g, f);
        CHECK(s.eject && s.setCount == 0);
        f = base(0); f.grip = true; f.atShoulder = true;
        CHECK(Update(g, f).take);
        f.atWell = true;
        s = Update(g, f);
        CHECK(s.insert && s.setCount == -1 && g.waiting == 12 && SlideWanted(g));
        CHECK(Racked(g) == 12 && g.chambered && !g.locked && !SlideWanted(g) && g.last == 12);
        f = base(12);
        CHECK(!Update(g, f).gameReload);
    }
    {   // A chambered round fired with the magazine out locks the slide, and doesn't read as a reload.
        Gun g; Frame f = base(5);
        Update(g, f);
        f.eject = true; Update(g, f);
        f = base(1); Update(g, f);
        f.count = 0; Update(g, f);
        CHECK(g.phase == Phase::Out && g.locked && !g.chambered);
    }
    {   // Dropping the held magazine goes back to Out, and another can be taken.
        Gun g; Frame f = base(0);
        Update(g, f);
        f.eject = true; Update(g, f);
        f = base(0); f.grip = true; f.atShoulder = true; Update(g, f);
        f.grip = false;
        CHECK(Update(g, f).drop && g.phase == Phase::Out);
        f.grip = true;
        CHECK(Update(g, f).take);
    }
    {   // Short of ammo: the magazine holds what's left, and nothing can be taken with none spare.
        Gun g; Frame f = base(0); f.carried = 5;
        Update(g, f);
        f.eject = true; Update(g, f);
        f = base(0); f.carried = 5; f.grip = true; f.atShoulder = true; Update(g, f);
        f.atWell = true; Update(g, f);
        CHECK(g.waiting == 5);
        Gun h; Frame e = base(0); e.carried = 0;
        Update(h, e);
        e.eject = true; Update(h, e);
        e = base(0); e.carried = 0; e.grip = true; e.atShoulder = true;
        CHECK(!Update(h, e).take && h.phase == Phase::Out);
    }
    {   // Without the extra round, a chambered gun still totals the capacity.
        Gun g; Frame f = base(3); f.extraInChamber = false;
        Update(g, f);
        f.eject = true; Update(g, f);
        f = base(1); f.extraInChamber = false; f.grip = true; f.atShoulder = true; Update(g, f);
        f.atWell = true;
        CHECK(Update(g, f).setCount == 12);
    }
    {   // The game's own reload while the magazine is out puts it back. So does changing gun.
        Gun g; Frame f = base(2);
        Update(g, f);
        f.eject = true; Update(g, f);
        f = base(1); Update(g, f);
        f.count = 12;
        Step s = Update(g, f);
        CHECK(s.gameReload && s.restore && g.phase == Phase::In && g.chambered);
        f.eject = true; f.count = 12; Update(g, f);
        CHECK(g.phase == Phase::Out);
        f = base(5); f.weapon = 8;
        s = Update(g, f);
        CHECK(s.restore && g.phase == Phase::In && g.weapon == 8);
        f.manual = false;
        Update(g, f);
        CHECK(!g.chambered && !g.locked);
    }
    {   // The slide: needs nearly all of its travel, and a locked one only has to be let go.
        Slide s;
        auto a = StepSlide(s, true, true, true, true, 0, 3, false, 0.9f);
        CHECK(a.grabbed && s.held && s.pull == 0);
        a = StepSlide(s, false, true, true, true, 2, 3, false, 0.9f);
        CHECK(!a.reachedBack && s.pull == 2);
        a = StepSlide(s, false, false, true, true, 2, 3, false, 0.9f);
        CHECK(a.letGo && !a.racked && s.pull == 0);
        a = StepSlide(s, true, true, true, true, 0, 3, false, 0.9f);
        a = StepSlide(s, false, true, true, true, 9, 3, false, 0.9f);
        CHECK(a.reachedBack && s.pull == 3);
        a = StepSlide(s, false, false, true, true, 9, 3, false, 0.9f);
        CHECK(a.letGo && a.racked && s.pull == 0);
        a = StepSlide(s, true, true, true, false, 0, 3, false, 0.9f);
        CHECK(!a.grabbed && !s.held);                     // Nothing to rack: the grip is left alone.
        a = StepSlide(s, true, true, false, true, 0, 3, true, 0.9f);
        CHECK(!a.grabbed && s.pull == 3);                 // Locked, and the hand isn't at it.
        a = StepSlide(s, true, true, true, true, 0, 3, true, 0.9f);
        CHECK(a.grabbed && a.reachedBack && s.pull == 3);
        a = StepSlide(s, false, false, true, true, 0, 3, true, 0.9f);
        CHECK(a.racked);
    }
    {   // A gun put away part-fired comes back part-fired.
        Gun g; g.last = 7; g.chambered = true;
        Gun back;
        CHECK(Restore(back, Keep(g), 12, 100) == 7);
        CHECK(back.phase == Phase::In && back.chambered && !back.locked && back.last == 7);
        // The next frame's Update sees no rise, so it isn't read as the game's reload.
        Frame in; in.manual = true; in.count = 7;
        back.weapon = in.weapon = 5;
        CHECK(!Update(back, in).gameReload);
    }
    {   // Put away mid-reload: the well stays empty, and a magazine in the hand is lost.
        Gun g; g.phase = Phase::Held; g.last = 1; g.chambered = true;
        Gun back;
        CHECK(Restore(back, Keep(g), 12, 100) == 1);
        CHECK(back.phase == Phase::Out && back.chambered);
    }
    {   // Put away seated but not racked: still waiting for the slide, and still can't fire.
        Gun g; g.last = 0; g.locked = true; g.waiting = 12;
        Gun back;
        CHECK(Restore(back, Keep(g), 12, 100) == 0);
        CHECK(back.waiting == 12 && back.locked && SlideWanted(back));
    }
    {   // Ammo gone while it was away, and a smaller magazine fitted while it was away.
        Gun g; g.last = 10; g.chambered = true;
        Gun back;
        CHECK(Restore(back, Keep(g), 12, 3) == 3);
        CHECK(Restore(back, Keep(g), 12, 0) == 0 && !back.chambered && back.locked);
        CHECK(Restore(back, Keep(g), 6, 100) == 7);
    }
    {   // Falling stops at the floor.
        Fall f; f.z = 100; f.active = true;
        for (int i = 0; i < 200; i++) StepFall(f, 0.016f, 20, 686);
        CHECK(f.z == 20 && f.speed == 0);
    }
    CHECK(GuideInterval(60, 50) == 0 && GuideInterval(0, 50) > 0.05f && GuideInterval(49, 50) > GuideInterval(5, 50));
    {   // Where a magazine comes from: behind the face, not below the belt, not out at arm's length.
        const Shoulder limits;
        CHECK(AtShoulder(-20, -5, 10, limits));
        CHECK(AtShoulder(0, 10, -35, limits));
        CHECK(!AtShoulder(-20, 11, 10, limits));
        CHECK(!AtShoulder(-20, -5, -36, limits));
        CHECK(!AtShoulder(-61, -5, 10, limits));
        CHECK(!AtShoulder(61, -5, 10, limits));
    }
    {   // Forms in hex, as the ini has them.
        CHECK(FormOf("E5881") == 0xE5881);
        CHECK(FormOf(" 0xe5881 ") == 0xE5881);
        CHECK(FormOf("") == 0);
        CHECK(FormOf("nope") == 0);
        CHECK(FormOf("12g") == 0);
    }
    {   // The lists: everything by default, with the Flamer left out.
        CHECK(Manual("*", "E5881", 0x4822));
        CHECK(!Manual("*", "E5881", 0xE5881));
        CHECK(Manual("4822,463F", "", 0x463F));
        CHECK(!Manual("4822,463F", "", 0xDF42E));
        CHECK(!Manual("", "", 0x4822));
        CHECK(!Manual("4822", "4822", 0x4822));
        CHECK(!OnList("", 0));
    }
    {   // A gun's sounds on the default's.
        const Sounds fallback{ 1, 2, 3, 4 };
        const auto all = SoundsFrom("A,B,C,D", fallback);
        CHECK(all.magOut == 0xA && all.magIn == 0xB && all.boltOpen == 0xC && all.boltClose == 0xD);
        const auto some = SoundsFrom(",B,,", fallback);
        CHECK(some.magOut == 1 && some.magIn == 0xB && some.boltOpen == 3 && some.boltClose == 4);
        const auto silent = SoundsFrom("0", fallback);
        CHECK(silent.magOut == 0 && silent.magIn == 2);
        const auto table = GunSounds("463F:C7D65,C7D66,C7D67,C7D68|DC8E7:E1F60,DDB83,,DDB84|nope:1|:2", fallback);
        CHECK(table.size() == 2);
        CHECK(table.at(0x463F).boltClose == 0xC7D68);
        CHECK(table.at(0xDC8E7).boltOpen == 3);
        CHECK(GunSounds("", fallback).empty());
    }
    {   // The eject button, by name.
        Button b;
        CHECK(ButtonFrom("RightA", b) && b.hand == 1 && b.bit == 1);
        CHECK(ButtonFrom("LeftB", b) && b.hand == 0 && b.bit == 2);
        CHECK(ButtonFrom("RightStick", b) && b.hand == 1 && b.bit == 16);
        b = {};
        CHECK(!ButtonFrom("righta", b) && b.hand == 1 && b.bit == 1);
    }
    {   // The grip stays the reload's until it's let go, so a seated magazine doesn't turn into holding the barrel.
        bool latched = false;
        CHECK(!OwnsGrip(false, false, latched));
        CHECK(!OwnsGrip(false, true, latched));            // somebody else's press
        CHECK(OwnsGrip(true, true, latched) && latched);   // the magazine's taken
        CHECK(OwnsGrip(false, true, latched));             // seated, grip still down
        CHECK(!OwnsGrip(false, false, latched) && !latched);
        CHECK(OwnsGrip(true, false, latched) && !latched); // reaching for it, and nothing to hold on to yet
    }
    std::puts("logic tests passed");
    return 0;
}
