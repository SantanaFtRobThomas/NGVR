# Comments from src/HandHud.cpp

Every comment taken out of `src/HandHud.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 43**, before `bool Selected(GV& a_parent, const std::string& a_name, const std::string& a_shown, GV& a_out, bool a_hideOthers)`:

A step "name[path]": of the array member name, the first element that's visible and whose child at the dotted path is visible.
VATSMenu's PartInfos show their part's name only on the part VATS has selected (PartInfo.UpdateElementVisibility sets
NameTextField's visible from bSelected, which is private to the movie's code and reads as undefined here, vfl4). With
a_hideOthers, every other element is faded right out and the one found made solid ([VATS] bFloatHideOtherParts); the movie
moves and shows them by visible, never by alpha.

**Line 57**, before `static std::uint32_t s_last = UINT32_MAX;`:

The movie is updated on the UI's job threads, and a reading can come in the middle of its update: every other reading in
vfl5 had the boxes, the selected one too, hidden. So the element last found stays the one while a reading finds none.

**Line 68**, before `GV at = each[i];`:

Its child at a_shown, step by step, and whether that's visible.

**Line 103**, before `bool Sizeless(GV& a_v)`:

An element under the movie's root by its dotted path. A display object added at run time, as bFusionCoreMeter's meter, isn't a
member of its parent, so each step that isn't one is looked for among the parent's children by name. A step may be
"name[path]" (Selected).
Whether a display object has no size: an empty clip, or one off the display list.

**Line 113**, before `bool Step(GV& a_at, const std::string& a_step, GV& a_next)`:

A step's member, or with [HandHud] bFindDisplayedChild where that has no size, the display list's child of that name if it has
one: FallUI puts its own workshop perk panels in as PerkPanel0_mc and PerkPanel1_mc, and the members of those names are the
game's, off the list, measured at (0 -1000 0 0), so WorkshopItem never had them and they were left on the overlay (trd8; the
user's play test of 29 November, the trader's "boxes for the perk requirement" cut up on the head HUD).

**Line 137**, before `const std::size_t open = a_element.find('[', from), close = open == std::string::npos ? std::string::npos : a_element.find(']', open);`:

A step's [path] can hold dots of its own: the step runs to the dot after its ].

**Line 156**, before `Rect ElementBounds(GV& a_v, GV& a_root, const StageMap& a_map, bool a_skipCovers, const std::string& a_what, int a_depth)`:

An element's bounds in the root's stage units. With [HandHud] bSkipStageCovers, a part that covers the whole stage
(CoversStage) is left out: an element that covers it is measured as its children's union instead, and a covering part with
no children, a shape, counts for nothing. Logged once for each element it changes.

**Line 183**, before `bool Showing(GV& a_v)`:

Whether a display object shows: visible and not faded out. A text field with no text, or only spaces, doesn't: the subtitles'
field holds ' ' between lines, its frame 552 by 138 units over the compass (oot1).

**Line 197**, before `bool AnyShown(GV& a_v, int a_depth = 0)`:

Whether anything under a display object shows: it, and one of its children all the way down (four levels), or it has none.

**Line 211**, before `Rect ShownBox(GV& a_v, GV& a_root, const StageMap& a_map, bool a_skipCovers, const std::string& a_what, int a_depth = 0)`:

The box round what of a display object shows: its children's that show, all the way down, as getBounds counts hidden children
too (the active effects' row is 206 units wide with one of its eight icons showing: aef0).

**Line 227**, before `void Unclaimed(GV& a_parent, const std::string& a_path, const std::vector<std::string>& a_claimed, int a_depth, std::vector<std::pair<std::string, GV>`:

sElements=*: the elements of a_piece's menu that no other piece of that menu names, nor its sLeaveOnOverlay, as paths below the
root with their objects. A group another piece names part of is gone into, so its other children are found one by one; a group
no piece names any part of is taken whole. Named by any piece, cutting or not, so an element never changes hands as a piece's
sShownBy comes and goes.

**Line 256**, before `std::string RestShown(const Settings& a_s, std::size_t a_rest, GV& a_root)`:

The paths of a_rest's elements that show now, joined: what the between-readings check compares, so one that starts showing is
moved off the overlay at once.

**Line 268**, before `struct MenuMovie`:

On the UI thread, for one reading: each piece's menu's movie, looked up once, with its root and how its stage maps to the layer.
A menu that isn't open has no movie, and its pieces cut nothing.

**Line 302**, after `Rect  pixels;`: in the layer, padded and clipped; empty when it can't be found

**Line 303**, after `Rect  stage;`: as the movie has it, padded

**Line 304**, after `std::vector<Rect> own;`: its elements' own boxes in the layer, padded and clipped

**Line 305**, after `std::vector<Rect> parts;`: [HandHud] bLeaveOutOthers: pixels less the other pieces' boxes; empty or one: pixels whole

**Line 308**, before `math::Vec3 anchor{};`:

sOn=target: where in the game's world it hangs from, kept while it shows so it stays put as you move.

**Line 311**, after `math::Vec3 moveTo{};`: [HandHud] fTargetSettleSeconds: where the pick has gone, waiting to settle

**Line 314**, after `bool  gone = false;`: fTargetSettleSeconds: the piece has gone, its place kept a moment in case it's back

**Line 315**, after `std::uint32_t anchorRef = 0;`: [HandHud] bTargetMovesWithRef: what the game's pick met as it was hung, its handle's value

**Line 316**, after `bool  cardWaiting = false;`: [Activate] fCardWaitSeconds: a rollover piece waiting, since cardWaitSince, for a card to come

**Line 317**, after `bool  awaitList = false;`: [HandHud] bTargetMovesWithRef: left its place for another reference, since awaitSince, till the list shows again

**Line 321**, before `float bodyYaw = 0;`:

sOn=body: the heading its frame faces in the room, following the head's past [Body] fYawDeadzoneDegrees.

**Line 324**, before `float fullW = 0, shiftX = 0, shiftY = 0;`:

bCutsWhenCovered under a covering menu: the box is only what of the piece shows, so this is the whole box's width and how far
the shown box's middle is from the whole box's, in stage units, so what shows is drawn where it sits in the whole piece. fullW 0
otherwise.

**Line 332**, after `std::vector<char>       g_shownWas;`: UI thread: whether each piece cut at the last reading (1 cut, 0 not), as Cuts has it

**Line 333**, after `std::vector<std::string> g_restShownWas;`: UI thread: for each sElements=* piece, RestShown at the last reading

**Line 334**, after `std::vector<std::string> g_childrenWas;`: UI thread: for each bShownChildrenOnly piece, ShownChildren at the last reading

**Line 335**, after `std::vector<std::map<std::string, Rect>> g_restGrown;`: UI thread: for each sElements=* piece, each element's box since it started showing

**Line 336**, after `int                     g_coveredWas = -1;`: UI thread: whether a [HandHud] sCoveringMenus menu was open at the last reading (-1 none yet)

**Line 342**, after `bool                    g_cut = false;`: the pieces have been taken at least once

**Line 344**, after `ID3D11Texture2D*        g_piecesShown = nullptr;`: the pieces as they're drawn

**Line 346**, before `bool Showing(Scaleform::GFx::Movie* a_movie, const std::string& a_element)`:

An element showing: visible, and not faded right out.

**Line 356**, before `bool ShownBy(Scaleform::GFx::Movie* a_movie, const std::string& a_shownBy)`:

sShownBy met: that element showing, or with ! first, not.

**Line 363**, before `bool HideWithMenu()`:

On the UI thread: a menu of [HandHud] sHideWithMenus open, or [Book] bNoteOnUi's note on the panel.

**Line 371**, after `int g_hideWas = -1;`: UI thread: HideWithMenu at the last reading (-1 none yet)

**Line 372**, after `std::vector<std::string> g_faded;`: UI thread: the HUD's elements sHideWithMenus (or a piece's sHideWith) faded out, to give back

**Line 373**, before `bool PieceHideWith(const Settings::HudPiece& a_piece)`:

On the UI thread: a menu of the piece's own sHideWith open. Only for the HUD's pieces.

**Line 381**, before `std::mutex    g_enemyMutex;`:

---- sOn=enemy: the HUD's enemy bar hung above that enemy, as FO4VR's world_enemyBar ----
FO4VR's WSEnemyHealthModel (0x140c814e0 in its exe) places it each frame at the actor its HUDEnemyHealthDisplayEvent names, or
VATS's target while VATS is up: that actor's Head1 node, else its place raised by its height, then 45 units up, facing the
headset, sized 0.6 plus 0.003 a unit past 40. The flat game's event carries a name and no actor, so the actor is the one of
that name: of the actors near (the high process list) with that name, the one nearest where you look, kept
while it stays within 5 degrees of the best. In VATS, VATS's target ([VATS] bFloatChance's place), raised over its box.

**Line 388**, after `std::string   g_enemyName;`: UI thread writes: the bar's name text, empty when there's none

**Line 389**, after `math::Vec3    g_enemyHead;`: main thread writes: the enemy's head in the world

**Line 394**, before `struct EnemyHealthValue`:

The game's own HUDEnemyHealthDisplayEvent, read here as FallUI's HUDMenu.swf leaves the bar's text a space (ebr5). Its value, as
the flat game's sender (ID 2221048) builds it: the name (as written: Raider), two floats and three flags; the optional's flag at
0x18. The source is the singleton at ID 4802021, its BSTEventSource at +0x10 (its notify, ID 2220923, calls that), made by the
HUD's enemy meter as it starts.

**Line 411**, after `std::string g_eventName;`: the game's thread writes: the event's name while it has one

**Line 429**, before `void ListenForEnemy()`:

Main thread: once the game has made the event's source.

**Line 447**, before `math::Vec3 HeadOf(RE::Actor* a_actor)`:

An actor's head: its Head1 body part's node, else the top of its 3D's bound (no more than 64 units over its middle), else its place.

**Line 459**, before `struct GameChoice`:

The game's own choice for the enemy bar, which its event leaves out (it carries the name). HUDDataModel (the pointer at ID
4801904) holds the bar's controller at +0x5C0; its update (0x140a331f0) ranks three value sinks, each a BSTValueEventSink of a
reference handle with the handle at +8 and whether it has one at +0xC: VATSCommandTargetEvent at +0x00 (rank 0),
PlayerAutoAimActorEvent at +0x20 (rank 1, unless it's the same as the pick) and PlayerActivatePickRefEvent at +0x40 (rank 2);
3 is none. The rank kept is at +0xA0. FO4VR (1.2.72, 0x140af3970) ranks the same and puts the chosen actor in its event.

**Line 501**, before `for (int i = 0; i < 3; ++i) if (g.has[i] && !g.id[i]) return;`:

A rank's handle reads empty about every other frame while it has one (ebg5): not a change.

**Line 514**, before `return a_full && std::ranges::equal(a_bar, std::string_view(a_full), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::t`:

The HUD shows the name in capitals (RAIDER), the actor has it as written (Raider).

**Line 518**, before `RE::BSPointerHandle<RE::TESObjectREFR> g_chosenLast;   // main thread: the last actor GameChosenEnemy took, cleared when the bar goes`:

[HandHud] bEnemyGameChoice: the actor the game ranked first for its bar (see GameChoice), when it's an actor with the bar's name.
The rank's handle can be empty for a frame while the bar stays, so the last one is kept while it has the bar's name. 0 = none.

**Line 520**, after `RE::BSPointerHandle<RE::TESObjectREFR> g_chosenLast;`: main thread: the last actor GameChosenEnemy took, cleared when the bar goes

**Line 539**, before `void FindEnemy()`:

Main thread, each frame while an enemy piece is in sPieces.

**Line 555**, before `name = !g_eventName.empty() ? g_eventName : g_enemyName;`:

The event's name first; the bar's text where there's none (a HUD that writes it, as the game's own).

**Line 629**, after `std::vector<char> g_pieceHideWas;`: UI thread: PieceHideWith of each piece at the last reading

**Line 637**, before `bool Covered()`:

On the UI thread: a menu of [HandHud] sCoveringMenus open, drawn over the places the HUD's pieces are cut from.

**Line 649**, before `bool InPowerArmor() { return panel::InPowerArmorNow(); }`:

In power armor the HUD is another movie laid out its own way: all of it stays on the overlay. With [HandHud] bPowerArmorAsNormal
the HUD's pieces cut as they do outside it (ReadBounds keeps them showing). Its menu open isn't enough: the game leaves it open
after you get out, which kept the fusion core meter on the wrist (the user's 12:50 play test, 2026-11-12).

**Line 655**, before `bool Cuts(const Settings::HudPiece& a_piece, Movies& a_movies, bool a_covered, bool a_otherHud)`:

On the UI thread: whether a piece cuts at all now. Its menu is open, and its sWithMenu, and its sShownBy is met. The HUD's own pieces
also cut nothing under a covering menu or in power armor.

**Line 665**, before `std::string ShownChildren(Scaleform::GFx::Movie* a_movie, const std::vector<std::string>& a_elements)`:

On the UI thread, between readings: whether any piece has started or stopped cutting since the last, by its sShownBy or its menus, or a
covering menu has opened or closed, so the next reading comes at once. The quick container's list took up to fRefreshSeconds to move
off the overlay, and the user saw the old cut flash up.
[HandHud] bReadOnShownChildren: which of a bShownChildrenOnly piece's children show, and where, as text. FallUI's workshop bar
shows and hides its buttons as you point and hold; between readings the box was the last one's, so a button that came up
outside it was drawn on the body's overlay till the next (the user's play test of 2026-11-20, item 3: "sometimes it shows
briefly on the body or head HUD before moving to the hand").

**Line 726**, before `constexpr const char* kFusionCoreName = "NGVRFusionCore_mc";`:

bFusionCoreMeter: the core in the power armor and the cores carried. The game's own AP meter class, so it looks as the AP meter does
and takes the power armor colour with the rest of the HUD; added to RightMeters_mc beside it, its bar the core's charge and its label
sFusionCoreLabel and the count. Hidden out of power armor. Its piece, FusionCore, cuts it.

**Line 756**, before `{`:

The game tints its own elements, not one added among them: run pah4's meter was white beside the amber AP bar. Nor is the tint a
colour transform or a filter on the AP meter that could be copied (pah5: none). So the meter is tinted with the power armor's
colour, the Pip-Boy settings fPAEffectColorR, G and B, which the game's elements take in power armor.

**Line 782**, before `auto* core = RE::PowerArmor::GetDefaultBatteryObject();`:

Cores carried: what the game's own test calls a battery (an AMMO, MISC or ALCH with the power armor battery keyword), so a
mod's cores count too.

**Line 811**, before `struct StageMoved { double x = 0, y = 0, setX = 0, setY = 0; bool known = false; };`:

On the UI thread. Each piece: the union of its elements, as the movie has them now.
sStageMove: a piece's elements moved on their movie's stage by its offset, so its box takes in no other piece's. Set each reading
from where the game last put them: a place other than the one set here is the game's own new one (a menu's movie made again as
it opens), and the offset goes from there.

**Line 817**, after `std::set<std::string> g_stageHidden;`: sStageHide: menu.element hidden by MoveOnStage

**Line 839**, before `for (const auto& element : a_piece.stageHide) {`:

sStageHide: hidden while they're moved, and given back with them (PutBackOnStage).

**Line 850**, before `void PutBackOnStage(Scaleform::GFx::Movie* a_movie, const Settings::HudPiece& a_piece)`:

A piece that doesn't cut this reading has its elements put back where the game had them, so what stays on the overlay is
where the game draws it.

**Line 889**, before `if (hud && s.handHudFillHealth) {`:

The game fills HP's bar at the first change in health, as it fades in, so it's empty on a hand until then.

**Line 904**, before `if (s.handHudPowerArmorNormal) {`:

bPowerArmorAsNormal: the game hides these in power armor for gauges of its own that never reach the headset. Kept showing at
each reading, and the power armor's movie (a compass the HUD's own now doubles) hidden.

**Line 909**, before `static const RE::BSFixedString& s_pipboy = Forever<RE::BSFixedString>("PipboyMenu");`:

bPowerArmorShowInPipboy off: not while the Pip-Boy is up, where the compass would wipe the middle of its hints' row.

**Line 926**, before `if (hud && s.handHudFusionCore) FusionCoreMeter(hud, !pipboyUp || s.handHudFusionCoreInPipboy);`:

bFusionCoreInPipboy off: not while the Pip-Boy is up, where it sat on the panel's lower right corner (F10 140213, pcr5).

**Line 955**, before `const bool covered = Covered();`:

A covering menu, the workshop's, draws where the HUD's pieces are: they'd cut its BUILD and CANCEL hints out for a hand (run wq14).

**Line 961**, before `const bool hide = HideWithMenu();`:

sHideWithMenus: while one's open the HUD's own pieces' elements are faded out; once none is, the ones faded are given back.

**Line 967**, before `const auto pieceHides = PieceHides(s);`:

A piece's own sHideWith: that piece alone faded out while one of its menus is open.

**Line 976**, before `std::vector<std::string> keep;`:

Give back what's faded and no longer meant to be: all of it with no hiding at all, else what no hidden piece has.

**Line 991**, before `if (!piece.rest && ((hide && IsHud(piece.menu)) || pieceHides[i])) {`:

sElements=* fades nothing and isn't faded: in dialogue the subtitles stay, on the body.

**Line 1002**, before `if (!Cuts(piece, movies, covered, otherHud)) {`:

sShownBy: only while that element shows (or, with !, while it doesn't), and only while the piece's menus are open. Otherwise
nothing is cut, so the pieces round it keep theirs.

**Line 1023**, before `std::vector<std::pair<std::string, GV>> found;`:

sElements=*: each element no other piece names that shows, cut and drawn on its own, where it sits on the stage.

**Line 1028**, before `g_restGrown.resize(s.hudPieces.size());`:

Each element's box grows while it shows: the limb condition Vault Boy sways, and what of it swung past the box of
the last reading stayed on the overlay, its crutch and foot fixed to the headset (cbr1).

**Line 1061**, before `fresh[i].fullW = map.x2 - map.x1;`:

Placed by the stage's middle: sMount is where the middle of the overlay's picture goes.

**Line 1068**, before `const bool tight = covered && piece.cutsWhenCovered && IsHud(piece.menu);`:

bCutsWhenCovered: under a covering menu (the workshop's), the piece cuts only the box round what of it shows, so it takes
none of what that menu draws round it. The quest card ("Out of Time") stayed head-locked in workshop mode while the HUD's
pieces cut nothing there (the user, 2026-11-19).

**Line 1078**, before `if (s.handHudLog) {`:

[HandHud] bLog: each element as it's found or not, and its box, as they change, 80 lines.

**Line 1103**, before `GV count;`:

bShownChildrenOnly: the box round the children that show. FallUI's workshop button bar keeps its hidden buttons
in place, four of them below the stage, so its whole box is 535 units wide with EXIT at one end (wfu2).

**Line 1120**, before `GV visible, alpha;`:

bLeaveOutOthers: only an element on show has its box kept from, or left out of, the other pieces.

**Line 1141**, after `if (Empty(tightU) || Empty(u)) continue;`: nothing of it shows: nothing cut

**Line 1152**, before `if (!Empty(fresh[i].pixels)) fresh[i].stage = FromPixels(fresh[i].pixels, map);`:

What's left after the cut at the layer's edge, so the piece keeps the shape of what it shows: the workshop's stats bar
sits at the top of its stage, its padding was cut to the layer's row 0, and the piece, sized by the uncut box, came out
stretched up and down (the user's play test, 2026-11-13, F10 163135; whg0: (20 0 1255 64) in the layer).

**Line 1157**, before `for (std::size_t i = 0; i < fresh.size(); ++i) {`:

sElements=*: each part without the other pieces' elements it takes in, where they're smaller, so none is drawn twice. The
subtitles' box (364 534 552 162) takes in the compass and the crit meter.

**Line 1177**, after `if (fresh[i].parts.empty()) fresh[i].pixels = {};`: all of it another piece's: nothing cut, nothing drawn

**Line 1179**, before `if (s.handHudLeaveOutOthers) {`:

[HandHud] bLeaveOutOthers: each piece without the other pieces' elements its box takes in, but where its own are too.

**Line 1192**, before `static std::vector<char> s_logged;`:

Each piece's place, the first time it's found, and again as its size changes (the workshop's hints were found 42 units
wide as workshop mode opened, and later showed only ") EX": the user's F10 of 18 Nov 18:28:58), ten lines a piece.

**Line 1212**, before `if (s.handHudLog) {`:

[HandHud] bLog: each piece's parts, as they change, 80 lines.

**Line 1265**, before `GV what, text;`:

Its class, as AS3's toString gives it ("[object HUDMeter]"), and a text field's text.

**Line 1276**, before `static void HideCrosshairElement()`:

[UI] bHideCrosshairElement: on the UI thread, each frame. With bHideCrosshair the game's pref keeps the HUD's crosshair off, but in
power armor the game shows it anyway: every HUD dump of a run in armor had HUDCrosshair_mc visible at alpha 1 with the pref off
(phc0, 8 of 8), against visible false in every other run with it off (about 140). The hand HUD's crosshair piece cuts it from the
overlay at each reading, and the user saw it for a moment as power armor's tutorial showed (the play test of 27 November), when the
HUD moved between readings. So its picture, CrosshairBase_mc, is faded out: the game fades and shows HUDCrosshair_mc itself, by its
alpha and visible, and not the child. Logged once each time the game shows the element, with the menus open then.

**Line 1326**, before `bool HideListedIn(Scaleform::GFx::Movie* a_hud)`:

[UI] sHideHudElements: elements of the HUD movie faded out, on the UI thread each time the crosshair's picture is (each frame with
the hand HUD's Rest piece). FallUI's HUD shows a torch while the Pip-Boy light's on, RightMeters_mc.FlashLightWidget_mc (in its
HUDMenu.swf), which no piece takes, so it was on the body's HUD with the rest: "remove the torch icon from the body HUD, it's
obvious when it's on" (the user's play test of 27 November). One the movie doesn't have, as with the game's own HUD, is passed over.
Its visible is set false as well. FallUI fades the torch in and shows it again in the HUD's own advance, after this runs as a UI
task: it was drawn dimmed but there (tor1's still, green 63-94 against the ground's 53; the user's play test of 3 December, F10
12:35:55: "still there but right on the edge of the view"), and with visible set false too (tor2: 90 two seconds after the light
came on). So it's done again after the HUD's advance ([Prompts] bFixAfterAdvance's hook), the movie captured again. True if it
wrote anything.

**Line 1394**, before `const auto multipliers = [](GV& a_obj, float (&a_to)[3]) {`:

[Activate] bCardWarnColour: the colour the game gives the name, the widget's colour transform times the name's own.

**Line 1408**, before `const float* hud = panel::HudShows();`:

FallUI puts its colour on the widget or on the name itself (rwc1): warned when the two together aren't the HUD's colour.

**Line 1415**, before `if (GV q; a_out.loot && Find(movie, "CenterGroup_mc.QuickContainerWidget_mc", q)) {`:

[Activate] bCardBenches: the loot list's buttons, a workbench's Craft and Transfer.

**Line 1420**, before `if (static std::string s_was; GetSettings().logRolloverColours && a_out.name + "|" + a_out.activateText != s_was) {`:

[Debug] bLogRolloverColours (dev): what colours the HUD's rollover has as it changes, to learn how the game shows a prompt red.

**Line 1455**, before `static std::atomic<bool> s_crossAsked{ false };`:

[UI] bHideCrosshairElement and sHideHudElements with no hand HUD: their own task.

**Line 1469**, before `const bool everyFrame = s.vatsFloatChance && vats::MenuUp();`:

[VATS] bFloatChance: the part boxes move with the view each frame, so while VATS is up the pieces are read each frame.

**Line 1476**, before `const bool anyChange = std::ranges::any_of(s.hudPieces, [](const auto& a_piece) { return !a_piece.shownBy.empty() || !a_piece.withMenu.empty() || !IsH`:

Between readings, only what can start or stop a piece cutting is looked at: sShownBy, a piece's menus, a covering menu.

**Line 1495**, before `static long Lit(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_tex, const D3D11_BOX& a_box)`:

[VATS] bLog: how many pixels of a_box in a_tex have alpha over 16 of 255; -1 when the format isn't 8 bits a channel.

**Line 1556**, before `const bool byPart = s.hudPieces[i].rest;`:

sElements=*: each part on its own, so what's between them stays on the overlay (the quest markers, the other menus).

**Line 1567**, before `static std::chrono::steady_clock::time_point s_checked{};`:

[VATS] bLog: once a second, how much of the VATS piece's cut has anything in it (alpha over 16 of 255, 8-bit layers).

**Line 1598**, before `static float s_bodyYaw = 0;`:

[HandHud] bOneBodyYaw: the body's heading for sOn=body pieces, one for them all, stepped each frame the pieces are drawn, whether a
body piece shows or not.
Each piece's own, stepped only while it showed, set the level-up's prompt ahead of the head as it came up and the notices where
the body had been when they last showed, so the two crossed till the head's turn passed the deadzone (the user's play test of
27 November, F10 11:01:43).

**Line 1613**, before `static subtitles::Lag s_hudLag;`:

sOn=lag: one level heading for those pieces, turned as [Subtitles] bOwn's panel is: still while the head is within fLagMinDegrees
of it, then catching up (fLagAcceleration, up to fLagMaxSpeed), never more than fLagMaxDegrees behind. So a notice comes back ahead
of the eyes once the head stops, where sOn=body's stays till a turn passes the body's deadzone (the user's F10 of 30 November,
22:19:35: the notices on the body at the lens's edge). FO4VR's own notices (fvui1, 1 December) stayed where they were on turns
of 10 and 30 degrees and were dragged about 45 degrees behind on 60 and 120, with no return in the 2.1 s watched.

**Line 1631**, before `const bool keep = piece.on == "target" && s.handHudTargetSettle > 0 && state.anchored &&`:

[HandHud] fTargetSettleSeconds: a target piece's place is kept through a gap shorter than that, so the game's list closing
and opening again as its pick flips at the gap between two containers doesn't set it down afresh wherever the line is
then (the user's log of 2026-11-22: 17:14:02.681 and 17:14:17.848, each just after the list came back).

**Line 1639**, after `state.awaitList = false;`: [HandHud] bTargetMovesWithRef: the old list went; the new one is set down afresh

**Line 1648**, before `const bool rollover = std::ranges::any_of(piece.elements, [](const std::string& e) { return e.find("RolloverWidget_mc") != std::string::npos; });`:

[Activate] bCardPrompt: the HUD's rollover is the game's prompt card's while that's up (OffPrompt.cpp).

**Line 1656**, before `if (rollover && (s.pickCardPrompt || s.pickCardBenches) && s.pickCardWait > 0) {`:

[Activate] fCardWaitSeconds: one coming up waits for a card that may be on its way (the weapons bench's loot list hung there
15 ms before its card was read: bcs1, 21:40:12.598 and .613).

**Line 1665**, before `if (!piece.inGeneralMode && workshop::HidesSpawnPieces()) continue;`:

[Workshop] bTwoModes: a Spawn-only piece (bInGeneralMode=0) is still cut from the overlay in General, so it's gone from both.

**Line 1670**, before `const bool onPick = piece.on == "pick";`:

sOn=pick: the hand whose line the game's pick took ([Activate] bEitherHand), its sMount set for the right hand and mirrored on the left.

**Line 1676**, before `math::Vec3 at, head, headTrack;`:

[VATS] bFloatChance: above the target's head, facing you, and larger the further it is, as FO4VR's VATS panel.

**Line 1692**, before `math::Vec3 at, head, headTrack;`:

Above the enemy the HUD's bar is for, facing you, larger the further it is, as FO4VR's world_enemyBar. In VATS, over VATS's box.

**Line 1710**, before `if (a_eyeIndex == 0) {`:

Beside what the pick met when it came up, facing you. It moves only when the pick goes further than fTargetMoveMetres from
there, as to another container, so running the pointer over one doesn't drag it about.

**Line 1715**, before `const std::uint32_t ref = s.handHudTargetMovesWithRef ? hands::PickRef() : 0u;`:

[HandHud] bTargetMovesWithRef: the game's pick on something else than when it was hung leaves the place at once, and the
piece is set down afresh where the pick is when the game's list shows again, now the new one's: from the filing cabinet
to the toolbox, TOOLBOX showed on the cabinet a moment (the user's play test of 2026-11-22c, item 8). The game takes its
list down 0.1 s after its pick changes and brings the new one up 0.3 s later (tmw0: the pick on 0021849F at 7.28 s, the
list gone 7.39, up 7.68), so moved at once the old list showed at the new one a moment (tmw3); this waits for it. A list
that stays up past fTargetNewListSeconds is still the game's: set down where the pick is then (tmw4 had one at 0.43 s,
hidden 0.5 s with the list up). The settle is still for the pick's point alone moving off, as through a gap.
Only past 5 cm: at the gap between two lockers the game's pick flips between them every few milliseconds with the
point where it was, and 131 of the 132 moves it made at once in a sweep (tmw1) were under 2 units. The reference it hung
by stays the one it was hung by meanwhile, so the move on past the gap counts.

**Line 1744**, before `if (move && state.anchored && s.handHudTargetSettle > 0) {`:

[HandHud] fTargetSettleSeconds: a move waits till the pick has stayed by its new point that long. Swept over the test
cell's lockers, the list hung 3.5 m off for 55 ms and came back (the user's log of 2026-11-22, 17:14:02.626 and .681;
play test item 4: "it looks like it's drawing something briefly when I sweep"), likely the line through a gap.

**Line 1775**, before `const auto f = math::Mul(headRot, math::Vec3{ 0, 0, -1 });`:

Ahead of the body, not the head: at the eyes, upright, turned as the body turns, which follows the head only past
[Body] fYawDeadzoneDegrees, no faster than fYawDegreesPerSecond. So a look to it doesn't carry it off, as on the panel
(the user's play test: FallUI's feed and the tutorial line were locked to the headset, and couldn't be read).
sOn=lag: the same, turned by the lagged heading above instead.

**Line 1796**, after `frameRot.m[0][0] = c;  frameRot.m[2][0] = sn;`: right

**Line 1797**, after `frameRot.m[1][1] = 1;`: up

**Line 1798**, after `frameRot.m[0][2] = -sn; frameRot.m[2][2] = c;`: back

**Line 1806**, after `const auto& hand = a_frame.hand[onPick ? side : (s.handHudMirrored ? 1 - side : side)];`: left-handed with [HandHud] bHandsSwap: the other hand

**Line 1813**, before `const float perUnit = piece.width > 0 && state.fullW > 0 ? piece.width / state.fullW : unit;`:

bCutsWhenCovered's shown box: at the whole piece's scale, so an fWidth is the whole box's.

**Line 1815**, before `const auto poseAt = [&](float a_grow, float a_beside) {`:

a_beside: how many times further the mount's sideways and upward steps go, so a target piece grown by fTargetMinDegrees
stays beside what it's for rather than over it.

**Line 1825**, before `if (piece.on == "target" && s.handHudTargetNearest > 0) {`:

A target piece brought towards you stops at fTargetNearestMetres, when the thing is close already.

**Line 1834**, before `if (s.handHudFaceEyes && (piece.on == "body" || piece.on == "lag")) TurnToFace(pose, headPos);`:

[HandHud] bFaceEyes: a piece ahead of the body turned to face the eyes (HandHudLogic.h).

**Line 1836**, before `if (piece.on == "target" && s.handHudTargetMinDegrees > 0) {`:

[HandHud] fTargetMinDegrees: a target piece far off grows till it's that wide as the eyes see it, as FO4VR's dynamic scale
grows its world-placed bars with distance (its loot list rides on the hand instead, so is always near).

**Line 1876**, before `if (state.parts.size() <= 1 && !piece.rest) {`:

sElements=* draws by its parts always: its box is the union of parts that may have been trimmed.

**Line 1881**, before `for (const auto& part : state.parts) {`:

bLeaveOutOthers: each part where it sits on the piece, its corners between the piece's in clip space (the quad is flat).

**Line 1913**, before `const auto bar = entry.find('|'), eq = entry.find('=');`:

"Menu|path.member=value": the path below the menu's root, its member, and true, false, a number or else a string.
