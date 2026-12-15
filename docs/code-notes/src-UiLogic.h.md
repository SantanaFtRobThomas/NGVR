# Comments from src/UiLogic.h

Every comment taken out of `src/UiLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

UiLogic.h - the flat panel and the menu laser: where the panel sits, how it lands on an eye, which menus call for it,
where the laser hits it. Pure logic; tests/UiTests.cpp. The laser's ray test, smoothing and click hold follow the design
of NVVR's src/LaserLogic.h (GPL-3.0, the same licence as this project).

**Line 21**, before `struct GameSize { int w = 0, h = 0; };`:

The size the game works at, for [UI] iUiWidth. w 0 = the window's own size.
a_wanted: the setting. a_win: the window's client area, whose shape it keeps. a_eye: the size of the eye's targets, 0 if there are none.
It's never past the eye's size, since the UI's layers share the eye-sized main depth target, and never smaller than the window.
Each whole-size target has versions at 1/2, 1/4 and 1/8, which RenderTargets only knows for those if the sums come out exact,
so both sides are multiples of 8.

**Line 43**, before `inline bool NameInList(std::string_view a_list, std::string_view a_name)`:

a_list holds names separated by commas or spaces. Case matters, as it does in the game's menu names.

**Line 55**, before `inline bool MouseMenuEntries(std::string_view a_list, std::string_view a_menu, std::vector<std::string>& a_elements)`:

[Laser] sMouseMenus' entries for a_menu: a_menu alone puts the whole menu in the mouse mode; a_menu.path only while that element
of its movie shows (the Pip-Boy's map page, say), the paths given in a_elements.

**Line 72**, before `inline constexpr std::int32_t kNoInputContext = 0x22;`:

The input context a menu has when it brings none of its own (INPUT_CONTEXT_ID::kNone).

**Line 75**, before `struct MenuUp`:

A menu on the game's stack: its name, its flags (UI_MENU_FLAGS) and the input context it brings (IMenu::inputContext).
listed: named in [UI] sInputMenus, so counted as taking input whatever its flags.

**Line 85**, before `inline constexpr std::uint32_t kInputMenuFlags = 0x1 | 0x4 | 0x8 | 0x10 | 0x400;`:

The flags of a menu that takes input: kPausesGame, kUsesCursor, kUsesMenuContext, kModal and kUpdateUsesCursor. The last is
the weapons and armour benches' ExamineMenu's only one (0x80ca540, runs mfr6 and mfr7: its update reads the cursor, which turns
the item); the level-up notice (PromptMenu 0x8cc840), the HUD, the fader and the vignette have none of them.

**Line 90**, before `inline bool TakesInput(const MenuUp& a_menu)`:

A menu takes input if it has one of those flags or brings an input context of its own (the main menu's is 0x18, the loading
screen's 0x3; ExamineMenu brings none, mfr7). The context alone hasn't been needed yet: each menu logged with one had a flag too.
A conversation's DialogueMenu has neither (0x18840, the user's play test of 2026-11-12), though its choices are picked: [UI]
sInputMenus lists such menus.

**Line 99**, before `inline bool MenuNeedsPanel(const MenuUp& a_menu, std::string_view a_worldMenus, bool a_onlyInput)`:

A menu that isn't one of a_worldMenus needs the panel, unless a_onlyInput and it takes no input: a notice, a fader, a mod's HUD
piece, which then stay on the overlay with the HUD.

**Line 114**, before `inline bool OnlyMenuNeedsPanel(const std::vector<MenuUp>& a_menus, std::string_view a_name, std::string_view a_worldMenus, bool a_onlyInput)`:

a_name is up and nothing else on the stack needs the panel, so the panel can be that menu's part alone.

**Line 125**, before `inline std::vector<std::string> PointedMenus(const std::vector<std::string>& a_stack, std::string_view a_passive, std::string_view a_worldMenus)`:

[Laser] bPadAndLaser: the menus the laser points into, top first: the one in use and the decorations above it (a_passive, [Pipboy]
sPassiveMenus, such as ButtonBarMenu's clickable hints). Never the HUD or the cursor. A world menu (a_worldMenus) above a menu in use
that isn't one is passed over: it isn't what brought up the panel. Seated at Power Noodles, SitWaitMenu sat above the conversation, so
the laser's clicks went into it and not into XDI's list (the user's play test of 4 December, 12:23:13). With no such menu below, the
top world menu is the one in use, as before (the workshop, VATS, a terminal).

**Line 149**, before `inline bool OnlyConsoleNeedsPanel(const std::vector<MenuUp>& a_menus, std::string_view a_worldMenus, bool a_onlyInput)`:

[UI] bConsoleSmallPanel: the console is up and nothing else on the stack needs the panel, so the panel can be the console's part alone.

**Line 155**, before `inline bool SmallPanelPart(std::string_view a_list, const std::vector<MenuUp>& a_menus, std::string_view a_worldMenus, bool a_onlyInput, float a_part[`:

[UI] sSmallPanelMenus: "Menu:x,y,w,h" entries, separated by ';', each a part of the screen as fractions. The first whose menu is the
only one up that needs the panel gives a_part (u0 v0 u1 v1, clamped to the screen) and its name; false if none does. "Menu@Other:..."
only while a menu named Other is up too: the workshop's "Store ...?" is a MessageBoxMenu, as are long notices elsewhere.

**Line 197**, before `inline bool GrowPart(float a_part[4], const float a_shows[4], float a_margin)`:

[UI] bSmallPanelFits: a_part (u0 v0 u1 v1) grown to hold a_shows with a_margin round it, clamped to the screen; whether it grew.

**Line 208**, before `struct PanelPose`:

---- The panel in the room ---------------------------------------------------------------------------------------
Tracking space: x right, y up, -z forward, metres. Seen from its front, right and up are the panel's own axes.

**Line 214**, before `float      curve = 0;`:

[UI] fPanelCurve: bent round an upright axis on the viewer's side, this many radians of arc across the width; 0 flat. The width
is the length along the arc, and the centre stays where the flat panel's was, so the edges come towards the viewer.

**Line 219**, before `inline PanelPose PlacePanel(const math::Vec3& a_headPos, const math::Vec3& a_headForward, float a_depth, float a_lift, float a_width, float a_aspect)`:

Upright, facing the head, a_depth metres ahead along the way the head faces, a_lift metres above eye level. Only the
head's heading counts: looking at the floor as a menu opens doesn't put the menu in the floor.

**Line 234**, before `inline PanelPose WristPanel(const math::Vec3& a_handPos, const math::Mat3& a_handRot, const math::Vec3& a_offset, float a_pitch, float a_yaw, float a_`:

Strapped to a controller: a_offset metres from it in its own axes, turned a_pitch, a_yaw and a_roll degrees about its x, y and z.
Unturned, the screen's face looks along the controller's +z, its right along the controller's x and its up along the controller's y.

**Line 255**, before `inline math::Vec3 PanelPoint(const PanelPose& a_p, float a_u, float a_v)`:

The point at a_u from the left and a_v from the top, 0..1 over the panel, on its curve if it has one.

**Line 261**, after `const auto n = math::Cross(a_p.right, a_p.up);`: towards the viewer

**Line 265**, before `inline float InViewShare(const PanelPose& a_p, const math::Vec3& a_headPos, const math::Vec3& a_headForward, float a_nearDegrees, float a_farDegrees)`:

[Pipboy] fWristGrow: how far a_p is brought into view, 0 to 1. The head looking at its middle and its face turned to the head, each
within a_nearDegrees, is 1; either past a_farDegrees is 0; smoothly between, the two multiplied.

**Line 278**, after `const float face = -math::Dot(math::Cross(a_p.right, a_p.up), to) / d;`: the face's way against the way from the head

**Line 281**, before `inline float GrowToDegrees(float a_width, float a_distance, float a_minDegrees)`:

How many times a panel a_width metres wide and a_distance metres from the eye must grow to be a_minDegrees across as that eye
sees it: 1 when it's that wide already, or a_minDegrees is 0. [HandHud] fTargetMinDegrees: the loot list beside a container
far off stays readable, as FO4VR's world_Loot does by riding on the hand.

**Line 291**, before `inline PanelPose Grown(const PanelPose& a_p, const math::Vec3& a_eye, float a_scale, float a_toEye)`:

a_p a_scale times the size, and a_toEye of the way from where it is to a_eye.

**Line 301**, before `struct PanelRect { float u0 = 0, v0 = 0, u1 = 1, v1 = 1; };`:

A rectangle of a panel, in the panel's u and v, as a panel of its own: in the same plane, or on the same curve, its centre and
right the curve's there.

**Line 319**, before `inline int StripCount(const PanelPose& a_p, float a_degreesEach = 3.0f)`:

How many flat strips draw a panel: one flat, else one for every a_degreesEach of its curve (at least 2).

**Line 325**, before `inline PanelPose Strip(const PanelPose& a_p, int a_i, int a_n, float& a_u0, float& a_u1)`:

Strip a_i of a_n across a panel, as a flat panel through the curve's points at its edges, and its share of the panel's u.

**Line 340**, before `inline void FromPart(const PanelRect& a_part, float& a_u, float& a_v)`:

A point in a_part's own u and v (a hit on SubPanel(p, a_part)) as the whole panel's u and v.

**Line 347**, before `inline PanelRect CentredRect(float a_top, float a_height, float a_screenAspect, float a_panelAspect)`:

Where a screen of a_screenAspect sits on a panel of a_panelAspect: centred across, its top and height fractions of the panel's
height. Too wide for the panel, it shrinks to fit and stays centred in the height it was given.

**Line 358**, before `struct Frame`:

---- The Pip-Boy's frame, FO4VR's look ([Pipboy] bFrame) ------------------------------------------------------------
A rounded screen whose sides bow out a little, on a quad a margin bigger than the screen's own rectangle. Units of the screen's
half-height, centred: unbowed, the screen is a_aspect each way across and 1 each way up. Blit.cpp's PSFramed does the same sums.

**Line 363**, after `float aspect = 1.25f;`: the screen's width over its height

**Line 364**, after `float margin = 0.12f;`: the quad's extra on each side, beyond the screen's rectangle

**Line 365**, after `float bulge = 0.06f;`: how far each side bows out at its middle

**Line 366**, after `float corner = 0.12f;`: the corners' radius

**Line 367**, after `float border = 0.02f;`: the outline's width, inside the outer edge

**Line 369**, before `inline float FrameHalfWidth(const Frame& a_f, float a_y)`:

The frame's outer half-width at height a_y and half-height at a_x: each side bows out by a_bulge at its middle, none at the corners.

**Line 380**, before `inline std::pair<float, float> ScreenUvOnFrame(const Frame& a_f, float a_u, float a_v)`:

A point of the frame's quad, in its own u and v, as a point of the screen's picture: the picture fills the inside of the outline,
bowed with it. Outside 0..1 when the point isn't on the picture.

**Line 388**, before `inline PanelRect FrameRect(const PanelRect& a_screen, float a_margin, float a_panelAspect)`:

The quad's rectangle on the panel, for the screen's: a_margin of the screen's half-height more on each side.

**Line 396**, before `inline bool OnTopOfStack(const std::vector<std::string>& a_stack, std::string_view a_name, std::string_view a_passive)`:

Whether a_name is on the stack (lowest first) with nothing above it but the menus that only decorate: the one the player is using.

**Line 407**, before `inline void PanelCorners(const PanelPose& a_p, math::Vec3 a_out[4])`:

The corners, in the order a triangle strip wants them: top left, top right, bottom left, bottom right.

**Line 417**, before `struct ClipPoint { float x = 0, y = 0, z = 0, w = 0; };`:

A point in the room as clip coordinates for one eye. a_eyeRot and a_eyeOffset are the eye-to-head transform. w is
the depth ahead of the eye, so the hardware clips what's behind the eye and interpolates with perspective.

**Line 430**, before `inline void BeamCorners(const math::Vec3& a_from, const math::Vec3& a_to, const math::Vec3& a_viewer, float a_halfWidth, math::Vec3 a_out[4])`:

A thin strip from a_from to a_to that faces a_viewer, for the laser's beam. Same corner order as PanelCorners.

**Line 441**, before `inline math::Vec3 LaserDirection(const math::Mat3& a_controllerRot, float a_pitchDegrees)`:

---- The laser ---------------------------------------------------------------------------------------------------
A controller's pointing direction: its -z, tilted up about its x by a_pitchDegrees.

**Line 449**, before `struct PanelHit { bool hit = false; float u = 0, v = 0, distance = 0; };`:

u from the panel's left, v from its top, 0..1 on the panel. Only from the front, and only ahead of the hand.

**Line 456**, before `const float r = a_p.width / a_p.curve;`:

The cylinder's inside, its axis up through the panel's centre plus r towards the viewer. In the panel's axes from there, the
curve is x = r sin a, z = -r cos a, a from the middle; the nearest hit ahead from the inside.

**Line 494**, before `inline Cursor SmoothCursor(const Cursor& a_previous, const Cursor& a_target, float a_strength, float a_snapPixels, bool a_havePrevious)`:

Takes out hand tremor. a_strength 0..1: how much of the old position stays each frame. A jump over a_snapPixels
applies at once.

**Line 505**, before `struct ClickHold { bool down = false, held = false, have = false; int after = 0; Cursor at, last; };`:

Holds the cursor still from a click's press through its release, unless the laser moves more than a_slopPixels: a
trigger pull tips the hand, and a press and release on different spots isn't a click to many menus.

**Line 529**, before `struct HoverGate { bool have = false, moving = false; Cursor settled, from; float still = 0; };`:

The laser as a mouse that only moves when the hand does ([Laser] fHoverSlopPixels). A flat game's highlight follows the mouse
only while it moves, so a pad's or the keyboard's choice stays put under a still mouse. A hand is never still, so the laser counts
as still while it stays within a_slopPixels of where it settled. Once it goes further it's moving, and the menu hears it every
frame till it has stayed within half a_slopPixels for a_settleSeconds, when it settles there. Park() settles it where it is, as
a stick's step does. Returns whether the menu hears the laser this frame. A_slopPixels of 0 or less: every frame, as before.

**Line 564**, before `struct StickStep { int direction = 0; float untilRepeat = 0; };`:

A stick to steps: one on the push, then repeats while it's held. +1 for positive, -1 for negative, 0 for nothing yet.

**Line 578**, before `inline int VirtualKey(std::string_view a_name)`:

A key's name in the INI, in any case, to its Windows virtual key. 0 for None and for anything unknown.
