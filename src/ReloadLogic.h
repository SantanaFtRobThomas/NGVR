#pragma once
// ReloadLogic.h - the rules of a manual reload, with no game in them. Tested in tests/ReloadTests.cpp.
//
// Ported from VRReload (the same author's FO4VR mod, ../fo4-vr-plus/mods/VRReload/src/ReloadLogic.h), which ported them from the FNV mod's MagazineLogic.h.
// The same phases, chamber rules and slide. FO4 keeps the count at 0 until the slide is racked, so an unracked gun can't fire without touching the trigger.
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <unordered_map>

namespace ngvr::reload {

// Right A's eject: a press with nothing to activate, let go within maxSeconds. A longer hold is left to the scope.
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

// Where the magazine is. Out covers both the falling magazine and the empty well.
enum class Phase : std::uint8_t { In, Out, Held };

struct Gun {
    Phase phase = Phase::In;
    std::uint64_t weapon = 0;  // The weapon's generation, so that a re-attached or redrawn gun starts clean.
    bool gripWas = false;
    bool chambered = false;    // A round is in the chamber. It is part of the game's count.
    bool locked = false;       // The slide is held back: the last round was fired, or the gun was drawn empty.
    int waiting = -1;          // Rounds in a seated magazine that the slide has yet to bring up, or -1 for none.
    int last = 0;              // The game's count on the last frame.
};

struct Frame {
    std::uint64_t weapon = 0;  // 0 for no gun drawn.
    bool manual = false;       // This gun's parts are known, so it takes manual reloads.
    bool eject = false;        // Eject() above.
    bool grip = false;         // The left grip.
    bool atShoulder = false;   // The left hand is where a fresh magazine is taken.
    bool atWell = false;       // The held magazine is at its place in the gun.
    int count = 0;             // The game's count.
    int carried = 0;           // Rounds carried, which include the loaded ones.
    int capacity = 0;
    bool extraInChamber = true;  // A chambered round doesn't take a place in the magazine, so capacity + 1 fits.
};

struct Step {
    bool eject = false, take = false, insert = false, drop = false, restore = false, gameReload = false;
    int setCount = -1;  // What the game's count should become, or -1 to leave it.
};

// One frame. Writes to the game's count go through setCount, and are remembered as our own, so that only changes
// made elsewhere are read as shots or as the game's own reload.
inline Step Update(Gun& g, const Frame& in) {
    Step out;
    const bool gripPressed = in.grip && !g.gripWas;
    g.gripWas = in.grip;

    if (in.weapon != g.weapon || !in.manual) {
        out.restore = g.phase != Phase::In;
        g = Gun{};
        g.weapon = in.weapon;
        g.gripWas = in.grip;
        g.last = in.count;
        g.chambered = in.manual && in.count > 0;
        g.locked = in.manual && in.count <= 0;
        return out;
    }

    if (in.count < g.last) {
        // A shot. The next round comes up by itself, and the last one leaves the slide back.
        if (in.count <= 0) { g.chambered = false; g.locked = true; }
    } else if (in.count > g.last) {
        // The game's own reload, or the console: the gun is simply loaded.
        out.gameReload = true;
        out.restore = g.phase != Phase::In;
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
        if (in.eject) {
            g.phase = Phase::Out;
            out.eject = true;
            g.waiting = -1;
            out.setCount = g.chambered ? 1 : 0;
        }
        break;
    case Phase::Out:
        if (gripPressed && in.atShoulder && in.carried > (g.chambered ? 1 : 0)) {
            g.phase = Phase::Held;
            out.take = true;
        }
        break;
    case Phase::Held:
        if (in.atWell) {
            g.phase = Phase::In;
            out.insert = true;
            const int spare = in.carried - (g.chambered ? 1 : 0);
            if (g.chambered) {
                const int room = in.extraInChamber ? in.capacity : in.capacity - 1;
                out.setCount = Fill(room, spare) + 1;
            } else {
                g.waiting = Fill(in.capacity, spare);
            }
        } else if (!in.grip) {
            g.phase = Phase::Out;
            out.drop = true;
        }
        break;
    }
    if (out.setCount >= 0) g.last = out.setCount;
    return out;
}

// What a gun holds while it's put away, because the game refills a gun whenever it's drawn. A magazine in the left
// hand is lost with the gun, so that gun comes back with its well empty.
struct Kept {
    Phase phase = Phase::In;
    bool chambered = false, locked = false;
    int waiting = -1, count = 0;
};
inline Kept Keep(const Gun& g) {
    Kept k;
    k.phase = g.phase == Phase::Held ? Phase::Out : g.phase;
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

// A magazine let go falls until it reaches the floor. No bounce yet.
struct Fall { float z = 0, speed = 0, age = 0; bool active = false; };
inline void StepFall(Fall& f, float dt, float floorZ, float gravity) {
    if (!f.active || !std::isfinite(dt) || dt <= 0) return;
    f.age += dt;
    f.speed += gravity * dt;
    f.z -= f.speed * dt;
    if (f.z < floorZ) { f.z = floorZ; f.speed = 0; }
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

}  // namespace ngvr::reload
