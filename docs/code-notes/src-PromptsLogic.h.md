# Comments from src/PromptsLogic.h

Every comment taken out of `src/PromptsLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "InputLogic.h"`:

PromptsLogic.h - which VR control a button hint means, and the game's own glyph for it. Tested in tests/PromptsTests.cpp.

A hint's icon is one text field (IconHolderInstance.IconAnimInstance.Icon_tf). With the pad connected it holds one character in the
controller font ($Controller_Buttons, or _inverted), which draws a pad button; with the pad hidden for the laser's mouse mode, it holds
the key in the main font, as "R)". Read off the font (run bh6, a character a hint): A B C D are A B X Y, E the view button, G and L the
shoulders, H and M the stick clicks, I and N the triggers, O the menu button, F and K the sticks moved, X and Y the triggers again as
wide pills; the lower case is the PlayStation set. T U V W are Left, Right, Down and Up, the d-pad's directions drawn as arrows in a
ring (V seen in glF0), and P Q R S are positive, negative, question and neutral (BSButtonHint's NameToTextMap, MainMenu.swf).

**Line 27**, before `enum class Control : int`:

The VR controls, in the order of Settings::map ([Input] sRightTrigger to sLeftMenu).

**Line 34**, before `inline std::string_view PadOfGlyph(char a_c)`:

The pad button a glyph of the controller font draws, by the name [Input] gives it ("a", "rb", "start"), or "" for none of them.

**Line 54**, before `inline char GlyphOfControl(Control a_c)`:

The game's glyph for a VR control: the Quest's own letters (its left A and B are X and Y), its triggers, stick clicks and menu
button. 0 for the grips, which the font has nothing for.

**Line 72**, before `enum class Kind : int { Touch, Index, Vive, WindowsMR, Frame };`:

[Prompts] sController: the kind of controllers in your hands, which decides what each control's hint shows. Touch has A and B on
the right, X and Y on the left (Quest, Rift, Vive Cosmos and Focus, Reverb G2, and any the runtime names that isn't known here);
Index has A and B on each hand; Vive's wands have a menu button over a pad and no A; Windows' first motion controllers a menu button,
a pad and a stick, and no A. Frame (the Steam Frame's) has A B X Y all on the right and a d-pad on the left: SteamVR's legacy
binding for it (drivers/frame_controller, legacy_bindings_frame_controller.json) gives the right's A as A and its B, X and Y all
as B, the left's d-pad down as A and its up, left and right as B, and either bumper as that hand's trigger.

**Line 81**, before `struct Mark`:

What a control's hint shows: one character of the game's controller font, its pad glyphs; or where those have nothing for the
button, a word in the hint's own font, shown as the game shows a key ("R GRIP)"). Neither: the hint's left as the game drew it.

**Line 87**, after `bool        hide = false;`: [Prompts] bTrueHints: no control does it here, so the hint goes (WantedMark)

**Line 88**, before `char        glyph2 = 0;`:

The font's pair glyph J, LT and RT together (the robot workbench's ROTATE): the right trigger's half, where the halves are
different controls' (RoutedMark); glyph and text are then the left trigger's half. Empty for one button.

**Line 92**, before `glyphs::Glyph image = glyphs::Glyph::None;`:

[Prompts] bNvvrGlyphs: the image instead of the glyph's or the word's (ImageOf), where neither says it: a pad's region pressed.

**Line 98**, after `using Marks = std::array<Mark, 12>;`: by Control, in Settings::map's order

**Line 113**, before `inline Kind KindOfRuntime(std::string_view a_name)`:

The kind from what the runtime calls the controllers: OpenVR's Prop_ControllerType_String ("oculus_touch", "knuckles",
"vive_controller", "holographic_controller", "frame_controller") or OpenXR's interaction profile
("/interaction_profiles/valve/index_controller", "/interaction_profiles/valve/frame_controller_valve").

**Line 126**, before `inline std::optional<Kind> KindOfSetting(std::string_view a_s)`:

[Prompts] sController's word; nullopt for "auto", empty, or a word it doesn't know: the runtime's then.

**Line 134**, before `inline Marks DefaultMarks(Kind a_k)`:

The marks a kind has: the pad's glyphs where its buttons are the pad's (the triggers, Touch's letters, the stick clicks, the menu
button), words where they aren't (the grips; the wands' menu button and pad). Vive's and Windows' A is no button: left alone. The
Frame's right B is B (X and Y press it too), its left A and B the d-pad's down and up (left and right press B too), its left menu
the view button.

**Line 179**, before `inline void PadMarks(Marks& a_marks, const pad::Map (&a_maps)[2])`:

[Input] sPadRegions: each hand's pad (a_maps by hand, 0 left) as the controls its regions press, over a kind's marks. A control a
region presses is marked as that region: the centre "R PAD" (NVVR's image the centre pressed), the band round it "R PAD EDGE" (the
band), one quarter the game's arrow in a ring that way (the quarter), more than that "R PAD" (the whole pad). The hand's A and stick
click no region presses have no mark; its B and menu button keep the button's own (the wands' menu button is B).

**Line 228**, before `inline char GlyphOfName(std::string_view a_name)`:

A pad button's name, as [Prompts] sMarks gives it, to its glyph: A B X Y, LB RB, LT RT, LS RS (the stick clicks), Menu, View, and
the d-pad's DUp DDown DLeft DRight. 0 if it's none of them.

**Line 241**, before `inline void ApplyMarks(Marks& a_marks, std::string_view a_text, int* a_bad = nullptr)`:

[Prompts] sMarks over a kind's marks: "Control=what, ...". Control is one of kControlNames; what is a pad button's name (GlyphOfName)
for its glyph, None to leave the hint as the game drew it, or any other word, shown as the game shows a key. An entry it can't
read is left out, and counted in a_bad.

**Line 272**, before `inline Control ControlOfPad(std::string_view a_pad, const std::string (&a_map)[12], const bool* a_taken = nullptr)`:

The first VR control [Input] maps to this pad button. a_taken, if given: for each control in Settings::map's order, whether its
press never reaches the game now (InputLogic.h ReachesGame); those are passed over.

**Line 282**, after `constexpr int kLeftMouse = 0x01;`: VK_LBUTTON

**Line 284**, before `inline int KeyOfLabel(std::string_view a_label)`:

The key a hint names in the mouse mode, "R)" or "TAB)", as a virtual key; 0 if it isn't one. The left mouse button, as the Pip-Boy's map
names it ("Mouse1)", place marker), is kLeftMouse.

**Line 297**, before `inline Control ControlOfKey(int a_vk, const std::string (&a_keys)[6], int a_laserHand = 1)`:

The VR control that sends this key in the mouse mode ([Laser] sRightA, sRightB, sLeftA, sLeftB, sRightMenu, sLeftMenu). The left mouse
button is the laser's click: the trigger on [Laser] iHand's hand (0 left).

**Line 309**, before `struct Shown`:

An Icon_tf's htmlText, as the game writes it: <TEXTFORMAT ...><P ...><FONT FACE="..." SIZE="20" COLOR="#FFFFFF" ...>R)</FONT></P></TEXTFORMAT>.

**Line 313**, after `bool        glyph = false;`: in the controller font

**Line 314**, after `std::string text;`: what's between the font tags

**Line 332**, before `inline std::string WithContent(std::string_view a_html, std::string_view a_content, std::string_view a_font)`:

The same html with this font and these characters between its tags, its size and colour kept.

**Line 348**, before `inline std::string WithGlyph(std::string_view a_html, char a_glyph, std::string_view a_font) { return WithContent(a_html, std::string_view(&a_glyph, 1`:

The same html with the controller font and this glyph.

**Line 350**, before `inline std::string KeyText(const Mark& a_m)`:

What a word mark shows: the word as the game shows a key, "R GRIP)". A pair, its halves split by a slash: "L GRIP/R GRIP)", a
glyph half by its pad button's name ("LT/R GRIP)").

**Line 363**, before `inline Mark SecondOf(const Mark& a_m)`:

A pair's right trigger half as a mark of its own.

**Line 372**, before `inline glyphs::Glyph ImageOfGlyph(char a_glyph)`:

[Prompts] bNvvrGlyphs: the controllers' glyph (GlyphLogic.h, the user's NVVR design) drawn for a pad glyph of the game's controller
font: A B X Y, the triggers, the stick clicks as the sticks, the d-pad's arms. None for the rest (the bumpers, menu, view, the
Pip-Boy's trigger pills), which keep the font's.

**Line 393**, before `inline glyphs::Glyph ImageOfGameGlyph(char a_glyph) { return a_glyph >= 'T' && a_glyph <= 'W' ? glyphs::Glyph::None : ImageOfGlyph(a_glyph); }`:

[Prompts] bNvvrGlyphs: a glyph the game draws itself, no control's mark in its place, drawn as NVVR's image all the same where it's
already the right button: as ImageOfGlyph, but not T U V W. The game draws its directions with those, an arrow in a ring, which
a d-pad's cross would make a button a Touch controller hasn't; NVVR's d-pad is for a control's mark (the Frame's, sMarks' DUp).

**Line 397**, before `inline glyphs::Glyph ImageOf(const Mark& a_m)`:

A mark's: its glyph's, or the words for the buttons the pad has none for as theirs: the grips, the wands' (and Windows') menu
buttons, the wands' pads. A hidden mark and any other word: none.

**Line 410**, before `inline int FontSizeOf(std::string_view a_html, int a_default)`:

The first font size in a text field's html (its SIZE="20"), or a_default.

**Line 419**, before `inline std::string ImageHtml(std::string_view a_url, int a_pixels) { return std::format("<img src=\"{}\" width=\"{}\" height=\"{}\">", a_url, a_pixels`:

An image as a text field's html shows it inline, a_pixels square: Scaleform's <img>, its address one the game's image loader knows.

**Line 421**, before `inline int ImagePixels(std::string_view a_html, float a_scale) { return std::max(4, static_cast<int>(FontSizeOf(a_html, 20) * a_scale + 0.5f)); }`:

How big the image is in a field whose html this is: its text's size times a_scale, at least 4 pixels.

**Line 424**, before `template <class F>`:

A text field of words with glyphs among them, as the HUD's tutorial ("Hold (A) to exit Power Armor."): each run in the controller
font holding one character is given a_swap's glyph for it (a_swap returns 0, or the same, to keep it). The rest of the html, the
font tags' size and colour included, is kept as it is. a_changed, if given, counts the runs changed. a_image, if given, is the html
a run's glyph (after the swap) is drawn as instead, or empty for the glyph itself ([Prompts] bNvvrGlyphs); its second argument is
true where a_swap gave that glyph (returned one), false for the game's own (ImageOfGameGlyph then). An image whose run is
followed at once by another font run goes at the start of that run, its own run dropped: an image in a run of its own with the
words in the next drew every letter after it as the image (wse2), while an image with words after it in one run draws right (the
crit label's).

**Line 455**, after `out.resize(out.size() - (tagEnd + 1 - tag));`: this run's own tag back out

**Line 474**, before `inline std::string WithDpadWords(std::string_view a_html)`:

The workshop's first-time box with [Workshop] bTwoModes: its d-pad glyphs become the off hand's stick, one glyph for all four, so
each d-pad run is followed by the way to push it, as [Input] bFlickSkipsLine's SKIP is (its glyph, and DOWN). The font's T U V W (t
u v w too) are left, right, down and up. The word goes at the start of the words' run after the glyph, in their font: a word in no
run of its own after a glyph drawn as NVVR's image ([Prompts] bNvvrGlyphs) was drawn as that image, every letter after it too (wtb3).
A glyph with no words' run after it gets no word. The rest of the html is kept as it is.

**Line 515**, before `inline std::string WithMarksBefore(std::string_view a_html, const std::vector<Mark>& a_marks, std::string_view a_glyphFont,`:

[VATS] bCritPrompt: a label's html (the crit meter's "CRIT") with these marks before its words, each a glyph in a_glyphFont or a word
as the game shows a key, then a space. They go inside the label's font tag, so its size and colour are theirs. The html as it is
when no mark shows anything or it has no font tag.

**Line 538**, before `inline char ArmorActivateGlyph(char a_glyph, int a_offHand, const Marks* a_marks = nullptr)`:

In power armor with [Input] bPowerArmorExitOffHand, the off hand's lower button is the game's Activate, pad A: a glyph of pad A is
that button's (a_offHand 0 the left, X; 1 the right, A). 0 for any other glyph.
a_marks: the controllers' marks (null: Touch's glyphs); a word mark there leaves the glyph, which this text field can't change.

**Line 548**, before `inline Control OtherHand(Control a_c)`:

The glyph a hint should show instead of what it shows, or 0 to leave it. A pad glyph goes through [Input] to the VR control that
presses that button; a key goes through [Laser] to the VR control that sends it. Nothing pressing it, or the grips: left alone.
the route's own table, so a hint's hand can't drift from the hand Input.cpp presses by

**Line 557**, before `inline Mark FavouriteMark(const Shown& a_shown, int a_quickHand, const Marks& a_marks)`:

a_laserHand: the hand the laser is on now. a_moved: for each control in Settings::map's order, whether it's on the other hand now;
null for none.
[Prompts] bFavouriteStickClick: the Pip-Boy's Favorite hint, the pad's RB, as the stick click that opens the quick menu (a_quickHand,
0 left, 1 right), which favourites there with [Quick] bFavouriteWheel. 0 for any other hint, or with no such click.

**Line 569**, before `inline Mark WantedMark(const Shown& a_shown, const std::string (&a_map)[12], const std::string (&a_keys)[6], const Marks& a_marks, int a_laserHand = 1`:

The mark a hint should show instead of what it shows, or none to leave it. a_marks: the controllers' (DefaultMarks, sMarks).
[Prompts] bTrueHints, one rule for every hint: it shows the control that does it here, or goes. a_taken: the controls whose press
never reaches the game now (InputLogic.h ReachesGame), such as the quick menu's stick click: a pad button only they press is
pressed by nothing, and its hint is hidden (hide), as the Pip-Boy's Inspect on the right stick's click (the user's play test,
18 Nov, item 7). A key no control sends stays as the game drew it: the laser's click on the hint itself didn't do the perk
chart's NEXT RANK, as pointing at the hint bar unhovers the perk (pkk2).
a_control, if given: the control the hint means, None if none (for [Prompts] bLog's audit line).

**Line 601**, before `if (m.glyph && a_shown.glyph && PadOfGlyph(a_shown.text[0]) == PadOfGlyph(m.glyph)) return {};`:

A glyph that draws the button already, as the Pip-Boy's wide trigger pills, stays; so does a word shown already.

**Line 606**, before `inline Control ControlOfSlot(int a_slot, int a_hand)`:

Settings::map's control a_slot, on hand a_hand now, as the control in that place: a control moved to the other hand (left-handed,
[Input] bRightTriggerSwaps and the rest) is its twin there.

**Line 613**, before `inline Mark RoutedMark(const Shown& a_shown, const route::Uses& a_pad, const route::Uses& a_keys, const Marks& a_marks, Control* a_control = nullptr,`:

[Prompts] bTrueHints, by the route (RouteLogic.h: what Input.cpp presses by, and the mouse mode's keys and click): the mark of
the control whose press reaches the game as the hint's pad button or key now. A pad glyph is looked up in a_pad, the pad's
route, a key in a_keys, the mouse mode's: the game draws keys only once it sees no pad, a moment after NGVR's mouse mode starts
(hbr16), and glyphs again a moment after it ends. A pad button a control is set to, but none reaches
the game with here, is hidden (the quick menu's stick click, the workshop's grips in its two modes, the laser's trigger where it
clicks); one no control is set to, and a key none sends, stay as the game drew them. a_control, a_slot, if given: the control
meant, and its place in Settings::map (-1: none).

**Line 627**, before `if (a_shown.glyph && a_shown.text == "J") {`:

The pair glyph J, LT and RT as one (the robot workbench's ROTATE): each half by its own route. [Input] sGripTriggerMenus puts
the triggers on the grips there, so the hint shows both grips, not the left alone (the user's play test of 2026-11-22: "Make
it LGrab and RGrab"). A half as drawn already keeps its trigger's glyph; a half nothing presses is left out.

**Line 685**, before `inline Mark WorkshopExitMark(const Shown& a_shown, const route::Uses& a_pad, const Marks& a_marks, Control* a_control = nullptr)`:

[Prompts] bWorkshopExit: the workshop's EXIT is the pad's View (E), which no control sends there, so it kept the game's own glyph (the
user's play test of 29 November: "the exit prompt is showing the xbox menu button. Why?"). With [Workshop] bOffHandBack or bTwoModes
the off hand's upper button, held fLeaveHoldSeconds, leaves (Input.cpp): the route marks it WorkshopBack, and the hint shows it.
None to leave it: not View, or that button isn't the workshop's now. a_control, if given: the control.

**Line 703**, before `inline char Wanted(const Shown& a_shown, const std::string (&a_map)[12], const std::string (&a_keys)[6], int a_laserHand = 1, const bool* a_moved = nu`:

Touch's glyphs alone, the grips left: as before sController.
