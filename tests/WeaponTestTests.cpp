// WeaponTestTests.cpp - [WeaponTest]'s keys by name, the options' labels and cycling, the results file written and read back, the
// queue read with its problems named, what's next in it, and the panel's lines.
#include "WeaponTestLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::weapontest::logic;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {   // Keys by name.
        CHECK(VirtualKeyOf("Insert") == 0x2D);
        CHECK(VirtualKeyOf(" page up ") == 0x21);
        CHECK(VirtualKeyOf("PageDown") == 0x22);
        CHECK(VirtualKeyOf("Delete") == 0x2E);
        CHECK(VirtualKeyOf("End") == 0x23);
        CHECK(VirtualKeyOf("Home") == 0x24);
        CHECK(VirtualKeyOf("F1") == 0x70);
        CHECK(VirtualKeyOf("f12") == 0x7B);
        CHECK(VirtualKeyOf("F25") == 0);
        CHECK(VirtualKeyOf("k") == 'K');
        CHECK(VirtualKeyOf("7") == '7');
        CHECK(VirtualKeyOf("Numpad3") == 0x63);
        CHECK(VirtualKeyOf("0x2d") == 0x2D);
        CHECK(VirtualKeyOf("45") == 45);
        CHECK(VirtualKeyOf("nonsense") == 0);
        CHECK(VirtualKeyOf("") == 0);
        CHECK(!KeyAllowed(VirtualKeyOf("F5")));   // quicksave
        CHECK(!KeyAllowed(VirtualKeyOf("F9")));   // quickload
        CHECK(!KeyAllowed(0));
        CHECK(KeyAllowed(VirtualKeyOf("Insert")));
        bool was = false;
        CHECK(PressEdge(true, was));
        CHECK(!PressEdge(true, was));
        CHECK(!PressEdge(false, was));
        CHECK(PressEdge(true, was));
    }
    {   // Labels: the name, the editor ID beside a name another option shares, "none" for the empty one; cycling round.
        const std::vector<Option> scopes{ { "Fallout4.esm|0a", "Short Scope", "mod_10mm_Scope_Short", 10 },
            { "Fallout4.esm|0b", "Reflex Sight", "mod_10mm_Scope_ReflexA", 11 },
            { "Fallout4.esm|0c", "Reflex Sight", "mod_10mm_Scope_ReflexB", 12 }, { "Fallout4.esm|0d", "", "mod_Unnamed", 13 } };
        CHECK(Label(scopes[0], scopes) == "Short Scope");
        CHECK(Label(scopes[1], scopes) == "Reflex Sight (mod_10mm_Scope_ReflexA)");
        CHECK(Label(scopes[3], scopes) == "mod_Unnamed");
        CHECK(Label(Option{}, scopes) == "none");
        const std::vector<Option> noEdid{ { "Fallout4.esm|0e", "Reflex Sight", "", 14 }, { "Fallout4.esm|0f", "Reflex Sight", "", 15 } };
        CHECK(Label(noEdid[1], noEdid) == "Reflex Sight (Fallout4.esm|0f)");
        CHECK(IndexOf(scopes, "Fallout4.esm|0c") == 2);
        CHECK(IndexOf(scopes, "x") == -1);
        CHECK(Next(0, 4) == 1);
        CHECK(Next(3, 4) == 0);
        CHECK(Next(-1, 4) == 0);
        CHECK(Next(0, 0) == 0);
        Gun g;
        g.scopes = scopes;
        g.magazines = { Option{}, Option{} };
        CHECK(Combinations(g) == 8);
        g.magazines.clear();
        CHECK(Combinations(g) == 4);
    }
    {   // Keys as NGVR writes them.
        CHECK(NormalKey("Fallout4.esm|004822") == "fallout4.esm|004822");
        CHECK(NormalKey(" DLCNukaWorld.esm | 0x0A2B ") == "dlcnukaworld.esm|000a2b");
        CHECK(NormalKey("fallout4.esm|4822") == "fallout4.esm|004822");
        CHECK(NormalKey("fallout4.esm|zz") == "fallout4.esm|zz");
        CHECK(NormalKey("") == "");
        CHECK(NormalKey("nobar") == "nobar");
    }
    {   // Escaping.
        CHECK(Escape("a\"b\\c\nd") == "a\\\"b\\\\c\\nd");
        CHECK(Escape(std::string(1, '\x01')) == "\\u0001");
    }
    {   // The results file round trip, the note and the queue id kept; an unreadable entry skipped and counted.
        Result r;
        r.id = "r1";
        r.time = "2026-11-22 16:00:00";
        r.build = "abc1234";
        r.queue = "q1";
        r.weapon = "Fallout4.esm|004822";
        r.weaponName = "10mm Pistol";
        r.scope = "Fallout4.esm|0a";
        r.scopeName = "Short Scope";
        r.magazine = "";
        r.magazineName = "none";
        r.verdict = "NOK";
        r.note = "the magazine sits \"inside\" the grip\nsecond line";
        r.mods = { "Fallout4.esm|0a", "Fallout4.esm|0b" };
        r.capacity = 12;
        r.matched = false;
        Result ok = r;
        ok.id = "r2";
        ok.queue.clear();
        ok.verdict = "OK";
        ok.note.clear();
        ok.matched = true;
        const std::string text = ResultsJson({ r, ok });
        std::string why;
        int skipped = 0;
        const auto back = ParseResults(text, why, skipped);
        CHECK(why.empty());
        CHECK(skipped == 0);
        CHECK(back.size() == 2);
        CHECK(back[0].note == r.note);
        CHECK(back[0].queue == "q1");
        CHECK(back[0].mods.size() == 2 && back[0].mods[1] == "Fallout4.esm|0b");
        CHECK(back[0].capacity == 12);
        CHECK(!back[0].matched);
        CHECK(back[1].matched);
        CHECK(back[1].verdict == "OK");
        CHECK(ResultsJson(back) == text);
        const auto done = DoneIds(back);
        CHECK(done.size() == 1 && done.contains("q1"));
        // A verdict: by queue id for a queued config, by parts for any other.
        CHECK(HasVerdict(back, back[0].weapon, back[0].scope, back[0].magazine, ""));
        CHECK(HasVerdict(back, "other", "", "", "q1"));
        CHECK(!HasVerdict(back, back[0].weapon, back[0].scope, back[0].magazine, "q9"));
        CHECK(!HasVerdict(back, "other", back[0].scope, back[0].magazine, ""));
        CHECK(ParseResults("[{\"id\": \"a\"}, 3, {\"verdict\": \"OK\"}]", why, skipped).size() == 1 && skipped == 2);
        CHECK(ParseResults("  \n", why, skipped).empty());
        CHECK(ResultsJson({}) == "[]\n");
        why.clear();
        CHECK(ParseResults("{\"id\": 1}", why, skipped).empty() && !why.empty());
    }
    {   // The queue: problems named, the rest kept; a bare list as good as "configs".
        std::string why;
        std::vector<std::string> problems;
        const auto q = ParseQueue(R"({"configs": [
            {"id": "q1", "weapon": "Fallout4.esm|004822", "scope": "Fallout4.esm|0a", "why": "the short scope's eyepiece"},
            {"id": "q2", "weapon": "Fallout4.esm|004822", "magazine": "Fallout4.esm|0f"},
            {"weapon": "Fallout4.esm|004822"},
            {"id": "q1", "weapon": "x"},
            {"id": "q3"},
            "text",
            {"id": "q4", "weapon": "DLCRobot.esm|0001"}]})", why, problems);
        CHECK(why.empty());
        CHECK(q.size() == 3);
        CHECK(q[0].why == "the short scope's eyepiece");
        CHECK(q[0].weapon == "fallout4.esm|004822" && q[0].scope == "fallout4.esm|00000a");
        CHECK(q[1].scope.empty() && q[1].magazine == "fallout4.esm|00000f");
        CHECK(problems.size() == 4);
        CHECK(problems[0] == "entry 3 has no id");
        CHECK(problems[1] == "entry 4 repeats the id q1");
        CHECK(problems[2] == "entry 5 has no weapon");
        CHECK(problems[3] == "entry 6 isn't an object");
        problems.clear();
        CHECK(ParseQueue(R"([{"id": "a", "weapon": "w"}])", why, problems).size() == 1);
        CHECK(ParseQueue(R"({"other": 1})", why, problems).empty() && why == "the queue file has no \"configs\" list");
        // What's next: the first not done after the one given, wrapping round; -1 when all are done.
        std::set<std::string> doneIds{ "q1" };
        CHECK(NextPending(q, doneIds, "") == 1);
        CHECK(NextPending(q, doneIds, "q2") == 2);
        CHECK(NextPending(q, doneIds, "q4") == 1);
        CHECK(PendingCount(q, doneIds) == 2);
        doneIds = { "q1", "q2", "q4" };
        CHECK(NextPending(q, doneIds, "") == -1);
        CHECK(PendingCount(q, doneIds) == 0);
    }
    {   // Where a new session's next-gun key starts: after the last verdict given by name, the first gun with none.
        std::vector<Gun> guns(6);
        for (int i = 0; i < 6; ++i) guns[i].key = "g" + std::to_string(i);
        const auto result = [](const char* a_weapon, const char* a_queue) { Result r; r.weapon = a_weapon; r.queue = a_queue; return r; };
        CHECK(ResumeGun(guns, {}) == -1);
        CHECK(ResumeGun(guns, { result("g3", "q1") }) == -1);                                     // from the queue only
        CHECK(ResumeGun(guns, { result("g1", ""), result("g2", "") }) == 3);
        CHECK(ResumeGun(guns, { result("g1", ""), result("g2", ""), result("g3", "q1") }) == 4);   // g3 judged from the queue: passed
        CHECK(ResumeGun(guns, { result("g2", ""), result("g1", "") }) == 3);                      // the last given, not the furthest
        CHECK(ResumeGun(guns, { result("g0", ""), result("g4", ""), result("g5", "") }) == 1);    // round to the start
        CHECK(ResumeGun(guns, { result("g9", ""), result("g4", "") }) == 5);
        CHECK(ResumeGun(guns, { result("g4", ""), result("g9", "") }) == 5);                      // a gun gone from the catalog: the one before
        CHECK(ResumeGun(guns, { result("g0", ""), result("g1", ""), result("g2", ""), result("g3", ""), result("g4", ""), result("g5", "") }) == -1);
    }
    {   // The panel's lines.
        Shown s;
        s.gunName = "10mm Pistol";
        s.gunAt = 3;
        s.guns = 140;
        s.scope = "Short Scope";
        s.scopeAt = 2;
        s.scopes = 5;
        s.magazine = "Large Magazine";
        s.magazineAt = 1;
        s.magazines = 3;
        s.pending = 2;
        s.last = "OK";
        s.keys = "Ins scope";
        auto lines = StatusLines(s);
        CHECK(lines.size() == 6);
        CHECK(lines[0] == "Weapon test 3/140: 10mm Pistol");
        CHECK(lines[1] == "Scope 2/5: Short Scope");
        CHECK(lines[2] == "Magazine 1/3: Large Magazine");
        CHECK(lines[3] == "2 queued to test");
        CHECK(lines[4] == "Last: OK");
        s.queueId = "q1";
        s.queueWhy = "eyepiece";
        s.read = "the game's copy differs: scope Reflex Sight";
        lines = StatusLines(s);
        CHECK(lines[3] == "Queue q1: eyepiece");
        CHECK(lines[5] == "the game's copy differs: scope Reflex Sight");
    }
    std::printf("WeaponTestTests passed\n");
    return 0;
}
