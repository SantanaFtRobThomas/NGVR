#pragma once
// ReloadLogic.h - the rules of a manual reload, with no game in them. Tested in tests/ReloadTests.cpp.
//
// Ported from VRReload (the same author's FO4VR mod, ../fo4-vr-plus/mods/VRReload/src/ReloadLogic.h), which ported them from the FNV mod's MagazineLogic.h.
// The same phases, chamber rules and slide. FO4 keeps the count at 0 until the slide is racked, so an unracked gun can't fire without touching the trigger.
#include "MathLogic.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ngvr::reload {

// [Reload] bPullOut=0: right A's eject, a press with nothing to activate, let go within maxSeconds.
struct Tap { bool down = false, armed = false; float held = 0; };
inline bool Eject(Tap& t, bool down, bool target, float dt, float maxSeconds) {
    bool fire = false;
    if (down && !t.down) { t.armed = !target; t.held = 0; }
    else if (down && std::isfinite(dt) && dt > 0) t.held += dt;
    if (!down && t.down) fire = t.armed && t.held <= maxSeconds;
    if (!down) t.armed = false;
    t.down = down;
    return fire;
}

// A fresh magazine holds a full load, or what's left.
inline int Fill(int capacity, int carried) {
    if (capacity < 0) capacity = 0;
    if (carried < 0) carried = 0;
    return carried < capacity ? carried : capacity;
}

// [Reload] bPullOut=1: the eject button pressed with nothing to activate frees the magazine at once (Press), and it stays free while that
// press is held (Held).
struct Hold { bool down = false, armed = false; };
struct HoldStep { bool press = false, held = false; };
inline HoldStep EjectHold(Hold& h, bool down, bool target) {
    HoldStep out;
    if (down && !h.down) { h.armed = !target; out.press = h.armed; }
    if (!down) h.armed = false;
    h.down = down;
    out.held = down && h.armed;
    return out;
}

// Where the magazine is. Out covers both the falling magazine and the empty well. Loose: freed by the eject button and still in the
// well, for the other hand to pull out while the button's held.
enum class Phase : std::uint8_t { In, Out, Held, Loose };

struct Gun {
    Phase phase = Phase::In;
    std::uint64_t weapon = 0;  // The weapon's generation, so that a re-attached or redrawn gun starts clean.
    bool gripWas = false;
    bool chambered = false;    // A round is in the chamber. It is part of the game's count.
    bool locked = false;       // The slide is held back: the last round was fired, or the gun was drawn empty.
    int waiting = -1;          // Rounds in a seated magazine that the slide has yet to bring up, or -1 for none.
    int last = 0;              // The game's count on the last frame.
    int magazine = 0;          // Rounds in the magazine out of the gun, loose or in the hand.
    int taken = 0;             // How many of those were taken out of the inventory as it left the gun or the shoulder ([Reload] bLoseDropped):
                               // they go back if it's seated, stowed or the gun's put away, and are lost if it drops.
    bool single = false;       // [Reload] bSingleRounds: loaded a round at a time through its gate. Held is then a round in the hand,
                               // magazine 1, and nothing leaves the gun.
    bool cell = false;         // [Reload] sCellWeapons: a cell, core or drum with no chamber: all its rounds leave with it, it fires as
                               // soon as it's seated, and nothing's ever chambered, locked back or waiting for a slide.
    bool whole = false;        // [Reload] sAmmoModelWeapons' "all": with single, the round in the hand is as many as there's room for.
};

struct Frame {
    std::uint64_t weapon = 0;  // 0 for no gun drawn.
    bool manual = false;       // This gun's parts are known, so it takes manual reloads.
    bool eject = false;        // Eject() above.
    bool grip = false;         // The left grip.
    bool atShoulder = false;   // The left hand is where a fresh magazine is taken.
    bool atWell = false;       // The held magazine is at its place in the gun.
    bool ejectHeld = false;    // bPullOut: the press that freed the magazine is still held.
    bool atMagazine = false;   // bPullOut: the left hand is where it would hold the magazine as it sits in the gun.
    bool pullOut = false;      // [Reload] bPullOut: eject is a press that frees the magazine for the hand, and it drops when let go.
    bool loseDropped = false;  // [Reload] bLoseDropped: a magazine's rounds leave the inventory with it, so a dropped one's are lost.
    bool single = false;       // [Reload] bSingleRounds: this gun takes single rounds through its gate; atWell is the held round at the gate.
    bool cocking = false;      // [Reload] bWorkLever on a single-round gun, bWorkBolt on a bolt action: each shot leaves the chamber empty until it's worked.
    bool emptyCounts = false;  // [Reload] bEmptyTubeCounts: with cocking, a round fed into an empty gun is in the count at once, still to be chambered.
    bool cell = false;         // [Reload] sCellWeapons: Gun::cell.
    bool whole = false;        // Gun::whole.
    int count = 0;             // The game's count.
    int carried = 0;           // Rounds carried, which include the loaded ones.
    int capacity = 0;
    bool extraInChamber = true;  // A chambered round doesn't take a place in the magazine, so capacity + 1 fits.
};

// Single rounds: how many more the gun takes. With one chambered the game's count holds them all, the chamber's extra with
// extraInChamber. With none chambered after a shot (bWorkLever) the count is all in the tube. Fired dry, they wait in the tube for the lever.
inline int RoundRoom(const Gun& g, int count, int capacity, bool extraInChamber) {
    if (g.cell) return std::max(0, capacity - count);   // no chamber: the count is all there is
    if (g.chambered) return std::max(0, capacity + (extraInChamber ? 1 : 0) - count);
    if (count > 0) return std::max(0, capacity - count);
    return std::max(0, capacity - std::max(g.waiting, 0));
}
// Rounds carried and not in the gun: what's loaded, and what waits in the tube, are among those carried.
inline int SpareRounds(const Gun& g, int count, int carried) { return carried - std::max(count, 0) - std::max(g.waiting, 0); }

struct Step {
    bool eject = false, take = false, insert = false, drop = false, restore = false, gameReload = false;
    bool loose = false;     // freed, still in the well
    bool pull = false;      // the left hand took the loose magazine
    bool stow = false;      // let go of over the shoulder: put away with what's in it
    int setCount = -1;      // What the game's count should become, or -1 to leave it.
    int removeRounds = 0;   // Rounds to take out of the inventory now (bLoseDropped).
    int addRounds = 0;      // Rounds to put back into it now.
};

// One frame. Writes to the game's count go through setCount, and are remembered as our own, so that only changes
// made elsewhere are read as shots or as the game's own reload.
inline Step Update(Gun& g, const Frame& in) {
    Step out;
    const bool gripPressed = in.grip && !g.gripWas;
    g.gripWas = in.grip;

    if (in.weapon != g.weapon || !in.manual) {
        // A gun put away or changed with its magazine out: whatever's in it is put away, as if stowed.
        out.restore = g.phase != Phase::In;
        out.addRounds = g.phase == Phase::Loose || g.phase == Phase::Held ? g.taken : 0;
        g = Gun{};
        g.weapon = in.weapon;
        g.single = in.single;
        g.cell = in.cell;
        g.whole = in.whole && in.single && in.cell;
        g.gripWas = in.grip;
        g.last = in.count;
        g.chambered = in.manual && in.count > 0 && !in.cell;
        g.locked = in.manual && in.count <= 0 && !in.cell;
        return out;
    }

    if (in.count < g.last) {
        // A shot. The next round comes up by itself, and the last one leaves the slide back.
        if (in.count <= 0) { g.chambered = false; g.locked = !g.cell; }
        else if (in.cocking) g.chambered = false;   // bWorkLever, bWorkBolt: the next round waits for the lever or the bolt
    } else if (in.count > g.last) {
        // The game's own reload, or the console: the gun is simply loaded.
        out.gameReload = true;
        out.restore = g.phase != Phase::In;
        out.addRounds = g.phase == Phase::Loose || g.phase == Phase::Held ? g.taken : 0;
        g.magazine = g.taken = 0;
        g.phase = Phase::In;
        g.chambered = !g.cell;
        g.locked = false;
        g.waiting = -1;
        g.last = in.count;
        return out;
    }
    g.last = in.count;

    switch (g.phase) {
    case Phase::In:
        if (g.single) {
            // A round from the shoulder, if there's room for it and one to spare. The eject button does nothing here.
            if (gripPressed && in.atShoulder && RoundRoom(g, in.count, in.capacity, in.extraInChamber) > 0 && SpareRounds(g, in.count, in.carried) > 0) {
                g.phase = Phase::Held;
                out.take = true;
                // Gun::whole: as many as there's room for and to spare, in at once.
                g.magazine = g.whole ? std::min(RoundRoom(g, in.count, in.capacity, in.extraInChamber), SpareRounds(g, in.count, in.carried)) : 1;
                g.taken = in.loseDropped ? g.magazine : 0;
                out.removeRounds = g.taken;
            }
            break;
        }
        if (in.eject) {
            // What's in the magazine leaves with it; the chambered round stays. Seated in an emptied gun and not yet racked, its rounds
            // are the ones waiting for the slide, not in the count.
            const int rounds = std::max(0, in.count - (g.chambered ? 1 : 0)) + std::max(g.waiting, 0);
            g.waiting = -1;
            out.setCount = g.chambered ? 1 : 0;
            g.magazine = rounds;
            g.taken = in.loseDropped ? rounds : 0;
            out.removeRounds = g.taken;
            if (in.pullOut && rounds > 0) {
                g.phase = Phase::Loose;
                out.loose = true;
            } else {
                // Empty, or bPullOut off: it drops at once, and anything in it is lost.
                g.phase = Phase::Out;
                out.eject = true;
                g.magazine = g.taken = 0;
            }
        }
        break;
    case Phase::Loose:
        if (gripPressed && in.atMagazine) {
            g.phase = Phase::Held;
            out.pull = true;
        } else if (!in.ejectHeld) {
            g.phase = Phase::Out;
            out.eject = true;
            g.magazine = g.taken = 0;
        }
        break;
    case Phase::Out:
        if (gripPressed && in.atShoulder && in.carried > (g.chambered ? 1 : 0)) {
            g.phase = Phase::Held;
            out.take = true;
            g.magazine = Fill(in.capacity, in.carried - (g.chambered ? 1 : 0));
            g.taken = in.loseDropped ? g.magazine : 0;
            out.removeRounds = g.taken;
        }
        break;
    case Phase::Held:
        if (g.single) {
            if (in.atWell) {
                // Through the gate: into the count behind a chambered round, or into the tube to wait for the lever.
                g.phase = Phase::In;
                out.insert = true;
                out.addRounds = g.taken;
                if (g.cell) out.setCount = std::min(in.count + g.magazine, in.capacity);   // sAmmoModelWeapons: no lever or bolt, ready at once
                else if (g.chambered) out.setCount = std::min(in.count + 1, in.capacity + (in.extraInChamber ? 1 : 0));
                else if (in.count > 0 || (in.emptyCounts && in.cocking)) out.setCount = std::min(in.count + 1, in.capacity);   // the lever still to work: into the tube, in the count
                else g.waiting = std::min(std::max(g.waiting, 0) + 1, in.capacity);
            } else if (!in.grip) {
                // Let go of over the shoulder it's put back; anywhere else it drops, and with bLoseDropped it's lost.
                g.phase = Phase::In;
                if (in.atShoulder) { out.stow = true; out.addRounds = g.taken; }
                else out.drop = true;
            }
            if (g.phase == Phase::In) g.magazine = g.taken = 0;
            break;
        }
        if (in.atWell) {
            // It goes in with what it holds: a fresh one as full as the rounds carried let it be, one pulled out as it was.
            g.phase = Phase::In;
            out.insert = true;
            out.addRounds = g.taken;
            if (g.cell) {
                out.setCount = Fill(in.capacity, g.magazine);   // no chamber: it fires at once, and holds no more than the capacity
            } else if (g.chambered) {
                const int room = in.extraInChamber ? in.capacity : in.capacity - 1;
                out.setCount = Fill(room, g.magazine) + 1;
            } else {
                g.waiting = Fill(in.capacity, g.magazine);
            }
            g.magazine = g.taken = 0;
        } else if (!in.grip) {
            g.phase = Phase::Out;
            if (in.pullOut && in.atShoulder) {
                out.stow = true;
                out.addRounds = g.taken;
            } else {
                out.drop = true;
            }
            g.magazine = g.taken = 0;
        }
        break;
    }
    if (out.setCount >= 0) g.last = out.setCount;
    return out;
}

// What a gun holds while it's put away, because the game refills a gun whenever it's drawn. A magazine in the left
// hand is lost with the gun, so that gun comes back with its well empty; a single round in it, and the gun's as it was.
struct Kept {
    Phase phase = Phase::In;
    bool chambered = false, locked = false;
    int waiting = -1, count = 0;
};
inline Kept Keep(const Gun& g) {
    Kept k;
    k.phase = g.phase == Phase::Held || g.phase == Phase::Loose ? (g.single ? Phase::In : Phase::Out) : g.phase;
    k.chambered = g.chambered;
    k.locked = g.locked;
    k.waiting = g.waiting;
    k.count = g.last;
    return k;
}
// Puts a redrawn gun back as it was, and returns the count to set. Ammo may have gone, and the gun may hold fewer now.
inline int Restore(Gun& g, const Kept& k, int capacity, int carried) {
    int count = Fill(k.count, carried);
    if (count > capacity + 1) count = capacity + 1;
    g.phase = k.phase;
    g.chambered = k.chambered && count > 0 && !g.cell;
    g.locked = !g.cell && (k.locked || (count <= 0 && k.waiting < 0));
    g.waiting = k.waiting >= 0 ? Fill(k.waiting, carried) : -1;
    g.last = count;
    return count;
}

// A weapon mod queued for the gun's load (NGVR's API, QueueGunMod; Loads of Ammo's ammo kinds): when it's made. A gun the game reloads
// itself, at once; a gun loaded a round at a time (a gate, a breech, a crank, a bolt fed by hand), once it's empty, so the rounds left
// in it fire as the kind they were; a magazine gun, once its magazine is out of it and in neither hand (stowed or dropped), so the next
// magazine drawn is of the new kind.
enum class ModWaits : std::uint8_t { Now, Empty, MagazineOut };
inline ModWaits ModWaitsFor(bool a_byHand, bool a_oneAtATime) {
    return !a_byHand ? ModWaits::Now : a_oneAtATime ? ModWaits::Empty : ModWaits::MagazineOut;
}
// Whether the gun's as its queued mod waits for: a_phase the magazine's (a single-round gun's Held: a round in the hand), a_falling a
// dropped magazine still sliding out of the well (once it's clear of the gun it may fall on), a_count the game's count of the gun.
// An empty gun with a round in the hand waits for it: that round left the inventory as the old kind, and the change would give it
// back as the new one.
inline bool QueuedModCanBeMade(ModWaits a_waits, Phase a_phase, bool a_falling, int a_count) {
    switch (a_waits) {
    case ModWaits::Now: return true;
    case ModWaits::Empty: return a_count <= 0 && a_phase != Phase::Held;
    case ModWaits::MagazineOut: return a_phase == Phase::Out && !a_falling;
    }
    return false;
}

// The slide let go after being drawn back. Brings up the waiting magazine's first round, if there is one.
inline int Racked(Gun& g) {
    g.locked = false;
    if (g.waiting > 0) {
        const int count = g.waiting;
        g.waiting = -1;
        g.chambered = true;
        g.last = count;
        return count;
    }
    g.waiting = -1;
    return -1;
}

// Is there any reason to work the slide?
inline bool SlideWanted(const Gun& g) { return !g.cell && (g.locked || g.waiting >= 0); }

// [Reload] bWorkLever, the user's NVVR design: a single-round gun's lever is worked after every shot by the gun hand's wrist, turned down
// and back up while both hands hold the gun. a_share is how far through the stroke the wrist is (0 at rest, 1 all of it). Worked once
// it went nearly all the way (a_full) and came back near rest (a_home), or the hands let go after the full stroke.
struct Lever { bool back = false; float share = 0; };
struct LeverStep { bool reachedBack = false, worked = false; };
inline LeverStep StepLever(Lever& a, bool a_held, float a_share, float a_full = 0.9f, float a_home = 0.15f) {
    LeverStep out;
    if (!a_held) {
        a.share = 0;
        if (a.back) { a.back = false; out.worked = true; }
        return out;
    }
    if (!std::isfinite(a_share) || a_share < 0) a_share = 0;
    if (a_share > 1) a_share = 1;
    a.share = a_share;
    if (a_share >= a_full && !a.back) { a.back = true; out.reachedBack = true; }
    if (a.back && a_share <= a_home) { a.back = false; out.worked = true; }
    return out;
}
// [Reload] bWorkPump: a pump gun's stroke is the lever's, its share how far the off hand has come back towards the gun hand since both
// took hold, of the forend's travel. Pushed past where it took hold is home (StepLever clamps it to 0).
inline float PumpShare(float a_backUnits, float a_travelUnits) { return a_travelUnits > 0 ? a_backUnits / a_travelUnits : 0.0f; }
// The lever worked: rounds fed into an empty gun come up; after a shot the next round is chambered; with a round already chambered, that
// round is thrown out and the next fed (with bLoseDropped it's lost from the inventory). Writes the count through setCount.
struct Cocking { int setCount = -1, removeRounds = 0; bool chambered = false, thrown = false; };
inline Cocking Cocked(Gun& g, int a_count, bool a_loseDropped) {
    Cocking out;
    if (g.waiting > 0) {
        out.setCount = Racked(g);
        out.chambered = true;
    } else if (!g.chambered && a_count > 0) {
        g.chambered = true;
        g.locked = false;
        out.chambered = true;
    } else if (g.chambered && a_count > 0) {
        out.thrown = true;
        out.setCount = a_count - 1;
        out.removeRounds = a_loseDropped ? 1 : 0;
        g.chambered = out.setCount > 0;
        g.locked = out.setCount <= 0;
        out.chambered = g.chambered;
        g.last = out.setCount;
    }
    return out;
}
// The trigger is kept from the game: bWorkLever or bWorkBolt, a round to come up and none chambered. An empty gun is the game's own to click.
inline bool TriggerWithheld(const Gun& g, int a_count, bool a_cocking) { return a_cocking && !g.chambered && a_count > 0; }

// [Reload] bWorkBolt, the user's NVVR design: a bolt action's bolt in the left hand is turned up about the barrel's line (a_liftMax degrees),
// drawn back along it (a_travel units), pushed home and turned down. It turns only while home and comes back only once turned up, and stays
// where it's let go. a_angle is the hand's angle about the bolt's line, up positive; a_along how far back along the barrel it is; both
// count from where the hand took hold, so a bolt left open is taken up again where it is. Worked once drawn back (a_share of the travel),
// then home and turned down.
// [Reload] bBoltGrabAtHandle: the handle's knob is the bolt's point farthest from the line it turns about, its own y through its origin
// (BoltDrawn turns it so). Fed every point of the bolt's shapes in its axes.
struct BoltHandle {
    math::Vec3 at{};
    float      r2 = -1;
    int        points = 0;
    void Add(const math::Vec3& a_p) {
        ++points;
        const float d = a_p.x * a_p.x + a_p.z * a_p.z;
        if (std::isfinite(d) && d > r2) { r2 = d; at = a_p; }
    }
    bool  Found() const { return r2 > 0; }
    float FromLine() const { return r2 > 0 ? std::sqrt(r2) : 0.0f; }
};
struct Bolt { bool held = false, back = false; float lift = 0, pull = 0, angleAt = 0, alongAt = 0; };
struct BoltStep { bool grabbed = false, back = false, worked = false, letGo = false, dropped = false; };
inline bool BoltClosed(const Bolt& b, float a_liftMax, float a_travel) { return b.pull <= 0.05f * a_travel && b.lift <= 0.1f * a_liftMax; }
// a_drop ([Reload] fBoltDropShare): let go home and turned up no more than this share of the lift, it drops shut, and if it had been back
// it's worked. 0: it stays where it's let go.
inline BoltStep StepBolt(Bolt& b, bool a_take, bool a_grip, float a_angle, float a_along, float a_liftMax, float a_travel, float a_share = 0.9f, float a_drop = 0) {
    BoltStep out;
    if (!b.held) {
        if (!a_take || !a_grip) return out;
        b.held = true;
        out.grabbed = true;
        b.angleAt = a_angle - b.lift;
        b.alongAt = a_along - b.pull;
    }
    if (!a_grip) {
        b.held = false;
        out.letGo = true;
        if (a_drop > 0 && b.lift > 0 && b.pull <= 0.05f * a_travel && b.lift <= a_drop * a_liftMax) {
            b.lift = 0;
            out.dropped = true;
            if (b.back) { b.back = false; out.worked = true; }
        }
        return out;
    }
    if (!(a_liftMax > 0) || !(a_travel > 0) || !std::isfinite(a_angle) || !std::isfinite(a_along)) return out;
    // Back along the barrel it stays turned up; home it turns. Each measure follows the hand from where it took hold, and a hand past a
    // stop takes the stop with it, so coming back moves the bolt at once.
    b.lift = b.pull > 0.05f * a_travel ? a_liftMax : std::clamp(a_angle - b.angleAt, 0.0f, a_liftMax);
    b.angleAt = a_angle - b.lift;
    b.pull = b.lift >= a_share * a_liftMax ? std::clamp(a_along - b.alongAt, 0.0f, a_travel) : 0.0f;
    b.alongAt = a_along - b.pull;
    if (b.pull >= a_share * a_travel && !b.back) { b.back = true; out.back = true; }
    if (b.back && BoltClosed(b, a_liftMax, a_travel)) { b.back = false; out.worked = true; }
    return out;
}

// The slide in the left hand: gripped near it, it follows the hand back along its travel. Let go after nearly all
// of it, it's racked. pull is how far back it sits: the hand's while held, all of it while locked, none otherwise.
struct Slide { bool held = false, back = false; float pull = 0; };
struct SlideStep { bool grabbed = false, reachedBack = false, racked = false, letGo = false; };
inline SlideStep StepSlide(Slide& s, bool gripPressed, bool grip, bool atSlide, bool wanted, float along, float travel,
                           bool locked, float fullShare) {
    SlideStep out;
    if (!s.held) {
        if (gripPressed && atSlide && wanted) { s.held = true; s.back = false; out.grabbed = true; }
        else { s.pull = locked ? travel : 0; return out; }
    }
    if (!grip) {
        out.letGo = true;
        out.racked = s.back;
        s.held = false;
        s.back = false;
        s.pull = locked && !out.racked ? travel : 0;
        return out;
    }
    float p = (locked ? travel : 0) + (std::isfinite(along) ? along : 0);
    if (p < 0) p = 0;
    if (p > travel) p = travel;
    s.pull = p;
    if (travel > 0 && p >= travel * fullShare && !s.back) { s.back = true; out.reachedBack = true; }
    return out;
}

// A magazine let go of. Out of the gun ([Reload] fEjectSpeed): it slides out along the well's line at a speed, with the gun while it's in
// it, so it can't pass through the gun, and from the mouth falls free with that speed. From the hand, or at speed 0, it falls from where
// it is. Until the floor; no bounce yet. Positions are its origin's, in the world.
struct Fall {
    bool active = false, free = false;
    float age = 0;
    float out = 0, speed = 0;    // in the well: how far it is from seated, and how fast it's going out
    math::Vec3 at, velocity;     // free
    bool landed = false;         // [Reload] bDropLands: on the floor under it, settling over landedAge
    float landedAge = 0;
};
// Out of the well from a_out along its line at a_speed (units a second); at 0, free where it sits.
inline Fall EjectFall(float a_out, float a_speed) {
    Fall f;
    f.active = true;
    f.out = std::max(a_out, 0.0f);
    f.speed = a_speed > 0 ? a_speed : 0;
    return f;
}
inline Fall DropFall(const math::Vec3& a_at) {
    Fall f;
    f.active = f.free = true;
    f.at = a_at;
    return f;
}
// One frame. a_seated and a_down: where the magazine sits in the gun and the well's line out of it (unit), in the world, this frame;
// a_length: how far it goes from seated until it's clear of the mouth. Returns true the frame it leaves the well.
inline bool StepFall(Fall& f, float dt, const math::Vec3& a_seated, const math::Vec3& a_down, float a_length, float floorZ, float gravity) {
    if (!f.active || !std::isfinite(dt) || dt <= 0) return false;
    f.age += dt;
    bool left = false;
    if (!f.free) {
        if (f.speed > 0) f.out += f.speed * dt;
        if (f.speed > 0 && f.out < a_length) {
            f.at = math::Add(a_seated, math::Scale(a_down, f.out));
            return false;
        }
        f.free = left = true;
        f.at = math::Add(a_seated, math::Scale(a_down, f.speed > 0 ? std::max(a_length, 0.0f) : f.out));
        f.velocity = math::Scale(a_down, f.speed);
    }
    f.velocity.z -= gravity * dt;
    f.at = math::Add(f.at, math::Scale(f.velocity, dt));
    if (f.at.z < floorZ) { f.at.z = floorZ; f.velocity = {}; }
    return left;
}

// [Reload] bDropLands: a dropped magazine on what's under it, lying on its flattest side. a_lo and a_hi: its box in its own axes, about its
// origin. LyingTurn: a_turn (its turn in the world as it lands) turned the least way that puts the box's thinnest axis upright, up or
// down, whichever is nearer. Corner: the lowest (a_highest false) or highest of the box's corners, turned and scaled, as a height
// from its origin. So a magazine at rest has its origin Corner(turn, ..., false) above the floor, negated.
inline math::Mat3 LyingTurn(const math::Mat3& a_turn, const math::Vec3& a_lo, const math::Vec3& a_hi) {
    const math::Vec3 size = math::Sub(a_hi, a_lo);
    const int thin = size.x <= size.y && size.x <= size.z ? 0 : size.y <= size.z ? 1 : 2;
    const math::Vec3 d = math::Column(a_turn, thin);
    if (std::fabs(d.z) > 0.9999f) return a_turn;   // upright already (TurnFromTo can't turn a way onto its opposite, nor need to)
    return math::Mul(math::TurnFromTo(d, { 0, 0, d.z >= 0 ? 1.0f : -1.0f }), a_turn);
}
inline float Corner(const math::Mat3& a_turn, const math::Vec3& a_lo, const math::Vec3& a_hi, float a_scale, bool a_highest) {
    float out = a_highest ? -std::numeric_limits<float>::max() : std::numeric_limits<float>::max();
    for (int i = 0; i < 8; ++i) {
        const math::Vec3 c{ i & 1 ? a_hi.x : a_lo.x, i & 2 ? a_hi.y : a_lo.y, i & 4 ? a_hi.z : a_lo.z };
        const float z = math::Mul(a_turn, c).z * a_scale;
        out = a_highest ? std::max(out, z) : std::min(out, z);
    }
    return out;
}

// Ticks in the left hand from rangeCm out, quicker as the held magazine nears the well. The seconds until the next,
// or 0 for none. From the FNV mod, where a player couldn't otherwise find the well on one gun.
inline float GuideInterval(float distanceCm, float rangeCm) {
    if (!std::isfinite(distanceCm) || distanceCm < 0 || !(rangeCm > 0) || distanceCm > rangeCm) return 0;
    return 0.06f + 0.44f * (distanceCm / rangeCm);
}

// Where a fresh magazine is taken from: the hand no further forward than this, no further below the head, no further to either side. Centimetres from the head.
struct Shoulder { float forward = 10, below = 35, side = 60; };
inline bool AtShoulder(float right, float forward, float up, const Shoulder& limits) {
    return forward <= limits.forward && up >= -limits.below && std::fabs(right) <= limits.side;
}

// A form id in hex, or 0 if it isn't one. Letters either way, with or without 0x.
inline std::uint32_t FormOf(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) text.remove_prefix(2);
    std::uint32_t out = 0;
    const auto r = std::from_chars(text.data(), text.data() + text.size(), out, 16);
    return r.ec == std::errc{} && r.ptr == text.data() + text.size() ? out : 0;
}

// Is this form on a comma-separated list of them in hex? * is everything.
inline bool OnList(std::string_view list, std::uint32_t form) {
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view one = list.substr(0, comma);
        if (one.find('*') != std::string_view::npos || (form != 0 && FormOf(one) == form)) return true;
        if (comma == std::string_view::npos) break;
        list.remove_prefix(comma + 1);
    }
    return false;
}

// Is this weapon, as plugin|id (NGVR-Weapons.ini's names), on a comma-separated list of them? Case and spaces don't matter, nor
// leading zeros in the id.
inline bool OnKeys(std::string_view list, std::string_view key) {
    const auto trim = [](std::string_view s) {
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
        return s;
    };
    const auto split = [&](std::string_view s, std::string_view& plugin, std::uint32_t& id) {
        s = trim(s);
        const auto bar = s.rfind('|');
        if (bar == std::string_view::npos) return false;
        plugin = trim(s.substr(0, bar));
        id = FormOf(s.substr(bar + 1));
        return !plugin.empty() && id != 0;
    };
    const auto same = [](std::string_view a, std::string_view b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            const char x = a[i] >= 'A' && a[i] <= 'Z' ? static_cast<char>(a[i] - 'A' + 'a') : a[i];
            const char y = b[i] >= 'A' && b[i] <= 'Z' ? static_cast<char>(b[i] - 'A' + 'a') : b[i];
            if (x != y) return false;
        }
        return true;
    };
    std::string_view plugin;
    std::uint32_t id = 0;
    if (!split(key, plugin, id)) return false;
    while (!list.empty()) {
        const auto comma = list.find(',');
        std::string_view onePlugin;
        std::uint32_t oneId = 0;
        if (split(list.substr(0, comma), onePlugin, oneId) && oneId == id && same(onePlugin, plugin)) return true;
        if (comma == std::string_view::npos) break;
        list.remove_prefix(comma + 1);
    }
    return false;
}

// Is this gun on a comma-separated list of [Reload] sWeapons' kind? Each entry is * for any gun, a form id in hex as the game has it
// while running, or plugin|id as NGVR-Weapons.ini names it (a_key, Reload.cpp's KeyOf). Hex can only name a gun the same way in every load
// order when it's from Fallout4.esm: a DLC's or a light plugin's id depends on where the plugin loads. plugin|id doesn't.
inline bool Listed(std::string_view list, std::uint32_t form, std::string_view key) {
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view one = list.substr(0, comma);
        if (one.find('*') != std::string_view::npos) return true;
        if (one.find('|') != std::string_view::npos ? OnKeys(one, key) : form != 0 && FormOf(one) == form) return true;
        if (comma == std::string_view::npos) break;
        list.remove_prefix(comma + 1);
    }
    return false;
}

// Which gun is taken by the rules of [Reload] sWeapons and sSkipWeapons.
inline bool Manual(std::string_view weapons, std::string_view skip, std::uint32_t form, std::string_view key = {}) {
    return !Listed(skip, form, key) && Listed(weapons, form, key);
}

// The four sounds of a gun, as sound descriptor forms. 0 is silence, and kUnset takes the default.
inline constexpr std::uint32_t kUnset = 0xFFFFFFFF;
struct Sounds { std::uint32_t magOut = kUnset, magIn = kUnset, boltOpen = kUnset, boltClose = kUnset; };

// A sound named plugin|id, as the form the game has for it now, or 0 when it hasn't one: Reload.cpp asks the data handler, the tests
// a table. A place in hex is the game's form id already and isn't asked about.
using SoundLookup = std::uint32_t (*)(std::string_view a_plugin, std::uint32_t a_id, void* a_context);

// A gun's own sounds on the default's: "out,in,open,close", where a place left blank comes from the default and 0 is silence. Each place
// is a form id in hex, or plugin|id ("dlccoast.esm|05d430"), which a_lookup turns into the game's form; one it can't find keeps the default.
inline Sounds SoundsFrom(std::string_view text, const Sounds& fallback, SoundLookup a_lookup = nullptr, void* a_context = nullptr) {
    Sounds out = fallback;
    std::uint32_t* const places[]{ &out.magOut, &out.magIn, &out.boltOpen, &out.boltClose };
    for (auto* place : places) {
        const auto comma = text.find(',');
        std::string_view one = text.substr(0, comma);
        while (!one.empty() && (one.front() == ' ' || one.front() == '\t')) one.remove_prefix(1);
        while (!one.empty() && (one.back() == ' ' || one.back() == '\t')) one.remove_suffix(1);
        if (!one.empty()) {
            const auto bar = one.find('|');
            if (bar == std::string_view::npos) {
                std::uint32_t value = 0;
                const auto r = std::from_chars(one.data(), one.data() + one.size(), value, 16);
                if (r.ec == std::errc{} && r.ptr == one.data() + one.size()) *place = value;
            } else if (bar > 0 && a_lookup) {
                const std::string_view id = one.substr(bar + 1);
                std::uint32_t value = 0;
                const auto r = std::from_chars(id.data(), id.data() + id.size(), value, 16);
                if (!id.empty() && r.ec == std::errc{} && r.ptr == id.data() + id.size())
                    if (const auto form = a_lookup(one.substr(0, bar), value, a_context)) *place = form;
            }
        }
        if (comma == std::string_view::npos) break;
        text.remove_prefix(comma + 1);
    }
    return out;
}

// Where one gun's sounds in sGunSounds end: at the '|' that starts the next gun. A '|' after a '.' in the same place belongs to that
// place, a sound named plugin|id: a hex id has no '.', and a plugin's name has its extension. Tested in ReloadTests.
inline std::size_t SoundsEnd(std::string_view text) {
    bool dot = false, bar = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == ',') dot = bar = false;
        else if (c == '.') dot = true;
        else if (c == '|') {
            if (dot && !bar) bar = true;
            else return i;
        }
    }
    return std::string_view::npos;
}

// A gun's own sounds from [Reload] sGunSounds, "gun:out,in,open,close|gun:...", each on the default's, or nothing if the gun isn't there.
// An entry's gun runs to its ':': its form in hex, or plugin|id as NGVR-Weapons.ini names it (OnKeys). The last entry for a gun counts.
// The sounds are as SoundsFrom takes them.
inline std::optional<Sounds> GunSoundsFor(std::string_view text, const Sounds& fallback, std::uint32_t form, std::string_view key, SoundLookup a_lookup = nullptr,
    void* a_context = nullptr) {
    std::optional<Sounds> out;
    while (!text.empty()) {
        const auto colon = text.find(':');
        if (colon == std::string_view::npos) break;
        const std::string_view gun = text.substr(0, colon);
        text.remove_prefix(colon + 1);
        const auto end = SoundsEnd(text);
        const std::string_view value = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        if (gun.find('|') != std::string_view::npos ? OnKeys(gun, key) : form != 0 && FormOf(gun) == form) out = SoundsFrom(value, fallback, a_lookup, a_context);
    }
    return out;
}

// The button that ejects, by name, as a hand and one of Headset.h's bits. False for a name that isn't one.
struct Button { int hand = 1; std::uint32_t bit = 1; };
inline bool ButtonFrom(std::string_view name, Button& out) {
    const struct { std::string_view name; int hand; std::uint32_t bit; } known[]{
        { "RightA", 1, 1 << 0 }, { "RightB", 1, 1 << 1 }, { "RightStick", 1, 1 << 4 },
        { "LeftA", 0, 1 << 0 },  { "LeftB", 0, 1 << 1 },  { "LeftStick", 0, 1 << 4 },
    };
    for (const auto& k : known) {
        if (k.name == name) { out = { k.hand, k.bit }; return true; }
    }
    return false;
}

// Two of those, "RightA,LeftA": pressed together, as [Reload] sLearnReset has them. False unless both are buttons.
inline bool ButtonPairFrom(std::string_view names, Button& a, Button& b) {
    const auto comma = names.find(',');
    if (comma == std::string_view::npos) return false;
    const auto trim = [](std::string_view v) {
        while (!v.empty() && v.front() == ' ') v.remove_prefix(1);
        while (!v.empty() && v.back() == ' ') v.remove_suffix(1);
        return v;
    };
    Button x, y;
    if (!ButtonFrom(trim(names.substr(0, comma)), x) || !ButtonFrom(trim(names.substr(comma + 1)), y)) return false;
    a = x;
    b = y;
    return true;
}

// Who has the left grip. While the reload wants it, or took it, it isn't anyone else's until it's let go: a magazine seats with the grip still down,
// and without this the same press would then become the two-handed grip.
inline bool OwnsGrip(bool wants, bool grip, bool& latched) {
    if (!grip) latched = false;
    else if (wants) latched = true;
    return wants || latched;
}

// ---- Revolvers and break-actions: opened, loaded, closed ([Reload] bBreeches) ----
// The user's NVVR design (nvvr-hands/src/MagazineLogic.h, StepBreech and StepFlick, the user's own code after the fork): the eject button's
// tap opens it, and the trigger then only clicks; the left grip over a shoulder takes a load (a moon clip, a speedloader, shells), and pushed
// into the chambers it loads what the gun holds; a flick of the gun upwards, or the tap again, closes it.
enum class BreechPhase : std::uint8_t { Closed, Open, Held };
struct Breech {
    BreechPhase phase = BreechPhase::Closed;
    bool gripWas = false;
};
// loaded: the gun's count; carried: all the gun's ammo the player has, the loaded rounds among it, as the game counts it.
struct BreechIn {
    bool tap = false, grip = false, atShoulder = false, seated = false, flick = false;
    int loaded = 0, capacity = 0, carried = 0;
};
struct BreechStep {
    bool opened = false, taken = false, loaded = false, dropped = false, closed = false;
};
inline BreechStep StepBreech(Breech& b, const BreechIn& in) {
    BreechStep out;
    const bool pressed = in.grip && !b.gripWas;
    b.gripWas = in.grip;
    switch (b.phase) {
    case BreechPhase::Closed:
        if (in.tap) { b.phase = BreechPhase::Open; out.opened = true; }
        break;
    case BreechPhase::Open:
        if (in.tap || in.flick) { b.phase = BreechPhase::Closed; out.closed = true; }
        else if (pressed && in.atShoulder && in.loaded < in.capacity && in.carried > in.loaded) { b.phase = BreechPhase::Held; out.taken = true; }
        break;
    case BreechPhase::Held:
        if (in.seated) { b.phase = BreechPhase::Open; out.loaded = true; }
        else if (!in.grip) { b.phase = BreechPhase::Open; out.dropped = true; }
        break;
    }
    return out;
}

// A flick upwards: the gun's elevation (degrees) risen by a_rise within a_window seconds.
struct Flick {
    float when[16]{}, angle[16]{};
    unsigned count = 0, next = 0;
    float clock = 0;
};
inline bool StepFlick(Flick& f, float dt, float elevation, float a_window = 0.15f, float a_rise = 25) {
    if (!std::isfinite(dt) || dt < 0 || !std::isfinite(elevation)) return false;
    f.clock += dt;
    bool flick = false;
    for (unsigned i = 0; i < f.count; ++i)
        if (f.clock - f.when[i] <= a_window && elevation - f.angle[i] >= a_rise) flick = true;
    if (flick) { f.count = 0; f.next = 0; return true; }
    f.when[f.next] = f.clock;
    f.angle[f.next] = elevation;
    f.next = (f.next + 1) % 16;
    if (f.count < 16) ++f.count;
    return false;
}

// A way out of the gun in a magazine's own axes, as sCellWeapons and sMagazineWays give it: an axis (x, -x, y, -y, z or -z, any case, an
// optional +), or three numbers apart by spaces or '/' (the Baseball Launcher's can, "0.71 0 0.71": up and right at 45 degrees, as the
// Gatling Laser's reload it plays has it), made a unit. False, and a_down left, for anything else or a zero vector.
inline bool ParseWay(std::string_view way, math::Vec3& a_down) {
    while (!way.empty() && (way.front() == ' ' || way.front() == '\t')) way.remove_prefix(1);
    while (!way.empty() && (way.back() == ' ' || way.back() == '\t')) way.remove_suffix(1);
    std::string_view axis = way;
    float sign = 1;
    if (!axis.empty() && (axis.front() == '-' || axis.front() == '+')) { sign = axis.front() == '-' ? -1.0f : 1.0f; axis.remove_prefix(1); }
    if (axis.size() == 1) {
        const char a = axis.front() >= 'A' && axis.front() <= 'Z' ? static_cast<char>(axis.front() - 'A' + 'a') : axis.front();
        if (a < 'x' || a > 'z') return false;
        a_down = { a == 'x' ? sign : 0.0f, a == 'y' ? sign : 0.0f, a == 'z' ? sign : 0.0f };
        return true;
    }
    if (way.size() > 63) return false;
    char buf[64]{};
    for (std::size_t i = 0; i < way.size(); ++i) buf[i] = way[i] == '/' ? ' ' : way[i];
    float v[3]{};
    const char* p = buf;
    for (float& c : v) {
        char* end = nullptr;
        c = std::strtof(p, &end);
        if (end == p) return false;
        p = end;
    }
    while (*p == ' ' || *p == '\t') ++p;
    const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (*p != 0 || !(length > 1e-3f)) return false;
    a_down = { v[0] / length, v[1] / length, v[2] / length };
    return true;
}

// [Reload] sCellWeapons: a gun whose cell, core or drum is a shape of its own under WeaponMagazine, "plugin|id:shape" or
// "plugin|id:shape:way", comma-separated. The shape is the start of its name, any case; the way (ParseWay) is how it runs out of the gun in
// its own axes, or, left out, the face of its box farthest from its origin. False for a gun that isn't there.
struct CellEntry {
    std::string shape;
    bool        way = false;
    math::Vec3  down{ 0, 0, -1 };
};
inline bool CellOf(std::string_view list, std::string_view key, CellEntry& out) {
    const auto trim = [](std::string_view t) {
        while (!t.empty() && (t.front() == ' ' || t.front() == '\t')) t.remove_prefix(1);
        while (!t.empty() && (t.back() == ' ' || t.back() == '\t')) t.remove_suffix(1);
        return t;
    };
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon == std::string_view::npos || !OnKeys(entry.substr(0, colon), key)) continue;
        std::string_view rest = entry.substr(colon + 1);
        const auto second = rest.find(':');
        const std::string_view shape = trim(rest.substr(0, second));
        if (shape.empty()) return false;
        CellEntry e;
        e.shape = std::string(shape);
        if (second != std::string_view::npos) {
            if (!ParseWay(rest.substr(second + 1), e.down)) return false;
            e.way = true;
        }
        out = e;
        return true;
    }
    return false;
}
// [Reload] sMagazineWays: a gun whose magazine, WeaponMagazine itself, goes into the gun another way than up its own -z: "plugin|id:way",
// comma-separated, the way (ParseWay) it comes out of the gun in its own axes. False, and a_down left, for a gun not listed or a way that
// isn't one.
inline bool MagazineWayOf(std::string_view list, std::string_view key, math::Vec3& a_down) {
    const auto trim = [](std::string_view t) {
        while (!t.empty() && (t.front() == ' ' || t.front() == '\t')) t.remove_prefix(1);
        while (!t.empty() && (t.back() == ' ' || t.back() == '\t')) t.remove_suffix(1);
        return t;
    };
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon == std::string_view::npos || !OnKeys(entry.substr(0, colon), key)) continue;
        return ParseWay(trim(entry.substr(colon + 1)), a_down);
    }
    return false;
}
// A place on a weapon, "plugin|id:x y z" or "plugin|id:x y z x y z", comma-separated, in units on its node's frame ([Hands]
// sTwoHandGrips): a point, or a stretch between two (a_b is a_a for a point). False, both left, for a weapon not listed or a place
// that isn't three or six numbers.
inline bool PlaceOf(std::string_view list, std::string_view key, math::Vec3& a_a, math::Vec3& a_b) {
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon == std::string_view::npos || !OnKeys(entry.substr(0, colon), key)) continue;
        const std::string_view text = entry.substr(colon + 1);
        if (text.size() > 63) return false;
        char buf[64]{};
        for (std::size_t i = 0; i < text.size(); ++i) buf[i] = text[i];
        float v[6]{};
        const char* p = buf;
        int read = 0;
        for (float& c : v) {
            while (*p == ' ' || *p == '\t') ++p;
            if (*p == 0) break;
            char* end = nullptr;
            c = std::strtof(p, &end);
            if (end == p) return false;
            p = end;
            ++read;
        }
        while (*p == ' ' || *p == '\t') ++p;
        if (*p != 0 || (read != 3 && read != 6)) return false;
        a_a = { v[0], v[1], v[2] };
        a_b = read == 6 ? math::Vec3{ v[3], v[4], v[5] } : a_a;
        return true;
    }
    return false;
}
// [Reload] sGraphEvents: a gun whose own animation graph is told of a reload done by hand, "plugin|id:event/event...", comma-separated,
// the events sent in that order. The Acid Soaker's jar empties a step at each shot and fills on its graph's weaponFireEffect (any state to
// full), which the game's reload animation sends at 1.37 s and a reload by hand didn't. False,
// a_events left, for a gun not listed or with no events.
inline bool GraphEventsOf(std::string_view list, std::string_view key, std::vector<std::string>& a_events) {
    const auto trim = [](std::string_view t) {
        while (!t.empty() && (t.front() == ' ' || t.front() == '\t')) t.remove_prefix(1);
        while (!t.empty() && (t.back() == ' ' || t.back() == '\t')) t.remove_suffix(1);
        return t;
    };
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon == std::string_view::npos || !OnKeys(entry.substr(0, colon), key)) continue;
        std::vector<std::string> events;
        std::string_view rest = entry.substr(colon + 1);
        while (!rest.empty()) {
            const auto slash = rest.find('/');
            const std::string_view one = trim(rest.substr(0, slash));
            rest.remove_prefix(slash == std::string_view::npos ? rest.size() : slash + 1);
            if (!one.empty()) events.emplace_back(one);
        }
        if (events.empty()) return false;
        a_events = std::move(events);
        return true;
    }
    return false;
}
// [Reload] sGateShifts: where a round goes in, moved from its gate on the gun, "plugin|id:x/y/z" in units on the gun's own axes,
// comma-separated. False, a_shift left, for a gun that isn't there or an entry without three numbers.
inline bool GateShiftOf(std::string_view list, std::string_view key, math::Vec3& a_shift) {
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon == std::string_view::npos || !OnKeys(entry.substr(0, colon), key)) continue;
        const std::string_view way = entry.substr(colon + 1);
        if (way.size() > 63) return false;
        char buf[64]{};
        for (std::size_t i = 0; i < way.size(); ++i) buf[i] = way[i] == '/' ? ' ' : way[i];
        float v[3]{};
        const char* p = buf;
        for (float& c : v) {
            char* end = nullptr;
            c = std::strtof(p, &end);
            if (end == p || !std::isfinite(c)) return false;
            p = end;
        }
        while (*p == ' ' || *p == '\t') ++p;
        if (*p != 0) return false;
        a_shift = { v[0], v[1], v[2] };
        return true;
    }
    return false;
}
// [Reload] sAmmoModelWeapons: a gun loaded a round at a time with its ammo's own model, "plugin|id", "plugin|id:gate" or
// "plugin|id:gate:flag", comma-separated, with one or more flags after the gate, each after a ':'. The gate is the node the round goes in
// at, WeaponMagazine if it isn't given. "all": the one in the hand is as many as the gun has room for and there are to spare, all in at
// once (a_whole). "gun": the one in the hand is a copy of what the gate holds in the gun's own model rather than the ammo's model (a_gun),
// for a mod that changes what's loaded but not the ammo: the Fat Man's Experimental MIRV, a pack of nukes on the mini nuke's ammo. False
// for a gun that isn't there.
// A per-gun number, "plugin|id:number", comma-separated: the gun's, 0 if it isn't listed or the number isn't one above 0. The last
// entry for a gun counts. [Reload] sWellMouths (how far down its well's line a gun's magazine or cell is taken in from, in place of
// its whole length or bWellMouthAtParts's) and sCapacities.
inline float PerGunNumber(std::string_view list, std::string_view key) {
    float out = 0;
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon == std::string_view::npos || !OnKeys(entry.substr(0, colon), key)) continue;
        std::string_view number = entry.substr(colon + 1);
        while (!number.empty() && (number.front() == ' ' || number.front() == '\t')) number.remove_prefix(1);
        while (!number.empty() && (number.back() == ' ' || number.back() == '\t')) number.remove_suffix(1);
        if (number.empty() || number.size() > 31) continue;
        char buf[32]{};
        number.copy(buf, number.size());
        char* end = nullptr;
        const float v = std::strtof(buf, &end);
        out = end == buf + number.size() && v > 0 ? v : 0.0f;
    }
    return out;
}
inline float WellMouthOf(std::string_view list, std::string_view key) { return PerGunNumber(list, key); }
// [Reload] sCovers: a cover on the gun opened while its magazine's out, "plugin|id:node:degrees:way", comma-separated: the cover's node by
// name, and how far it turns about an axis of its own (ParseWay's), as the game's reload turns it (CrankTurn's sense). The degrees and the
// way are the last two fields, so a shape's name with its own colon ("RailwayRifleLid:0") is a node. The last entry for a gun counts.
// False for a gun not listed, or an entry without a node, a number of degrees from -360 to 360, or a way.
struct CoverEntry {
    std::string node;
    float       degrees = 0;
    math::Vec3  axis{ 0, 0, 1 };
};
inline bool CoverOf(std::string_view list, std::string_view key, CoverEntry& out) {
    const auto trim = [](std::string_view t) {
        while (!t.empty() && (t.front() == ' ' || t.front() == '\t')) t.remove_prefix(1);
        while (!t.empty() && (t.back() == ' ' || t.back() == '\t')) t.remove_suffix(1);
        return t;
    };
    bool found = false;
    CoverEntry last;
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon == std::string_view::npos || !OnKeys(entry.substr(0, colon), key)) continue;
        std::string_view rest = entry.substr(colon + 1);
        const auto third = rest.rfind(':');
        const auto second = third == std::string_view::npos || third == 0 ? std::string_view::npos : rest.rfind(':', third - 1);
        found = false;
        if (second == std::string_view::npos) continue;
        CoverEntry e;
        e.node = std::string(trim(rest.substr(0, second)));
        const std::string degrees(trim(rest.substr(second + 1, third - second - 1)));
        char* end = nullptr;
        e.degrees = degrees.empty() ? 0.0f : std::strtof(degrees.c_str(), &end);
        if (e.node.empty() || degrees.empty() || !end || *end || !std::isfinite(e.degrees) || std::fabs(e.degrees) > 360.0f) continue;
        if (!ParseWay(rest.substr(third + 1), e.axis)) continue;
        last = e;
        found = true;
    }
    if (found) out = last;
    return found;
}
// [Reload] sCapacities: how many a gun holds, in place of the game's: the Flare Gun's is 0, a flare at a time. 0 = the game's.
inline int CapacityOf(std::string_view list, std::string_view key) {
    const float n = PerGunNumber(list, key);
    return n >= 1 && n <= 10000 ? static_cast<int>(n) : 0;
}

// What the gun holds with a_listed from sCapacities (0: none listed), where the game's instance says a_game and the gun's own record
// a_base: the listed number, unless a mod made the game's 0 where the record's isn't, as the legendary Never Ending does (its gun never
// reloads, so NGVR leaves it alone). The Flare Gun's record says 0 too, so its entry of 1 still counts.
inline int CapacityWith(int a_listed, int a_game, int a_base) {
    if (a_listed <= 0) return a_game;
    return a_game <= 0 && a_base > 0 ? a_game : a_listed;
}

inline bool AmmoModelOf(std::string_view list, std::string_view key, std::string& gate, bool* a_whole = nullptr, bool* a_gun = nullptr) {
    const auto trim = [](std::string_view t) {
        while (!t.empty() && (t.front() == ' ' || t.front() == '\t')) t.remove_prefix(1);
        while (!t.empty() && (t.back() == ' ' || t.back() == '\t')) t.remove_suffix(1);
        return t;
    };
    const auto is = [](std::string_view a_flag, std::string_view a_word) {
        if (a_flag.size() != a_word.size()) return false;
        for (std::size_t i = 0; i < a_word.size(); ++i)
            if ((a_flag[i] | 0x20) != a_word[i]) return false;
        return true;
    };
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (!OnKeys(entry.substr(0, colon), key)) continue;
        std::string_view rest = colon == std::string_view::npos ? std::string_view{} : entry.substr(colon + 1);
        const auto second = rest.find(':');
        const std::string_view name = trim(rest.substr(0, second));
        rest.remove_prefix(second == std::string_view::npos ? rest.size() : second + 1);
        bool whole = false, gun = false;
        while (second != std::string_view::npos && !rest.empty()) {
            const auto next = rest.find(':');
            const std::string_view flag = trim(rest.substr(0, next));
            whole = whole || is(flag, "all");
            gun = gun || is(flag, "gun");
            rest.remove_prefix(next == std::string_view::npos ? rest.size() : next + 1);
        }
        gate = name.empty() ? std::string("WeaponMagazine") : std::string(name);
        if (a_whole) *a_whole = whole;
        if (a_gun) *a_gun = gun;
        return true;
    }
    return false;
}

// Whether a node's name starts with a_start, any case: sCellWeapons' shape among the gun's, whose names may end ":0".
inline bool NameStarts(std::string_view a_name, std::string_view a_start) {
    if (a_start.empty() || a_name.size() < a_start.size()) return false;
    for (std::size_t i = 0; i < a_start.size(); ++i) {
        const char x = a_name[i] >= 'A' && a_name[i] <= 'Z' ? static_cast<char>(a_name[i] - 'A' + 'a') : a_name[i];
        const char y = a_start[i] >= 'A' && a_start[i] <= 'Z' ? static_cast<char>(a_start[i] - 'A' + 'a') : a_start[i];
        if (x != y) return false;
    }
    return true;
}

// How a gun's breech opens, from [Reload] sBreechWeapons: plugin|id:axis:degrees, comma-separated. The opener (the crane, the barrels)
// turns this far about this axis of its own (x, y or z). False if the gun isn't on the list, or its entry doesn't read.
struct Opening {
    int axis = 1;
    float degrees = 0;
    math::Vec3 about{ 0, 1, 0 };   // the axis as a vector: the letter's, or a learned sBreech's (AxisTurn)
    math::Vec3 shift{};            // how far the opener's origin has moved when it's open, in its own axes
};
inline bool OpeningOf(std::string_view list, std::string_view key, Opening& out) {
    while (!list.empty()) {
        const auto comma = list.find(',');
        std::string_view entry = list.substr(0, comma);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon != std::string_view::npos && OnKeys(entry.substr(0, colon), key)) {
            std::string_view rest = entry.substr(colon + 1);
            while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
            if (rest.empty()) return false;
            const char a = rest.front() >= 'A' && rest.front() <= 'Z' ? static_cast<char>(rest.front() - 'A' + 'a') : rest.front();
            if (a < 'x' || a > 'z') return false;
            rest.remove_prefix(1);
            while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
            if (rest.empty() || rest.front() != ':') return false;
            std::string_view number = rest.substr(1);
            while (!number.empty() && number.front() == ' ') number.remove_prefix(1);
            while (!number.empty() && number.back() == ' ') number.remove_suffix(1);
            float degrees = 0;
            const auto [end, error] = std::from_chars(number.data(), number.data() + number.size(), degrees);
            if (error != std::errc{} || end != number.data() + number.size() || !std::isfinite(degrees)) return false;
            out = {};
            out.axis = a - 'x';
            out.degrees = degrees;
            out.about = { out.axis == 0 ? 1.0f : 0.0f, out.axis == 1 ? 1.0f : 0.0f, out.axis == 2 ? 1.0f : 0.0f };
            return true;
        }
        if (comma == std::string_view::npos) break;
        list.remove_prefix(comma + 1);
    }
    return false;
}

// A node's name has one of a comma-separated list of parts in it, any case: [Reload] sBreechLoadShapes.
inline bool NameHasAny(std::string_view a_name, std::string_view a_parts) {
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    while (!a_parts.empty()) {
        const auto comma = a_parts.find(',');
        std::string_view part = a_parts.substr(0, comma);
        while (!part.empty() && part.front() == ' ') part.remove_prefix(1);
        while (!part.empty() && part.back() == ' ') part.remove_suffix(1);
        if (!part.empty() && part.size() <= a_name.size()) {
            for (std::size_t i = 0; i + part.size() <= a_name.size(); ++i) {
                std::size_t j = 0;
                while (j < part.size() && lower(a_name[i + j]) == lower(part[j])) ++j;
                if (j == part.size()) return true;
            }
        }
        if (comma == std::string_view::npos) break;
        a_parts.remove_prefix(comma + 1);
    }
    return false;
}

// A share (0 shut .. 1 open) moved toward its target, all the way in a_seconds.
inline float Toward(float a_share, float a_target, float dt, float a_seconds) {
    if (!(a_seconds > 0)) return a_target;
    const float step = dt / a_seconds;
    return a_share < a_target ? std::min(a_target, a_share + step) : std::max(a_target, a_share - step);
}

// ---- A breech learned from the game's own reload ([Reload] bLearnBreeches) ----

// A turn of a_degrees about a_axis, read the way sBreechWeapons reads "y:100": as the node log's rows, so the right-handed turn the
// other way. AxisTurn({0,1,0}, d) is TurnOf's y turn.
inline math::Mat3 AxisTurn(math::Vec3 a_axis, float a_degrees) {
    a_axis = math::Normalized(a_axis);
    if (math::Length(a_axis) < 0.5f) return {};
    const float half = -math::Rad(a_degrees) * 0.5f, s = std::sin(half);
    return math::MatOf(math::Quat{ std::cos(half), a_axis.x * s, a_axis.y * s, a_axis.z * s });
}

// The other way: a turn as AxisTurn's axis and its degrees, 0 to 180. A turn of nothing has the y axis.
inline float AxisOfTurn(const math::Mat3& a_turn, math::Vec3& a_axis) {
    math::Quat q = math::QuatOf(a_turn);
    const float n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (!(n > 0)) { a_axis = { 0, 1, 0 }; return 0; }
    q = { q.w / n, q.x / n, q.y / n, q.z / n };
    if (q.w < 0) q = { -q.w, -q.x, -q.y, -q.z };
    const float w = std::clamp(q.w, 0.0f, 1.0f), s = std::sqrt(std::max(0.0f, 1 - w * w));
    a_axis = s > 1e-4f ? math::Vec3{ -q.x / s, -q.y / s, -q.z / s } : math::Vec3{ 0, 1, 0 };
    return math::Deg(2 * std::acos(w));
}

// One NGVR-Weapons.ini sBreech, as the learning writes it and a person can edit it, fields split by '|':
//   opener WeaponMagazine|turn 0 1 0 100|shift 0 0.85 0|load MoonClip:0,BulletCase:0,Bullets:0|ejector Child2|push 0 -1 0
// opener: the node that turns; turn: AxisTurn's axis in the opener's own axes, then degrees; shift: how far its origin moves by then
// (the pivot's drift), in its own axes; load: the names of the shapes that come out and go in; ejector and push: a node under the
// opener that pushes the load out, and how far, in the opener's axes. opener, turn and load are needed.
struct BreechRecord {
    std::string opener;
    math::Vec3 axis{ 0, 1, 0 };
    float degrees = 0;
    math::Vec3 shift{};
    std::vector<std::string> load;
    std::string ejector;
    math::Vec3 push{};
};

namespace detail {
inline std::string_view Trim(std::string_view a) {
    while (!a.empty() && (a.front() == ' ' || a.front() == '\t')) a.remove_prefix(1);
    while (!a.empty() && (a.back() == ' ' || a.back() == '\t')) a.remove_suffix(1);
    return a;
}
// a_count numbers split by spaces, and nothing after them.
inline bool Numbers(std::string_view a, float* a_out, int a_count) {
    for (int i = 0; i < a_count; ++i) {
        a = Trim(a);
        const auto [end, error] = std::from_chars(a.data(), a.data() + a.size(), a_out[i]);
        if (error != std::errc{} || !std::isfinite(a_out[i])) return false;
        a.remove_prefix(static_cast<std::size_t>(end - a.data()));
    }
    return Trim(a).empty();
}
}  // namespace detail

inline bool ParseBreech(std::string_view a_text, BreechRecord& a_out) {
    BreechRecord r;
    bool turn = false;
    while (!a_text.empty()) {
        const auto bar = a_text.find('|');
        const std::string_view field = detail::Trim(a_text.substr(0, bar));
        a_text.remove_prefix(bar == std::string_view::npos ? a_text.size() : bar + 1);
        if (field.empty()) continue;
        const auto space = field.find(' ');
        const std::string_view word = field.substr(0, space), value = space == std::string_view::npos ? std::string_view{} : detail::Trim(field.substr(space + 1));
        float v[4]{};
        if (word == "opener") r.opener = std::string(value);
        else if (word == "turn") { if (!detail::Numbers(value, v, 4)) return false; r.axis = { v[0], v[1], v[2] }; r.degrees = v[3]; turn = true; }
        else if (word == "shift") { if (!detail::Numbers(value, v, 3)) return false; r.shift = { v[0], v[1], v[2] }; }
        else if (word == "push") { if (!detail::Numbers(value, v, 3)) return false; r.push = { v[0], v[1], v[2] }; }
        else if (word == "ejector") r.ejector = std::string(value);
        else if (word == "load") {
            std::string_view names = value;
            while (!names.empty()) {
                const auto comma = names.find(',');
                if (const auto name = detail::Trim(names.substr(0, comma)); !name.empty()) r.load.emplace_back(name);
                names.remove_prefix(comma == std::string_view::npos ? names.size() : comma + 1);
            }
        } else return false;
    }
    if (r.opener.empty() || !turn || r.load.empty() || math::Length(r.axis) < 0.5f) return false;
    r.axis = math::Normalized(r.axis);
    a_out = std::move(r);
    return true;
}

inline std::string BreechText(const BreechRecord& a_r) {
    char buf[160];
    std::string out = "opener " + a_r.opener;
    std::snprintf(buf, sizeof buf, "|turn %.3f %.3f %.3f %.1f|shift %.2f %.2f %.2f", a_r.axis.x, a_r.axis.y, a_r.axis.z, a_r.degrees, a_r.shift.x, a_r.shift.y, a_r.shift.z);
    out += buf;
    out += "|load ";
    for (std::size_t i = 0; i < a_r.load.size(); ++i) out += (i ? "," : "") + a_r.load[i];
    if (!a_r.ejector.empty()) {
        std::snprintf(buf, sizeof buf, "|push %.2f %.2f %.2f", a_r.push.x, a_r.push.y, a_r.push.z);
        out += "|ejector " + a_r.ejector + buf;
    }
    return out;
}

// What the learning saw of one node under the gun while the game's reload played, against where it was when the reload began.
struct Tracked {
    int parent = -1;          // its parent's place in the list, -1 for none
    int shapes = 0;           // shapes hanging straight off it
    bool named = false;       // one of them is named in sBreechLoadShapes
    float turned = 0;         // its widest turn, degrees
    float slid = 0;           // how far its origin had moved at that widest turn, in its own axes: a pivot's drift
    float travel = 0;         // the farthest its origin went, in its parent's axes
    float endOff = 0;         // how far from where it began it ended, units
    float endTurn = 0;        // and turned, degrees
};
struct LearnLimits {
    float turn = 20;          // fLearnTurnDegrees: the least an opener turns
    float slide = 2;          // fLearnSlideUnits: the most its origin drifts as it turns
    float travel = 5;         // fLearnTravelUnits: the least a load travels out and back
    float pushMin = 0.3f, pushMax = 3;   // an ejector slides this far
};
struct Learned {
    int opener = -1;
    std::vector<int> load;    // the nodes that carry the load, the top one of each
    int ejector = -1;
    bool byName = false;      // nothing travelled: the load is the shapes named in sBreechLoadShapes
    const char* why = "";     // when nothing was learned
};

// The opener is the highest node that turns a_lim.turn degrees or more, drifting no more than a_lim.slide, comes back, and has under
// it the load: nodes with shapes that travel a_lim.travel or more and come back, taking the top one where they nest. The node that has
// every shape of the gun under it is the whole gun, not an opener. Where the most loads share an opener, that one. With no travelling
// load, the shapes named in sBreechLoadShapes under a turning node are the load. The ejector: a node with shapes under the opener,
// not the load or on it, that slides between a_lim.pushMin and pushMax and comes back; the one that slides furthest. It may turn: the
// .44's spins with the cylinder as the crane closes (lx1, rm3).
inline Learned LearnBreech(const std::vector<Tracked>& a_nodes, const LearnLimits& a_lim = {}) {
    Learned out;
    const int n = static_cast<int>(a_nodes.size());
    const auto under = [&](int i, int a_above) {   // a_above is one of i's parents
        for (int p = a_nodes[i].parent, guard = 0; p >= 0 && guard < 256; p = a_nodes[p].parent, ++guard)
            if (p == a_above) return true;
        return false;
    };
    std::vector<int> shapesBelow(n, 0);
    int allShapes = 0;
    for (int i = 0; i < n; ++i) {
        allShapes += a_nodes[i].shapes;
        if (a_nodes[i].shapes == 0) continue;
        shapesBelow[i] += a_nodes[i].shapes;
        for (int p = a_nodes[i].parent, guard = 0; p >= 0 && guard < 256; p = a_nodes[p].parent, ++guard) shapesBelow[p] += a_nodes[i].shapes;
    }
    const auto back = [&](const Tracked& t) { return t.endOff <= std::max(1.0f, 0.2f * t.travel); };
    const auto turning = [&](int i) {
        const auto& t = a_nodes[i];
        return t.turned >= a_lim.turn && t.slid <= a_lim.slide && t.endTurn <= std::max(5.0f, 0.25f * t.turned) && shapesBelow[i] > 0 && shapesBelow[i] < allShapes;
    };
    bool anyTurned = false;
    for (int i = 0; i < n; ++i) anyTurned = anyTurned || turning(i);
    if (!anyTurned) { out.why = "nothing turned far enough and came back"; return out; }
    const auto openerOf = [&](int i) {   // the highest turning node above i
        int found = -1;
        for (int p = a_nodes[i].parent, guard = 0; p >= 0 && guard < 256; p = a_nodes[p].parent, ++guard)
            if (turning(p)) found = p;
        return found;
    };
    std::vector<int> loads;
    for (int i = 0; i < n; ++i) {
        const auto& t = a_nodes[i];
        if (t.travel >= a_lim.travel && back(t) && shapesBelow[i] > 0) loads.push_back(i);
    }
    std::vector<int> top;
    for (int i : loads) {
        bool nested = false;
        for (int j : loads) nested = nested || (j != i && under(i, j));
        if (!nested) top.push_back(i);
    }
    const auto pick = [&](const std::vector<int>& a_from) {
        std::vector<int> count(n, 0);
        int best = -1;
        for (int i : a_from)
            if (const int o = openerOf(i); o >= 0 && ++count[o] > (best >= 0 ? count[best] : 0)) best = o;
        return best;
    };
    out.opener = pick(top);
    if (out.opener < 0) {
        std::vector<int> named;
        for (int i = 0; i < n; ++i) if (a_nodes[i].named) named.push_back(i);
        out.opener = pick(named);
        if (out.opener < 0) { out.why = top.empty() ? "something turned, but nothing under it travelled and came back, and none of its shapes is named in sBreechLoadShapes" : "the load travelled, but nothing above it turned"; return out; }
        out.byName = true;
        for (int i : named) if (under(i, out.opener)) out.load.push_back(i);
    } else {
        for (int i : top) if (under(i, out.opener)) out.load.push_back(i);
    }
    float furthest = 0;
    for (int i = 0; i < n; ++i) {
        const auto& t = a_nodes[i];
        if (!under(i, out.opener) || shapesBelow[i] == 0 || t.travel < a_lim.pushMin || t.travel > a_lim.pushMax || !back(t)) continue;
        bool onLoad = false;
        for (int l : out.load) onLoad = onLoad || l == i || under(i, l);
        if (!onLoad && t.travel > furthest) { furthest = t.travel; out.ejector = i; }
    }
    return out;
}

// ---- What's in each chamber of an opening breech ([Reload] bBreeches) ----

// Like NameHasAny, but a part starting with '!' rules a name out: "Bullets,!SpeedLoader" takes the .44's 44MagnumBullets:0 and not the Pipe
// Revolver's RevolverSpeedLoaderBullets:0.
inline bool NameMatches(std::string_view a_name, std::string_view a_parts) {
    bool any = false;
    while (!a_parts.empty()) {
        const auto comma = a_parts.find(',');
        std::string_view part = detail::Trim(a_parts.substr(0, comma));
        a_parts.remove_prefix(comma == std::string_view::npos ? a_parts.size() : comma + 1);
        const bool out = !part.empty() && part.front() == '!';
        if (out) part.remove_prefix(1);
        part = detail::Trim(part);
        if (part.empty()) continue;
        const std::string one(part);
        if (NameHasAny(a_name, one)) { if (out) return false; any = true; }
    }
    return any;
}

// The load's shapes, by their boxes on the opener, put in chambers: shapes whose boxes touch, or come within a_gap, share one. The .44's
// moon clip, cases and bullets are one load; the double-barrel's two shells are two chambers. Each shape's chamber, numbered in the order
// they first come.
struct LoadBox { math::Vec3 lo, hi; };
inline std::vector<int> ChambersOf(const std::vector<LoadBox>& a_boxes, float a_gap) {
    const int n = static_cast<int>(a_boxes.size());
    std::vector<int> group(n);
    for (int i = 0; i < n; ++i) group[i] = i;
    const auto root = [&](int i) { while (group[i] != i) i = group[i] = group[group[i]]; return i; };
    const auto near = [&](const LoadBox& a, const LoadBox& b) {
        return a.lo.x <= b.hi.x + a_gap && b.lo.x <= a.hi.x + a_gap && a.lo.y <= b.hi.y + a_gap && b.lo.y <= a.hi.y + a_gap && a.lo.z <= b.hi.z + a_gap && b.lo.z <= a.hi.z + a_gap;
    };
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (near(a_boxes[i], a_boxes[j])) group[root(j)] = root(i);
    std::vector<int> number(n, -1), out(n);
    int next = 0;
    for (int i = 0; i < n; ++i) {
        const int r = root(i);
        if (number[r] < 0) number[r] = next++;
        out[i] = number[r];
    }
    return out;
}

// After a push into an open breech, the rounds then loaded (NVVR's Loaded): a load of all the chambers at once (a moon clip, a
// speedloader, a gun of one round) fills what it holds of what's carried; one of separate chambers (the double-barrel's shells) loads one.
inline int BreechLoaded(bool a_perChamber, int a_loaded, int a_capacity, int a_carried) {
    if (!a_perChamber || a_capacity <= 1) return Fill(a_capacity, a_carried);
    const int next = a_loaded + 1;
    return next <= a_capacity && next <= a_carried ? next : a_loaded;
}

// [Reload] bBreechChambers, the user's NVVR design (SpentSince and the chamber order in nvvr-hands/src/MagazineLogic.h, the user's own code):
// the cases fired since the gun was last closed with a_loadedAtClose in it.
inline int SpentSince(int a_loadedAtClose, int a_count) { return a_loadedAtClose > a_count ? a_loadedAtClose - a_count : 0; }

// What's in each chamber of a load of separate ones, as bits, chamber 0 the lowest. The game never says which barrel fired, so chambers 0
// to a_count - 1 hold the live rounds and a_count to a_loadedAtClose - 1 the spent cases, which stay in the gun until it opens. next: the
// chamber the next push fills, -1 when they're all loaded. Up to 8 chambers.
struct ChamberSets {
    std::uint8_t live = 0, spent = 0;
    int next = -1;
};
inline ChamberSets ChambersNow(int a_count, int a_loadedAtClose, int a_chambers) {
    ChamberSets out;
    const int n = std::clamp(a_chambers, 0, 8);
    const int live = std::clamp(a_count, 0, n);
    const int shells = std::clamp(std::max(a_loadedAtClose, live), 0, n);
    for (int c = 0; c < shells; ++c) (c < live ? out.live : out.spent) |= static_cast<std::uint8_t>(1u << c);
    out.next = live < n ? live : -1;
    return out;
}

// ---- A single-action revolver's hammer ([Reload] bHammers) ----
// The user's NVVR design (Hammer, StepHammer and HammerFell in nvvr-hands/src/MagazineLogic.h, the user's own code): a shot leaves the
// hammer down and the trigger only clicks; the left grip takes it within reach and draws it a_pull back: cocked, ready to fire. share:
// how far back it is, 0 down to 1 cocked, following the hand while it's held; let go short of cocked, it falls back down. a_along: how far
// the hand's gone back or down since it took hold.
struct Hammer {
    bool  cocked = true, held = false;
    float share = 1;
};
struct HammerStep {
    bool grabbed = false, cocked = false, letGo = false;
};
inline HammerStep StepHammer(Hammer& h, bool a_gripPressed, bool a_grip, bool a_atHammer, float a_along, float a_pull) {
    HammerStep out;
    if (!h.held) {
        if (h.cocked || !(a_gripPressed && a_atHammer)) return out;
        h.held = true;
        out.grabbed = true;
    }
    if (!a_grip) {
        h.held = false;
        out.letGo = true;
        if (!h.cocked) h.share = 0;
        return out;
    }
    const float share = a_pull > 0 && std::isfinite(a_along) ? std::clamp(a_along / a_pull, 0.0f, 1.0f) : 0.0f;
    if (!h.cocked) {
        h.share = share;
        if (share >= 1) {
            h.cocked = true;
            out.cocked = true;
        }
    }
    return out;
}
// [Reload] bHammerFlick: the gun hand's thumb cocks a down hammer at once; not one the other hand has hold of. True if it cocked it.
inline bool ThumbHammer(Hammer& h) {
    if (h.cocked || h.held) return false;
    h.cocked = true;
    h.share = 1;
    return true;
}
// [Reload] bHammerThumbStroke: the gun hand's thumb as a flick cocks the hammer, a_t seconds after it. It turns to the hammer's spur over
// a_reach (thumb 0 to 1, the hammer still drawn down), draws the hammer back over a_pull (hammer 0 down to 1 cocked, the thumb on it), and
// goes back to the grip over a_back. on is false before and after.
struct ThumbStroke {
    float thumb = 0, hammer = 1;
    bool  on = false;
};
inline ThumbStroke StrokeAt(float a_t, float a_reach, float a_pull, float a_back) {
    ThumbStroke o;
    if (!(a_t >= 0)) return o;
    const auto ease = [](float f) { f = std::clamp(f, 0.0f, 1.0f); return f * f * (3.0f - 2.0f * f); };
    if (a_t < a_reach) {
        o.thumb = ease(a_t / a_reach);
        o.hammer = 0;
    } else if (a_t < a_reach + a_pull) {
        o.thumb = 1;
        o.hammer = ease((a_t - a_reach) / a_pull);
    } else if (a_t < a_reach + a_pull + a_back) {
        o.thumb = 1 - ease((a_t - a_reach - a_pull) / a_back);
    } else {
        return o;
    }
    o.on = true;
    return o;
}
// The point of a part's shapes farthest from its origin, in its axes: a hammer's spur, where the thumb draws it.
struct Farthest {
    math::Vec3 at{};
    float      r2 = -1;
    int        points = 0;
    void Add(const math::Vec3& a_p) {
        ++points;
        const float d = math::Dot(a_p, a_p);
        if (std::isfinite(d) && d > r2) { r2 = d; at = a_p; }
    }
    bool Found() const { return r2 > 0; }
};
// A shot: the hammer falls.
inline void HammerFell(Hammer& h) {
    h.cocked = false;
    h.share = 0;
}
// sHammerTurn: an axis and degrees, as sBreech's turn reads. False for anything else, or an axis of nothing.
inline bool ParseHammerTurn(std::string_view a_text, math::Vec3& a_axis, float& a_degrees) {
    float v[4];
    if (!detail::Numbers(a_text, v, 4) || math::Length(math::Vec3{ v[0], v[1], v[2] }) < 0.5f) return false;
    a_axis = math::Normalized(math::Vec3{ v[0], v[1], v[2] });
    a_degrees = v[3];
    return true;
}
// How far the hand's drawn it since it took hold, from where it took hold, both in the gun's axes (+y to the muzzle, z up): back along
// the barrel or down, whichever is more.
inline float HammerAlong(const math::Vec3& a_handInGun, const math::Vec3& a_grabbedInGun) {
    const math::Vec3 d = math::Sub(a_handInGun, a_grabbedInGun);
    return std::max(-d.y, -d.z);
}

// [Reload] sCrankWeapons: a gun charged by a crank, as the Laser Musket is. The left grip takes the handle within reach and the hand going
// round the crank's axis turns it. Each whole turn, either way round, charges one shot; a turn back undoes what's not yet a whole one, so
// a hand that shakes on the handle charges nothing. total: the crank's own turn since it was taken, in degrees, for drawing it.
struct Crank {
    bool  held = false;
    float last = 0, turned = 0, total = 0;
};
struct CrankStep {
    bool grabbed = false, letGo = false;
    int  charges = 0;
};
inline CrankStep StepCrank(Crank& c, bool a_gripPressed, bool a_grip, bool a_atCrank, bool a_angleKnown, float a_angleDegrees) {
    CrankStep out;
    if (!c.held) {
        if (!(a_gripPressed && a_atCrank && a_angleKnown)) return out;
        c.held = true;
        c.last = a_angleDegrees;
        c.turned = 0;
        out.grabbed = true;
        return out;
    }
    if (!a_grip) {
        c.held = false;
        out.letGo = true;
        return out;
    }
    if (!a_angleKnown || !std::isfinite(a_angleDegrees)) return out;
    float d = std::fmod(a_angleDegrees - c.last, 360.0f);
    if (d > 180) d -= 360;
    if (d < -180) d += 360;
    c.last = a_angleDegrees;
    c.turned += d;
    c.total += d;
    while (std::fabs(c.turned) >= 359.5f) {   // a whole turn, give or take what adding up small steps loses (run cse4: -359.99)
        c.turned -= std::copysign(360.0f, c.turned);
        ++out.charges;
    }
    return out;
}
// Where the hand is round the crank's axis, in degrees: a_hand and a_pivot in the gun's axes, a_axis the crank's. False with the hand
// within a_minRadius of the axis, where the angle means nothing.
inline bool CrankAngle(const math::Vec3& a_hand, const math::Vec3& a_pivot, const math::Vec3& a_axis, float a_minRadius, float& a_degrees) {
    const math::Vec3 axis = math::Normalized(a_axis);
    if (math::Length(axis) < 0.5f) return false;
    const math::Vec3 helper = std::fabs(axis.z) < 0.9f ? math::Vec3{ 0, 0, 1 } : math::Vec3{ 1, 0, 0 };
    const math::Vec3 u = math::Normalized(math::Cross(helper, axis));
    const math::Vec3 v = math::Cross(axis, u);
    const math::Vec3 d = math::Sub(a_hand, a_pivot);
    const float x = math::Dot(d, u), y = math::Dot(d, v);
    if (std::sqrt(x * x + y * y) < a_minRadius) return false;
    a_degrees = std::atan2(y, x) * 57.29578f;
    return true;
}
// The crank's turn in its own axes for a_degrees of the hand round a_axis as CrankAngle reads it, so the handle follows the hand.
// AxisTurn turns the other way about its axis (the node log's rows), hence the minus.
inline math::Mat3 CrankTurn(const math::Vec3& a_axis, float a_degrees) { return AxisTurn(a_axis, -a_degrees); }
// How many charges a whole turn adds now: one, while the gun has room and there's a round carried for it.
inline int Charged(int a_count, int a_capacity, int a_carried, int a_charges) {
    return std::max(0, std::min({ a_count + a_charges, a_capacity, a_carried }) - a_count);
}

}  // namespace ngvr::reload
