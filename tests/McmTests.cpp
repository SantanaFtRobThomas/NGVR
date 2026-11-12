// McmTests.cpp - McmLogic.h: MCM's config.json, its INI files and translations, read and written as the MCM tab does. The fixtures are
// written here for the tests, in the shapes the installed mods' files have (FallUI's, FIS's, XDI's), not copied from them.
#include "McmLogic.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace ngvr::mcm;

#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {   // JSON: objects keep their order; escapes, \u with a surrogate pair, numbers, true/false/null; comments and a trailing comma pass.
        std::string why;
        const auto j = ParseJson("\xEF\xBB\xBF{ // a note\n \"b\": 1, \"a\": [true, false, null, -2.5e1], \"s\": \"x\\\"\\u00e9\\ud83d\\ude00\", /* c */ \"z\": {},}", why);
        CHECK(j && j->kind == Json::Kind::Object);
        CHECK(j->fields.size() == 4 && j->fields[0].first == "b" && j->fields[1].first == "a");
        CHECK(j->get("a")->items.size() == 4 && j->get("a")->items[0].b && j->get("a")->items[3].n == -25.0);
        CHECK(j->text("s") == "x\"\xC3\xA9\xF0\x9F\x98\x80");
        CHECK(j->number("b") == 1.0 && !j->number("s"));
        CHECK(j->get("b")->truthy() && !j->get("z")->truthy());
        // Errors say where.
        CHECK(!ParseJson("{\"a\": [1, 2}", why) && why.find("line 1") != std::string::npos);
        CHECK(!ParseJson("{\"a\": 1} x", why));
        CHECK(!ParseJson("\"open", why));
        std::string deep(100, '[');
        CHECK(!ParseJson(deep, why) && why.find("64") != std::string::npos);
    }
    {   // Text: UTF-16 little-endian with its mark round-trips byte for byte, a non-ASCII and an astral character too; UTF-8 with
        // and without its mark keeps it.
        const std::string utf16("\xFF\xFE" "[\0A\0]\0\r\0\n\0k\0=\0\xE9\0\x3D\xD8\x00\xDE", 2 + 2 * 10);
        const auto t = Decode(utf16);
        CHECK(t.encoding == Encoding::Utf16Le && t.utf8 == "[A]\r\nk=\xC3\xA9\xF0\x9F\x98\x80");
        CHECK(Encode(t.utf8, t.encoding) == utf16);
        const auto bom = Decode("\xEF\xBB\xBFx=1");
        CHECK(bom.encoding == Encoding::Utf8Bom && bom.utf8 == "x=1" && Encode(bom.utf8, bom.encoding) == "\xEF\xBB\xBFx=1");
        const auto plain = Decode("x=1");
        CHECK(plain.encoding == Encoding::Utf8 && Encode(plain.utf8, plain.encoding) == "x=1");
        // A lone surrogate doesn't come back the same: the caller's round-trip check refuses to write it.
        const std::string lone("\xFF\xFE" "a\0\x00\xD8", 6);
        CHECK(Encode(Decode(lone).utf8, Encoding::Utf16Le) != lone);
    }
    {   // INI read as MCM's: comments only at a line's start, "a ; b" all value, the first of a key set twice, spaces round '='.
        const auto v = ReadIni("; top\r\n[ItemSorter]\r\nsTag = Auto-detect.xml\r\n[Main]\r\nsFormat=$prompt &#187; $text\r\nbX=1\r\nbX=0\r\n# note\r\n");
        CHECK(v.at("itemsorter.stag") == "Auto-detect.xml");
        CHECK(v.at("main.sformat") == "$prompt &#187; $text");
        CHECK(v.at("main.bx") == "1");
        CHECK(v.size() == 3);
    }
    {   // INI written: one value changed and every other byte kept; a key set twice changed in both; a new key after its section's last;
        // a new section at the end with the file's line ending; an empty file gets CRLF.
        const std::string text = "; FallUI\r\n[Pipboy]\r\nbShowButtonHintBar = 1\r\n\r\n[Settings]\r\niDateFormat=0\r\n";
        const auto a = SetIni(text, "Pipboy", "bShowButtonHintBar", "0");
        CHECK(a && *a == "; FallUI\r\n[Pipboy]\r\nbShowButtonHintBar = 0\r\n\r\n[Settings]\r\niDateFormat=0\r\n");
        CHECK(SetIni(text, "settings", "IDATEFORMAT", "0") == text);   // the same value: the same bytes
        const auto b = SetIni(text, "Pipboy", "bFixedTabs", "1");
        CHECK(b && *b == "; FallUI\r\n[Pipboy]\r\nbShowButtonHintBar = 1\r\nbFixedTabs=1\r\n\r\n[Settings]\r\niDateFormat=0\r\n");
        const auto c = SetIni(text, "Itemcard", "iWidth", "300");
        CHECK(c && *c == text + "[Itemcard]\r\niWidth=300\r\n");
        const auto d = SetIni("[A]\nk=1\nk=2\n", "A", "k", "3");
        CHECK(d && *d == "[A]\nk=3\nk=3\n");
        const auto e = SetIni("", "DialogueMenu", "bWrapText", "0");
        CHECK(e && *e == "[DialogueMenu]\r\nbWrapText=0\r\n");
        const auto f = SetIni("[A]\r\nk=\r\n", "A", "k", "5");
        CHECK(f && *f == "[A]\r\nk=5\r\n");
        // A key in another section of the same name isn't touched; a value with a line break or edge spaces is refused.
        CHECK(*SetIni("[A]\nk=1\n[B]\nk=1\n", "B", "k", "2") == "[A]\nk=1\n[B]\nk=2\n");
        CHECK(!SetIni(text, "Pipboy", "x", "a\nb") && !SetIni(text, "Pipboy", "x", " a"));
        // A comment line that looks like a setting isn't one.
        CHECK(*SetIni("[A]\n;k=1\nk=1\n", "A", "k", "2") == "[A]\n;k=1\nk=2\n");
    }
    {   // Translations: "$Key<TAB>words" lines, CRLF; a whole-text key, keys within a text, a key not found shown plainly.
        const auto w = ReadTranslations("$Interface\tInterface\r\n$Show_hint\tShow button hint bar\r\nnot a line\r\n$Default\tDefault\r\n");
        CHECK(w.size() == 3);
        CHECK(Translate("$Show_hint", w) == "Show button hint bar");
        CHECK(Translate("$show_HINT", w) == "Show button hint bar");
        CHECK(Translate("${Interface}: x (${Default}: 5%)", w) == "Interface: x (Default: 5%)");
        CHECK(Translate("$Not_there", w) == "Not there");
        CHECK(Translate("Plain $5 text", w) == "Plain $5 text");
        CHECK(Translate("  - ${Missing_one}", w) == "  - Missing one");
    }
    {   // HTML as plain text.
        CHECK(PlainText("<font size='30'><p align='center'>FallUI - Inventory</p></font>") == "FallUI - Inventory");
        CHECK(PlainText("a<br>b &amp; c &#187; d &#x41;</p>") == "a\nb & c \xC2\xBB d A");
        CHECK(PlainText("x &bogus; y") == "x &bogus; y");
    }
    {   // A config: the main content and pages, ids into key and section, value options, groups.
        std::string why;
        const auto j = ParseJson(R"({
            "modName": "Test", "displayName": "Test Mod", "minMcmVersion": 1, "pluginRequirements": ["Test.esp"],
            "content": [
                {"type": "text", "text": "<b>Hi</b>", "html": 1},
                {"type": "spacer", "numLines": 2},
                {"id": "bOn:Main", "type": "switcher", "text": "On", "help": "Turns it on", "valueOptions": {"sourceType": "ModSettingBool"}, "groupControl": 1},
                {"id": "fLevel:Main", "type": "slider", "text": "$Level", "valueOptions": {"sourceType": "ModSettingFloat", "min": 0, "max": 100, "step": 0.1}, "groupCondition": 1},
                {"type": "image", "libName": "Test", "className": "Pic"},
                {"id": "x:Main", "type": "switcher", "valueOptions": {"sourceType": "GlobalValue", "sourceForm": "Test.esp|800"}}
            ],
            "pages": [
                {"pageDisplayName": "Lists", "content": [
                    {"id": "iMode:Lists", "type": "dropdown", "text": "Mode", "valueOptions": {"sourceType": "ModSettingInt", "options": ["Auto", "Custom", "Other"]}, "groupControl": 4},
                    {"id": "sRule:Lists", "type": "textinput", "valueOptions": {"sourceType": "ModSettingString"}, "groupCondition": {"AND": [4]}},
                    {"id": "sFile:Lists", "type": "dropdownFiles", "valueOptions": {"sourceType": "ModSettingString", "path": "data\\Interface\\X", "mask": "(W)*.xml"}},
                    {"type": "hotkey", "id": "Key"},
                    {"id": "noColon", "type": "switcher", "valueOptions": {"sourceType": "ModSettingBool"}}
                ]}
            ]
        })", why);
        CHECK(j);
        const auto c = ConfigOf(*j, why);
        CHECK(c && c->modName == "Test" && c->displayName == "Test Mod" && c->plugins.size() == 1);
        CHECK(c->pages.size() == 2 && c->pages[0].name == "Test Mod" && c->pages[1].name == "Lists");
        const auto& m = c->pages[0].items;
        CHECK(m.size() == 6);
        CHECK(m[0].control == Control::Text && m[0].html);
        CHECK(m[1].control == Control::Spacer && m[1].lines == 2);
        CHECK(m[2].control == Control::Switcher && m[2].key == "bOn" && m[2].section == "Main" && m[2].source == Source::ModBool && m[2].groupControl == 1);
        CHECK(m[3].control == Control::Slider && m[3].source == Source::ModFloat && *m[3].max == 100.0 && std::fabs(*m[3].step - 0.1) < 1e-9);
        CHECK(m[3].condition.op == Condition::Op::Any && m[3].condition.groups == std::vector<int>{ 1 });
        CHECK(m[4].control == Control::Image);
        CHECK(m[5].source == Source::Other && m[5].sourceType == "GlobalValue");
        const auto& l = c->pages[1].items;
        CHECK(l[0].control == Control::Dropdown && l[0].options.size() == 3 && l[0].source == Source::ModInt);
        CHECK(l[1].condition.op == Condition::Op::All && l[1].condition.groups == std::vector<int>{ 4 });
        CHECK(l[2].control == Control::DropdownFiles && l[2].path == "data\\Interface\\X" && l[2].mask == "(W)*.xml");
        CHECK(l[3].control == Control::Hotkey && l[3].source == Source::None);
        CHECK(l[4].source == Source::Other);   // a mod setting without "key:section"
        // Groups from values: a switch on, a dropdown on any choice but the first.
        const auto groups = Groups(c->pages[1], [](const Item& a_it) { return a_it.key == "iMode" ? std::string("2") : std::string("0"); });
        CHECK(groups.at(4));
        CHECK(!Groups(c->pages[1], [](const Item&) { return std::string("0"); }).at(4));
        CHECK(!ConfigOf(*ParseJson("{\"content\": []}", why), why) && why == "no modName");
        // modName names the file written: one plain name only.
        for (const char* bad : { "..", ".", "a/b", "a\\b", "..\\..\\x", "C:x", "x.", "x ", "a|b", "a*b", "a?b", "a<b", "a\"b" }) {
            CHECK(!PlainFileName(bad));
            Json o{ Json::Kind::Object };
            Json name{ Json::Kind::String };
            name.s = bad;
            o.fields.emplace_back("modName", name);
            CHECK(!ConfigOf(o, why) && why.find("isn't a plain file name") != std::string::npos);
        }
        CHECK(PlainFileName("FallUI") && PlainFileName("FIS") && PlainFileName("FallUIHUD-Layout-Export") && PlainFileName("Mod v1.2"));
    }
    {   // Conditions: a number, a list (any), OR, AND, ONLY; a group nothing sets is off.
        std::string why;
        const auto cond = [&](const char* a_json) { return ConditionOf(*ParseJson(a_json, why)); };
        const std::map<int, bool> on{ { 1, true }, { 2, false }, { 3, true } };
        CHECK(Shown(cond("1"), on) && !Shown(cond("2"), on) && !Shown(cond("99"), on));
        CHECK(Shown(cond("[2, 3]"), on) && Shown(cond("{\"OR\": [2, 1]}"), on));
        CHECK(Shown(cond("{\"AND\": [1, 3]}"), on) && !Shown(cond("{\"AND\": [1, 2]}"), on));
        CHECK(!Shown(cond("{\"ONLY\": [1]}"), on) && Shown(cond("{\"ONLY\": [1, 3]}"), on));
        CHECK(Shown(cond("{}"), on) && Shown(Condition{}, on));
    }
    {   // Numbers: as the file should have them.
        CHECK(NumberText(42.4, Source::ModInt, std::nullopt, "5") == "42");
        CHECK(NumberText(5.25, Source::ModFloat, 0.1, "5") == "5.3" || NumberText(5.25, Source::ModFloat, 0.1, "5") == "5.2");
        CHECK(NumberText(40, Source::ModFloat, std::nullopt, "40") == "40");
        CHECK(NumberText(40, Source::ModFloat, std::nullopt, "40.0") == "40.0");
        CHECK(NumberText(0.5, Source::ModFloat, 0.01, "1") == "0.50");
        CHECK(NumberText(-0.0001, Source::ModFloat, 0.1, "0") == "0.0");
        CHECK(DecimalsIn("1e-3") == 3 && DecimalsIn(" 2.50 ") == 2 && DecimalsOfStep(0.25) == 2);
        CHECK(std::fabs(Snapped(7.04, 0.0, 100.0, 0.1) - 7.0) < 1e-9);
        CHECK(Snapped(120, 0.0, 100.0, 1.0) == 100.0 && Snapped(-3, 0.0, 100.0, std::nullopt) == 0.0);
        CHECK(On("1") && On("2") && !On("0") && !On("0.0") && On("true") && !On(""));
    }
    {   // Masks.
        CHECK(MatchMask("(Weapon)Default.xml", "(Weapon)*.xml") && MatchMask("auto-detect.XML", "*.xml"));
        CHECK(!MatchMask("(Medic)Default.xml", "(Weapon)*.xml") && !MatchMask("a.xmlx", "*.xml"));
        CHECK(MatchMask("ab", "a?") && !MatchMask("abc", "a?") && MatchMask("anything", "*"));
    }
    std::printf("MCM tests passed\n");
    return 0;
}
