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
#include <string_view>
#include <unordered_map>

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
    int count = 0;             // The game's count.
    int carried = 0;           // Rounds carried, which include the loaded ones.
    int capacity = 0;
    bool extraInChamber = true;  // A chambered round doesn't take a place in the magazine, so capacity + 1 fits.
};

// Single rounds: how many more the gun takes. With one chambered the game's count holds them all, the chamber's extra with
// extraInChamber. With none chambered after a shot (bWorkLever) the count is all in the tube. Fired dry, they wait in the tube for the lever.
inline int RoundRoom(const Gun& g, int count, int capacity, bool extraInChamber) {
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
        g.gripWas = in.grip;
        g.last = in.count;
        g.chambered = in.manual && in.count > 0;
        g.locked = in.manual && in.count <= 0;
        return out;
    }

    if (in.count < g.last) {
        // A shot. The next round comes up by itself, and the last one leaves the slide back.
        if (in.count <= 0) { g.chambered = false; g.locked = true; }
        else if (in.cocking) g.chambered = false;   // bWorkLever, bWorkBolt: the next round waits for the lever or the bolt
    } else if (in.count > g.last) {
        // The game's own reload, or the console: the gun is simply loaded.
        out.gameReload = true;
        out.restore = g.phase != Phase::In;
        out.addRounds = g.phase == Phase::Loose || g.phase == Phase::Held ? g.taken : 0;
        g.magazine = g.taken = 0;
        g.phase = Phase::In;
        g.chambered = true;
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
                g.magazine = 1;
                g.taken = in.loseDropped ? 1 : 0;
                out.removeRounds = g.taken;
            }
            break;
        }
        if (in.eject) {
            // What's in the magazine leaves with it; the chambered round stays.
            const int rounds = std::max(0, in.count - (g.chambered ? 1 : 0));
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
                if (g.chambered) out.setCount = std::min(in.count + 1, in.capacity + (in.extraInChamber ? 1 : 0));
                else if (in.count > 0) out.setCount = std::min(in.count + 1, in.capacity);   // the lever still to work: into the tube, in the count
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
            if (g.chambered) {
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
    g.chambered = k.chambered && count > 0;
    g.locked = k.locked || (count <= 0 && k.waiting < 0);
    g.waiting = k.waiting >= 0 ? Fill(k.waiting, carried) : -1;
    g.last = count;
    return count;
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
inline bool SlideWanted(const Gun& g) { return g.locked || g.waiting >= 0; }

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
struct Bolt { bool held = false, back = false; float lift = 0, pull = 0, angleAt = 0, alongAt = 0; };
struct BoltStep { bool grabbed = false, back = false, worked = false, letGo = false; };
inline bool BoltClosed(const Bolt& b, float a_liftMax, float a_travel) { return b.pull <= 0.05f * a_travel && b.lift <= 0.1f * a_liftMax; }
inline BoltStep StepBolt(Bolt& b, bool a_take, bool a_grip, float a_angle, float a_along, float a_liftMax, float a_travel, float a_share = 0.9f) {
    BoltStep out;
    if (!b.held) {
        if (!a_take || !a_grip) return out;
        b.held = true;
        out.grabbed = true;
        b.angleAt = a_angle - b.lift;
        b.alongAt = a_along - b.pull;
    }
    if (!a_grip) { b.held = false; out.letGo = true; return out; }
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

// Which gun is taken by the rules of [Reload] sWeapons and sSkipWeapons.
inline bool Manual(std::string_view weapons, std::string_view skip, std::uint32_t form) {
    return !OnList(skip, form) && OnList(weapons, form);
}

// The four sounds of a gun, as sound descriptor forms. 0 is silence, and kUnset takes the default.
inline constexpr std::uint32_t kUnset = 0xFFFFFFFF;
struct Sounds { std::uint32_t magOut = kUnset, magIn = kUnset, boltOpen = kUnset, boltClose = kUnset; };

// A gun's own sounds on the default's: "out,in,open,close" in hex, where a place left blank comes from the default and 0 is silence.
inline Sounds SoundsFrom(std::string_view text, const Sounds& fallback) {
    Sounds out = fallback;
    std::uint32_t* const places[]{ &out.magOut, &out.magIn, &out.boltOpen, &out.boltClose };
    for (auto* place : places) {
        const auto comma = text.find(',');
        const std::string_view one = text.substr(0, comma);
        if (one.find_first_not_of(" \t") != std::string_view::npos) {
            std::uint32_t value = 0;
            const auto first = one.find_first_not_of(" \t");
            const auto last = one.find_last_not_of(" \t");
            const auto r = std::from_chars(one.data() + first, one.data() + last + 1, value, 16);
            if (r.ec == std::errc{} && r.ptr == one.data() + last + 1) *place = value;
        }
        if (comma == std::string_view::npos) break;
        text.remove_prefix(comma + 1);
    }
    return out;
}

// "form:out,in,open,close|form:..." into a table.
inline std::unordered_map<std::uint32_t, Sounds> GunSounds(std::string_view text, const Sounds& fallback) {
    std::unordered_map<std::uint32_t, Sounds> out;
    while (!text.empty()) {
        const auto bar = text.find('|');
        const std::string_view one = text.substr(0, bar);
        if (const auto colon = one.find(':'); colon != std::string_view::npos) {
            if (const std::uint32_t form = FormOf(one.substr(0, colon)); form != 0) out[form] = SoundsFrom(one.substr(colon + 1), fallback);
        }
        if (bar == std::string_view::npos) break;
        text.remove_prefix(bar + 1);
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

// How a gun's breech opens, from [Reload] sBreechWeapons: plugin|id:axis:degrees, comma-separated. The opener (the crane, the barrels)
// turns this far about this axis of its own (x, y or z). False if the gun isn't on the list, or its entry doesn't read.
struct Opening {
    int axis = 1;
    float degrees = 0;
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
            out.axis = a - 'x';
            out.degrees = degrees;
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

}  // namespace ngvr::reload
