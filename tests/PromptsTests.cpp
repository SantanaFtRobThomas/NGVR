#include "PromptsLogic.h"
#include "InputLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::prompts;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    const std::string map[12]{ "RT", "LT", "RB", "None", "A", "B", "X", "Y", "RS", "LS", "None", "Start" };
    const std::string keys[6]{ "E", "Tab", "R", "T", "None", "Esc" };

    {   // html as the game wrote it, logged in the mouse mode and with the pad
        const Shown key = ReadShown(R"(<TEXTFORMAT INDENT="0" LEFTMARGIN="0" RIGHTMARGIN="0" LEADING="2"><P ALIGN="LEFT"><FONT FACE="$MAIN_Font" SIZE="20" COLOR="#FFFFFF" LETTERSPACING="0.000000" KERNING="1">TAB)</FONT></P></TEXTFORMAT>)");
        CHECK(key.ok && !key.glyph && key.text == "TAB)");
        const Shown pad = ReadShown(R"(<TEXTFORMAT INDENT="0" LEFTMARGIN="0" RIGHTMARGIN="0" LEADING="2"><P ALIGN="LEFT"><FONT FACE="$Controller_buttons_inverted" SIZE="20" COLOR="#FFFFFF" LETTERSPACING="0.000000" KERNING="1">L</FONT></P></TEXTFORMAT>)");
        CHECK(pad.ok && pad.glyph && pad.text == "L");
        CHECK(!ReadShown("plain").ok);
    }
    {
        CHECK(KeyOfLabel("TAB)") == 0x09 && KeyOfLabel("R)") == 'R' && KeyOfLabel("Enter)") == 0x0D && KeyOfLabel(" Esc) ") == 0x1B && KeyOfLabel(")") == 0);
        CHECK(ControlOfKey(KeyOfLabel("TAB)"), keys) == Control::RightB);
        CHECK(Wanted(Shown{ true, false, "TAB)" }, map, keys) == 'B');
        CHECK(Wanted(Shown{ true, false, "R)" }, map, keys) == 'C');    // left A, which the Quest calls X
        CHECK(Wanted(Shown{ true, false, "T)" }, map, keys) == 'D');
        CHECK(Wanted(Shown{ true, false, "E)" }, map, keys) == 'A');
        CHECK(Wanted(Shown{ true, false, "Esc)" }, map, keys) == 'O');
        CHECK(Wanted(Shown{ true, false, "Enter)" }, map, keys) == 0);
        CHECK(Wanted(Shown{ true, false, "Z)" }, map, keys) == 0);
        CHECK(KeyOfLabel("Mouse1)") == kLeftMouse);
        CHECK(Wanted(Shown{ true, false, "Mouse1)" }, map, keys) == 'N');
        CHECK(Wanted(Shown{ true, false, "Mouse1)" }, map, keys, 0) == 'I');
    }
    {   // these are the Quest's glyphs already; RB is the right grip, which the font can't draw
        for (const char c : { 'A', 'B', 'C', 'D', 'H', 'M', 'N', 'I', 'O' }) CHECK(Wanted(Shown{ true, true, std::string(1, c) }, map, keys) == 0);
        CHECK(Wanted(Shown{ true, true, "L" }, map, keys) == 0);
        CHECK(Wanted(Shown{ true, true, "G" }, map, keys) == 0);   // nothing presses LB
        for (const char c : { 'J', 'Y', 'X' }) CHECK(Wanted(Shown{ true, true, std::string(1, c) }, map, keys) == 0);   // the triggers' other shapes
        const std::string triggersSwapped[12]{ "LT", "RT", "RB", "None", "A", "B", "X", "Y", "RS", "LS", "None", "Start" };
        CHECK(Wanted(Shown{ true, true, "Y" }, triggersSwapped, keys) == 'N');   // the LT pill, pressed by the right trigger
        CHECK(PadOfGlyph('Y') == "lt" && PadOfGlyph('X') == "rt" && PadOfGlyph('a').empty());
        const std::string swapped[12]{ "RT", "LT", "RB", "None", "X", "B", "A", "Y", "RS", "LS", "None", "Start" };
        CHECK(Wanted(Shown{ true, true, "C" }, swapped, keys) == 'A');
        CHECK(Wanted(Shown{ true, true, "A" }, swapped, keys) == 'C');
    }
    {
        const std::string html = R"(<TEXTFORMAT LEADING="2"><P ALIGN="LEFT"><FONT FACE="$MAIN_Font" SIZE="20" COLOR="#FFFFFF" KERNING="1">TAB)</FONT></P></TEXTFORMAT>)";
        const std::string out = WithGlyph(html, 'B', "$Controller_Buttons_inverted");
        CHECK(out == R"(<TEXTFORMAT LEADING="2"><P ALIGN="LEFT"><FONT FACE="$Controller_Buttons_inverted" SIZE="20" COLOR="#FFFFFF" KERNING="1">B</FONT></P></TEXTFORMAT>)");
        const Shown back = ReadShown(out);
        CHECK(back.glyph && back.text == "B" && Wanted(back, map, keys) == 0);
        CHECK(WithGlyph("no font", 'A', "$F") == R"(<font face="$F">A</font>)");
    }
    {
        bool moved[12]{ true, true, true, true };
        CHECK(OtherHand(Control::RightA) == Control::LeftA && OtherHand(Control::LeftMenu) == Control::RightMenu && OtherHand(Control::None) == Control::None);
        CHECK(Wanted(Shown{ true, true, "N" }, map, keys, 0, moved) == 'I');   // the left trigger presses RT now
        CHECK(Wanted(Shown{ true, true, "I" }, map, keys, 0, moved) == 'N');   // and the right one LT
        CHECK(Wanted(Shown{ true, true, "A" }, map, keys, 0, moved) == 0);     // right A doesn't swap, and the glyph already draws it
        CHECK(Wanted(Shown{ true, false, "Mouse1)" }, map, keys, 0, moved) == 'I');
        bool buttons[12]{};
        buttons[4] = true;   // right A swapped: E) is the left A's, X
        CHECK(Wanted(Shown{ true, false, "E)" }, map, keys, 1, buttons) == 'C');
    }
    {
        const std::string html = R"(<P ALIGN="LEFT"><FONT FACE="$MAIN_Font" SIZE="18">Hold </FONT><FONT FACE="$Controller_Buttons" SIZE="18">A</FONT><FONT FACE="$MAIN_Font" SIZE="18"> to exit Power Armor.</FONT></P>)";
        int changed = -1;
        const auto out = SwapGlyphRuns(html, [](char c) { return ArmorActivateGlyph(c, 0); }, &changed);
        CHECK(changed == 1);
        CHECK(out == R"(<P ALIGN="LEFT"><FONT FACE="$MAIN_Font" SIZE="18">Hold </FONT><FONT FACE="$Controller_Buttons" SIZE="18">C</FONT><FONT FACE="$MAIN_Font" SIZE="18"> to exit Power Armor.</FONT></P>)");
        CHECK(SwapGlyphRuns(out, [](char c) { return ArmorActivateGlyph(c, 0); }, &changed) == out && changed == 0);   // done already
        CHECK(SwapGlyphRuns(html, [](char c) { return ArmorActivateGlyph(c, 1); }, &changed) == html && changed == 0);  // left-handed: A is the off hand's
        // the main font's A and a two-character controller run are words, not glyphs
        const std::string words = R"(<FONT FACE="$MAIN_Font">A</FONT><FONT FACE="$Controller_Buttons_inverted">AB</FONT><font face="$controller_buttons">B</font>)";
        CHECK(SwapGlyphRuns(words, [](char c) { return ArmorActivateGlyph(c, 0); }, &changed) == words && changed == 0);
        CHECK(ArmorActivateGlyph('B', 0) == 0 && ArmorActivateGlyph('a', 0) == 0 && ArmorActivateGlyph('A', 0) == 'C');
        CHECK(SwapGlyphRuns("no tags", [](char) { return 'Z'; }) == "no tags");
        const std::string box = R"(<FONT FACE="$MAIN_Font">Move with </FONT><FONT FACE="$Controller_Buttons_Inverted" SIZE="26">t</FONT><FONT FACE="$MAIN_Font"> and </FONT><font face="$controller_buttons">U</font><font face="$controller_buttons">A</font><FONT FACE="$MAIN_Font">. Press </FONT><FONT FACE="$Controller_Buttons">w</FONT><FONT FACE="$MAIN_Font" SIZE="18"> to find, <FONT FACE="$MAIN_Font">v</FONT></FONT><FONT FACE="$Controller_Buttons">v</FONT> end)";
        CHECK(WithDpadWords(box) == R"(<FONT FACE="$MAIN_Font">Move with </FONT><FONT FACE="$Controller_Buttons_Inverted" SIZE="26">t</FONT><FONT FACE="$MAIN_Font"> LEFT and </FONT><font face="$controller_buttons">U</font><font face="$controller_buttons">A</font><FONT FACE="$MAIN_Font">. Press </FONT><FONT FACE="$Controller_Buttons">w</FONT><FONT FACE="$MAIN_Font" SIZE="18"> UP to find, <FONT FACE="$MAIN_Font">v</FONT></FONT><FONT FACE="$Controller_Buttons">v</FONT> end)");
        CHECK(WithDpadWords("no tags") == "no tags");
        CHECK(SwapGlyphRuns("<FONT FACE=\"$Controller_Buttons\">A", [](char) { return 'Z'; }) == "<FONT FACE=\"$Controller_Buttons\">A");   // unclosed
    }
    {
        const std::string html = R"(<P ALIGN="LEFT"><FONT FACE="$MAIN_Font_Light" SIZE="20" COLOR="#FFFFFF">CRIT</FONT></P>)";
        CHECK(WithMarksBefore(html, { Mark{ 'A' }, Mark{ 'C' } }, "$G") ==
              R"(<P ALIGN="LEFT"><FONT FACE="$MAIN_Font_Light" SIZE="20" COLOR="#FFFFFF"><font face="$G">A</font> <font face="$G">C</font> CRIT</FONT></P>)");
        CHECK(WithMarksBefore(html, { Mark{ 0, "R GRIP" } }, "$G") == R"(<P ALIGN="LEFT"><FONT FACE="$MAIN_Font_Light" SIZE="20" COLOR="#FFFFFF">R GRIP) CRIT</FONT></P>)");
        CHECK(WithMarksBefore(html, { Mark{}, Mark{ 0, "", true } }, "$G") == html);   // nothing to show
        CHECK(WithMarksBefore("CRIT", { Mark{ 'A' } }, "$G") == "CRIT");                // no font tag
    }
    {
        CHECK(FavouriteGlyph(Shown{ true, true, "L" }, 1) == 'M');
        CHECK(FavouriteGlyph(Shown{ true, true, "L" }, 0) == 'H');
        CHECK(FavouriteGlyph(Shown{ true, true, "L" }, -1) == 0);    // no quick menu click
        CHECK(FavouriteGlyph(Shown{ true, true, "G" }, 1) == 0);     // the LB glyph, not RB
        CHECK(FavouriteGlyph(Shown{ true, false, "L" }, 1) == 0);    // the main font's L, a key
        CHECK(FavouriteGlyph(Shown{ true, true, "LL" }, 1) == 0);
    }
    {
        CHECK(KindOfRuntime("oculus_touch") == Kind::Touch && KindOfRuntime("knuckles") == Kind::Index && KindOfRuntime("vive_controller") == Kind::Vive);
        CHECK(KindOfRuntime("holographic_controller") == Kind::WindowsMR && KindOfRuntime("vive_cosmos_controller") == Kind::Touch);
        CHECK(KindOfRuntime("/interaction_profiles/valve/index_controller") == Kind::Index && KindOfRuntime("/interaction_profiles/htc/vive_controller") == Kind::Vive);
        CHECK(KindOfRuntime("/interaction_profiles/microsoft/motion_controller") == Kind::WindowsMR && KindOfRuntime("") == Kind::Touch);
        CHECK(KindOfSetting(" index ") == Kind::Index && KindOfSetting("Vive") == Kind::Vive && !KindOfSetting("auto") && !KindOfSetting("") && !KindOfSetting("Quest"));
        // the Steam Frame's: OpenVR's controller type and OpenXR's profile; its headset's own type isn't the controllers'
        CHECK(KindOfRuntime("frame_controller") == Kind::Frame && KindOfRuntime("/interaction_profiles/valve/frame_controller_valve") == Kind::Frame);
        CHECK(KindOfRuntime("frame_hmd") == Kind::Touch && KindOfSetting("frame") == Kind::Frame);
        {
            const Marks frame = DefaultMarks(Kind::Frame);
            CHECK(frame[static_cast<int>(Control::RightA)].glyph == 'A' && frame[static_cast<int>(Control::RightB)].glyph == 'B');
            CHECK(frame[static_cast<int>(Control::LeftA)].glyph == 'V' && frame[static_cast<int>(Control::LeftB)].glyph == 'W');   // the d-pad's down, up
            CHECK(frame[static_cast<int>(Control::LeftMenu)].glyph == 'E' && frame[static_cast<int>(Control::RightGrip)].text == "R GRIP");
            CHECK(frame[static_cast<int>(Control::RightTrigger)].glyph == 'N' && frame[static_cast<int>(Control::LeftStickClick)].glyph == 'H');
            CHECK(ArmorActivateGlyph('A', 0, &frame) == 'V');   // power armor's exit on the left hand: the d-pad's down
            // a pad X hint (sLeftA=X) shows the d-pad's down, a pad Y hint its up
            CHECK(WantedMark(Shown{ true, true, "C" }, map, keys, frame).glyph == 'V' && WantedMark(Shown{ true, true, "D" }, map, keys, frame).glyph == 'W');
        }
        const Marks touch = DefaultMarks(Kind::Touch), index = DefaultMarks(Kind::Index), vive = DefaultMarks(Kind::Vive);
        CHECK(touch[static_cast<int>(Control::LeftA)].glyph == 'C' && index[static_cast<int>(Control::LeftA)].glyph == 'A');
        CHECK(index[static_cast<int>(Control::LeftB)].glyph == 'B' && touch[static_cast<int>(Control::LeftB)].glyph == 'D');
        CHECK(touch[static_cast<int>(Control::RightGrip)].text == "R GRIP" && touch[static_cast<int>(Control::LeftGrip)].text == "L GRIP");
        CHECK(vive[static_cast<int>(Control::RightA)].None() && vive[static_cast<int>(Control::RightB)].text == "R MENU" && vive[static_cast<int>(Control::RightStickClick)].text == "R PAD");
        CHECK(vive[static_cast<int>(Control::RightTrigger)].glyph == 'N');
        const Marks wmr = DefaultMarks(Kind::WindowsMR);
        CHECK(wmr[static_cast<int>(Control::RightStickClick)].glyph == 'M' && wmr[static_cast<int>(Control::LeftB)].text == "L MENU" && wmr[static_cast<int>(Control::LeftA)].None());

        CHECK(WantedMark(Shown{ true, false, "R)" }, map, keys, index).glyph == 'A');
        CHECK(WantedMark(Shown{ true, false, "R)" }, map, keys, touch).glyph == 'C');
        CHECK(WantedMark(Shown{ true, true, "L" }, map, keys, touch).text == "R GRIP");
        CHECK(WantedMark(Shown{ true, true, "L" }, map, keys, touch).glyph == 0 && Wanted(Shown{ true, true, "L" }, map, keys) == 0);   // the old call: grips left
        CHECK(WantedMark(Shown{ true, true, "B" }, map, keys, vive).text == "R MENU");
        CHECK(WantedMark(Shown{ true, true, "A" }, map, keys, vive).None());                 // no A on the wands: left as the game drew it
        CHECK(WantedMark(Shown{ true, false, "R GRIP)" }, map, keys, touch).None());          // a word shown already
        CHECK(KeyText(touch[static_cast<int>(Control::RightGrip)]) == "R GRIP)");
        CHECK(FavouriteMark(Shown{ true, true, "L" }, 1, vive).text == "R PAD" && FavouriteMark(Shown{ true, true, "L" }, 0, touch).glyph == 'H');
        CHECK(ArmorActivateGlyph('A', 0, &index) == 'A' && ArmorActivateGlyph('A', 0, &vive) == 0 && ArmorActivateGlyph('A', 0, &touch) == 'C');

        Marks m = touch;
        int bad = -1;
        ApplyMarks(m, " RightGrip = RB , leftgrip=None, LeftA=Y, RightB=Back Button, Nope=A, LeftB=, RightA=<b>, =X", &bad);
        CHECK(bad == 4);
        CHECK(m[static_cast<int>(Control::RightGrip)].glyph == 'L' && m[static_cast<int>(Control::LeftGrip)].None());
        CHECK(m[static_cast<int>(Control::LeftA)].glyph == 'D' && m[static_cast<int>(Control::RightB)].text == "Back Button");
        CHECK(m[static_cast<int>(Control::LeftB)].glyph == 'D' && m[static_cast<int>(Control::RightA)].glyph == 'A');   // the unread ones kept
        ApplyMarks(m, "", &bad);
        CHECK(bad == 0);

        const std::string html = "<TEXTFORMAT><P><FONT FACE=\"$Controller_Buttons_inverted\" SIZE=\"20\" COLOR=\"#FFFFFF\">L</FONT></P></TEXTFORMAT>";
        CHECK(WithContent(html, "R GRIP)", "$MAIN_Font") == "<TEXTFORMAT><P><FONT FACE=\"$MAIN_Font\" SIZE=\"20\" COLOR=\"#FFFFFF\">R GRIP)</FONT></P></TEXTFORMAT>");
        CHECK(WithGlyph(html, 'A', "$Controller_Buttons_inverted") == "<TEXTFORMAT><P><FONT FACE=\"$Controller_Buttons_inverted\" SIZE=\"20\" COLOR=\"#FFFFFF\">A</FONT></P></TEXTFORMAT>");
    }
    {
        const int hands[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };   // kControlHand
        bool taken[12]{};
        const auto fill = [&](int a_quick) { for (int i = 0; i < 12; ++i) taken[i] = !ngvr::input::ReachesGame(i, hands[i], a_quick); };
        const Marks touch = DefaultMarks(Kind::Touch);
        fill(ngvr::input::QuickClickHand(true, 1));
        CHECK(taken[8] && !taken[9] && !taken[0]);
        CHECK(WantedMark(Shown{ true, true, "M" }, map, keys, touch, 1, nullptr, taken).hide);     // nothing presses the pad's RS here
        CHECK(WantedMark(Shown{ true, true, "H" }, map, keys, touch, 1, nullptr, taken).None());   // the pad's LS is the left click, drawn already
        CHECK(!WantedMark(Shown{ true, true, "M" }, map, keys, touch).hide && WantedMark(Shown{ true, true, "M" }, map, keys, touch).None());   // off: as drawn
        fill(ngvr::input::QuickClickHand(true, 0));   // the quick menu on the left click
        CHECK(WantedMark(Shown{ true, true, "H" }, map, keys, touch, 1, nullptr, taken).hide);
        CHECK(!WantedMark(Shown{ true, true, "M" }, map, keys, touch, 1, nullptr, taken).hide);
        fill(ngvr::input::QuickClickHand(false, 1));  // the quick menu off: both clicks reach the game
        CHECK(!WantedMark(Shown{ true, true, "M" }, map, keys, touch, 1, nullptr, taken).hide && !WantedMark(Shown{ true, true, "H" }, map, keys, touch, 1, nullptr, taken).hide);
        // another control on the same button presses it, so that one shows instead of hiding
        std::string twice[12];
        for (int i = 0; i < 12; ++i) twice[i] = map[i];
        twice[10] = "RS";
        fill(1);
        CHECK(WantedMark(Shown{ true, true, "M" }, twice, keys, touch, 1, nullptr, taken).glyph == 'O');
        // an unmapped pad button (LB) stays as drawn, not hidden: it may be pressed some other way
        CHECK(WantedMark(Shown{ true, true, "G" }, map, keys, touch, 1, nullptr, taken).None());
        CHECK(WantedMark(Shown{ true, false, "TAB)" }, map, keys, touch, 1, nullptr, taken).glyph == 'B');
        CHECK(WantedMark(Shown{ true, false, "Enter)" }, map, keys, touch, 1, nullptr, taken).None());
        CHECK(WantedMark(Shown{ true, false, "ALT)" }, map, keys, touch, 1, nullptr, taken).None());
        for (int q = -1; q <= 1; ++q) {
            fill(q);
            for (const char g : std::string("ABCDEGHILMNOXYJ")) {
                const Control c = ControlOfPad(PadOfGlyph(g), map, taken);
                if (c != Control::None) CHECK(ngvr::input::ReachesGame(static_cast<int>(c), hands[static_cast<int>(c)], q));
            }
        }
    }
    {   // cases from HANDOFF's "The hint audit", on the user's INI
        using ngvr::route::Now;
        using ngvr::route::RouteOf;
        const auto Keys = [](Now a_n) { a_n.mouse = true; return RouteOf(a_n); };
        using ngvr::route::kRT; using ngvr::route::kLB; using ngvr::route::kRB; using ngvr::route::kA; using ngvr::route::kB; using ngvr::route::kX;
        const Marks touch = DefaultMarks(Kind::Touch), index = DefaultMarks(Kind::Index);
        Now n;
        n.pad = { kRT, kLB, kRB, 0, kA, kB, kX, 0x10, 0x80, 0x40, 0, 0x10 };
        n.hand = { 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };
        n.nearHead[1] = true;
        n.keys = { 0x45, 0x09, 0x52, 0x54, 0, 0x1B };
        n.quickHand = 1;
        n.laserHand = 1;
        n.activateSlot = 4;
        Control c = Control::None;
        // the conversation's Y choice: no control is set to Y, so it stays as drawn
        CHECK(RoutedMark(Shown{ true, true, "D" }, RouteOf(n), Keys(n), touch, &c).None() && c == Control::None);
        // nothing presses RS (the quick menu's click) or RT (the laser's trigger clicks), so both hide
        CHECK(RoutedMark(Shown{ true, true, "M" }, RouteOf(n), Keys(n), touch).hide && RoutedMark(Shown{ true, true, "N" }, RouteOf(n), Keys(n), touch).hide);
        // the left trigger presses LB here, VATS's by the head
        CHECK(RoutedMark(Shown{ true, true, "G" }, RouteOf(n), Keys(n), touch, &c).glyph == 'I' && c == Control::LeftTrigger);
        // the left A is already the Quest's X; on Index it's A
        CHECK(RoutedMark(Shown{ true, true, "C" }, RouteOf(n), Keys(n), touch, &c).None() && c == Control::LeftA);
        CHECK(RoutedMark(Shown{ true, true, "C" }, RouteOf(n), Keys(n), index).glyph == 'A');
        // the left B sends Start, then the left menu does once the Pip-Boy has the left B as Y
        CHECK(RoutedMark(Shown{ true, true, "O" }, RouteOf(n), Keys(n), touch, &c).glyph == 'D' && c == Control::LeftB);
        n.pipboyY = true;
        CHECK(RoutedMark(Shown{ true, true, "O" }, RouteOf(n), Keys(n), touch, &c).None() && c == Control::LeftMenu);
        CHECK(RoutedMark(Shown{ true, true, "D" }, RouteOf(n), Keys(n), index, &c).glyph == 'B' && c == Control::LeftB);
        {
            Now w = n;
            CHECK(RoutedMark(Shown{ true, true, "E" }, RouteOf(w), Keys(w), touch).None());
            CHECK(WorkshopExitMark(Shown{ true, true, "E" }, RouteOf(w), touch).None());   // not in workshop mode
            w.offBack = true;
            CHECK(WorkshopExitMark(Shown{ true, true, "E" }, RouteOf(w), touch, &c).glyph == 'D' && c == Control::LeftB);
            CHECK(WorkshopExitMark(Shown{ true, true, "E" }, RouteOf(w), index).glyph == 'B');
            CHECK(WorkshopExitMark(Shown{ true, true, "O" }, RouteOf(w), touch).None());   // the pause menu's Start isn't EXIT
            CHECK(WorkshopExitMark(Shown{ true, false, "E" }, RouteOf(w), touch).None());  // the key E, not the glyph
        }
        {   // the pair glyph J: nothing presses RT where the laser's trigger clicks, so only the left half
            Now m = n;
            m.pad = { kRT, ngvr::route::kLT, kRB, 0, kA, kB, kX, 0x10, 0x80, 0x40, 0, 0x10 };
            m.pipboyY = false;
            const Mark lt = RoutedMark(Shown{ true, true, "J" }, RouteOf(m), Keys(m), touch);
            CHECK(!lt.Pair() && lt.glyph == 'I');
            // with sGripTriggerMenus the grips are LT and RT, so both grips show, the left trigger's half first
            m.gripTriggers = true;
            m.laserHand = 1;
            Control g = Control::None;
            const Mark j = RoutedMark(Shown{ true, true, "J" }, RouteOf(m), Keys(m), touch, &g);
            CHECK(j.Pair() && j.text == "L GRIP" && j.text2 == "R GRIP" && g == Control::LeftGrip);
            CHECK(KeyText(j) == "L GRIP/R GRIP)");
            CHECK(ImageOf(j) == ngvr::glyphs::Glyph::LGrip && ImageOf(SecondOf(j)) == ngvr::glyphs::Glyph::RGrip);
            CHECK(!RoutedMark(Shown{ true, true, "I" }, RouteOf(m), Keys(m), touch).Pair());
        }
        n.pipboyY = false;
        // the mouse mode: nothing sends Enter
        n.mouse = true;
        CHECK(RoutedMark(Shown{ true, false, "R)" }, RouteOf(n), Keys(n), touch, &c).glyph == 'C' && c == Control::LeftA);
        CHECK(RoutedMark(Shown{ true, false, "Mouse1)" }, RouteOf(n), Keys(n), touch, &c).glyph == 'N' && c == Control::RightTrigger);
        CHECK(RoutedMark(Shown{ true, false, "Enter)" }, RouteOf(n), Keys(n), touch).None());
        n.mouse = false;
        // as the mouse mode starts the game still draws a pad glyph a moment, which goes by the pad's route
        CHECK(RoutedMark(Shown{ true, true, "A" }, RouteOf(n), Keys(n), touch, &c).None() && c == Control::RightA);
        // left-handed with the A buttons swapped, control 4 (Activate) on the left hand is the left A
        Now l = n;
        l.hand[4] = 0;
        l.hand[6] = 1;
        CHECK(RoutedMark(Shown{ true, true, "A" }, RouteOf(l), Keys(l), touch, &c).glyph == 'C' && c == Control::LeftA);
        // workshop two modes, General pointing at something: A is the right trigger's tap, and nothing presses RB
        n.laserHand = -1;
        n.twoModes = true;
        n.twoTrigger = 1;
        n.twoA = kX;
        CHECK(RoutedMark(Shown{ true, true, "A" }, RouteOf(n), Keys(n), touch, &c).glyph == 'N' && c == Control::RightTrigger);
        CHECK(RoutedMark(Shown{ true, true, "L" }, RouteOf(n), Keys(n), touch).hide);
        CHECK(RoutedMark(Shown{ true, true, "C" }, RouteOf(n), Keys(n), touch, &c).glyph == 'A' && c == Control::RightA);   // scrap: the pointing A
    }
    {
        using ngvr::glyphs::Glyph;
        CHECK(ImageOfGlyph('A') == Glyph::A && ImageOfGlyph('C') == Glyph::X && ImageOfGlyph('D') == Glyph::Y && ImageOfGlyph('N') == Glyph::RT);
        CHECK(ImageOfGlyph('I') == Glyph::LT && ImageOfGlyph('M') == Glyph::RS && ImageOfGlyph('H') == Glyph::LS);
        CHECK(ImageOfGlyph('L') == Glyph::None && ImageOfGlyph('O') == Glyph::None && ImageOfGlyph('X') == Glyph::None);   // the glyphs of RB, the menu and a trigger pill
        CHECK(ImageOfGlyph('W') == Glyph::DUp && ImageOfGlyph('V') == Glyph::DDown && ImageOfGlyph('T') == Glyph::DLeft && ImageOfGlyph('U') == Glyph::DRight);
        CHECK(ImageOfGlyph('E') == Glyph::None && ImageOfGlyph('P') == Glyph::None);   // view; the font's "positive"
        // the game's own direction arrows stay the font's; its letters, triggers and stick clicks become NVVR's as before
        CHECK(ImageOfGameGlyph('V') == Glyph::None && ImageOfGameGlyph('W') == Glyph::None && ImageOfGameGlyph('T') == Glyph::None && ImageOfGameGlyph('U') == Glyph::None);
        CHECK(ImageOfGameGlyph('A') == Glyph::A && ImageOfGameGlyph('N') == Glyph::RT && ImageOfGameGlyph('M') == Glyph::RS);
        {   // a V the game wrote keeps its arrow; a V a mark gave, the Frame's left A, is the d-pad
            const std::string v = "<font face=\"$Controller_Buttons\">V</font> and <font face=\"$Controller_Buttons\">C</font>";
            int n = 0;
            const auto out = SwapGlyphRuns(v, [](char c) { return c == 'C' ? 'V' : '\0'; }, &n, [](char a_c, bool a_mark) {
                const auto g = a_mark ? ImageOfGlyph(a_c) : ImageOfGameGlyph(a_c);
                return g == Glyph::None ? std::string() : "<" + std::string(ngvr::glyphs::Name(g)) + ">";
            });
            CHECK(out == "<font face=\"$Controller_Buttons\">V</font> and <font face=\"$Controller_Buttons\"><DDown></font>" && n == 1);
        }
        CHECK(GlyphOfName("DDown") == 'V' && GlyphOfName("dpadup") == 'W' && GlyphOfName("DLeft") == 'T' && GlyphOfName("DpadRight") == 'U');
        const Marks touch = DefaultMarks(Kind::Touch);
        CHECK(ImageOf(touch[static_cast<int>(Control::RightGrip)]) == Glyph::RGrip && ImageOf(touch[static_cast<int>(Control::LeftGrip)]) == Glyph::LGrip);
        CHECK(ImageOf(touch[static_cast<int>(Control::LeftA)]) == Glyph::X && ImageOf(touch[static_cast<int>(Control::RightMenu)]) == Glyph::None);
        const Marks vive = DefaultMarks(Kind::Vive);
        CHECK(ImageOf(vive[static_cast<int>(Control::RightB)]) == Glyph::RMenu && ImageOf(vive[static_cast<int>(Control::RightTrigger)]) == Glyph::RT);
        CHECK(ImageOf(vive[static_cast<int>(Control::LeftB)]) == Glyph::LMenu && ImageOf(vive[static_cast<int>(Control::RightStickClick)]) == Glyph::RPad);
        CHECK(ImageOf(vive[static_cast<int>(Control::LeftStickClick)]) == Glyph::LPad && ImageOf(vive[static_cast<int>(Control::RightA)]) == Glyph::None);
        const Marks wmrImages = DefaultMarks(Kind::WindowsMR), frameImages = DefaultMarks(Kind::Frame);
        CHECK(ImageOf(wmrImages[static_cast<int>(Control::RightB)]) == Glyph::RMenu && ImageOf(wmrImages[static_cast<int>(Control::RightStickClick)]) == Glyph::RS);
        CHECK(ImageOf(frameImages[static_cast<int>(Control::LeftA)]) == Glyph::DDown && ImageOf(frameImages[static_cast<int>(Control::LeftB)]) == Glyph::DUp);
        CHECK(ImageOf(frameImages[static_cast<int>(Control::RightB)]) == Glyph::B && ImageOf(frameImages[static_cast<int>(Control::LeftMenu)]) == Glyph::None);
        {
            Marks m = DefaultMarks(Kind::Touch);
            ApplyMarks(m, "LeftA=DDown, RightStickClick=R PAD");
            CHECK(ImageOf(m[static_cast<int>(Control::LeftA)]) == Glyph::DDown && ImageOf(m[static_cast<int>(Control::RightStickClick)]) == Glyph::RPad);
        }
        Mark hidden;
        hidden.glyph = 'A';
        hidden.hide = true;
        CHECK(ImageOf(hidden) == Glyph::None);
        Mark grab;
        grab.text = "GRAB";
        CHECK(ImageOf(grab) == Glyph::None);
        const std::string icon = "<TEXTFORMAT LEADING=\"2\"><P ALIGN=\"LEFT\"><FONT FACE=\"$MAIN_Font\" SIZE=\"20\" COLOR=\"#FFFFFF\">Tab)</FONT></P></TEXTFORMAT>";
        CHECK(FontSizeOf(icon, 9) == 20 && FontSizeOf("<font face=\"x\">A</font>", 9) == 9 && ImagePixels(icon, 1.2f) == 24);
        CHECK(ImageHtml("img://NGVR_Glyph_A", 24) == "<img src=\"img://NGVR_Glyph_A\" width=\"24\" height=\"24\">");
        const std::string tutorial = "Hold <font face=\"$Controller_Buttons\">A</font> to exit Power Armor.";
        int changed = 0;
        const auto img = SwapGlyphRuns(tutorial, [](char) { return '\0'; }, &changed, [](char a_c, bool) { return a_c == 'A' ? std::string("<img>") : std::string(); });
        CHECK(changed == 1 && img == "Hold <font face=\"$Controller_Buttons\"><img></font> to exit Power Armor.");
        CHECK(SwapGlyphRuns(tutorial, [](char) { return '\0'; }, &changed) == tutorial && changed == 0);
        // words in their own run after the glyph, as the game writes them, so the image moves into that run
        const std::string runs = "<P><FONT FACE=\"$MAIN_Font\" SIZE=\"19\">Hold </FONT><FONT FACE=\"$Controller_Buttons_Inverted\" SIZE=\"26\">E</FONT>"
                                 "<FONT FACE=\"$MAIN_Font\" SIZE=\"19\"> to open</FONT></P>";
        CHECK(SwapGlyphRuns(runs, [](char) { return 'D'; }, &changed, [](char a_c, bool) { return a_c == 'D' ? std::string("<img>") : std::string(); }) ==
                  "<P><FONT FACE=\"$MAIN_Font\" SIZE=\"19\">Hold </FONT><FONT FACE=\"$MAIN_Font\" SIZE=\"19\"><img> to open</FONT></P>" &&
              changed == 1);
        CHECK(SwapGlyphRuns(runs, [](char) { return 'D'; }, &changed) ==
                  "<P><FONT FACE=\"$MAIN_Font\" SIZE=\"19\">Hold </FONT><FONT FACE=\"$Controller_Buttons_Inverted\" SIZE=\"26\">D</FONT>"
                  "<FONT FACE=\"$MAIN_Font\" SIZE=\"19\"> to open</FONT></P>" && changed == 1);
        // the first image stays in its run as the next run is a glyph's; the second moves into the words
        const std::string two = "<font face=\"$Controller_Buttons\">A</font><font face=\"$Controller_Buttons\">B</font><font face=\"m\">x</font>";
        CHECK(SwapGlyphRuns(two, [](char) { return '\0'; }, &changed, [](char a_c, bool) { return std::string("<i") + a_c + ">"; }) ==
                  "<font face=\"$Controller_Buttons\"><iA></font><font face=\"m\"><iB>x</font>" && changed == 2);
        Mark a;
        a.glyph = 'A';
        const auto crit = WithMarksBefore("<font face=\"$MAIN_Font\">CRITICAL</font>", { a, grab }, "$Controller_Buttons",
            [](const Mark& a_m) { return a_m.glyph ? std::string("<img>") : std::string(); });
        CHECK(crit == "<font face=\"$MAIN_Font\"><img> GRAB) CRITICAL</font>");
    }
    {
        Marks m = DefaultMarks(Kind::Vive);
        const ngvr::pad::Map maps[2]{ ngvr::pad::MapFrom("Centre:A,Edge:StickClick", false), ngvr::pad::MapFrom("Centre:A,Edge:Push", true) };
        PadMarks(m, maps);
        const auto at = [&](Control c) -> const Mark& { return m[static_cast<int>(c)]; };
        CHECK(at(Control::RightA).text == "R PAD" && ImageOf(at(Control::RightA)) == ngvr::glyphs::Glyph::RPadCentre);
        CHECK(at(Control::LeftA).text == "L PAD" && ImageOf(at(Control::LeftA)) == ngvr::glyphs::Glyph::LPadCentre);
        CHECK(at(Control::LeftStickClick).text == "L PAD EDGE" && ImageOf(at(Control::LeftStickClick)) == ngvr::glyphs::Glyph::LPadEdge);
        CHECK(at(Control::RightStickClick).None());   // no region of the right pad clicks it
        CHECK(at(Control::RightB).text == "R MENU" && at(Control::LeftB).text == "L MENU");
        CHECK(at(Control::RightTrigger).glyph == 'N');
        // one quarter is the game's arrow in a ring and NVVR's quarter image
        Marks q = DefaultMarks(Kind::Vive);
        const ngvr::pad::Map one[2]{ ngvr::pad::MapFrom("Down:Menu,Up:B,Left:StickClick,Right:StickClick", false), ngvr::pad::MapFrom("Down:StickClick", true) };
        PadMarks(q, one);
        CHECK(q[static_cast<int>(Control::RightStickClick)].glyph == 'V' && ImageOf(q[static_cast<int>(Control::RightStickClick)]) == ngvr::glyphs::Glyph::PadDown);
        CHECK(q[static_cast<int>(Control::LeftMenu)].glyph == 'V' && ImageOf(q[static_cast<int>(Control::LeftMenu)]) == ngvr::glyphs::Glyph::PadDown);
        CHECK(q[static_cast<int>(Control::LeftB)].text == "L MENU");   // its own button's mark kept
        CHECK(q[static_cast<int>(Control::LeftStickClick)].text == "L PAD" && ImageOf(q[static_cast<int>(Control::LeftStickClick)]) == ngvr::glyphs::Glyph::LPad);   // two quarters
        CHECK(q[static_cast<int>(Control::LeftA)].None());
        ApplyMarks(m, "RightA=A");
        CHECK(m[static_cast<int>(Control::RightA)].glyph == 'A' && ImageOf(m[static_cast<int>(Control::RightA)]) == ngvr::glyphs::Glyph::A);
    }
    {   // a tutorial as the HUD showed it (the 20:42 F10 session) reads as its record does
        const std::string shown = R"(<TEXTFORMAT INDENT="0" LEFTMARGIN="0" RIGHTMARGIN="0" LEADING="1"><P ALIGN="LEFT"><FONT FACE="$MAIN_Font" SIZE="19" COLOR="#FFFFFF" LETTERSPACING="0.000000" KERNING="1">Use </FONT><FONT FACE="$Controller_Buttons_Inverted" SIZE="26" COLOR="#FFFFFF" LETTERSPACING="0.000000" KERNING="1">K</FONT><FONT FACE="$MAIN_Font" SIZE="19" COLOR="#FFFFFF" LETTERSPACING="0.000000" KERNING="1"> to look around.</FONT></P></TEXTFORMAT>)";
        CHECK(TutorialKey(shown) == RecordKey("Use [RightStick] to look around."));
        CHECK(TutorialKey(shown) == "use\x01tolookaround.");
        CHECK(TutorialKey("Press <FONT FACE=\"$Controller_Buttons_Inverted\">I</FONT> to block. It&apos;s &quot;fine&quot;") == RecordKey("Press [SecondaryAttack] to block. It's \"fine\""));
        CHECK(TutorialKey("Press [E] to wait") == RecordKey("Press [Activate] to wait"));   // a keyboard's key in brackets
        CHECK(TutorialKey("Messages and tutorials appear here.") != RecordKey("Press [Activate] to wait"));

        // our words in the shown fonts: a pad glyph to swap, and a control's own carried past the swap
        const std::string mine = TutorialHtml(shown, "Press [G] near your face, or {C} to crit's");
        CHECK(mine.find("Use") == std::string::npos && mine.find("crit&apos;s") != std::string::npos);
        CHECK(mine.starts_with("<TEXTFORMAT INDENT=\"0\" LEFTMARGIN=\"0\" RIGHTMARGIN=\"0\" LEADING=\"1\"><P ALIGN=\"LEFT\"><FONT FACE=\"$MAIN_Font\""));
        int changed = 0;
        const auto swapped = SwapGlyphRuns(mine, [](char a_c) -> char {
            if (const char c = ControlOfMark(a_c)) return c;
            return a_c == 'G' ? 'I' : 0;   // the left trigger has VATS
        }, &changed);
        CHECK(changed == 2);
        CHECK(TutorialKey(swapped) == "press\x01nearyourface,or\x01tocrit's");
        CHECK(swapped.find(">I</FONT>") != std::string::npos && swapped.find(">C</FONT>") != std::string::npos);
        CHECK(swapped.find(kControlMark) == std::string::npos);

        // the rewrites follow the switches; the game's words stay where NGVR does as the game does
        TutorialFlags f;
        CHECK(!TutorialWords(0x1A54A0, f) && !TutorialWords(0x056986, f) && !TutorialWords(0x1E04CA, f) && !TutorialWords(0x123456, f));
        f.raiseToBlock = f.aimUnmapped = f.reloadByHand = f.vatsFire = f.vatsCrit = true;
        f.eject = 'A';
        f.critGlyph = 'C';
        CHECK(TutorialWords(0x1A54A0, f)->find("across your face") != std::string::npos);
        CHECK(TutorialWords(0x056986, f)->find("press {A} to drop") != std::string::npos);
        CHECK(TutorialWords(0x1E04CA, f)->find("press {C} to make") != std::string::npos);
        CHECK(TutorialWords(0x1E04CE, f)->empty());   // switching targets isn't how bFire's V.A.T.S. works: hidden
        f.vatsCrit = false;
        CHECK(TutorialWords(0x1E04CA, f)->empty());
        f.critGlyph2 = 'A';
        f.vatsCrit = true;
        CHECK(TutorialWords(0x1E04CA, f)->find("{C} or {A}") != std::string::npos);
        CHECK(!TutorialWords(0x044A61, f));
        f.pipboyEnter = GlyphOfSlot(7, 0);   // the user's: sLeftB=Pipboy, not swapped
        f.pipboyExit = GlyphOfSlot(5, 1);    // sMenuRightB=B
        CHECK(*TutorialWords(0x044A61, f) == "Press {B} to exit the Pip-Boy. To enter, press {D}.");
        CHECK(GlyphOfSlot(4, 0) == 'C' && GlyphOfSlot(0, 1) == 'N' && GlyphOfSlot(2, 1) == 0);
        CHECK(ImageOfGlyph(kRightGripMark) == ngvr::glyphs::Glyph::RGrip && ImageOfGlyph(kLeftGripMark) == ngvr::glyphs::Glyph::LGrip);
        CHECK(PadBitsOfGlyph('s') == 0xF && PadBitsOfGlyph('T') == 0x4 && PadBitsOfGlyph('I') == 0x10000 && PadBitsOfGlyph('K') == 0);
        // every reworded text survives the html round trip, so a second look at the field finds it unchanged
        for (const auto id : kTutorialForms)
            if (const auto words = TutorialWords(id, f); words && !words->empty()) {
                const auto html = TutorialHtml(shown, *words);
                CHECK(TutorialKey(html) == TutorialKey(TutorialHtml(html, *words)));
                CHECK(html.find("{") == std::string::npos && html.find("[") == std::string::npos);
            }
    }
    {   // the game's texts of kTutorialForms (Fallout4.esm, English): no two read alike, or one would take the other's words
        const char* const texts[]{ "Press [SecondaryAttack] to block.", "Hold [SecondaryAttack] to aim your gun.",
            "With a gun equipped, you can hold [SecondaryAttack] to aim.", "Press [Melee] to power attack.",
            "To perform melee attacks while wielding a gun, press [Melee].",
            "To throw grenades or place mines, equip them in the Pip-Boy, then hold and release [Melee].",
            "Hold and release [Melee] to throw grenades or place mines.", "Press [ReadyWeapon] to reload a gun.",
            "While wielding a gun, press [ReadyWeapon] to reload.", "Press [VATS] to target enemies in V.A.T.S.",
            "Approach an enemy and press [VATS] to use V.A.T.S.",
            "To mark a target for attack, press [Pick]. Guns can target specific limbs with [Leftstick]. Melee weapons cannot target limbs.",
            "Switch to nearby enemies with [RightStick]. Press [Accept] to execute your attacks.",
            "Successful V.A.T.S. attacks add to your \"Crit\" meter. Once your Crit meter is filled, press [Jump] while firing to unleash a devastating attack.",
            "Hold [TogglePOV] and move [Rightstick] up and down to adjust your view.",
            "Press [Cancel] to exit the Pip-Boy. To enter, press [Pipboy].", "Press [PipBoy] to bring up the Pip-Boy.",
            "Laser Muskets can be charged by pressing [ReadyWeapon] repeatedly. The more charges, the higher the damage. \n" };
        static_assert(std::size(texts) == std::size(kTutorialForms));
        for (std::size_t i = 0; i < std::size(texts); ++i)
            for (std::size_t j = i + 1; j < std::size(texts); ++j) CHECK(RecordKey(texts[i]) != RecordKey(texts[j]));
    }
    std::printf("PromptsTests passed\n");
    return 0;
}
