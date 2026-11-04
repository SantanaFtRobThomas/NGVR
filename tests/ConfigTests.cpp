// ConfigTests.cpp - the INI reader: parsing, defaults, bad values, records.
#include "ConfigLogic.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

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
    CHECK(recs[4].fromFile && recs[4].parseError && recs[4].valueText == "1");
    CHECK(!recs[5].fromFile && recs[5].defaultText == "2.5");

    bool b; int i; float f;
    CHECK(parseBool("Yes", b) && b);
    CHECK(!parseBool("2", b));
    CHECK(parseInt(" -7 ", i) && i == -7);
    CHECK(!parseInt("7x", i));
    CHECK(parseFloat("1e3", f) && f == 1000.0f);
    CHECK(!parseFloat("", f));
    std::puts("ConfigTests: ok");
    return 0;
}
