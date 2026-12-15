#pragma once
// ported from VRReload's ReloadLogic.h (the same author's FO4VR mod), itself from the FNV mod's MagazineLogic.h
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
#include <vector>

namespace ngvr::reload {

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

inline int Fill(int capacity, int carried) {
    if (capacity < 0) capacity = 0;
    if (carried < 0) carried = 0;
    return carried < capacity ? carried : capacity;
}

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

// both the falling magazine and the empty well are Out; Loose is freed but still in the well
enum class Phase : std::uint8_t { In, Out, Held, Loose };

struct Gun {
    Phase phase = Phase::In;
    std::uint64_t weapon = 0;  // a generation, so a re-attached or redrawn gun starts clean
    bool gripWas = false;
    bool chambered = false;    // part of the game's count
    bool locked = false;
    int waiting = -1;          // rounds the slide has yet to bring up, or -1 for none
    int last = 0;
    int magazine = 0;
    int taken = 0;
    bool single = false;       // while set, Held is a round in the hand and nothing leaves the gun
    bool cell = false;         // no chamber: all its rounds leave with it, and nothing's ever chambered, locked back or waiting for a slide
    bool whole = false;
};

struct Frame {
    std::uint64_t weapon = 0;  // 0 for no gun drawn
    bool manual = false;
    bool eject = false;
    bool grip = false;
    bool atShoulder = false;
    bool atWell = false;
    bool ejectHeld = false;
    bool atMagazine = false;
    bool pullOut = false;
    bool loseDropped = false;
    bool single = false;       // while set, atWell is the held round at the gate
    bool cocking = false;
    bool emptyCounts = false;
    bool cell = false;
    bool whole = false;
    int count = 0;
    int carried = 0;           // includes the loaded ones
    int capacity = 0;
    bool extraInChamber = true;  // a chambered round takes no place in the magazine, so capacity + 1 fits
};

// chambered, the count holds them all; fired dry, they wait in the tube for the lever
inline int RoundRoom(const Gun& g, int count, int capacity, bool extraInChamber) {
    if (g.cell) return std::max(0, capacity - count);   // no chamber: the count is all there is
    if (g.chambered) return std::max(0, capacity + (extraInChamber ? 1 : 0) - count);
    if (count > 0) return std::max(0, capacity - count);
    return std::max(0, capacity - std::max(g.waiting, 0));
}
// what's loaded and what waits in the tube are among those carried
inline int SpareRounds(const Gun& g, int count, int carried) { return carried - std::max(count, 0) - std::max(g.waiting, 0); }

struct Step {
    bool eject = false, take = false, insert = false, drop = false, restore = false, gameReload = false;
    bool loose = false;
    bool pull = false;
    bool stow = false;
    int setCount = -1;      // the game's count to set, or -1 to leave it
    int removeRounds = 0;
    int addRounds = 0;
};

// count writes go through setCount and are remembered, so only outside changes read as shots or the game's reload
inline Step Update(Gun& g, const Frame& in) {
    Step out;
    const bool gripPressed = in.grip && !g.gripWas;
    g.gripWas = in.grip;

    if (in.weapon != g.weapon || !in.manual) {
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
        if (in.count <= 0) { g.chambered = false; g.locked = !g.cell; }
        else if (in.cocking) g.chambered = false;   // bWorkLever, bWorkBolt: the next round waits for the lever or the bolt
    } else if (in.count > g.last) {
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
            if (gripPressed && in.atShoulder && RoundRoom(g, in.count, in.capacity, in.extraInChamber) > 0 && SpareRounds(g, in.count, in.carried) > 0) {
                g.phase = Phase::Held;
                out.take = true;
                g.magazine = g.whole ? std::min(RoundRoom(g, in.count, in.capacity, in.extraInChamber), SpareRounds(g, in.count, in.carried)) : 1;
                g.taken = in.loseDropped ? g.magazine : 0;
                out.removeRounds = g.taken;
            }
            break;
        }
        if (in.eject) {
            // the chambered round stays; seated but unracked, the magazine's rounds are waiting for the slide, not in the count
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
                g.phase = Phase::In;
                out.insert = true;
                out.addRounds = g.taken;
                if (g.cell) out.setCount = std::min(in.count + g.magazine, in.capacity);   // sAmmoModelWeapons: no lever or bolt, ready at once
                else if (g.chambered) out.setCount = std::min(in.count + 1, in.capacity + (in.extraInChamber ? 1 : 0));
                // the lever still to work: into the tube, in the count
                else if (in.count > 0 || (in.emptyCounts && in.cocking)) out.setCount = std::min(in.count + 1, in.capacity);
                else g.waiting = std::min(std::max(g.waiting, 0) + 1, in.capacity);
            } else if (!in.grip) {
                g.phase = Phase::In;
                if (in.atShoulder) { out.stow = true; out.addRounds = g.taken; }
                else out.drop = true;
            }
            if (g.phase == Phase::In) g.magazine = g.taken = 0;
            break;
        }
        if (in.atWell) {
            g.phase = Phase::In;
            out.insert = true;
            out.addRounds = g.taken;
            if (g.cell) {
                out.setCount = Fill(in.capacity, g.magazine);   // no chamber: it fires at once, and holds no more than the capacity
            } else if (g.chambered) {
                const int room = in.extraInChamber ? in.capacity : in.capacity - 1;
                out.setCount = Fill(room, g.magazine) + 1;
            } else {
                // with neither cell nor chamber, the rounds wait for the slide outside the count, so an unracked gun can't fire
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

// the game refills a gun whenever it's drawn, so what it held is kept while it's put away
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
// ammo may have gone, and the gun may hold fewer now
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

// a queued mod waits so loaded rounds fire as the old kind and the next magazine drawn is the new
enum class ModWaits : std::uint8_t { Now, Empty, MagazineOut };
inline ModWaits ModWaitsFor(bool a_byHand, bool a_oneAtATime) {
    return !a_byHand ? ModWaits::Now : a_oneAtATime ? ModWaits::Empty : ModWaits::MagazineOut;
}
// a held round left the inventory as the old kind; the change would give it back as the new
inline bool QueuedModCanBeMade(ModWaits a_waits, Phase a_phase, bool a_falling, int a_count) {
    switch (a_waits) {
    case ModWaits::Now: return true;
    case ModWaits::Empty: return a_count <= 0 && a_phase != Phase::Held;
    case ModWaits::MagazineOut: return a_phase == Phase::Out && !a_falling;
    }
    return false;
}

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

inline bool SlideWanted(const Gun& g) { return !g.cell && (g.locked || g.waiting >= 0); }

// the user's own NVVR design (bWorkLever)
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
// pushed past where it took hold is home: StepLever clamps it to 0
inline float PumpShare(float a_backUnits, float a_travelUnits) { return a_travelUnits > 0 ? a_backUnits / a_travelUnits : 0.0f; }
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
// an empty gun is the game's own to click
inline bool TriggerWithheld(const Gun& g, int a_count, bool a_cocking) { return a_cocking && !g.chambered && a_count > 0; }

// the knob is the point farthest from the turning line, its own y through its origin (BoltDrawn turns it so)
struct BoltHandle {   // the user's own NVVR design (bWorkBolt)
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
    // a hand past a stop takes the stop with it, so coming back moves the bolt at once
    b.lift = b.pull > 0.05f * a_travel ? a_liftMax : std::clamp(a_angle - b.angleAt, 0.0f, a_liftMax);
    b.angleAt = a_angle - b.lift;
    b.pull = b.lift >= a_share * a_liftMax ? std::clamp(a_along - b.alongAt, 0.0f, a_travel) : 0.0f;
    b.alongAt = a_along - b.pull;
    if (b.pull >= a_share * a_travel && !b.back) { b.back = true; out.back = true; }
    if (b.back && BoltClosed(b, a_liftMax, a_travel)) { b.back = false; out.worked = true; }
    return out;
}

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

// positions are its origin's, in the world; in the well it moves with the gun so it can't pass through
struct Fall {
    bool active = false, free = false;
    float age = 0;
    float out = 0, speed = 0;
    math::Vec3 at, velocity;
    bool landed = false;
    float landedAge = 0;
};
// speed in units a second; 0 frees it where it sits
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
// in the world, this frame: a_seated where it sits in the gun, a_down the well's line out (unit)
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

// box in its own axes about its origin; at rest the origin sits -Corner(turn, ..., false) above the floor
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

// from the FNV mod, where a player couldn't otherwise find the well on one gun
inline float GuideInterval(float distanceCm, float rangeCm) {
    if (!std::isfinite(distanceCm) || distanceCm < 0 || !(rangeCm > 0) || distanceCm > rangeCm) return 0;
    return 0.06f + 0.44f * (distanceCm / rangeCm);
}

// centimetres from the head
struct Shoulder { float forward = 10, below = 35, side = 60; };
inline bool AtShoulder(float right, float forward, float up, const Shoulder& limits) {
    return forward <= limits.forward && up >= -limits.below && std::fabs(right) <= limits.side;
}

inline std::uint32_t FormOf(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) text.remove_prefix(2);
    std::uint32_t out = 0;
    const auto r = std::from_chars(text.data(), text.data() + text.size(), out, 16);
    return r.ec == std::errc{} && r.ptr == text.data() + text.size() ? out : 0;
}

namespace detail {
inline std::string_view Trim(std::string_view a) {
    while (!a.empty() && (a.front() == ' ' || a.front() == '\t')) a.remove_prefix(1);
    while (!a.empty() && (a.back() == ' ' || a.back() == '\t')) a.remove_suffix(1);
    return a;
}
}

inline bool OnKeys(std::string_view list, std::string_view key) {
    const auto split = [&](std::string_view s, std::string_view& plugin, std::uint32_t& id) {
        s = detail::Trim(s);
        const auto bar = s.rfind('|');
        if (bar == std::string_view::npos) return false;
        plugin = detail::Trim(s.substr(0, bar));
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

// hex names a gun stably only from Fallout4.esm, as a DLC or light plugin's id depends on load order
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

inline bool Manual(std::string_view weapons, std::string_view skip, std::uint32_t form, std::string_view key = {}) {
    return !Listed(skip, form, key) && Listed(weapons, form, key);
}

// sound descriptor forms: 0 is silence, and kUnset takes the default
inline constexpr std::uint32_t kUnset = 0xFFFFFFFF;
struct Sounds { std::uint32_t magOut = kUnset, magIn = kUnset, boltOpen = kUnset, boltClose = kUnset; };

// looked up by the data handler in Reload.cpp and by a table in the tests
using SoundLookup = std::uint32_t (*)(std::string_view a_plugin, std::uint32_t a_id, void* a_context);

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

// a '|' after a '.' belongs to a plugin|id sound: hex ids have no '.', plugin names an extension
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

// the hand and bit are Headset.h's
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

// held until let go, or a magazine seated with the grip down passes that press to the two-handed grip
inline bool OwnsGrip(bool wants, bool grip, bool& latched) {
    if (!grip) latched = false;
    else if (wants) latched = true;
    return wants || latched;
}

// the user's own post-fork NVVR code (nvvr-hands MagazineLogic.h: StepBreech, StepFlick)
enum class BreechPhase : std::uint8_t { Closed, Open, Held };
struct Breech {
    BreechPhase phase = BreechPhase::Closed;
    bool gripWas = false;
};
// the carried count includes the loaded rounds, as the game counts it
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

struct Flick {
    float when[16]{}, angle[16]{};
    unsigned count = 0, next = 0;
    float clock = 0;
};
// degrees for elevation, seconds for a_window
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

struct CellEntry {
    std::string shape;
    bool        way = false;
    math::Vec3  down{ 0, 0, -1 };
};
inline bool CellOf(std::string_view list, std::string_view key, CellEntry& out) {
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon == std::string_view::npos || !OnKeys(entry.substr(0, colon), key)) continue;
        std::string_view rest = entry.substr(colon + 1);
        const auto second = rest.find(':');
        const std::string_view shape = detail::Trim(rest.substr(0, second));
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
inline bool MagazineWayOf(std::string_view list, std::string_view key, math::Vec3& a_down) {
    while (!list.empty()) {
        const auto comma = list.find(',');
        const std::string_view entry = list.substr(0, comma);
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
        const auto bar = entry.find('|');
        const auto colon = bar == std::string_view::npos ? std::string_view::npos : entry.find(':', bar);
        if (colon == std::string_view::npos || !OnKeys(entry.substr(0, colon), key)) continue;
        return ParseWay(detail::Trim(entry.substr(colon + 1)), a_down);
    }
    return false;
}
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
// the Acid Soaker's jar fills on weaponFireEffect, sent by the game's reload at 1.37 s but not by hand
inline bool GraphEventsOf(std::string_view list, std::string_view key, std::vector<std::string>& a_events) {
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
            const std::string_view one = detail::Trim(rest.substr(0, slash));
            rest.remove_prefix(slash == std::string_view::npos ? rest.size() : slash + 1);
            if (!one.empty()) events.emplace_back(one);
        }
        if (events.empty()) return false;
        a_events = std::move(events);
        return true;
    }
    return false;
}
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
// degrees in CrankTurn's sense; they and the way come last, so a node name may hold a colon
struct CoverEntry {
    std::string node;
    float       degrees = 0;
    math::Vec3  axis{ 0, 0, 1 };
};
inline bool CoverOf(std::string_view list, std::string_view key, CoverEntry& out) {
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
        e.node = std::string(detail::Trim(rest.substr(0, second)));
        const std::string degrees(detail::Trim(rest.substr(second + 1, third - second - 1)));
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
inline int CapacityOf(std::string_view list, std::string_view key) {
    const float n = PerGunNumber(list, key);
    return n >= 1 && n <= 10000 ? static_cast<int>(n) : 0;
}

// a mod's 0 over a nonzero record (legendary Never Ending) never reloads; the Flare Gun's record is 0 too
inline int CapacityWith(int a_listed, int a_game, int a_base) {
    if (a_listed <= 0) return a_game;
    return a_game <= 0 && a_base > 0 ? a_game : a_listed;
}

inline bool AmmoModelOf(std::string_view list, std::string_view key, std::string& gate, bool* a_whole = nullptr, bool* a_gun = nullptr) {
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
        const std::string_view name = detail::Trim(rest.substr(0, second));
        rest.remove_prefix(second == std::string_view::npos ? rest.size() : second + 1);
        bool whole = false, gun = false;
        while (second != std::string_view::npos && !rest.empty()) {
            const auto next = rest.find(':');
            const std::string_view flag = detail::Trim(rest.substr(0, next));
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

// a prefix, as the gun's shape names may end ":0"
inline bool NameStarts(std::string_view a_name, std::string_view a_start) {
    if (a_start.empty() || a_name.size() < a_start.size()) return false;
    for (std::size_t i = 0; i < a_start.size(); ++i) {
        const char x = a_name[i] >= 'A' && a_name[i] <= 'Z' ? static_cast<char>(a_name[i] - 'A' + 'a') : a_name[i];
        const char y = a_start[i] >= 'A' && a_start[i] <= 'Z' ? static_cast<char>(a_start[i] - 'A' + 'a') : a_start[i];
        if (x != y) return false;
    }
    return true;
}

struct Opening {
    int axis = 1;
    float degrees = 0;
    math::Vec3 about{ 0, 1, 0 };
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

inline float Toward(float a_share, float a_target, float dt, float a_seconds) {
    if (!(a_seconds > 0)) return a_target;
    const float step = dt / a_seconds;
    return a_share < a_target ? std::min(a_target, a_share + step) : std::max(a_target, a_share - step);
}


// the other way from right-handed, as the node log's rows read; AxisTurn({0,1,0}, d) is TurnOf's y turn
inline math::Mat3 AxisTurn(math::Vec3 a_axis, float a_degrees) {
    a_axis = math::Normalized(a_axis);
    if (math::Length(a_axis) < 0.5f) return {};
    const float half = -math::Rad(a_degrees) * 0.5f, s = std::sin(half);
    return math::MatOf(math::Quat{ std::cos(half), a_axis.x * s, a_axis.y * s, a_axis.z * s });
}

// the inverse of AxisTurn, in its sense, 0 to 180 degrees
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
inline bool Numbers(std::string_view a, float* a_out, int a_count) {
    for (int i = 0; i < a_count; ++i) {
        a = Trim(a);
        const auto [end, error] = std::from_chars(a.data(), a.data() + a.size(), a_out[i]);
        if (error != std::errc{} || !std::isfinite(a_out[i])) return false;
        a.remove_prefix(static_cast<std::size_t>(end - a.data()));
    }
    return Trim(a).empty();
}
}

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

// against where the node was when the game's reload began
struct Tracked {
    int parent = -1;
    int shapes = 0;           // the count hanging straight off it
    bool named = false;
    float turned = 0;         // its widest turn, degrees
    float slid = 0;           // how far its origin had moved at that widest turn, in its own axes: a pivot's drift
    float travel = 0;         // the farthest its origin went, in its parent's axes
    float endOff = 0;         // how far from where it began it ended, units
    float endTurn = 0;        // and turned, degrees
};
struct LearnLimits {
    float turn = 20;
    float slide = 2;
    float travel = 5;
    float pushMin = 0.3f, pushMax = 3;
};
struct Learned {
    int opener = -1;
    std::vector<int> load;
    int ejector = -1;
    bool byName = false;
    const char* why = "";
};

// a node over every shape is the whole gun, not an opener; an ejector may turn, as the .44's spins
inline Learned LearnBreech(const std::vector<Tracked>& a_nodes, const LearnLimits& a_lim = {}) {
    Learned out;
    const int n = static_cast<int>(a_nodes.size());
    const auto under = [&](int i, int a_above) {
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
    const auto openerOf = [&](int i) {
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

inline int BreechLoaded(bool a_perChamber, int a_loaded, int a_capacity, int a_carried) {
    if (!a_perChamber || a_capacity <= 1) return Fill(a_capacity, a_carried);
    const int next = a_loaded + 1;
    return next <= a_capacity && next <= a_carried ? next : a_loaded;
}

// the user's own post-fork NVVR code (nvvr-hands MagazineLogic.h: SpentSince and the chamber order)
inline int SpentSince(int a_loadedAtClose, int a_count) { return a_loadedAtClose > a_count ? a_loadedAtClose - a_count : 0; }

// the game never says which barrel fired, so the low chambers hold the live rounds and the rest spent cases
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

// the user's own post-fork NVVR code (nvvr-hands MagazineLogic.h: Hammer, StepHammer, HammerFell)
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
inline bool ThumbHammer(Hammer& h) {
    if (h.cocked || h.held) return false;
    h.cocked = true;
    h.share = 1;
    return true;
}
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
inline void HammerFell(Hammer& h) {
    h.cocked = false;
    h.share = 0;
}
inline bool ParseHammerTurn(std::string_view a_text, math::Vec3& a_axis, float& a_degrees) {
    float v[4];
    if (!detail::Numbers(a_text, v, 4) || math::Length(math::Vec3{ v[0], v[1], v[2] }) < 0.5f) return false;
    a_axis = math::Normalized(math::Vec3{ v[0], v[1], v[2] });
    a_degrees = v[3];
    return true;
}
// in the gun's axes, +y to the muzzle and z up
inline float HammerAlong(const math::Vec3& a_handInGun, const math::Vec3& a_grabbedInGun) {
    const math::Vec3 d = math::Sub(a_handInGun, a_grabbedInGun);
    return std::max(-d.y, -d.z);
}

// a turn back undoes what's not yet whole, so a hand shaking on the handle charges nothing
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
    while (std::fabs(c.turned) >= 359.5f) {   // a whole turn, give or take what adding up small steps loses (a run read -359.99)
        c.turned -= std::copysign(360.0f, c.turned);
        ++out.charges;
    }
    return out;
}
// hand and pivot in the gun's axes; false within a_minRadius of the axis, where the angle means nothing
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
// negated because AxisTurn turns the other way (the node log's rows), so the handle follows the hand
inline math::Mat3 CrankTurn(const math::Vec3& a_axis, float a_degrees) { return AxisTurn(a_axis, -a_degrees); }
inline int Charged(int a_count, int a_capacity, int a_carried, int a_charges) {
    return std::max(0, std::min({ a_count + a_charges, a_capacity, a_carried }) - a_count);
}

}
