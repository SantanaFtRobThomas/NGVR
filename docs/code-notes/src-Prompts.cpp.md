# Comments from src/Prompts.cpp

Every comment taken out of `src/Prompts.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Prompts.h"`:

Prompts.cpp - the button prompts in the game's menus and HUD, for the VR controllers.

A hint's icon (BSButtonHint's IconHolderInstance.IconAnimInstance.Icon_tf) shows a pad glyph with the pad connected, and a keyboard
key such as "R)" in the laser's mouse mode, where the pad is hidden. Each frame, on the UI thread, each icon whose button or key a VR
control presses gets that control's glyph instead (PromptsLogic.h). The hints are found by a walk over each open menu when the menus
change and every two seconds; between walks only the display objects that held hints are looked at, by their names from the root,
so a bar that rebuilds its hints is caught the next frame. What each control shows is the controllers' kind's ([Prompts] sController,
the runtime's name for them by default) with sMarks over it: a pad glyph, or a word in the hint's own font where the pad has none.

**Line 49**, after `constexpr const char* kWordFont = "$MAIN_Font";`: its keys' in the laser's mouse mode, "R)": for a word mark

**Line 51**, before `const Marks& CurrentMarks(const Settings& a_s)`:

The marks for the controllers now: sController's kind, or the runtime's name for them; sMarks over it. Made again when any of
those changes, and logged then. The UI thread's.

**Line 67**, after `if (padOn) {`: [Input] sPadRegions: the pads' regions as the controls they press

**Line 79**, before `constexpr const char* kBetterKeys[2]{ "tfKey1", "tfKey2" };`:

[Prompts] bFallUiKeys: FallUI's BetterButton (its container and workshop bars) draws its key in these text fields, not in a
BSButtonHint's icon holder (BetterButton.setTextByButtonHint, read from FallUI's ContainerMenu.swf).

**Line 117**, before `bool Bounds(GV& a_obj, GV& a_space, double (&a_out)[4])`:

x, y, width, height of a display object in another's space.

**Line 138**, before `void LogMembers(const GV& a_obj, const std::string& a_path)`:

A node's own members: the simple ones by value, the rest by type.

**Line 179**, before `const std::string html = test.front() == '<' ? test : "<font face=\"" + test + "\">" + kChars[s_next++ % kChars.size()] + "</font>";`:

One starting '<' is html written as it is, such as an <img>, to see what an icon can draw.

**Line 191**, before `using Chain = std::vector<std::string>;   // names from a menu's root down to a display object`:

---- The glyphs, on the UI thread only ----

**Line 193**, after `using Chain = std::vector<std::string>;`: names from a menu's root down to a display object

**Line 197**, after `std::vector<Chain>          places;`: the display objects holding hints (a bar, or a header with its own)

**Line 200**, after `std::string   html;`: the icon's htmlText as it read after we wrote it

**Line 201**, after `std::string   drawn;`: and as the game drew it, before

**Line 202**, after `std::uint64_t route = 0;`: g_routeSerial when written

**Line 204**, after `std::map<std::string, Written> written;`: by place, hint name and which icon

**Line 205**, after `std::set<std::string>       hidden;`: [Prompts] bTrueHints: the hints hidden as nothing does them here, by the same names

**Line 206**, after `int                         objects = -1;`: display objects the last walk went over; -1 before the first

**Line 208**, after `Clock::time_point           opened{};`: its first walk: [Prompts] fNewMenuSeconds counts from it

**Line 209**, after `std::map<std::string, int>  watched;`: [Prompts] sWatchBars: each watched bar's children as last seen, -1 for none

**Line 210**, after `std::set<std::string>       boxed;`: [Prompts] bHoverBox: the hints whose box shows, by the same names

**Line 211**, after `std::set<std::string>       over;`: [Prompts] bLog: the hints the game had bMouseOver on at the last look, box or none

**Line 212**, after `std::map<std::string, std::array<double, 4>> boxAt;`: each hint's box as drawn on its sprite: the hint's bounds on the menu's stage

**Line 215**, before `constexpr int  kSmallMenu = 100;`:

A menu this small is walked every frame, so a bar that fills in after its menu opens is caught at once; a bigger one as it
opens and then every kWalkEvery, one a frame.

**Line 220**, after `std::map<std::string, MenuHints> g_menus;`: the menus on the stack last frame

**Line 221**, before `route::Uses                      g_route{}, g_keyRoute{};   // the pad's, and the mouse mode's`:

[Prompts] bTrueHints: each control's route (Input.cpp, RouteLogic.h) as of this frame's Tick, and a count of its changes: an
icon written by an older route is written again from what the game drew.

**Line 223**, after `route::Uses                      g_route{}, g_keyRoute{};`: the pad's, and the mouse mode's

**Line 225**, before `bool                             g_images = false;`:

[Prompts] bNvvrGlyphs, with the images in the game's loader (HintImages.cpp); a change is a route change, so every icon's
written again.

**Line 229**, before `std::mutex                       g_tickMutex;`:

[Prompts] bFixAfterAdvance: Tick (a UI task) and the menus' advance hooks both use g_menus. The UI's frame job runs on a
different job thread from frame to frame (532, then 548, gfl9), the tasks inside it, so they take turns; the lock makes sure.

**Line 233**, after `std::uint32_t                    g_afterFixes = 0, g_startFixes = 0;`: bLog: icons written after a menu's advance, at the frame's start

**Line 234**, after `std::uint32_t                    g_writes = 0;`: anything written into a movie (an icon, a label, a hint hidden or shown): a capture again

**Line 236**, before `std::string ImageFor(glyphs::Glyph a_g, std::string_view a_html, const Settings& a_s, double a_fieldHeight = 0)`:

[Prompts] bNvvrGlyphs: a glyph's image as html, sized to the field whose html this is; empty for none or when they're off.
a_fieldHeight: [Prompts] fFallUiGlyphSize, a FallUI key field's own height (its gutters off), the most the image may be; 0 for a
hint's icon.

**Line 251**, before `std::atomic<bool> g_looksFaceUp{ false };`:

[Looks] bNoFaceScreen: LooksMenu's own members (its screen, eMode, and its table of what each button does there) are private,
out of reach from outside (traits read from LooksMenu.swf). Its FACE hint (BSButtonHint, "$FACE", A, then FaceMode) is public:
its ButtonVisible, the hint data's, is true only on the menu's first screen (LooksMenu.UpdateButtons), where A does nothing
else. So while it's so, A is given to nothing (Input.cpp, Why::LooksNoFace) and the hint is hidden.

**Line 269**, before `std::string g_lockBoxMine;`:

[Lockpick] bTutorialText: the lock's tutorial box (DLSTRINGS 0x33ac8, the pad's: "Adjust the bobby pin with [RotatePick]"; 0x33b44,
the mouse's: "Move the mouse to adjust the bobby pin") says how NGVR's hands work the lock instead. Through the box's bodyText
setter (MessageBoxMenu.swf: SetText into Body_tf), so its background fits the text; Body_tf's text if that's not there.

**Line 275**, before `const bool skipped = minigames::LockSkippedRecently();`:

[Lockpick] bSkip: the same box, opened by the game about a second after a lock's menu even when the skip has closed it
(skl1's still: LOCKPICKING over the container): answered by its own OK, MessageBoxMenu's code object onButtonPress(0), as A
would, and hidden, before it's drawn (the play log of 2 December: its first frame with draws 20 ms after this walk found it).

**Line 304**, after `if (!answered) minigames::LockTutorialAnswered();`: once: the box stays the game's

**Line 308**, before `if (!before.starts_with("LOCKPICKING")) {`:

Only the tutorial: any other box over the lock keeps its own text. Its header, as the English game has it.

**Line 355**, before `void BetterBox(GV& a_hint, bool a_show, const Settings& a_s)`:

[Prompts] bFallUiHideBox: the BetterButton round a FallUI button's contents (the hint the walk finds), whose brackets and
background stay drawn while only the contents are hidden (fui3: empty "[ ]" in the bar). FallUI's redraw shows it again as its
own hint data says (BetterButtonBar.redraw: visible = ButtonVisible), so it's hidden again on each pass while the hint is.

**Line 406**, before `void Audit(GV& a_hint, const char* a_holder, const std::string& a_key, const std::string& a_menuName, const Shown& a_shown, Control a_meant,`:

[Prompts] bLog: one line for each hint as the game draws it, once for each thing it shows: its menu and place, its label, what
its icon shows (a pad glyph and its button, or a key), and what NGVR makes of it. The audit of every hint against what its
control does (with [Debug] bDryPresses, the presses).

**Line 427**, before `std::string how;`:

The route's part, with bTrueHints: how the control's press reaches the game, and why it isn't its setting's.

**Line 445**, after `moved[i] = a_s.controlHand[i] != hands::kControlHand[i];`: left-handed, a control that swaps

**Line 446**, before `map[i] = actions::PromptPad(i) == 0 && input::PadBitOf(a_s.map[i]) != 0 ? a_s.map[i] : std::string(input::PadNameOf(actions::PadFallback(i)));`:

a control set to an action shows the pad button the game's gameplay map puts that action on

**Line 452**, before `void FixIcon(GV& a_hint, const char* a_holder, const std::string& a_key, MenuHints& a_menu, const Settings& a_s, bool a_pipboy,`:

One icon of a hint: the glyph its key or pad button should show, and the label moved up to it.

**Line 457**, after `const bool better = std::string_view(a_holder).starts_with("tfKey");`: a FallUI BetterButton's key field, the icon itself

**Line 473**, before `const std::string before = ours ? mine->second.drawn : now;`:

Ours from an older route: worked out again from what the game drew. Anything else is the game's own.

**Line 481**, before `Mark mark = honest ? RoutedMark(shown, g_route, g_keyRoute, marks, &meant, &slot) : WantedOf(shown, a_s, marks, &meant);`:

By the route Input.cpp presses by; bTrueHints=0: [Input]'s map as it's set, nothing hidden.

**Line 483**, before `bool favourite = false;`:

[Prompts] bFavouriteStickClick: the Pip-Boy's Favorite is the quick menu's click there ([Quick] bFavouriteWheel), not RB.

**Line 487**, before `if (honest && a_s.promptsWorkshopExit)`:

[Prompts] bWorkshopExit: the workshop's EXIT, the pad's View that nothing sends there, is the off hand's upper button held.

**Line 491**, before `const bool primary = std::string_view(a_holder) == kHolders[0] || std::string_view(a_holder) == kBetterKeys[0];`:

Hidden while nothing does it here; shown again, as the game has it, once the hint's button is one a control presses.

**Line 494**, after `if (ours) mine->second.route = g_routeSerial;`: left as it is while hidden, till the route changes again

**Line 508**, after `GV wanted;`: BSButtonHint's own: whether the game shows it

**Line 513**, before `if (g_images && mark.None() && shown.glyph && shown.text.size() == 1 && ImageOfGameGlyph(shown.text[0]) != glyphs::Glyph::None)`:

[Prompts] bNvvrGlyphs: a glyph the game draws that's already the right button is drawn as NVVR's as well.

**Line 525**, before `double fieldHeight = 0;`:

[Prompts] fFallUiGlyphSize: a FallUI key field is as tall as its key's text, so a bigger image is cut off at its edge (the
user's play test of 2026-11-21, 10:40). Its own height, without its scale.

**Line 532**, before `const std::string after = mark.None() ? before`:

None from an older route's mark: the game's own put back.
A pair (the triggers' J, each half its own control's): both images, both glyphs, or else both as words.

**Line 546**, before `GV label, x;`:

The label sat right after the old key; it moves by what the icon narrowed or widened.

**Line 565**, before `std::map<std::string, std::string> g_tutorialWritten;`:

[Input] bPowerArmorExitOffHand: in power armor the off hand's lower button is the game's Activate, whose hold gets you out, so
the HUD's tutorials there ("Hold (A) to exit Power Armor.") show that button for the pad's A. Each text field under
HUDNotificationsGroup_mc.TutorialText_mc, to three levels down (FallUI's shadow copy of it too), each time the game writes it.

**Line 569**, before `struct TutorialSource { std::string game; std::uint64_t route = 0; };`:

The game's own text behind each one written, and the route it was written by: written again from it when the route changes (a
prompt's control turned over to another by [Input] sPromptControl only once the prompt is up: lvL1, the glyph left at B).

**Line 575**, before `Mark MarkOfGlyph(char a_pad, const Settings& a_s, const Marks& a_marks, const route::Uses* a_route = nullptr)`:

The mark a hint showing the pad's glyph a_pad would have: through the route Input.cpp presses by, or with bTrueHints=0 [Input]'s
map as it's set. Under g_tickMutex.
a_route: the route to go by instead of the one now (FixWorkshopBox: the workshop's under its box).

**Line 589**, before `char TutorialGlyph(char a_c, const Settings& a_s, const Marks& a_marks, const route::Uses* a_route = nullptr)`:

[Prompts] bTutorialGlyphs: a tutorial's glyph as the controls press it. The pad's View is the off hand's upper button with
[Workshop] bHoldToEnter ("Hold (View) to open the Workshop menu", the user's F10 of 2026-11-20 23:42:47); any other through the
route, as a hint's would be. 0 to leave it: nothing presses it, or a word, which a glyph run can't show.

**Line 595**, before `const int pointing = a_s.workshopPointerHand >= 0 ? a_s.workshopPointerHand : a_s.controlHand[0];   // as input::RouteNow's`:

The workshop's box (a_route, FixWorkshopBox): its d-pad arrows ("Move between options with (left) and (right). Press (up) to
find the object", the font's t u w as wtb1 read it, T U V W too) are the off hand's stick with bTwoModes, which steps the build
menu as the d-pad does (Spawn): drawn as that stick. Nothing presses the d-pad otherwise: left as the game has them.

**Line 603**, before `if (a_route && a_s.workshopTwoModes && a_c == 'A') {`:

Its "press (A) to build it": with bTwoModes, Spawn places on a trigger, the pad's A tapped: the off hand's, or the pointing
hand's with bPlaceOnPointingTrigger (the user, 2 December: "It's press RT (or LT if left handed)"). The box comes up in
General, where nothing is pointed at and the route has no trigger for A, so that trigger is named here.

**Line 626**, after `before = source.game;`: ours from an older route: worked out again from the game's

**Line 634**, before `const std::function<std::string(char, bool)> image = g_images && a_s.promptsTutorialGlyphs ?`:

[Prompts] bNvvrGlyphs with bTutorialGlyphs: each glyph run drawn as NVVR's image, as the hints' are (wse2, the
workshop's tutorial after leaving workshop mode at Red Rocket).

**Line 640**, before `const std::string from = a_route && a_s.workshopTwoModes ? WithDpadWords(before) : before;`:

The workshop's box with bTwoModes: its d-pad glyphs all become one stick, so each gets its way in words (wtb2's
still read "Move between options with (LS) and (LS). Press (LS)").

**Line 682**, before `void FixPromptMessage(GV& a_root, const Settings& a_s)`:

The level-up notice's "Hold (B) to open Perk chart" is PromptMenu's message, a glyph run in its text as the tutorial's are (the
user's F10 of 2026-11-22 23:30:01: "(B) is probably the wrong glyph"). FallUI's has it in PromptMenuPanel_mc.MessageHolder_mc.

**Line 690**, before `void FixWorkshopBox(GV& a_root, const Settings& a_s)`:

[Prompts] bTutorialGlyphs: the workshop's first-time box ("Move between options with (LB) and (RB)... press (A) to build it",
the user's F10 of 2026-12-02 18:28:03) showed the pad's glyphs. Its glyphs as the workshop's own controls press them once the
box is gone (input::WorkshopRoute), not the box's: with a box up, every control is as [Input] maps it for the box. Body_tf's
htmlText, as FixLockBox finds it.

**Line 711**, before `struct CritLabel`:

[VATS] bCritPrompt: with bFireCrit, in VATS with the meter full and no critical armed yet, the crit meter's label ("CRIT") shows the
controls a press of which arms one: those the route gives to it (Why::VatsCrit, vats::CritTakes), the on hand's first, as the
controllers' marks draw them. The game showed no critical hint with the meter full and bFire (vcp1, 2026-11-19), and the user's
sHiddenHints hides VATS's button bar (the play test of 2026-11-19, item 2). The label grows to the left. As the game wrote it
again once a critical's armed or the meter's spent, VATS closes, or the key's off; written again if the game writes it.

**Line 773**, before `bool HideHint(GV& a_hint, const std::string& a_menuName, const std::string& a_path, const Settings& a_s)`:

[Prompts] sHiddenHints: a hint named there by its menu and path is hidden, each frame the game shows it again.

**Line 778**, before `if (!hide && a_s.hiddenHints.find(':') != std::string::npos) {`:

Menu:LABEL entries: that menu's hint whose label reads LABEL, whatever its place's name. FallUI's bar's buttons are named
in the order the movie made them (its PLAYER, the "(LT) PLAYER" of the user's play test of 2026-11-22, was instance426).

**Line 801**, before `std::set<std::string> g_whileHidden;`:

[Prompts] sHiddenHints' Menu.path@Open entries: that element of Menu's movie hidden while the menu Open is open, and shown
again once it closes (if it was hidden here). For VATS: ButtonBarMenu.ButtonBarHolder_mc@VATSMenu, the shared button bar's
SELECT and CYCLE TARGET, which with the gun's pick and trigger say what VR's controls don't do (the play test, F10 1356).

**Line 847**, before `double TintedColour(GV& a_obj, double a_colour)`:

a_colour as it shows on a_obj: each of its clips' colour transforms on the way up, not the root's, which BoxLayer's sprite has
too. The sleep menu's text is white, made green above it (bed8: the box white on the layer).

**Line 856**, after `if (!at.GetMember("parent", &up) || !up.IsDisplayObject() || !up.GetMember("parent", &upper) || !upper.IsDisplayObject()) break;`: at is the root

**Line 871**, before `bool BoxLayer(Scaleform::GFx::Movie* a_movie, GV& a_root, GV& a_layer)`:

The box's layer: a sprite of its own on top of the menu's root, which the mouse passes through. Drawn on the hint's own graphics,
the box took the hover off a pointer resting on the hint's edge the frame after it went on, and the game redrew the hint each
time (the sleep menu's A OK: bed5 78 hover changes a second there with the box, bed7 2 without it; the user's play test of 6
December, "the transition between the menu option and the box-highlighted menu option").

**Line 895**, before `struct LazyLayer`:

[Prompts] bHoverBox: a hint the pointer is over (the game's own bMouseOver, which the laser's pointer sets as a mouse's would)
has a box round it in its text's colour, fHoverBoxWidth pixels of the menu's stage wide, on BoxLayer's sprite over the hint's
place. The game shows the hover only by its glyph font, the inverted one when not over, and NGVR's glyphs and words replace that
(the user's play test of 2026-11-22, item 5: "there's no indication I've moused over "done". Perhaps an invert or rectangle
around? Do this in general for menus."). Each hint's box is a sprite of its own in the layer, drawn hidden at the start of a frame
(a_layer given: the start's pass), and the hover only shows or hides it. Lines drawn after the menu's advance reach the picture a
frame late, and a sprite hidden then wasn't captured again: the sleep menu's A OK filled a frame before its box showed, and its
box stayed a frame round the emptied glyph (bed10, frames 31 and 22; the user's play test of 6 December, "still a flicker when
moving the laser onto an option"). A box whose hint moves while it shows is drawn again there.
BoxLayer's sprite fetched the first time a pass needs it: a menu nothing's under the pointer in gets none after its advance, the
HUD none at all.

**Line 911**, after `int                    state = 0;`: 0 not looked for yet, 1 there, -1 none

**Line 924**, after `if (a_s.logPrompts && overNow != a_menu.over.contains(a_key)) {`: whether the hover itself comes and goes, with the box or without

**Line 930**, after `const bool ahead = a_s.promptsHoverBox && !g_afterAdvance && a_menuName != "HUDMenu";`: the HUD's hints are never under the pointer

**Line 990**, after `std::set<std::string> seen;`: the hints HoverBox looked at this pass

**Line 998**, before `static const RE::BSFixedString& s_pipboy = Forever<RE::BSFixedString>("PipboyMenu");`:

The Pip-Boy's own hints (Favorite, Inspect, Drop) are drawn by ButtonBarMenu while it's open (pyf1), not by PipboyMenu.
Only those: the perk chart over the Pip-Boy has its own bar, whose NEXT RANK is RB too, and got the stick click (aud3).

**Line 1008**, before `if (IsBetterButton(hint))`:

The glyph first, then the box round the hint as it then is. The other way round, a hint the pointer had just come
onto was boxed as the game had redrawn it in the advance, with its own glyph (the sleep menu's A OK 50 wide), and
boxed again the next frame once NGVR's glyph had widened it (54): two boxes for one hover (the user's play log of
8 December 12:41, [Prompts] bLog; one box with this order, bed15). No picture showed the 50 wide box; the blink the
user saw was the small panel's own picture ([UI] iOwnImageHoldFrames).

**Line 1020**, before `for (auto it = a_menu.boxed.begin(); it != a_menu.boxed.end();) {`:

A boxed hint hidden, gone or replaced since: its box is on the layer, not on it, so it goes here.

**Line 1036**, before `bool ShowsOf(GV& a_v, GV& a_space, const double (&a_stage)[4], double (&a_box)[4], int a_depth = 0)`:

[UI] bSmallPanelFits: the box round what of a display object shows, in a_space's units: its children's that show, four levels
down, as getBounds counts hidden ones too. A part that covers the whole visible stage (a dimmed backdrop) is gone into instead.

**Line 1065**, before `bool SmallPanelListed(std::string_view a_list, std::string_view a_name)`:

A menu named in [UI] sSmallPanelMenus (an entry "Menu:" or "Menu@Other:"), so bSmallPanelFits grows its part to what of it
shows: MessageBoxMenu alone was, and Supply Line's Workshop_CaravanMenu has no measured part (the user's play test of 3 December).

**Line 1132**, before `if (places != hints.places || hints.objects < 0) {`:

A menu's first walk is said even with no hints: a bar the walk can't find shows as "none" (the cap: 5000 objects).

**Line 1144**, before `const bool young = s.promptsNewMenuSeconds > 0 && start - hints.opened < std::chrono::duration<float>(s.promptsNewMenuSeconds);`:

[Prompts] fNewMenuSeconds: a bar built after the menu opened (FallUI's container's, up to 5 s on: fbx1) is found soon.

**Line 1171**, before `double& slowest = bigWalked ? g_slowestWalk : g_slowestFix;`:

The cost, as it grows: a frame with a big menu's walk, and one with only the small ones' and the hints.

**Line 1193**, after `double        g_slowestAfter = 0;`: bLog: the after pass's longest, ms, over the ten seconds

**Line 1197**, before `if (!s.logPrompts) return;`:

bLog, every ten seconds: icons written as each frame started were each a frame drawn with the game's glyph (none with
bFixAfterAdvance, gfl17); those written after a menu's advance were caught before the picture.

**Line 1211**, before `bool WatchBars(GV& a_root, MenuHints& a_menu, const Settings& a_s, const std::string& a_name)`:

[Prompts] bFixAfterAdvance: a hint the mouse goes onto or off redraws itself in its menu's advance (BSButtonHint's bMouseOver
setter makes it dirty, and the stage's RENDER event redraws it: BSUIComponent.requestRedraw, onRenderEvent, read in
ButtonBarMenu.swf), with the game's glyph and its label back where that glyph has it. So does a hint whose text the game
changes. The advance then captures the movie for the picture, so that frame showed the game's glyph, a different size, and
the label 4 px off, till the next frame's start wrote NGVR's again (the play test of 2026-11-20, item 18; gfl18, every frame
of the game's picture). Here, as the menu has advanced, its hints are written again, and if anything was, the movie's
captured again on this thread, the advance's: no frame shows the game's (gfl17). Writing them without that capture left the
frames as they were (gfl19).
[Prompts] sWatchBars: a bar a menu builds after it opens, looked at each frame as the menu has advanced, before its picture.
FallUI's container builds its bar up to 5 s on, and the walks every fNewMenuWalkEvery still let the game's glyphs show for a
few frames first (the user's play test of 2026-11-22, item 2: "I can still see a flash of the old ones"). When a watched bar's
children change, the menu is walked now, so its hints are fixed in the frame they first show. True if it was.

**Line 1280**, before `if (a_menu->menuName == "HUDMenu" && handhud::HideListedIn(movie)) movie->Capture(true);`:

[UI] sHideHudElements again here: FallUI shows its torch in this advance, after the UI task's hide (tor2).

**Line 1311**, before `template <int N>`:

One per menu class: each its own vtable's original (the template's N).

**Line 1335**, before `struct AdvanceMenu`:

The menus hints have been found in (the play logs and the harness's, 2026-11-20). Not LockpickingMenu: Minigames.cpp hooks its
advance, and its hint bar takes no laser. SleepWaitMenu, SitWaitMenu, TerminalMenuButtons and Workshop_CaravanMenu since
6 December: the play logs found hints in them too, and the sleep menu's A OK came up a frame at a time with the game's own
glyph as the laser went on and off it, its box growing and shrinking round the two sizes (the user's play test of 6 December).

**Line 1384**, after `if (mark.None()) return out;`: the pad button's own glyph is the control's
