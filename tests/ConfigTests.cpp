#include "ConfigDev.h"
#include "ConfigLogic.h"
#include <fstream>
#include <iterator>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    using namespace ngvr::config;
    Values v;
    v.parse("; comment\r\n[General]\nbEnabled = 0  ; off\n iLogLevel=3\n\n[VR]\nsBackend=OpenVR\nfScale = 1.5\nbBad=maybe\ngarbage line\n[Unterminated\n");
    CHECK(v.entries.size() == 5);
    CHECK(v.find("general", "BENABLED") != nullptr);
    CHECK(*v.find("General", "bEnabled") == "0");
    CHECK(v.find("VR", "nothing") == nullptr);
    CHECK(v.problems.size() == 2);

    {   // a ';' or '#' only starts a comment after whitespace, so a list of commands survives
        Values c;
        c.parse("[Debug]\nsStartupCommands=coc SanctuaryExt; fw 2B52A\nsTint=#FF00FF ; green\nsTab=a\t# b\n#b=1\n ;c=2\n");
        CHECK(*c.find("Debug", "sStartupCommands") == "coc SanctuaryExt; fw 2B52A");
        CHECK(*c.find("Debug", "sTint") == "#FF00FF");
        CHECK(*c.find("Debug", "sTab") == "a");
        CHECK(c.entries.size() == 3);
        CHECK(c.problems.empty());
    }

    Reader r(v);
    CHECK(r.getBool("General", "bEnabled", true) == false);
    CHECK(r.getInt("General", "iLogLevel", 1) == 3);
    CHECK(r.getString("VR", "sBackend", "none") == "OpenVR");
    CHECK(r.getFloat("VR", "fScale", 1.0f) == 1.5f);
    CHECK(r.getBool("VR", "bBad", true) == true);       // unparsable keeps the default
    CHECK(r.getFloat("VR", "fMissing", 2.5f) == 2.5f);  // missing keeps the default
    const auto& recs = r.records();
    CHECK(recs.size() == 6);
    CHECK(recs[0].fromFile && !recs[0].parseError && recs[0].valueText == "0");
    CHECK(recs[4].fromFile && recs[4].parseError && recs[4].valueText == "1" && recs[4].badText == "maybe");
    CHECK(!recs[5].fromFile && recs[5].defaultText == "2.5");

    {
        Values shipped, mine;
        shipped.parse("[A]\nbOn=1\nfSize=2.50\nsNone=\niBad=x\nbTyped=1\n");
        mine.parse("[A]\nbTyped=maybe\n");
        Reader s(mine, &shipped);
        CHECK(s.getBool("A", "bOn", false));
        CHECK(s.getFloat("A", "fSize", 1.0f) == 2.5f);
        CHECK(s.getString("A", "sNone", "?").empty());
        CHECK(s.getInt("A", "iBad", 4) == 4);
        CHECK(s.getBool("A", "bTyped", false));
        CHECK(s.getInt("A", "iElsewhere", 7) == 7);
        CHECK(!s.records()[0].fromFile && s.records()[0].defaultText == "1" && s.records()[0].valueText == "1");
        CHECK(s.records()[4].parseError && s.records()[4].valueText == "1");
    }

    {
        const std::string file = "; NGVR\r\n[Hands]\r\n; the arms\r\nbFrikArms = 0  ; FRIK's\r\nfArm=0.15\r\n\r\n; next\r\n[Body]\r\nfLean=50\r\n";
        const auto a = WithValue(file, "hands", "BFRIKARMS", "1");
        CHECK(a && *a == "; NGVR\r\n[Hands]\r\n; the arms\r\nbFrikArms = 1  ; FRIK's\r\nfArm=0.15\r\n\r\n; next\r\n[Body]\r\nfLean=50\r\n");
        Values before, after;
        before.parse(file);
        after.parse(*a);
        CHECK(after.entries.size() == before.entries.size() && *after.find("Hands", "bFrikArms") == "1" && *after.find("Body", "fLean") == "50");
        const auto e = WithValue("[D]\nsCmd=\nsTint= ; x\n", "D", "sTint", "red");
        CHECK(e && *e == "[D]\nsCmd=\nsTint=red ; x\n");
        const auto f = WithValue("[D]\nsCmd=\n", "D", "sCmd", "coc A; fw 1");
        CHECK(f && *f == "[D]\nsCmd=coc A; fw 1\n");
        const auto g = WithValue("[A]\nk=1\n[B]\nk=1\n[A]\nk=2\n", "A", "k", "3");
        CHECK(g && *g == "[A]\nk=3\n[B]\nk=1\n[A]\nk=3\n");
        const auto h = WithValue(file, "Hands", "bHandDamping", "1");
        CHECK(h && *h == "; NGVR\r\n[Hands]\r\n; the arms\r\nbFrikArms = 0  ; FRIK's\r\nfArm=0.15\r\nbHandDamping=1\r\n\r\n; next\r\n[Body]\r\nfLean=50\r\n");
        const auto k = WithValue("[A]\n; only a comment\n", "A", "k", "1");
        CHECK(k && *k == "[A]\nk=1\n; only a comment\n");
        const auto m = WithValue("[A]\nk=1", "Debug", "bLog", "1");
        CHECK(m && *m == "[A]\nk=1\n[Debug]\nbLog=1\n");
        CHECK(WithValue("", "A", "k", "1") == std::optional<std::string>("[A]\nk=1\n"));
        CHECK(!WithValue(file, "Hands", "fArm", "1 ; x"));
        CHECK(!WithValue(file, "Hands", "fArm", " 1"));
        CHECK(!WithValue(file, "Hands", "fArm", "1\n[X]"));
    }

    {
        const auto c = Comments("; NGVR\r\n\r\n[Menu]\r\n; The menu.\r\n; Two lines.\r\nbEnabled=0\r\n; Width and\r\n;   depth.\r\nfWidth=1\r\nfDepth=2 ; metres\r\n"
                                "\r\nfAfterBlank=1\r\n[Body]\r\nbNone=1\r\n;\r\n; after an empty one\r\nfLean=50\r\n");
        CHECK(c.at("menu.benabled") == "The menu. Two lines.");
        CHECK(c.at("menu.fwidth") == "Width and depth.");
        CHECK(c.at("menu.fdepth") == "Width and depth. metres");
        CHECK(c.at("menu.fafterblank").empty());
        CHECK(c.at("body.bnone").empty());   // the file's first comment is cut off by the blank line and the header
        CHECK(c.at("body.flean") == "after an empty one");
        CHECK(c.size() == 6);
    }

    bool b; int i; float f;
    CHECK(parseBool("Yes", b) && b);
    CHECK(!parseBool("2", b));
    CHECK(parseInt(" -7 ", i) && i == -7);
    CHECK(!parseInt("7x", i));
    CHECK(parseFloat("1e3", f) && f == 1000.0f);
    CHECK(!parseFloat("", f));
    {
        const auto read = [](const char* a_path) {
            std::ifstream in(a_path, std::ios::binary);
            CHECK(in.good());
            Values out;
            out.parse(std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
            CHECK(out.problems.empty());
            return out;
        };
        const Values shipped = read(NGVR_SOURCE_DIR "/NGVR.ini"), dev = read(NGVR_SOURCE_DIR "/NGVR-dev.ini");
        for (const auto name : kDevKeys) {
            const auto dot = name.rfind('.');
            if (!dev.find(name.substr(0, dot), name.substr(dot + 1))) { std::printf("FAIL: %.*s isn't in NGVR-dev.ini\n", int(name.size()), name.data()); std::exit(1); }
            if (shipped.find(name.substr(0, dot), name.substr(dot + 1))) { std::printf("FAIL: %.*s is in NGVR.ini too\n", int(name.size()), name.data()); std::exit(1); }
        }
        for (const auto& [name, value] : dev.entries) {
            const auto dot = name.rfind('.');
            if (!IsDev(name.substr(0, dot), name.substr(dot + 1))) { std::printf("FAIL: NGVR-dev.ini's %s isn't in ConfigDev.h\n", name.c_str()); std::exit(1); }
        }
        CHECK(dev.entries.size() == std::size(kDevKeys));
    }
    {
        Values uv;
        uv.parse("[Melee]\nbLog=1\nbTargetingLock=1\nbNoSuch=0\n[Scope]\nbEnabled=1\n");
        std::vector<Record> urecs{ { "Melee", "bLog" }, { "Scope", "bTargetingLock" }, { "Grab", "bEnabled" }, { "Throw", "bEnabled" } };
        const auto u = UnreadKeys(uv, urecs);
        CHECK(u.size() == 3);
        CHECK(u[0].name == "melee.bnosuch" && u[0].elsewhere.empty());
        CHECK(u[1].name == "melee.btargetinglock" && u[1].elsewhere == "[Scope] bTargetingLock");
        CHECK(u[2].name == "scope.benabled" && u[2].elsewhere.empty());   // two sections have it: neither named
    }
    {
        Values was, now;
        was.parse("[DLSS]\nsPreset=K\nfRenderFraction=0.67\n[HandHud.Notifications]\nsOn=lag\n");
        now.parse("[DLSS]\n; a new comment\nsPreset = E\nfRenderFraction=0.67\nbDynamic=1\n[HandHud.Notifications]\n");
        const auto c = ChangedEntries(was, now);
        CHECK(c.size() == 3);
        CHECK(c[0] == "dlss.bdynamic" && c[1] == "dlss.spreset" && c[2] == "handhud.notifications.son");
        CHECK(ChangedEntries(was, was).empty());
    }
    std::puts("ConfigTests: ok");
    return 0;
}
