#pragma once
// the keys' format: tools/magpose/README.md, "The keys, for NGVR"
#include "SideLogic.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::hands
{
    // fingers thumb to little finger, base to tip; 0 is HandPoseData.h's open hand, 1 its fist
    struct HeldPose
    {
        bool                  hasHold = false;
        Grip                  hold;
        bool                  hasFingers = false;
        std::array<float, 15> fingers{};
    };

    // index 0 is the left hand (sMagazine keys), 1 the right (sMagazineRight keys); the same for a round
    struct HoldSet
    {
        HeldPose side[2];
        bool     Any() const { return side[0].hasHold || side[0].hasFingers || side[1].hasHold || side[1].hasFingers; }
    };

    // plain sMagazine and sRound aren't here: LoadGrips reads them itself; mods keyed by plugin|id in lower case
    struct WeaponHolds
    {
        HoldSet                        magazine, round;
        std::map<std::string, HoldSet> magazineByMod;
    };

    inline bool FingersFromText(std::string_view a_text, std::array<float, 15>& a_out)
    {
        std::array<float, 15> f{};
        std::size_t n = 0;
        while (true) {
            const auto comma = a_text.find(',');
            const std::string part(config::trim(a_text.substr(0, comma)));
            if (n >= f.size() || part.empty()) return false;
            char* end = nullptr;
            const float v = std::strtof(part.c_str(), &end);
            if (!end || *end != '\0') return false;
            f[n++] = std::clamp(v, 0.0f, 1.0f);
            if (comma == std::string_view::npos) break;
            a_text.remove_prefix(comma + 1);
        }
        if (n != f.size()) return false;
        a_out = f;
        return true;
    }

    // reads a line as config::Values does: key lower-cased, comment left out
    inline bool SplitKeptLine(std::string_view a_line, std::string& a_key, std::string& a_value)
    {
        const std::string_view content = config::trim(a_line.substr(0, config::CommentStart(a_line)));
        const auto eq = content.find('=');
        if (eq == std::string_view::npos) return false;
        a_key = config::lower(config::trim(content.substr(0, eq)));
        a_value = std::string(config::trim(content.substr(eq + 1)));
        return true;
    }

    // a key that doesn't read is left out, so its fallback stands
    inline WeaponHolds HoldsFromLines(const std::vector<std::string>& a_lines)
    {
        WeaponHolds out;
        for (const auto& line : a_lines) {
            std::string key, value;
            if (!SplitKeptLine(line, key, value)) continue;
            // the key's name, then its mod: "smagazinefingersright.fallout4.esm|18896f"
            const auto dot = key.find('.');
            const std::string name = key.substr(0, dot);
            const std::string mod = dot == std::string::npos ? std::string{} : key.substr(dot + 1);
            const bool round = name.starts_with("sround");
            const std::string_view rest = std::string_view{ name }.substr(round ? 6 : name.starts_with("smagazine") ? 9 : 0);
            if (!round && !name.starts_with("smagazine")) continue;
            if (round && !mod.empty()) continue;   // rounds have no per-mod keys
            HoldSet* set = round ? &out.round : mod.empty() ? &out.magazine : &out.magazineByMod[mod];
            if (rest.empty() && !mod.empty()) {
                if (GripFromText(value, set->side[0].hold)) set->side[0].hasHold = true;
            } else if (rest == "right") {
                if (GripFromText(value, set->side[1].hold)) set->side[1].hasHold = true;
            } else if (rest == "fingers") {
                if (FingersFromText(value, set->side[0].fingers)) set->side[0].hasFingers = true;
            } else if (rest == "fingersright") {
                if (FingersFromText(value, set->side[1].fingers)) set->side[1].hasFingers = true;
            }
        }
        // a mod with nothing that read isn't a set, so the gun's keys stand for it
        for (auto it = out.magazineByMod.begin(); it != out.magazineByMod.end();) it = it->second.Any() ? std::next(it) : out.magazineByMod.erase(it);
        return out;
    }

    inline const HoldSet& MagazineSetFor(const WeaponHolds& a_holds, const std::vector<std::string>& a_fittedMods, std::string& a_modOut)
    {
        for (const auto& mod : a_fittedMods)
            if (const auto it = a_holds.magazineByMod.find(mod); it != a_holds.magazineByMod.end()) {
                a_modOut = mod;
                return it->second;
            }
        a_modOut.clear();
        return a_holds.magazine;
    }

    enum class HoldFrom { kNone, kLeft, kLeftMirrored, kRight };
    struct ShownHold
    {
        HoldFrom from = HoldFrom::kNone;
        Grip     grip;   // in a_side's controller's axes; none is the zero Grip, as no hold has always been
    };
    inline ShownHold HoldFor(const HoldSet& a_set, int a_side)
    {
        if (a_side == 1 && a_set.side[1].hasHold) return { HoldFrom::kRight, a_set.side[1].hold };
        if (!a_set.side[0].hasHold) return {};
        if (a_side == 1) return { HoldFrom::kLeftMirrored, MirrorGrip(a_set.side[0].hold) };
        return { HoldFrom::kLeft, a_set.side[0].hold };
    }

    // mirrored back to the left's hold when the right has none, as a hold saved left-handed has always been
    inline void PutShownHold(HoldSet& a_set, int a_side, const Grip& a_grip)
    {
        if (a_side == 1 && a_set.side[1].hasHold) { a_set.side[1].hold = a_grip; return; }
        a_set.side[0].hold = a_side == 1 ? MirrorGrip(a_grip) : a_grip;
        a_set.side[0].hasHold = true;
    }

    // unmirrored, so left-handed with no right hold the sticks act mirrored, as the gun's grip does
    inline const Grip& StoredHold(const HoldSet& a_set, int a_side)
    {
        return a_side == 1 && a_set.side[1].hasHold ? a_set.side[1].hold : a_set.side[0].hold;
    }
    inline void SetStoredHold(HoldSet& a_set, int a_side, const Grip& a_grip)
    {
        if (a_side == 1 && a_set.side[1].hasHold) { a_set.side[1].hold = a_grip; return; }
        a_set.side[0].hold = a_grip;
        a_set.side[0].hasHold = true;
    }

    inline std::string ShownHoldKey(const HoldSet& a_set, int a_side, bool a_round, std::string_view a_mod)
    {
        std::string key = a_round ? "sRound" : "sMagazine";
        if (a_side == 1 && a_set.side[1].hasHold) key += "Right";
        if (!a_mod.empty()) key.append(".").append(a_mod);
        return key;
    }

    // the left's curls serve the right as they are: curls don't mirror
    inline const std::array<float, 15>* FingersFor(const HoldSet& a_set, int a_side)
    {
        if (a_set.side[a_side].hasFingers) return &a_set.side[a_side].fingers;
        if (a_set.side[0].hasFingers) return &a_set.side[0].fingers;
        return nullptr;
    }

    inline float JointCurl(const std::array<float, 15>& a_fingers, int a_finger, int a_joint) { return a_fingers[a_finger * 3 + a_joint]; }

    inline std::string FingersKey(const HoldSet& a_set, int a_side, bool a_round, std::string_view a_mod)
    {
        std::string key = a_round ? "sRoundFingers" : "sMagazineFingers";
        if (a_side == 1 && a_set.side[1].hasFingers) key += "Right";
        if (!a_mod.empty()) key.append(".").append(a_mod);
        return key;
    }

    // [Grab] bSavedHolds: a thing picked up has a hold of its own, made by the adjust mode and kept in NGVR-Holds.ini, one section per
    // base form (plugin|id, WeaponKey's form): sHold the left hand's, sHoldRight the right's, Grips in that hand's controller's axes as a
    // magazine's are, for the body's origin; sName what it's called. The right hand without its own takes the left's mirrored (HoldFor).
    // ROCK's saved grab offsets (GPL-3.0-only) are the idea; none of its code.
    inline std::map<std::string, HoldSet> ObjectHoldsFromText(std::string_view a_text, std::map<std::string, std::string>& a_names)
    {
        config::Values values;
        values.parse(a_text);
        std::map<std::string, HoldSet> out;
        for (const auto& [key, value] : values.entries) {
            const auto dot = key.rfind('.');   // the section has dots of its own: "fallout4.esm|0deded.shold"
            if (dot == std::string::npos) continue;
            const std::string section = key.substr(0, dot), name = key.substr(dot + 1);
            Grip g;
            if (name == "shold" && GripFromText(value, g)) out[section].side[0] = { true, g };
            else if (name == "sholdright" && GripFromText(value, g)) out[section].side[1] = { true, g };
            else if (name == "sname" && !value.empty()) a_names[section] = value;
        }
        for (auto it = out.begin(); it != out.end();) it = it->second.Any() ? std::next(it) : out.erase(it);
        return out;
    }

    inline std::string ObjectHoldsText(const std::map<std::string, HoldSet>& a_holds, const std::map<std::string, std::string>& a_names)
    {
        std::string out = "; NGVR's holds for things picked up ([Grab] bSavedHolds), one section per base form: plugin|id. Made by the adjust mode\r\n"
                          "; (both sticks held in) with the thing in the hand. sHold is the left hand's, sHoldRight the right's: pitch,yaw,roll degrees,\r\n"
                          "; then right,up,back metres, in that hand's controller's axes, for the thing's origin. Without sHoldRight the right hand\r\n"
                          "; takes sHold mirrored. Delete a section to go back to holding things where they're taken.\r\n";
        for (const auto& [key, set] : a_holds) {
            if (!set.side[0].hasHold && !set.side[1].hasHold) continue;
            out += "[" + key + "]\r\n";
            if (const auto name = a_names.find(key); name != a_names.end()) out += "sName=" + name->second + "\r\n";
            if (set.side[0].hasHold) out += "sHold=" + GripText(set.side[0].hold) + "\r\n";
            if (set.side[1].hasHold) out += "sHoldRight=" + GripText(set.side[1].hold) + "\r\n";
        }
        return out;
    }

    inline bool SetKeptLine(std::vector<std::string>& a_lines, std::string_view a_key, const std::string& a_value, bool a_append)
    {
        const std::string want = config::lower(a_key);
        for (auto& line : a_lines) {
            std::string key, value;
            if (!SplitKeptLine(line, key, value) || key != want) continue;
            const std::string_view content = config::trim(std::string_view{ line }.substr(0, config::CommentStart(line)));
            line = std::string(config::trim(content.substr(0, content.find('=')))) + "=" + a_value;
            return true;
        }
        if (!a_append) return false;
        a_lines.push_back(std::string(a_key) + "=" + a_value);
        return true;
    }
}
