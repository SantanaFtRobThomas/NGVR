# Comments from src/GunPalette.h

Every comment taken out of `src/GunPalette.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

GunPalette.h - [GunPalette]: a column of buttons beside the drawn gun, each a mod's own aid item, such as Loads of Ammo's
[Scope - Zoom In]. Poking one with the other hand's fingertip uses the item, as choosing it in the Pip-Boy would, and the mod's script
does the rest. A button shows while you carry its item and the gun has what it needs. Menu.cpp draws it into a strip of its picture
as it does [Workshop] bPalette; this file has which buttons, where, and what a poke does.

**Line 18**, before `struct GunAction`:

---- [GunPalette] bStickMenu: hold the gun hand's grip with a gun drawn that has actions, and push the stick to a side ----

**Line 27**, before `struct ActionSource`:

Where a gun's actions come from: compatibility patches through NGVR's API (AddGunActions), such as NGVR-LoadsOfAmmo.dll's zoom, and
NGVR's own laser switch (GunLaser.h). Each side of the menu is the first source's that has an action there.
actions fills the gun's (its form id) and says whether it has any; act does one and returns a line for the log. Both on the
game's main thread. off: the source is turned off now ([Patches]), asked each time.

**Line 40**, before `int  StickMenuHand();`:

Input.cpp, each poll. StickMenuHand: the hand whose grip opens it and whose stick picks (sStickMenuHand); StickMenuReady: the
gun drawn now has actions, so that grip waits for fStickMenuHoldSeconds; StickMenu: open while that grip's held past it, with
that hand's stick.

**Line 46**, before `void SetGripLeftToThrow(bool a_left);`:

[GunPalette] bStickMenuLeavesThrow: Input.cpp says, each poll, whether that grip is left to the game's held-Melee throw, so the
menu can't open; GunLaser asks, as no gun's beam can be turned back on then.

**Line 51**, before `void Watch(bool a_drawn);`:

On the game's thread each frame, after the gun is posed: which buttons show for the gun drawn now; a_drawn false, none.

**Line 54**, before `void Update(const Frame& a_frame, bool a_hidden);`:

On the render thread, each frame before the menu's picture: whether it's up, and the fingertip's pokes. a_hidden: NGVR's menu is
open.

**Line 59**, before `ui::Rect Build(float a_x, float a_y, float a_w, float a_h);`:

Draws it into ImGui's background draw list, inside an ImGui frame, as big as fits in a_w by a_h pixels from a_x, a_y keeping its
shape; returns where it went.

**Line 63**, before `bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose);`:

Where it is for a_frame's hands; false when it isn't up or the gun hand isn't tracked.

**Line 65**, before `bool TipShown(const Frame& a_frame, math::Vec3& a_tip);`:

The poking fingertip in the room, while it's near the palette, for a dot to show where it is.

**Line 68**, before `bool PokePose(const Frame& a_frame, std::string_view a_label, float a_depth, int& a_hand, math::Vec3& a_pos, math::Mat3& a_rot);`:

[Debug] sFakeInput's RP entries, when [Workshop] bPalette has no button of that label: where the poking hand's controller goes for
its fingertip to be a_depth metres in front of the middle of this palette's button with that label, pointing straight in. From
a_frame's gun hand, so that hand must be placed first. False with no such button shown, or the hand untracked.
