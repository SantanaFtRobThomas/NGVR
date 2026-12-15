# Comments from src/Palette.cpp

Every comment taken out of `src/Palette.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 25**, after `constexpr float kGap = 0.12f;`: of a row, between two buttons: a poke there presses neither

**Line 26**, after `constexpr float kHover = 0.05f;`: metres in front of it where the fingertip lights the button it's over

**Line 35**, after `std::string                   g_keysOf;`: the sPaletteButtons g_keys were read from

**Line 37**, after `math::Vec3                    g_tip{ 0, -0.02f, -0.07f };`: the fingertip in the poking controller's axes, this frame

**Line 38**, after `int                           g_tipFrom = -1;`: 1 the drawn forefinger, 0 sPaletteTip's offset; for the log

**Line 39**, after `std::chrono::steady_clock::time_point g_fingerAt{};`: when the drawn forefinger last gave g_tip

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

**Line 193**, after `if (look.glass) dl->AddRectFilled({ a_x, a_y }, { a_x + w, a_y + h }, look.glass, round + pad);`: [Quick] bHudStyleOneGlass

**Line 198**, before `const bool idle = key == "bRotateFine" && !(s.workshopRotateSpeed > 0);`:

Fine turning picks between NGVR's two turning speeds, so it does nothing while the game turns things ([Workshop] fRotateSpeed 0).
