// WeaponTestTests.cpp - [WeaponTest]'s keys by name, the options' labels and cycling, the results file written and read back, the
// queue read with its problems named, what's next in it, and the panel's lines.
#include "WeaponTestLogic.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
using namespace ngvr::weapontest::logic;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {   // Keys by name.
        CHECK(VirtualKeyOf("Insert") == 0x2D);
        CHECK(VirtualKeyOf("Pause") == 0x13);   // [WeaponTest] sKeyClose's default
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
        CHECK(text.find("asked") == std::string::npos);   // written only for a config with other mods
        Result other = r;
        other.asked = { "fallout4.esm|047a8d" };
        const auto otherText = ResultJson(other);
        CHECK(otherText.ends_with(",\n   \"asked\": [\"fallout4.esm|047a8d\"]}"));
        const auto otherBack = ParseResults("[" + otherText + "]", why, skipped);
        CHECK(otherBack.size() == 1 && otherBack[0].asked == other.asked && otherBack[0].mods == r.mods);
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
            {"id": "q4", "weapon": "DLCRobot.esm|0001", "mods": ["Fallout4.esm|47A8D", 3, "", "fallout4.esm|047a8d", "DLCRobot.esm|0x0B"],
                "give": ["Weaponsmith Extended 2.esp|8B061"]}]})", why, problems);
        CHECK(why.empty());
        CHECK(q.size() == 3);
        CHECK(q[0].mods.empty());
        CHECK((q[2].mods == std::vector<std::string>{ "fallout4.esm|047a8d", "dlcrobot.esm|00000b" }));   // made as NGVR's keys, once each
        CHECK(q[0].give.empty() && (q[2].give == std::vector<std::string>{ "weaponsmith extended 2.esp|08b061" }));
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
        // Melee weapons and explosives are passed over by the key's walk and its resume.
        guns[3].kind = "melee";
        guns[4].kind = "explosive";
        CHECK(ResumeGun(guns, { result("g1", ""), result("g2", "") }) == 5);
        CHECK(NextGunByName(guns, 2) == 5);
        CHECK(NextGunByName(guns, 5) == 0);
        CHECK(NextGunByName(guns, -1) == 0);
        guns[0].kind = "melee";
        CHECK(NextGunByName(guns, -1) == 1);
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
        s.also = "Suppressor, Long Barrel";
        lines = StatusLines(s);
        CHECK(lines[3] == "Also: Suppressor, Long Barrel" && lines[4] == "Queue q1: eyepiece");
    }
    // The desktop tool's files: tests/data holds a command as tools/wtdesk writes it and a status as the game writes it; the tool's own
    // test (tools/wtdesk/test_wtdesk.py) writes the first and reads the second, so the two sides are held to the same text.
    const auto readData = [](const char* a_name) {
        std::ifstream in(std::string(NGVR_SOURCE_DIR "/tests/data/") + a_name, std::ios::binary);
        std::ostringstream ss;
        ss << in.rdbuf();
        return ss.str();
    };
    {   // The command file read.
        std::string why;
        const auto c = ParseCommand(readData("wtdesk-command.json"), why);
        CHECK(c && why.empty());
        CHECK(c->ping == 1795920000500.0 && c->serial == 1795920000123.0);
        CHECK(c->verb == "verdict" && c->id == "desk-1129-140501" && c->weapon == "fallout4.esm|004822");
        CHECK(c->verdict == "NOK");
        CHECK(c->note == "the magazine sits \"inside\" the grip\nsecond line, \xC3\xBC");
        CHECK(c->ammo == 50);
        // Done once, and only when asked after the game started.
        CHECK(CommandIsNew(*c, 1795919000000.0, 0));
        CHECK(!CommandIsNew(*c, 1795919000000.0, c->serial));
        CHECK(!CommandIsNew(*c, 1795920000124.0, 0));   // left from before the game started
        auto ping = *c;
        ping.verb.clear();
        CHECK(!CommandIsNew(ping, 0, 0));                // a ping alone does nothing
        // The tool's there for 6 s after its last ping, and not on a ping from before the game started.
        CHECK(ToolPresent(c->ping, c->ping + 5999, 1795919000000.0));
        CHECK(!ToolPresent(c->ping, c->ping + 6001, 1795919000000.0));
        CHECK(!ToolPresent(c->ping, c->ping + 10, c->ping + 1));
        // Keys made as NGVR's; ammo out of range or missing left at the INI's.
        const auto k = ParseCommand(R"({"do": "build", "weapon": "Fallout4.esm|4822", "ammo": -3})", why);
        CHECK(k && k->weapon == "fallout4.esm|004822" && k->ammo == -1 && k->serial == 0);
        // An explosive's count apart from the rounds, 1 to 100; out of range left at 10's -1.
        const auto x = ParseCommand(R"({"do": "next", "ammo": 100, "count": 10})", why);
        CHECK(x && x->ammo == 100 && x->count == 10);
        CHECK(ParseCommand(R"({"do": "again", "count": 0})", why)->count == -1);
        CHECK(ParseCommand(R"({"do": "again", "count": 101})", why)->count == -1);
        // Another kind of ammo to give, as the status offers it; none, the gun's own.
        CHECK(ParseCommand(R"({"do": "ammo", "ammo": 50, "ammoForm": "LoadsOfAmmo.esm|B61"})", why)->ammoForm == "loadsofammo.esm|000b61");
        CHECK(ParseCommand(R"({"do": "ammo", "ammo": 50})", why)->ammoForm.empty());
        CHECK(!ParseCommand("[1]", why) && why == "the command file isn't an object");
        CHECK(!ParseCommand("{\"do\": ", why) && !why.empty());
    }
    {   // The status file written.
        DeskStatus s;
        s.time = 1795920001000.0;
        s.started = 1795919000000.0;
        s.done = s.answered = 1795920000123.0;
        s.answer = "NOK recorded as r1795920000200-508";
        s.engaged = true;
        s.pending = 3;
        s.queue = "desk-1129-140501";
        s.weapon = "fallout4.esm|004822";
        s.name = "10mm Pistol";
        s.scopeName = "none";
        s.magazine = "fallout4.esm|18e5a8";
        s.magazineName = "Large Magazine";
        s.byTool = true;
        s.readDone = true;
        s.read = { "fallout4.esm|18e5a8", "fallout4.esm|047a8d" };
        s.asked = { "fallout4.esm|047a8d" };
        s.capacity = 24;
        s.matched = false;
        s.differs = "BUILD DIFFERS: no Reflex \"Sight\" on it";
        s.ammoName = "10mm Round";
        s.carried = 124;
        s.kinds = { { "fallout4.esm|01f276", "10mm Round", 124, true }, { "loadsofammo.esm|000b61", "10mm \"Hollow Point\"", 0, false } };
        s.panel = { "Weapon test 3/242: 10mm Pistol", "Scope 1/5: none" };
        const std::string text = StatusJson(s);
        if (text != readData("wtdesk-status.json")) std::printf("%s", text.c_str());
        CHECK(text == readData("wtdesk-status.json"));
        std::string why;
        CHECK(ngvr::mcm::ParseJson(text, why) && why.empty());
    }
    {   // Results another wrote put together with the game's: the file's order, the game's own version of an entry, then the game's new.
        Result a, b, c, b2;
        a.id = "a";
        b.id = "b";
        b.note = "from the file";
        b2 = b;
        b2.note = "the game's note";
        c.id = "c";
        Result t;
        t.id = "t";   // the tool's, with the game shut
        int added = 0;
        const auto merged = MergeResults({ a, b2, c }, { a, b, t }, added);
        CHECK(added == 1);
        CHECK(merged.size() == 4);
        CHECK(merged[0].id == "a" && merged[1].id == "b" && merged[2].id == "t" && merged[3].id == "c");
        CHECK(merged[1].note == "the game's note");
        CHECK(MergeResults({ a }, {}, added).size() == 1 && added == 0);
        CHECK(MergeResults({}, { a, a }, added).size() == 1 && added == 1);   // an id twice in the file kept once
        // A verdict the tool wrote with the game shut, as test_wtdesk.py writes it: read, and kept when the game saves its own.
        std::string why;
        int skipped = 0;
        const auto tool = ParseResults(readData("wtdesk-results.json"), why, skipped);
        CHECK(why.empty() && skipped == 0 && tool.size() == 1);
        CHECK(tool[0].queue == "desk-1129-144000" && tool[0].verdict == "OK" && tool[0].build == "wtdesk, the game shut");
        CHECK(tool[0].magazineName == "Standard Magazine" && tool[0].capacity == -1 && tool[0].matched && tool[0].mods.empty());
        CHECK((tool[0].asked == std::vector<std::string>{ "fallout4.esm|047a8d" }));
        CHECK(DoneIds(tool).contains("desk-1129-144000"));
        const auto both = MergeResults({ a }, tool, added);
        CHECK(added == 1 && both.size() == 2 && both[0].id == tool[0].id && both[1].id == "a");
    }
    std::printf("WeaponTestTests passed\n");
    return 0;
}
