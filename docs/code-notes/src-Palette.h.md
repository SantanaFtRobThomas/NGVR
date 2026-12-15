# Comments from src/Palette.h

Every comment taken out of `src/Palette.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

Palette.h - [Workshop] bPalette: a column of [Workshop]'s switches on the off hand while workshop mode is on, each lit while it's on,
pressed by poking it with the other hand's fingertip ([Workshop] sPaletteTip). Menu.cpp draws it into a strip of its picture beside the
menu's; this file has where it is, what it shows and what a poke does. Hidden while NGVR's settings menu is open (it uses the whole
picture) or a game menu is.

**Line 14**, before `void Update(const Frame& a_frame, bool a_hidden);`:

On the render thread, each frame before the menu's picture: whether it's up, and the fingertip's pokes, which switch a setting
as the quick menu's Workshop section does. a_hidden: NGVR's settings menu is open.

**Line 19**, before `ui::Rect Build(float a_x, float a_y, float a_w, float a_h);`:

Draws it into ImGui's background draw list, inside an ImGui frame, as big as fits in a_w by a_h pixels from a_x, a_y keeping its
shape; returns where it went.

**Line 23**, before `bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose);`:

Where it is for a_frame's hands; false when it isn't up or its hand isn't tracked.

**Line 25**, before `bool TipShown(const Frame& a_frame, math::Vec3& a_tip);`:

The poking fingertip in the room, while it's near the palette, for a dot to show where it is.

**Line 28**, before `math::Vec3 FingerTip(const Frame& a_frame, int a_hand, bool& a_finger);`:

The poking fingertip in a_hand's controller's axes this frame: the drawn forefinger's tip with sPaletteTip=finger (a_finger true),
else sPaletteTip's offset. [GunPalette]'s too.

**Line 32**, before `bool PokePose(const Frame& a_frame, std::string_view a_label, float a_depth, int& a_hand, math::Vec3& a_pos, math::Mat3& a_rot);`:

[Debug] sFakeInput's RP entries: where the poking hand's controller goes, and how it's turned, for its fingertip to be a_depth metres
in front of the middle of the button with this label (or switch key), pointing straight in. From a_frame's off hand, so that hand
must be placed first. False with no such button, or the hand untracked. a_hand: the poking hand.
