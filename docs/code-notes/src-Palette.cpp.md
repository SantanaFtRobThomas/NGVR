# Comments from src/Palette.cpp

The comments taken out of `src/Palette.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 42**, before `int PokingHand() { return std::clamp(GetSettings().laserHandAt, 0, 1); }`:

The laser's hand pokes; the palette's on the other.

**Line 56**, before `bool PoseFrom(const Frame& a_frame, int a_count, ui::PanelPose& a_pose)`:

On the off hand by sPaletteMount, as [HandHud]'s sMount has it; mirrored onto the right hand (x, yaw and roll), as HandHud
mirrors its pieces, so the default sits on the thumb's side of either.

**Line 71**, before `math::Vec3 TipOffset(int a_hand)`:

sPaletteTip's offset in the poking controller's axes, mirrored in x for the left hand.

**Line 77**, before `math::Vec3 TipNow(const Frame& a_frame, int a_hand, bool& a_finger)`:

The fingertip in the poking controller's axes this frame. With sPaletteTip=finger, the drawn forefinger's tip, where NGVR poses
that hand's fingers: the hand bone from the controller as WorldHand has it, into the room as the last frame had the world, then
against the controller. Rigid while the finger keeps its curl, so it's the same whichever frame's controller it's put on.
Otherwise, or when there's no drawn finger (a gun's animation has the fingers), sPaletteTip's offset.

**Line 136**, after `finger = true;`: a frame or two without it, as the hand jumps (pal5): the finger's last, not a 5 cm jump to the offset

**Line 184**, before `const float aspect = s.workshopPaletteRowMetres * static_cast<float>(count) / s.workshopPaletteWidth;`:

Its shape is the panel's: a row a button, fRowMetres high, fWidth wide.

**Line 198**, before `const bool idle = key == "bRotateFine" && !(s.workshopRotateSpeed > 0);`:

Fine turning picks between NGVR's two turning speeds, so it does nothing while the game turns things ([Workshop] fRotateSpeed 0).
