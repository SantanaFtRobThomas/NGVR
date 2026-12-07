// ReloadTests.cpp - the rules of a manual reload. The first part is VRReload's own tests, as they were (../fo4-vr-plus/mods/VRReload/tests/logic_tests.cpp).
#include "ReloadLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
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
    {   // Seated in an emptied gun and taken out again before the slide's worked: its waiting rounds leave with it, and go back in.
        Gun g; Frame f = base(0); f.pullOut = true; f.loseDropped = true;
        Update(g, f);
        f.eject = true; Update(g, f);
        f.eject = false; f.grip = true; f.atShoulder = true;
        CHECK(Update(g, f).removeRounds == 12);
        f.atShoulder = false; f.atWell = true;
        Step s = Update(g, f);
        CHECK(s.insert && s.addRounds == 12 && g.waiting == 12 && g.locked);
        f.grip = false; f.atWell = false; f.eject = true;
        s = Update(g, f);
        CHECK(s.loose && !s.eject && s.setCount == 0 && s.removeRounds == 12 && g.magazine == 12 && g.taken == 12 && g.waiting == -1);
        CHECK(g.phase == Phase::Loose && g.locked && SlideWanted(g));
        f.eject = false; f.ejectHeld = true; f.grip = true; f.atMagazine = true;
        CHECK(Update(g, f).pull && g.phase == Phase::Held && g.magazine == 12);
        f.ejectHeld = false; f.atMagazine = false; f.atWell = true;
        s = Update(g, f);
        CHECK(s.insert && s.addRounds == 12 && g.waiting == 12);
        CHECK(Racked(g) == 12 && g.chambered);
    }
    {   // The same without bPullOut: it drops at once with its waiting rounds, lost only with bLoseDropped.
        for (const bool lose : { false, true }) {
            Gun g; g.weapon = 7; g.last = 0; g.locked = true; g.waiting = 12;
            Frame f = base(0); f.loseDropped = lose; f.eject = true;
            const Step s = Update(g, f);
            CHECK(s.eject && s.setCount == 0 && s.removeRounds == (lose ? 12 : 0) && g.phase == Phase::Out && g.waiting == -1 && g.magazine == 0);
        }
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
        Fall f = DropFall({ 0, 0, 100 });
        for (int i = 0; i < 200; i++) StepFall(f, 0.016f, {}, { 0, 0, -1 }, 10, 20, 686);
        CHECK(f.at.z == 20 && f.velocity.z == 0);
    }
    {   // Out of the gun: along the well's line, with the gun, until it's its length out; then free from the mouth at that speed.
        using ngvr::math::Vec3;
        const Vec3 down = ngvr::math::Normalized(Vec3{ 0, -1, -1 });   // the well leans back
        Fall f = EjectFall(0, 100);
        CHECK(f.active && !f.free);
        CHECK(!StepFall(f, 0.05f, { 0, 0, 50 }, down, 15, 0, 686));
        CHECK(!f.free && std::fabs(f.out - 5) < 1e-4f && std::fabs(f.at.y - down.y * 5) < 1e-4f);
        CHECK(!StepFall(f, 0.05f, { 10, 0, 50 }, down, 15, 0, 686));   // the gun moved: so does the magazine in it
        CHECK(std::fabs(f.at.x - 10) < 1e-4f && std::fabs(f.out - 10) < 1e-4f);
        CHECK(StepFall(f, 0.06f, { 10, 0, 50 }, down, 15, 0, 686));     // out of the mouth
        CHECK(f.free && f.velocity.y < -60 && f.at.z < 50 + down.z * 15);
        const float x = f.at.x;
        StepFall(f, 0.05f, { 99, 0, 50 }, down, 15, 0, 686);           // free: the gun no longer carries it
        CHECK(f.at.x == x);
        Fall still = EjectFall(0, 0);                                    // speed 0: straight down from where it sat, as before
        CHECK(StepFall(still, 0.016f, { 0, 0, 50 }, down, 15, 0, 686) && still.free && still.at.y == 0 && still.at.z < 50);
        Fall part = EjectFall(12, 100);                                  // let go of part way up the well: out from there
        CHECK(!StepFall(part, 0.01f, {}, down, 15, -100, 686) && std::fabs(part.out - 13) < 1e-4f);
    }
    {   // bDropLands: a magazine lies on its thinnest side; its lowest corner gives how high its origin rests.
        using namespace ngvr::math;
        const Vec3 lo{ -1, -3, -8 }, hi{ 1, 3, 7.7f };   // the 10mm's: thin in x, long in z
        const Mat3 upright{};                             // as it hangs in a gun held level
        const Mat3 lying = LyingTurn(upright, lo, hi);
        CHECK(std::fabs(std::fabs(Column(lying, 0).z) - 1) < 1e-4f);   // x, the thin way, now upright
        CHECK(std::fabs(Column(lying, 2).z) < 1e-4f);                  // its length level
        CHECK(std::fabs(Corner(lying, lo, hi, 1, false) + 1) < 1e-4f && std::fabs(Corner(lying, lo, hi, 1, true) - 1) < 1e-4f);
        CHECK(std::fabs(Corner(upright, lo, hi, 2, false) + 16) < 1e-4f);   // scaled: hanging, its bottom 8 down, twice over
        const Mat3 tipped = Mul(RotY(0.3f), RotX(1.2f));                // landing at an angle: the least turn, the thin way up or down
        const Mat3 l2 = LyingTurn(tipped, lo, hi);
        CHECK(std::fabs(std::fabs(Column(l2, 0).z) - 1) < 1e-4f);
        CHECK(LyingTurn(lying, lo, hi).m[2][0] == lying.m[2][0]);       // flat already: as it is
    }
    {   // bPullOut: held, the magazine's free in the well for the hand; let go before the hand has it, it drops.
        Hold h;
        HoldStep e = EjectHold(h, true, false);
        CHECK(e.press && e.held);
        e = EjectHold(h, true, false);
        CHECK(!e.press && e.held);
        e = EjectHold(h, false, false);
        CHECK(!e.press && !e.held);
        e = EjectHold(h, true, true);                                    // something to activate: it's the game's
        CHECK(!e.press && !e.held);
        CHECK(!EjectHold(h, true, false).held);                          // still the same press
    }
    const auto pulled = [](int count, bool lose) {
        Frame f = base(count); f.pullOut = true; f.loseDropped = lose;
        return f;
    };
    {   // Freed and dropped: with bLoseDropped its rounds leave the inventory as it's freed, and aren't put back.
        Gun g; Frame f = pulled(8, true);
        Update(g, f);
        f.eject = f.ejectHeld = true;
        Step s = Update(g, f);
        CHECK(s.loose && !s.eject && g.phase == Phase::Loose && s.setCount == 1 && s.removeRounds == 7 && g.magazine == 7 && g.taken == 7);
        f = pulled(1, true); f.ejectHeld = true;
        CHECK(Update(g, f).setCount == -1 && g.phase == Phase::Loose);  // waits for the hand
        f.ejectHeld = false;
        s = Update(g, f);
        CHECK(s.eject && g.phase == Phase::Out && s.addRounds == 0 && g.taken == 0);
    }
    {   // Without bLoseDropped nothing moves in the inventory.
        Gun g; Frame f = pulled(8, false);
        Update(g, f);
        f.eject = f.ejectHeld = true;
        const Step s = Update(g, f);
        CHECK(s.loose && s.removeRounds == 0 && g.magazine == 7 && g.taken == 0);
    }
    {   // Empty: it drops at once.
        Gun g; Frame f = pulled(1, true);
        Update(g, f);
        f.eject = f.ejectHeld = true;
        const Step s = Update(g, f);
        CHECK(s.eject && !s.loose && g.phase == Phase::Out && s.removeRounds == 0 && s.setCount == 1);
    }
    {   // Pulled out by the hand, stowed over the shoulder: what's in it goes back.
        Gun g; Frame f = pulled(8, true);
        Update(g, f);
        f.eject = f.ejectHeld = true;
        Update(g, f);
        f = pulled(1, true); f.ejectHeld = true; f.grip = true;        // the grip, but not at the magazine
        Update(g, f);
        CHECK(g.phase == Phase::Loose);
        f.grip = false; Update(g, f);
        f.grip = true; f.atMagazine = true;
        Step s = Update(g, f);
        CHECK(s.pull && g.phase == Phase::Held && g.magazine == 7);
        f.ejectHeld = false; f.atMagazine = false;                      // the button doesn't matter now
        CHECK(Update(g, f).addRounds == 0 && g.phase == Phase::Held);
        f.grip = false; f.atShoulder = true;
        s = Update(g, f);
        CHECK(s.stow && !s.drop && s.addRounds == 7 && g.phase == Phase::Out && g.taken == 0);
    }
    {   // Pulled out and let go of anywhere else: it drops, with what's in it.
        Gun g; Frame f = pulled(8, true);
        Update(g, f);
        f.eject = f.ejectHeld = true; Update(g, f);
        f = pulled(1, true); f.ejectHeld = true; f.grip = true; f.atMagazine = true; Update(g, f);
        f.grip = false;
        const Step s = Update(g, f);
        CHECK(s.drop && !s.stow && s.addRounds == 0 && g.phase == Phase::Out);
    }
    {   // Pulled out and put back in: it goes in with what it held, not a fresh load.
        Gun g; Frame f = pulled(8, true);
        Update(g, f);
        f.eject = f.ejectHeld = true; Update(g, f);
        f = pulled(1, true); f.grip = true; f.atMagazine = true; f.ejectHeld = true; Update(g, f);
        f.atWell = true;
        const Step s = Update(g, f);
        CHECK(s.insert && s.addRounds == 7 && s.setCount == 8 && g.phase == Phase::In);
    }
    {   // A fresh one with bLoseDropped: its rounds leave as it's taken, go back as it's seated; fumbled, they're lost.
        Gun g; Frame f = pulled(1, true);
        Update(g, f);
        f.eject = true; f.ejectHeld = false; f.count = 1;
        Update(g, f);                                                    // empty: dropped
        f = pulled(1, true); f.grip = true; f.atShoulder = true;
        Step s = Update(g, f);
        CHECK(s.take && s.removeRounds == 12 && g.magazine == 12);
        f.atShoulder = false; f.atWell = true;
        s = Update(g, f);
        CHECK(s.insert && s.addRounds == 12 && s.setCount == 13);
        Gun h; Frame k = pulled(1, true);
        Update(h, k);
        k.eject = true; Update(h, k);
        k = pulled(1, true); k.grip = true; k.atShoulder = true; Update(h, k);
        k.grip = false; k.atShoulder = false;
        s = Update(h, k);
        CHECK(s.drop && s.addRounds == 0);
    }
    {   // The gun put away, or the game's reload, with one out: what was taken goes back, and the gun comes back with its well empty.
        Gun g; Frame f = pulled(8, true);
        Update(g, f);
        f.eject = f.ejectHeld = true; Update(g, f);
        CHECK(Keep(g).phase == Phase::Out);
        const Step s = Update(g, Frame{});
        CHECK(s.restore && s.addRounds == 7);
        Gun r; Frame k = pulled(8, true);
        Update(r, k);
        k.eject = k.ejectHeld = true; Update(r, k);
        k = pulled(12, true); k.ejectHeld = true;
        const Step back = Update(r, k);
        CHECK(back.gameReload && back.addRounds == 7 && r.phase == Phase::In && r.taken == 0);
    }
    {   // bPullOut off: over the shoulder is just somewhere to drop it.
        Gun g; Frame f = base(1);
        Update(g, f);
        f.eject = true; Update(g, f);
        f = base(1); f.grip = true; f.atShoulder = true; Update(g, f);
        f.grip = false;
        CHECK(Update(g, f).drop);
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
        // plugin|id entries, beside hex: the Heavy Incinerator from a light plugin, loaded as FE 012 809.
        const char* heavy = "ccbgsfo4116-heavyflamer.esl|000809";
        CHECK(!Manual("*", "E5881,ccbgsfo4116-heavyflamer.esl|000809", 0xFE012809, heavy));
        CHECK(!Manual("*", "E5881, CCBGSFO4116-HeavyFlamer.esl | 809", 0xFE012809, heavy));
        CHECK(!Manual("*", "E5881,ccbgsfo4116-heavyflamer.esl|000809", 0xE5881, "fallout4.esm|0e5881"));
        CHECK(Manual("*", "E5881,ccbgsfo4116-heavyflamer.esl|000809", 0x4822, "fallout4.esm|004822"));
        CHECK(Manual("4822,dlccoast.esm|025fc4", "", 0x04025FC4, "dlccoast.esm|025fc4"));
        CHECK(Manual("4822,dlccoast.esm|025fc4", "", 0x4822, "fallout4.esm|004822"));
        CHECK(!Manual("4822,dlccoast.esm|025fc4", "", 0x0E025FC4, "dlcnukaworld.esm|025fc4"));
        // A hex entry names the running id only, and a key names the plugin and its own id only.
        CHECK(Manual("*", "809", 0xFE012809, heavy));
        CHECK(Manual("*", "fallout4.esm|000809", 0x809, heavy));
        CHECK(!Manual("*", "fallout4.esm|000809", 0x809, "fallout4.esm|000809"));
        CHECK(Manual("4822", "", 0x4822, ""));
        CHECK(!Manual("dlccoast.esm|025fc4", "", 0x04025FC4, ""));
        CHECK(Listed("dlccoast.esm|025fc4,*", 0, "") && !Listed("", 0x4822, "fallout4.esm|004822"));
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
        const char* table = "463F:C7D65,C7D66,C7D67,C7D68|DC8E7:E1F60,DDB83,,DDB84|nope:1|:2";
        CHECK(GunSoundsFor(table, fallback, 0x463F, "").value().boltClose == 0xC7D68);
        CHECK(GunSoundsFor(table, fallback, 0xDC8E7, "").value().boltOpen == 3);   // left blank: the default's
        CHECK(!GunSoundsFor(table, fallback, 0x4822, "fallout4.esm|004822"));
        CHECK(!GunSoundsFor(table, fallback, 0, "") && !GunSoundsFor(table, fallback, 0, "nope|000001"));   // "nope" and "" aren't guns
        CHECK(!GunSoundsFor("", fallback, 0x463F, ""));
        // A gun as plugin|id, as sWeapons takes it, among hex ones: found by its key, whatever the case and leading zeros, not by its form.
        const char* both = "463F:A,B,C,D|DLCCoast.esm|25FC4:E,,F,0|ccsbjfo4003-grenade.esl|000071:7,8,9,A";
        const auto radium = GunSoundsFor(both, fallback, 0x04025FC4, "dlccoast.esm|025fc4");
        CHECK(radium && radium->magOut == 0xE && radium->magIn == 2 && radium->boltOpen == 0xF && radium->boltClose == 0);
        CHECK(!GunSoundsFor(both, fallback, 0x04025FC4, ""));
        CHECK(GunSoundsFor(both, fallback, 0xFE001071, "ccsbjfo4003-grenade.esl|000071").value().magOut == 7);
        CHECK(GunSoundsFor(both, fallback, 0x463F, "fallout4.esm|00463f").value().magOut == 0xA);   // the hex entry, by its form
        CHECK(!GunSoundsFor("fallout4.esm|00463f:A,B,C,D", fallback, 0x463F, ""));               // a key needs a key
        CHECK(GunSoundsFor("463F:A|463F:B", fallback, 0x463F, "").value().magOut == 0xB);       // the last one counts
        CHECK(!GunSoundsFor("nope|463F:A", fallback, 0x463F, ""));   // a gun runs to its ':', so this is a key, and not one that's found
        // Sounds as plugin|id, the lookup standing in for the data handler: the Far Harbor sounds at load slot 03, nothing else found.
        const SoundLookup lookup = [](std::string_view a_plugin, std::uint32_t a_id, void* a_asked) -> std::uint32_t {
            ++*static_cast<int*>(a_asked);
            return a_plugin == "dlccoast.esm" && (a_id & 0xFFFFFF) >= 0x05D42D && (a_id & 0xFFFFFF) <= 0x05D430 ? 0x03000000 | a_id : 0;
        };
        int asked = 0;
        const auto named = SoundsFrom("dlccoast.esm|05d430, dlccoast.esm|05D42F ,,nope.esm|1", fallback, lookup, &asked);
        CHECK(named.magOut == 0x0305D430 && named.magIn == 0x0305D42F && named.boltOpen == 3 && named.boltClose == 4 && asked == 3);   // not found: the default
        CHECK(SoundsFrom("dlccoast.esm|05d430", fallback).magOut == 1);                // no lookup: the default
        CHECK(SoundsFrom("|05d430,dlccoast.esm|,dlccoast.esm|xyz", fallback, lookup, &asked).magOut == 1 && asked == 3);   // not names: not asked
        // Where a gun's sounds end: a '|' after a '.' in the place is the sound's; the next is the next gun's.
        CHECK(SoundsEnd("A,B,C,D|463F:E") == 7 && SoundsEnd("A,B") == std::string_view::npos);
        CHECK(SoundsEnd("a.esm|1,B,C,a.esm|4|463F:E") == 19 && SoundsEnd("a.esm|1|b.esm|2:X") == 7);
        const char* named2 = "dlccoast.esm|025fc4:dlccoast.esm|05d430,dlccoast.esm|05d42f,dlccoast.esm|05d42e,dlccoast.esm|05d42d|463F:A,B,C,D|"
                             "dlcnukaworld.esm|033b60:,dlccoast.esm|05d42f";
        asked = 0;
        const auto radium2 = GunSoundsFor(named2, fallback, 0x03025FC4, "dlccoast.esm|025fc4", lookup, &asked);
        CHECK(radium2 && radium2->magOut == 0x0305D430 && radium2->boltClose == 0x0305D42D && asked == 4);
        CHECK(GunSoundsFor(named2, fallback, 0x463F, "fallout4.esm|00463f", lookup, &asked).value().boltClose == 0xD);
        const auto handmade = GunSoundsFor(named2, fallback, 0x06033B60, "dlcnukaworld.esm|033b60", lookup, &asked);
        CHECK(handmade && handmade->magOut == 1 && handmade->magIn == 0x0305D42F);
    }
    {   // sCellWeapons: a gun, its cell's shape, and the way it runs out.
        CellEntry cell;
        const char* list = "fallout4.esm|09983b:LaserRifleMicrofusionCell, fallout4.esm|100ae9 : PlasmaCellMagazine : -X,fallout4.esm|01f669:Minigun_AmmoDrum:y";
        CHECK(CellOf(list, "fallout4.esm|09983b", cell) && cell.shape == "LaserRifleMicrofusionCell" && !cell.way);
        CHECK(CellOf(list, "Fallout4.esm|100AE9", cell) && cell.shape == "PlasmaCellMagazine" && cell.way && cell.down.x == -1 && cell.down.y == 0 && cell.down.z == 0);
        CHECK(CellOf(list, "fallout4.esm|01f669", cell) && cell.down.x == 0 && cell.down.y == 1 && cell.down.z == 0);
        CHECK(!CellOf(list, "fallout4.esm|004822", cell) && !CellOf("", "fallout4.esm|09983b", cell));
        CHECK(!CellOf("fallout4.esm|09983b:", "fallout4.esm|09983b", cell));            // no shape
        CHECK(!CellOf("fallout4.esm|09983b:Cell:w", "fallout4.esm|09983b", cell));      // not an axis
        CHECK(!CellOf("fallout4.esm|09983b:Cell:-xy", "fallout4.esm|09983b", cell));
        CHECK(NameStarts("LaserRifleMicrofusionCell:0", "laserriflemicrofusioncell") && !NameStarts("Cell", "CellCore") && !NameStarts("x", ""));
    }
    {   // sMagazineWays: a gun's magazine out of the gun another way than -z, the Assault Rifle's to its left.
        ngvr::math::Vec3 down{ 0, 0, -1 };
        CHECK(MagazineWayOf("fallout4.esm|00463f:-x", "Fallout4.esm|00463F", down));
        CHECK((down.x == -1 && down.y == 0 && down.z == 0));
        down = { 0, 0, -1 };
        CHECK(MagazineWayOf("fallout4.esm|004822:z, fallout4.esm|00463f : +Y", "fallout4.esm|00463f", down));
        CHECK((down.x == 0 && down.y == 1 && down.z == 0));
        down = { 0, 0, -1 };
        CHECK(!MagazineWayOf("fallout4.esm|00463f:-x", "fallout4.esm|004822", down));
        CHECK(!MagazineWayOf("fallout4.esm|00463f:sideways", "fallout4.esm|00463f", down));
        CHECK(!MagazineWayOf("", "fallout4.esm|00463f", down));
        CHECK((down.x == 0 && down.y == 0 && down.z == -1));
    }
    {   // PlaceOf, [Hands] sTwoHandGrips: the Minigun's left rear handle, a point or a stretch.
        ngvr::math::Vec3 at{ 9, 9, 9 }, to{ 9, 9, 9 };
        CHECK(PlaceOf("fallout4.esm|01f669:-20.7 1.8 0.7", "Fallout4.esm|01F669", at, to));
        CHECK((std::fabs(at.x + 20.7f) < 1e-4f && std::fabs(at.y - 1.8f) < 1e-4f && std::fabs(at.z - 0.7f) < 1e-4f));
        CHECK((to.x == at.x && to.y == at.y && to.z == at.z));   // a point: both ends the same
        CHECK(PlaceOf("fallout4.esm|00463f:1 2 3, fallout4.esm|01f669 : 4 5 6 ", "fallout4.esm|01f669", at, to));
        CHECK((at.x == 4 && at.y == 5 && at.z == 6 && to.x == 4 && to.y == 5 && to.z == 6));
        CHECK(PlaceOf("fallout4.esm|01f669:-20.7 1.8 0.7 -20.7 11.8 0.7", "fallout4.esm|01f669", at, to));
        CHECK((std::fabs(at.y - 1.8f) < 1e-4f && std::fabs(to.y - 11.8f) < 1e-4f && std::fabs(to.x + 20.7f) < 1e-4f));
        at = to = { 9, 9, 9 };
        CHECK(!PlaceOf("fallout4.esm|01f669:-20.7 1.8", "fallout4.esm|01f669", at, to));      // two numbers
        CHECK(!PlaceOf("fallout4.esm|01f669:1 2 3 4", "fallout4.esm|01f669", at, to));       // four
        CHECK(!PlaceOf("fallout4.esm|01f669:1 2 3 4 5 6 7", "fallout4.esm|01f669", at, to)); // seven
        CHECK(!PlaceOf("fallout4.esm|01f669:1 2 3", "fallout4.esm|00463f", at, to));         // not listed
        CHECK(!PlaceOf("", "fallout4.esm|01f669", at, to));
        CHECK((at.x == 9 && at.y == 9 && at.z == 9 && to.x == 9));
    }
    {   // sGraphEvents: the Acid Soaker's graph told it's reloaded, its events in order.
        std::vector<std::string> events{ "kept" };
        CHECK(GraphEventsOf("dlcnukaworld.esm|007bc6:weaponFireEffect/reloadComplete", "DLCNukaWorld.esm|007BC6", events));
        CHECK((events.size() == 2 && events[0] == "weaponFireEffect" && events[1] == "reloadComplete"));
        CHECK(GraphEventsOf("fallout4.esm|004822:a, dlcnukaworld.esm|007bc6 : one / two ", "dlcnukaworld.esm|007bc6", events));
        CHECK((events.size() == 2 && events[0] == "one" && events[1] == "two"));
        events = { "kept" };
        CHECK(!GraphEventsOf("dlcnukaworld.esm|007bc6:weaponFireEffect", "fallout4.esm|004822", events));
        CHECK(!GraphEventsOf("dlcnukaworld.esm|007bc6: / ", "dlcnukaworld.esm|007bc6", events));
        CHECK(!GraphEventsOf("", "dlcnukaworld.esm|007bc6", events));
        CHECK((events.size() == 1 && events[0] == "kept"));
    }
    {   // sGateShifts: the Broadsider's ball goes in on top of the barrel, 12 units back and 9 up from its seat; three numbers or none.
        ngvr::math::Vec3 shift{ 5, 5, 5 };
        CHECK(GateShiftOf("fallout4.esm|0fd11b:0/-12/9", "Fallout4.esm|0FD11B", shift) && shift.x == 0 && shift.y == -12 && shift.z == 9);
        CHECK(GateShiftOf("fallout4.esm|004822:1/2/3, dlccoast.esm|010b81: -6.5/-14/5 ", "dlccoast.esm|010b81", shift));
        CHECK((shift.x == -6.5f && shift.y == -14 && shift.z == 5));
        shift = { 5, 5, 5 };
        CHECK(!GateShiftOf("fallout4.esm|0fd11b:0/-12/9", "fallout4.esm|004822", shift));
        CHECK(!GateShiftOf("fallout4.esm|0fd11b:0/28", "fallout4.esm|0fd11b", shift));
        CHECK(!GateShiftOf("fallout4.esm|0fd11b:0/-12/9/1", "fallout4.esm|0fd11b", shift));
        CHECK(!GateShiftOf("fallout4.esm|0fd11b", "fallout4.esm|0fd11b", shift) && !GateShiftOf("", "fallout4.esm|0fd11b", shift));
        CHECK((shift.x == 5 && shift.y == 5 && shift.z == 5));
    }
    {   // A way as three numbers: the Baseball Launcher's can, up and right at 45 degrees; '/' as a space; zero or junk refused.
        ngvr::math::Vec3 down{ 0, 0, -1 };
        CHECK(ParseWay("0.71 0 0.71", down) && std::fabs(down.x - 0.7071f) < 1e-3f && down.y == 0 && std::fabs(down.z - 0.7071f) < 1e-3f);
        CHECK(ParseWay(" 1/0/1 ", down) && std::fabs(down.x - 0.7071f) < 1e-3f);
        CHECK(ParseWay("-Z", down) && down.x == 0 && down.y == 0 && down.z == -1);
        CHECK(!ParseWay("0 0 0", down) && !ParseWay("1 2", down) && !ParseWay("1 2 3 4", down) && !ParseWay("w", down) && !ParseWay("", down));
        CHECK(down.z == -1);
        CellEntry cell;
        CHECK(CellOf("ccsbjfo4003-grenade.esl|000152:BaseballCan01:0.71 0 0.71", "ccsbjfo4003-grenade.esl|000152", cell) && cell.way
              && cell.shape == "BaseballCan01" && std::fabs(cell.down.z - 0.7071f) < 1e-3f);
        CHECK(CellOf("fallout4.esm|0e27bc:WeaponMagazineChild5:z", "fallout4.esm|0e27bc", cell) && cell.way && cell.down.z == 1);
    }
    {   // sWellMouths: a gun's mouth in units, 0 when not listed or not a number above 0; the last entry counts.
        const char* list = "fallout4.esm|0e5881:3, ccbgsfo4116-heavyflamer.esl|000809 : 2.5 ,fallout4.esm|004822:x,fallout4.esm|00463f:-1";
        CHECK(WellMouthOf(list, "fallout4.esm|0e5881") == 3.0f && WellMouthOf(list, "Fallout4.esm|0E5881") == 3.0f);
        CHECK(WellMouthOf(list, "ccbgsfo4116-heavyflamer.esl|000809") == 2.5f);
        CHECK(WellMouthOf(list, "fallout4.esm|004822") == 0 && WellMouthOf(list, "fallout4.esm|00463f") == 0 && WellMouthOf(list, "fallout4.esm|0d1eb0") == 0);
        CHECK(WellMouthOf("", "fallout4.esm|0e5881") == 0 && WellMouthOf("fallout4.esm|0e5881:3,fallout4.esm|0e5881:4", "fallout4.esm|0e5881") == 4.0f);
        // sCovers: node, degrees and way; the last entry for a gun counts, a broken one takes nothing.
        CoverEntry cover;
        const char* covers = "fallout4.esm|0ff995:WeaponExtra1:80:-z, dlcnukaworld.esm|01a5be : WeaponExtra1 : 45.5 : 0/1/0";
        CHECK(CoverOf(covers, "Fallout4.esm|0FF995", cover) && cover.node == "WeaponExtra1" && cover.degrees == 80.0f && cover.axis.z == -1 && cover.axis.x == 0);
        CHECK(CoverOf(covers, "dlcnukaworld.esm|01a5be", cover) && cover.degrees == 45.5f && cover.axis.y == 1);
        CHECK(!CoverOf(covers, "fallout4.esm|004822", cover) && !CoverOf("", "fallout4.esm|0ff995", cover));
        CHECK(!CoverOf("fallout4.esm|0ff995:WeaponExtra1:80", "fallout4.esm|0ff995", cover));
        CHECK(!CoverOf("fallout4.esm|0ff995:WeaponExtra1:far:-z", "fallout4.esm|0ff995", cover));
        CHECK(!CoverOf("fallout4.esm|0ff995::80:-z", "fallout4.esm|0ff995", cover));
        CHECK(!CoverOf("fallout4.esm|0ff995:WeaponExtra1:400:-z", "fallout4.esm|0ff995", cover));
        CHECK(!CoverOf("fallout4.esm|0ff995:WeaponExtra1:80:w", "fallout4.esm|0ff995", cover));
        CHECK(CoverOf("fallout4.esm|0ff995:A:10:x,fallout4.esm|0ff995:B:20:y", "fallout4.esm|0ff995", cover) && cover.node == "B" && cover.degrees == 20.0f);
        CHECK(!CoverOf("fallout4.esm|0ff995:A:10:x,fallout4.esm|0ff995:B:20", "fallout4.esm|0ff995", cover));
        // A shape's name with its own colon is the node: the degrees and the way are the last two fields (bCoverOnEject's lid).
        CHECK(CoverOf("fallout4.esm|221235:RailwayRifleLid:0:105:-x", "fallout4.esm|221235", cover) && cover.node == "RailwayRifleLid:0" &&
              cover.degrees == 105.0f && cover.axis.x == -1);
        // sCapacities: whole numbers of 1 or more, else the game's (0).
        const char* caps = "fallout4.esm|1025ac:1,fallout4.esm|004822:0.5,fallout4.esm|00463f:12";
        CHECK(CapacityOf(caps, "fallout4.esm|1025ac") == 1 && CapacityOf(caps, "fallout4.esm|00463f") == 12);
        CHECK(CapacityOf(caps, "fallout4.esm|004822") == 0 && CapacityOf(caps, "fallout4.esm|0e5881") == 0 && CapacityOf("", "fallout4.esm|1025ac") == 0);
        // The listed number, but not over a mod's unlimited 0 (Never Ending); the Flare Gun's record holds 0 too, so its 1 counts.
        CHECK(CapacityWith(6, 7, 6) == 6 && CapacityWith(6, 4, 6) == 6 && CapacityWith(0, 7, 6) == 7);
        CHECK(CapacityWith(6, 0, 6) == 0 && CapacityWith(1, 0, 0) == 1);
    }
    {   // sAmmoModelWeapons: a gun and its gate, WeaponMagazine if none is given.
        std::string gate;
        const char* list = "fallout4.esm|14d09e, fallout4.esm|0bd56f:FatManSled ,dlccoast.esm|010b81:";
        CHECK(AmmoModelOf(list, "fallout4.esm|14d09e", gate) && gate == "WeaponMagazine");
        CHECK(AmmoModelOf(list, "Fallout4.esm|0BD56F", gate) && gate == "FatManSled");
        CHECK(AmmoModelOf(list, "dlccoast.esm|010b81", gate) && gate == "WeaponMagazine");
        CHECK(!AmmoModelOf(list, "fallout4.esm|004822", gate) && !AmmoModelOf("", "fallout4.esm|14d09e", gate));
        bool whole = true;
        CHECK(AmmoModelOf(list, "fallout4.esm|14d09e", gate, &whole) && !whole);
        const char* all = "ccbgsfo4046-tescan.esl|000f99:CoreLight:ALL, dlcrobot.esm|0100b7: Panel02 : all ,fallout4.esm|0ddb7c::x";
        CHECK(AmmoModelOf(all, "ccbgsfo4046-tescan.esl|000f99", gate, &whole) && whole && gate == "CoreLight");
        CHECK(AmmoModelOf(all, "dlcrobot.esm|0100b7", gate, &whole) && whole && gate == "Panel02");
        CHECK(AmmoModelOf(all, "fallout4.esm|0ddb7c", gate, &whole) && !whole && gate == "WeaponMagazine");
        bool gun = true;   // "gun": a copy of what the gate holds in the gun's model, with or beside "all", any order
        CHECK(AmmoModelOf(all, "dlcrobot.esm|0100b7", gate, &whole, &gun) && whole && !gun);
        const char* guns = "fallout4.esm|0bd56f:WeaponMagazineChild2:gun,dlcrobot.esm|0100b7:Panel02: GUN :all,fallout4.esm|14d09e::gun,fallout4.esm|03f6f8:x:gunny";
        CHECK(AmmoModelOf(guns, "fallout4.esm|0bd56f", gate, &whole, &gun) && gun && !whole && gate == "WeaponMagazineChild2");
        CHECK(AmmoModelOf(guns, "dlcrobot.esm|0100b7", gate, &whole, &gun) && gun && whole && gate == "Panel02");
        CHECK(AmmoModelOf(guns, "fallout4.esm|14d09e", gate, &whole, &gun) && gun && !whole && gate == "WeaponMagazine");
        CHECK(AmmoModelOf(guns, "fallout4.esm|03f6f8", gate, &whole, &gun) && !gun && !whole && gate == "x");
        {   // "all": the cell in the hand is as many as there's room for and to spare, all in at once.
            Gun w;
            Frame a;
            a.weapon = 1; a.manual = true; a.single = true; a.cell = true; a.whole = true; a.capacity = 15; a.count = 3; a.carried = 10;
            Update(w, a);
            CHECK(w.whole);
            a.grip = true; a.atShoulder = true;
            Step st = Update(w, a);
            CHECK(st.take && w.magazine == 7);                                  // 12 of room, 7 to spare
            a.atShoulder = false; a.atWell = true;
            st = Update(w, a);
            CHECK(st.insert && st.setCount == 10);
            Gun n;
            a = {};
            a.weapon = 1; a.manual = true; a.single = true; a.cell = true; a.capacity = 15; a.count = 3; a.carried = 10;
            Update(n, a);
            a.grip = true; a.atShoulder = true;
            CHECK(Update(n, a).take && n.magazine == 1 && !n.whole);           // without it, one
        }
        // Loaded a round at a time with no chamber, lever or bolt: each round goes straight into the count, up to the capacity.
        Gun g;
        Frame f;
        f.weapon = 1; f.manual = true; f.single = true; f.cell = true; f.count = 0; f.capacity = 1; f.carried = 10;
        Update(g, f);
        CHECK(g.single && g.cell && RoundRoom(g, 0, 1, true) == 1);
        f.grip = true; f.atShoulder = true;
        Update(g, f);
        CHECK(g.phase == Phase::Held);
        f.atShoulder = false; f.atWell = true;
        const Step in = Update(g, f);
        CHECK(in.insert && in.setCount == 1 && g.waiting < 0 && !SlideWanted(g));
        f.count = 1; f.atWell = false; f.grip = false;
        Update(g, f);
        f.grip = true; f.atShoulder = true;
        Update(g, f);
        CHECK(g.phase == Phase::In && RoundRoom(g, 1, 1, true) == 0);   // full: no round taken
    }
    {   // A cell has no chamber: all of it leaves, and seated it fires at once, as full as the capacity.
        Gun g;
        Frame f;
        f.weapon = 1; f.manual = true; f.cell = true; f.count = 30; f.capacity = 30; f.carried = 100;
        Update(g, f);
        CHECK(g.cell && !g.chambered && !g.locked && !SlideWanted(g));
        f.count = 0;
        Update(g, f);   // fired dry: not locked back, since there's nothing to rack
        CHECK(!g.locked && !SlideWanted(g));
        f.count = 5;
        Update(g, f);   // the game's reload
        CHECK(!g.chambered);
        f.eject = true;
        const Step out = Update(g, f);
        CHECK(out.setCount == 0 && g.phase == Phase::Out);   // all five left with it
        f.eject = false; f.count = 0; f.grip = true; f.atShoulder = true; f.carried = 95;
        Update(g, f);
        CHECK(g.phase == Phase::Held && g.magazine == 30);
        f.atShoulder = false; f.atWell = true;
        const Step in = Update(g, f);
        CHECK(in.insert && in.setCount == 30 && g.waiting < 0 && !SlideWanted(g));
        Kept k = Keep(g);
        Gun again;
        again.cell = true;
        CHECK(Restore(again, k, 30, 95) == 30 && !again.chambered && !again.locked);
        k.count = 0;
        Gun empty;
        empty.cell = true;
        CHECK(Restore(empty, k, 30, 95) == 0 && !empty.locked && !SlideWanted(empty));
    }
    {   // The eject button, by name.
        Button b;
        CHECK(ButtonFrom("RightA", b) && b.hand == 1 && b.bit == 1);
        CHECK(ButtonFrom("LeftB", b) && b.hand == 0 && b.bit == 2);
        CHECK(ButtonFrom("RightStick", b) && b.hand == 1 && b.bit == 16);
        Button p, q;
        CHECK(ButtonPairFrom("RightA,LeftA", p, q) && p.hand == 1 && p.bit == 1 && q.hand == 0 && q.bit == 1);
        CHECK(ButtonPairFrom("LeftB , RightStick", p, q) && p.hand == 0 && p.bit == 2 && q.hand == 1 && q.bit == 16);
        CHECK(!ButtonPairFrom("RightA", p, q) && !ButtonPairFrom("RightA,Nope", p, q));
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
    {   // sSingleWeapons: plugin|id, as NGVR-Weapons.ini names weapons.
        const char* list = "dlccoast.esm|02c8b0, DLCCoast.esm|2F835 ,dlccoast.esm|04d39b";
        CHECK(OnKeys(list, "dlccoast.esm|02c8b0") && OnKeys(list, "dlccoast.esm|02f835") && OnKeys(list, "DLCCOAST.ESM|04D39B"));
        CHECK(!OnKeys(list, "dlccoast.esm|02c8b1") && !OnKeys(list, "fallout4.esm|02c8b0") && !OnKeys(list, "") && !OnKeys("", "dlccoast.esm|02c8b0"));
        CHECK(!OnKeys("dlccoast.esm", "dlccoast.esm|02c8b0") && !OnKeys(list, "dlccoast.esm|"));
    }
    // [Reload] bSingleRounds: the lever-action rifle, 5 in the tube and one more in the chamber.
    const auto single = [](int count, bool lose) { Frame f; f.weapon = 9; f.manual = true; f.single = true; f.count = count; f.carried = 100; f.capacity = 5; f.loseDropped = lose; return f; };
    {   // Topped up behind a chambered round: each goes straight into the count; with bLoseDropped it leaves the inventory as it's taken and comes back as it goes in.
        Gun g; Frame f = single(3, true);
        Update(g, f);
        CHECK(g.single && g.chambered && RoundRoom(g, 3, 5, true) == 3);
        f.grip = true; f.atShoulder = true;
        Step s = Update(g, f);
        CHECK(s.take && s.removeRounds == 1 && g.phase == Phase::Held && g.magazine == 1);
        f.atShoulder = false; f.atWell = true;
        s = Update(g, f);
        CHECK(s.insert && s.addRounds == 1 && s.setCount == 4 && g.phase == Phase::In && g.magazine == 0 && !SlideWanted(g));
        f = single(4, true); f.grip = true; f.atWell = true;   // still at the gate with the grip down: nothing more till a new press at the shoulder
        CHECK(!Update(g, f).take && g.phase == Phase::In);
    }
    {   // Fired dry: rounds wait in the tube, the count stays 0, and the lever brings them up.
        Gun g; Frame f = single(1, false);
        Update(g, f);
        f.count = 0; Update(g, f);
        CHECK(g.locked && !g.chambered && SlideWanted(g));
        for (int i = 1; i <= 3; ++i) {
            f = single(0, false); f.grip = false; Update(g, f);
            f.grip = true; f.atShoulder = true;
            Step s = Update(g, f);
            CHECK(s.take && s.removeRounds == 0);
            f.atShoulder = false; f.atWell = true;
            s = Update(g, f);
            CHECK(s.insert && s.setCount == -1 && s.addRounds == 0 && g.waiting == i);
        }
        CHECK(Racked(g) == 3 && g.chambered && !g.locked && g.last == 3);
        f = single(3, false);
        CHECK(!Update(g, f).gameReload && RoundRoom(g, 3, 5, true) == 3);
    }
    {   // Full, or nothing to spare: no round is taken.
        Gun g; Frame f = single(6, false);
        Update(g, f);
        f.grip = true; f.atShoulder = true;
        CHECK(!Update(g, f).take && g.phase == Phase::In);
        Gun h; f = single(5, false); f.extraInChamber = false;
        Update(h, f);
        f.grip = true; f.atShoulder = true;
        CHECK(!Update(h, f).take);
        Gun k; f = single(2, false); f.carried = 2;
        Update(k, f);
        f.grip = true; f.atShoulder = true;
        CHECK(!Update(k, f).take);
        Gun w; f = single(0, false); w.weapon = 9; w.single = true; w.locked = true; w.waiting = 2; f.carried = 2;   // the two waiting in the tube are the two carried
        f.grip = true; f.atShoulder = true;
        CHECK(SpareRounds(w, 0, 2) == 0 && !Update(w, f).take);
    }
    {   // Let go of: over the shoulder it's put back, anywhere else it drops and with bLoseDropped it's lost. The eject button does nothing.
        Gun g; Frame f = single(2, true);
        Update(g, f);
        f.eject = true;
        Step s = Update(g, f);
        CHECK(!s.eject && !s.loose && s.setCount == -1 && g.phase == Phase::In);
        f = single(2, true); f.grip = true; f.atShoulder = true;
        CHECK(Update(g, f).removeRounds == 1);
        f.grip = false;
        s = Update(g, f);
        CHECK(s.stow && s.addRounds == 1 && g.phase == Phase::In && g.taken == 0);
        f.grip = true;
        CHECK(Update(g, f).take);
        f.grip = false; f.atShoulder = false;
        s = Update(g, f);
        CHECK(s.drop && s.addRounds == 0 && g.phase == Phase::In);
        // Put away with a round in the hand: it goes back, and the gun comes back as it was, not with a magazine out.
        f = single(2, true); f.grip = true; f.atShoulder = true;
        Update(g, f);
        CHECK(g.phase == Phase::Held && Keep(g).phase == Phase::In);
        f = Frame{};
        s = Update(g, f);
        CHECK(s.addRounds == 1);
    }
    // [Reload] bWorkLever: the lever worked after every shot by the wrist, both hands on the gun.
    {   // The stroke: down past 0.9 and back under 0.15 works it; let go after the full stroke also does; part of the way doesn't.
        Lever l;
        CHECK(!StepLever(l, true, 0.5f).reachedBack && !StepLever(l, true, 0).worked);
        CHECK(StepLever(l, true, 0.95f).reachedBack && !StepLever(l, true, 1.4f).reachedBack && l.share == 1);
        CHECK(!StepLever(l, true, 0.3f).worked && StepLever(l, true, 0.1f).worked && !l.back);
        StepLever(l, true, 1);
        CHECK(StepLever(l, false, 1).worked && l.share == 0);
        CHECK(!StepLever(l, false, 1).worked && !StepLever(l, true, std::nanf("")).reachedBack);
    }
    {   // [Reload] bWorkPump: the off hand back 7.6 of a forend's 8 cm is the full stroke; pushed home past where it took hold, it's worked.
        // Back 4 cm and home again isn't; nor is the hand going forward first. No travel: no stroke.
        Lever l;
        const float travel = 8 * 1.4287f;
        CHECK(!StepLever(l, true, PumpShare(-3, travel)).reachedBack && l.share == 0);
        CHECK(!StepLever(l, true, PumpShare(4 * 1.4287f, travel)).reachedBack && !StepLever(l, true, PumpShare(0, travel)).worked);
        CHECK(StepLever(l, true, PumpShare(7.6f * 1.4287f, travel)).reachedBack);
        CHECK(StepLever(l, true, PumpShare(-1, travel)).worked && !l.back && l.share == 0);
        CHECK(PumpShare(5, 0) == 0);
    }
    const auto lever = [&](int count, bool lose) { Frame f = single(count, lose); f.cocking = true; return f; };
    {   // Each shot leaves it to be worked: the trigger's withheld, a round goes into the tube in the count, and the lever chambers it.
        Gun g; Frame f = lever(5, true);
        Update(g, f);
        CHECK(g.chambered && !TriggerWithheld(g, 5, true));
        f.count = 4; Update(g, f);
        CHECK(!g.chambered && !g.locked && TriggerWithheld(g, 4, true) && !TriggerWithheld(g, 4, false) && RoundRoom(g, 4, 5, true) == 1);
        f.grip = true; f.atShoulder = true;
        CHECK(Update(g, f).take);
        f.atShoulder = false; f.atWell = true;
        Step s = Update(g, f);
        CHECK(s.insert && s.setCount == 5 && g.waiting == -1 && !g.chambered && RoundRoom(g, 5, 5, true) == 0);
        Cocking c = Cocked(g, 5, true);
        CHECK(c.chambered && !c.thrown && c.setCount == -1 && g.chambered && !TriggerWithheld(g, 5, true) && RoundRoom(g, 5, 5, true) == 1);
        // Worked again with that round chambered: it's thrown out, the next fed, and with bLoseDropped it's gone.
        c = Cocked(g, 5, true);
        CHECK(c.thrown && c.setCount == 4 && c.removeRounds == 1 && g.chambered && g.last == 4);
        f = lever(4, true);
        CHECK(!Update(g, f).gameReload && g.chambered);
        CHECK(Cocked(g, 1, false).removeRounds == 0 && !g.chambered && g.locked);   // the last one out: empty
    }
    {   // bEmptyTubeCounts: fed into the emptied gun, the round's in the count at once; the trigger's held till the lever chambers it.
        Gun g; Frame f = lever(1, false);
        f.emptyCounts = true;
        Update(g, f);
        f.count = 0; Update(g, f);
        f.grip = true; f.atShoulder = true; Update(g, f);
        f.atShoulder = false; f.atWell = true;
        Step s = Update(g, f);
        CHECK(s.insert && s.setCount == 1 && g.waiting == -1 && !g.chambered);
        f.count = 1; f.atWell = false; f.grip = false; Update(g, f);
        CHECK(TriggerWithheld(g, 1, true));
        f.grip = true; f.atShoulder = true; Update(g, f);
        f.atShoulder = false; f.atWell = true;
        CHECK(Update(g, f).setCount == 2);   // the second the same
        Cocking c = Cocked(g, 2, false);
        CHECK(c.chambered && c.setCount == -1 && g.chambered && !g.locked && !TriggerWithheld(g, 2, true));
        f = single(0, false);   // without the lever worked by hand, it still waits for it
        f.emptyCounts = true;
        Gun n; n.weapon = 9; n.single = true; n.locked = true;
        f.grip = true; f.atShoulder = true; Update(n, f);
        f.atShoulder = false; f.atWell = true;
        CHECK(Update(n, f).setCount == -1 && n.waiting == 1);
    }
    {   // The last shot leaves it empty, as before: rounds fed wait in the tube, and the lever brings them up.
        Gun g; Frame f = lever(1, false);
        Update(g, f);
        f.count = 0; Update(g, f);
        CHECK(g.locked && !g.chambered && !TriggerWithheld(g, 0, true));
        f.grip = true; f.atShoulder = true; Update(g, f);
        f.atShoulder = false; f.atWell = true;
        CHECK(Update(g, f).insert && g.waiting == 1);
        Cocking c = Cocked(g, 0, false);
        CHECK(c.setCount == 1 && c.chambered && g.chambered && !g.locked);
        Gun e; e.single = true; e.locked = true;
        CHECK(Cocked(e, 0, true).setCount == -1 && e.locked);   // nothing in it: nothing happens
    }
    {   // bHammerThumbStroke: the thumb reaches the spur with the hammer down, draws it back, and goes back to the grip.
        CHECK(!StrokeAt(-0.1f, 0.1f, 0.1f, 0.1f).on && !StrokeAt(0.31f, 0.1f, 0.1f, 0.1f).on);
        const ThumbStroke reach = StrokeAt(0.05f, 0.1f, 0.1f, 0.1f), pull = StrokeAt(0.15f, 0.1f, 0.1f, 0.1f), back = StrokeAt(0.25f, 0.1f, 0.1f, 0.1f);
        CHECK(reach.on && reach.hammer == 0 && std::fabs(reach.thumb - 0.5f) < 1e-5f);
        CHECK(pull.on && pull.thumb == 1 && std::fabs(pull.hammer - 0.5f) < 1e-5f);
        CHECK(back.on && back.hammer == 1 && std::fabs(back.thumb - 0.5f) < 1e-5f);
        CHECK(StrokeAt(0.0f, 0.0f, 0.1f, 0.1f).on && StrokeAt(0.0f, 0.0f, 0.1f, 0.1f).thumb == 1);   // no reach: on the spur at once
        Farthest f;
        f.Add({ 0, 1, 0 }); f.Add({ 0, -2, 1 }); f.Add({ 0.5f, 0, 0 });
        CHECK(f.Found() && f.points == 3 && f.at.y == -2);
    }
    {   // Put away unworked, it comes back unworked; without bWorkLever a shot leaves the next round chambered.
        Gun g; Frame f = lever(5, false);
        Update(g, f);
        f.count = 4; Update(g, f);
        Gun h; h.single = true;
        CHECK(Restore(h, Keep(g), 5, 50) == 4 && !h.chambered && !h.locked && TriggerWithheld(h, 4, true));
        Gun k; f = single(5, false); Update(k, f);
        f.count = 4; Update(k, f);
        CHECK(k.chambered);
    }
    // [Reload] bBoltGrabAtHandle: the knob is the point farthest from the bolt's own y, however far along it.
    {
        BoltHandle h;
        CHECK(!h.Found() && h.FromLine() == 0);
        h.Add({ 0, 0, 0 });
        CHECK(!h.Found());                    // on the line: no handle
        h.Add({ 0.5f, 12, 0.5f });             // far along, near the line: the bolt's body
        h.Add({ 3, -4, -1 });                  // the knob, out to the side
        h.Add({ 1, -30, 2 });
        CHECK(h.Found() && h.at.x == 3 && h.at.y == -4 && h.at.z == -1 && h.points == 4);
        CHECK(std::fabs(h.FromLine() - std::sqrt(10.0f)) < 1e-5f);
    }
    // [Reload] bWorkBolt: the bolt turned up 90, back 6 units, home, down.
    {   // The stroke, in order, and the gates: no drawing back till it's turned up, no turning down till it's home.
        Bolt b;
        CHECK(!StepBolt(b, false, true, 0, 0, 90, 6).grabbed && !b.held);
        CHECK(StepBolt(b, true, true, 10, 2, 90, 6).grabbed && b.lift == 0 && b.pull == 0);
        StepBolt(b, false, true, 40, 4, 90, 6);   // half turned, the hand back: not drawn yet
        CHECK(b.lift == 30 && b.pull == 0);
        StepBolt(b, false, true, 130, 4, 90, 6);  // past the stop: turned up, and from here it can come back
        CHECK(b.lift == 90 && b.pull == 0);
        StepBolt(b, false, true, 115, 7, 90, 6);  // coming back the stop's taken along: turned down 15 at once, too far down to draw back
        CHECK(b.lift == 75 && b.pull == 0);
        StepBolt(b, false, true, 130, 7, 90, 6);
        CHECK(b.lift == 90);
        BoltStep st = StepBolt(b, false, true, 130, 12.5f, 90, 6);
        CHECK(st.back && b.pull == 5.5f && b.lift == 90);
        StepBolt(b, false, true, 40, 12.5f, 90, 6);   // turning while back: it stays up
        CHECK(b.lift == 90 && !BoltClosed(b, 90, 6));
        StepBolt(b, false, true, 40, 6, 90, 6);       // home
        CHECK(b.pull == 0 && b.lift == 90);
        st = StepBolt(b, false, true, -50, 6, 90, 6); // turned down
        CHECK(st.worked && b.lift == 0 && BoltClosed(b, 90, 6) && !b.back);
        // Let go part way: it stays, and taken again it goes on from there.
        StepBolt(b, false, true, 0, 6, 90, 6);
        StepBolt(b, false, true, 90, 6, 90, 6);
        StepBolt(b, false, true, 90, 9, 90, 6);
        CHECK(StepBolt(b, false, false, 90, 9, 90, 6).letGo && b.pull == 3 && b.lift == 90 && !b.held);
        CHECK(!StepBolt(b, false, true, 0, 0, 90, 6).grabbed && b.pull == 3);   // the grip held on from elsewhere doesn't take it
        CHECK(StepBolt(b, true, true, -20, 1, 90, 6).grabbed && b.pull == 3 && b.lift == 90);
        StepBolt(b, false, true, -20, 4, 90, 6);
        CHECK(b.pull == 6 && b.back);
        CHECK(!StepBolt(b, false, true, std::nanf(""), 4, 90, 6).worked && b.pull == 6);

        // fBoltDropShare: let go home a little short of down, it drops shut, and worked if it had been back; drawn out or turned up past
        // the share, it stays; 0, it stays.
        Bolt d;
        StepBolt(d, true, true, 0, 0, 90, 6);
        StepBolt(d, false, true, 15, 0, 90, 6);
        BoltStep ds = StepBolt(d, false, false, 15, 0, 90, 6, 0.9f, 0.5f);
        CHECK(ds.letGo && ds.dropped && !ds.worked && d.lift == 0 && BoltClosed(d, 90, 6));
        Bolt e;
        e.back = true; e.lift = 15;
        ds = StepBolt(e, true, true, 15, 0, 90, 6);
        ds = StepBolt(e, false, false, 15, 0, 90, 6, 0.9f, 0.5f);
        CHECK(ds.dropped && ds.worked && !e.back && e.lift == 0);
        Bolt f2;
        f2.lift = 60;
        StepBolt(f2, true, true, 60, 0, 90, 6);
        CHECK(!StepBolt(f2, false, false, 60, 0, 90, 6, 0.9f, 0.5f).dropped && f2.lift == 60);
        Bolt g2;
        g2.lift = 15;
        StepBolt(g2, true, true, 15, 0, 90, 6);
        CHECK(!StepBolt(g2, false, false, 15, 0, 90, 6).dropped && g2.lift == 15);
    }
    {   // Each shot leaves it to be worked; worked it chambers the next; a fresh magazine in an emptied gun waits for it.
        const auto bolt = [](int count) { Frame f; f.weapon = 7; f.manual = true; f.cocking = true; f.count = count; f.carried = 50; f.capacity = 5; return f; };
        Gun g; Frame f = bolt(6);
        Update(g, f);
        f.count = 5; Update(g, f);
        CHECK(!g.chambered && TriggerWithheld(g, 5, true));
        Cocking c = Cocked(g, 5, false);
        CHECK(c.chambered && c.setCount == -1 && g.chambered && !TriggerWithheld(g, 5, true));
        // Unworked, the magazine out: nothing's chambered, so it all leaves with the magazine; seated again it waits for the bolt.
        f.count = 4; Update(g, f);
        f.eject = true;
        Step s = Update(g, f);
        CHECK(s.eject && s.setCount == 0 && g.magazine == 0);
        f = bolt(0); f.grip = true; f.atShoulder = true;
        CHECK(Update(g, f).take);
        f.atShoulder = false; f.atWell = true;
        s = Update(g, f);
        CHECK(s.insert && s.setCount == -1 && g.waiting == 5);
        c = Cocked(g, 0, false);
        CHECK(c.setCount == 5 && g.chambered && g.waiting == -1);
    }
    {   // Breeches (the user's NVVR tests, MagazineTests.cpp): tap open, a load from the shoulder, seated, flicked shut; a load let go stays open.
        Breech b;
        BreechIn in;
        in.capacity = 6; in.carried = 20;
        in.tap = true; CHECK(StepBreech(b, in).opened && b.phase == BreechPhase::Open); in.tap = false;
        in.grip = true; in.atShoulder = false; CHECK(!StepBreech(b, in).taken); in.grip = false; StepBreech(b, in);   // not at the shoulder
        in.grip = true; in.atShoulder = true; CHECK(StepBreech(b, in).taken && b.phase == BreechPhase::Held);
        CHECK(!StepBreech(b, in).loaded); in.seated = true; CHECK(StepBreech(b, in).loaded && b.phase == BreechPhase::Open); in.seated = false;
        in.loaded = 6; in.grip = false; StepBreech(b, in); in.grip = true; CHECK(!StepBreech(b, in).taken);   // full: none taken
        in.grip = false; in.flick = true; CHECK(StepBreech(b, in).closed && b.phase == BreechPhase::Closed);
        in.flick = false; in.tap = true; StepBreech(b, in); in.tap = false; in.loaded = 0; in.grip = true; StepBreech(b, in);
        in.grip = false; CHECK(StepBreech(b, in).dropped && b.phase == BreechPhase::Open);
        in.grip = true; in.carried = 0; CHECK(!StepBreech(b, in).taken);   // none to take
        in.grip = false; StepBreech(b, in); in.tap = true; CHECK(StepBreech(b, in).closed);   // the tap shuts it too
        in.tap = false; in.flick = true; CHECK(!StepBreech(b, in).opened && b.phase == BreechPhase::Closed);   // a flick doesn't open it
    }
    {   // A flick: 30 degrees up in 0.1 s is one; slowly, it isn't.
        Flick f;
        CHECK(!StepFlick(f, 0.01f, -40)); CHECK(!StepFlick(f, 0.05f, -30)); CHECK(StepFlick(f, 0.05f, -10));
        CHECK(!StepFlick(f, 0.05f, 0));
        Flick g;
        StepFlick(g, 0.01f, -40); StepFlick(g, 0.3f, -20); CHECK(!StepFlick(g, 0.3f, 0));
        Flick h;
        CHECK(!StepFlick(h, 0.01f, -40)); CHECK(!StepFlick(h, 0.05f, -30, 0.15f, 40)); CHECK(!StepFlick(h, 0.05f, -10, 0.15f, 40));   // its own rise
        CHECK(!StepFlick(h, std::nanf(""), 50));
    }
    {   // How a breech opens, by gun.
        Opening o;
        const char* list = "fallout4.esm|0ce97d:y:100, fallout4.esm|5BBA7 : Y : 99.5,dlcnukaworld.esm|0415b3:z:-40";
        CHECK(OpeningOf(list, "Fallout4.esm|0CE97D", o) && o.axis == 1 && o.degrees == 100);
        CHECK(OpeningOf(list, "fallout4.esm|05bba7", o) && o.axis == 1 && o.degrees == 99.5f);
        CHECK(OpeningOf(list, "dlcnukaworld.esm|415b3", o) && o.axis == 2 && o.degrees == -40);
        CHECK(!OpeningOf(list, "fallout4.esm|05df30", o));
        CHECK(!OpeningOf("fallout4.esm|05df30", "fallout4.esm|05df30", o));   // no motion: not taken
        CHECK(!OpeningOf("fallout4.esm|05df30:w:40", "fallout4.esm|05df30", o));
        CHECK(!OpeningOf("fallout4.esm|05df30:x:4o", "fallout4.esm|05df30", o));
        CHECK(OpeningOf("fallout4.esm|05df30:X:40", "fallout4.esm|5df30", o) && o.axis == 0 && o.degrees == 40);
        CHECK(NameHasAny("44MagnumMoonClip:0", "MoonClip,BulletCase") && NameHasAny("RevolverSpeedLoaderBullets:0", "moonclip, speedloader"));
        CHECK(!NameHasAny("44MagnumCylinder:0", "MoonClip,BulletCase,Bullets,SpeedLoader") && !NameHasAny("PipeRifleBullet:0", "Bullets"));
        CHECK(!NameHasAny("44MagnumBullets:0", "") && !NameHasAny("x", " , ,") && NameHasAny("Bullets", "bullets"));
        CHECK(NameHasAny("ShotgunShellL:1", "MoonClip,BulletCase,Bullets,SpeedLoader,ShotgunShell") && !NameHasAny("ShotgunStock:0", "MoonClip,BulletCase,Bullets,SpeedLoader,ShotgunShell"));
        CHECK(!NameHasAny("Shotgun_Barrel_Long:0", "MoonClip,BulletCase,Bullets,SpeedLoader,ShotgunShell") && !NameHasAny("RevolverCylinder:1", "MoonClip,BulletCase,Bullets,SpeedLoader,ShotgunShell"));
        CHECK(Toward(0, 1, 0.1f, 0.2f) == 0.5f && Toward(0.9f, 1, 0.1f, 0.2f) == 1 && Toward(0.3f, 0, 0.1f, 0.2f) == 0 && Toward(0, 1, 0.1f, 0) == 1);
        CHECK(OpeningOf("fallout4.esm|05df30:x:55", "fallout4.esm|5df30", o) && o.about.x == 1 && o.about.y == 0 && o.about.z == 0);
    }
    {   // A turn as an axis and degrees, both ways, read as sBreechWeapons reads a letter: y:100 is RotY(-100 degrees).
        namespace m = ngvr::math;
        const auto near = [](const m::Mat3& a, const m::Mat3& b) {
            for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) if (std::fabs(a.m[i][j] - b.m[i][j]) > 1e-4f) return false;
            return true;
        };
        CHECK(near(AxisTurn({ 0, 1, 0 }, 100), m::RotY(-m::Rad(100))));
        CHECK(near(AxisTurn({ 1, 0, 0 }, 55), m::RotX(-m::Rad(55))));
        CHECK(near(AxisTurn({ 0, 0, 2 }, -40), m::RotZ(m::Rad(40))));   // the axis needn't be unit
        m::Vec3 axis;
        CHECK(std::fabs(AxisOfTurn(m::RotY(-m::Rad(100)), axis) - 100) < 0.01f && std::fabs(axis.y - 1) < 1e-4f);
        CHECK(std::fabs(AxisOfTurn(m::RotX(m::Rad(55)), axis) - 55) < 0.01f && std::fabs(axis.x + 1) < 1e-4f);   // the other way: the axis flips
        const m::Vec3 tilted = m::Normalized({ 0.3f, 0.9f, -0.2f });
        CHECK(std::fabs(AxisOfTurn(AxisTurn(tilted, 37), axis) - 37) < 0.01f && m::Length(m::Sub(axis, tilted)) < 1e-3f);
        CHECK(AxisOfTurn(m::Mat3{}, axis) < 0.01f && axis.y == 1);
        CHECK(near(AxisTurn({}, 50), m::Mat3{}));
    }
    {   // An sBreech record, read and written.
        BreechRecord r;
        CHECK(ParseBreech("opener WeaponMagazine|turn 0 1 0 100|shift 0 0.85 0|load MoonClip:0, BulletCase:0 ,Bullets:0|ejector Child2|push 0 -1 0", r));
        CHECK(r.opener == "WeaponMagazine" && r.axis.y == 1 && r.degrees == 100 && r.shift.y == 0.85f && r.load.size() == 3 && r.load[1] == "BulletCase:0");
        CHECK(r.ejector == "Child2" && r.push.y == -1);
        BreechRecord back;
        CHECK(ParseBreech(BreechText(r), back) && back.opener == r.opener && back.load == r.load && back.degrees == 100 && back.ejector == "Child2" && back.push.y == -1);
        CHECK(BreechText(r) == "opener WeaponMagazine|turn 0.000 1.000 0.000 100.0|shift 0.00 0.85 0.00|load MoonClip:0,BulletCase:0,Bullets:0|ejector Child2|push 0.00 -1.00 0.00");
        CHECK(ParseBreech(" opener Shotgun Hinge | turn 2 0 0 55 | load ShotgunShellL:1,ShotgunShellR:1 ", r) && r.opener == "Shotgun Hinge" && r.axis.x == 1 && r.ejector.empty());
        BreechRecord kept = r;
        CHECK(!ParseBreech("opener A|load B", r) && r.opener == kept.opener);          // no turn: unchanged
        CHECK(!ParseBreech("turn 0 1 0 90|load B", r) && !ParseBreech("opener A|turn 0 1 0 90", r));
        CHECK(!ParseBreech("opener A|turn 0 1 0|load B", r) && !ParseBreech("opener A|turn 0 1 0 9x|load B", r) && !ParseBreech("opener A|turn 0 0 0 90|load B", r));
        CHECK(!ParseBreech("opener A|turn 0 1 0 90|load B|spin 3", r));                 // a field it doesn't know
    }
    {   // Learning a breech from what the game's reload did. The .44 as lx1 saw it: the crane turns 100 without drifting; on it the cylinder
        // spins 54, the ejector slides 1.41 and spins with it, and the moon clip, cases and bullets fly 39 out and back; the hammer turns 45.
        std::vector<Tracked> v(9);
        v[0] = { -1, 3 };                                               // the gun: frame, grip, barrel
        v[1] = { 0, 1, false, 100, 0, 0, 0, 0 };                        // WeaponMagazine: the crane
        v[2] = { 1, 1, false, 54, 0, 1.41f, 0, 0 };                     // Child2: the ejector
        v[3] = { 1, 1, true, 62, 26, 39, 0, 0 };                        // Child3: the moon clip, tumbling as it flies
        v[4] = { 1, 1, true, 62, 26, 39, 0, 0 };                        // Child4: the cases
        v[5] = { 1, 1, true, 62, 27, 39, 0, 0 };                        // Child5: the bullets
        v[6] = { 1, 1, false, 54, 0, 0, 0, 0 };                         // Child1: the cylinder, spinning about the barrel on the crane
        v[7] = { 0, 1, false, 45, 0, 0, 0, 0 };                         // WeaponExtra1: the hammer
        v[8] = { 0, 0, false, 0, 0, 0, 0, 0 };                          // an empty node
        Learned l = LearnBreech(v);
        CHECK(l.opener == 1 && l.load.size() == 3 && l.load[0] == 3 && l.load[2] == 5 && l.ejector == 2 && !l.byName);
        v[2].travel = 3.5f;                                             // too far for an ejector
        CHECK(LearnBreech(v).ejector < 0);
        v[2].travel = 1.41f;
        v[1].slid = 2.5f;                                               // drifting more than fLearnSlideUnits: not an opener
        CHECK(LearnBreech(v).opener < 0);
        CHECK(LearnBreech(v, { 20, 3 }).opener == 1);
        v[1].slid = 0.85f;
        v[1].endTurn = 60;                                              // still open when the window closed
        CHECK(LearnBreech(v).opener < 0);
        v[1].endTurn = 0;
        v[4].endOff = 9; v[3].endOff = 9; v[5].endOff = 9;              // the load never came back, but its shapes are named
        l = LearnBreech(v);
        CHECK(l.opener == 1 && l.byName && l.load.size() == 3);
        v[3].named = v[4].named = v[5].named = false;
        l = LearnBreech(v);
        CHECK(l.opener < 0 && std::string_view(l.why).find("travelled") != std::string_view::npos);
    }
    {   // The double-barrel: the hinge turns 55 with the barrels and both shells, which fly out and back on their own.
        std::vector<Tracked> v(6);
        v[0] = { -1, 2 };                                               // the stock and frame
        v[1] = { 0, 2, false, 55, 0.1f, 0, 0, 0 };                      // WeaponMagazine: the hinge, with the barrels and the forend
        v[2] = { 1, 0, false, 0, 0, 0, 0, 0 };                          // a node between
        v[3] = { 2, 1, true, 0, 0, 9, 0, 0 };                           // Child1: ShotgunShellL
        v[4] = { 2, 1, true, 0, 0, 9, 0, 0 };                           // Child2: ShotgunShellR
        v[5] = { 0, 1, false, 0, 0, 0.6f, 0, 0 };                       // a part off the hinge that slides: not under the opener, not the ejector
        Learned l = LearnBreech(v);
        CHECK(l.opener == 1 && l.load.size() == 2 && l.ejector < 0);
        // The whole gun turning in the reload isn't an opener: its hinge is.
        std::vector<Tracked> w(v);
        w[0].turned = 40;
        w.insert(w.begin(), Tracked{ -1, 0 });
        for (std::size_t i = 1; i < w.size(); ++i) w[i].parent += 1;
        CHECK(LearnBreech(w).opener == 2);
        // A lever gun: the lever turns, the rounds travel in through the gate, not on the lever.
        std::vector<Tracked> g(4);
        g[0] = { -1, 3 };
        g[1] = { 0, 1, false, 40, 0, 0, 0, 0 };                         // the lever
        g[2] = { 0, 1, true, 0, 0, 8, 0, 0 };                           // the round
        g[3] = { 0, 1, false, 0, 0, 3, 0, 0 };                          // the bolt
        CHECK(LearnBreech(g).opener < 0 && std::string_view(LearnBreech(g).why) == "the load travelled, but nothing above it turned");
        CHECK(LearnBreech(std::vector<Tracked>(3)).opener < 0);
    }
    {   // Which shapes are bullets, and the chambers a load's shapes make.
        CHECK(NameMatches("44MagnumBullets:0", "Bullets,!SpeedLoader") && !NameMatches("RevolverSpeedLoaderBullets:0", "Bullets,!SpeedLoader"));
        CHECK(!NameMatches("44MagnumBulletCase:0", "Bullets,!SpeedLoader") && !NameMatches("44MagnumBullets:0", "") && !NameMatches("44MagnumBullets:0", "!Moon"));
        CHECK(NameMatches("44MagnumBullets:0", " ! Case , bullets "));
        // The .44: the moon clip at the back, the cases in it, the bullets ahead of them, touching. One chamber.
        std::vector<LoadBox> b{ { { -2, -5, 0 }, { 2, -4.6f, 4 } }, { { -2, -4.8f, 0 }, { 2, -1.5f, 4 } }, { { -2, -1.5f, 0 }, { 2, -0.5f, 4 } } };
        std::vector<int> c = ChambersOf(b, 0.3f);
        CHECK(c.size() == 3 && c[0] == 0 && c[1] == 0 && c[2] == 0);
        // The double-barrel's two shells, side by side 2.9 apart. Two.
        b = { { { -2.15f, -4.8f, 2.3f }, { -0.75f, 3.1f, 3.7f } }, { { 0.75f, -4.8f, 2.3f }, { 2.15f, 3.1f, 3.7f } } };
        c = ChambersOf(b, 0.3f);
        CHECK(c[0] == 0 && c[1] == 1);
        CHECK(ChambersOf(b, 1.6f)[1] == 0);   // a gap that wide joins them
        // Joined through a third: 0 and 2 apart, both touching 1.
        b = { { { 0, 0, 0 }, { 1, 1, 1 } }, { { 5, 0, 0 }, { 6, 1, 1 } }, { { 0.9f, 0, 0 }, { 5.1f, 1, 1 } }, { { 9, 9, 9 }, { 10, 10, 10 } } };
        c = ChambersOf(b, 0);
        CHECK(c[0] == 0 && c[1] == 0 && c[2] == 0 && c[3] == 1);
        CHECK(ChambersOf({}, 0.3f).empty());
        // A push: a whole load fills what's carried; a chamber's shell loads one.
        CHECK(BreechLoaded(false, 0, 6, 54) == 6 && BreechLoaded(false, 2, 6, 4) == 4);
        CHECK(BreechLoaded(true, 0, 2, 50) == 1 && BreechLoaded(true, 1, 2, 50) == 2 && BreechLoaded(true, 2, 2, 50) == 2);
        CHECK(BreechLoaded(true, 1, 2, 1) == 1);   // nothing more carried
        CHECK(BreechLoaded(true, 0, 1, 5) == 1);   // a gun of one round
        // Spent and live chambers: the double-barrel closed with 2, one shot.
        CHECK(SpentSince(2, 1) == 1 && SpentSince(2, 0) == 2 && SpentSince(1, 2) == 0 && SpentSince(0, 0) == 0);
        {
            const auto ca = ChambersNow(1, 2, 2);
            CHECK(ca.live == 0b01 && ca.spent == 0b10 && ca.next == 1);
            const auto cb = ChambersNow(0, 2, 2);   // both fired: both cases in
            CHECK(cb.live == 0 && cb.spent == 0b11 && cb.next == 0);
            const auto cc = ChambersNow(2, 2, 2);   // full
            CHECK(cc.live == 0b11 && cc.spent == 0 && cc.next == -1);
            const auto cd = ChambersNow(1, 1, 2);   // opened, the case out, one live stays
            CHECK(cd.live == 0b01 && cd.spent == 0 && cd.next == 1);
            const auto ce = ChambersNow(2, 1, 2);   // then a shell pushed in while open
            CHECK(ce.live == 0b11 && ce.spent == 0);
            const auto cf = ChambersNow(0, 0, 2);   // empty and open
            CHECK(cf.live == 0 && cf.spent == 0 && cf.next == 0);
            const auto cg = ChambersNow(9, 12, 10);   // no more than 8 chambers
            CHECK(cg.live == 0xFF && cg.spent == 0 && cg.next == -1);
            const auto ch = ChambersNow(-1, -3, 2);
            CHECK(ch.live == 0 && ch.spent == 0 && ch.next == 0);
        }
        // The hammer: cocked, nothing takes it; a shot drops it; taken in reach and drawn the pull back, cocked.
        {
            namespace m = ngvr::math;
            Hammer h;
            CHECK(!StepHammer(h, true, true, true, 5, 1.4f).grabbed);   // cocked: the grip is someone else's
            HammerFell(h);
            CHECK(!h.cocked && h.share == 0);
            CHECK(!StepHammer(h, true, true, false, 0, 1.4f).grabbed);   // out of reach
            CHECK(StepHammer(h, true, true, true, 0, 1.4f).grabbed && h.held);
            StepHammer(h, false, true, false, 0.7f, 1.4f);   // half back, and out of reach is fine once held
            CHECK(h.held && !h.cocked && std::fabs(h.share - 0.5f) < 1e-4f);
            StepHammer(h, false, false, false, 0.7f, 1.4f);   // let go short: it falls
            CHECK(!h.held && !h.cocked && h.share == 0);
            StepHammer(h, true, true, true, 0, 1.4f);
            CHECK(StepHammer(h, false, true, true, 1.5f, 1.4f).cocked && h.cocked && h.share == 1);
            CHECK(StepHammer(h, false, false, true, 0, 1.4f).letGo && !h.held && h.cocked && h.share == 1);   // let go cocked: stays cocked
            Hammer n;
            HammerFell(n);
            StepHammer(n, true, true, true, 0, 1.4f);
            StepHammer(n, false, true, true, std::numeric_limits<float>::quiet_NaN(), 1.4f);
            CHECK(n.share == 0 && !n.cocked);
            // bHammerFlick: the thumb cocks a down hammer outright; not a cocked one, nor one the other hand holds.
            Hammer t;
            CHECK(!ThumbHammer(t));
            HammerFell(t);
            CHECK(ThumbHammer(t) && t.cocked && t.share == 1);
            HammerFell(t);
            StepHammer(t, true, true, true, 0, 1.4f);
            CHECK(t.held && !ThumbHammer(t) && !t.cocked);
            CHECK(std::fabs(HammerAlong({ 0, -2, 0 }, {}) - 2) < 1e-4f && std::fabs(HammerAlong({ 0, 1, -3 }, {}) - 3) < 1e-4f && HammerAlong({ 0, 1, 1 }, {}) < 0);
            // Run cm1's hammer on the Western Revolver: cocked at rest, turned 45 about its own x; the fire animation's down pose has it
            // straight. The turn from rest to down reads as AxisTurn's axis and degrees, and AxisTurn of them gives that turn back. The
            // log's rows go in as hands::ToXform has them, each a column.
            m::Mat3 rest{}, down{};
            const float rr[3][3] = { { 1.000f, 0.006f, -0.008f }, { 0.001f, 0.704f, 0.710f }, { 0.010f, -0.710f, 0.704f } };
            const float dd[3][3] = { { 1.000f, 0.006f, -0.008f }, { -0.006f, 1.000f, 0.004f }, { 0.008f, -0.004f, 1.000f } };
            for (int ri = 0; ri < 3; ++ri)
                for (int ci = 0; ci < 3; ++ci) rest.m[ci][ri] = rr[ri][ci], down.m[ci][ri] = dd[ri][ci];
            const m::Mat3 turn = m::Mul(m::Transpose(rest), down);
            m::Vec3 axis;
            const float degrees = AxisOfTurn(turn, axis);
            CHECK(std::fabs(degrees - 45) < 1.5f && std::fabs(std::fabs(axis.x) - 1) < 0.02f);
            const m::Mat3 back = AxisTurn(axis, degrees);
            float off = 0;
            for (int ri = 0; ri < 3; ++ri)
                for (int ci = 0; ci < 3; ++ci) off += std::fabs(back.m[ri][ci] - turn.m[ri][ci]);
            CHECK(off < 0.05f);
            m::Vec3 ax;
            float dg = 0;
            CHECK(ParseHammerTurn("1 0 0 45", ax, dg) && ax.x == 1 && dg == 45);
            CHECK(ParseHammerTurn(" 0 2 0 30 ", ax, dg) && std::fabs(ax.y - 1) < 1e-5f && dg == 30);
            CHECK(!ParseHammerTurn("0 0 0 45", ax, dg) && !ParseHammerTurn("1 0 0", ax, dg) && !ParseHammerTurn("1 0 0 45 x", ax, dg) && !ParseHammerTurn("", ax, dg));
            // The default, sHammerTurn=1 0 0 45, is that turn.
            CHECK(axis.x > 0.98f);
            std::printf("hammer turn from rest to down: axis (%.3f %.3f %.3f), %.1f degrees\n", axis.x, axis.y, axis.z, degrees);
        }
    }
    {   // The crank: taken at the handle, a whole turn either way charges one; shaking back and forth charges nothing.
        Crank c;
        CHECK(!StepCrank(c, true, true, false, true, 0).grabbed && !c.held);    // not at the handle
        CHECK(!StepCrank(c, true, true, true, false, 0).grabbed && !c.held);    // at it, but the hand on the axis
        CHECK(StepCrank(c, true, true, true, true, 10).grabbed && c.held);
        int charges = 0;
        for (int a = 10; a <= 10 + 350; a += 10) charges += StepCrank(c, false, true, true, true, static_cast<float>(a)).charges;
        CHECK(charges == 0);                                                    // 350 degrees: not yet
        charges += StepCrank(c, false, true, true, true, 380).charges;          // 370: one, the angle wrapping past 180 on the way
        CHECK(charges == 1 && std::fabs(c.turned - 10) < 1e-3f && std::fabs(c.total - 370) < 1e-3f);
        for (int i = 0; i < 40; ++i) charges += StepCrank(c, false, true, true, true, i % 2 ? 40.0f : 0.0f).charges;
        CHECK(charges == 1);                                                    // shaking
        Crank back;
        StepCrank(back, true, true, true, true, 0);
        for (int a = -20; a >= -740; a -= 20) charges += StepCrank(back, false, true, true, true, static_cast<float>(a)).charges;
        CHECK(charges == 3);                                                    // two turns the other way
        CHECK(StepCrank(back, false, false, true, true, 0).letGo && !back.held);
        CHECK(StepCrank(back, false, true, true, true, 0).charges == 0 && !back.held);   // let go: nothing until it's taken again
        {   // Three turns in 30 degree steps from 180, as run cse4's hand went: three charges, though the steps add up to a hair under.
            Crank s;
            StepCrank(s, true, true, true, true, 180);
            int got = 0;
            for (int k = 1; k <= 36; ++k) {
                float a = std::fmod(180.0f - 30.0f * k + 3600.0f, 360.0f);
                if (a > 180) a -= 360;
                got += StepCrank(s, false, true, true, true, a + 1e-4f * static_cast<float>(k % 3)).charges;
            }
            CHECK(got == 3);
        }
        float deg = 0;
        CHECK(CrankAngle({ 1, 5, 0 }, { 0, 0, 0 }, { 0, 1, 0 }, 0.5f, deg));   // along the axis doesn't count
        float deg2 = 0;
        CHECK(CrankAngle({ 0, 0, 3 }, { 0, 0, 0 }, { 0, 1, 0 }, 0.5f, deg2) && std::fabs(std::fabs(deg2 - deg) - 90) < 1e-3f);
        CHECK(!CrankAngle({ 0.1f, 5, 0.1f }, { 0, 0, 0 }, { 0, 1, 0 }, 0.5f, deg));   // on the axis
        CHECK(Charged(1, 2, 50, 1) == 1 && Charged(2, 2, 50, 1) == 0 && Charged(1, 6, 1, 1) == 0 && Charged(0, 6, 50, 3) == 3);
        // The drawn crank goes the hand's way: a point on it turned by CrankTurn reads that many more degrees round the axis.
        for (const ngvr::math::Vec3 axis : { ngvr::math::Vec3{ 1, 0, 0 }, ngvr::math::Vec3{ 0, -1, 0 }, ngvr::math::Vec3{ 0.3f, 0.2f, 0.9f } }) {
            const ngvr::math::Vec3 p = ngvr::math::Cross(axis, ngvr::math::Vec3{ 0.2f, 0.7f, -0.4f });
            float before = 0, after = 0;
            CHECK(CrankAngle(p, { 0, 0, 0 }, axis, 0.01f, before) && CrankAngle(ngvr::math::Mul(CrankTurn(axis, 30), p), { 0, 0, 0 }, axis, 0.01f, after));
            float d = std::fmod(after - before + 540.0f, 360.0f) - 180.0f;
            CHECK(std::fabs(d - 30) < 0.01f);
        }
    }
    {   // A queued mod (QueueGunMod): at once for the game's own reload, at empty for a gun loaded a round at a time, with the magazine
        // out and in no hand for a magazine gun; and the gun kept through it as it was, with its magazine out and its round chambered.
        CHECK(ModWaitsFor(false, true) == ModWaits::Now && ModWaitsFor(false, false) == ModWaits::Now);
        CHECK(ModWaitsFor(true, true) == ModWaits::Empty && ModWaitsFor(true, false) == ModWaits::MagazineOut);
        CHECK(QueuedModCanBeMade(ModWaits::Now, Phase::In, false, 12));
        CHECK(!QueuedModCanBeMade(ModWaits::Empty, Phase::In, false, 1) && QueuedModCanBeMade(ModWaits::Empty, Phase::In, false, 0));
        CHECK(!QueuedModCanBeMade(ModWaits::Empty, Phase::Held, false, 0));         // a round in the hand, taken as the old kind
        CHECK(!QueuedModCanBeMade(ModWaits::MagazineOut, Phase::In, false, 0));
        CHECK(!QueuedModCanBeMade(ModWaits::MagazineOut, Phase::Held, false, 1));    // the magazine in the hand
        CHECK(!QueuedModCanBeMade(ModWaits::MagazineOut, Phase::Loose, false, 1));   // freed, held by the eject button
        CHECK(!QueuedModCanBeMade(ModWaits::MagazineOut, Phase::Out, true, 1));      // still sliding out of the well
        CHECK(QueuedModCanBeMade(ModWaits::MagazineOut, Phase::Out, false, 1));
        Gun g; Frame f = base(7);
        Update(g, f);
        f.eject = true;
        Update(g, f);
        f = base(1);   // the game's count, set by the eject
        Update(g, f);
        CHECK(g.phase == Phase::Out && g.chambered && g.last == 1);
        Gun back;
        CHECK(Restore(back, Keep(g), 12, 30) == 1 && back.phase == Phase::Out && back.chambered && !back.locked);
    }
    std::puts("logic tests passed");
    return 0;
}
