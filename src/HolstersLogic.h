// HolstersLogic.h - [Holsters]: weapons put away on your body and drawn from it by hand. The design is VirtualHolsters' (CylonSurfer,
// MIT, docs/UPSTREAM.tsv), no code of it: a slot is a sphere on a bone of the body; the gun hand in it and a press holsters the drawn
// weapon into an empty slot, or draws the one a full slot holds when nothing's drawn. A drawn weapon at a full slot, or an empty hand at
// an empty one, does nothing, and the press goes on to the game.
#pragma once

#include "MathLogic.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

namespace ngvr::holsters
{
    using math::Vec3;

    // The bones a slot can hang on, as the body's skeleton names them.
    inline constexpr int kBones = 6;
    inline constexpr std::array<std::string_view, kBones> kBoneNames{ "Pelvis", "SPINE1", "SPINE2", "Chest", "LLeg_Thigh", "RLeg_Thigh" };
    inline int BoneIndex(std::string_view a_name)
    {
        for (int i = 0; i < kBones; ++i) {
            const auto& n = kBoneNames[i];
            if (n.size() != a_name.size()) continue;
            bool same = true;
            for (std::size_t c = 0; c < n.size() && same; ++c) same = (n[c] | 0x20) == (a_name[c] | 0x20);
            if (same) return i;
        }
        return -1;
    }

    // The slots, in the order their [Holsters] keys are read.
    inline constexpr int kSlots = 5;
    inline constexpr std::array<std::string_view, kSlots> kSlotNames{ "RightHip", "LeftHip", "Chest", "RightShoulder", "LeftShoulder" };

    struct Slot
    {
        bool  on = false;
        int   bone = -1;
        float right = 0, forward = 0, up = 0;   // centimetres from the bone along the body's facing, at your own size
        float radius = 12;                      // centimetres
        float pitch = 0, yaw = 0, roll = 0;     // degrees: how the weapon shown there is turned from lying along the body's facing
        bool  fromEyes = false;                 // [Holsters] sLayout=Two: from the eyes (FromEyes), not a bone; bone is -1
    };

    namespace detail
    {
        inline std::string_view Trim(std::string_view a_s)
        {
            while (!a_s.empty() && (a_s.front() == ' ' || a_s.front() == '\t')) a_s.remove_prefix(1);
            while (!a_s.empty() && (a_s.back() == ' ' || a_s.back() == '\t' || a_s.back() == '\r')) a_s.remove_suffix(1);
            return a_s;
        }
        inline bool Number(std::string_view a_s, float& a_out)
        {
            a_s = Trim(a_s);
            if (!a_s.empty() && a_s.front() == '+') a_s.remove_prefix(1);
            const auto r = std::from_chars(a_s.data(), a_s.data() + a_s.size(), a_out);
            return r.ec == std::errc{} && r.ptr == a_s.data() + a_s.size() && std::isfinite(a_out);
        }
    }

    // "Bone, right, forward, up[, radius[, pitch, yaw, roll]]": the bone's name, then centimetres along the body's facing, then the
    // sphere's radius (a_radius when left out or 0), then how the weapon shown there is turned, in degrees (HandLogic.h's
    // FromEulerDegrees, on the body's right, forward and up). Empty is a slot that's off. Anything else malformed is nullopt.
    inline std::optional<Slot> ParseSlot(std::string_view a_text, float a_radius)
    {
        a_text = detail::Trim(a_text);
        Slot s;
        s.radius = a_radius;
        if (a_text.empty()) return s;
        std::array<std::string_view, 8> part{};
        int n = 0;
        while (n < 8) {
            const auto comma = a_text.find(',');
            part[n++] = detail::Trim(a_text.substr(0, comma));
            if (comma == std::string_view::npos) break;
            a_text.remove_prefix(comma + 1);
            if (n == 8) return std::nullopt;   // a ninth part
        }
        if (n < 4 || n == 6 || n == 7) return std::nullopt;
        s.bone = BoneIndex(part[0]);
        if (s.bone < 0) return std::nullopt;
        if (!detail::Number(part[1], s.right) || !detail::Number(part[2], s.forward) || !detail::Number(part[3], s.up)) return std::nullopt;
        if (n >= 5) {
            float r = 0;
            if (!detail::Number(part[4], r) || r < 0) return std::nullopt;
            if (r > 0) s.radius = r;
        }
        if (n == 8 && (!detail::Number(part[5], s.pitch) || !detail::Number(part[6], s.yaw) || !detail::Number(part[7], s.roll))) return std::nullopt;
        if (s.radius <= 0) return std::nullopt;
        s.on = true;
        return s;
    }

    // [Holsters] sLayout=Two's slots: "right, forward, up[, radius[, pitch, yaw, roll]]", centimetres from the eyes with the head level,
    // along the body's facing, then as ParseSlot. a_mirror (a left gun hand): right and the yaw and roll turns the other way.
    inline std::optional<Slot> ParseEyesSlot(std::string_view a_text, float a_radius, bool a_mirror)
    {
        a_text = detail::Trim(a_text);
        if (a_text.empty()) { Slot s; s.radius = a_radius; return s; }
        std::string text = "Pelvis, ";
        text.append(a_text);
        auto s = ParseSlot(text, a_radius);
        if (!s) return std::nullopt;
        s->bone = -1;
        s->fromEyes = true;
        if (a_mirror) { s->right = -s->right; s->yaw = -s->yaw; s->roll = -s->roll; }
        return s;
    }

    enum class Act { None, Holster, Draw };
    inline const char* Name(Act a_act) { return a_act == Act::Holster ? "holster" : a_act == Act::Draw ? "draw" : "none"; }

    // VirtualHolsters' table: a drawn weapon into an empty slot is holstered; with nothing drawn, a full slot's is drawn.
    inline Act Decide(bool a_weaponDrawn, bool a_slotFull)
    {
        if (a_weaponDrawn && !a_slotFull) return Act::Holster;
        if (!a_weaponDrawn && a_slotFull) return Act::Draw;
        return Act::None;
    }

    // [Holsters] sLayout=Two. The side slot is the equipped weapon's, by the game's own holstering: drawn, it's put away; put away, it's
    // drawn. Nothing equipped, or neither drawn nor put away (on its way), nothing.
    inline Act DecideSide(bool a_drawn, bool a_sheathed)
    {
        if (a_drawn) return Act::Holster;
        if (a_sheathed) return Act::Draw;
        return Act::None;
    }
    // The chest slot is VirtualHolsters' for a one-handed gun: a drawn pistol into it empty (a_pistolsOnly: anything else drawn does
    // nothing there); with nothing drawn, a full one's drawn.
    inline Act DecideChest(bool a_drawn, bool a_pistol, bool a_pistolsOnly, bool a_full)
    {
        if (a_drawn && a_pistolsOnly && !a_pistol) return Act::None;
        return Decide(a_drawn, a_full);
    }

    // [Holsters] bZones (sLayout=Two): each slot a large zone the hand is in, not a sphere round a point; nothing else the gun hand's
    // grip does there, so it can be big (the user's play test of 2026-11-22, item 7). The hand's place is from the eyes along the body's
    // facing, in centimetres, right being the gun hand's side (a left gun hand's mirrored). The side's zone: sideFrom or more that way,
    // and top or lower. The chest's: short of sideFrom, no further than chestAcross the other way, from top down to chestBottom, and
    // chestBack or more ahead of the eyes.
    struct Zones
    {
        float sideFrom = 12, top = -10, chestAcross = 35, chestBottom = -55, chestBack = -5, front = 20;
    };
    inline bool InZone(int a_zone, float a_right, float a_forward, float a_up, const Zones& a_z, float a_margin)
    {
        if (a_forward > a_z.front + a_margin) return false;   // both end there: a hand out in front aims, it doesn't holster
        if (a_zone == 0) return a_right >= a_z.sideFrom - a_margin && a_up <= a_z.top + a_margin;
        return a_right < a_z.sideFrom + a_margin && a_right >= -a_z.chestAcross - a_margin && a_up <= a_z.top + a_margin &&
               a_up >= a_z.chestBottom - a_margin && a_forward >= a_z.chestBack - a_margin;
    }
    // Which zone the hand is in, 0 the side, 1 the chest, -1 neither: the one it was in (a_was) while it's within a_margin of it, so an
    // edge doesn't flicker, else the first it's in.
    inline int ZoneAt(float a_right, float a_forward, float a_up, const Zones& a_z, int a_was, float a_margin)
    {
        if (!std::isfinite(a_right) || !std::isfinite(a_forward) || !std::isfinite(a_up)) return -1;
        if ((a_was == 0 || a_was == 1) && InZone(a_was, a_right, a_forward, a_up, a_z, a_margin)) return a_was;
        for (int i = 0; i < 2; ++i)
            if (InZone(i, a_right, a_forward, a_up, a_z, 0)) return i;
        return -1;
    }
    // How far the barrel points below level, in degrees, from its world direction's up part (a unit vector's z).
    inline float DownDegrees(float a_alongUp)
    {
        if (!std::isfinite(a_alongUp)) return NAN;
        return std::asin(std::clamp(-a_alongUp, -1.0f, 1.0f)) * 57.29578f;
    }
    // Pointing down enough to holster: a_degrees below level or more, or a_margin less while it already was.
    inline bool PointsDown(float a_downDegrees, float a_degrees, bool a_was, float a_margin)
    {
        return std::isfinite(a_downDegrees) && a_downDegrees >= a_degrees - (a_was ? a_margin : 0.0f);
    }

    // In a slot from within its radius; out again only beyond the radius and a_margin, so a hand on the edge doesn't flicker.
    inline bool Inside(float a_distanceCm, float a_radiusCm, bool a_wasInside, float a_marginCm)
    {
        if (!std::isfinite(a_distanceCm)) return false;
        return a_distanceCm <= a_radiusCm + (a_wasInside ? a_marginCm : 0.0f);
    }

    // The body's facing: right, forward and up, unit vectors in the world (z up).
    struct Facing
    {
        Vec3 right{ 1, 0, 0 }, forward{ 0, 1, 0 }, up{ 0, 0, 1 };
    };
    // From the game's heading (clockwise from north, +y).
    inline Facing FacingOf(float a_heading)
    {
        return { { std::cos(a_heading), -std::sin(a_heading), 0 }, { std::sin(a_heading), std::cos(a_heading), 0 }, { 0, 0, 1 } };
    }
    // From a forward that may lean: flattened onto the ground. Straight up or down, the heading a_fallback.
    inline Facing FacingOf(const Vec3& a_forward, float a_fallback)
    {
        const float len = std::sqrt(a_forward.x * a_forward.x + a_forward.y * a_forward.y);
        if (!(len > 1e-4f)) return FacingOf(a_fallback);
        return FacingOf(std::atan2(a_forward.x / len, a_forward.y / len));
    }

    // A slot's centre in the world: its bone's place, then its offset along the body's facing, a_unitsPerCm game units a centimetre.
    inline Vec3 Centre(const Vec3& a_bone, const Facing& a_f, const Slot& a_s, float a_unitsPerCm)
    {
        Vec3 c = a_bone;
        c = math::Add(c, math::Scale(a_f.right, a_s.right * a_unitsPerCm));
        c = math::Add(c, math::Scale(a_f.forward, a_s.forward * a_unitsPerCm));
        c = math::Add(c, math::Scale(a_f.up, a_s.up * a_unitsPerCm));
        return c;
    }

    // Where sLayout=Two's slots hang from: the neck, a_backCm behind the eyes along the way the head looks (a_look, a unit vector), so
    // looking down at a slot doesn't move it; a slot's offsets are from the eyes with the head level, a_backCm further forward.
    inline Vec3 FromEyes(const Vec3& a_eyes, const Vec3& a_look, const Facing& a_f, const Slot& a_s, float a_backCm, float a_unitsPerCm)
    {
        const Vec3 neck = math::Sub(a_eyes, math::Scale(a_look, a_backCm * a_unitsPerCm));
        Slot s = a_s;
        s.forward += a_backCm;
        return Centre(neck, a_f, s, a_unitsPerCm);
    }

    // Without the body shown, where its bones would be: from the eyes at a_eyes (world) a_eyeHeight units above the feet, along the
    // head's facing. A grown body's proportions (the eyes at 0.94 of the height); not measured on the game's skeleton.
    inline Vec3 BoneFromHead(int a_bone, const Vec3& a_eyes, float a_eyeHeight, const Facing& a_f)
    {
        // height above the feet and side, as shares of the eye height; behind the eyes by a share too (the head sits ahead of the hips)
        constexpr float kUp[kBones] = { 0.55f, 0.60f, 0.67f, 0.76f, 0.53f, 0.53f };
        constexpr float kSide[kBones] = { 0, 0, 0, 0, -0.06f, 0.06f };
        constexpr float kBack = 0.05f;
        const Vec3 feet = math::Sub(a_eyes, math::Scale(a_f.up, a_eyeHeight));
        Vec3 b = math::Add(feet, math::Scale(a_f.up, kUp[a_bone] * a_eyeHeight));
        b = math::Add(b, math::Scale(a_f.right, kSide[a_bone] * a_eyeHeight));
        return math::Sub(b, math::Scale(a_f.forward, kBack * a_eyeHeight));
    }

    // Which slot the hand is in: the nearest one it's inside, -1 if none. a_inside carries each slot's last answer for the margin.
    inline int SlotAt(const std::array<float, kSlots>& a_distanceCm, const std::array<Slot, kSlots>& a_slots, std::array<bool, kSlots>& a_inside, float a_marginCm)
    {
        int best = -1;
        for (int i = 0; i < kSlots; ++i) {
            a_inside[i] = a_slots[i].on && Inside(a_distanceCm[i], a_slots[i].radius, a_inside[i], a_marginCm);
            if (a_inside[i] && (best < 0 || a_distanceCm[i] < a_distanceCm[best])) best = i;
        }
        return best;
    }

    // [Holsters] sButton's name to the controller's button bit (Headset.h's kA, kB, kGrip, kTrigger); 0 if it's none of those.
    inline unsigned ButtonBit(std::string_view a_name)
    {
        a_name = detail::Trim(a_name);
        auto is = [&](std::string_view w) {
            if (w.size() != a_name.size()) return false;
            for (std::size_t i = 0; i < w.size(); ++i)
                if ((w[i] | 0x20) != (a_name[i] | 0x20)) return false;
            return true;
        };
        if (is("A")) return 1u << 0;
        if (is("B")) return 1u << 1;
        if (is("Grip")) return 1u << 2;
        if (is("Trigger")) return 1u << 3;
        return 0;
    }

    // Whose the button is, as Throw's grips: a press is the holsters' from its start to its let-go if the hand was in a slot that acts
    // as it began (a_ready, last frame's answer, as the game's input is read before this runs); while it's up, the next press is claimed
    // ahead when the hand's at such a slot.
    struct Owner
    {
        bool down = false, latched = false, owns = false;
    };
    inline void Own(Owner& a_o, bool a_pressed, bool a_ready)
    {
        if (!a_pressed) a_o.latched = false;
        else if (!a_o.down) a_o.latched = a_o.owns;
        a_o.down = a_pressed;
        a_o.owns = a_pressed ? a_o.latched : a_ready;
    }
}
