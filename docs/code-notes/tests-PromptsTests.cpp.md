# Comments from tests/PromptsTests.cpp

Every comment taken out of `tests/PromptsTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PromptsLogic.h"`:

PromptsTests.cpp - a button hint's glyph for the VR controls.

**Line 11**, before `const std::string map[12]{ "RT", "LT", "RB", "None", "A", "B", "X", "Y", "RS", "LS", "None", "Start" };`:

NGVR.ini's defaults.

**Line 15**, after `{`: What the game wrote, as logged in run bh3 (the mouse mode) and bh4 (the pad).

**Line 22**, after `{`: Keys: each to the control that sends it, and that control's own letter. Nothing sends Enter, X or Z.

**Line 32**, before `CHECK(KeyOfLabel("Mouse1)") == kLeftMouse);`:

The Pip-Boy map's place marker, "Mouse1)": the laser's click, the trigger on its hand.

**Line 37**, after `{`: Pad glyphs: A B X Y, the sticks' clicks, triggers and menu are already the Quest's; RB is the right grip, which the font can't draw.

**Line 40**, after `CHECK(Wanted(Shown{ true, true, "G" }, map, keys) == 0);`: LB: nothing presses it

**Line 45**, before `const std::string swapped[12]{ "RT", "LT", "RB", "None", "X", "B", "A", "Y", "RS", "LS", "None", "Start" };`:

A different layout: X on the right A shows the X glyph's control.

**Line 50**, after `{`: The glyph goes in with the font changed and the rest kept; what that gives reads back as wanted, so it's stable.

**Line 58**, after `{`: Left-handed, a control that swaps is pressed with the other hand, and its hint names that one: the attack (RT) on the left

**Line 59**, before `bool moved[12]{ true, true, true, true };`:

trigger. One that doesn't swap keeps its own; the laser's click is on the laser's hand as given.

**Line 62**, after `CHECK(Wanted(Shown{ true, true, "N" }, map, keys, 0, moved) == 'I');`: RT: the left trigger now

**Line 63**, after `CHECK(Wanted(Shown{ true, true, "I" }, map, keys, 0, moved) == 'N');`: LT: the right

**Line 64**, after `CHECK(Wanted(Shown{ true, true, "A" }, map, keys, 0, moved) == 0);`: A stays right A, which the glyph is already

**Line 70**, after `{`: Words and a glyph in one field, as the HUD's tutorial: only the controller font's one-character runs change, the rest kept.

**Line 78**, before `const std::string words = R"(<FONT FACE="$MAIN_Font">A</FONT><FONT FACE="$Controller_Buttons_inverted">AB</FONT><font face="$controller_buttons">B</fo`:

The main font's "A" and a two-character controller run are words, not glyphs.

**Line 83**, before `const std::string box = R"(<FONT FACE="$MAIN_Font">Move with </FONT><FONT FACE="$Controller_Buttons_Inverted" SIZE="26">t</FONT><FONT FACE="$MAIN_Font`:

The workshop's box, as the game's sibling runs (wtb3): each d-pad glyph's way at the start of the words' run after it, in their
font; other glyphs, a glyph run after a glyph, a glyph with no run after it and the main font's letters left alone.

**Line 90**, after `{`: bCritPrompt: the crit meter's label with the controls that arm a critical before its word, inside its font tag.

**Line 98**, after `{`: bFavouriteStickClick: the RB glyph to the quick menu's stick click, RS on the right, LS on the left; nothing else changes.

**Line 102**, after `CHECK(FavouriteGlyph(Shown{ true, true, "G" }, 1) == 0);`: LB

**Line 106**, after `{`: sController: the kind from the runtime's name or the setting, and its marks.

**Line 134**, before `CHECK(WantedMark(Shown{ true, false, "R)" }, map, keys, index).glyph == 'A');`:

the hints: Index's left A shows A where Touch shows X; the grip (sRightGrip=RB) a word; Vive's B the menu word

**Line 146**, before `Marks m = touch;`:

sMarks over them

**Line 157**, before `const std::string html = "<TEXTFORMAT><P><FONT FACE=\"$Controller_Buttons_inverted\" SIZE=\"20\" COLOR=\"#FFFFFF\">L</FONT></P></TEXTFORMAT>";`:

the word goes into the hint's font, size and colour kept

**Line 162**, after `{`: [Prompts] bTrueHints: one rule for every hint. The quick menu's stick click (the right, the user's) never reaches the game, so

**Line 163**, before `const int hands[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };   // kControlHand`:

the pad's RS is pressed by nothing and its hint goes (the Pip-Boy's Inspect, the user's play test, 18 Nov, item 7).

**Line 170**, after `CHECK(WantedMark(Shown{ true, true, "M" }, map, keys, touch, 1, nullptr, taken).hide);`: RS

**Line 171**, after `CHECK(WantedMark(Shown{ true, true, "H" }, map, keys, touch, 1, nullptr, taken).None());`: LS: the left click, drawn already

**Line 178**, before `std::string twice[12];`:

Another control on the same button presses it: that one's shown, not hidden.

**Line 181**, after `twice[10] = "RS";`: the right menu button, Index's B

**Line 184**, before `CHECK(WantedMark(Shown{ true, true, "G" }, map, keys, touch, 1, nullptr, taken).None());`:

A pad button no control is mapped to (LB) is left as drawn, not hidden: nothing says it can't be pressed some other way.

**Line 186**, before `CHECK(WantedMark(Shown{ true, false, "TAB)" }, map, keys, touch, 1, nullptr, taken).glyph == 'B');`:

The mouse mode's keys: one a control sends shows that control; one none sends stays as drawn.

**Line 190**, before `for (int q = -1; q <= 1; ++q) {`:

The round trip, for every pad glyph and each place for the quick menu: a control a hint names is one whose press reaches the game.

**Line 199**, after `{`: [Prompts] bTrueHints by the route (RouteLogic.h): the hint audit's cases (HANDOFF "The hint audit", the user's INI).

**Line 202**, after `const auto Keys = [](Now a_n) { a_n.mouse = true; return RouteOf(a_n); };`: the mouse mode's route, for a key

**Line 214**, before `CHECK(RoutedMark(Shown{ true, true, "D" }, RouteOf(n), Keys(n), touch, &c).None() && c == Control::None);`:

A pad menu. The conversation's Y choice: no control is set to Y, so as drawn.

**Line 216**, before `CHECK(RoutedMark(Shown{ true, true, "M" }, RouteOf(n), Keys(n), touch).hide && RoutedMark(Shown{ true, true, "N" }, RouteOf(n), Keys(n), touch).hide);`:

Inspect (RS) on the quick menu's stick click, RT where the laser's trigger clicks: nothing presses them, hidden.

**Line 218**, before `CHECK(RoutedMark(Shown{ true, true, "G" }, RouteOf(n), Keys(n), touch, &c).glyph == 'I' && c == Control::LeftTrigger);`:

LB (FallUI's settings, PREV RANK): the left trigger, VATS's by the head.

**Line 220**, before `CHECK(RoutedMark(Shown{ true, true, "C" }, RouteOf(n), Keys(n), touch, &c).None() && c == Control::LeftA);`:

X: the left A, the Quest's own X; on Index, its A.

**Line 223**, before `CHECK(RoutedMark(Shown{ true, true, "O" }, RouteOf(n), Keys(n), touch, &c).glyph == 'D' && c == Control::LeftB);`:

Start: the left B, then the left menu button once the Pip-Boy has the left B as Y; Y (PERK CHART) is the left B there.

**Line 228**, after `{`: [Prompts] bWorkshopExit: the workshop's EXIT (View, E), which nothing sends, is the off hand's upper button held (trd1).

**Line 238**, after `{`: The triggers' pair glyph J (the robot workbench's ROTATE). LT on the left trigger, RT where the laser's trigger clicks:

**Line 239**, before `Now m = n;`:

the left half alone, as nothing presses RT.

**Line 245**, before `m.gripTriggers = true;`:

[Input] sGripTriggerMenus: the grips are LT and RT, so both grips, the left trigger's half first.

**Line 253**, before `CHECK(!RoutedMark(Shown{ true, true, "I" }, RouteOf(m), Keys(m), touch).Pair());`:

One glyph alone is never a pair.

**Line 257**, before `n.mouse = true;`:

The mouse mode: keys, the click; Enter none sends.

**Line 263**, before `CHECK(RoutedMark(Shown{ true, true, "A" }, RouteOf(n), Keys(n), touch, &c).None() && c == Control::RightA);`:

The Pip-Boy's map as NGVR's mouse mode starts (hbr16): the game still draws PLACE MARKER's pad glyph a moment. A glyph goes by
the pad's route: the right A, not hidden.

**Line 266**, before `Now l = n;`:

Left-handed, the A buttons swapped: control 4 (Activate, A) on the left hand is the left A there.

**Line 271**, before `n.laserHand = -1;`:

The workshop's two modes, General pointing at something: A is the right trigger's tap, RB (the grip's) nothing.

**Line 280**, before `{`:

[Prompts] bNvvrGlyphs: which glyphs become NVVR's images, their size from the field's text, and the html.

**Line 285**, after `CHECK(ImageOfGlyph('L') == Glyph::None && ImageOfGlyph('O') == Glyph::None && ImageOfGlyph('X') == Glyph::None);`: RB, menu, a pill

**Line 291**, after `{`: a tutorial's runs: a V the game wrote keeps its arrow, a V a mark gave (the Frame's left A for the game's X) is the d-pad

**Line 312**, after `{`: sMarks' d-pad names, and a word naming the pad: the same images

**Line 327**, before `const std::string tutorial = "Hold <font face=\"$Controller_Buttons\">A</font> to exit Power Armor.";`:

The tutorial's runs: each glyph run's character drawn as its image, the words kept.

**Line 333**, before `const std::string runs = "<P><FONT FACE=\"$MAIN_Font\" SIZE=\"19\">Hold </FONT><FONT FACE=\"$Controller_Buttons_Inverted\" SIZE=\"26\">E</FONT>"`:

Words in a run of their own after it, as the game writes them: the image goes at that run's start, its own run dropped.

**Line 339**, before `CHECK(SwapGlyphRuns(runs, [](char) { return 'D'; }, &changed) ==`:

Without an image the run stays, its glyph swapped.

**Line 343**, before `const std::string two = "<font face=\"$Controller_Buttons\">A</font><font face=\"$Controller_Buttons\">B</font><font face=\"m\">x</font>";`:

Two glyph runs in a row: the first stays in its run (the next is a glyph's), the second moves.

**Line 347**, before `Mark a;`:

The crit label: an image mark's html first, a word's as before.

**Line 354**, after `{`: [Input] sPadRegions: the wands' pads by region. The defaults: the right (turning) pad's centre is its A, the left (moving) pad's

**Line 355**, before `Marks m = DefaultMarks(Kind::Vive);`:

centre its X and its edge its stick click; the menu buttons keep their own marks.

**Line 366**, before `Marks q = DefaultMarks(Kind::Vive);`:

One quarter: the game's arrow in a ring, NVVR's quarter; a region pressing the menu button the hand has none of.

**Line 375**, before `ApplyMarks(m, "RightA=A");`:

sMarks still over them, the image going with the mark it replaces.
