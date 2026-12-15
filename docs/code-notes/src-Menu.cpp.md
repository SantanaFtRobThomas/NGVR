# Comments from src/Menu.cpp

Every comment taken out of `src/Menu.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 39**, after `std::atomic<bool> g_opening{ false };`: set as it opens: the next Update places it ahead of the head and arms the buttons

**Line 40**, after `std::atomic<bool> g_quick{ false };`: open as the quick menu's wheel ([Quick]) rather than the settings

**Line 41**, after `std::atomic<int>  g_quickHand{ 1 };`: the hand the wheel opens ahead of: the one whose click opened it, or [Quick] bLeftHandedAtLaser's

**Line 42**, before `std::atomic<bool> g_keys{ false };`:

[Input] bOwnKeyboard: open as NGVR's keyboard (KeyboardLogic.h), over the game's menu that asked for text. Its answer: 0 none
yet, 1 Done with g_keysText, 2 closed without.

**Line 46**, after `keyboard::Typing  g_typing;`: Update's, and OpenKeys' before it opens

**Line 49**, after `constexpr int     kKeysHigh = 470;`: the keyboard's part of the picture, from its top

**Line 51**, before `bool                    g_ready = false, g_failed = false;`:

ImGui and the picture it draws into: made the first time the menu opens, kept for good.

**Line 55**, after `int                     g_w = 0, g_h = 0;`: the menu's part of the picture, from its top left

**Line 56**, after `constexpr int           kGunStrip = 240;`: [GunPalette]: a strip this wide right of the palette's

**Line 57**, after `constexpr int           kPaletteStrip = 320;`: [Workshop] bPalette's part: a strip this wide to the right of the menu's

**Line 58**, after `int                     g_texW = 0;`: the picture's width, the two together

**Line 59**, after `int                     g_texH = 0;`: its height: the menu's, and [PerfMeter]'s band under it

**Line 60**, after `constexpr int           kMeterBand = 190;`: [PerfMeter]: the band's height

**Line 61**, after `constexpr int           kMeterWide = 380;`: and the meter's width in it

**Line 62**, after `ImFont*                 g_quickFont = nullptr;`: [Quick] sFont, in the atlas after the menu's

**Line 64**, after `bool                    g_paletteDrawn = false;`: the picture has the palette in its strip, at g_paletteRect

**Line 66**, after `bool                    g_nudgeDrawn = false;`: [Workshop] bNudgeBox: the picture has the box at the strip's foot, at g_nudgeRect

**Line 68**, after `bool                    g_gunDrawn = false;`: [GunPalette]: the picture has it in its own strip, at g_gunRect

**Line 70**, after `ID3D11ShaderResourceView* g_glyphs = nullptr;`: GlyphLogic.h's atlas, for ImGui's AddImage; null if it couldn't be made

**Line 71**, after `bool                    g_subtitleDrawn = false;`: [Subtitles] bOwn: the picture has the line at g_subtitleRect, faded to g_subtitleAlpha

**Line 74**, after `std::uint64_t           g_subtitleSerial = 0;`: the line's, as drawn: drawn again only when it changes, if alone

**Line 75**, after `bool                    g_offDrawn = false;`: [Activate] bBothPrompts: the picture has the other hand's prompt at g_offRect

**Line 77**, after `std::uint64_t           g_offSerial = 0;`: its line's, as drawn

**Line 78**, after `bool                    g_gameDrawn = false;`: [Activate] bCardPrompt: the picture has the game's prompt's card at g_gameRect

**Line 81**, after `bool                    g_labelDrawn = false;`: [QuestMarkers] bPlayerMarkerLabel: the picture has the label at g_labelRect, in the strip

**Line 83**, after `float                   g_labelLines = 0;`: its height in lines of its name's text

**Line 85**, after `bool                    g_testDrawn = false;`: [WeaponTest]: the picture has its panel at g_testRect, at the strip's foot

**Line 88**, after `bool                    g_meterDrawn = false;`: [PerfMeter]: the picture has the meter at g_meterRect, in the band under the menu's part

**Line 94**, after `bool          g_drawn = false;`: the picture has this opening's frame in it

**Line 103**, after `std::string   g_hovered, g_hoveredLogged;`: what the laser is on, for the logs of unattended runs; Update's thread only

**Line 104**, after `std::atomic<bool> g_clearHovered{ false };`: Close, from any thread, has them cleared on Update's

**Line 106**, after `float         g_standingEyes = 0;`: measured standing by the calibration, this session; 0 before

**Line 120**, after `g_keysResult.compare_exchange_strong(none, 2);`: closed without Done

**Line 123**, after `g_clearHovered = true;`: Toggle and CloseQuick come from the input poll, the camera update and tasks, while Update uses them

**Line 127**, before `int AheadOf(int a_opener)`:

The hand the wheel opens ahead of, by the one that opened it: left-handed, the laser's ([Quick] bLeftHandedAtLaser).

**Line 134**, before `bool AddFont(ImGuiIO& a_io, const std::filesystem::path& a_path, float a_size)`:

A font from the Windows fonts folder, read whole and handed to ImGui, which frees it with the atlas.

**Line 150**, before `if (!blit::Init(a_device)) {`:

ImGui's renderer delay-loads d3dcompiler_47 (CMakeLists.txt) and calls it from its first NewFrame: a missing one there would
be a crash. blit loads the same DLL by hand and says whether it's there.

**Line 164**, after `d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;`: ImGui's colours are already gamma encoded, as the eyes' are

**Line 196**, before `if (!s.quickFont.empty()) {`:

[Quick] sFont: the game's own, after the menu's, so the menu keeps its font.

**Line 218**, before `{`:

The controllers' glyphs (GlyphLogic.h, NVVR's), painted once.

**Line 239**, before `void Render(ID3D11DeviceContext* a_ctx)`:

The ImGui frame's draw lists into the picture. ImGui's renderer puts back most of the context it changes, but not the render
targets, and it clears the hull, domain and compute shaders without putting them back.

**Line 269**, before `struct Place { float u0 = 0, v0 = 0, u1 = 0, v1 = 0; };`:

Each item's place on the picture this frame, from its top left to its bottom right, 0..1: logged the first time it's seen,
and what [Debug] sFakeInput's RM entries aim the fake hand at (PointOf).

**Line 275**, after `std::string                  g_help;`: what the setting under the laser does, from NGVR.ini's comment, shown under the page

**Line 278**, before `const Settings*                    g_recordsOf = nullptr;`:

The records and comments the page shows: taken again when the settings change, or the file is saved or read again.

**Line 282**, after `std::map<std::string, std::size_t> g_index;`: "section.key" in lower case to its record

**Line 285**, after `std::string                        g_editing;`: the number being dragged, "Section.key", and its value so far

**Line 288**, after `const ImVec4 kChanged{ 1.0f, 0.82f, 0.35f, 1.0f };`: a setting changed and not yet saved

**Line 294**, after `if (!ImGui::IsItemVisible()) return;`: scrolled out of its page

**Line 296**, after `const float w = static_cast<float>(g_w), h = static_cast<float>(g_keys ? kKeysHigh : g_h);`: the part of the picture shown

**Line 341**, before `std::string_view NoteFor(std::string_view a_section, std::string_view a_key)`:

How a setting works alongside a Quick switch, when kRelations says so: on the page of every setting too.

**Line 349**, before `void Faint() { ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.45f); }`:

A setting that does nothing as things are set: drawn faint, and still works, so it can be set before what it waits on.

**Line 353**, before `std::string HelpFor(std::string_view a_section, std::string_view a_key, std::string_view a_facts = {})`:

What a setting does, for the line under the page: its name, then a_facts (its default, a restart), then NGVR.ini's comment, so
the short facts aren't the part a long comment pushes out of sight.

**Line 367**, before `void ChoiceCombo(const config::Record& a_r, const Choices& a_c)`:

A list's setting as a drop-down, each item a place of its own for sFakeInput to point at, as "Input.sRightTrigger=RB".

**Line 373**, after `const bool control = a_c.values == kControlValues;`: None, the game's actions, the pad's buttons: a line between each

**Line 386**, before `void ValueCell(const config::Record& a_r, const std::string& name, const std::string& help)`:

A setting's value, a box for a switch, a drop-down for a list and a drag for a number, set as the drag lets go.

**Line 433**, before `void Row(const config::Record& a_r, const std::vector<std::string>& a_changed, std::string_view a_note = {})`:

One setting: its name, yellow while changed and not saved, "restart" if it's read only at the start; its value, a box for a
switch and a drag for a number, set as the drag lets go; and a button back to the code's default when it's not there.

**Line 469**, before `template <class Rows>`:

The settings in a_rows as a page's table.

**Line 481**, before `void AllPage(float a_height)`:

Every setting the code reads, by section, each section folded until opened.

**Line 498**, before `void Ties(const Switch& a_t, const std::string& a_label, const std::vector<std::string>& a_changed)`:

Under a Quick switch: what it needs, with a button to turn that on; what it replaces; and, folded, the settings that tune it
and those it works with (kRelations).

**Line 538**, before `void QuickPage(float a_height)`:

The switches that change most how the game plays, each with what it does and how it bears on others, then recentring and
adjusting the grip.

**Line 592**, before `void Steppers(const char* a_less, const char* a_more, std::string_view a_section, std::string_view a_key, float a_step, float a_least, float a_most)`:

Two buttons that step a number down (a_less) and up (a_more), and where it is: for steps where the hand that isn't pointing is busy, holding an
arm out, and a drag would be awkward.

**Line 617**, before `void CalibratePage(float a_height)`:

Guided calibration: each step says what to do, measures or steps a setting, and shows the result. As every change here,
nothing is in NGVR.ini until Save.

**Line 630**, before `if (NumberNow("Camera", "fHeightOffset") != 0) SetNamed("Camera", "fHeightOffset", "0");`:

Standing, nothing lifts the eyes: with a seated lift left on, the body would measure itself from your height plus it.

**Line 668**, before `if (OnNow("Camera", "bHeightFromHeadset")) {`:

By eye, live: each step moves the view at once, so it can be set against something whose height is known. The user,
2026-11-07: "I had to just adjust the height offset manually to get the height right; an interactive calibration mode would be
the best."

**Line 675**, before `if (g_headY >= 0) { ImGui::SameLine(); ImGui::TextDisabled("eyes %.2f m up", g_headY + NumberNow("Camera", "fHeightOffset")); }`:

On the steppers' row: below it, the page's fold hid it (ht1).

**Line 702**, before `ImGui::SeparatorText("6. Melee weapons in the hand");`:

[Hands] fSwungTurn*Degrees: every melee weapon at once, where the grip above is one weapon's (and moves the hand with it).

**Line 706**, after `Steppers("Swing out", "Swing in", "Hands", "fSwungTurnYawDegrees", 5.0f, -90.0f, 90.0f);`: in: across the body

**Line 713**, before `void PerformancePage(float a_height)`:

The Controls page: left-handed, each button with what it presses on the pad and whether it changes hands left-handed, the
sticks, and the settings that name a hand. The same settings as the INI's, so either changes the other.
The settings that change the frame's cost most (MenuLogic.h kPerfGroups), each group under its heading; "restart" on those read
only as the game starts.

**Line 818**, before `std::atomic<bool> g_mcmStale{ true };   // read the mods' files again as the tab next shows: set as the menu opens`:

---- The MCM tab ([Menu] bMcm): the mods' own MCM menus, read from their files (Mcm.h) ----------------------------------------

**Line 820**, after `std::atomic<bool> g_mcmStale{ true };`: read the mods' files again as the tab next shows: set as the menu opens

**Line 821**, after `std::string       g_mcmMod;`: the mod chosen, by its modName, and its page

**Line 823**, after `std::string       g_mcmNote;`: a change that wasn't written, and why to look in the log

**Line 824**, after `std::map<std::string, bool> g_mcmFolds;`: switches with no setting (FallUI's "Unfold settings"): they only show what's under them

**Line 826**, before `bool McmIsFold(const mcm::Item& a_item) { return a_item.control == mcm::Control::Switcher && a_item.id.empty(); }`:

A switch with no setting of its own only folds the controls its group shows, as in MCM's menu: kept here, never written.

**Line 830**, before `void McmSet(std::size_t a_mod, const mcm::Item& a_item, const std::string& a_value)`:

A control's value, written at once into the mod's Settings file.

**Line 838**, before `std::string McmFixedBecause(const mcm::Mod& a_mod, const mcm::Item& a_item)`:

Why a control is shown and not changed from here, or nothing if it can be.

**Line 857**, before `std::vector<std::string> McmOptions(const mcm::Mod& a_mod, const mcm::Item& a_item)`:

An option's or a stepper's choices, translated.

**Line 865**, before `void McmValue(std::size_t a_modIndex, const mcm::Item& a_item, const std::string& a_name, const std::string& a_help, const std::string& a_fixed,`:

One control's value cell: a box for a switch, a slider for a range, a drop-down for a list or a stepper, a drag for a number.

**Line 905**, after `const auto files = mcm::FilesFor(a_item);`: listed only while the list is open

**Line 921**, after `if (!isInt && decimals == 0 && !a_item.step) decimals = 2;`: a float with nothing saying how fine: two places

**Line 954**, before `void McmPage(float a_height)`:

The mods down the left, each chosen one's pages under it; the page's controls on the right, hidden as its groups say.

**Line 1045**, before `const bool row = it.control != C::Section && it.control != C::Spacer && it.control != C::Text;`:

A table holds each run of controls; a heading, a gap or a text ends it. Begun and ended outside the control's ID, as a
table keeps its own on ImGui's ID stack.

**Line 1091**, before `void Build()`:

The menu: its pages, then what the setting under the laser does, and saving.

**Line 1176**, before `void BuildStrip(bool a_palette, bool a_box)`:

The strip beside the menu, inside an ImGui frame: [Workshop] bPalette from its top, [Workshop] bNudgeBox at its foot, the
palette kept above the box.

**Line 1186**, before `const bool gun = gunpalette::Shown();`:

[GunPalette] in its own strip, right of that one: it's up with the gun drawn, when the workshop's pieces aren't.

**Line 1242**, before `ui::Rect BuildMeter(const perfmeter::Shown& a_m)`:

[PerfMeter]: CPU and GPU, each its milliseconds and a bar of the headset's period (a tick at the period's end), then the frame
rate and the refreshes reprojected, then DLSS and the wait, in the game's font and the HUD's colour on dark glass, in the band
under the menu's part of the picture. Its box.

**Line 1278**, after `if (a_m.atMenus > 0) {`: [PerfMeter] bMenusApart

**Line 1289**, before `ui::Rect BuildOffPrompt(const offprompt::Line& a_line, float a_top = 0.55f)`:

[Activate] bBothPrompts: the other hand's prompt in the picture's lower left, as the game's own on the hand has it: what it is,
and under it the other hand's lower button and the game's word for what it does, in the game's font and the HUD's colour,
on dark glass. Its box. a_top: its top in the picture, as a share of its height. [Activate] bCardPrompt's card for the game's
prompt is the same, lower down, with a second line for a second button.

**Line 1298**, after `const float* hud = a_line.warned ? a_line.tint : panel::HudShows();`: [Activate] bCardWarnColour: the HUD's red where it shows it

**Line 1300**, before `struct Row`:

A button's row: its glyph (its name where the glyphs aren't there; nothing for none) and the word.

**Line 1351**, before `ui::Rect BuildMarkerLabel(const questmarkers::Label& a_label, float& a_lines)`:

[QuestMarkers] bPlayerMarkerLabel: the marker's name and, under it, its distance, dimmer, each centred, in the game's font and
the HUD's colour, on dark glass, at the top of the strip beside the menu's part (the subtitle and the cards can take the whole of
that part; the strip is the workshop's, and the label isn't drawn while it's up). Text too wide for the strip is made smaller.
Its box, and its height in lines of the name's text as first sized.

**Line 1381**, before `a_lines = h / s.menuFontSize;`:

The panel's height in lines of the name at the menu's own size, so a name made smaller for the strip stays smaller in the world.

**Line 1386**, before `ui::Rect BuildTestPanel(const std::vector<std::string>& a_lines)`:

[WeaponTest]: its lines, left-aligned, in the game's font and the HUD's colour on dark glass, at the foot of the strip (the
nudge box's place: not drawn while the workshop has the strip); a line saying the build differs in orange. Lines too wide for
the strip are all made smaller together. Its box.

**Line 1398**, before `std::vector<std::pair<std::string, ImU32>> rows;`:

[WeaponTest] bWrapLines: a line wider than the panel goes on in rows under it, broken between words, at the text's size. Shrunk
to fit instead, a long NOK note under "last" made every line too small to read (the user's F10 of 2026-11-22 23:19).

**Line 1424**, after `if (widest > room && widest > 0) {`: a word wider than the panel, or bWrapLines off

**Line 1442**, before `ui::Rect BuildSubtitle(const subtitles::Line& a_line)`:

[Subtitles] bOwn: the line in the picture's top left, as the HUD has it: the speaker's name over it, dimmer, each line centred and
wrapped to the picture's width, in the game's font ([Quick] sFont) and the HUD's colour, on dark glass; under it, while it can be
skipped, the glyph of the control that skips it and SKIP. Its box.

**Line 1452**, before `std::vector<std::pair<const char*, const char*>> lines;`:

The line broken where it wraps and where it says.

**Line 1470**, before `const std::string after = skip && image ? a_line.mark.word : std::string();`:

A glyph with a word after it ([Input] bFlickSkipsLine's stick and DOWN).

**Line 1509**, before `void PaletteFrame(ID3D11DeviceContext* a_ctx, bool a_palette, bool a_box, const subtitles::Line* a_line = nullptr, const offprompt::Line* a_off = null`:

[Workshop] bPalette or bNudgeBox, or [Subtitles] bOwn's line, with no menu open: a frame of its own, with them alone in it.

**Line 1549**, before `void BuildKeys()`:

[Input] bOwnKeyboard: the keyboard in the picture's top kKeysHigh rows: what it's for, the text with a caret, and the keys, each
an ImGui button the laser clicks (KeyboardLogic.h Press), Shift and Caps lit while on. Done or Cancel closes it with the answer.

**Line 1666**, before `if (GetSettings().quickFavouriteWheel) quick::OpenFavouritesCross("the quick menu's click");   // it checks for the Pip-Boy, on the UI thread`:

[Quick] bFavouriteWheel: in the Pip-Boy, the click favourites the item picked in the inventory, as RB would; the cross that
shows opens the wheel (quick::WatchFavouriting). The click never reaches the game, so it can't press RB twice.

**Line 1721**, after `quick::WatchFavouriting();`: [Quick] bFavouriteWheel

**Line 1722**, before `palette::Update(a_frame, g_open && !g_quick);`:

[Workshop] bPalette first: it's up with or without a menu, but not while the settings menu has the whole picture.

**Line 1725**, after `gunpalette::Update(a_frame, g_open);`: [GunPalette]: not with NGVR's menu or the quick menu open

**Line 1730**, after `offprompt::Line offLine, gameLine;`: [Activate] bBothPrompts, bCardPrompt

**Line 1733**, before `questmarkers::Label labelLine;`:

[QuestMarkers] bPlayerMarkerLabel, in the strip: not while the workshop's palette or nudge box has it.

**Line 1736**, before `weapontest::Status testLines;`:

[WeaponTest]'s panel, at the strip's foot: likewise.

**Line 1742**, after `bool others = false;`: the picture still has a palette or nudge box that's now gone: drawn again, without them

**Line 1744**, before `const bool lineSame = subtitle ? g_subtitleDrawn && line.serial == g_subtitleSerial : !g_subtitleDrawn;`:

Drawn already: each of the line and the prompt as it was drawn, or gone and not drawn.

**Line 1789**, before `const int side = std::min(g_w, g_h);`:

The quick menu's wheel is the picture's top left square, drawn over the world with its alpha.

**Line 1794**, before `const auto& hand = a_frame.hand[std::clamp(g_quickHand.load(), 0, 1)];`:

[Quick] fDepth ahead of the hand that opened it (left-handed the laser's, AheadOf) along the head's heading, fLift above it,
facing the head, as PALM puts its wheel ahead of the opening hand.

**Line 1801**, before `g_pose = ui::PlacePanel(PosOf(a_frame.head), forward, s.keyboardDistance > 0 ? s.keyboardDistance : 0.6f, -s.keyboardDrop, s.keyboardOwnWidth,`:

[Input] bOwnKeyboard: where SteamVR's would be, fKeyboardDistance ahead along the heading and fKeyboardDrop below the eyes.

**Line 1804**, before `const auto toEyes = math::Normalized(math::Sub(PosOf(a_frame.head), g_pose.centre));`:

Tilted back to face the eyes, its top edge further away, as a keyboard on a desk is to you.

**Line 1815**, before `g_pose.width = quick ? s.quickWidth : keys ? s.keyboardOwnWidth : s.menuWidth;`:

[Menu] fWidth takes effect at once, about the middle; fDepth and fLift at the next opening, so it doesn't move away as it's used.

**Line 1821**, before `if (quick && s.workshopNudgeBLeaves && workshop::Nudging() && workshop::InMode()) {`:

[Workshop] bNudgeBLeaves: in workshop mode with nudge mode on, the right B that shuts the quick menu switches nudge mode off
too (Workshop.cpp then puts down what's held, bNudgeOffPlaces). The user's play test, 2026-11-19, item 7.

**Line 1831**, before `const int hand = s.laserHandAt;`:

The laser, from [Laser] iHand, as the game's panel has it.

**Line 1845**, before `if (g_hit.hit) {`:

The wheel takes the laser's point on it and the trigger's press itself: no ImGui window, only its draw list.

**Line 1884**, before `if (g_hit.hit) {`:

[Laser] fSmoothing, fSnapPixels and fClickSlopPixels, taken here as the menu picture's pixels.

**Line 1936**, before `blit::DrawQuad(a_ctx, g_tex, a_eye, clip, true, false, square, 1.0f, false, nullptr, true);`:

ImGui draws over a target cleared to nothing (above), so the picture is premultiplied: blended as it is, its colours are ImGui's.

**Line 1950**, after `dot.width = dot.height = s.laserDotSize * std::clamp(g_hit.distance / std::max(s.menuDepth, 0.1f), 0.05f, 2.0f);`: [Laser] fDotSize is its size at the menu's own depth

**Line 1994**, before `for (const auto which : { offprompt::Which::Other, offprompt::Which::Game }) {`:

[Activate] bBothPrompts' card on the other hand, and bCardPrompt's for the game's prompt on the hand with the pick.

**Line 2002**, before `if (!(rect.w > 0 && rect.h > 0 && g_w > 0) || !offprompt::Shows(which)) continue;`:

Shows, not Up: bBothPromptsSameCard's card on the other hand isn't up as its own, so it wasn't drawn (bcs1: with the right
hand on the bench too, the left's card never showed; the user's play test of 2026-11-22c, item 9).

**Line 2108**, before `const auto one = [&](const ui::Rect& a_rect, bool (*a_poseOf)(const Frame&, ui::PanelPose&), bool (*a_tipShown)(const Frame&, math::Vec3&)) {`:

[Workshop] bPalette's on the off hand, [GunPalette]'s on the gun hand, each from its part of the picture.

**Line 2113**, before `math::Vec3 tip;`:

The fingertip as a dot while it's near, so you can see where a poke will land.
