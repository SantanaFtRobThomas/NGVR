// ApiTests.cpp - NGVR's API for compatibility patches (ApiLogic.h): which lists a patch may add to, how its entries join the INI's so
// the player's own entry for a gun wins under every list's reader, and the store of what each patch gave.
#include "ApiLogic.h"
#include "ConfigLogic.h"
#include "GunPaletteLogic.h"
#include "HandLogic.h"
#include "HeldPoseLogic.h"
#include "ReloadLogic.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

using namespace ngvr::api;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {   // The lists, by name, case aside.
        CHECK(FindListKey("reload", "SBREECHWEAPONS") != nullptr);
        CHECK(FindListKey(" Reload ", "sMagazineWithoutPlug") != nullptr);
        CHECK(FindListKey("Reload", "sGunSounds") == nullptr);   // split by '|': not one
        CHECK(FindListKey("Reload", "sPumpWeapons") != nullptr);
        CHECK(FindListKey("Reload", "bLog") == nullptr);
        CHECK(FindListKey("Scope", "sBreechWeapons") == nullptr);
        CHECK(FindListKey("Quick", "sAmmoItems") != nullptr && FindListKey("Quick", "sAmmoItems")->separator == ',');
        CHECK(FindListKey("gunpalette", "SBUTTONS") != nullptr && FindListKey("GunPalette", "sButtons")->separator == ';');
        CHECK(FindListKey("GunPalette", "sButtons")->form == EntryForm::Button);
        CHECK(FindListKey("Quick", "sAmmoSwitchers") == nullptr);
    }
    {   // Every list is in the shipped NGVR.ini under its section, and every entry shipped in one reads as a patch's entry would, unchanged.
        std::ifstream in(NGVR_SOURCE_DIR "/NGVR.ini", std::ios::binary);
        CHECK(in.good());
        ngvr::config::Values shipped;
        shipped.parse(std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
        for (const auto& k : kListKeys) {
            const auto* value = shipped.find(k.section, k.key);
            if (!value) { std::printf("FAILED: [%.*s] %.*s isn't in NGVR.ini\n", int(k.section.size()), k.section.data(), int(k.key.size()), k.key.data()); std::exit(1); }
            for (const auto& e : Entries(*value, k.separator))
                if (const auto n = NormalEntryOf(k, e); n.empty() || Lower(n) != Lower(e)) { std::printf("FAILED: [%.*s] %.*s's '%s' isn't one a patch could give\n", int(k.section.size()), k.section.data(), int(k.key.size()), k.key.data(), e.c_str()); std::exit(1); }
        }
        CHECK(shipped.find("Patches", "bEnabled") && *shipped.find("Patches", "bEnabled") == "1");
        CHECK(shipped.find("Patches", "sIgnore") && shipped.find("Patches", "sIgnore")->empty());
    }
    {   // A form's key as NGVR writes them: the same as HandLogic's WeaponKey.
        CHECK(FormKey("Weaponsmith Extended 2.esp|0x9109A") == "weaponsmith extended 2.esp|09109a");
        CHECK(FormKey(" Fallout4.esm | 0CE97D ") == "fallout4.esm|0ce97d");
        CHECK(FormKey("ccbgsfo4046-tescan.esl|F99") == "ccbgsfo4046-tescan.esl|000f99");
        CHECK(FormKey("weaponsmith extended 2.esp|0885a0") == ngvr::hands::WeaponKey("Weaponsmith Extended 2.esp", 0x0885A0));
        CHECK(FormKey("fallout4.esm|1000000").empty());
        CHECK(FormKey("fallout4.esm|").empty());
        CHECK(FormKey("|12").empty());
        CHECK(FormKey("fallout4.esm|12g").empty());
        CHECK(FormKey("0CE97D").empty());
    }
    {   // Entries: plugin|id first, any data after it kept.
        CHECK(NormalEntry(" Fallout4.esm|CE97D:y:100 ") == "fallout4.esm|0ce97d:y:100");
        CHECK(NormalEntry("ccbgsfo4116-heavyflamer.esl|000809:3") == "ccbgsfo4116-heavyflamer.esl|000809:3");
        CHECK(NormalEntry("fallout4.esm|05a665+fallout4.esm|0b2bee") == "fallout4.esm|05a665+fallout4.esm|0b2bee");
        CHECK(NormalEntry("fallout4.esm|01f669:-20.7 1.8 0.7") == "fallout4.esm|01f669:-20.7 1.8 0.7");
        CHECK(NormalEntry("CE97D:y:100").empty());
        CHECK(NormalEntry("fallout4.esm|xyz").empty());
        const auto e = Entries(" a|1 ,, b|2:x ,");
        CHECK(e.size() == 2 && e[0] == "a|1" && e[1] == "b|2:x");
        CHECK(Entries("").empty());
    }
    {   // Joined: the player's entry for a gun wins whichever way the list's reader takes a gun listed twice.
        using namespace ngvr::reload;
        // First match (GateShiftOf, as CellOf, MagazineWayOf, PlaceOf, GraphEventsOf, OpeningOf, AmmoModelOf, EyepieceOf).
        const auto shifts = Joined("reload.sgateshifts", { "fallout4.esm|0fd11b:1/1/1", "mod.esp|000801:2/2/2" }, "fallout4.esm|0fd11b:0/-12/9");
        CHECK(shifts == "mod.esp|000801:2/2/2,fallout4.esm|0fd11b:0/-12/9");
        ngvr::math::Vec3 shift{};
        CHECK(GateShiftOf(shifts, "fallout4.esm|0fd11b", shift) && shift.x == 0 && shift.y == -12 && shift.z == 9);
        CHECK(GateShiftOf(shifts, "mod.esp|000801", shift) && shift.x == 2);
        // Last match (the per-gun numbers, as sCovers).
        const auto wells = Joined("reload.swellmouths", { "fallout4.esm|0e5881:7" }, "fallout4.esm|0E5881:3");
        CHECK(WellMouthOf(wells, "fallout4.esm|0e5881") == 3.0f);
        // Membership: the patch's gun added; the player's own kept as written.
        const auto single = Joined("reload.ssingleweapons", { "mod.esp|000801" }, "dlccoast.esm|02c8b0");
        CHECK(OnKeys(single, "mod.esp|000801") && OnKeys(single, "dlccoast.esm|02c8b0"));
        // The same gun from two patches: the later patch's, at the first's place.
        CHECK(Joined("reload.scapacities", { "mod.esp|801:2", "mod.esp|802:5", "mod.esp|000801:3" }, "") == "mod.esp|000801:3,mod.esp|802:5");
        // An entry that isn't one is left out; an empty INI value leaves the patches' alone.
        CHECK(Joined("reload.scapacities", { "802:5" }, "") == "");
        CHECK(Joined("reload.scapacities", {}, " fallout4.esm|1025ac:1 ") == "fallout4.esm|1025ac:1");
        // sWeaponKeywords: a gun's entries are per keyword.
        const auto kw = Joined("game.sweaponkeywords", { "mod.esp|801+fallout4.esm|0b2bee", "mod.esp|801+fallout4.esm|10a2be" }, "mod.esp|000801-fallout4.esm|10A2BE");
        CHECK(kw == "mod.esp|801+fallout4.esm|0b2bee,mod.esp|000801-fallout4.esm|10A2BE");
    }
    {   // [GunPalette] sButtons: Label=item[@need], ';' between; a patch's button left out where the player's has the same item.
        CHECK(NormalButton(" Zoom in = Loads.esm|B42 @ Loads.esm|0xB2B ") == "Zoom in=loads.esm|000b42@loads.esm|000b2b");
        CHECK(NormalButton("Fire rate=Loads.esm|B15") == "Fire rate=loads.esm|000b15");
        CHECK(NormalButton("Zoom").empty() && NormalButton("=a.esp|1").empty() && NormalButton("x=a.esp|1@").empty());
        CHECK(NormalButton("x=a.esp").empty() && NormalButton("a,b=a.esp|1").empty());
        CHECK(EntryFor("gunpalette.sbuttons", "Zoom in=Loads.esm|B42@Loads.esm|B2B") == "loads.esm|000b42");
        CHECK(EntryFor("gunpalette.sbuttons", "In=a.esp|1") == "a.esp|000001");
        const std::vector<std::string> zoom{ "Zoom in=loads.esm|000b42@loads.esm|000b2b", "Zoom out=loads.esm|000b51@loads.esm|000b2b" };
        CHECK(Joined("gunpalette.sbuttons", zoom, "") == "Zoom in=loads.esm|000b42@loads.esm|000b2b;Zoom out=loads.esm|000b51@loads.esm|000b2b");
        CHECK(Joined("gunpalette.sbuttons", zoom, "Mine=Loads.esm|B42") == "Zoom out=loads.esm|000b51@loads.esm|000b2b;Mine=Loads.esm|B42");
        const auto buttons = ngvr::gunpalette::ButtonsOf(Joined("gunpalette.sbuttons", zoom, "Rate=Loads.esm|B15"));
        CHECK(buttons.size() == 3 && buttons[0].label == "Zoom in" && buttons[1].needs && buttons[2].label == "Rate" && !buttons[2].needs);
        CHECK(ListHas("Zoom in=Loads.esm|B42@Loads.esm|B2B;Out=Loads.esm|B51", "loads.esm|b51", "gunpalette.sbuttons") == 1);
        CHECK(ListHas("Zoom in=Loads.esm|B42@Loads.esm|B2B", "loads.esm|b2b", "gunpalette.sbuttons") == 0);   // the need isn't the item
        // [Quick] sAmmoItems: aid items as plugin|id, one taken once.
        CHECK(Joined("quick.sammoitems", { "loads.esm|000a5a", "loads.esm|000a66" }, "Loads.esm|A5A,loads.esm|a60") == "loads.esm|000a66,Loads.esm|A5A,loads.esm|a60");
        // An existing gun list joins as it did.
        CHECK(Joined("reload.ssingleweapons", { "mod.esp|000801" }, "dlccoast.esm|02c8b0") == "mod.esp|000801,dlccoast.esm|02c8b0");
    }
    {   // The INI reader joins a list through listWith, and its record keeps the file's own text for the menu to show and save.
        ngvr::config::Values v;
        v.parse("[Reload]\nsSingleWeapons=dlccoast.esm|02c8b0\nbLog=1\n");
        ngvr::config::Reader r(v);
        r.listWith = [](std::string_view a_section, std::string_view a_key, std::string_view a_value) {
            if (!FindListKey(a_section, a_key)) return std::string(a_value);
            return Joined(SettingName(a_section, a_key), { "mod.esp|000801" }, a_value);
        };
        CHECK(r.getString("Reload", "sSingleWeapons", "") == "mod.esp|000801,dlccoast.esm|02c8b0");
        CHECK(r.records().back().valueText == "dlccoast.esm|02c8b0");
        CHECK(r.getString("Reload", "sCrankWeapons", "") == "mod.esp|000801");   // not in the file: the default's
        CHECK(r.records().back().valueText.empty() && !r.records().back().fromFile);
        CHECK(r.getString("Reload", "sLeverNode", "WeaponLever") == "WeaponLever");   // not a list
        CHECK(r.getBool("Reload", "bLog", false));
    }
    {   // The store: patches by name, case aside; ignored ones left out; a later patch's weapon value over an earlier one's.
        Store st;
        st.Of("WeaponMods").lists["reload.ssingleweapons"] = { "a.esp|000001" };
        st.Of("weaponmods").lists["reload.ssingleweapons"].push_back("a.esp|000002");
        st.Of("Other").lists["reload.ssingleweapons"] = { "b.esp|000003" };
        CHECK(st.patches.size() == 2);
        CHECK(st.ListOf("Reload", "sSingleWeapons").size() == 3);
        CHECK(st.ListOf("Reload", "sSingleWeapons", IgnoredOf(" WEAPONMODS ")).size() == 1);
        CHECK(st.ListOf("Reload", "sCrankWeapons").empty());
        st.Of("WeaponMods").weapons["a.esp|000001"]["sbreech"] = "first";
        st.Of("Other").weapons["a.esp|000001"]["sbreech"] = "second";
        st.Of("Other").weapons["a.esp|000001"]["sgrip"] = "1,2,3,4,5,6";
        CHECK(st.WeaponValue("A.esp|1", "sBreech") && *st.WeaponValue("A.esp|1", "sBreech") == "second");
        CHECK(*st.WeaponValue("a.esp|000001", "SBREECH", IgnoredOf("other")) == "first");
        CHECK(st.WeaponValue("a.esp|000001", "sRound") == nullptr);
        CHECK(st.WeaponValues("a.esp|000001").size() == 2);
        CHECK(st.WeaponValues("a.esp|000001", IgnoredOf("Other,WeaponMods")).empty());
        CHECK(IgnoredOf(" a ,B,, ").size() == 2 && IgnoredOf("a,B").contains("b"));
    }
    {   // The weapon keys a patch may give: the weapon file's, magpose's and the throw's.
        CHECK(IsWeaponKey("sGrip") && IsWeaponKey("SBREECH") && IsWeaponKey("sMagazine") && IsWeaponKey("sRound"));
        CHECK(IsWeaponKey("sMagazineFingersRight") && IsWeaponKey("sMagazineRight.fallout4.esm|18896f") && IsWeaponKey("sRoundFingers"));
        CHECK(IsWeaponKey("sSwungHold") && IsWeaponKey("sThrowHold") && IsWeaponKey("sThrowFingers") && IsWeaponKey("sThrowThumb"));
        CHECK(!IsWeaponKey("sGrip.fallout4.esm|18896f") && !IsWeaponKey("sName") && !IsWeaponKey("") && !IsWeaponKey("sMagazine=1"));
        CHECK(!IsWeaponKey("sRound;x"));
    }
    {   // LinesWith: a patch's magpose keys after the section's own, none the section has; HoldsFromLines reads them.
        const std::vector<std::string> own{ "sMagazineRight=1,2,3,0,0,0 ; mine", "sOther=x" };
        const auto lines = LinesWith(own, { { "smagazineright", "9,9,9,0,0,0" }, { "smagazinefingers", "0.1,0.2,0.3,0.4,0.5" } });
        CHECK(lines.size() == 3 && lines[0] == own[0] && lines[1] == own[1] && lines[2] == "smagazinefingers=0.1,0.2,0.3,0.4,0.5");
        CHECK(LinesWith({}, {}).empty());
        std::string key, value;
        CHECK(ngvr::hands::SplitKeptLine(lines[2], key, value) && key == "smagazinefingers" && value == "0.1,0.2,0.3,0.4,0.5");
    }
    {   // ListHas: whether the player's list names a gun, whatever follows its form; the form as FormKey reads it.
        const std::string cells = "fallout4.esm|09983b:LaserRifleMicrofusionCell:x, fallout4.esm|100ae9:PlasmaCellMagazine,dlcrobot.esm|003e07";
        CHECK(ListHas(cells, "fallout4.esm|09983b") == 1);
        CHECK(ListHas(cells, "Fallout4.esm|0x9983B") == 1);       // case, 0x and leading zeros aside
        CHECK(ListHas(cells, "DLCRobot.esm|3e07") == 1);          // an entry with nothing after its form
        CHECK(ListHas(cells, "fallout4.esm|09983c") == 0);
        CHECK(ListHas(cells, "dlcrobot.esm|003e0") == 0);         // not a prefix of a longer id
        CHECK(ListHas("", "fallout4.esm|09983b") == 0);           // the repo's empty sCellWeapons
        CHECK(ListHas(cells, "Laser Gun") == -1);                 // not plugin|id
        CHECK(ListHas("fallout4.esm|0a+fallout4.esm|0b,fallout4.esm|0c-fallout4.esm|0d", "fallout4.esm|00000c") == 1);   // sWeaponKeywords' gun
        CHECK(ListHas("fallout4.esm|0a+fallout4.esm|0b", "fallout4.esm|0b") == 0);   // a keyword isn't the gun
    }
    std::printf("ApiTests passed\n");
    return 0;
}
