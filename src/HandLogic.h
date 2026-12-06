#pragma once
// HandLogic.h - where the hands go: controllers into the game's space, two-bone arms, shots from a muzzle. No game types, so it's tested.
//
// The arm solve follows the idea in FRIK's Skeleton::setArms (Fallout 4 VR Body, rollingrock and contributors, GPL-3.0): solve the elbow from the
// triangle of the two bones, aim each bone's +x at the next joint and spread the wrist's roll down the forearm. NGVR's is simpler and written fresh.
#include "MathLogic.h"
#include "ConfigLogic.h"
#include <array>
#include <map>
#include <vector>
#include <cstdint>
#include <string_view>
#include <string>
#include <cstdio>
#include <algorithm>
#include <cmath>

namespace ngvr::hands
{
    using math::Mat3;
    using math::Vec3;

    // A transform as the game's scene graph has it: world point = t + r * (local point * s). Mat3 columns are the local axes in the parent.
    struct Xform
    {
        Mat3  r;
        Vec3  t;
        float s = 1;
    };

    inline Vec3 Apply(const Xform& a, const Vec3& v) { return math::Add(a.t, math::Mul(a.r, math::Scale(v, a.s))); }

    inline Xform Compose(const Xform& a, const Xform& b)   // b inside a
    {
        Xform o;
        o.r = math::Mul(a.r, b.r);
        o.t = Apply(a, b.t);
        o.s = a.s * b.s;
        return o;
    }

    inline Xform Inverse(const Xform& a)
    {
        Xform o;
        o.r = math::Transpose(a.r);
        o.s = a.s != 0 ? 1.0f / a.s : 1.0f;
        o.t = math::Scale(math::Mul(o.r, a.t), -o.s);
        return o;
    }

    // Tracking space turned into the game's, the way the head is: the room's forward (the anchor's yaw) lies along the player's heading.
    inline Vec3 TrackToGame(const Vec3& a_tracking, float a_anchorYaw, float a_heading)
    {
        return math::Mul(math::RotZ(-a_heading), math::TrackingToGame(math::Mul(math::RotY(a_anchorYaw), a_tracking)));
    }

    // And back: a direction in the game's space as tracking space has it.
    inline Vec3 GameToTrack(const Vec3& a_game, float a_anchorYaw, float a_heading)
    {
        const Vec3 g = math::Mul(math::RotZ(a_heading), a_game);
        return math::Mul(math::RotY(-a_anchorYaw), Vec3{ g.x, g.z, -g.y });
    }

    // A point from the headset in centimetres, along the headset's own right, up and forward. Tracking space in, in metres, with the headset's axes as columns.
    struct FromHead
    {
        float right = 0, up = 0, forward = 0;
    };
    inline FromHead FromHeadCm(const Vec3& a_head, const Mat3& a_headAxes, const Vec3& a_point)
    {
        const Vec3 d = math::Sub(a_point, a_head);
        return { math::Dot(d, math::Column(a_headAxes, 0)) * 100, math::Dot(d, math::Column(a_headAxes, 1)) * 100, -math::Dot(d, math::Column(a_headAxes, 2)) * 100 };
    }
    // The same with the head held level: the room's up (OpenVR's +y), and forward the head's turned about it only, so looking up or down
    // doesn't move a place behind the head. Straight up or down, the head's own axes.
    inline FromHead FromHeadLevelCm(const Vec3& a_head, const Mat3& a_headAxes, const Vec3& a_point)
    {
        const Vec3 b = math::Column(a_headAxes, 2);
        const Vec3 backFlat{ b.x, 0.0f, b.z };
        if (math::Length(backFlat) < 1e-3f) return FromHeadCm(a_head, a_headAxes, a_point);
        const Vec3 back = math::Normalized(backFlat), up{ 0.0f, 1.0f, 0.0f };
        const Vec3 right = math::Cross(up, back);
        const Vec3 d = math::Sub(a_point, a_head);
        return { math::Dot(d, right) * 100, math::Dot(d, up) * 100, -math::Dot(d, back) * 100 };
    }

    // The laser sight's dot: square to the eye, the same size to it at any distance. a_degrees across.
    struct Facing
    {
        Vec3  right, up;
        float width = 0;
    };
    inline Facing FacingEye(const Vec3& a_at, const Vec3& a_eye, float a_degrees)
    {
        Facing out;
        const Vec3 toEye = math::Sub(a_eye, a_at);
        const float distance = math::Length(toEye);
        if (distance <= 1e-6f) return out;
        const Vec3 n = math::Scale(toEye, 1.0f / distance);
        Vec3 right = math::Cross(Vec3{ 0, 1, 0 }, n);
        if (math::Length(right) < 1e-4f) right = { 1, 0, 0 };
        out.right = math::Normalized(right);
        out.up = math::Cross(n, out.right);
        out.width = 2.0f * distance * std::tan(a_degrees * 0.5f * 3.14159265f / 180.0f);
        return out;
    }

    inline Mat3 TrackToGame(const Mat3& a_tracking, float a_anchorYaw, float a_heading)
    {
        return math::FromColumns(TrackToGame(math::Column(a_tracking, 0), a_anchorYaw, a_heading),
                                 TrackToGame(math::Column(a_tracking, 1), a_anchorYaw, a_heading),
                                 TrackToGame(math::Column(a_tracking, 2), a_anchorYaw, a_heading));
    }

    // Rotation from Euler degrees: pitch about x, then yaw about y, then roll about z, each about the axis as it then lies.
    inline Mat3 FromEulerDegrees(float a_x, float a_y, float a_z)
    {
        const float cx = std::cos(math::Rad(a_x)), sx = std::sin(math::Rad(a_x));
        const float cy = std::cos(math::Rad(a_y)), sy = std::sin(math::Rad(a_y));
        const float cz = std::cos(math::Rad(a_z)), sz = std::sin(math::Rad(a_z));
        const Mat3 rx = math::FromColumns({ 1, 0, 0 }, { 0, cx, sx }, { 0, -sx, cx });
        const Mat3 ry = math::FromColumns({ cy, 0, -sy }, { 0, 1, 0 }, { sy, 0, cy });
        const Mat3 rz = math::FromColumns({ cz, sz, 0 }, { -sz, cz, 0 }, { 0, 0, 1 });
        return math::Mul(math::Mul(rx, ry), rz);
    }

    // The elbow of a two-bone arm. a_hint is the way the elbow should stick out; the result lies in the plane of the arm and the hint.
    // A hand out of reach gets a straight arm towards it; one nearer than the bones can fold gets the most folded arm.
    inline Vec3 SolveElbow(const Vec3& a_shoulder, const Vec3& a_hand, float a_upper, float a_fore, const Vec3& a_hint)
    {
        const Vec3 toHand = math::Sub(a_hand, a_shoulder);
        const float distance = math::Length(toHand);
        const Vec3 along = distance > 1e-4f ? math::Scale(toHand, 1.0f / distance) : Vec3{ 1, 0, 0 };
        const float reach = std::clamp(distance, std::fabs(a_upper - a_fore) + 1e-3f, a_upper + a_fore - 1e-3f);
        const float a = (a_upper * a_upper - a_fore * a_fore + reach * reach) / (2 * reach);
        const float h = std::sqrt(std::max(0.0f, a_upper * a_upper - a * a));
        Vec3 side = math::Sub(a_hint, math::Scale(along, math::Dot(a_hint, along)));
        if (math::Length(side) < 1e-4f) side = math::Cross(along, std::fabs(along.z) < 0.9f ? Vec3{ 0, 0, 1 } : Vec3{ 1, 0, 0 });
        side = math::Normalized(side);
        return math::Add(a_shoulder, math::Add(math::Scale(along, a), math::Scale(side, h)));
    }

    // a_current turned the least that lays its +x along a_direction. The bones of an arm run along +x, so this is "aim the bone at the next joint".
    inline Mat3 AimX(const Mat3& a_current, const Vec3& a_direction)
    {
        const Vec3 x = math::Normalized(a_direction);
        const Vec3 from = math::Column(a_current, 0);
        const Vec3 axis = math::Cross(from, x);
        const float c = math::Dot(from, x);
        const float s = math::Length(axis);
        if (s < 1e-5f) {
            if (c > 0) return a_current;
            return math::FromColumns(x, math::Scale(math::Column(a_current, 1), -1), math::Column(a_current, 2));
        }
        const Vec3 u = math::Scale(axis, 1.0f / s);
        const auto turn = [&](const Vec3& v) {   // Rodrigues
            return math::Add(math::Add(math::Scale(v, c), math::Scale(math::Cross(u, v), s)), math::Scale(u, math::Dot(u, v) * (1 - c)));
        };
        return math::FromColumns(turn(from), turn(math::Column(a_current, 1)), turn(math::Column(a_current, 2)));
    }

    // a_rot turned about its own +x by a_radians.
    inline Mat3 RollX(const Mat3& a_rot, float a_radians)
    {
        const float c = std::cos(a_radians), s = std::sin(a_radians);
        const Vec3 y = math::Column(a_rot, 1), z = math::Column(a_rot, 2);
        return math::FromColumns(math::Column(a_rot, 0), math::Add(math::Scale(y, c), math::Scale(z, s)), math::Add(math::Scale(z, c), math::Scale(y, -s)));
    }

    // How far a_from has to roll about its +x to bring its a_axis (1 y, 2 z) closest to the same axis of a_to.
    inline float RollBetween(const Mat3& a_from, const Mat3& a_to, int a_axis)
    {
        const Vec3 x = math::Column(a_from, 0);
        const Vec3 y = math::Column(a_from, 1), z = math::Column(a_from, 2);
        const Vec3 want = math::Column(a_to, a_axis);
        const Vec3 flat = math::Sub(want, math::Scale(x, math::Dot(want, x)));
        return a_axis == 1 ? std::atan2(math::Dot(flat, z), math::Dot(flat, y)) : std::atan2(-math::Dot(flat, y), math::Dot(flat, z));
    }

    // The angles the game's launch data wants for a direction: heading clockwise from north, and positive looking down (0x140efad10 in 1.11.240).
    struct LaunchAngles { float z = 0, x = 0; };
    inline LaunchAngles AnglesFor(const Vec3& a_direction)
    {
        const Vec3 d = math::Normalized(a_direction);
        return { (d.x != 0 || d.y != 0) ? std::atan2(d.x, d.y) : 0.0f, -std::asin(std::clamp(d.z, -1.0f, 1.0f)) };
    }
    // The gun kicking back in the hand, in the weapon node's axes (y along the barrel, x right): a_kick of 1 is a_pitchDegrees muzzle up and a_back
    // units towards you. It's only for show: the shot leaves along the barrel as the controller has it.
    inline Xform KickOf(float a_kick, float a_pitchDegrees, float a_back)
    {
        Xform x;
        x.r = FromEulerDegrees(a_pitchDegrees * a_kick, 0, 0);
        x.t = { 0, -a_back * a_kick, 0 };
        return x;
    }

    // [Hands] bTurnsAtWrist: how far to move a gun on its own axes so the hand its animation draws on it (a_drawnHand, the hand bone in the
    // gun's axes) lands where its controller has the hand (a_handOnGun, the same). Then that place, a_handOnGun's less the move, is what
    // HeldByTwo and KickAbout turn it about.
    inline Vec3 WristMove(const Xform& a_handOnGun, const Xform& a_drawnHand) { return Sub(a_handOnGun.t, a_drawnHand.t); }

    // [Hands] bTurnsAtWrist: a kick (KickOf) about a_pivot on the gun, in its axes, not the weapon node's origin. The pivot moves only by
    // the kick's push back.
    inline Xform KickAbout(const Xform& a_kick, const Vec3& a_pivot)
    {
        Xform out = a_kick;
        out.t = Add(Sub(a_pivot, Mul(a_kick.r, a_pivot)), a_kick.t);
        return out;
    }

    // A shot adds a_strength, up to a_most; between shots it dies away, to about a third every a_seconds.
    inline float StepKick(float a_kick, float a_added, float a_most, float a_dt, float a_seconds)
    {
        const float faded = a_seconds > 0 ? a_kick * std::exp(-a_dt / a_seconds) : 0.0f;
        return std::min(faded + a_added, a_most);
    }
    // How a weapon sits on the controller: degrees (Rx(pitch) Ry(yaw) Rz(roll)), and metres in the controller's axes (x right, y up, z back).
    // A finger's curl goes from a_now towards a_target over about a_seconds. 0 = open, 1 = fist.
    inline float StepCurl(float a_now, float a_target, float a_seconds, float a_dt)
    {
        if (a_seconds <= 0) return a_target;
        const float most = a_dt / a_seconds;
        return a_now + std::clamp(a_target - a_now, -most, most);
    }

    // How closed a finger should be from its control. Resting on the control holds it at a_onTouch, and the axis closes it the rest of the
    // way. The thresholds and the order of the thumb's controls follow FRIK's applyDynamicHandPose (Fallout 4 VR Body, GPL-3.0).
    inline float FingerCurl(float a_axis, bool a_touched, float a_onTouch)
    {
        if (a_axis > 0.1f) return a_onTouch + (1 - a_onTouch) * std::clamp(a_axis, 0.0f, 1.0f);
        return a_axis > 0.001f || a_touched ? a_onTouch : 0.0f;
    }

    // The thumb has no axis: where it rests says how closed it is. A deliberate reach for A or B wins over resting on the stick.
    inline float ThumbCurl(bool a_onA, bool a_onB, bool a_onStick, float a_curlA, float a_curlB, float a_curlStick)
    {
        return a_onA ? a_curlA : a_onB ? a_curlB : a_onStick ? a_curlStick : 0.0f;
    }

    struct Grip { float pitch = 0, yaw = 0, roll = 0, right = 0, up = 0, back = 0; };

    // FromEulerDegrees backwards: y from the top right of the matrix, x and z from the rest of its row and column. Turned straight up or
    // down in y only x + z is fixed, and x is taken as 0.
    inline void ToEulerDegrees(const Mat3& a_m, float& a_x, float& a_y, float& a_z)
    {
        const float cy = std::sqrt(a_m.m[0][0] * a_m.m[0][0] + a_m.m[0][1] * a_m.m[0][1]);
        a_y = math::Deg(std::atan2(a_m.m[0][2], cy));
        if (cy > 1e-5f) {
            a_x = math::Deg(std::atan2(-a_m.m[1][2], a_m.m[2][2]));
            a_z = math::Deg(std::atan2(-a_m.m[0][1], a_m.m[0][0]));
        } else {
            a_x = 0;
            a_z = math::Deg(std::atan2(a_m.m[1][0], a_m.m[1][1]));
        }
    }

    // A learned hold ([Reload] bLearnedHolds) as a turn and a move in the hand's axes, from its grip, which is in the controller's: a_c is
    // the controller's axes in the hand's. The grip moves in metres, the hold in units at kUnitsPerMetre: the hand's own size, not the world's.
    struct GripHold { Mat3 r; Vec3 t; };
    inline GripHold HoldFromGrip(const Mat3& a_c, const Grip& a_g)
    {
        GripHold h;
        h.r = math::Mul(math::Mul(a_c, FromEulerDegrees(a_g.pitch, a_g.yaw, a_g.roll)), math::Transpose(a_c));
        h.t = math::Mul(a_c, math::Scale(Vec3{ a_g.right, a_g.up, a_g.back }, math::kUnitsPerMetre));
        return h;
    }
    // And back: the grip that gives this hold.
    inline Grip GripFromHold(const Mat3& a_c, const GripHold& a_h)
    {
        Grip g;
        ToEulerDegrees(math::Mul(math::Mul(math::Transpose(a_c), a_h.r), a_c), g.pitch, g.yaw, g.roll);
        const Vec3 t = math::Scale(math::Mul(math::Transpose(a_c), a_h.t), 1.0f / math::kUnitsPerMetre);
        g.right = t.x;
        g.up = t.y;
        g.back = t.z;
        return g;
    }

    // The adjust mode's sticks for a thing's hold ([Grab] bSavedHolds): a_delta, AdjustGrip's change from no grip, turns a_g about the
    // controller's own axes and moves it along them. A thing can be held turned any way, and changing its angles themselves, as a gun's grip
    // does from near none, would lose a way to turn near a yaw of 90 degrees, where pitch and roll turn about the same axis.
    inline Grip TurnedGrip(const Grip& a_g, const Grip& a_delta)
    {
        Grip out;
        ToEulerDegrees(math::Mul(FromEulerDegrees(a_delta.pitch, a_delta.yaw, a_delta.roll), FromEulerDegrees(a_g.pitch, a_g.yaw, a_g.roll)), out.pitch, out.yaw, out.roll);
        out.right = a_g.right + a_delta.right;
        out.up = a_g.up + a_delta.up;
        out.back = a_g.back + a_delta.back;
        return out;
    }

    // [Hands] fSwungTurnPitchDegrees, fSwungTurnYawDegrees, fSwungTurnRollDegrees: something swung turned in the hand, after its own hold
    // (a_hold: the weapon node's frame on the hand bone, sSwungHold's or the animation's). The turn is about the controller's own axes (a_c:
    // those axes in the bone's, as HoldFromGrip has them; pitch about its right, yaw about its up, roll about its length) and about a_pivot,
    // a point on the bone, which stays where it is.
    inline GripHold TurnedInHand(const GripHold& a_hold, const Mat3& a_c, float a_pitch, float a_yaw, float a_roll, const Vec3& a_pivot)
    {
        const Mat3 turn = math::Mul(math::Mul(a_c, FromEulerDegrees(a_pitch, a_yaw, a_roll)), math::Transpose(a_c));
        GripHold out;
        out.r = math::Mul(turn, a_hold.r);
        out.t = math::Add(a_pivot, math::Mul(turn, math::Sub(a_hold.t, a_pivot)));
        return out;
    }
    // The fist, on the right hand bone: where the game's own one-handed melee hold puts the weapon node (Knife, Machete and the rest, swh2), so
    // the middle of what the hand closes on. A two-handed weapon's node sits 32 units further along the same line.
    inline constexpr Vec3 kFistOnHand{ 5.28f, -2.16f, -0.37f };

    inline std::string GripText(const Grip& a_g)
    {
        char buf[128];
        std::snprintf(buf, sizeof buf, "%.2f,%.2f,%.2f,%.4f,%.4f,%.4f", static_cast<double>(a_g.pitch), static_cast<double>(a_g.yaw), static_cast<double>(a_g.roll),
            static_cast<double>(a_g.right), static_cast<double>(a_g.up), static_cast<double>(a_g.back));
        return buf;
    }

    inline bool GripFromText(const std::string& a_text, Grip& a_out)
    {
        Grip g;
        if (std::sscanf(a_text.c_str(), "%f,%f,%f,%f,%f,%f", &g.pitch, &g.yaw, &g.roll, &g.right, &g.up, &g.back) != 6) return false;
        a_out = g;
        return true;
    }

    // The base form's id, from the name the game gives a weapon's root node: "Weapon  (00004822)".
    inline bool FormIdFromNodeName(std::string_view a_name, std::uint32_t& a_out)
    {
        const auto open = a_name.find('(');
        const auto close = a_name.find(')', open == std::string_view::npos ? 0 : open);
        if (open == std::string_view::npos || close == std::string_view::npos || close - open != 9) return false;
        std::uint32_t v = 0;
        for (const char c : a_name.substr(open + 1, 8)) {
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return false;
            v = v * 16 + static_cast<std::uint32_t>(d);
        }
        a_out = v;
        return true;
    }

    // A weapon's name in the saved file, which holds whatever the load order does. Lower case, as the INI reader's sections are.
    inline std::string WeaponKey(std::string_view a_plugin, std::uint32_t a_localId)
    {
        std::string key;
        key.reserve(a_plugin.size() + 8);
        for (const char c : a_plugin) key.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
        char id[16];
        std::snprintf(id, sizeof id, "|%06x", a_localId);
        return key + id;
    }

    // The keys the saved-grips file's writer makes itself, in lower case (Hands.cpp SaveGrips).
    inline constexpr std::array<std::string_view, 4> kGripFileKeys{ "sgrip", "smagazine", "sround", "sbreech" };

    // The saved-grips file's other settings, by section in lower case, each line as it was and in the file's order: another tool's keys, such
    // as magpose's sMagazineRight, sMagazineFingers and sMagazineFingersRight, so the writer puts them back. Lines are read as config::Values
    // reads them: a comment starts at ';' or '#' at the start or after a space. Comment lines and settings before the first header aren't kept.
    inline std::map<std::string, std::vector<std::string>> KeptGripFileLines(std::string_view a_text)
    {
        std::map<std::string, std::vector<std::string>> kept;
        std::string section;
        while (!a_text.empty()) {
            const auto nl = a_text.find('\n');
            std::string_view line = a_text.substr(0, nl);
            a_text.remove_prefix(nl == std::string_view::npos ? a_text.size() : nl + 1);
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            const std::string_view content = config::trim(line.substr(0, config::CommentStart(line)));
            if (content.empty()) continue;
            if (content.front() == '[') {
                const auto e = content.find(']');
                if (e != std::string_view::npos) section = config::lower(config::trim(content.substr(1, e - 1)));
                continue;
            }
            const auto eq = content.find('=');
            if (eq == std::string_view::npos || section.empty()) continue;
            const std::string key = config::lower(config::trim(content.substr(0, eq)));
            if (std::find(kGripFileKeys.begin(), kGripFileKeys.end(), key) != kGripFileKeys.end()) continue;
            kept[section].emplace_back(config::trim(line));
        }
        return kept;
    }

    // One frame of adjusting. Right stick: pitch and yaw, or with a_alt, roll. Left stick: right and up, or with a_alt, back.
    inline Grip AdjustGrip(Grip a_g, float a_leftX, float a_leftY, float a_rightX, float a_rightY, bool a_alt, float a_dt, float a_degreesPerSecond, float a_metresPerSecond)
    {
        const float turn = a_degreesPerSecond * a_dt, shift = a_metresPerSecond * a_dt;
        if (a_alt) {
            a_g.roll += a_rightX * turn;
            a_g.back -= a_leftY * shift;
        } else {
            a_g.yaw -= a_rightX * turn;
            a_g.pitch += a_rightY * turn;
            a_g.up += a_leftY * shift;
        }
        a_g.right += a_leftX * shift;
        return a_g;
    }

    // Two hands on a gun. The off hand's grip takes hold within reach of the barrel, and the gun then turns about the main hand to keep that
    // point of the barrel in the off hand, the least it can, so the main hand's roll stays.
    struct TwoHandSettings
    {
        float reach = 10.5f;     // how far from the barrel a hand can take hold, in units
        float letGo = 70;        // hands further apart than this let go, in units
        float seconds = 0.08f;   // to swing to the hold and back
        bool  toggle = false;    // a press takes hold and the next lets go, instead of holding the grip
        float boxLeast = 5;      // [Hands] bTwoHandReachBox: a hold by the box no nearer the main hand than this along the barrel, in units
    };

    // [Hands] bTwoHandReachBox: the box round every point of what's held, on the gun's frame (x right, y along the barrel, z up).
    struct HeldBounds { Vec3 lo, hi; };
    // How far a point is from that box, 0 inside it.
    inline float OffBox(const Xform& a_gun, const HeldBounds& a_box, const Vec3& a_point)
    {
        const Vec3 local = Mul(Transpose(a_gun.r), Sub(a_point, a_gun.t));
        const auto off = [](float a_v, float a_lo, float a_hi) { return a_v < a_lo ? a_lo - a_v : a_v > a_hi ? a_v - a_hi : 0.0f; };
        return Length(Vec3{ off(local.x, a_box.lo.x, a_box.hi.x), off(local.y, a_box.lo.y, a_box.hi.y), off(local.z, a_box.lo.z, a_box.hi.z) });
    }

    struct TwoHand
    {
        bool  on = false;
        bool  gripWas = false;
        float weight = 0;        // 0 one hand, 1 two, on the way between while it swings
        Vec3  held{};            // the point on the barrel, in the gun's axes: x right, y along the barrel, z up
        bool  atPlace = false;   // taken at the weapon's own place ([Hands] sTwoHandGrips)
    };

    // [Hands] sTwoHandGrips: a weapon's own place for the off hand, a point (a == b) or a stretch from a to b, on the gun's frame.
    struct GripPlace { Vec3 a{}, b{}; };
    // The nearest point of the place to a_local (on the gun's frame), and how far it is.
    struct PlacePoint { float away; Vec3 on; };
    inline PlacePoint OnPlace(const GripPlace& a_place, const Vec3& a_local)
    {
        const Vec3 ab = Sub(a_place.b, a_place.a);
        const float length2 = Dot(ab, ab);
        const float t = length2 > 1e-6f ? std::clamp(Dot(Sub(a_local, a_place.a), ab) / length2, 0.0f, 1.0f) : 0.0f;
        const Vec3 on = Add(a_place.a, Scale(ab, t));
        return { Length(Sub(a_local, on)), on };
    }

    // How far a point is from the barrel, and how far along it the closest place is. a_length is the barrel's.
    struct BarrelPoint { float away, along; };
    inline BarrelPoint OnBarrel(const Xform& a_gun, float a_length, const Vec3& a_point)
    {
        const Vec3 to = Sub(a_point, a_gun.t);
        const Vec3 axis = Column(a_gun.r, 1);
        const float along = std::clamp(Dot(to, axis), 0.0f, std::max(a_length, 0.0f));
        return { Length(Sub(to, Scale(axis, along))), along };
    }

    // a_box: [Hands] bTwoHandReachBox, the box round what's held, or null. A palm out of reach of the barrel's line but in reach of the box,
    // at least boxLeast along the barrel, takes hold where it is on the gun: the gun doesn't turn as the hand closes on it. The Junk Jet's
    // sides are 20 units from its barrel, out of the line's reach (the user's weapon test, 2026-11-22: "twohand grip detection is flaky").
    // a_place: [Hands] sTwoHandGrips, this weapon's own place for the off hand on the gun's frame, or null. A press in reach of it takes hold
    // there, at its nearest point, before the barrel's line or the box: the Minigun's left rear grip is beside the gun hand, off both.
    inline void StepTwoHand(TwoHand& a_two, bool a_grip, const Xform& a_gun, float a_length, const Vec3& a_palm, float a_dt, const TwoHandSettings& a_s,
        const HeldBounds* a_box = nullptr, const GripPlace* a_place = nullptr)
    {
        const bool pressed = a_grip && !a_two.gripWas;
        a_two.gripWas = a_grip;
        const BarrelPoint point = OnBarrel(a_gun, a_length, a_palm);
        const PlacePoint placePoint = a_place ? OnPlace(*a_place, Mul(Transpose(a_gun.r), Sub(a_palm, a_gun.t))) : PlacePoint{ 0, {} };
        if (a_two.on) {
            if (a_s.toggle ? pressed : !a_grip) a_two.on = false;
            else if (Length(Sub(a_palm, a_gun.t)) > a_s.letGo) a_two.on = false;
        } else if (pressed && a_place && placePoint.away <= a_s.reach) {
            a_two.on = true;
            a_two.held = placePoint.on;
            a_two.atPlace = true;
        } else if (pressed && point.away <= a_s.reach && point.along > 0) {
            a_two.on = true;
            a_two.held = { 0, point.along, 0 };
            a_two.atPlace = false;
        } else if (pressed && a_box && OffBox(a_gun, *a_box, a_palm) <= a_s.reach) {
            const Vec3 local = Mul(Transpose(a_gun.r), Sub(a_palm, a_gun.t));
            if (local.y >= a_s.boxLeast) {
                a_two.on = true;
                a_two.held = local;
                a_two.atPlace = false;
            }
        }
        const float step = a_s.seconds > 1e-4f ? a_dt / a_s.seconds : 1.0f;
        a_two.weight = std::clamp(a_two.weight + (a_two.on ? step : -step), 0.0f, 1.0f);
    }

    // [Hands] bTwoHandMelee: two hands on something swung (HIGGS row 7). Its line, a_a to a_b on its frame (a handle, a sledgehammer's from
    // below the hand to past its head), is what the off hand takes hold of, anywhere along it at least a_least from the frame's origin, the
    // main hand, so the turn is well defined. The weapon then turns about the main hand as a gun does (HeldByTwo).
    struct LinePoint { float away; Vec3 on; };   // how far from the line, and the nearest place on it, on the frame
    inline LinePoint OnLine(const Xform& a_frame, const Vec3& a_a, const Vec3& a_b, const Vec3& a_point)
    {
        const Vec3 local = Mul(Transpose(a_frame.r), Sub(a_point, a_frame.t));
        const Vec3 ab = Sub(a_b, a_a);
        const float length2 = Dot(ab, ab);
        const float t = length2 > 1e-6f ? std::clamp(Dot(Sub(local, a_a), ab) / length2, 0.0f, 1.0f) : 0.0f;
        const Vec3 on = Add(a_a, Scale(ab, t));
        return { Length(Sub(local, on)), on };
    }
    inline void StepTwoHandOnLine(TwoHand& a_two, bool a_grip, const Xform& a_frame, const Vec3& a_a, const Vec3& a_b, const Vec3& a_palm, float a_least, float a_dt,
        const TwoHandSettings& a_s)
    {
        const bool pressed = a_grip && !a_two.gripWas;
        a_two.gripWas = a_grip;
        if (a_two.on) {
            if (a_s.toggle ? pressed : !a_grip) a_two.on = false;
            else if (Length(Sub(a_palm, a_frame.t)) > a_s.letGo) a_two.on = false;
        } else if (pressed) {
            const LinePoint point = OnLine(a_frame, a_a, a_b, a_palm);
            if (point.away <= a_s.reach && Length(point.on) >= a_least) {
                a_two.on = true;
                a_two.held = point.on;
            }
        }
        const float step = a_s.seconds > 1e-4f ? a_dt / a_s.seconds : 1.0f;
        a_two.weight = std::clamp(a_two.weight + (a_two.on ? step : -step), 0.0f, 1.0f);
    }

    // [Laser] bHideWeaponInMenus and the rest: the weapon hidden the first frame a laser shows, and shown again only once none has for
    // a_frames frames running. The panel's laser is worked out on the render thread, so a frame can read it between its reset and its
    // setting; one frame without it doesn't flash the weapon back.
    struct LaserHide { bool hidden = false; int without = 0; };
    inline bool StepLaserHide(LaserHide& a_h, bool a_laser, int a_frames)
    {
        if (a_laser) a_h = { true, 0 };
        else if (a_h.hidden && ++a_h.without >= a_frames) a_h = {};
        return a_h.hidden;
    }

    // [Pipboy] bTapeSnaps: a thing put where another sits, turned as it is and the same size, on their common frame. a_middle and
    // a_half are the thing's own middle and half its box's diagonal on its own axes; a_at and a_size the other's middle and half
    // diagonal on the frame, a_r the other's turn there. The thing's middle lands on a_at.
    inline Xform FitInto(const Mat3& a_r, const Vec3& a_middle, float a_half, const Vec3& a_at, float a_size)
    {
        Xform o;
        o.r = a_r;
        o.s = a_half > 1e-6f && a_size > 0 ? a_size / a_half : 1.0f;
        o.t = math::Sub(a_at, math::Mul(a_r, math::Scale(a_middle, o.s)));
        return o;
    }

    // Part of the way from a to b: the place along the line, the turn by the shorter arc. a_t 0 is a, 1 is b.
    inline Xform Blend(const Xform& a, const Xform& b, float a_t)
    {
        if (a_t <= 0) return a;
        if (a_t >= 1) return b;
        Xform out;
        out.t = math::Add(a.t, math::Scale(math::Sub(b.t, a.t), a_t));
        out.r = math::MatOf(math::Slerp(math::QuatOf(a.r), math::QuatOf(b.r), a_t));
        out.s = a.s + (b.s - a.s) * a_t;
        return out;
    }

    // [Hands] fGunHoldMostUnits: the animation's hold of the weapon against the hand, or the last one that was near. The gun hand is placed
    // from the gun through this hold. As a Pip-Boy closes the game brings the gun back from out of sight, its node about 200 units from the
    // hand, and the hand swept in to the gun from 2.8 m away (the user's F10 and iTraceAfterPause, 2026-11-08). A hold farther than
    // a_mostUnits isn't the hand holding it. 0 or less: always the animation's.
    // [Hands] fGunHoldEaseSeconds: once the animation's hold is near again, the hand goes over to it from the kept one in this time, not
    // at once: in run pbe5 it came back at 13.4 units against the kept 7.4, and the hand jumped 15 units in a frame.
    struct KeptHold
    {
        Xform hold;       // the one last used
        Xform from;       // the one the going over started from
        float over = 1;   // how far over to the animation's, 1 when there
        bool  have = false;
    };
    // a_keep ([Reload] bHammerHoldStill, after a shot) passes over the live hold as a far one is, whatever a_mostUnits; with a_mostUnits off,
    // the live one is still kept for it, and the going back over to the animation's eases as it does here.
    inline Xform NearHold(const Xform& a_live, KeptHold& a_kept, float a_mostUnits, float a_easeSeconds, float a_dt, bool a_keep = false)
    {
        if (a_keep || (a_mostUnits > 0 && math::Length(a_live.t) > a_mostUnits)) {
            if (!a_kept.have) return a_live;
            a_kept.from = a_kept.hold;
            a_kept.over = 0;
            return a_kept.hold;
        }
        if (a_mostUnits <= 0 && a_kept.over >= 1) {
            a_kept.hold = a_kept.from = a_live;
            a_kept.have = true;
            return a_live;
        }
        a_kept.over = a_easeSeconds > 1e-4f ? std::min(1.0f, a_kept.over + std::max(a_dt, 0.0f) / a_easeSeconds) : 1.0f;
        const float t = a_kept.over;
        a_kept.hold = Blend(a_kept.from, a_live, t * t * (3 - 2 * t));
        a_kept.have = true;
        return a_kept.hold;
    }

    // Whether the game's own hold for the off hand is on the gun: within a_most of the barrel's line, in the weapon's axes (the barrel along
    // +y from the weapon's origin, a_length long).
    inline bool OnTheGun(const Xform& a_handInWeapon, float a_length, float a_most)
    {
        return OnBarrel(Xform{}, a_length, a_handInWeapon.t).away <= a_most;
    }

    // The gun as two hands hold it: turned so the place the other hand took points at its palm, about a_pivot on the gun (in its axes;
    // its origin when left out). [Hands] bTurnsAtWrist passes the gun hand's wrist, so that hand stays where its controller has it and
    // only the wrist bends; about the weapon node's origin, the hand swung round a point 7 to 9 units in front of the wrist. For a gun,
    // [Hands] bTwoHandTurnsAtGrip passes the controller's gun point instead (Hands.cpp TwoHandPivot), as before 3 December.
    inline Xform HeldByTwo(const Xform& a_gun, const TwoHand& a_two, const Vec3& a_palm, const Vec3& a_pivot = {})
    {
        if (a_two.weight <= 0) return a_gun;
        const Vec3 pivot = Add(a_gun.t, Mul(a_gun.r, a_pivot));
        const Vec3 from = Mul(a_gun.r, Sub(a_two.held, a_pivot));
        const Vec3 to = Sub(a_palm, pivot);
        if (Length(from) < 1e-3f || Length(to) < 1e-3f) return a_gun;
        const Vec3 f = Normalized(from), n = Normalized(to);
        const Vec3 axis = Cross(f, n);
        const float s = Length(axis), c = Dot(f, n);
        if (s < 1e-5f) return a_gun;
        const float half = std::atan2(s, c) * 0.5f * a_two.weight;
        const float sh = std::sin(half) / s;
        const math::Quat q{ std::cos(half), axis.x * sh, axis.y * sh, axis.z * sh };
        Xform out = a_gun;
        const Mat3 turn = math::MatOf(q);
        out.r = Mul(turn, a_gun.r);
        out.t = Add(pivot, Mul(turn, Sub(a_gun.t, pivot)));
        return out;
    }

    // [Hands] bOffHandCarries, ROCK's detach into a support-hand carry (its idea, none of its code): with both hands on a gun, a press of the
    // gun hand's grip lets go with that hand, and the other hand carries the gun as it was held, so the gun hand is free to work a bolt.
    // A press of the gun hand's grip back at the gun's grip takes it again; the other hand letting go gives it back too.
    struct Carry
    {
        bool  on = false;
        bool  gripWas = false;   // the gun hand's grip, last time
        Xform gunInOff;          // the gun's frame in the other controller's, as the two hands held it when it was taken
        float back = 1;          // since it went back to the gun hand, 0 to 1 over the swing; 1 once there
    };
    enum class CarryStep { kNone, kTaken, kHeld, kRetaken, kLetGo };

    // a_both: both hands on the gun (TwoHand::on); a_gunGrip: the gun hand's grip; a_inRetake: that hand's palm where it takes the gun back
    // (InRetake). On kTaken the caller sets gunInOff from the gun as it's drawn.
    inline CarryStep StepCarry(Carry& a_c, bool a_enabled, bool a_both, bool a_gunGrip, bool a_inRetake, float a_dt, float a_seconds)
    {
        const bool pressed = a_gunGrip && !a_c.gripWas;
        a_c.gripWas = a_gunGrip;
        if (!a_c.on) {
            a_c.back = std::min(1.0f, a_c.back + (a_seconds > 1e-4f ? std::max(a_dt, 0.0f) / a_seconds : 1.0f));
            if (a_enabled && a_both && pressed) {
                a_c.on = true;
                return CarryStep::kTaken;
            }
            return CarryStep::kNone;
        }
        if (!a_enabled || !a_both) {
            a_c.on = false;
            a_c.back = 0;
            return CarryStep::kLetGo;
        }
        if (pressed && a_inRetake) {
            a_c.on = false;
            a_c.back = 0;
            return CarryStep::kRetaken;
        }
        return CarryStep::kHeld;
    }

    // Whether a palm is where it takes the gun back: within a_reach of the gun's grip along the gun's own x, either side, and within a_radius
    // of that line. ROCK's two cylinders from the grip, one each side. a_gripOnGun is the grip in the gun's axes.
    inline bool InRetake(const Xform& a_gun, const Vec3& a_gripOnGun, const Vec3& a_palm, float a_reach, float a_radius)
    {
        const Vec3 x = Normalized(math::Column(a_gun.r, 0));
        const Vec3 to = Sub(a_palm, Apply(a_gun, a_gripOnGun));
        const float along = Dot(to, x);
        return std::fabs(along) <= a_reach && Length(Sub(to, Scale(x, along))) <= a_radius;
    }

    // The gun as it's drawn: carried by the other controller, or on its way back from it to a_held, as two hands or one hold it.
    inline Xform CarriedGun(const Xform& a_held, const Xform& a_offController, const Carry& a_c)
    {
        if (a_c.on) return Compose(a_offController, a_c.gunInOff);
        if (a_c.back >= 1) return a_held;
        const float t = std::max(a_c.back, 0.0f);
        return Blend(Compose(a_offController, a_c.gunInOff), a_held, t * t * (3 - 2 * t));
    }

    // [Reload] bHammerThumbStroke: a finger's three joints (a_joints, world places, base first) turned so its tip comes to a_goal, by
    // cyclic coordinate descent: each pass turns the last joint, then the one before, then the base, each the least turn that points the
    // tip from it at the goal, no more than a_maxDegrees a turn. Returns each joint's world turn, about the joint, as it applies to that
    // joint's bone (a joint's turn carries those after it); a_tip ends where the tip went. A goal past the straight finger's reach leaves
    // it pointed at the goal.
    inline std::array<Mat3, 3> ReachTurns(std::array<Vec3, 3> a_joints, Vec3& a_tip, const Vec3& a_goal, int a_passes, float a_maxDegrees)
    {
        std::array<Mat3, 3> turn{};
        const float most = a_maxDegrees * math::kPi / 180.0f;
        for (int pass = 0; pass < a_passes; ++pass) {
            for (int i = 2; i >= 0; --i) {
                const Vec3 from = math::Sub(a_tip, a_joints[i]), to = math::Sub(a_goal, a_joints[i]);
                if (math::Length(from) < 1e-6f || math::Length(to) < 1e-6f) continue;
                Mat3 r = math::TurnFromTo(from, to);
                const math::Quat q = math::QuatOf(r);
                const float angle = 2 * std::acos(std::clamp(std::fabs(q.w), 0.0f, 1.0f));
                if (angle > most && angle > 1e-6f) r = math::MatOf(math::Slerp(math::Quat{}, q, most / angle));
                for (int k = i + 1; k < 3; ++k) a_joints[k] = math::Add(a_joints[i], math::Mul(r, math::Sub(a_joints[k], a_joints[i])));
                a_tip = math::Add(a_joints[i], math::Mul(r, math::Sub(a_tip, a_joints[i])));
                for (int k = i; k < 3; ++k) turn[k] = math::Mul(r, turn[k]);
            }
        }
        return turn;
    }
}
