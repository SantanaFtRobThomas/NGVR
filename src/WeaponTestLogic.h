#pragma once
// WeaponTestLogic.h - [WeaponTest]'s pure parts: key names, the catalog's options and labels, the queue and results files (JSON),
// what's next in the queue, and the status lines. WeaponTest.cpp has the game's side; tests/WeaponTestTests.cpp checks these.
#include "McmLogic.h"   // mcm::Json, mcm::ParseJson

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::weapontest::logic
{
    // ---- Keys --------------------------------------------------------------------------------------------------------------------

    // A key's Windows virtual-key code by its name, as the INI gives it: Insert, Home, PageUp, PageDown, Delete, End, F1 to F24, A to
    // Z, 0 to 9, Numpad0 to Numpad9, or a number (decimal, or hex with 0x). 0 for a name it doesn't know.
    inline int VirtualKeyOf(std::string_view a_name)
    {
        std::string n;
        for (const char c : a_name)
            if (!std::isspace(static_cast<unsigned char>(c))) n += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (n.empty()) return 0;
        struct Named { const char* name; int vk; };
        static constexpr Named kNamed[]{
            { "insert", 0x2D }, { "ins", 0x2D }, { "delete", 0x2E }, { "del", 0x2E }, { "home", 0x24 }, { "end", 0x23 },
            { "pageup", 0x21 }, { "pgup", 0x21 }, { "prior", 0x21 }, { "pagedown", 0x22 }, { "pgdn", 0x22 }, { "next", 0x22 },
            { "pause", 0x13 }, { "scrolllock", 0x91 }, { "backspace", 0x08 }, { "tab", 0x09 }, { "enter", 0x0D }, { "space", 0x20 },
            { "up", 0x26 }, { "down", 0x28 }, { "left", 0x25 }, { "right", 0x27 }, { "minus", 0xBD }, { "equals", 0xBB },
            { "leftbracket", 0xDB }, { "rightbracket", 0xDD }, { "semicolon", 0xBA }, { "apostrophe", 0xDE }, { "comma", 0xBC },
            { "period", 0xBE }, { "slash", 0xBF }, { "backslash", 0xDC }, { "grave", 0xC0 },
            { "numpadmultiply", 0x6A }, { "numpadadd", 0x6B }, { "numpadsubtract", 0x6D }, { "numpaddecimal", 0x6E }, { "numpaddivide", 0x6F },
        };
        for (const auto& k : kNamed)
            if (n == k.name) return k.vk;
        if (n.size() == 1 && n[0] >= 'a' && n[0] <= 'z') return 'A' + (n[0] - 'a');
        if (n.size() == 1 && n[0] >= '0' && n[0] <= '9') return n[0];
        const auto number = [](std::string_view a_digits, int a_base) -> int {
            if (a_digits.empty()) return 0;
            int v = 0;
            for (const char c : a_digits) {
                int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 99;
                if (d >= a_base) return 0;
                v = v * a_base + d;
                if (v > 0xFF) return 0;
            }
            return v;
        };
        if (n.size() >= 2 && n[0] == 'f') {
            const int f = number(std::string_view(n).substr(1), 10);
            if (f >= 1 && f <= 24) return 0x70 + f - 1;
        }
        if (n.starts_with("numpad") && n.size() == 7 && n[6] >= '0' && n[6] <= '9') return 0x60 + (n[6] - '0');
        if (n.starts_with("0x")) return number(std::string_view(n).substr(2), 16);
        return number(n, 10);
    }

    // The game's own keys a weapon-test key mustn't be: F5 quicksave, F9 quickload. True for a key that's safe to take.
    inline bool KeyAllowed(int a_vk) { return a_vk != 0 && a_vk != 0x74 && a_vk != 0x78; }

    // A press: down now and not before. a_was holds the last reading.
    inline bool PressEdge(bool a_down, bool& a_was)
    {
        const bool edge = a_down && !a_was;
        a_was = a_down;
        return edge;
    }

    // ---- The catalog -------------------------------------------------------------------------------------------------------------

    // A part for one slot (a scope, a magazine): its form as the INIs name forms (plugin|id), its name in the game and its editor ID.
    // An empty key is "none": the slot is left as the stock gun has it, or the gun has no such slot.
    struct Option
    {
        std::string   key, name, edid;
        std::uint32_t form = 0;
    };

    struct Gun
    {
        std::string         key, name, edid;
        std::string         kind = "gun";        // gun, melee or explosive (a grenade or a mine)
        std::uint32_t       form = 0;
        std::vector<Option> scopes, magazines;   // the stock part first; one "none" when the gun has no such slot
        std::vector<std::string> stock;          // the default template's mods, plugin|id
    };

    inline std::size_t Combinations(const Gun& a_gun)
    {
        return std::max<std::size_t>(a_gun.scopes.size(), 1) * std::max<std::size_t>(a_gun.magazines.size(), 1);
    }

    // An option's label: its name, with its editor ID (or, as the game keeps few editor IDs, its key) when another option of the same
    // slot has that name too; the editor ID or key when it has no name.
    inline std::string Label(const Option& a_option, const std::vector<Option>& a_all)
    {
        if (a_option.key.empty()) return "none";
        const std::string& id = a_option.edid.empty() ? a_option.key : a_option.edid;
        if (a_option.name.empty()) return id;
        const auto same = std::count_if(a_all.begin(), a_all.end(), [&](const Option& o) { return o.name == a_option.name; });
        if (same > 1) return a_option.name + " (" + id + ")";
        return a_option.name;
    }

    // The index of the option with a_key in a_all, or -1.
    inline int IndexOf(const std::vector<Option>& a_all, std::string_view a_key)
    {
        for (std::size_t i = 0; i < a_all.size(); ++i)
            if (a_all[i].key == a_key) return static_cast<int>(i);
        return -1;
    }

    // The next index round a_count, from a_at.
    inline int Next(int a_at, std::size_t a_count) { return a_count == 0 ? 0 : static_cast<int>((static_cast<std::size_t>(std::max(a_at, -1) + 1)) % a_count); }

    // ---- JSON out ----------------------------------------------------------------------------------------------------------------

    inline std::string Escape(std::string_view a_text)
    {
        std::string out;
        out.reserve(a_text.size() + 2);
        for (const char c : a_text) {
            switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(c));
                    out += buf;
                } else {
                    out += c;
                }
            }
        }
        return out;
    }

    inline std::string Quoted(std::string_view a_text) { return "\"" + Escape(a_text) + "\""; }

    inline std::string OptionJson(const Option& a_option)
    {
        return "{\"key\": " + Quoted(a_option.key) + ", \"name\": " + Quoted(a_option.name) + ", \"edid\": " + Quoted(a_option.edid) + "}";
    }

    // The catalog file: every gun, its stock mods, scopes and magazines, one gun to a block.
    inline std::string CatalogJson(const std::vector<Gun>& a_guns, std::string_view a_made, std::string_view a_scopeSlot, std::string_view a_magazineSlot)
    {
        std::size_t combos = 0;
        for (const auto& g : a_guns) combos += Combinations(g);
        std::string out = "{\n  \"made\": " + Quoted(a_made) + ",\n  \"scopeSlot\": " + Quoted(a_scopeSlot) + ",\n  \"magazineSlot\": " +
                          Quoted(a_magazineSlot) + ",\n  \"guns\": " + std::to_string(a_guns.size()) + ",\n  \"combinations\": " +
                          std::to_string(combos) + ",\n  \"weapons\": [";
        for (std::size_t i = 0; i < a_guns.size(); ++i) {
            const auto& g = a_guns[i];
            out += i ? ",\n    {" : "\n    {";
            out += "\"key\": " + Quoted(g.key) + ", \"name\": " + Quoted(g.name) + ", \"edid\": " + Quoted(g.edid) + ", \"kind\": " + Quoted(g.kind) + ", \"combinations\": " +
                   std::to_string(Combinations(g)) + ",\n     \"stock\": [";
            for (std::size_t k = 0; k < g.stock.size(); ++k) out += (k ? ", " : "") + Quoted(g.stock[k]);
            out += "],\n     \"scopes\": [";
            for (std::size_t k = 0; k < g.scopes.size(); ++k) out += (k ? ",\n       " : "\n       ") + OptionJson(g.scopes[k]);
            out += "],\n     \"magazines\": [";
            for (std::size_t k = 0; k < g.magazines.size(); ++k) out += (k ? ",\n       " : "\n       ") + OptionJson(g.magazines[k]);
            out += "]}";
        }
        out += "\n  ]\n}\n";
        return out;
    }

    // ---- Results -----------------------------------------------------------------------------------------------------------------

    // One verdict. mods: the equipped copy's mods as read back from the game; capacity: its magazine as the game has it (-1 unknown);
    // asked: the queued config's other mods (Queued::mods), written only when it had some.
    struct Result
    {
        std::string              id, time, build, queue, weapon, weaponName, scope, scopeName, magazine, magazineName, verdict, note;
        std::vector<std::string> mods, asked;
        int                      capacity = -1;
        bool                     matched = true;   // the read-back had the scope, magazine and other mods asked for
    };

    inline std::string KeysJson(const std::vector<std::string>& a_keys)
    {
        std::string out = "[";
        for (std::size_t k = 0; k < a_keys.size(); ++k) out += (k ? ", " : "") + Quoted(a_keys[k]);
        return out + "]";
    }

    inline std::string ResultJson(const Result& a_r)
    {
        return "  {\"id\": " + Quoted(a_r.id) + ", \"time\": " + Quoted(a_r.time) + ", \"build\": " + Quoted(a_r.build) + ", \"queue\": " +
               Quoted(a_r.queue) + ",\n   \"weapon\": " + Quoted(a_r.weapon) + ", \"weaponName\": " + Quoted(a_r.weaponName) + ",\n   \"scope\": " +
               Quoted(a_r.scope) + ", \"scopeName\": " + Quoted(a_r.scopeName) + ",\n   \"magazine\": " + Quoted(a_r.magazine) +
               ", \"magazineName\": " + Quoted(a_r.magazineName) + ",\n   \"verdict\": " + Quoted(a_r.verdict) + ", \"note\": " + Quoted(a_r.note) +
               ",\n   \"capacity\": " + std::to_string(a_r.capacity) + ", \"matched\": " + (a_r.matched ? "true" : "false") + ", \"mods\": " +
               KeysJson(a_r.mods) + (a_r.asked.empty() ? std::string() : ",\n   \"asked\": " + KeysJson(a_r.asked)) + "}";
    }

    inline std::string ResultsJson(const std::vector<Result>& a_all)
    {
        std::string out = "[";
        for (std::size_t i = 0; i < a_all.size(); ++i) out += (i ? ",\n" : "\n") + ResultJson(a_all[i]);
        out += a_all.empty() ? "]\n" : "\n]\n";
        return out;
    }

    // The results file read back. Entries it can't read are counted in a_skipped and left out (the file is only ever written whole).
    inline std::vector<Result> ParseResults(std::string_view a_text, std::string& a_why, int& a_skipped)
    {
        std::vector<Result> out;
        a_skipped = 0;
        if (a_text.find_first_not_of(" \t\r\n") == std::string_view::npos) return out;
        const auto json = mcm::ParseJson(a_text, a_why);
        if (!json) return out;
        if (json->kind != mcm::Json::Kind::Array) {
            a_why = "the results file isn't a list";
            return out;
        }
        for (const auto& e : json->items) {
            if (e.kind != mcm::Json::Kind::Object || e.text("id").empty()) {
                ++a_skipped;
                continue;
            }
            Result r;
            r.id = e.text("id");
            r.time = e.text("time");
            r.build = e.text("build");
            r.queue = e.text("queue");
            r.weapon = e.text("weapon");
            r.weaponName = e.text("weaponName");
            r.scope = e.text("scope");
            r.scopeName = e.text("scopeName");
            r.magazine = e.text("magazine");
            r.magazineName = e.text("magazineName");
            r.verdict = e.text("verdict");
            r.note = e.text("note");
            r.capacity = static_cast<int>(e.number("capacity").value_or(-1));
            const auto* matched = e.get("matched");
            r.matched = !matched || matched->kind != mcm::Json::Kind::Bool || matched->b;
            for (auto [name, list] : { std::pair{ "mods", &r.mods }, std::pair{ "asked", &r.asked } })
                if (const auto* a = e.get(name); a && a->kind == mcm::Json::Kind::Array)
                    for (const auto& m : a->items)
                        if (m.kind == mcm::Json::Kind::String) list->push_back(m.s);
            out.push_back(std::move(r));
        }
        return out;
    }

    // The results file as another wrote it (the desktop tool with the game shut, or a hand) since the game last read or wrote it, put
    // together with the game's: the file's entries in its order, the game's own in place of any with the same id (a note the NOK window
    // gave since), then the game's that aren't in it. a_added: how many of the file's the game didn't have.
    inline std::vector<Result> MergeResults(const std::vector<Result>& a_mine, const std::vector<Result>& a_file, int& a_added)
    {
        std::vector<Result> out;
        std::set<std::string> fileIds;
        a_added = 0;
        for (const auto& f : a_file) {
            if (!fileIds.insert(f.id).second) continue;
            const auto mine = std::ranges::find_if(a_mine, [&](const Result& a_r) { return a_r.id == f.id; });
            if (mine == a_mine.end()) ++a_added;
            out.push_back(mine == a_mine.end() ? f : *mine);
        }
        for (const auto& m : a_mine)
            if (!fileIds.contains(m.id)) out.push_back(m);
        return out;
    }

    // ---- The queue ---------------------------------------------------------------------------------------------------------------

    // A form's key as NGVR writes it (HandLogic.h WeaponKey): the plugin in lower case, then | and the id within it as six hex digits.
    // A key written by hand may differ in case, leading zeros or a 0x. Returned as given when it isn't a key.
    inline std::string NormalKey(std::string_view a_key)
    {
        const auto trim = [](std::string_view a_s) {
            while (!a_s.empty() && std::isspace(static_cast<unsigned char>(a_s.front()))) a_s.remove_prefix(1);
            while (!a_s.empty() && std::isspace(static_cast<unsigned char>(a_s.back()))) a_s.remove_suffix(1);
            return a_s;
        };
        const auto bar = a_key.rfind('|');
        if (bar == std::string_view::npos) return std::string(trim(a_key));
        const std::string_view plugin = trim(a_key.substr(0, bar));
        std::string_view id = trim(a_key.substr(bar + 1));
        if (id.size() > 2 && id[0] == '0' && (id[1] == 'x' || id[1] == 'X')) id.remove_prefix(2);
        if (plugin.empty() || id.empty() || id.size() > 8) return std::string(trim(a_key));
        std::uint32_t v = 0;
        for (const char c : id) {
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return std::string(trim(a_key));
            v = v * 16 + static_cast<std::uint32_t>(d);
        }
        std::string out;
        for (const char c : plugin) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        char buf[16];
        std::snprintf(buf, sizeof(buf), "|%06x", v);
        return out + buf;
    }

    // A config to test, written by hand (or by Claude, or the desktop tool) into the queue file: {"configs": [{"id", "weapon", "scope",
    // "magazine", "mods", "why"}]} or a bare list of them, the forms' keys made as NGVR's (NormalKey). An empty or missing scope or
    // magazine is the stock part. mods: other weapon mods, each put on its own attach point in place of the stock part there (a muzzle,
    // a barrel, a stock); none left out, the stock gun's. Done once a result has its id.
    struct Queued
    {
        std::string id, weapon, scope, magazine, why;
        std::vector<std::string> mods;
        std::vector<std::string> give;   // things given with it, as the Charge Detonator with a charge
    };

    // The queue file read. Entries without an id or a weapon, and ids seen before, are named in a_problems and left out.
    inline std::vector<Queued> ParseQueue(std::string_view a_text, std::string& a_why, std::vector<std::string>& a_problems)
    {
        std::vector<Queued> out;
        if (a_text.find_first_not_of(" \t\r\n") == std::string_view::npos) return out;
        const auto json = mcm::ParseJson(a_text, a_why);
        if (!json) return out;
        const mcm::Json* list = json->kind == mcm::Json::Kind::Array ? &*json : json->get("configs");
        if (!list || list->kind != mcm::Json::Kind::Array) {
            a_why = "the queue file has no \"configs\" list";
            return out;
        }
        std::set<std::string> ids;
        int n = 0;
        for (const auto& e : list->items) {
            ++n;
            if (e.kind != mcm::Json::Kind::Object) {
                a_problems.push_back("entry " + std::to_string(n) + " isn't an object");
                continue;
            }
            Queued q{ e.text("id"), NormalKey(e.text("weapon")), NormalKey(e.text("scope")), NormalKey(e.text("magazine")), e.text("why"), {}, {} };
            for (auto [name, keys] : { std::pair{ "mods", &q.mods }, std::pair{ "give", &q.give } })
                if (const auto* given = e.get(name); given && given->kind == mcm::Json::Kind::Array)
                    for (const auto& m : given->items) {
                        const auto key = m.kind == mcm::Json::Kind::String ? NormalKey(m.s) : std::string();
                        if (!key.empty() && std::ranges::find(*keys, key) == keys->end()) keys->push_back(key);
                    }
            if (q.id.empty() || q.weapon.empty()) {
                a_problems.push_back("entry " + std::to_string(n) + " has no " + (q.id.empty() ? "id" : "weapon"));
                continue;
            }
            if (!ids.insert(q.id).second) {
                a_problems.push_back("entry " + std::to_string(n) + " repeats the id " + q.id);
                continue;
            }
            out.push_back(std::move(q));
        }
        return out;
    }

    // The queue's ids that have a result.
    inline std::set<std::string> DoneIds(const std::vector<Result>& a_results)
    {
        std::set<std::string> done;
        for (const auto& r : a_results)
            if (!r.queue.empty()) done.insert(r.queue);
        return done;
    }

    // Whether a config already has a verdict, so the next-gun key ([WeaponTest] sNextMarksOk) leaves it be. A queued one (a_queue its
    // id) has one when a result carries that id, as DoneIds counts it done; any other when a result has its gun, scope and magazine.
    // A queue asks again on purpose about builds judged before: matched by parts, the key OK'd none of the 11 such configs in the
    // user's play test of 2026-11-23 and the queue came round to them again.
    inline bool HasVerdict(const std::vector<Result>& a_results, std::string_view a_weapon, std::string_view a_scope, std::string_view a_magazine,
        std::string_view a_queue)
    {
        return std::ranges::any_of(a_results, [&](const Result& a_r) {
            return a_queue.empty() ? a_r.weapon == a_weapon && a_r.scope == a_scope && a_r.magazine == a_magazine : a_r.queue == a_queue;
        });
    }

    // The first entry not done after a_after (its id; empty: from the start), wrapping round to the ones before it. -1 when all are done.
    inline int NextPending(const std::vector<Queued>& a_queue, const std::set<std::string>& a_done, std::string_view a_after)
    {
        const int n = static_cast<int>(a_queue.size());
        int start = 0;
        for (int i = 0; i < n && !a_after.empty(); ++i)
            if (a_queue[i].id == a_after) { start = i + 1; break; }
        for (int k = 0; k < n; ++k) {
            const int i = (start + k) % n;
            if (!a_done.contains(a_queue[i].id)) return i;
        }
        return -1;
    }

    // [WeaponTest] bResume: where the next-gun key starts in a new session once the queue's done. After the gun of the last verdict given
    // by name (not from the queue; the file keeps them in the order given), the first gun with no verdict on any config, wrapping round.
    // -1 when there's no verdict by name or every gun has one. The place was kept only in memory: on 2026-11-27 the key built the Acid
    // Soaker, the gun after the 10mm in hand, when the user's last verdict by name was the Junk Jet's, 28 of 57.
    inline int ResumeGun(const std::vector<Gun>& a_guns, const std::vector<Result>& a_results)
    {
        const int n = static_cast<int>(a_guns.size());
        int last = -1;
        for (auto r = a_results.rbegin(); r != a_results.rend() && last < 0; ++r)
            for (int i = 0; i < n && r->queue.empty(); ++i)
                if (a_guns[i].key == r->weapon) { last = i; break; }
        if (last < 0) return -1;
        for (int k = 1; k < n; ++k) {
            const int i = (last + k) % n;
            if (a_guns[i].kind == "gun" && std::ranges::none_of(a_results, [&](const Result& a_r) { return a_r.weapon == a_guns[i].key; })) return i;
        }
        return -1;
    }

    // The weapon key's walk by name: the next gun after a_at, past the melee weapons and explosives (the desktop tool puts those in
    // hand; the user's play test of 29 November, 8, asked for them there). a_at itself if nothing else is a gun.
    inline int NextGunByName(const std::vector<Gun>& a_guns, int a_at)
    {
        const int n = static_cast<int>(a_guns.size());
        for (int k = 1; k <= n; ++k) {
            const int i = ((a_at < 0 ? -1 : a_at) + k + n) % n;
            if (a_guns[i].kind == "gun") return i;
        }
        return a_at < 0 ? 0 : a_at;
    }

    inline int PendingCount(const std::vector<Queued>& a_queue, const std::set<std::string>& a_done)
    {
        return static_cast<int>(std::count_if(a_queue.begin(), a_queue.end(), [&](const Queued& q) { return !a_done.contains(q.id); }));
    }

    // ---- What the panel says -----------------------------------------------------------------------------------------------------

    struct Shown
    {
        std::string gunName;
        int         gunAt = 0, guns = 0;             // 1-based
        std::string scope, magazine;                 // labels
        int         scopeAt = 0, scopes = 0, magazineAt = 0, magazines = 0;
        std::string also;                            // the queued config's other mods, by name
        std::string queueId, queueWhy;               // the queue entry it came from, if it did
        int         pending = 0;                     // queue entries not done
        std::string read;                            // what the game's copy has, when it differs: "build differs: ..." ; empty when it matches
        std::string last;                            // the last verdict, "OK" or "NOK: note"
        std::string keys;                            // the keys' line
        std::string busy;                            // why a key did nothing, for a while
    };

    inline std::vector<std::string> StatusLines(const Shown& a_s)
    {
        std::vector<std::string> out;
        out.push_back("Weapon test " + std::to_string(a_s.gunAt) + "/" + std::to_string(a_s.guns) + ": " + a_s.gunName);
        out.push_back("Scope " + std::to_string(a_s.scopeAt) + "/" + std::to_string(a_s.scopes) + ": " + a_s.scope);
        out.push_back("Magazine " + std::to_string(a_s.magazineAt) + "/" + std::to_string(a_s.magazines) + ": " + a_s.magazine);
        if (!a_s.also.empty()) out.push_back("Also: " + a_s.also);
        if (!a_s.queueId.empty()) out.push_back("Queue " + a_s.queueId + (a_s.queueWhy.empty() ? std::string() : ": " + a_s.queueWhy));
        if (a_s.pending > 0) out.push_back(std::to_string(a_s.pending) + " queued to test");
        if (!a_s.read.empty()) out.push_back(a_s.read);
        if (!a_s.busy.empty()) out.push_back(a_s.busy);
        if (!a_s.last.empty()) out.push_back("Last: " + a_s.last);
        if (!a_s.keys.empty()) out.push_back(a_s.keys);
        return out;
    }

    // ---- The desktop tool ([WeaponTest] bDesktop): tools/wtdesk writes command.json, the game writes status.json -------------------

    // What the tool asks: the command file, written whole, {"ping": ms, "serial": ms, "do": verb, "id", "weapon", "verdict", "note",
    // "ammo"}.
    // Times are the tool's clock in ms since 1970. ping: when it last said it's there (it writes the file again every 2 s); serial: when
    // it asked what "do" says, kept by the pings after, so each command is done once. The verbs: build (the queue's config "id", the
    // gun's ammo topped up to "ammo"), next (the queue's next config not judged), verdict ("OK" or "NOK" with a "note", on the config
    // "id" and gun "weapon", which must be what's in hand: an empty id for a gun the keys put there), ammo (that many rounds of the
    // held gun's ammo, or of "ammoForm", plugin|id, one of the kinds the status offers), again (the config in hand built again), close
    // (the panel put away, as [WeaponTest] sKeyClose).
    struct Command
    {
        double      ping = 0, serial = 0;
        std::string verb, id, weapon, verdict, note;
        std::string ammoForm;    // ammo: the kind to give, plugin|id; empty, the held gun's own
        int         ammo = -1;   // -1: the INI's (iAmmo for build, iAmmoKey for ammo)
        int         count = -1;  // an explosive's stack for build, next and again, 1 to 100; -1: 10
    };

    inline std::optional<Command> ParseCommand(std::string_view a_text, std::string& a_why)
    {
        const auto json = mcm::ParseJson(a_text, a_why);
        if (!json) return std::nullopt;
        if (json->kind != mcm::Json::Kind::Object) {
            a_why = "the command file isn't an object";
            return std::nullopt;
        }
        Command c;
        c.ping = json->number("ping").value_or(0);
        c.serial = json->number("serial").value_or(0);
        c.verb = json->text("do");
        c.id = json->text("id");
        c.weapon = NormalKey(json->text("weapon"));
        c.verdict = json->text("verdict");
        c.note = json->text("note");
        c.ammoForm = NormalKey(json->text("ammoForm"));
        if (const auto n = json->number("ammo"); n && *n >= 0 && *n <= 100000) c.ammo = static_cast<int>(*n);
        if (const auto n = json->number("count"); n && *n >= 1 && *n <= 100) c.count = static_cast<int>(*n);
        return c;
    }

    // A command to do: asked once the game had started (one left from a session before isn't, as the build it asked for would be made at
    // the load) and after the last one done.
    inline bool CommandIsNew(const Command& a_c, double a_started, double a_done)
    {
        return !a_c.verb.empty() && a_c.serial > a_done && a_c.serial >= a_started;
    }

    // The tool's there: it said so within a_within ms, since the game started. Only then is the status file written.
    inline bool ToolPresent(double a_ping, double a_now, double a_started, double a_within = 6000)
    {
        return a_ping >= a_started && a_now - a_ping <= a_within;
    }

    // An ammo kind the desk can give for the gun in hand: its own, and those an ammo switcher offers for it (the quick menu's Ammo
    // section's, such as NGVR-LoadsOfAmmo's), the user's weapon test of 30 November, 7: "The desk can't give me other kinds of ammo".
    struct DeskAmmoKind
    {
        std::string form, name;
        int         carried = -1;
        bool        current = false;   // the gun's ammo now
        bool operator==(const DeskAmmoKind&) const = default;
    };

    // What the game tells the tool: the status file, written whole while the tool's there, when what's in hand or an answer changes and
    // every 2 s. features: what this NGVR.dll does, so the tool offers only that.
    struct DeskStatus
    {
        double                   time = 0, started = 0;   // ms since 1970: when written, when the game started
        double                   done = 0, answered = 0;  // the serial of the last command taken, and of the last answered
        std::string              answer;                  // what that one did
        bool                     engaged = false;         // the panel's up
        int                      pending = 0;             // queued configs not judged
        std::string              queue, weapon, name, scope, scopeName, magazine, magazineName;   // what's in hand; queue: its config
        std::vector<std::string> asked;                   // its config's other mods
        bool                     byTool = false;          // put in hand by the tool
        bool                     readDone = false;        // read back since it was built
        std::vector<std::string> read;                    // its mods, read back
        int                      capacity = -1;           // its magazine, read back
        bool                     matched = true;
        std::string              differs;                 // "BUILD DIFFERS: ..." when it doesn't match
        std::string              ammoName;                // the held gun's ammo
        int                      carried = -1;            // how many are carried
        std::vector<DeskAmmoKind> kinds;                  // the kinds it can be given, its own first
        std::vector<std::string> panel;                   // the panel's lines
    };

    inline constexpr std::string_view kDeskFeatures = R"(["build", "next", "verdict", "ammo", "again", "close", "mods", "ammoKinds"])";

    inline std::string Millis(double a_ms) { return std::to_string(static_cast<long long>(a_ms)); }

    inline std::string StatusJson(const DeskStatus& a_s)
    {
        std::string out = "{\"version\": 1, \"features\": " + std::string(kDeskFeatures) + ",\n \"time\": " + Millis(a_s.time) +
                          ", \"started\": " + Millis(a_s.started) + ", \"done\": " + Millis(a_s.done) + ", \"answered\": " + Millis(a_s.answered) +
                          ", \"answer\": " + Quoted(a_s.answer) + ",\n \"engaged\": " + (a_s.engaged ? "true" : "false") + ", \"pending\": " +
                          std::to_string(a_s.pending) + ",\n \"hand\": {\"queue\": " + Quoted(a_s.queue) + ", \"weapon\": " + Quoted(a_s.weapon) +
                          ", \"name\": " + Quoted(a_s.name) + ",\n  \"scope\": " + Quoted(a_s.scope) + ", \"scopeName\": " + Quoted(a_s.scopeName) +
                          ",\n  \"magazine\": " + Quoted(a_s.magazine) + ", \"magazineName\": " + Quoted(a_s.magazineName) + ",\n  \"byTool\": " +
                          (a_s.byTool ? "true" : "false") + ", \"readDone\": " + (a_s.readDone ? "true" : "false") + ", \"capacity\": " +
                          std::to_string(a_s.capacity) + ", \"matched\": " + (a_s.matched ? "true" : "false") + ", \"differs\": " + Quoted(a_s.differs) +
                          ",\n  \"read\": " + KeysJson(a_s.read) + ", \"asked\": " + KeysJson(a_s.asked) + "},\n \"ammo\": {\"name\": " + Quoted(a_s.ammoName) + ", \"carried\": " +
                          std::to_string(a_s.carried) + ", \"kinds\": [";
        for (std::size_t i = 0; i < a_s.kinds.size(); ++i) {
            const auto& k = a_s.kinds[i];
            out += std::string(i ? ",\n  " : "\n  ") + "{\"form\": " + Quoted(k.form) + ", \"name\": " + Quoted(k.name) + ", \"carried\": " + std::to_string(k.carried) +
                   ", \"current\": " + (k.current ? "true" : "false") + "}";
        }
        out += "]},\n \"panel\": [";
        for (std::size_t i = 0; i < a_s.panel.size(); ++i) out += (i ? ", " : "") + Quoted(a_s.panel[i]);
        return out + "]}\n";
    }
}
