# Comments from tests/UiTests.cpp

The comments taken out of `tests/UiTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "UiLogic.h"`:

UiTests.cpp - the flat panel's placement on an eye, and which menus call for it.

**Line 21**, before `const float tanPerPxX = (l.right - l.left) / ew, tanPerPxY = (l.up - l.down) / eh;`:

The panel's angular width, and the shape it keeps: the same width and height over tangents, whatever the eye's shape.

**Line 28**, before `const float cl = l.left + (pl.x + pl.w * 0.5f) * tanPerPxX, cr = r.left + (pr.x + pr.w * 0.5f) * tanPerPxX;`:

Each eye's line of sight to the panel's centre meets at the panel: the eyes converge at its depth, and never diverge.

**Line 34**, before `CHECK(Near(pl.y, pr.y));`:

Vertically level between the eyes, centred on the axis.

**Line 38**, before `const auto fl = ui::PanelOnEye(l, -0.0315f, 0, width, aspect, ew, eh);`:

A panel with no depth is parallel in the two eyes and still has a size.

**Line 43**, before `CHECK(ui::NameInList("HUDMenu,CursorMenu", "CursorMenu"));`:

Menu names.

**Line 64**, after `{`: By flags (bPanelOnlyForInput): the flags logged for each (panel: ... flags).

**Line 76**, before `const ui::MenuUp examine{ "ExamineMenu", 0x80ca540, ui::kNoInputContext }, prompt{ "PromptMenu", 0x8cc840, ui::kNoInputContext };`:

Measured (mfr7, lvq): the benches' menu takes input by its update's cursor alone; the level-up notice takes none; a menu
with only an input context of its own takes input.

**Line 83**, before `const ui::MenuUp talk{ "DialogueMenu", 0x18840, ui::kNoInputContext }, talkListed{ "DialogueMenu", 0x18840, ui::kNoInputContext, true };`:

[UI] sInputMenus: the conversation's flags as logged in the user's play (2026-11-12) take no input, unless it's listed.

**Line 88**, before `const ui::MenuUp console{ "Console", 0x8c7 };`:

[UI] bConsoleSmallPanel: the console's flags 0x8c7 (con3); alone, or with only menus that don't need the panel.

**Line 93**, before `const ui::MenuUp confirm{ "ExamineConfirmMenu", 0x8459 };   // its flags as logged`:

[UI] sSmallPanelMenus: the workshop's "Scrap ...?" (ExamineConfirmMenu) alone over workshop mode, the user's 163321.

**Line 104**, before `const ui::MenuUp box{ "MessageBoxMenu", 0x8459 }, workshop{ "WorkshopMenu", 0 };`:

"Menu@Other": the workshop's "Store ...?" box (MessageBoxMenu, wsx1) only while WorkshopMenu is up too.

**Line 114**, after `{`: The panel in the room: upright, ahead, at the head's height, whatever the head's pitch.

**Line 134**, after `{`: Into an eye's clip space: agrees with the image-plane formula the HUD uses, in both eyes.

**Line 143**, before `math::Mat3 left; left.m[0][0] = 0; left.m[0][2] = 1; left.m[2][0] = -1; left.m[2][2] = 0;   // columns: x -> -z, z -> +x`:

A head turned 90 degrees left (its forward is -x) sees a point at -x straight ahead, and a point at -z off to its right.

**Line 152**, after `{`: The beam: a strip of the right width, from the hand to the end, side-on to the viewer.

**Line 159**, after `{`: The laser's direction and where it hits.

**Line 181**, after `{`: [UI] fPanelCurve: a panel bent round an upright axis towards the viewer.

**Line 201**, before `const ui::PanelRect part{ 0.6f, 0.1f, 1.0f, 0.5f };`:

a part of it: on the same curve, its centre and right the curve's there, and hits on it the whole panel's

**Line 221**, before `auto flat = p; flat.curve = 0;`:

flat: one strip, the panel itself

**Line 227**, after `{`: [Pipboy] fWristGrow: brought into view, looked at and facing the head.

**Line 245**, after `{`: Smoothing: a small move is damped, a big one and the first one apply at once.

**Line 252**, after `{`: The click hold: still through the press and the release, then free; a big move breaks it.

**Line 269**, after `{`: The hover gate: a menu that comes up keeps its choice; tremor inside the slop says nothing; a real move is heard every frame,

**Line 270**, before `ui::HoverGate g;`:

then it settles after staying within half the slop; a stick's step settles it at once; slop 0 passes everything.

**Line 289**, after `{`: A stick to steps: on the push, then after the delay, then at the repeat rate; a release starts over; the other way at once.

**Line 300**, after `{`: Key names.

**Line 306**, after `{`: A rectangle of a panel: where it lands, and that the laser agrees with it.

**Line 314**, after `{`: A screen centred on a panel.

**Line 321**, after `{`: The Pip-Boy's frame.

**Line 333**, before `const auto fr = ui::FrameRect({ 0.25f, 0.1f, 0.75f, 0.9f }, 0.12f, 2.0f);`:

the quad holds the screen's rectangle with a margin of its half-height on each side, as much across in metres as up

**Line 337**, after `{`: Which menu the player is using.

**Line 344**, after `{`: Strapped to a hand: follows the hand's position and turn, and its own turn is about the hand's axes.

**Line 351**, after `auto rolled = ui::WristPanel({}, I, {}, 0, 0, 90, 1, 1);`: rolled 90 about z: right becomes +y

**Line 358**, before `auto a = ui::GameSizeFor(2560, 1280, 720, 2144, 2337);`:

The UI's size: this machine's eye, the fake headset's, no eye-sized targets.

**Line 365**, before `CHECK(ui::GameSizeFor(0, 1280, 720, 2144, 2337).w == 0);`:

Off, already that big, or an eye no bigger than the window.

**Line 369**, before `a = ui::GameSizeFor(2560, 1280, 720, 2000, 800);`:

A wide, short eye limits the height, and the width follows it.

**Line 372**, before `a = ui::GameSizeFor(2560, 1280, 720, 2144, 1205);`:

Rounding up never passes the eye.

**Line 375**, before `a = ui::GameSizeFor(2563, 1366, 768, 0, 0);`:

Every side divides by 8.

**Line 380**, before `CHECK(ui::GrowToDegrees(0.4f, 1.0f, 16.0f) == 1.0f);`:

[HandHud] fTargetMinDegrees: a 0.4 m loot list at 1 m is 22.6 degrees across, wide enough for 16.

**Line 382**, before `const float g = ui::GrowToDegrees(0.4f, 3.0f, 16.0f);`:

At 3 m it's 7.6 degrees: it grows to 16, and no more.

**Line 386**, before `CHECK(ui::GrowToDegrees(0.4f, 3.0f, 0.0f) == 1.0f);`:

0 turns it off; a zero width or distance never grows.

**Line 392**, before `float part[4]{ 0.27f, 0.35f, 0.73f, 0.67f };`:

[UI] bSmallPanelFits: the user's MessageBoxMenu@WorkshopMenu part, u 0.27..0.73 v 0.35..0.67, and the workshop tutorial's box
measured at u 0.29..0.71 v 0.20..0.82 (tuf2): it grows up and down to hold the box with the margin, and keeps its sides.

**Line 398**, before `CHECK(!ui::GrowPart(part, shows, 0.01f));`:

Already holding it: unchanged.

**Line 400**, before `float edge[4]{ 0.1f, 0.1f, 0.9f, 0.9f };`:

Never past the screen's edges.

**Line 405**, before `float same[4]{ 0.3f, 0.3f, 0.7f, 0.7f };`:

Nothing measured (an empty box) changes nothing.

**Line 410**, after `{`: The laser's menus: seated at Power Noodles (the user's log of 4 December, 12:23:06) the stack was HUDMenu DialogueMenu SitWaitMenu

**Line 411**, before `const std::string_view passive = "ButtonBarMenu,CursorMenu,FaderMenu,HUDMessagesMenu,VignetteMenu,PromptMenu";`:

ButtonBarMenu. SitWaitMenu is a world menu, so the laser passes over it to the conversation, with the hints above.

**Line 416**, before `CHECK((ui::PointedMenus(S{ "HUDMenu", "DialogueMenu", "SitWaitMenu", "ButtonBarMenu" }, passive, "HUDMenu,ButtonBarMenu") == S{ "ButtonBarMenu", "SitW`:

Without SitWaitMenu among the world menus, as before: it stops the list.

**Line 418**, before `CHECK((ui::PointedMenus(S{ "HUDMenu", "SitWaitMenu", "PauseMenu", "ButtonBarMenu" }, passive, worldMenus) == S{ "ButtonBarMenu", "PauseMenu" }));`:

A menu in use on top: it alone, with nothing below.

**Line 420**, before `CHECK((ui::PointedMenus(S{ "HUDMenu", "WorkshopMenu", "MessageBoxMenu", "CursorMenu" }, passive, worldMenus) == S{ "MessageBoxMenu" }));`:

The message box over the workshop: the box; the workshop below isn't reached.

**Line 422**, before `CHECK((ui::PointedMenus(S{ "HUDMenu", "SitWaitMenu", "ButtonBarMenu" }, passive, worldMenus) == S{ "ButtonBarMenu", "SitWaitMenu" }));`:

Only world menus: the top one is in use, as before (seated alone; the workshop).
