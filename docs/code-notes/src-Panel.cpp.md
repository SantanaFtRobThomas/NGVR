# Comments from src/Panel.cpp

Every comment taken out of `src/Panel.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 38**, before `struct MenuShown`:

---- [UI] bSmallPanelFits: what of a menu shows, from the UI thread ------------------------------------------------

**Line 48**, before `bool MenuShows(std::string_view a_menu, float a_out[4])`:

Read in the last half second: the UI thread notes it each frame the menu's up.

**Line 57**, before `const auto kFakeRawInput = reinterpret_cast<HRAWINPUT>(static_cast<std::uintptr_t>(0x4E475652));   // "NGVR"`:

---- Mouse events through the window -------------------------------------------------------------------------
The game takes the cursor's position from WM_MOUSEMOVE's lParam (re/text.asm 0x140c3aa16 -> 0x141675590, the mouse
device's +0x7c/+0x80) and the buttons and wheel from WM_INPUT by GetRawInputData (0x140c3a945 -> 0x1416754d0, which
reads usButtonFlags at +0x1c: 1 left down, 2 left up, 0x400 wheel; usButtonData at +0x1e). A posted WM_INPUT
carrying a handle of ours, answered by the hooked import, reaches the game exactly as a real mouse does.

**Line 101**, after `if (DryPresses()) {`: [Debug] fDryPressesAfterSeconds: logged, not sent

**Line 113**, before `void PostKey(int a_vk, bool a_down)`:

The keyboard device takes the virtual key and the break flag (re/text.asm 0x141675140: VKey at +0x1e, Flags at +0x1a).

**Line 118**, after `if (DryPresses()) {`: [Debug] fDryPressesAfterSeconds: logged, not sent

**Line 127**, before `if (a_vk >= VK_PRIOR && a_vk <= VK_DOWN || a_vk == VK_INSERT || a_vk == VK_DELETE) e.key.Flags |= RI_KEY_E0;`:

Without this flag the game takes these keys for the number pad's: 0x141675140 switches on it for virtual keys 0x0C to 0x2E.

**Line 139**, before `ui::PanelPose  g_pose;`:

---- State --------------------------------------------------------------------------------------------------

**Line 142**, after `Screen         g_screen;`: where the game has the Pip-Boy's screen in its window

**Line 143**, after `Screen         g_paper;`: [Book] bNoteOnUi: a note, only drawn (Screen::drawOnly)

**Line 144**, after `ui::PanelRect  g_paperShown{};`: where on the panel

**Line 145**, after `ui::PanelRect  g_shown;`: where it's drawn on the panel

**Line 146**, after `ui::PanelRect  g_part;`: the part of the panel on show: all of it but for [UI] bConsoleSmallPanel's console

**Line 147**, after `std::string    g_partMenu;`: the menu [UI] sSmallPanelMenus gave that part for (empty: none)

**Line 148**, after `bool           g_framed = false;`: projected in FO4VR's frame ([Pipboy] bFrame)

**Line 150**, after `ui::PanelRect  g_frameRect;`: the frame's quad on the panel: g_shown with the frame's margin round it

**Line 152**, after `float          g_wristGrow = 0;`: [Pipboy] fWristGrow: how grown the wrist's screen is, 0 to 1

**Line 162**, after `bool           g_padSqueeze = false;`: [Input] sTriggerPadMenus: the laser hand's trigger was pulled there, and isn't let go yet

**Line 164**, after `std::atomic<int> g_stickHand{ -1 };`: [Laser] bHandStickSteps

**Line 170**, before `blit::MipCopy  g_screenMips;`:

The Pip-Boy's screen with mipmaps, made once a frame for both eyes: at [Pipboy] fScreenScale=2 it's drawn at about half its size.

**Line 174**, before `const float* PipboyColour()`:

The Pip-Boy screen's colour. With the game's effect off ([Pipboy] bScreenEffects=0) its picture is grey: the effect is also what
colours it. So the panel gives it the Pip-Boy colour from the game's Display settings itself. Null: as it is.

**Line 185**, before `void LookOnUiThread()`:

On the UI thread, once a frame while either setting is on.

**Line 191**, before `static std::set<std::string> s_closing;`:

[UI] sCloseMenus: a listed menu hidden through the UI message queue as it opens, once each time it's on the stack.

**Line 222**, before `constexpr std::uint32_t kControlBit[12]{ kTrigger, kTrigger, kGrip, kGrip, kA, kB, kA, kB, kStickClick, kStickClick, kMenu, kMenu };`:

Each control's button, in Settings::map's order: in the mouse mode it sends the key its route has (input::Route: [Laser]'s keys,
or with [Input] bMenuLayout the game's own key for the job).

**Line 225**, after `int            g_keyDown[12]{};`: the key each control's press sent down, till it's let go

**Line 234**, before `ui::HoverGate  g_hover;`:

[Laser] fHoverSlopPixels: whether the menus hear the laser this frame (UiLogic.h PassHover).

**Line 237**, before `std::vector<std::string> g_padDown;`:

[Laser] bPadAndLaser: the menus a click's press went to, which hear its release.

**Line 239**, after `std::string    g_padSaid;`: what bLog last said about the menus the laser tells

**Line 240**, before `int            g_rehover = 0;`:

A press the menus hold back for a frame or two while the movie's mouse leaves and comes back (see the laser's down below).

**Line 242**, before `std::string    g_focusMenu;`:

[Laser] bFocusToList: the menu a click was released in, and when to look at its focus.

**Line 259**, before `bool SplashWaits()`:

The main menu's "Press any button to start" is waiting. MainMenu's OnButtonEvent (its BSInputEventUser at +0x10, 0x141070d80):
while BSSteamSystemUtility (getter 0x1411c3f70) hasn't engaged a player (its +0x110 clear) and the splash is up (MainMenu
+0x29b), the release of any button event, from any device, engages the player and takes the splash away. With the pad and
laser the laser's clicks go into the movies, not the game's input, and the game may hold the pad unplugged: only a key worked
(the play test of 2026-11-20).

**Line 275**, before `void SplashKey(const Frame& a_frame)`:

[Input] bSplashAnyButton: while the splash waits, a press of any control is Shift held, its release Shift let go: a key the
main menu's script and its keys leave alone (MainMenu.swf's onKeyUp takes only Enter), so it does nothing but end the splash.

**Line 291**, before `bool KeysFromControllers(const Frame& a_frame, float a_seconds)`:

Returns whether a stick stepped or scrolled: the laser's hover then stands aside till it moves.

**Line 299**, after `const int hand = s.controlHand[i];`: the hand that control is on now ([Input] bRightASwaps and the rest)

**Line 302**, before `if (now && !was && g_haveButtons && keys[i].via == route::Via::Key && keys[i].key != 0 && g_keyDown[i] == 0) {`:

Only a press made in this mode counts: the one that opened the menu is still held when it arrives. The key that went down
is the one let go, whatever the route says by then.

**Line 316**, after `const auto l = input::MenuStickWith(a_frame, input::StickRole::Move);`: the moving stick steps, the turning one scrolls

**Line 328**, before `std::atomic<float> g_gridDx{ 0 }, g_gridDy{ 0 };`:

[Laser] fPerkChartStickSpeed: in the perk chart, the moving stick moves its grid. The chart's script (PerkGrid) takes the arrow
keys only off a PC's platform, and the mouse mode is a PC's; there it scrolls only with the mouse at its edges or dragged with
the right button (onUpdate, onKeyDown). So the stick, sending arrows, did nothing (the user's play test, 18 Nov, item 6). Its
public MoveGrid(dx, dy, tween) moves the grid by pixels, kept to its bounds, as the pad's stick and the drag do.

**Line 339**, before `g_gridDx = g_gridDx + -x * a_s.laserPerkChartStickSpeed * a_seconds;`:

Pushed right shows what's to the right, so the grid moves left; pushed down shows the lower ranks, so it moves up.

**Line 373**, before `bool ShowsAlong(Scaleform::GFx::Value& a_at, std::string_view a_path)`:

Whether the element at a_path under a_at shows, it and each step to it visible and not see-through. A step "*" is any child of the
one before (getChildAt): the Pip-Boy's page is an instance the movie names itself (pdg2: Menu_mc.instance105, a Pipboy_MapPage).
On the UI thread.

**Line 407**, before `bool ElementsShow(const std::string& a_menu, const std::vector<std::string>& a_elements)`:

[Laser] sMouseMenus' menu.path entries: whether one of a_elements shows in a_menu's movie, as last looked at on the UI thread, a
frame or two ago. False until the first look at this menu and these elements has come back. One look in flight at a time.

**Line 413**, after `static std::string       s_for;`: the menu and elements s_shows is for

**Line 459**, before `void WatchFocus(const std::string& a_menu)`:

[Laser] bLog: what has the keyboard's focus in the menu in use (its stage.focus, as names up the display list), logged as it
changes. Read on the UI thread, one look in flight at a time.

**Line 483**, before `void FocusToList(const std::string& a_menu, bool a_log)`:

[Laser] bFocusToList: after a click, whether the menu's keyboard focus is somewhere the stick can use, and if not, a list on
show gets it. Scaleform gives a click's focus to what's under it if that can take focus, and a sub-tab's label on the Pip-Boy
can. The page the click brings up doesn't take it back, as the stick's change of page does: STATUS to SPECIAL by a click left
it on Header_mc.TabHeader_mc.AlphaHolder.RightOne.textField_tf, and the stick's up and down did nothing (lz9).
Stranded is no focus, or focus on something off the stage, hidden, or a label (a TextField that isn't for typing). The list
that gets it is the shown one under the movie's mouse, else the first shown in the display list's order; a list is what has
entryList and selectedIndex, as BSScrollingList does. Run on the UI thread.

**Line 562**, before `bool TellMovie(const std::string& a_menu, float a_u, float a_v, bool a_down)`:

Tells a menu's movie where the laser is, u and v across the part of the window (or the Pip-Boy's screen) its buffer covers, in
the viewport's own coordinates (see the Pip-Boy's below), and whether the trigger is down. Scaleform raises the movie's own
mouse events from that. False if the menu isn't open.

**Line 580**, before `std::atomic<std::uint32_t> g_hintBit{ 0 };`:

[Laser] sHintClickMenus: the pad's button a clicked hint names, held for 0.12 s from when the UI thread found it (HintTap). The
game's own code for those hints does nothing on a click: Book.swf's BookMenu.onTakeButton and onBackButton are empty, and the
game takes the book on the pad's A (the user's play test of 2026-11-22c, 2101: "Pressing RT on the (A) TAKE option does nothing,
but pressing A does take it").

**Line 587**, before `std::uint32_t HintPadBit(std::string_view a_name)`:

A hint's button as its BSButtonHint.ControllerButton names it (Book.swf's NameToTextMap), as Headset.h's pad bits with the
triggers as 0x10000 (LT) and 0x20000 (RT); 0 for one the pad has no single button for (a d-pad pair, the sticks).

**Line 596**, before `for (const std::string_view pre : { "Xenon_", "PSN_", "" }) {`:

The button bar's hints have the bare name: its TAKE was "A" (bkt1).

**Line 605**, before `void PressHintUnderLaser(const std::vector<std::string>& a_menus, bool a_log)`:

On the UI thread after a click let go: the hint the mouse is over in a_menus' movies (BSButtonHint.bMouseOver, which its own
rollover sets from the laser's point, TellMovie) holds its button (g_hintBit). A hint hidden or greyed out presses nothing.

**Line 631**, before `std::vector<GV> hints;`:

The hints: whatever has a ControllerButton and a bMouseOver, under the root, depth-first.

**Line 646**, before `GV stage, mx, my;`:

For the log of a click on no hint: the movie's mouse and each hint's box in its stage, to aim a test's laser by (zbk16).

**Line 684**, before `std::atomic<bool> g_cursorHidden{ false };   // as the UI thread last left CursorMenu's root`:

[Laser] bPipboyHideCursor: the game's cursor, CursorMenu, is drawn into the Pip-Boy's screen (its renderer is PipboyMenu's)
at the window's cursor taken as the screen's pixels, and that cursor is kept to the flat game's screen rect, so the arrow
sits in the screen's top left whatever the laser does: (451 445) put it at (453 446) of 1752x1400 (pmk0). Telling its movie
the laser's point didn't move it (pmcc1, the arrow where it was). a_hide while the Pip-Boy is up in the mouse mode: its
movie's root hidden on the UI thread, again every quarter second as the menu comes and goes with the mouse mode. After,
shown again, every quarter second till it's done, so a cursor the console or the perk chart brings up isn't left hidden.

**Line 707**, before `const bool was = g_cursorHidden.exchange(a_hide && done);`:

Not up: nothing's hidden, and the menu the game makes next starts out shown.

**Line 715**, before `void ConsolePick(const math::Vec3& a_from, const math::Vec3& a_along)`:

[Laser] bConsolePick: the laser's line, a_from and a_along in tracking space, into the world, and the first thing on it within
fConsolePickUnits as the console's selected reference. The ray goes as projectiles do (layer 6), which hit bodies; the player
is passed over (Rays.h). The console runs prid from the game's task queue.

**Line 749**, before `bool VideoWidthNow(const Settings& a_s)`:

[UI] fVideoPanelWidth: a video plays (PlayBinkMenu, the intro and the ending) and has its own width for the panel.

**Line 756**, before `float WidthOf(const Settings& a_s, bool a_video) { return a_video ? a_s.videoPanelWidth : a_s.panelWidth; }`:

The panel's width now, in metres: fPanelWidth, or fVideoPanelWidth while a video plays.

**Line 759**, before `float CurveOf(const Settings& a_s, float a_width)`:

[UI] fPanelCurve as the panel's arc: its width over the radius, fPanelDepth over the share.

**Line 766**, before `template <class F>`:

Each strip of a_pose, one if it's flat, as clip corners for this eye with its share of the panel's u.

**Line 797**, before `const auto at = REL::Relocation<std::uintptr_t>{ REL::ID{ 2284783 } }.address();`:

No name in CommonLibF4; Address Library 2284783, 0x141a83bc0 in 1.11.240. The UI calls it as a menu with kUsesBlurredBackground
(1 << 22) goes on and off the stack (re/text.asm 0x141a81278 and 0x141a80b0a, each after testing that flag), and it sends the
event UIBlurManager listens for (the only sink on that source). A return as its first instruction leaves the world sharp.

**Line 818**, before `constexpr std::uint32_t kPauseShowSite = 0xad0cd4, kLoadScreenShow = 0x99a3f0;`:

[UI] bNoTestCard. The loading screen's two models (Interface/Objects/LoadScreen/LoadScreen02.nif, and
LoadScreenTranslucent.nif, whose texture LoadScreen/Overlay01_d holds the test card: a grid with registration marks in its
alpha) are kept by one object (0x143273960, built at 0x14099a250). Its show (0x14099a3f0: this, over the world, force)
culls one model and shows the other, and turns on the 3D renderer that draws them as a flat screen does: over the whole
picture. PauseMenu's constructor (0x140ad0aa0) shows it over the world; its ProcessMessage (0x140ad1c60) hides it
(0x14099a470). In the headset that put the grid over both eyes, locked to the head, while paused (the play test of
2026-11-20, F10 13:08: "a grid texture locked to the headset"; the user: "It's the test card"). The main menu's own calls
(its constructor's, and the opaque one with no world behind, 0x141066268) are left as they are.

**Line 859**, before `if (s.powerArmorColour || !s.closeMenus.empty() || s.laserPipboyArmorLaserOnly) {`:

A look on the UI thread once a frame, one in flight at a time: [UI] bPowerArmorColour's power armor, [UI] sCloseMenus' menus.

**Line 881**, before `static bool s_videoWas = false;`:

[UI] fVideoPanelWidth: a video starting or ending with the panel up places it afresh at its width, where you're looking.

**Line 907**, before `if (auto* ui = RE::UI::GetSingleton(); ui && s.laserLog) {`:

[Laser] bLog: how each draws: its flags, its custom renderer (Interface3D's, if it has one) and its movie's visibility.

**Line 920**, before `if (s.panelOnlyForInput && g_updates % 30 == 0) {`:

A menu the panel leaves alone because it takes no input ([UI] bPanelOnlyForInput), once a name: where it went.

**Line 928**, before `g_screen = a_screen ? *a_screen : Screen{};`:

The Pip-Boy: its screen on the panel, or on the wrist with the laser reading from it. Only while it's the menu in use:
with the pause menu over it, say, that menu has the panel and the laser.

**Line 939**, before `if (g_paper.drawOnly) g_paperShown = ui::CentredRect(s.pipboyTop, s.pipboyHeight, g_paper.aspect > 0 ? g_paper.aspect : 0.7f, a_aspect);`:

[Book] bNoteOnUi: the note where the projected Pip-Boy's screen goes ([Pipboy] fProjectedTop, fProjectedHeight), its own shape.

**Line 941**, before `g_backdrop = ui::NeedsPanel(MenusUp(), terminal::WorldMenus(s.worldMenus) + "," + s.noBackdropMenus + (LooksHeld() ? ",LooksMenu" : "") +`:

A backdrop if anything's up that doesn't have to keep the world in view. [Looks] bThirdPerson: your character's in front
of you in the Looks menu, not behind a dark panel (lkt1).
[Book] bWorld: the book's in the world behind the panel, which keeps only its buttons: no backdrop over it (zbk1: the book
greyed under it).

**Line 948**, before `{`:

[UI] bConsoleSmallPanel: with only the console needing the panel, the panel is the console's part alone (sConsoleRegion,
which bConsoleFromScreen brings over the menus' layer), where it is on the whole panel; the world shows round it.

**Line 959**, before `std::string partMenu;`:

[UI] sSmallPanelMenus: the same for other menus, each with its part of the screen. bSmallPanelFits: grown to hold what of
the menu shows as last read, with fSmallPanelFitMargin round it.

**Line 981**, before `if (a_screen && s.noMenuBlur) {`:

The Pip-Boy blurs the world by an image-space modifier of its own, not the menu blur: triggered by name as it opens and when its
shader comes back (re/text.asm 0x140b519b0 and 0x140b5209d, with the string the static initialiser at 0x140131210 gives
the global at 0x1432901b8). Stopped as long as it's open.

**Line 996**, before `const float* crop = g_screen.crop;`:

[Pipboy] sPowerArmorCrop: the part of the texture shown, with its own shape; where the game has the screen, that part of it.

**Line 1004**, before `hands::Mount3 on{ { s.pipboyOffset[0], s.pipboyOffset[1], s.pipboyOffset[2] }, s.pipboyTurn[0], s.pipboyTurn[1], s.pipboyTurn[2] };`:

On the other wrist than its offsets were given for ([Pipboy] bHandSwaps, left-handed): mirrored there.

**Line 1009**, before `if (s.pipboyWristGrow != 1.0f && headValid) {`:

[Pipboy] fWristGrow: bigger as it's brought into view, eased over fWristGrowSeconds.

**Line 1039**, before `if (a_up && g_placed && headValid && s.laserGripReplaces) {`:

The left grip puts the panel where you're looking.

**Line 1042**, before `const bool grip = (input::PlayButtons(s.controlHand[3], a_frame.hand[s.controlHand[3]].buttons) & kGrip) != 0;`:

The left grip's, wherever [Input] bLeftGripSwaps has it; not a press [Input] bMenuLayout gives a menu (sMenuLeftGrip=None keeps it).

**Line 1054**, before `const bool wasDown = g_clickDown;`:

The laser.

**Line 1057**, before `SplashKey(a_frame);`:

Before any return: its Shift goes up as the controls are let go, whether the panel is up or the hand tracked then or not.

**Line 1061**, before `const bool triggerPad = input::TriggerPadMenuButton() != 0;`:

The quick menu's wheel over the panel ([Quick] bFavouriteWheel) has the laser: none here meanwhile, nor under NGVR's keyboard
([Input] bOwnKeyboard). Nor while the hands work a lock ([Lockpick] bVR): its trigger turns the lock. Nor over a video or the
credits ([Input] sTriggerPadMenus): either trigger is their button, and nothing there is pointed at.

**Line 1065**, before `if ((c.buttons & kTrigger) == 0) g_padSqueeze = false;`:

A squeeze that was such a menu's isn't a click once the laser comes back: the credits close on the press, and the main menu's
Credits, still under the laser, would have been clicked as the squeeze went on (bkH0: a container's row was). The trigger clicks
again once it's let go. Seen here or by the pad's route, which takes the press while the menu is still up: here the credits were
gone 0.02 s after it, before the panel saw the pull.

**Line 1090**, before `REX::INFO("panel: mouse mode off: {}", !s.laserEnabled ? "the laser's off" : !a_up ? "the panel's down" : !g_placed ? "the panel isn't placed" :`:

Why, as the perk chart's mouse mode went off and on every second or so in the user's 18 Nov log (item 6).

**Line 1102**, before `const auto pointed = ui::PointedMenus(stack, s.pipboyPassive, terminal::WorldMenus(s.worldMenus));   // UiLogic.h`:

[Laser] bPadAndLaser: the pad stays connected, as the flat game's is with a controller plugged in, and the laser goes to the
menus' movies itself. The flat game has one input at a time: "using the gamepad" is only whether it's connected
(BSInputDeviceManager::QUsingGamepad, CommonLibF4 2268386, 0x141672660: the gamepad device's vfunc 3), and a menu that
switches its cursor with it drops kUsesCursor and hides the cursor while it is (0x141b19500, which also tells the movie
SetPlatform). MenuCursor ignores the mouse then, unless the menu allows an override (0x141b1da90). So with a pad the
game's menus never hear a mouse; NotifyMouseState reaches the movie underneath all that, as the Pip-Boy's always has.
[Laser] sMouseMenus: a menu that takes the mouse only on a PC's platform gets the mouse mode instead, while it's the one in
use. The perk chart's script picks its input by uiPlatform (onVBMouseOver, onLeftStickInput): with the pad connected
the laser's hover and click did nothing there (lz19), in the mouse mode they chose a perk (lz20).

**Line 1111**, after `const auto pointed = ui::PointedMenus(stack, s.pipboyPassive, terminal::WorldMenus(s.worldMenus));`: UiLogic.h

**Line 1113**, before `std::vector<std::string> mouseElements;`:

A menu.path entry puts it in the mouse mode only while that element shows: the Pip-Boy's map, dragged by the mouse only on a PC's
platform (pdg0: with the pad connected the laser's drag didn't move it, and its release placed a marker; pdg1, the mouse mode: it moved).

**Line 1131**, before `if (!mouse && !padMenus) {`:

Without the mouse mode the pad stays connected, and the game ignores the mouse in menus unless the cursor allows an override,
and then only moves over a threshold (re/text.asm 0x141b1da90; iGamepadCursorMouseOverride:Interface, 1 by default).
The cursor moves then, but most menus don't respond to it.

**Line 1147**, before `bool playSticks = false;`:

[Laser] bHandStickSteps: a menu that takes input is up (its flags), not one the panel shows only because it isn't a world menu.
[Laser] sStickPlayMenus: not while one of those is up, where the sticks keep their play roles (a conversation, which you walk in).

**Line 1157**, before `float cursorU = g_hit.u, cursorV = g_hit.v;`:

Where the window's cursor goes: under the laser, except that on the Pip-Boy's screen it goes where the game has that screen.

**Line 1170**, before `su = g_screen.crop[0] + su * (g_screen.crop[2] - g_screen.crop[0]);`:

[Pipboy] sPowerArmorCrop: from the part shown to the whole texture, which is what the game's screen and its movie take.

**Line 1178**, after `const bool pulled = (c.buttons & kTrigger) != 0 && !g_padSqueeze;`: not a squeeze begun over a video or the credits, above

**Line 1179**, before `static bool s_pickPulled = false;`:

[Laser] bConsolePick: a pull off the console's panel picks what the laser points at, as a PC's click in the world does.

**Line 1186**, before `if (!down) g_rehover = 0;   // let go, or off the panel, before the press got there`:

[Laser] fHoverSlopPixels with bPadAndLaser: a press while the gate holds the laser back. The movie's mouse is still where it
last heard it, over a row the stick may since have moved the highlight from, and Scaleform raises a rollover only when the
mouse moves onto something: pressed there, a list presses its highlighted row, not the one under the laser (lz7: a click on
Endurance with Charisma highlighted left Charisma). So the movies hear the mouse leave, then come back, a frame each, and
the press on the third: the row under the laser takes the highlight first, as a PC's mouse moving onto it would.

**Line 1191**, after `if (!down) g_rehover = 0;`: let go, or off the panel, before the press got there

**Line 1200**, before `const float pixelScale = uisize::PixelsPerWindowPixel();   // the settings are in the window's pixels`:

[Laser] fHoverSlopPixels: whether the menus hear the laser this frame. A menu that comes up, or a stick's step, settles it
where it is; a click is always heard, press to release.

**Line 1218**, before `const bool laserOnly = g_armorLaserOnly && (onScreen || g_clickWithheld);`:

[Laser] bPipboyArmorLaserOnly: not over the armor's Pip-Boy screen, nor through a press that began there.

**Line 1220**, before `if (!padMenus && heard && !laserOnly && !keyboard::Up() && !(g_screen.tex && !g_screen.windowCursor)) PostCursor(static_cast<int>(at.x), static_cast<i`:

[Input] bKeyboard: not while the keyboard is up; a row the laser passes over would take the selection, and the bench's
selection changing ends its name edit (ExamineMenu.InventorySelectionChange calls AbortTextEditing).
[Terminal] bProjected: the terminal's movie hears the laser itself; the window's cursor isn't where the game has its screen.

**Line 1227**, before `if (onScreen || g_movieDown) {`:

The Pip-Boy's movie doesn't take the window's cursor when the camera isn't where the game's 3D screen expects it: it hears from
the laser directly. Scaleform takes these as the mouse's state and raises the movie's own mouse events from them. The movie
takes them in its viewport's coordinates, and the viewport is a part of the texture we're showing whole: a sweep along a
row of the SPECIAL list put the row's edges where the texture has them only with the viewport's corner taken off.

**Line 1233**, before `static float s_lastU = 0, s_lastV = 0;`:

[Laser] bPipboyHeld: the screen's point under the window's cursor, smoothed and held through a click, not the laser's own.
The map (Pipboy_MapPage, MapHolder.onUpdate) takes any move of its stage's mouse between a press and its release for a
drag, and onMouseUpDetect places a marker only when there was none: a hand's tremor made every click a drag.
Only on the screen: off it the window's cursor is the panel's point, not the screen's, and a press dragged off the
screen goes on with the laser's own. Dragged off the panel altogether, the screen's point stays where it last was
(without this the movie heard (-65 0), its corner, with the button down).

**Line 1260**, after `const bool pressing = buttonDown || g_movieDown;`: a press, held, or its release this frame

**Line 1262**, before `if (static int s_logged = 0; s_logged < 3 || g_updates % 600 == 0 || (s.laserLog && pressing)) {`:

With [Laser] bLog, every one from a press to its release too, so a click that the map takes for a drag shows
whether NGVR's own point moved (the map in power armor panned 335 pixels on a still click, pma3).

**Line 1275**, before `static bool s_othersHeard = false;`:

[Laser] bPadAndLaser: the other menus under the laser hear it in their movies, in the window's u and v, which the panel
shows whole: the menu in use (unless it's the Pip-Boy, done above) and the clickable decorations above it.
Not while it's on the Pip-Boy's screen, which covers what's behind it, nor on the wrist, where nothing else is shown.
[Input] bKeyboard: nor while the keyboard is up, as PostCursor above; exr5: the laser crossing the bench's list with the
keyboard up took the next row and ended the name edit (its trigger is held from the game, its hover wasn't).

**Line 1309**, before `const bool withhold = !padMenus && (down ? g_armorLaserOnly && onScreen : g_clickWithheld);`:

[Laser] bPipboyArmorLaserOnly: a press on the armor's Pip-Boy screen goes to its movie alone (NotifyMouseState above),
and its release with it, wherever that is.

**Line 1317**, before `if (down) g_focusMenu = onScreen ? std::string(g_screen.menu) : top;`:

[Laser] bFocusToList: the menu the press went into, looked at twice after the release, once it has had time to act on
the click (a page it brings up, say) and again in case that took a little longer.

**Line 1327**, before `g_clickHand = (g_hit.hit || g_clickDown || padMenus) ? hand : -1;`:

[Laser] bPadAndLaser: the laser's trigger is its click wherever it points, never the pad's trigger while a panel is up.

**Line 1346**, before `ui::PanelCorners(g_wristPose, corners);`:

Only the screen, on the wrist. The prompts it would have on the panel are on the buttons.

**Line 1351**, after `const ui::PanelPose pose = ui::SubPanel(g_pose, g_part);`: [UI] bConsoleSmallPanel's part, or the whole of it

**Line 1352**, before `if (a_blend && s.menuBackdrop > 0 && g_backdrop && (!g_screen.tex || s.pipboyFullBackdrop)) {`:

[UI] fPanelCurve: every draw below in strips along the curve, each with its share of what it draws; one strip when flat.
Behind the Pip-Boy, only the screen's own black unless bFullBackdrop: the world shows round it, as in FO4VR.

**Line 1356**, before `const float outside = s.menuFrameGap + s.menuFrameBorder, scale = 1.0f + outside;`:

[UI] bMenuFrame: the backdrop rounded and outlined in the HUD's colour, as the Pip-Boy's screen is, just outside the
panel so nothing of the menu is covered and the laser's panel is the same. Sizes in the panel's half-height.

**Line 1405**, before `const ui::PanelPose paper = ui::SubPanel(g_pose, g_paperShown);`:

[Book] bNoteOnUi: the note's paper with no light on it, then its text over it by the text's alpha; the menu's buttons,
in the flat picture, over both.

**Line 1416**, before `const bool srgb = td.Format == DXGI_FORMAT_BC1_UNORM_SRGB || td.Format == DXGI_FORMAT_BC2_UNORM_SRGB || td.Format == DXGI_FORMAT_BC3_UNORM_SRGB ||`:

The paper's texture is sRGB (Note_d.dds, BC3 sRGB: ntV1's paper came out dark read as it is): encoded back, as the
eyes hold encoded colour.

**Line 1447**, before `dot.width = dot.height = s.laserDotSize * std::clamp(g_hit.distance / std::max(s.panelDepth, 0.1f), 0.05f, 2.0f);`:

The same size to the eye, near or far: a dot the size it is at the panel would cover half the wrist's screen.
