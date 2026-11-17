// PromptsTests.cpp - a button hint's glyph for the VR controls.
#include "PromptsLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::prompts;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    // NGVR.ini's defaults.
    const std::string map[12]{ "RT", "LT", "RB", "None", "A", "B", "X", "Y", "RS", "LS", "None", "Start" };
    const std::string keys[6]{ "E", "Tab", "R", "T", "None", "Esc" };

    {   // What the game wrote, as logged in run bh3 (the mouse mode) and bh4 (the pad).
        const Shown key = ReadShown(R"(<TEXTFORMAT INDENT="0" LEFTMARGIN="0" RIGHTMARGIN="0" LEADING="2"><P ALIGN="LEFT"><FONT FACE="$MAIN_Font" SIZE="20" COLOR="#FFFFFF" LETTERSPACING="0.000000" KERNING="1">TAB)</FONT></P></TEXTFORMAT>)");
        CHECK(key.ok && !key.glyph && key.text == "TAB)");
        const Shown pad = ReadShown(R"(<TEXTFORMAT INDENT="0" LEFTMARGIN="0" RIGHTMARGIN="0" LEADING="2"><P ALIGN="LEFT"><FONT FACE="$Controller_buttons_inverted" SIZE="20" COLOR="#FFFFFF" LETTERSPACING="0.000000" KERNING="1">L</FONT></P></TEXTFORMAT>)");
        CHECK(pad.ok && pad.glyph && pad.text == "L");
        CHECK(!ReadShown("plain").ok);
    }
    {   // Keys: each to the control that sends it, and that control's own letter. Nothing sends Enter, X or Z.
        CHECK(KeyOfLabel("TAB)") == 0x09 && KeyOfLabel("R)") == 'R' && KeyOfLabel("Enter)") == 0x0D && KeyOfLabel(" Esc) ") == 0x1B && KeyOfLabel(")") == 0);
        CHECK(ControlOfKey(KeyOfLabel("TAB)"), keys) == Control::RightB);
        CHECK(Wanted(Shown{ true, false, "TAB)" }, map, keys) == 'B');
        CHECK(Wanted(Shown{ true, false, "R)" }, map, keys) == 'C');    // left A, which the Quest calls X
        CHECK(Wanted(Shown{ true, false, "T)" }, map, keys) == 'D');
        CHECK(Wanted(Shown{ true, false, "E)" }, map, keys) == 'A');
        CHECK(Wanted(Shown{ true, false, "Esc)" }, map, keys) == 'O');
        CHECK(Wanted(Shown{ true, false, "Enter)" }, map, keys) == 0);
        CHECK(Wanted(Shown{ true, false, "Z)" }, map, keys) == 0);
        // The Pip-Boy map's place marker, "Mouse1)": the laser's click, the trigger on its hand.
        CHECK(KeyOfLabel("Mouse1)") == kLeftMouse);
        CHECK(Wanted(Shown{ true, false, "Mouse1)" }, map, keys) == 'N');
        CHECK(Wanted(Shown{ true, false, "Mouse1)" }, map, keys, 0) == 'I');
    }
    {   // Pad glyphs: A B X Y, the sticks' clicks, triggers and menu are already the Quest's; RB is the right grip, which the font can't draw.
        for (const char c : { 'A', 'B', 'C', 'D', 'H', 'M', 'N', 'I', 'O' }) CHECK(Wanted(Shown{ true, true, std::string(1, c) }, map, keys) == 0);
        CHECK(Wanted(Shown{ true, true, "L" }, map, keys) == 0);
        CHECK(Wanted(Shown{ true, true, "G" }, map, keys) == 0);   // LB: nothing presses it
        for (const char c : { 'J', 'Y', 'X' }) CHECK(Wanted(Shown{ true, true, std::string(1, c) }, map, keys) == 0);   // the triggers' other shapes
        const std::string triggersSwapped[12]{ "LT", "RT", "RB", "None", "A", "B", "X", "Y", "RS", "LS", "None", "Start" };
        CHECK(Wanted(Shown{ true, true, "Y" }, triggersSwapped, keys) == 'N');   // the LT pill, pressed by the right trigger
        CHECK(PadOfGlyph('Y') == "lt" && PadOfGlyph('X') == "rt" && PadOfGlyph('a').empty());
        // A different layout: X on the right A shows the X glyph's control.
        const std::string swapped[12]{ "RT", "LT", "RB", "None", "X", "B", "A", "Y", "RS", "LS", "None", "Start" };
        CHECK(Wanted(Shown{ true, true, "C" }, swapped, keys) == 'A');
        CHECK(Wanted(Shown{ true, true, "A" }, swapped, keys) == 'C');
    }
    {   // The glyph goes in with the font changed and the rest kept; what that gives reads back as wanted, so it's stable.
        const std::string html = R"(<TEXTFORMAT LEADING="2"><P ALIGN="LEFT"><FONT FACE="$MAIN_Font" SIZE="20" COLOR="#FFFFFF" KERNING="1">TAB)</FONT></P></TEXTFORMAT>)";
        const std::string out = WithGlyph(html, 'B', "$Controller_Buttons_inverted");
        CHECK(out == R"(<TEXTFORMAT LEADING="2"><P ALIGN="LEFT"><FONT FACE="$Controller_Buttons_inverted" SIZE="20" COLOR="#FFFFFF" KERNING="1">B</FONT></P></TEXTFORMAT>)");
        const Shown back = ReadShown(out);
        CHECK(back.glyph && back.text == "B" && Wanted(back, map, keys) == 0);
        CHECK(WithGlyph("no font", 'A', "$F") == R"(<font face="$F">A</font>)");
    }
    {   // Left-handed, a control that swaps is pressed with the other hand, and its hint names that one: the attack (RT) on the left
        // trigger. One that doesn't swap keeps its own; the laser's click is on the laser's hand as given.
        bool moved[12]{ true, true, true, true };
        CHECK(OtherHand(Control::RightA) == Control::LeftA && OtherHand(Control::LeftMenu) == Control::RightMenu && OtherHand(Control::None) == Control::None);
        CHECK(Wanted(Shown{ true, true, "N" }, map, keys, 0, moved) == 'I');   // RT: the left trigger now
        CHECK(Wanted(Shown{ true, true, "I" }, map, keys, 0, moved) == 'N');   // LT: the right
        CHECK(Wanted(Shown{ true, true, "A" }, map, keys, 0, moved) == 0);     // A stays right A, which the glyph is already
        CHECK(Wanted(Shown{ true, false, "Mouse1)" }, map, keys, 0, moved) == 'I');
        bool buttons[12]{};
        buttons[4] = true;   // right A swapped: E) is the left A's, X
        CHECK(Wanted(Shown{ true, false, "E)" }, map, keys, 1, buttons) == 'C');
    }
    {   // Words and a glyph in one field, as the HUD's tutorial: only the controller font's one-character runs change, the rest kept.
        const std::string html = R"(<P ALIGN="LEFT"><FONT FACE="$MAIN_Font" SIZE="18">Hold </FONT><FONT FACE="$Controller_Buttons" SIZE="18">A</FONT><FONT FACE="$MAIN_Font" SIZE="18"> to exit Power Armor.</FONT></P>)";
        int changed = -1;
        const auto out = SwapGlyphRuns(html, [](char c) { return ArmorActivateGlyph(c, 0); }, &changed);
        CHECK(changed == 1);
        CHECK(out == R"(<P ALIGN="LEFT"><FONT FACE="$MAIN_Font" SIZE="18">Hold </FONT><FONT FACE="$Controller_Buttons" SIZE="18">C</FONT><FONT FACE="$MAIN_Font" SIZE="18"> to exit Power Armor.</FONT></P>)");
        CHECK(SwapGlyphRuns(out, [](char c) { return ArmorActivateGlyph(c, 0); }, &changed) == out && changed == 0);   // done already
        CHECK(SwapGlyphRuns(html, [](char c) { return ArmorActivateGlyph(c, 1); }, &changed) == html && changed == 0);  // left-handed: A is the off hand's
        // The main font's "A" and a two-character controller run are words, not glyphs.
        const std::string words = R"(<FONT FACE="$MAIN_Font">A</FONT><FONT FACE="$Controller_Buttons_inverted">AB</FONT><font face="$controller_buttons">B</font>)";
        CHECK(SwapGlyphRuns(words, [](char c) { return ArmorActivateGlyph(c, 0); }, &changed) == words && changed == 0);
        CHECK(ArmorActivateGlyph('B', 0) == 0 && ArmorActivateGlyph('a', 0) == 0 && ArmorActivateGlyph('A', 0) == 'C');
        CHECK(SwapGlyphRuns("no tags", [](char) { return 'Z'; }) == "no tags");
        CHECK(SwapGlyphRuns("<FONT FACE=\"$Controller_Buttons\">A", [](char) { return 'Z'; }) == "<FONT FACE=\"$Controller_Buttons\">A");   // unclosed
    }
    {   // bFavouriteStickClick: the RB glyph to the quick menu's stick click, RS on the right, LS on the left; nothing else changes.
        CHECK(FavouriteGlyph(Shown{ true, true, "L" }, 1) == 'M');
        CHECK(FavouriteGlyph(Shown{ true, true, "L" }, 0) == 'H');
        CHECK(FavouriteGlyph(Shown{ true, true, "L" }, -1) == 0);    // no quick menu click
        CHECK(FavouriteGlyph(Shown{ true, true, "G" }, 1) == 0);     // LB
        CHECK(FavouriteGlyph(Shown{ true, false, "L" }, 1) == 0);    // the main font's L, a key
        CHECK(FavouriteGlyph(Shown{ true, true, "LL" }, 1) == 0);
    }
    std::printf("PromptsTests passed\n");
    return 0;
}
