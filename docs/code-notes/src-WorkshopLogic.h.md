# Comments from src/WorkshopLogic.h

Every comment taken out of `src/WorkshopLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

WorkshopLogic.h - [Workshop]'s pure logic: the placement statuses and which of them place in red lets through. No game types, so
tests/WorkshopTests.cpp can check it.

**Line 19**, before `inline constexpr std::array<std::string_view, 14> kStatusNames{ "NoEditItem", "Valid", "Floating", "Intersecting", "TerrainOnly", "Water",`:

The placement solver's status byte takes RE::Workshop::PlacementStatusValue's values (docs/BASE-BUILDING.md has where each is
written). Named here as [Workshop] sPlaceInRedReasons names them.

**Line 30**, before `inline bool CanLetThrough(int a_status)`:

Wires have a test of their own that place in red doesn't reach, and the timer is the game's pause between placings, not a reason
the spot is wrong: none of them can be let through, nor NoEditItem and Valid, which aren't refusals.

**Line 37**, before `inline std::uint32_t ReasonsOf(std::string_view a_list, std::vector<std::string>* a_ignored = nullptr)`:

[Workshop] sPlaceInRedReasons as a mask with bit N for status N: names matched without regard to case, spaces trimmed. Names that
aren't statuses, or are statuses that can't be let through, go in a_ignored if it's given.

**Line 68**, before `inline int StatusAfterSolver(int a_status, bool a_on, std::uint32_t a_mask) { return a_on && Lets(a_mask, a_status) ? kValid : a_status; }`:

What the solver's status becomes at the end of its frame, before the game publishes it: Valid if place in red is on and lets
the reason through, else as it was. The highlight is chosen earlier, so a spot let through stays red.

**Line 72**, before `inline int TestRefusal(int a_before, int a_after, int a_solver)`:

Why PlaceCurrentReference's own test said no. It writes OutsideBuildArea, TerrainOnly or Water itself when one of those is why
(a_after differs from a_before); otherwise it read the solver's floating and intersecting flags for the item being placed, so
the reason is the solver's status this frame, before any override. -1 when neither says: nothing to let through.

**Line 82**, before `struct Step`:

---- The stick on what's held ([Workshop] fRotateSpeed, bRotateFine, bStickPushPull) ----

**Line 84**, before `struct Step`:

One call of one of the game's own stepping functions: its rotate (fItemRotationSpeed degrees times an amount it caps at 1) or its
push and pull (fItemHoldDistantSpeed units times an amount), made to move a_perSecond times the stick's push each second.
a_cap 0: no cap. a_positive is the stick's sign.

**Line 100**, before `inline float TurnSpeed(bool a_fine, float a_coarse, float a_fineSpeed) { return a_fine ? a_fineSpeed : a_coarse; }`:

How fast the stick turns what's held, in degrees a second at full push: the fine speed while bRotateFine is on, else fRotateSpeed.
0 is the game's own, through its triggers.

**Line 104**, before `struct Split`:

With bStickPushPull the stick's longer axis wins, as FO4VR's stick does (|x| over |y| rotates, else push and pull), so a push on a
slant doesn't do both.

**Line 116**, before `inline bool StepStickKept(bool& a_kept, bool a_active, float a_x, float a_y, float a_release)`:

While the stick works what's held it presses nothing else, and stays so until it's back near the middle: a grip let go with the
stick still over mustn't press the d-pad. a_active: it works what's held this poll. Returns whether it's kept from the rest.

**Line 124**, before `struct LineSmoother`:

---- The pointing line, steadied ([Workshop] fSmoothSeconds, fSmoothResetUnits) ----

FO4VR averages the point it holds the item at over its last 10 frames, and starts again when that point moves more than 6 units
from the newest (fWorkshopPlacementMinDistanceThreshold:VRInput, uiWorkshopPlacementMaxRememberedPositions; its solver at
0x1401fefba in 1.2.72). Here the line itself is averaged over a time, so every caller of ContextData gets one line: a_from and
a_along averaged, a_along made unit again. The held point, for the restart, is a_from + a_along * a_distance. One sample a
tracking frame (a_frame, the controllers' serial): several callers in one frame get the same answer and add nothing, and a hand
held still still adds its sample each frame, so a step from it is eased in.

**Line 172**, before `inline std::vector<float> StepList(std::string_view a_list, const std::vector<float>& a_fallback)`:

---- Nudge mode ([Workshop] bNudge, sNudgeSteps, sNudgeTurnSteps, sNudgeFrame; docs/BASE-BUILDING.md) ----

**Line 174**, before `inline std::vector<float> StepList(std::string_view a_list, const std::vector<float>& a_fallback)`:

A list of steps, comma separated, kept in the order given: each a positive number, with spaces round it allowed; anything else
is left out. Nothing usable in it gives a_fallback.

**Line 193**, before `inline constexpr std::string_view kNudgeStepsDefault = "1,5,10,25,50", kNudgeTurnStepsDefault = "1,5,15,45,90";`:

The settings' own defaults, for a list with nothing usable in it.

**Line 196**, before `inline float NudgeStep(std::string_view a_list, std::string_view a_default, int a_index)`:

The step a_index picks from a_list (StepList, with a_default's in its place if it has none), the last one past its end.

**Line 203**, before `inline int NextNudgeStep(std::string_view a_list, std::string_view a_default, int a_index)`:

The index after a_index in a_list, round to 0 after the last.

**Line 210**, before `enum class NudgeFrame { World, Player, Object };`:

Which way a nudge's X, Y and Z point.

**Line 225**, before `inline math::Vec3 NudgeAxis(NudgeFrame a_frame, int a_axis, float a_playerHeading, float a_objectYaw)`:

The way a nudge along a_axis (0 X, 1 Y, 2 Z) moves, a unit vector in the world. World: the world's own axes. Player: X to the right
of the player's heading, Y along it. Object: the same about the held thing's yaw. Z is up in all three, as the game turns things
about up only. Headings are the engine's: radians clockwise from north, the world's +Y, so a heading h faces (sin h, cos h, 0) and
its right is (cos h, -sin h, 0).

**Line 237**, before `struct NudgeAction`:

What a nudge asks: a move along an axis, a turn about one, a drop to the floor, or the next step, turn step or frame. Its name is
what `ngvr.nudge` and the wheel use: +x -x +y -y +z -z, +pitch -pitch +roll -roll +yaw -yaw, drop, step, turnstep, frame.

**Line 242**, after `int axis = 0;`: Move: 0 X, 1 Y, 2 Z. Turn: 0 pitch (the angle's x), 1 roll (its y), 2 yaw (its z)

**Line 264**, before `inline constexpr std::string_view kNudgeButtonsDefault =`:

The nudge wheel's buttons ([Workshop] sNudgeButtons): the nudges' names and place, comma separated, in the wheel's order from twelve
o'clock clockwise, seven a page. Each kept once, lower case; names that aren't one are left out, and *a_ignored gets them. Nothing
usable: the default.

**Line 289**, before `inline std::string NudgeButtonLabel(std::string_view a_name)`:

A button's name on the wheel: "+X", "-Yaw", "Step", "Turn step", "Frame", "Drop", "Place".

**Line 310**, before `struct SwitchName { std::string_view key, label; };`:

[Workshop]'s switches, as the quick menu's Workshop section and the off-hand palette show them: the key and its label.

**Line 315**, before `inline const SwitchName* SwitchNamed(std::string_view a_key)`:

The switch with this key, in any case, with or without its b; nullptr for none.

**Line 326**, before `inline constexpr std::string_view kPaletteButtonsDefault = "bPlaceInRed,bRotateFine,bObjectSnap,bNudge";`:

[Workshop] sPaletteButtons: the off-hand palette's buttons, top to bottom, as the switches' keys. Each once; at most eight; names
that aren't a switch go to a_ignored. Nothing usable is the default.

**Line 350**, before `inline math::Vec3 LiftedLine(const math::Vec3& a_along, float a_lift, float a_limit)`:

[Workshop] bPushAlongGround: a_along lifted by a_lift radians (negative lowers it) in its own upright plane, its pitch kept within
a_limit of level. Straight up or down has no plane to turn in, so it's left as it is. z is up.

**Line 362**, before `inline std::optional<float> HeadingOfLine(const math::Vec3& a_along)`:

[Workshop] sFacing=pointer: the heading of the line a_along, as the engine has headings (radians clockwise from +y, 0 to 2 pi), for
the placement's facing; none when the line's within about 3 degrees of straight up or down, which has no heading to speak of.

**Line 374**, before `inline float LiftToHold(float a_height, float a_hold, float a_pitchDown, float a_margin)`:

The lift that raises the point a_hold along a line a_pitchDown radians below level, starting a_height above what's held, to a_margin
above it: 0 if it's that high already.

**Line 383**, before `enum class TwoMode { General, Spawn, Carry };`:

---- [Workshop] bTwoModes ----

Two ways to be in workshop mode (the user's design, 2026-11-12). General: you walk and turn as in play, the laser shows what the
pointing hand meets, that hand's trigger takes it up to move (the game's Select, the pad's A) and its A scraps or stores it. Spawn:
the build menu on the hands, the off hand's stick steps it (the pad's d-pad), what's held follows the pointing hand, whose stick turns
it (across) and pushes it off or brings it near (up and down), and the off hand's trigger places it (the pad's A). A grip held on
either hand gives the sticks back to walking and turning while it is. NGVR keeps only whether the menu's wanted; something held with
the menu not wanted (taken up in General) has Spawn's controls without the menu: Carry. It ends as what's held is put down.

**Line 401**, before `enum class TriggerHand { None, Off, Pointing };`:

Whose trigger is the pad's A, tapped as it's pulled.

**Line 404**, before `struct TwoModeRoute`:

What each control does in a mode. a_holding: the game holds something to place. a_gripBack: a grip's held. a_pointing: the game's
pick has something (what A would take up, and what scrap or store would act on); with nothing there the pad's A would build the
menu's item instead, so General's trigger and A do nothing then.

**Line 409**, after `bool        browse = false;`: the off hand's stick steps the menu

**Line 410**, after `bool        work = false;`: the pointing hand's stick turns and pushes what's held

**Line 412**, after `bool        buttonA = false;`: the pointing hand's A scraps or stores what's pointed at

**Line 413**, after `bool        menu = false;`: the build menu's pieces on the hands

**Line 415**, before `inline TwoModeRoute TwoModeRouteOf(TwoMode a_mode, bool a_holding, bool a_gripBack, bool a_pointing, bool a_placeWithPointing = false)`:

a_placeWithPointing: [Workshop] bPlaceOnPointingTrigger, Spawn's and Carry's place on the pointing hand's trigger, not the off hand's.

**Line 431**, before `struct ModeTap`:

The off hand's upper button tapped: Spawn goes to General, letting go of a new piece held (the game's B); Carry goes to General, what
was taken up going back where it was (the game's B again); General goes to Spawn.

**Line 444**, before `struct TapOrHold`:

A button's press told apart: let go before a_hold seconds it's a tap (1, as it's let go), held that long a hold (2, once, as it
passes). a_hold 0 or less: every press is a tap, as it goes down.

**Line 465**, before `enum class SupplyControl { None, Lower, Click };`:

[Workshop] sSupplyLineControl: which of the off hand's controls is the pad's RB with bTwoModes (the game's SUPPLY LINE and TAG FOR
SEARCH), by name, any case: its lower button (the Quest's X for the right-handed), which the workshop gives the game's SCRAP, as
the pointing hand's A does; its stick click, play's Sprint there; or none.

**Line 480**, before `enum class PointedAction { None, Scrap, Store };`:

[Workshop] sGeneralTapA and sGeneralHoldA: what the pointing hand's A does to what's pointed at in General, by name, any case.

**Line 497**, before `inline bool StickHandOver(bool& a_ours, bool a_want, float a_x, float a_y, float a_release)`:

A stick goes over to what the mode wants of it only once it's near the middle, so a push begun for one thing (walking) never does the
next (stepping the menu) as a grip's let go or the mode changes. a_ours: the workshop has it. Returns true while it's kept from both,
till it's back.
