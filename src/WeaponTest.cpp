// WeaponTest.cpp - [WeaponTest] (developers'): the user asked on 2026-11-22 for "a debug mod which enumerates every possible scope and
// magazine combination for each weapon base", keys to step through scopes and magazines with the gun replaced in hand, the config on
// screen, OK and NOK keys, a window for what's NOK, all saved to JSON, and a queue Claude can fill as they iterate.
//
// The catalog: every gun the player can hold (a playable WEAP with a name and ammo, and with parts.json only those it lists), and every
// playable named melee weapon, grenade and mine (the user's play test of 29 November, 8: "Add explosives and melee weapons"), its default
// template's mods, and for the scope and magazine attach points (sScopeSlot, sMagazineSlot) the stock part first, then every mod
// parts.json names for it there (tools/magpose/wtparts.py, from the ESMs as range.py builds the test cell's lockers: the workbench's and
// the templates'), every one kept, not one per name. A slot nothing brings has one choice, none.
//
// A build: the earlier test guns (stacks named "[WT] ...") taken back, a new copy made from the default template on a list of the
// game's own (the template's mods and instance data, BGSMod::Template::Items::CreateInstanceDataForObjectAndExtra), the scope and
// magazine swapped in on that list and its instance data made again from them: the template's dropped, then
// ExtraDataList::CreateInstanceData (the 10mm's Large Magazine holds 24, run wtx8; the template call again, or CreateInstanceData over
// the template's, kept 12, and the template call with none left none, wtx4 to wtx7), named, given to the player and equipped. A queued
// config's other mods ("mods": a muzzle, a barrel) are swapped in the same way, each on its own attach point. The player's own copies
// are never touched: only a stack with the name is taken back. 0.6 s later the equipped
// copy is read back: its mods and magazine size, and whether they're what was asked. The game's own attach to a carried copy
// (BGSInventoryItem::ModifyModDataFunctor, the console's AttachModToInventoryItem) can't be used from here: CommonLibF4 has only the
// pre-1.11 vtable ID for it and no body for its WriteDataImpl.
//
// The files, in sFolder: catalog.json and results.json written by the game (results whole, through a temporary file, put together first
// with what another wrote there since), queue.json read (written by hand, by Claude or by the desktop tool) whenever it's changed.
//
// The desktop tool (tools/wtdesk, [WeaponTest] bDesktop), asked for by the user on 2026-11-29: a page beside the game to pick a gun and
// its parts, put it in hand with ammo, and judge each queued config OK or NOK. It writes command.json; a thread of the game's own reads
// it four times a second and hands each new command to the main thread, and while the tool's there writes status.json: what's in hand,
// what the read-back found, the panel's lines and the answer to the last command. The game stays the only one to build and to judge.
#include "WeaponTest.h"
#include "Actions.h"
#include "Config.h"
#include "EquippedWeapon.h"
#include "HandHudLogic.h"
#include "Hands.h"
#include "MenuRef.h"
#include "PoseMath.h"
#include "Quick.h"
#include "Reload.h"
#include "SubtitlesLogic.h"
#include "McmLogic.h"
#include "WeaponTestLogic.h"

#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <thread>
#include <tuple>
#include <windows.h>

namespace ngvr::weapontest
{
    namespace
    {
        namespace L = logic;
        using Clock = std::chrono::steady_clock;
        constexpr std::string_view kPrefix = "[WT] ";

        enum class Action { Scope, Magazine, Weapon, Ok, Nok, Start, Ammo, Close };

        // ---- State: the main thread's, but for the panel's lines (g_statusMutex) and the flags the render thread reads ------------

        std::mutex          g_statusMutex;
        Status              g_status;
        std::atomic<bool>   g_engaged{ false };      // a key has been used: the panel shows
        std::atomic<bool>   g_noteOpen{ false };     // the NOK window is up: the keys do nothing
        std::atomic<HWND>   g_noteWnd{ nullptr };    // that window, for `ngvr.wt fill`
        std::atomic<std::int64_t> g_readBackAt{ 0 }; // steady-clock ms when the gun just put in hand is read back; 0 none
        std::atomic<std::int64_t> g_redrawSince{ 0 }; // [WeaponTest] bRedraw: steady-clock ms the built gun was sent away to be drawn again; 0 none
        std::atomic<bool>   g_buildPending{ false }; // a build refused while a menu was open or a reload held: made once play's back

        bool                g_listed = false;
        std::vector<L::Gun> g_guns;
        std::map<std::string, int> g_gunByKey;
        std::map<std::string, RE::BGSMod::Attachment::Mod*> g_modByKey;   // every weapon mod, by plugin|id: a queued config's other mods
        RE::BGSKeyword*     g_scopeSlot = nullptr;
        RE::BGSKeyword*     g_magSlot = nullptr;
        int                 g_gun = -1, g_scope = 0, g_mag = 0;
        std::string         g_queueId;            // the queue entry what's in hand came from
        int                 g_byNameAt = -1;      // [WeaponTest] bResume: the gun the next-gun key or `gun` last put in hand by name this session
        std::vector<L::Queued> g_queue;
        std::set<std::string> g_queueBad;          // queued configs whose gun, scope or magazine isn't in the catalog: passed over
        std::filesystem::file_time_type g_queueTime{};
        bool                g_queueSeen = false;
        std::vector<L::Result> g_results;
        bool                g_resultsRead = false;
        std::string         g_last, g_busy, g_read;
        Clock::time_point   g_busyUntil{};
        // What the read-back found, for the next verdict.
        std::vector<std::string> g_readMods;
        int                 g_readCapacity = -1;
        bool                g_readMatched = true;
        bool                g_readDone = false;
        std::uint64_t       g_serial = 0;
        // [WeaponTest] sNextMarksOk: the configs built since the last next-gun key, each with what its read-back found and whether it
        // has a verdict yet.
        struct Seen
        {
            int                      gun = -1, scope = 0, mag = 0;
            std::string              queue;
            std::vector<std::string> mods;
            int                      capacity = -1;
            bool                     matched = true, judged = false;
            bool                     built = true;   // false: sNextMarksOk=all's pairing never put in hand
        };
        std::vector<Seen>   g_seen;
        bool                g_builtNow = false;   // what's in hand is a copy BuildNow made, not the gun taken from the hand
        bool                g_byTool = false;     // the desktop tool put it in hand: judged there, never OK'd by the next-gun key
        int                 g_topUp = -1;         // the desktop tool's ammo for the next build: carried topped up to this; -1 iAmmo
        int                 g_count = -1;         // the desktop tool's stack for the next explosive built; -1 10
        std::filesystem::file_time_type g_resultsTime{};   // results.json's time when the game last read or wrote it

        // The desktop tool's status (g_statusMutex), and a serial that changes with it, for the thread that writes it.
        L::DeskStatus       g_desk;
        std::atomic<std::uint64_t> g_deskSerial{ 0 };

        // ---- Paths and time ----------------------------------------------------------------------------------------------------

        std::filesystem::path Folder()
        {
            const std::string& f = GetSettings().weaponTestFolder;
            std::filesystem::path p(std::u8string(reinterpret_cast<const char8_t*>(f.data()), f.size()));
            if (f.empty()) p = "NGVR-WeaponTest";
            if (!p.is_absolute()) p = PluginFile(L"NGVR.ini").parent_path() / p;   // beside the DLL
            std::error_code ec;
            std::filesystem::create_directories(p, ec);
            return p;
        }

        std::string Now()
        {
            const std::time_t t = std::time(nullptr);
            std::tm tm{};
            localtime_s(&tm, &t);
            char buf[32];
            std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
            return buf;
        }

        // The DLL's own write time, as the build a verdict was made with.
        std::string Build()
        {
            static std::string s_build;
            if (!s_build.empty()) return s_build;
            HMODULE self = nullptr;
            ::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&Build), &self);
            wchar_t path[MAX_PATH]{};
            if (self && ::GetModuleFileNameW(self, path, MAX_PATH)) {
                WIN32_FILE_ATTRIBUTE_DATA data{};
                if (::GetFileAttributesExW(path, GetFileExInfoStandard, &data)) {
                    FILETIME local{};
                    SYSTEMTIME st{};
                    ::FileTimeToLocalFileTime(&data.ftLastWriteTime, &local);
                    ::FileTimeToSystemTime(&local, &st);
                    s_build = std::format("NGVR.dll {:04}-{:02}-{:02} {:02}:{:02}:{:02}", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
                }
            }
            if (s_build.empty()) s_build = "NGVR.dll (time unknown)";
            return s_build;
        }

        std::optional<std::string> ReadText(const std::filesystem::path& a_path)
        {
            std::ifstream in(a_path, std::ios::binary);
            if (!in) return std::nullopt;
            std::ostringstream ss;
            ss << in.rdbuf();
            return ss.str();
        }

        // Written whole: to a temporary file beside it, then over it.
        bool WriteText(const std::filesystem::path& a_path, const std::string& a_text)
        {
            auto temp = a_path;
            temp += L".tmp";
            {
                std::ofstream out(temp, std::ios::binary | std::ios::trunc);
                if (!out) return false;
                out << a_text;
                if (!out) return false;
            }
            return ::MoveFileExW(temp.c_str(), a_path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        }

        void Busy(std::string a_why)
        {
            REX::INFO("weapon test: {}", a_why);
            g_busy = std::move(a_why);
            g_busyUntil = Clock::now() + std::chrono::seconds(6);
        }

        // ---- The catalog -------------------------------------------------------------------------------------------------------

        RE::BGSKeyword* KeywordByEditorID(std::string_view a_edid)
        {
            auto* const handler = RE::TESDataHandler::GetSingleton();
            if (!handler || a_edid.empty()) return nullptr;
            for (auto* kw : handler->GetFormArray<RE::BGSKeyword>()) {
                if (!kw) continue;
                const char* e = kw->formEditorID.c_str();
                if (e && _stricmp(e, std::string(a_edid).c_str()) == 0) return kw;
            }
            return nullptr;
        }

        // What the catalog takes: a gun (it has ammo), a melee weapon (hand to hand to a two-handed axe), or an explosive (a grenade or
        // a mine, thrown or placed from its own stack).
        enum class Kind { None, Gun, Melee, Explosive };
        Kind KindOf(const RE::TESObjectWEAP* a_weapon)
        {
            const auto type = a_weapon->weaponData.type.get();
            if (type == RE::WEAPON_TYPE::kGrenade || type == RE::WEAPON_TYPE::kMine) return Kind::Explosive;
            if (type <= RE::WEAPON_TYPE::kTwoHandAxe) return Kind::Melee;
            return a_weapon->weaponData.ammo ? Kind::Gun : Kind::None;
        }
        bool Explosive(const L::Gun& a_g) { return a_g.kind == "explosive"; }

        RE::BGSKeyword* AttachPointOf(const RE::BGSMod::Attachment::Mod* a_mod)
        {
            return a_mod ? RE::detail::BGSKeywordGetTypedKeywordByIndex(RE::KeywordType::kAttachPoint, a_mod->attachPoint.keywordIndex) : nullptr;
        }

        bool Brings(const RE::BGSAttachParentArray& a_parents, const RE::BGSKeyword* a_slot)
        {
            for (std::uint32_t i = 0; i < a_parents.size; ++i)
                if (RE::detail::BGSKeywordGetTypedKeywordByIndex(RE::KeywordType::kAttachPoint, a_parents.array[i].keywordIndex) == a_slot) return true;
            return false;
        }

        L::Option OptionOf(const RE::BGSMod::Attachment::Mod* a_mod)
        {
            L::Option o;
            if (!a_mod) return o;
            o.key = hands::FormKey(a_mod);
            o.name = std::string(RE::TESFullName::GetFullName(*a_mod));
            const char* e = a_mod->GetFormEditorID();
            o.edid = e ? e : "";
            o.form = a_mod->GetFormID();
            return o;
        }

        // The default template's mods, as the game gives a new copy them: (mod, index, rank).
        struct StockMod
        {
            RE::BGSMod::Attachment::Mod* mod = nullptr;
            std::uint8_t                 index = 0, rank = 0;
        };
        std::vector<StockMod> StockOf(RE::TESObjectWEAP* a_gun)
        {
            std::vector<StockMod> out;
            RE::BSTSmartPointer<RE::ExtraDataList> list{ new RE::ExtraDataList() };
            RE::BGSMod::Template::Items::CreateInstanceDataForObjectAndExtra(*a_gun, *list, nullptr, true);
            if (auto* const inst = list->GetByType<RE::BGSObjectInstanceExtra>())
                for (const auto& d : inst->GetIndexData())
                    if (auto* const mod = RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(d.objectID)) out.push_back({ mod, d.index, d.rank });
            return out;
        }

        bool List()
        {
            if (g_listed) return !g_guns.empty();
            g_listed = true;
            const auto& s = GetSettings();
            g_scopeSlot = KeywordByEditorID(s.weaponTestScopeSlot);
            g_magSlot = KeywordByEditorID(s.weaponTestMagazineSlot);
            REX::INFO("weapon test: the scope's attach point {} {:08X}, the magazine's {} {:08X}", s.weaponTestScopeSlot, g_scopeSlot ? g_scopeSlot->GetFormID() : 0,
                s.weaponTestMagazineSlot, g_magSlot ? g_magSlot->GetFormID() : 0);
            auto* const handler = RE::TESDataHandler::GetSingleton();
            if (!handler) return false;
            const auto begun = Clock::now();
            // Every weapon mod on either attach point.
            std::vector<RE::BGSMod::Attachment::Mod*> scopes, mags;
            for (auto* mod : handler->GetFormArray<RE::BGSMod::Attachment::Mod>()) {
                if (!mod || mod->targetFormType.get() != RE::ENUM_FORM_ID::kWEAP) continue;
                g_modByKey[hands::FormKey(mod)] = mod;
                auto* const at = AttachPointOf(mod);
                if (at && at == g_scopeSlot) scopes.push_back(mod);
                else if (at && at == g_magSlot) mags.push_back(mod);
            }
            // parts.json (tools/magpose/wtparts.py): each gun's scope and magazine mods, from the ESMs. The game can't say: the OMOD's
            // target keywords (MNAM), which the workbench matches against the gun's, aren't in CommonLibF4's Mod, and the array it has
            // there is the filter keywords (FNAM: if_ScopeAny if_ScopeRecon on a recon scope, run wtx2).
            struct Parts
            {
                std::vector<L::Option> scopes, magazines;
            };
            std::map<std::string, Parts> parts;
            bool haveParts = false;
            const auto partsPath = Folder() / "parts.json";
            if (const auto text = ReadText(partsPath)) {
                std::string why;
                const auto json = mcm::ParseJson(*text, why);
                const auto* guns = json ? json->get("guns") : nullptr;
                if (guns && guns->kind == mcm::Json::Kind::Object) {
                    haveParts = true;
                    for (const auto& [key, e] : guns->fields) {
                        Parts p;
                        for (auto [name, list] : { std::pair{ "scopes", &p.scopes }, std::pair{ "magazines", &p.magazines } })
                            if (const auto* a = e.get(name); a && a->kind == mcm::Json::Kind::Array)
                                for (const auto& o : a->items) list->push_back(L::Option{ L::NormalKey(o.text("key")), o.text("name"), o.text("edid"), 0 });
                        parts[L::NormalKey(key)] = std::move(p);
                    }
                } else {
                    REX::WARN("weapon test: {} couldn't be read ({}): each gun has its stock parts only", partsPath.string(), why.empty() ? "no \"guns\"" : why);
                }
            } else {
                REX::WARN("weapon test: no {}: each gun has its stock parts only. tools/magpose/wtparts.py writes it from the game's plugins", partsPath.string());
            }
            // The parts named there, found among the game's mods on each attach point.
            std::map<std::string, RE::BGSMod::Attachment::Mod*> byKey[2];
            for (int k = 0; k < 2; ++k)
                for (auto* m : k == 0 ? scopes : mags) byKey[k][hands::FormKey(m)] = m;
            int resolved = 0, missing = 0;
            for (auto& [key, p] : parts)
                for (int k = 0; k < 2; ++k)
                    for (auto& o : k == 0 ? p.scopes : p.magazines) {
                        const auto at = byKey[k].find(o.key);
                        if (at != byKey[k].end()) { o.form = at->second->GetFormID(); ++resolved; continue; }
                        if (missing++ < 5) REX::WARN("weapon test: parts.json's {} {} for {} isn't a {} mod the game has: left out", o.key, o.name, key, k == 0 ? "scope" : "magazine");
                    }
            if (haveParts) REX::INFO("weapon test: parts.json names parts for {} guns: {} found, {} not", parts.size(), resolved, missing);
            for (auto* gun : handler->GetFormArray<RE::TESObjectWEAP>()) {
                if (!gun || (gun->GetFormFlags() & 0x4) != 0) continue;
                const auto kind = KindOf(gun);
                if (kind == Kind::None) continue;
                const std::string name(RE::TESFullName::GetFullName(*gun));
                if (name.empty()) continue;
                const auto key = hands::FormKey(gun);
                if (key.empty()) continue;
                // With parts.json, its guns only: range.py's rules leave out the turrets', the vertibird's and the like. It lists no melee
                // weapons or explosives, which have no scope or magazine to pick.
                const auto listed = parts.find(key);
                if (haveParts && listed == parts.end() && kind == Kind::Gun) continue;
                L::Gun g;
                g.key = key;
                g.name = name;
                g.kind = kind == Kind::Gun ? "gun" : kind == Kind::Melee ? "melee" : "explosive";
                const char* e = gun->GetFormEditorID();
                g.edid = e ? e : "";
                g.form = gun->GetFormID();
                const auto stock = StockOf(gun);
                bool scopeSlot = Brings(gun->attachParents, g_scopeSlot), magSlot = Brings(gun->attachParents, g_magSlot);
                const RE::BGSMod::Attachment::Mod* stockScope = nullptr;
                const RE::BGSMod::Attachment::Mod* stockMag = nullptr;
                for (const auto& m : stock) {
                    g.stock.push_back(hands::FormKey(m.mod));
                    scopeSlot = scopeSlot || Brings(m.mod->attachParents, g_scopeSlot);
                    magSlot = magSlot || Brings(m.mod->attachParents, g_magSlot);
                    const auto* at = AttachPointOf(m.mod);
                    if (at && at == g_scopeSlot && !stockScope) stockScope = m.mod;
                    if (at && at == g_magSlot && !stockMag) stockMag = m.mod;
                }
                // The stock part first (none when the stock gun leaves the slot empty), then parts.json's others, by name.
                const auto options = [&](bool a_slot, const RE::BGSMod::Attachment::Mod* a_stock, const std::vector<L::Option>* a_listed) {
                    const bool more = a_listed && std::ranges::any_of(*a_listed, [](const L::Option& o) { return o.form != 0; });
                    if (!a_slot && !more) return std::vector<L::Option>{ L::Option{} };
                    std::vector<L::Option> out{ a_stock ? OptionOf(a_stock) : L::Option{} };
                    for (const auto& o : a_listed ? *a_listed : std::vector<L::Option>{}) {
                        if (!o.form) continue;
                        if (a_stock && o.key == out.front().key) { out.front().edid = o.edid; continue; }   // the ESM's editor ID: the game keeps none
                        out.push_back(o);
                    }
                    return out;
                };
                g.scopes = options(scopeSlot, stockScope, listed != parts.end() ? &listed->second.scopes : nullptr);
                g.magazines = options(magSlot, stockMag, listed != parts.end() ? &listed->second.magazines : nullptr);
                g_guns.push_back(std::move(g));
            }
            std::ranges::sort(g_guns, [](const L::Gun& a, const L::Gun& b) { return std::tie(a.name, a.key) < std::tie(b.name, b.key); });
            for (int i = 0; i < static_cast<int>(g_guns.size()); ++i) g_gunByKey[g_guns[i].key] = i;
            std::size_t combos = 0;
            for (const auto& g : g_guns) combos += L::Combinations(g);
            const auto path = Folder() / "catalog.json";
            const bool wrote = WriteText(path, L::CatalogJson(g_guns, Now(), s.weaponTestScopeSlot, s.weaponTestMagazineSlot));
            REX::INFO("weapon test: {} guns, {} scope mods and {} magazine mods for weapons, {} combinations, in {:.0f} ms; {} {}",
                g_guns.size(), scopes.size(), mags.size(), combos, std::chrono::duration<double, std::milli>(Clock::now() - begun).count(),
                wrote ? "written to" : "couldn't write", path.string());
            return !g_guns.empty();
        }

        // ---- The files ---------------------------------------------------------------------------------------------------------

        // The queue's ids judged, or passed over as they can't be built.
        std::set<std::string> Settled()
        {
            auto done = L::DoneIds(g_results);
            done.insert(g_queueBad.begin(), g_queueBad.end());
            return done;
        }

        void ReadResults()
        {
            if (g_resultsRead) return;
            g_resultsRead = true;
            const auto path = Folder() / "results.json";
            std::error_code ec;
            g_resultsTime = std::filesystem::last_write_time(path, ec);
            const auto text = ReadText(path);
            if (!text) return;
            std::string why;
            int skipped = 0;
            g_results = L::ParseResults(*text, why, skipped);
            if (!why.empty()) {
                // Kept aside, so it isn't written over: the next verdict starts a new file.
                auto aside = path;
                aside += ".unreadable";
                std::filesystem::rename(path, aside, ec);
                REX::WARN("weapon test: {} couldn't be read ({}); moved to {}", path.string(), why, aside.string());
            }
            REX::INFO("weapon test: {} earlier results{}", g_results.size(), skipped ? std::format(", {} entries unreadable", skipped) : std::string());
        }

        // Written whole. Changed since the game last read or wrote it (the desktop tool with no game answering, or a hand), it's read
        // first and its entries kept: the game holds the file's entries in memory from its first read, and writing them alone would
        // drop the others'.
        bool SaveResults()
        {
            const auto path = Folder() / "results.json";
            std::error_code ec;
            const auto time = std::filesystem::last_write_time(path, ec);
            if (!ec && time != g_resultsTime)
                if (const auto text = ReadText(path)) {
                    std::string why;
                    int skipped = 0, added = 0;
                    const auto theirs = L::ParseResults(*text, why, skipped);
                    if (why.empty()) {
                        g_results = L::MergeResults(g_results, theirs, added);
                        REX::INFO("weapon test: {} changed since the game last wrote it: {} of its entries the game didn't have, kept", path.string(), added);
                    } else {
                        auto aside = path;
                        aside += ".unreadable";
                        std::filesystem::rename(path, aside, ec);
                        REX::WARN("weapon test: {} changed and couldn't be read ({}); moved to {}", path.string(), why, aside.string());
                    }
                }
            const bool ok = WriteText(path, L::ResultsJson(g_results));
            if (!ok) REX::WARN("weapon test: couldn't write {}", path.string());
            g_resultsTime = std::filesystem::last_write_time(path, ec);
            return ok;
        }

        // The queue file read again when it's changed. Each entry whose gun, scope or magazine isn't in the catalog is said.
        void ReadQueue(bool a_force = false)
        {
            const auto path = Folder() / "queue.json";
            std::error_code ec;
            const auto time = std::filesystem::last_write_time(path, ec);
            if (ec) {
                if (g_queueSeen || a_force) REX::INFO("weapon test: no queue file at {}", path.string());
                g_queue.clear();
                g_queueSeen = false;
                return;
            }
            if (!a_force && g_queueSeen && time == g_queueTime) return;
            g_queueSeen = true;
            g_queueTime = time;
            g_queueBad.clear();
            const auto text = ReadText(path);
            std::string why;
            std::vector<std::string> problems;
            g_queue = text ? L::ParseQueue(*text, why, problems) : std::vector<L::Queued>{};
            if (!why.empty()) REX::WARN("weapon test: the queue file couldn't be read: {}", why);
            for (const auto& p : problems) REX::WARN("weapon test: the queue file's {}", p);
            for (const auto& q : g_queue) {
                const auto at = g_gunByKey.find(q.weapon);
                if (at == g_gunByKey.end()) { REX::WARN("weapon test: queue {}: no gun {} in the catalog", q.id, q.weapon); continue; }
                const auto& g = g_guns[at->second];
                if (!q.scope.empty() && L::IndexOf(g.scopes, q.scope) < 0) REX::WARN("weapon test: queue {}: {} has no scope {}", q.id, g.name, q.scope);
                if (!q.magazine.empty() && L::IndexOf(g.magazines, q.magazine) < 0) REX::WARN("weapon test: queue {}: {} has no magazine {}", q.id, g.name, q.magazine);
            }
            REX::INFO("weapon test: the queue has {} configs, {} not yet judged", g_queue.size(), L::PendingCount(g_queue, L::DoneIds(g_results)));
        }

        // ---- The gun in the player's inventory ---------------------------------------------------------------------------------

        bool IsTestStack(const RE::BGSInventoryItem::Stack* a_stack)
        {
            if (!a_stack || !a_stack->extra) return false;
            const auto* const text = a_stack->extra->GetByType<RE::ExtraTextDisplayData>();
            const char* name = text ? text->displayName.c_str() : nullptr;
            return name && std::string_view(name).starts_with(kPrefix);
        }

        // Every test gun carried taken back; the player's own copies left as they are.
        int TakeBackTestGuns(RE::PlayerCharacter* a_player)
        {
            // Each test stack whole: an explosive's is a stack of them (wtk0 took one of ten grenades back and left nine).
            struct Found
            {
                RE::TESBoundObject* object;
                std::uint32_t       index, count;
            };
            std::vector<Found> found;
            if (!a_player->inventoryList) return 0;
            {
                const RE::BSAutoReadLock lock{ a_player->inventoryList->rwLock };
                for (auto& entry : a_player->inventoryList->data) {
                    if (!entry.object || !entry.object->Is(RE::ENUM_FORM_ID::kWEAP)) continue;
                    std::uint32_t index = 0;
                    for (auto* stack = entry.stackData.get(); stack && index < 64; stack = stack->nextStack.get(), ++index)
                        if (IsTestStack(stack)) found.push_back({ entry.object, index, std::max<std::uint32_t>(stack->GetCount(), 1) });
                }
            }
            // The last stack first, so the ones before it keep their places.
            std::ranges::sort(found, [](const Found& a, const Found& b) { return a.index > b.index; });
            for (const auto& [object, index, count] : found) {
                RE::TESObjectREFR::RemoveItemData data{ object, static_cast<std::int32_t>(count) };
                data.stackData.push_back(index);
                a_player->RemoveItem(data);
            }
            return static_cast<int>(found.size());
        }

        struct Carried
        {
            std::uint32_t                          stack = 0;
            RE::BSTSmartPointer<RE::TBO_InstanceData> instance;
            bool                                   equipped = false;
            std::vector<std::string>               mods;
            std::string                            name;
        };

        // The test gun of a_gun carried now: its stack, instance data and mods.
        std::optional<Carried> FindTestGun(RE::PlayerCharacter* a_player, const RE::TESBoundObject* a_gun)
        {
            if (!a_player->inventoryList) return std::nullopt;
            const RE::BSAutoReadLock lock{ a_player->inventoryList->rwLock };
            for (auto& entry : a_player->inventoryList->data) {
                if (entry.object != a_gun) continue;
                std::uint32_t index = 0;
                for (auto* stack = entry.stackData.get(); stack && index < 64; stack = stack->nextStack.get(), ++index) {
                    if (!IsTestStack(stack)) continue;
                    Carried c;
                    c.stack = index;
                    c.equipped = stack->IsEquipped();
                    if (const auto* extra = stack->extra->GetByType<RE::ExtraInstanceData>()) c.instance = extra->data;
                    if (const auto* text = stack->extra->GetByType<RE::ExtraTextDisplayData>()) c.name = text->displayName.c_str();
                    if (auto* const mods = stack->extra->GetByType<RE::BGSObjectInstanceExtra>())
                        for (const auto& d : mods->GetIndexData())
                            if (auto* const mod = RE::TESForm::GetFormByID(d.objectID)) c.mods.push_back(hands::FormKey(mod));
                    return c;
                }
            }
            return std::nullopt;
        }

        // The mods on the player's equipped copy of a_form, plugin|id.
        std::vector<std::string> EquippedModKeys(RE::PlayerCharacter* a_player, const RE::TESBoundObject* a_form)
        {
            std::vector<std::string> keys;
            if (!a_player || !a_form || !a_player->inventoryList) return keys;
            const RE::BSAutoReadLock lock{ a_player->inventoryList->rwLock };
            for (auto& entry : a_player->inventoryList->data) {
                if (entry.object != a_form) continue;
                for (auto* stack = entry.stackData.get(); stack; stack = stack->nextStack.get()) {
                    if (!stack->IsEquipped() || !stack->extra) continue;
                    if (auto* const mods = stack->extra->GetByType<RE::BGSObjectInstanceExtra>())
                        for (const auto& d : mods->GetIndexData())
                            if (auto* const mod = RE::TESForm::GetFormByID(d.objectID)) keys.push_back(hands::FormKey(mod));
                    return keys;
                }
            }
            return keys;
        }

        // The stock part on a_slot in a new copy's mods, and where it sits.
        std::optional<StockMod> StockOn(RE::BGSObjectInstanceExtra* a_inst, const RE::BGSKeyword* a_slot)
        {
            if (!a_inst || !a_slot) return std::nullopt;
            for (const auto& d : a_inst->GetIndexData())
                if (auto* const mod = RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(d.objectID); mod && AttachPointOf(mod) == a_slot)
                    return StockMod{ mod, d.index, d.rank };
            return std::nullopt;
        }

        // The queue's config with this id, if it's in the queue file.
        const L::Queued* QueuedById(const std::string& a_id)
        {
            if (a_id.empty()) return nullptr;
            const auto at = std::ranges::find_if(g_queue, [&](const L::Queued& a_q) { return a_q.id == a_id; });
            return at == g_queue.end() ? nullptr : &*at;
        }

        // The other mods (L::Queued::mods) of the queued config a_id, as the game has them; those it hasn't are left out (LoadQueued
        // passes such a config over).
        std::vector<RE::BGSMod::Attachment::Mod*> Extras(const std::string& a_id)
        {
            std::vector<RE::BGSMod::Attachment::Mod*> out;
            if (const auto* q = QueuedById(a_id))
                for (const auto& key : q->mods)
                    if (const auto m = g_modByKey.find(key); m != g_modByKey.end() && AttachPointOf(m->second)) out.push_back(m->second);
            return out;
        }

        // ---- Building and showing ----------------------------------------------------------------------------------------------

        // The kinds of ammo the desk can give the held gun: its own first, then those an ammo switcher offers it (the quick menu's Ammo
        // section's, NGVR-LoadsOfAmmo's say), each once. Main thread.
        std::vector<RE::TESAmmo*> AmmoKinds(RE::PlayerCharacter* a_player)
        {
            std::vector<RE::TESAmmo*> out;
            const auto held = a_player ? equipped::First(a_player) : equipped::Weapon{};
            if (!held) return out;
            if (auto* const own = held.instance && held.instance->ammo ? held.instance->ammo : held.form->weaponData.ammo) out.push_back(own);
            for (const auto& item : quick::AmmoKindsFor(held.form))
                if (auto* const ammo = RE::TESForm::GetFormByID<RE::TESAmmo>(item.form); ammo && std::ranges::find(out, ammo) == out.end()) out.push_back(ammo);
            return out;
        }

        // A built copy whose ammo changes after it's built, as the game equips it: the new kind topped up as the build topped up its own,
        // within 20 s. The user's weapon test of 30 November, 18:22: the Remington read .308 as it was built and New Calibers' 0C000808
        // eight seconds later, none of it carried: "I can't load this gun". Main thread.
        struct BuiltAmmo
        {
            std::uint32_t     gun = 0;
            RE::TESAmmo*      ammo = nullptr;
            int               topUp = 0;
            Clock::time_point until{};
        };
        BuiltAmmo g_builtAmmo;
        void TopUpChangedAmmo(RE::PlayerCharacter* a_player)
        {
            if (!g_builtAmmo.gun) return;
            if (Clock::now() > g_builtAmmo.until) {
                g_builtAmmo = {};
                return;
            }
            const auto held = equipped::First(a_player);
            if (!held || held.form->GetFormID() != g_builtAmmo.gun) return;
            auto* const now = held.instance && held.instance->ammo ? held.instance->ammo : held.form->weaponData.ammo;
            if (!now || now == g_builtAmmo.ammo) return;
            const int have = static_cast<int>(a_player->GetInventoryObjectCount(now));
            const int given = std::max(g_builtAmmo.topUp - have, 0);
            if (given > 0) a_player->AddObjectToContainer(now, nullptr, given, nullptr, RE::ITEM_REMOVE_REASON::kNone);
            REX::INFO("weapon test: the built copy of {:08X} now fires {:08X}, not {:08X} as it was built: {} given ({} carried)", g_builtAmmo.gun, now->GetFormID(),
                g_builtAmmo.ammo ? g_builtAmmo.ammo->GetFormID() : 0, given, have);
            g_builtAmmo.ammo = now;
        }

        // The held gun's ammo and how many are carried, and the other kinds it can be given, for the desktop tool. Main thread.
        void CountAmmo()
        {
            std::string name;
            int carried = -1;
            std::vector<L::DeskAmmoKind> kinds;
            if (auto* const player = RE::PlayerCharacter::GetSingleton()) {
                TopUpChangedAmmo(player);
                const auto all = AmmoKinds(player);
                for (std::size_t i = 0; i < all.size(); ++i) {
                    const int n = static_cast<int>(player->GetInventoryObjectCount(all[i]));
                    kinds.push_back({ hands::FormKey(all[i]), std::string(RE::TESFullName::GetFullName(*all[i])), n, i == 0 });
                }
                if (!kinds.empty()) {
                    name = kinds.front().name;
                    carried = kinds.front().carried;
                }
            }
            std::scoped_lock l(g_statusMutex);
            if (name == g_desk.ammoName && carried == g_desk.carried && kinds == g_desk.kinds) return;
            g_desk.ammoName = std::move(name);
            g_desk.carried = carried;
            g_desk.kinds = std::move(kinds);
            ++g_deskSerial;
        }

        void Publish()
        {
            const auto& s = GetSettings();
            L::Shown sh;
            if (g_gun >= 0 && g_gun < static_cast<int>(g_guns.size())) {
                const auto& g = g_guns[g_gun];
                sh.gunName = g.name;
                sh.gunAt = g_gun + 1;
                sh.guns = static_cast<int>(g_guns.size());
                sh.scope = L::Label(g.scopes[g_scope], g.scopes);
                sh.scopeAt = g_scope + 1;
                sh.scopes = static_cast<int>(g.scopes.size());
                sh.magazine = L::Label(g.magazines[g_mag], g.magazines);
                sh.magazineAt = g_mag + 1;
                sh.magazines = static_cast<int>(g.magazines.size());
            } else {
                sh.gunName = "no gun yet";
            }
            const auto* queued = QueuedById(g_queueId);
            if (!g_queueId.empty()) {
                sh.queueId = g_queueId;
                if (queued) sh.queueWhy = queued->why;
            }
            for (auto* const m : Extras(g_queueId)) sh.also += (sh.also.empty() ? "" : ", ") + L::Label(OptionOf(m), {});
            sh.pending = L::PendingCount(g_queue, Settled());
            sh.read = g_read;
            sh.last = g_last;
            if (Clock::now() < g_busyUntil) sh.busy = g_busy;
            sh.keys = std::format("{} scope  {} magazine  {} next{}  {} OK  {} NOK  {} ammo  {} close", s.weaponTestKeyScope, s.weaponTestKeyMagazine,
                s.weaponTestKeyWeapon, s.weaponTestNextMarksOk == "none" ? "" : " (rest OK)", s.weaponTestKeyOk, s.weaponTestKeyNok, s.weaponTestKeyAmmo,
                s.weaponTestKeyClose);
            CountAmmo();
            std::scoped_lock l(g_statusMutex);
            g_status.lines = L::StatusLines(sh);
            g_status.serial = ++g_serial;
            auto& d = g_desk;
            d.engaged = g_engaged.load();
            d.pending = sh.pending;
            d.queue = g_queueId;
            d.asked = queued ? queued->mods : std::vector<std::string>{};
            d.byTool = g_byTool;
            d.readDone = g_readDone;
            d.read = g_readDone ? g_readMods : std::vector<std::string>{};
            d.capacity = g_readDone ? g_readCapacity : -1;
            d.matched = !g_readDone || g_readMatched;
            d.differs = g_read;
            d.panel = g_status.lines;
            if (g_gun >= 0 && g_gun < static_cast<int>(g_guns.size())) {
                const auto& g = g_guns[g_gun];
                d.weapon = g.key;
                d.name = g.name;
                d.scope = g.scopes[g_scope].key;
                d.scopeName = sh.scope;
                d.magazine = g.magazines[g_mag].key;
                d.magazineName = sh.magazine;
            } else {
                d.weapon = d.name = d.scope = d.scopeName = d.magazine = d.magazineName = "";
            }
            ++g_deskSerial;
        }

        // The panel put away ([WeaponTest] sKeyClose, or the desktop tool): nothing judged, a build waiting for play dropped. Any of
        // the test's keys brings it back.
        std::string Close(std::string_view a_by)
        {
            const bool was = g_engaged.exchange(false);
            const bool waiting = g_buildPending.exchange(false);
            g_busyUntil = {};
            REX::INFO("weapon test: the panel put away by {}{}{}", a_by, was ? "" : " (it was away already)", waiting ? "; the build waiting for play dropped" : "");
            Publish();
            return was ? "the panel's put away" : "the panel was away already";
        }

        // What's in hand read back from the game: its mods against what was asked.
        void ReadBack()
        {
            g_readBackAt = 0;
            if (g_gun < 0) return;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const auto& g = g_guns[g_gun];
            auto* const gun = RE::TESForm::GetFormByID<RE::TESObjectWEAP>(g.form);
            if (!player || !gun) return;
            const auto carried = FindTestGun(player, gun);
            const auto held = equipped::First(player);
            g_readMods = carried ? carried->mods : std::vector<std::string>{};
            g_readCapacity = held && held.form == gun && held.instance ? static_cast<int>(held.instance->ammoCapacity) : -1;
            const auto has = [&](const L::Option& a_o) { return a_o.key.empty() || std::ranges::find(g_readMods, a_o.key) != g_readMods.end(); };
            const auto& sc = g.scopes[g_scope];
            const auto& mg = g.magazines[g_mag];
            std::string wrong;
            if (!carried) wrong = "the test gun isn't carried";
            else if (!carried->equipped || (!Explosive(g) && !(held && held.form == gun))) wrong = Explosive(g) ? "the test explosive isn't equipped" : "the test gun isn't in hand";
            if (!has(sc)) wrong += (wrong.empty() ? "" : "; ") + std::string("no ") + L::Label(sc, g.scopes) + " on it";
            if (!has(mg)) wrong += (wrong.empty() ? "" : "; ") + std::string("no ") + L::Label(mg, g.magazines) + " on it";
            for (auto* const m : Extras(g_queueId))
                if (std::ranges::find(g_readMods, hands::FormKey(m)) == g_readMods.end())
                    wrong += (wrong.empty() ? "" : "; ") + std::string("no ") + L::Label(OptionOf(m), {}) + " on it";
            g_readMatched = wrong.empty();
            g_read = wrong.empty() ? std::string() : "BUILD DIFFERS: " + wrong;
            g_readDone = true;
            std::string mods;
            for (const auto& m : g_readMods) mods += (mods.empty() ? "" : " ") + m;
            REX::INFO("weapon test: read back {} '{}': {}{}; magazine holds {}; mods {}", g.name, carried ? carried->name : std::string("?"),
                g_readMatched ? "as asked" : wrong, carried && carried->equipped ? ", in hand" : "", g_readCapacity, mods.empty() ? std::string("none") : mods);
            Publish();
        }

        bool BuildNow()
        {
            const auto& s = GetSettings();
            g_read.clear();
            g_readDone = false;
            g_builtNow = false;
            g_buildPending = false;
            if (g_gun < 0 || g_gun >= static_cast<int>(g_guns.size())) return false;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const manager = RE::ActorEquipManager::GetSingleton();
            const auto& g = g_guns[g_gun];
            auto* const gun = RE::TESForm::GetFormByID<RE::TESObjectWEAP>(g.form);
            if (!player || !manager || !gun) { Busy("no player or gun"); return false; }
            // Refused in a menu or mid-reload, it's made once play's back (PollKeys): a verdict given in a container menu moved the queue
            // on to a gun never built, and the user's verdict went on it while the gun before was in hand (2026-11-23, 13:48:20).
            if (!actions::InPlay()) { g_buildPending = true; Busy("built once the menu closes"); return false; }
            if (reload::HoldingMagazine() || reload::HoldingRound()) { g_buildPending = true; Busy("built once the reload's done"); return false; }
            const auto& sc = g.scopes[g_scope];
            const auto& mg = g.magazines[g_mag];
            const int before = static_cast<int>(player->GetInventoryObjectCount(gun));
            const int taken = TakeBackTestGuns(player);
            // The new copy: the default template's mods and instance data, on a list of the game's own.
            RE::BSTSmartPointer<RE::ExtraDataList> list{ new RE::ExtraDataList() };
            RE::BGSMod::Template::Items::CreateInstanceDataForObjectAndExtra(*gun, *list, nullptr, true);
            auto* const inst = list->GetByType<RE::BGSObjectInstanceExtra>();
            // The scope, the magazine, then the queued config's other mods, each in place of the stock part on its attach point.
            struct Swap
            {
                const RE::BGSKeyword*        slot;
                RE::BGSMod::Attachment::Mod* mod;
                std::string_view             what;
                std::string                  label;
            };
            std::vector<Swap> swaps;
            if (!sc.key.empty()) swaps.push_back({ g_scopeSlot, RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(sc.form), "scope", L::Label(sc, g.scopes) });
            if (!mg.key.empty()) swaps.push_back({ g_magSlot, RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(mg.form), "magazine", L::Label(mg, g.magazines) });
            for (auto* const m : Extras(g_queueId)) swaps.push_back({ AttachPointOf(m), m, "mod", L::Label(OptionOf(m), {}) });
            std::string said;
            for (const auto& w : swaps) {
                if (!w.slot || !w.mod) continue;
                const auto stock = StockOn(inst, w.slot);
                if (stock && stock->mod == w.mod) continue;
                if (!inst) { said += " (no mods on the new copy to swap into)"; break; }
                const auto index = static_cast<std::uint8_t>(stock ? stock->index : 0), rank = static_cast<std::uint8_t>(stock ? stock->rank : 1);
                if (stock) inst->RemoveMod(stock->mod, stock->index);
                inst->AddMod(*w.mod, index, rank, true);
                said += std::format(" {}: {} for {} (index {} rank {})", w.what, w.label, stock ? hands::FormKey(stock->mod) : std::string("nothing"), index, rank);
            }
            // The instance data made again from the mods now on it, then the name.
            const auto capacityOf = [&]() {
                const auto* e = list->GetByType<RE::ExtraInstanceData>();
                const auto* d = e ? static_cast<const RE::TESObjectWEAP::InstanceData*>(e->data.get()) : nullptr;
                return std::pair{ static_cast<const void*>(d), d ? static_cast<int>(d->ammoCapacity) : -1 };
            };
            const auto [was, wasHolds] = capacityOf();
            if (inst && !said.empty()) {
                list->RemoveExtra<RE::ExtraInstanceData>();   // the template's own, dropped: over it the call keeps its numbers
                list->CreateInstanceData(gun, false);
            }
            const auto [now, nowHolds] = capacityOf();
            if (!said.empty())
                REX::INFO("weapon test: the copy's instance data {} holding {}, after the remake {} holding {}", was, wasHolds, now, nowHolds);
            const std::string name = std::string(kPrefix) + g.name;
            list->SetOverrideName(name.c_str());
            // An explosive comes as a stack to throw or place: as many as the desktop tool's count asked, else 10, at most 100.
            const int count = Explosive(g) ? std::clamp(g_count > 0 ? g_count : 10, 1, 100) : 1;
            player->AddObjectToContainer(gun, list, count, nullptr, RE::ITEM_REMOVE_REASON::kNone);
            const auto carried = FindTestGun(player, gun);
            if (!carried) { Busy("the new copy isn't in the inventory"); return false; }
            const RE::BGSObjectInstance instance(gun, carried->instance.get());
            // Its ammo, topped up: to iAmmo, or to what the desktop tool asked with the build. Before it's equipped, so the game loads it
            // from what's carried: given after, the copy came empty when none of its ammo was carried (the user's weapon test of 30
            // November, 18:22: the Remington's New Calibers receiver took ammo they had none of, "I can't load this gun").
            const auto* wi = static_cast<const RE::TESObjectWEAP::InstanceData*>(carried->instance.get());
            auto* const ammo = wi && wi->ammo ? wi->ammo : gun->weaponData.ammo;
            const int topUp = g_topUp >= 0 ? g_topUp : s.weaponTestAmmo;
            g_topUp = -1;
            g_count = -1;
            int given = 0;
            if (ammo && topUp > 0) {
                const int have = static_cast<int>(player->GetInventoryObjectCount(ammo));
                if (have < topUp) {
                    given = topUp - have;
                    player->AddObjectToContainer(ammo, nullptr, given, nullptr, RE::ITEM_REMOVE_REASON::kNone);
                }
            }
            // What the queue gives with it: one, if none's carried (a charge's detonator: the user's weapon test of 13 December, "I don't know
            // how to make it go off").
            if (const auto* q = QueuedById(g_queueId))
                for (const auto& key : q->give) {
                    const auto bar = key.find('|');
                    auto* const handler = RE::TESDataHandler::GetSingleton();
                    auto* const found = handler && bar != std::string::npos ?
                                            handler->LookupForm(static_cast<std::uint32_t>(std::strtoul(key.c_str() + bar + 1, nullptr, 16)) & 0xFFFFFF, key.substr(0, bar)) : nullptr;
                    auto* const thing = found ? found->As<RE::TESBoundObject>() : nullptr;
                    const int have = thing ? static_cast<int>(player->GetInventoryObjectCount(thing)) : 0;
                    if (thing && have < 1) player->AddObjectToContainer(thing, nullptr, 1, nullptr, RE::ITEM_REMOVE_REASON::kNone);
                    if (thing) REX::INFO("weapon test: {} '{}' given with it, {} carried", key, std::string(RE::TESFullName::GetFullName(*thing)), std::max(have, 1));
                    else REX::WARN("weapon test: {}, to be given with {}, isn't in this game", key, g.key);
                }
            g_builtAmmo = { gun->GetFormID(), ammo, std::max(topUp, 0), Clock::now() + std::chrono::seconds(20) };
            // And whatever an earlier copy held as it was put away isn't this one's ([Reload] bKeepCount): it comes as the game loads it.
            reload::ForgetKept(gun->GetFormID());
            const bool wasDrawn = player->GetWeaponMagicDrawn();
            const bool answered = manager->EquipObject(player, instance, carried->stack, 1, nullptr, false, false, true, true, false);
            // [WeaponTest] bRedraw: put in hand with a gun drawn, the Chinese Grenade Launcher's parts were left in a pose of the gun before:
            // its magazine 69 units ahead of the grip and 22 below, its pieces round the view, till the user put it away and drew it again
            // (their play test of 2026-11-22, 23:25:37 and the F10 at 23:25:47; drawn again at 23:25:55, 17 ahead and 0.3 up, as a harness
            // run that equipped it at the load had it). So the new copy's put away and drawn again, as they did.
            if (s.weaponTestRedraw && wasDrawn && answered) {
                player->DrawWeaponMagicHands(false);
                g_redrawSince = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
            }
            REX::INFO("weapon test: built {} {} ({}{}): {} carried, {} test copies taken back,{}; {} carried now, the new one stack {}, equip "
                      "answered {}, {} rounds given; scope {}, magazine {}",
                g.key, g.name, g.kind, count > 1 ? std::format(", {} of it", count) : std::string(), before, taken, said.empty() ? std::string(" stock parts") : said,
                player->GetInventoryObjectCount(gun), carried->stack, answered, given, L::Label(sc, g.scopes), L::Label(mg, g.magazines));
            g_readBackAt = std::chrono::duration_cast<std::chrono::milliseconds>((Clock::now() + std::chrono::milliseconds(600)).time_since_epoch()).count();
            g_builtNow = true;
            return true;
        }

        // The gun from the queue entry at a_index, at its scope and magazine. One whose gun, scope or magazine isn't in the catalog is
        // passed over from then on (till the file changes), said on the panel and in the log, never built with the stock part instead.
        bool LoadQueued(int a_index)
        {
            if (a_index < 0 || a_index >= static_cast<int>(g_queue.size())) return false;
            const auto& q = g_queue[a_index];
            const auto at = g_gunByKey.find(q.weapon);
            const int scope = at == g_gunByKey.end() ? -1 : q.scope.empty() ? 0 : L::IndexOf(g_guns[at->second].scopes, q.scope);
            const int mag = at == g_gunByKey.end() ? -1 : q.magazine.empty() ? 0 : L::IndexOf(g_guns[at->second].magazines, q.magazine);
            std::string why = at == g_gunByKey.end() ? "no gun " + q.weapon : scope < 0 ? "no scope " + q.scope : mag < 0 ? "no magazine " + q.magazine : "";
            for (const auto& key : q.mods) {
                if (!why.empty()) break;
                const auto m = g_modByKey.find(key);
                if (m == g_modByKey.end()) why = "no weapon mod " + key;
                else if (!AttachPointOf(m->second)) why = "the mod " + key + " goes on no attach point";
            }
            if (!why.empty()) {
                g_queueBad.insert(q.id);
                Busy(std::format("queue {} passed over: {}", q.id, why));
                return false;
            }
            g_gun = at->second;
            g_scope = scope;
            g_mag = mag;
            g_queueId = q.id;
            g_byTool = false;
            REX::INFO("weapon test: queue {}: {}{}", q.id, g_guns[g_gun].name, q.why.empty() ? std::string() : " (" + q.why + ")");
            return true;
        }

        // The next queued config after a_after (an id; empty from the start) not judged or passed over, loaded. False when there's none.
        bool LoadNextQueued(const std::string& a_after)
        {
            for (std::size_t tries = 0; tries <= g_queue.size(); ++tries) {
                const int next = L::NextPending(g_queue, Settled(), a_after);
                if (next < 0) return false;
                if (LoadQueued(next)) return true;
            }
            return false;
        }

        // The gun in hand, if it's in the catalog, at the scope and magazine it has.
        bool TakeFromHand()
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const auto held = equipped::First(player);
            const auto at = held ? g_gunByKey.find(hands::FormKey(held.form)) : g_gunByKey.end();
            if (at == g_gunByKey.end()) return false;
            g_gun = at->second;
            g_scope = g_mag = 0;
            const auto& g = g_guns[g_gun];
            for (const auto& key : EquippedModKeys(player, held.form)) {
                if (const int i = L::IndexOf(g.scopes, key); i >= 0) g_scope = i;
                if (const int i = L::IndexOf(g.magazines, key); i >= 0) g_mag = i;
            }
            REX::INFO("weapon test: from the gun in hand, {} at scope {} and magazine {}", g.name, L::Label(g.scopes[g_scope], g.scopes),
                L::Label(g.magazines[g_mag], g.magazines));
            return true;
        }

        void Record(const std::string& a_verdict, const std::string& a_note, std::string& a_id)
        {
            if (!g_readDone) ReadBack();
            const auto& g = g_guns[g_gun];
            L::Result r;
            r.id = std::format("r{}-{}", std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(), g_results.size() + 1);
            r.time = Now();
            r.build = Build();
            r.queue = g_queueId;
            r.weapon = g.key;
            r.weaponName = g.name;
            r.scope = g.scopes[g_scope].key;
            r.scopeName = L::Label(g.scopes[g_scope], g.scopes);
            r.magazine = g.magazines[g_mag].key;
            r.magazineName = L::Label(g.magazines[g_mag], g.magazines);
            r.verdict = a_verdict;
            r.note = a_note;
            r.mods = g_readMods;
            if (const auto* q = QueuedById(g_queueId)) r.asked = q->mods;
            r.capacity = g_readCapacity;
            r.matched = g_readMatched;
            a_id = r.id;
            g_results.push_back(r);
            const bool saved = SaveResults();
            g_last = a_verdict + (a_note.empty() ? std::string() : ": " + a_note) + (saved ? "" : " (NOT SAVED)");
            REX::INFO("weapon test: {} {} | {} | {}{}{} -> {}", a_verdict, g.name, r.scopeName, r.magazineName, r.queue.empty() ? "" : " | queue ", r.queue,
                saved ? "saved" : "NOT SAVED");
        }

        // The config in hand, if BuildNow made it, among those seen since the last next-gun key, with its read-back.
        Seen* NoteSeen()
        {
            // One the desktop tool put in hand is judged there: the next-gun key's sNextMarksOk OK'd every config shown since the last
            // press, 32 of the PTRS-41's at 13:12:45 on 2026-11-29, and the tool's would go the same way unseen.
            if (g_gun < 0 || !g_builtNow || g_byTool) return nullptr;
            if (!g_readDone) ReadBack();
            auto it = std::ranges::find_if(g_seen, [](const Seen& a_s) { return a_s.gun == g_gun && a_s.scope == g_scope && a_s.mag == g_mag && a_s.queue == g_queueId; });
            if (it == g_seen.end()) {
                g_seen.push_back(Seen{ g_gun, g_scope, g_mag, g_queueId });
                it = std::prev(g_seen.end());
            }
            it->mods = g_readMods;
            it->capacity = g_readCapacity;
            it->matched = g_readMatched;
            return &*it;
        }

        // [WeaponTest] sNextMarksOk, as the next-gun key moves on: shown = each config built since the last such key with no verdict
        // in the results file, this session's or an earlier one's, is OK; all = every scope and magazine pairing of those configs' guns
        // with no verdict too (those never built with no mods read back); none = nothing. Returns how many. A config with a verdict
        // keeps it: the first build OK'd guns the user had NOK'd an hour before as they passed them (2026-11-22, 23:25). A queued
        // config's verdict is the one with its queue id (L::HasVerdict).
        int MarkOnNext()
        {
            const std::string& mode = GetSettings().weaponTestNextMarksOk;
            NoteSeen();
            if (mode == "none" || g_seen.empty()) { g_seen.clear(); return 0; }
            if (mode == "all") {
                std::set<int> guns;
                for (const auto& seen : g_seen) guns.insert(seen.gun);
                for (const int gi : guns) {
                    const auto& g = g_guns[gi];
                    for (int sc = 0; sc < static_cast<int>(g.scopes.size()); ++sc)
                        for (int mg = 0; mg < static_cast<int>(g.magazines.size()); ++mg) {
                            const bool here = std::ranges::any_of(g_seen, [&](const Seen& a_s) { return a_s.gun == gi && a_s.scope == sc && a_s.mag == mg; });
                            const bool before = L::HasVerdict(g_results, g.key, g.scopes[sc].key, g.magazines[mg].key, {});
                            if (!here && !before) g_seen.push_back(Seen{ gi, sc, mg, {}, {}, -1, true, false, false });
                        }
                }
            }
            const auto keep = std::tuple{ g_gun, g_scope, g_mag, g_queueId, g_readMods, g_readCapacity, g_readMatched, g_readDone };
            int marked = 0;
            for (auto& seen : g_seen) {
                const auto& sg = g_guns[seen.gun];
                const bool judgedBefore = L::HasVerdict(g_results, sg.key, sg.scopes[seen.scope].key, sg.magazines[seen.mag].key, seen.queue);
                if (seen.judged || judgedBefore) continue;
                const bool built = seen.built;
                g_gun = seen.gun;
                g_scope = seen.scope;
                g_mag = seen.mag;
                g_queueId = seen.queue;
                g_readMods = seen.mods;
                g_readCapacity = seen.capacity;
                g_readMatched = seen.matched;
                g_readDone = true;
                std::string id;
                Record("OK", built ? "not NOK'd before the next gun ([WeaponTest] sNextMarksOk)" : "never shown: OK by the next gun ([WeaponTest] sNextMarksOk=all)", id);
                seen.judged = true;
                ++marked;
            }
            std::tie(g_gun, g_scope, g_mag, g_queueId, g_readMods, g_readCapacity, g_readMatched, g_readDone) = keep;
            g_seen.clear();
            return marked;
        }

        // After a verdict on a queued config: the next one not judged, if any.
        void QueueOn()
        {
            if (g_queueId.empty()) return;
            const std::string after = g_queueId;
            g_queueId.clear();
            if (LoadNextQueued(after)) BuildNow();
            else Busy("the queue's all judged");
        }

        // ---- The NOK window ----------------------------------------------------------------------------------------------------

        constexpr int kEditId = 1001;
        std::wstring Wide(std::string_view a_text)
        {
            const int n = ::MultiByteToWideChar(CP_UTF8, 0, a_text.data(), static_cast<int>(a_text.size()), nullptr, 0);
            std::wstring w(static_cast<std::size_t>(std::max(n, 0)), L'\0');
            if (n > 0) ::MultiByteToWideChar(CP_UTF8, 0, a_text.data(), static_cast<int>(a_text.size()), w.data(), n);
            return w;
        }
        std::string Narrow(std::wstring_view a_text)
        {
            const int n = ::WideCharToMultiByte(CP_UTF8, 0, a_text.data(), static_cast<int>(a_text.size()), nullptr, 0, nullptr, nullptr);
            std::string s(static_cast<std::size_t>(std::max(n, 0)), '\0');
            if (n > 0) ::WideCharToMultiByte(CP_UTF8, 0, a_text.data(), static_cast<int>(a_text.size()), s.data(), n, nullptr, nullptr);
            return s;
        }

        struct NoteState
        {
            std::wstring text;
            bool         saved = false;
        };

        LRESULT CALLBACK NoteProc(HWND a_wnd, UINT a_msg, WPARAM a_w, LPARAM a_l)
        {
            auto* const state = reinterpret_cast<NoteState*>(::GetWindowLongPtrW(a_wnd, GWLP_USERDATA));
            switch (a_msg) {
            case WM_COMMAND:
                if (LOWORD(a_w) == IDOK && state) {
                    HWND edit = ::GetDlgItem(a_wnd, kEditId);
                    const int n = ::GetWindowTextLengthW(edit);
                    state->text.assign(static_cast<std::size_t>(n) + 1, L'\0');
                    ::GetWindowTextW(edit, state->text.data(), n + 1);
                    state->text.resize(static_cast<std::size_t>(n));
                    state->saved = true;
                    ::DestroyWindow(a_wnd);
                    return 0;
                }
                if (LOWORD(a_w) == IDCANCEL) {
                    ::DestroyWindow(a_wnd);
                    return 0;
                }
                break;
            case WM_ACTIVATE:
                REX::INFO("weapon test: the NOK window {} the active window", LOWORD(a_w) != WA_INACTIVE ? "is" : "isn't");
                break;
            case WM_CLOSE:
                ::DestroyWindow(a_wnd);
                return 0;
            case WM_DESTROY:
                ::PostQuitMessage(0);
                return 0;
            default:
                break;
            }
            return ::DefWindowProcW(a_wnd, a_msg, a_w, a_l);
        }

        // On a thread of its own, with its own message loop: the game's threads never wait on it. The note goes to the main thread to
        // be saved with the verdict a_id; the keyboard goes back to a_game.
        void OpenNoteWindow(std::string a_context, std::string a_id, HWND a_game)
        {
            g_noteOpen = true;
            std::thread([context = std::move(a_context), id = std::move(a_id), a_game] {
                static const wchar_t* kClass = L"NGVRWeaponTestNote";
                static bool s_registered = false;
                HINSTANCE module = ::GetModuleHandleW(nullptr);
                if (!s_registered) {
                    WNDCLASSEXW wc{ sizeof(wc) };
                    wc.lpfnWndProc = &NoteProc;
                    wc.hInstance = module;
                    wc.hCursor = ::LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));   // IDC_ARROW: its macro is the ANSI one in this build
                    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
                    wc.lpszClassName = kClass;
                    s_registered = ::RegisterClassExW(&wc) != 0;
                }
                NoteState state;
                const int w = 620, h = 300;
                const int x = (::GetSystemMetrics(SM_CXSCREEN) - w) / 2, y = (::GetSystemMetrics(SM_CYSCREEN) - h) / 3;
                HWND wnd = ::CreateWindowExW(WS_EX_TOPMOST | WS_EX_DLGMODALFRAME, kClass, L"NGVR weapon test: NOK", WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                    x, y, w, h, nullptr, nullptr, module, nullptr);
                if (!wnd) {
                    REX::WARN("weapon test: the NOK window couldn't be made ({}); the verdict is saved with no note", ::GetLastError());
                    g_noteOpen = false;
                    return;
                }
                ::SetWindowLongPtrW(wnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state));
                HFONT font = static_cast<HFONT>(::GetStockObject(DEFAULT_GUI_FONT));
                RECT rc{};
                ::GetClientRect(wnd, &rc);
                const int cw = rc.right - rc.left, ch = rc.bottom - rc.top, pad = 10;
                HWND label = ::CreateWindowExW(0, L"STATIC", Wide(context + "\r\nWhat's wrong? (Enter saves, Esc keeps the NOK with no note)").c_str(),
                    WS_CHILD | WS_VISIBLE, pad, pad, cw - 2 * pad, 44, wnd, nullptr, module, nullptr);
                HWND edit = ::CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL,
                    pad, pad + 50, cw - 2 * pad, ch - 50 - 3 * pad - 28, wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kEditId)), module, nullptr);
                HWND ok = ::CreateWindowExW(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, cw - 2 * (90 + pad), ch - pad - 28, 90, 28,
                    wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), module, nullptr);
                HWND cancel = ::CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP, cw - (90 + pad), ch - pad - 28, 90, 28, wnd,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), module, nullptr);
                for (HWND c : { label, edit, ok, cancel })
                    if (c) ::SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
                ::SetForegroundWindow(wnd);
                ::SetFocus(edit);
                g_noteWnd = wnd;
                REX::INFO("weapon test: the NOK window is up for {}", id);
                MSG msg;
                while (::GetMessageW(&msg, nullptr, 0, 0) > 0) {
                    if (!::IsDialogMessageW(wnd, &msg)) {
                        ::TranslateMessage(&msg);
                        ::DispatchMessageW(&msg);
                    }
                }
                g_noteWnd = nullptr;
                const std::string note = state.saved ? Narrow(state.text) : std::string();
                REX::INFO("weapon test: the NOK window closed for {}: {}", id, state.saved ? std::format("note of {} characters", note.size()) : std::string("no note"));
                if (state.saved && !note.empty())
                    if (auto* task = F4SE::GetTaskInterface())
                        task->AddTask([id, note] {
                            for (auto& r : g_results)
                                if (r.id == id) {
                                    r.note = note;
                                    const bool saved = SaveResults();
                                    g_last = "NOK: " + note + (saved ? "" : " (NOT SAVED)");
                                    REX::INFO("weapon test: note saved with {}", id);
                                }
                            Publish();
                        });
                if (a_game) ::SetForegroundWindow(a_game);
                g_noteOpen = false;
            }).detach();
        }

        // ---- The actions -------------------------------------------------------------------------------------------------------

        // [WeaponTest] sKeyAmmo: iAmmoKey rounds of the ammo the gun in hand takes, as its mods make it (a receiver that changes the
        // calibre, say), any gun, the test's or your own. a_kind (plugin|id): another kind the desk offers for it (AmmoKinds) instead.
        std::string GiveAmmo(int a_rounds = -1, const std::string& a_kind = {})
        {
            const auto& s = GetSettings();
            const int rounds = a_rounds > 0 ? a_rounds : s.weaponTestAmmoKey;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const auto held = player ? equipped::First(player) : equipped::Weapon{};
            RE::TESAmmo* ammo = !held ? nullptr : held.instance && held.instance->ammo ? held.instance->ammo : held.form->weaponData.ammo;
            if (!a_kind.empty()) {
                const auto kinds = AmmoKinds(player);
                const auto at = std::ranges::find_if(kinds, [&](RE::TESAmmo* a) { return hands::FormKey(a) == a_kind; });
                if (at == kinds.end()) {
                    const std::string said = std::format("{} isn't a kind of ammo the gun in hand can be given", a_kind);
                    Busy(said);
                    return said;
                }
                ammo = *at;
            }
            if (!ammo) { Busy("no ammo to give: no gun in hand, or it takes none"); return "no ammo to give"; }
            const auto before = player->GetInventoryObjectCount(ammo);
            player->AddObjectToContainer(ammo, nullptr, rounds, nullptr, RE::ITEM_REMOVE_REASON::kNone);
            const auto full = RE::TESFullName::GetFullName(*ammo);
            const std::string said = std::format("{} {} given ({} carried now)", rounds, full.empty() ? std::string_view("rounds") : full, player->GetInventoryObjectCount(ammo));
            REX::INFO("weapon test: {} for {}, {} carried before", said, hands::FormKey(held.form), before);
            Busy(said);
            Publish();
            return said;
        }

        std::string Act(Action a_action, const std::string& a_note, bool a_window, HWND a_game)
        {
            if (!GetSettings().weaponTest) return "[WeaponTest] bEnabled is off";
            if (a_action == Action::Close) return Close("its key");
            if (a_action == Action::Ammo) return GiveAmmo();
            if (!List()) { Busy("no guns found"); return "no guns found"; }
            ReadResults();
            ReadQueue();
            const bool first = !g_engaged.exchange(true);
            std::string said;
            switch (a_action) {
            case Action::Start:
            case Action::Scope:
            case Action::Magazine: {
                NoteSeen();   // what's in hand, before it's changed
                bool fresh = false;
                if (g_gun < 0) {
                    fresh = TakeFromHand();
                    if (!fresh) g_gun = 0, g_scope = 0, g_mag = 0;
                }
                if (a_action == Action::Start) { said = "started"; break; }
                const auto& g = g_guns[g_gun];
                if (a_action == Action::Scope) g_scope = L::Next(g_scope, g.scopes.size());
                else g_mag = L::Next(g_mag, g.magazines.size());
                g_queueId.clear();   // changed by hand: not the queued config any more
                g_byTool = false;
                said = BuildNow() ? "built" : "not built: " + g_busy;
                break;
            }
            case Action::Weapon: {
                const bool wasQueued = !g_queueId.empty();
                const int marked = MarkOnNext();
                if (marked > 0) Busy(std::format("{} config{} OK'd as not NOK'd", marked, marked == 1 ? "" : "s"));
                if (LoadNextQueued(g_queueId)) {
                    said = BuildNow() ? "built the queued config " + g_queueId : "not built: " + g_busy;
                } else if (wasQueued && GetSettings().weaponTestQueueEndStops) {
                    // [WeaponTest] bQueueEndStops: the last queued config judged, the gun stays and the panel says so; the key again steps on by
                    // name. Going straight on put the Assault Rifle in hand after the Animatronic Alien Blaster (the user's test, 2026-11-23 16:43).
                    g_queueId.clear();
                    Busy(std::format("{}the queue's all judged: {} again for the next gun by name", marked > 0 ? "OK'd; " : "", GetSettings().weaponTestKeyWeapon));
                    said = "the queue's all judged";
                } else {
                    // [WeaponTest] bResume: by name, on from the last gun put in hand by name, not from a queued one; the session's first
                    // goes on from the results file, not from the gun in hand.
                    const bool resumeOn = GetSettings().weaponTestResume;
                    const int resume = resumeOn && g_byNameAt < 0 ? L::ResumeGun(g_guns, g_results) : -1;
                    if (resume >= 0) {
                        REX::INFO("weapon test: on from the last verdict given by name, at {}, {} of {}: the first gun after it with none ([WeaponTest] bResume)",
                            g_guns[resume].name, resume + 1, g_guns.size());
                        g_gun = resume;
                    } else {
                        if (resumeOn && g_byNameAt >= 0) g_gun = g_byNameAt;
                        else if (g_gun < 0) TakeFromHand();
                        g_gun = L::NextGunByName(g_guns, g_gun);   // guns only: melee weapons and explosives from the desktop tool
                    }
                    g_byNameAt = g_gun;
                    g_scope = g_mag = 0;
                    g_queueId.clear();
                    g_byTool = false;
                    said = BuildNow() ? (resume >= 0 ? "built the first gun with no verdict" : "built the next gun") : "not built: " + g_busy;
                }
                break;
            }
            case Action::Ok:
            case Action::Nok: {
                if (g_gun < 0) { Busy("nothing to judge yet"); said = "nothing to judge"; break; }
                if (g_buildPending) { Busy("not judged: this gun isn't built yet, it's built once play's back"); said = "not built yet"; break; }
                std::string id;
                const bool nok = a_action == Action::Nok;
                if (auto* const seen = NoteSeen()) seen->judged = true;   // not OK'd again by the next-gun key
                Record(nok ? "NOK" : "OK", a_note, id);
                said = std::format("{} recorded as {}", nok ? "NOK" : "OK", id);
                if (nok && a_window) {
                    const auto& g = g_guns[g_gun];
                    OpenNoteWindow(std::format("{}  |  {}  |  {}", g.name, L::Label(g.scopes[g_scope], g.scopes), L::Label(g.magazines[g_mag], g.magazines)), id, a_game);
                }
                QueueOn();
                break;
            }
            }
            if (first) REX::INFO("weapon test: started; files in {}", Folder().string());
            Publish();
            return said;
        }

        // ---- The desktop tool ------------------------------------------------------------------------------------------------------

        double WallMs() { return std::chrono::duration<double, std::milli>(std::chrono::system_clock::now().time_since_epoch()).count(); }

        // A command from the desktop tool, on the main thread, answered in the status file.
        void DeskAct(const L::Command& a_c)
        {
            const auto& s = GetSettings();
            std::string said;
            if (!s.weaponTest) said = "[WeaponTest] bEnabled is off";
            else if (a_c.verb == "close") said = Close("the desktop tool");
            else if (a_c.verb == "ammo") said = GiveAmmo(a_c.ammo, a_c.ammoForm);
            else if (!List()) said = "no guns found";
            else {
                ReadResults();
                ReadQueue();
                if (a_c.verb == "build" || a_c.verb == "next") {
                    NoteSeen();   // what's in hand, before it's changed
                    bool loaded = false;
                    if (a_c.verb == "next") {
                        loaded = LoadNextQueued(g_queueId);
                        if (!loaded) said = "the queue's all judged";
                    } else {
                        const auto at = std::ranges::find_if(g_queue, [&](const L::Queued& a_q) { return a_q.id == a_c.id; });
                        if (at == g_queue.end()) said = "no config " + a_c.id + " in the queue file";
                        else if (!(loaded = LoadQueued(static_cast<int>(at - g_queue.begin())))) said = "not built: " + g_busy;
                    }
                    if (loaded) {
                        g_engaged = true;
                        g_byTool = true;
                        g_topUp = a_c.ammo;
                        g_count = a_c.count;
                        said = BuildNow() ? "built " + g_queueId : "not built yet: " + g_busy;
                    }
                } else if (a_c.verb == "verdict") {
                    const bool nok = a_c.verdict == "NOK";
                    if (a_c.verdict != "OK" && !nok) said = "not judged: the verdict is OK or NOK, not '" + a_c.verdict + "'";
                    else if (g_gun < 0 || g_queueId != a_c.id || (!a_c.weapon.empty() && g_guns[g_gun].key != a_c.weapon))
                        said = std::format("not judged: {} isn't in hand (in hand: {}{})", a_c.id.empty() ? a_c.weapon : a_c.id,
                            g_gun < 0 ? std::string("nothing") : g_guns[g_gun].name, g_queueId.empty() ? std::string() : ", " + g_queueId);
                    else if (g_buildPending) said = "not judged: it isn't built yet";
                    else {
                        if (auto* const seen = NoteSeen()) seen->judged = true;   // one the keys built: not OK'd again by the next-gun key
                        std::string id;
                        Record(nok ? "NOK" : "OK", a_c.note, id);
                        said = std::format("{} recorded as {}", nok ? "NOK" : "OK", id);
                    }
                } else if (a_c.verb == "again") {
                    if (g_gun < 0) said = "nothing built yet";
                    else {
                        g_engaged = true;
                        g_topUp = a_c.ammo;
                        g_count = a_c.count;
                        said = BuildNow() ? "built again" : "not built yet: " + g_busy;
                    }
                } else {
                    said = "unknown command '" + a_c.verb + "'";
                }
            }
            REX::INFO("weapon test: the desktop tool's {}{}: {}", a_c.verb, a_c.id.empty() ? std::string() : " " + a_c.id, said);
            {
                std::scoped_lock l(g_statusMutex);
                g_desk.answered = a_c.serial;
                g_desk.answer = said;
            }
            Publish();
        }

        // Read and written with Windows' own calls, not the C runtime's streams: this thread is ended where it stands as the game quits,
        // and a stream's lock it held would stop the runtime's flush of every stream at the exit.
        std::optional<std::string> ReadSmall(const std::filesystem::path& a_path)
        {
            HANDLE f = ::CreateFileW(a_path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (f == INVALID_HANDLE_VALUE) return std::nullopt;
            std::string text;
            char buf[4096];
            DWORD got = 0;
            while (text.size() < (1u << 20) && ::ReadFile(f, buf, sizeof(buf), &got, nullptr) && got > 0) text.append(buf, got);
            ::CloseHandle(f);
            return text;
        }

        bool WriteWhole(const std::filesystem::path& a_path, const std::string& a_text)
        {
            auto temp = a_path;
            temp += L".tmp";
            HANDLE f = ::CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (f == INVALID_HANDLE_VALUE) return false;
            DWORD wrote = 0;
            const bool ok = ::WriteFile(f, a_text.data(), static_cast<DWORD>(a_text.size()), &wrote, nullptr) && wrote == a_text.size();
            ::CloseHandle(f);
            return ok && ::MoveFileExW(temp.c_str(), a_path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
        }

        // The desktop tool's link, on a thread of its own: command.json looked at four times a second (once a second while the test or
        // the link is off), each new command handed to the main thread; status.json written while the tool's there, as it changes and
        // every 2 s, with the held gun's ammo counted again on the main thread as often. Nothing's written while the tool isn't there.
        void DeskLoop()
        {
            const double started = WallMs();
            {
                std::scoped_lock l(g_statusMutex);
                g_desk.started = started;
            }
            REX::INFO("weapon test: the desktop tool's link is up ([WeaponTest] bDesktop); commands asked before now aren't done");
            std::filesystem::path folder;
            std::filesystem::file_time_type seenTime{};
            std::uintmax_t seenSize = 0;
            double ping = 0, done = 0, wroteAt = 0, countedAt = 0;
            std::uint64_t wroteSerial = 0;
            bool present = false;
            for (;;) {
                const auto& s = GetSettings();
                if (!s.weaponTest || !s.weaponTestDesktop) {
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    continue;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                if (folder.empty()) folder = Folder();
                const auto commandPath = folder / "command.json";
                std::error_code ec;
                const auto time = std::filesystem::last_write_time(commandPath, ec);
                const auto size = ec ? 0 : std::filesystem::file_size(commandPath, ec);
                if (!ec && (time != seenTime || size != seenSize)) {
                    seenTime = time;
                    seenSize = size;
                    std::string why;
                    const auto text = ReadSmall(commandPath);
                    const auto c = text ? L::ParseCommand(*text, why) : std::nullopt;
                    if (c) {
                        ping = std::max(ping, c->ping);
                        if (L::CommandIsNew(*c, started, done)) {
                            done = c->serial;
                            {
                                std::scoped_lock l(g_statusMutex);
                                g_desk.done = done;
                            }
                            ++g_deskSerial;
                            if (auto* task = F4SE::GetTaskInterface()) task->AddTask([cmd = *c] { DeskAct(cmd); });
                        }
                    } else if (text) {
                        REX::WARN("weapon test: {} couldn't be read: {}", commandPath.string(), why);
                    }
                }
                const double now = WallMs();
                const bool here = L::ToolPresent(ping, now, started);
                if (here != present) {
                    present = here;
                    REX::INFO("weapon test: the desktop tool {}", here ? "is there: status.json written" : "has gone: status.json no longer written");
                }
                if (!here) continue;
                if (now - countedAt >= 2000) {
                    countedAt = now;
                    if (auto* task = F4SE::GetTaskInterface()) task->AddTask([] { CountAmmo(); });
                }
                const auto serial = g_deskSerial.load();
                if (serial == wroteSerial && now - wroteAt < 2000) continue;
                std::string text;
                {
                    std::scoped_lock l(g_statusMutex);
                    g_desk.time = now;
                    text = L::StatusJson(g_desk);
                }
                wroteSerial = serial;
                wroteAt = now;
                if (!WriteWhole(folder / "status.json", text)) REX::WARN("weapon test: couldn't write {}", (folder / "status.json").string());
            }
        }

        // ---- Keys --------------------------------------------------------------------------------------------------------------

        struct Key
        {
            Action      action;
            int         vk = 0;
            bool        was = false;
            std::string name;
        };
    }

    void PollKeys()
    {
        const auto& s = GetSettings();
        if (!s.weaponTest) return;
        if (s.weaponTestDesktop) {
            static std::once_flag s_link;
            std::call_once(s_link, [] { std::thread(DeskLoop).detach(); });
        }
        const auto at = g_readBackAt.load();
        const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
        if (at && nowMs >= at) {
            g_readBackAt = 0;
            if (auto* task = F4SE::GetTaskInterface()) task->AddTask([] { ReadBack(); });
        }
        // [WeaponTest] bRedraw: once the built gun's away, it's drawn again; given up after 5 s.
        if (const auto since = g_redrawSince.load(); since) {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const auto state = player ? player->weaponState : RE::WEAPON_STATE::kDrawn;
            if (state == RE::WEAPON_STATE::kSheathed || nowMs - since > 5000) {
                g_redrawSince = 0;
                const bool away = state == RE::WEAPON_STATE::kSheathed;
                if (away) {
                    if (auto* task = F4SE::GetTaskInterface())
                        task->AddTask([] { if (auto* const p = RE::PlayerCharacter::GetSingleton()) p->DrawWeaponMagicHands(true); });
                }
                REX::INFO("weapon test: the built gun {} ([WeaponTest] bRedraw)", away ? std::format("away after {} ms: drawn again", nowMs - since)
                                                                                       : std::string("never went away in 5 s: left as it is"));
            }
        }
        // A build refused in a menu or mid-reload, made once play's been back a second; looked at every quarter second. Built as the
        // Pip-Boy shut, its lowering still playing, the gun was never put away for bRedraw (wqn1).
        if (static std::int64_t s_triedAt = 0; g_buildPending.load() && nowMs - s_triedAt >= 250) {
            s_triedAt = nowMs;
            if (auto* task = F4SE::GetTaskInterface())
                task->AddTask([nowMs] {
                    static std::int64_t s_backSince = 0;
                    if (!g_buildPending || !actions::InPlay() || reload::HoldingMagazine() || reload::HoldingRound()) { s_backSince = 0; return; }
                    if (!s_backSince) s_backSince = nowMs;
                    if (nowMs - s_backSince < 1000) return;
                    s_backSince = 0;
                    const bool built = BuildNow();
                    REX::INFO("weapon test: play's back: {}", built ? "the gun waiting is built" + (g_queueId.empty() ? std::string() : ", queue " + g_queueId)
                                                                     : "not built: " + g_busy);
                    Publish();
                });
        }
        static Key s_keys[]{ { Action::Scope }, { Action::Magazine }, { Action::Weapon }, { Action::Ok }, { Action::Nok }, { Action::Ammo }, { Action::Close } };
        const std::string* names[]{ &s.weaponTestKeyScope, &s.weaponTestKeyMagazine, &s.weaponTestKeyWeapon, &s.weaponTestKeyOk, &s.weaponTestKeyNok,
            &s.weaponTestKeyAmmo, &s.weaponTestKeyClose };
        static_assert(std::size(s_keys) == std::size(names));
        for (std::size_t i = 0; i < std::size(s_keys); ++i) {
            if (s_keys[i].name != *names[i]) {
                s_keys[i].name = *names[i];
                const int vk = L::VirtualKeyOf(*names[i]);
                s_keys[i].vk = L::KeyAllowed(vk) ? vk : 0;
                if (!s_keys[i].vk) REX::WARN("weapon test: the key '{}' {}", *names[i], vk ? "is the game's quicksave or quickload: not used" : "isn't a key name: not used");
            }
        }
        // Only while the game's own window has the keyboard, the NOK window's shut and the console isn't up: typing elsewhere is left
        // alone.
        HWND fg = ::GetForegroundWindow();
        DWORD pid = 0;
        if (fg) ::GetWindowThreadProcessId(fg, &pid);
        bool ours = fg && pid == ::GetCurrentProcessId() && !g_noteOpen.load();
        // Said each time the game's window becomes, or stops being, Windows' foreground window: the keys are read only while it is.
        // Under Wine that isn't proof of the desktop's focus: run wtk1 (2026-11-22) had it foreground from the start, and five keys
        // sent by ydotool never reached it.
        static int s_wasForeground = -1;
        if (const int is = ours ? 1 : 0; is != s_wasForeground) {
            s_wasForeground = is;
            REX::INFO("weapon test: the game's window {} the foreground window{}", is ? "is" : "isn't", is ? " (its keys are read)" : " (another window, or the NOK window, is)");
        }
        if (ours)
            if (auto* ui = RE::UI::GetSingleton(); ui && menus::IsOpen(ui, RE::BSFixedString("Console"))) ours = false;
        for (auto& k : s_keys) {
            const bool down = ours && k.vk && (::GetAsyncKeyState(k.vk) & 0x8000) != 0;
            if (!L::PressEdge(down, k.was)) continue;
            const Action a = k.action;
            REX::INFO("weapon test: key {} pressed", k.name);
            if (auto* task = F4SE::GetTaskInterface()) task->AddTask([a, fg] { Act(a, {}, true, fg); });
        }
    }

    std::string Command(std::string_view a_args)
    {
        std::string args(config::trim(a_args));
        const auto space = args.find(' ');
        const std::string verb = args.substr(0, space);
        const std::string rest = space == std::string::npos ? std::string() : std::string(config::trim(std::string_view(args).substr(space + 1)));
        if (verb == "scope") return Act(Action::Scope, {}, false, nullptr);
        if (verb == "magazine" || verb == "mag") return Act(Action::Magazine, {}, false, nullptr);
        if (verb == "weapon" || verb == "next") return Act(Action::Weapon, {}, false, nullptr);
        if (verb == "ok") return Act(Action::Ok, rest, false, nullptr);
        if (verb == "nok") return Act(Action::Nok, rest, false, nullptr);
        if (verb == "ammo") return Act(Action::Ammo, {}, false, nullptr);
        if (verb == "start") return Act(Action::Start, {}, false, nullptr);
        if (verb == "close") return Act(Action::Close, {}, false, nullptr);
        if (verb == "again") {   // what's in hand built again, the same config: a new copy each time
            if (!GetSettings().weaponTest) return "[WeaponTest] bEnabled is off";
            if (g_gun < 0) return "nothing built yet";
            const bool built = BuildNow();
            Publish();
            return built ? "built again" : "not built: " + g_busy;
        }
        if (verb == "window") return Act(Action::Nok, rest, true, ::GetForegroundWindow());   // NOK with the window, as the key
        if (verb == "fill") {   // the open NOK window's box given this text and its OK pressed, as typing and Enter would: a harness has no keyboard
            HWND wnd = g_noteWnd.load();
            if (!wnd) return "no NOK window open";
            ::SendMessageW(::GetDlgItem(wnd, kEditId), WM_SETTEXT, 0, reinterpret_cast<LPARAM>(Wide(rest).c_str()));
            ::PostMessageW(wnd, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), reinterpret_cast<LPARAM>(::GetDlgItem(wnd, IDOK)));
            return "the NOK window given '" + rest + "' and its OK pressed";
        }
        if (verb == "queue") {
            if (!GetSettings().weaponTest) return "[WeaponTest] bEnabled is off";
            List();
            ReadResults();
            ReadQueue(true);
            Publish();
            return std::format("{} configs queued", g_queue.size());
        }
        if (verb == "gun") {
            if (!GetSettings().weaponTest) return "[WeaponTest] bEnabled is off";
            if (!List()) return "no guns found";
            ReadResults();
            ReadQueue();
            // plugin|id, or the form ID in hex: [Debug] sTimedCommands splits at |.
            int found = -1;
            if (const auto at = g_gunByKey.find(L::NormalKey(rest)); at != g_gunByKey.end()) found = at->second;
            else if (rest.find('|') == std::string::npos) {
                std::uint32_t id = 0;
                const auto [end, ec] = std::from_chars(rest.data(), rest.data() + rest.size(), id, 16);
                for (int i = 0; ec == std::errc{} && end == rest.data() + rest.size() && i < static_cast<int>(g_guns.size()); ++i)
                    if (g_guns[i].form == id) found = i;
            }
            if (found < 0) return "no gun " + rest + " in the catalog";
            g_engaged = true;
            NoteSeen();
            g_gun = g_byNameAt = found;
            g_scope = g_mag = 0;
            g_queueId.clear();
            g_byTool = false;
            const bool built = BuildNow();
            Publish();
            return built ? "built " + g_guns[g_gun].name : "not built: " + g_busy;
        }
        return "unknown: ngvr.wt scope|magazine|weapon|ok [note]|nok [note]|ammo|window|fill note|start|close|again|queue|gun plugin|id";
    }

    bool Current(Status& a_out)
    {
        if (!GetSettings().weaponTest || !g_engaged.load()) return false;
        std::scoped_lock l(g_statusMutex);
        if (g_status.lines.empty()) return false;
        a_out = g_status;
        return true;
    }

    bool Pose(const Frame& a_frame, int a_eyeIndex, float a_width, float a_height, ui::PanelPose& a_out)
    {
        // As subtitles::Pose, with a lag of its own: the subtitles' is stepped once a frame by theirs.
        static subtitles::Lag s_lag;
        static Clock::time_point s_lagAt{};
        if (!a_frame.head.valid) return false;
        const auto& s = GetSettings();
        const auto headPos = PosOf(a_frame.head);
        const auto f = math::Mul(MatOf(a_frame.head), math::Vec3{ 0, 0, -1 });
        if (a_eyeIndex == 0 || !s_lag.set) {
            const auto now = Clock::now();
            if (s_lag.set && now - s_lagAt > std::chrono::seconds(1)) s_lag.set = false;
            const float dt = s_lag.set ? std::chrono::duration<float>(now - s_lagAt).count() : 0.0f;
            s_lagAt = now;
            if (std::abs(f.x) + std::abs(f.z) > 1e-4f)
                subtitles::StepLag(s_lag, std::atan2(f.x, -f.z), math::Rad(s.subtitlesLagMin), math::Rad(s.subtitlesLagMax), math::Rad(s.subtitlesLagAccel),
                    math::Rad(s.subtitlesLagSpeed), dt);
        }
        const float c = std::cos(s_lag.yaw), sn = std::sin(s_lag.yaw);
        math::Mat3 frameRot{};
        frameRot.m[0][0] = c;   frameRot.m[2][0] = sn;
        frameRot.m[1][1] = 1;
        frameRot.m[0][2] = -sn; frameRot.m[2][2] = c;
        const auto& m = s.weaponTestMount;
        a_out = handhud::PieceOn(headPos, frameRot, handhud::Mount{ m[0], m[1], m[2], m[3], m[4], m[5] }, a_width, a_height);
        return true;
    }
}
