# Comments from src/Vats.h

Every comment taken out of `src/Vats.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 5**, before `namespace ngvr::vats`:

[VATS]: the game's own VATS, changed where FO4VR changed it. FO4VR keeps the flat game's VATSMenu and its slow time (the world at
x0.04 while you pick, the player at full speed), and lets the trigger fire the gun there: its menu's input layer lets fighting through
(0x84a against the flat game's 0x80a), so a shot is a shot, aimed by hand, not an attack queued for VATS's playback.

**Line 10**, before `void Update();`:

Each frame after the camera's update, on its thread: while VATSMenu is up and [VATS] bFire is on, fighting is let through its input
layer, once for each menu. The camera's update isn't called again after VATS's first frame (ven3: none for the 7.8 s VATS was up),
so this runs on that frame and again as VATS goes.

**Line 15**, before `bool TriggerFires();`:

True while VATSMenu is up with fighting let through: the trigger's action then goes to the play controls as in play, not to the
pad, where VATS's map has it as Pick. Any thread.

**Line 19**, before `void BeforeEyes();`:

From the render, each frame before the first eye is drawn, all through VATS. [VATS] bShowHands: the game culls the first person's
root while VATS is up (vsh1: culled at Present), so it's drawn again here, where the eyes will draw it. [VATS] bEndAtNoAP: VATS ends
at 0 AP, as FO4VR ends it.

**Line 24**, before `void Install();`:

Once, at the start: with [VATS] fShotAPMult, the hook on VATSMenu's weapon-fired sink that takes each shot's AP.

**Line 27**, before `bool FloatAnchor(math::Vec3& a_at, math::Vec3& a_head);`:

[VATS] bFloatChance: where FO4VR hangs its VATS panel, in the game's world: the selected target's head (body part Head1 of its
race's part data), else the top of its 3D's bound, else its place; fFloatUpUnits above it. a_head is the head itself, which the
panel's size goes by. False while VATS isn't up or nothing is selected. From the render thread, after BeforeEyes.

**Line 31**, before `bool TargetHead(math::Vec3& a_head);`:

[HandHud] sOn=enemy: in VATS, its selected target's head as bFloatChance finds it (bFloatChance on only). Any thread.

**Line 34**, before `bool MenuUp();`:

VATSMenu open, as BeforeEyes last saw it. Any thread.

**Line 37**, before `bool CritWanted();`:

[VATS] bFireCrit: with bFire, the game's critical button in VATS (its ApplyCritical, the pad's X there) arms a full meter for the
next shot. True when the gun's launch should be watched for it (TESObjectWEAP::Fire's launch, hooked in Throw.cpp). Read at load.

**Line 40**, before `void Launched(RE::TESObjectREFR* a_projectile, RE::TESObjectREFR* a_shooter);`:

From that launch, for each projectile it makes: one of the player's, while armed and VATS is up, is marked critical as VATS marks
its own critical attack's (projectile flag 0x1000000) and the meter spent. Main thread.

**Line 43**, before `bool CritPress(int a_hand, bool a_held);`:

From the input poll, for each hand's lower button (A on the right, X on the left), held or not: with bFire in VATS and the meter
full, the press of the hand [VATS] sCritHand names (the off hand's by default) arms the critical and is kept from the game until let go (true: not passed on). Otherwise false, and the press
goes on as it would. Input thread.

**Line 47**, before `bool CritTakes();`:

The one rule for when a lower button's press is taken for the critical (CritPress), as the route has it (Why::VatsCrit): bFire and
bFireCrit, VATS up with the trigger firing there, and the meter full or a critical banked. Any thread.

**Line 50**, before `bool CritArmed();`:

The critical armed by a press, the next shot in VATS not yet made. Any thread.
