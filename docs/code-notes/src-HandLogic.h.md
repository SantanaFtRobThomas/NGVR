# Comments from src/HandLogic.h

Every comment taken out of `src/HandLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

HandLogic.h - where the hands go: controllers into the game's space, two-bone arms, shots from a muzzle. No game types, so it's tested.

The arm solve follows the idea in FRIK's Skeleton::setArms (Fallout 4 VR Body, rollingrock and contributors, GPL-3.0): solve the elbow from the
triangle of the two bones, aim each bone's +x at the next joint and spread the wrist's roll down the forearm. NGVR's is simpler and written fresh.

**Line 23**, before `struct Xform`:

A transform as the game's scene graph has it: world point = t + r * (local point * s). Mat3 columns are the local axes in the parent.

**Line 33**, after `inline Xform Compose(const Xform& a, const Xform& b)`: b inside a

**Line 51**, before `inline Vec3 TrackToGame(const Vec3& a_tracking, float a_anchorYaw, float a_heading)`:

Tracking space turned into the game's, the way the head is: the room's forward (the anchor's yaw) lies along the player's heading.

**Line 57**, before `inline Vec3 GameToTrack(const Vec3& a_game, float a_anchorYaw, float a_heading)`:

And back: a direction in the game's space as tracking space has it.

**Line 64**, before `struct FromHead`:

A point from the headset in centimetres, along the headset's own right, up and forward. Tracking space in, in metres, with the headset's axes as columns.

**Line 74**, before `inline FromHead FromHeadLevelCm(const Vec3& a_head, const Mat3& a_headAxes, const Vec3& a_point)`:

The same with the head held level: the room's up (OpenVR's +y), and forward the head's turned about it only, so looking up or down
doesn't move a place behind the head. Straight up or down, the head's own axes.

**Line 87**, before `struct Facing`:

The laser sight's dot: square to the eye, the same size to it at any distance. a_degrees across.

**Line 115**, before `inline Mat3 FromEulerDegrees(float a_x, float a_y, float a_z)`:

Rotation from Euler degrees: pitch about x, then yaw about y, then roll about z, each about the axis as it then lies.

**Line 127**, before `inline Vec3 SolveElbow(const Vec3& a_shoulder, const Vec3& a_hand, float a_upper, float a_fore, const Vec3& a_hint)`:

The elbow of a two-bone arm. a_hint is the way the elbow should stick out; the result lies in the plane of the arm and the hint.
A hand out of reach gets a straight arm towards it; one nearer than the bones can fold gets the most folded arm.

**Line 143**, before `inline Mat3 RollX(const Mat3& a_rot, float a_radians)`:

a_rot turned about its own +x by a_radians.

**Line 151**, before `inline float RollBetween(const Mat3& a_from, const Mat3& a_to, int a_axis)`:

How far a_from has to roll about its +x to bring its a_axis (1 y, 2 z) closest to the same axis of a_to.

**Line 161**, before `struct LaunchAngles { float z = 0, x = 0; };`:

The angles the game's launch data wants for a direction: heading clockwise from north, and positive looking down (0x140efad10 in 1.11.240).

**Line 168**, before `inline Xform KickOf(float a_kick, float a_pitchDegrees, float a_back)`:

The gun kicking back in the hand, in the weapon node's axes (y along the barrel, x right): a_kick of 1 is a_pitchDegrees muzzle up and a_back
units towards you. It's only for show: the shot leaves along the barrel as the controller has it.

**Line 178**, before `inline Vec3 WristMove(const Xform& a_handOnGun, const Xform& a_drawnHand) { return Sub(a_handOnGun.t, a_drawnHand.t); }`:

[Hands] bTurnsAtWrist: how far to move a gun on its own axes so the hand its animation draws on it (a_drawnHand, the hand bone in the
gun's axes) lands where its controller has the hand (a_handOnGun, the same). Then that place, a_handOnGun's less the move, is what
HeldByTwo and KickAbout turn it about.

**Line 183**, before `inline Xform KickAbout(const Xform& a_kick, const Vec3& a_pivot)`:

[Hands] bTurnsAtWrist: a kick (KickOf) about a_pivot on the gun, in its axes, not the weapon node's origin. The pivot moves only by
the kick's push back.

**Line 192**, before `inline float StepKick(float a_kick, float a_added, float a_most, float a_dt, float a_seconds)`:

A shot adds a_strength, up to a_most; between shots it dies away, to about a third every a_seconds.

**Line 198**, before `inline float StepCurl(float a_now, float a_target, float a_seconds, float a_dt)`:

How a weapon sits on the controller: degrees (Rx(pitch) Ry(yaw) Rz(roll)), and metres in the controller's axes (x right, y up, z back).
A finger's curl goes from a_now towards a_target over about a_seconds. 0 = open, 1 = fist.

**Line 207**, before `inline float FingerCurl(float a_axis, bool a_touched, float a_onTouch)`:

How closed a finger should be from its control. Resting on the control holds it at a_onTouch, and the axis closes it the rest of the
way. The thresholds and the order of the thumb's controls follow FRIK's applyDynamicHandPose (Fallout 4 VR Body, GPL-3.0).

**Line 215**, before `inline float ThumbCurl(bool a_onA, bool a_onB, bool a_onStick, float a_curlA, float a_curlB, float a_curlStick)`:

The thumb has no axis: where it rests says how closed it is. A deliberate reach for A or B wins over resting on the stick.

**Line 223**, before `inline void ToEulerDegrees(const Mat3& a_m, float& a_x, float& a_y, float& a_z)`:

FromEulerDegrees backwards: y from the top right of the matrix, x and z from the rest of its row and column. Turned straight up or
down in y only x + z is fixed, and x is taken as 0.

**Line 238**, before `struct GripHold { Mat3 r; Vec3 t; };`:

A learned hold ([Reload] bLearnedHolds) as a turn and a move in the hand's axes, from its grip, which is in the controller's: a_c is
the controller's axes in the hand's. The grip moves in metres, the hold in units at kUnitsPerMetre: the hand's own size, not the world's.

**Line 248**, before `inline Grip GripFromHold(const Mat3& a_c, const GripHold& a_h)`:

And back: the grip that gives this hold.

**Line 260**, before `inline Grip TurnedGrip(const Grip& a_g, const Grip& a_delta)`:

The adjust mode's sticks for a thing's hold ([Grab] bSavedHolds): a_delta, AdjustGrip's change from no grip, turns a_g about the
controller's own axes and moves it along them. A thing can be held turned any way, and changing its angles themselves, as a gun's grip
does from near none, would lose a way to turn near a yaw of 90 degrees, where pitch and roll turn about the same axis.

**Line 273**, before `inline GripHold TurnedInHand(const GripHold& a_hold, const Mat3& a_c, float a_pitch, float a_yaw, float a_roll, const Vec3& a_pivot)`:

[Hands] fSwungTurnPitchDegrees, fSwungTurnYawDegrees, fSwungTurnRollDegrees: something swung turned in the hand, after its own hold
(a_hold: the weapon node's frame on the hand bone, sSwungHold's or the animation's). The turn is about the controller's own axes (a_c:
those axes in the bone's, as HoldFromGrip has them; pitch about its right, yaw about its up, roll about its length) and about a_pivot,
a point on the bone, which stays where it is.

**Line 285**, before `inline constexpr Vec3 kFistOnHand{ 5.28f, -2.16f, -0.37f };`:

The fist, on the right hand bone: where the game's own one-handed melee hold puts the weapon node (Knife, Machete and the rest, swh2), so
the middle of what the hand closes on. A two-handed weapon's node sits 32 units further along the same line.

**Line 305**, before `inline bool FormIdFromNodeName(std::string_view a_name, std::uint32_t& a_out)`:

The base form's id, from the name the game gives a weapon's root node: "Weapon  (00004822)".

**Line 321**, before `inline std::string WeaponKey(std::string_view a_plugin, std::uint32_t a_localId)`:

A weapon's name in the saved file, which holds whatever the load order does. Lower case, as the INI reader's sections are.

**Line 332**, before `inline constexpr std::array<std::string_view, 4> kGripFileKeys{ "sgrip", "smagazine", "sround", "sbreech" };`:

The keys the saved-grips file's writer makes itself, in lower case (Hands.cpp SaveGrips).

**Line 335**, before `inline std::map<std::string, std::vector<std::string>> KeptGripFileLines(std::string_view a_text)`:

The saved-grips file's other settings, by section in lower case, each line as it was and in the file's order: another tool's keys, such
as magpose's sMagazineRight, sMagazineFingers and sMagazineFingersRight, so the writer puts them back. Lines are read as config::Values
reads them: a comment starts at ';' or '#' at the start or after a space. Comment lines and settings before the first header aren't kept.

**Line 363**, before `inline Grip AdjustGrip(Grip a_g, float a_leftX, float a_leftY, float a_rightX, float a_rightY, bool a_alt, float a_dt, float a_degreesPerSecond, float`:

One frame of adjusting. Right stick: pitch and yaw, or with a_alt, roll. Left stick: right and up, or with a_alt, back.

**Line 379**, before `struct TwoHandSettings`:

Two hands on a gun. The off hand's grip takes hold within reach of the barrel, and the gun then turns about the main hand to keep that
point of the barrel in the off hand, the least it can, so the main hand's roll stays.

**Line 385**, after `float seconds = 0.08f;`: to swing to the hold and back

**Line 386**, after `bool  toggle = false;`: a press takes hold and the next lets go, instead of holding the grip

**Line 390**, before `struct HeldBounds { Vec3 lo, hi; };`:

[Hands] bTwoHandReachBox: the box round every point of what's held, on the gun's frame (x right, y along the barrel, z up).

**Line 392**, before `inline float OffBox(const Xform& a_gun, const HeldBounds& a_box, const Vec3& a_point)`:

How far a point is from that box, 0 inside it.

**Line 406**, after `bool  atPlace = false;`: taken at the weapon's own place ([Hands] sTwoHandGrips)

**Line 409**, before `struct GripPlace { Vec3 a{}, b{}; };`:

[Hands] sTwoHandGrips: a weapon's own place for the off hand, a point (a == b) or a stretch from a to b, on the gun's frame.

**Line 411**, before `struct PlacePoint { float away; Vec3 on; };`:

The nearest point of the place to a_local (on the gun's frame), and how far it is.

**Line 422**, before `struct BarrelPoint { float away, along; };`:

How far a point is from the barrel, and how far along it the closest place is. a_length is the barrel's.

**Line 432**, before `inline void StepTwoHand(TwoHand& a_two, bool a_grip, const Xform& a_gun, float a_length, const Vec3& a_palm, float a_dt, const TwoHandSettings& a_s,`:

a_box: [Hands] bTwoHandReachBox, the box round what's held, or null. A palm out of reach of the barrel's line but in reach of the box,
at least boxLeast along the barrel, takes hold where it is on the gun: the gun doesn't turn as the hand closes on it. The Junk Jet's
sides are 20 units from its barrel, out of the line's reach (the user's weapon test, 2026-11-22: "twohand grip detection is flaky").
a_place: [Hands] sTwoHandGrips, this weapon's own place for the off hand on the gun's frame, or null. A press in reach of it takes hold
there, at its nearest point, before the barrel's line or the box: the Minigun's left rear grip is beside the gun hand, off both.

**Line 467**, before `using LinePoint = PlacePoint;`:

[Hands] bTwoHandMelee: two hands on something swung (HIGGS row 7). Its line, a_a to a_b on its frame (a handle, a sledgehammer's from
below the hand to past its head), is what the off hand takes hold of, anywhere along it at least a_least from the frame's origin, the
main hand, so the turn is well defined. The weapon then turns about the main hand as a gun does (HeldByTwo).

**Line 494**, before `struct LaserHide { bool hidden = false; int without = 0; };`:

[Laser] bHideWeaponInMenus and the rest: the weapon hidden the first frame a laser shows, and shown again only once none has for
a_frames frames running. The panel's laser is worked out on the render thread, so a frame can read it between its reset and its
setting; one frame without it doesn't flash the weapon back.

**Line 505**, before `inline Xform FitInto(const Mat3& a_r, const Vec3& a_middle, float a_half, const Vec3& a_at, float a_size)`:

[Pipboy] bTapeSnaps: a thing put where another sits, turned as it is and the same size, on their common frame. a_middle and
a_half are the thing's own middle and half its box's diagonal on its own axes; a_at and a_size the other's middle and half
diagonal on the frame, a_r the other's turn there. The thing's middle lands on a_at.

**Line 517**, before `inline Xform Blend(const Xform& a, const Xform& b, float a_t)`:

Part of the way from a to b: the place along the line, the turn by the shorter arc. a_t 0 is a, 1 is b.

**Line 529**, before `struct KeptHold`:

[Hands] fGunHoldMostUnits: the animation's hold of the weapon against the hand, or the last one that was near. The gun hand is placed
from the gun through this hold. As a Pip-Boy closes the game brings the gun back from out of sight, its node about 200 units from the
hand, and the hand swept in to the gun from 2.8 m away (the user's F10 and iTraceAfterPause, 2026-11-08). A hold farther than
a_mostUnits isn't the hand holding it. 0 or less: always the animation's.
[Hands] fGunHoldEaseSeconds: once the animation's hold is near again, the hand goes over to it from the kept one in this time, not
at once: in run pbe5 it came back at 13.4 units against the kept 7.4, and the hand jumped 15 units in a frame.

**Line 537**, after `Xform hold;`: the one last used

**Line 538**, after `Xform from;`: the one the going over started from

**Line 542**, before `inline Xform NearHold(const Xform& a_live, KeptHold& a_kept, float a_mostUnits, float a_easeSeconds, float a_dt, bool a_keep = false)`:

a_keep ([Reload] bHammerHoldStill, after a shot) passes over the live hold as a far one is, whatever a_mostUnits; with a_mostUnits off,
the live one is still kept for it, and the going back over to the animation's eases as it does here.

**Line 564**, before `inline bool OnTheGun(const Xform& a_handInWeapon, float a_length, float a_most)`:

Whether the game's own hold for the off hand is on the gun: within a_most of the barrel's line, in the weapon's axes (the barrel along
+y from the weapon's origin, a_length long).

**Line 571**, before `inline Xform HeldByTwo(const Xform& a_gun, const TwoHand& a_two, const Vec3& a_palm, const Vec3& a_pivot = {})`:

The gun as two hands hold it: turned so the place the other hand took points at its palm, about a_pivot on the gun (in its axes;
its origin when left out). [Hands] bTurnsAtWrist passes the gun hand's wrist, so that hand stays where its controller has it and
only the wrist bends; about the weapon node's origin, the hand swung round a point 7 to 9 units in front of the wrist. For a gun,
[Hands] bTwoHandTurnsAtGrip passes the controller's gun point instead (Hands.cpp TwoHandPivot), as before 3 December.

**Line 596**, before `struct Carry`:

[Hands] bOffHandCarries, ROCK's detach into a support-hand carry (its idea, none of its code): with both hands on a gun, a press of the
gun hand's grip lets go with that hand, and the other hand carries the gun as it was held, so the gun hand is free to work a bolt.
A press of the gun hand's grip back at the gun's grip takes it again; the other hand letting go gives it back too.

**Line 602**, after `bool  gripWas = false;`: the gun hand's grip, last time

**Line 608**, before `inline CarryStep StepCarry(Carry& a_c, bool a_enabled, bool a_both, bool a_gunGrip, bool a_inRetake, float a_dt, float a_seconds)`:

a_both: both hands on the gun (TwoHand::on); a_gunGrip: the gun hand's grip; a_inRetake: that hand's palm where it takes the gun back
(InRetake). On kTaken the caller sets gunInOff from the gun as it's drawn.

**Line 635**, before `inline bool InRetake(const Xform& a_gun, const Vec3& a_gripOnGun, const Vec3& a_palm, float a_reach, float a_radius)`:

Whether a palm is where it takes the gun back: within a_reach of the gun's grip along the gun's own x, either side, and within a_radius
of that line. ROCK's two cylinders from the grip, one each side. a_gripOnGun is the grip in the gun's axes.

**Line 645**, before `inline Xform CarriedGun(const Xform& a_held, const Xform& a_offController, const Carry& a_c)`:

The gun as it's drawn: carried by the other controller, or on its way back from it to a_held, as two hands or one hold it.

**Line 654**, before `inline std::array<Mat3, 3> ReachTurns(std::array<Vec3, 3> a_joints, Vec3& a_tip, const Vec3& a_goal, int a_passes, float a_maxDegrees)`:

[Reload] bHammerThumbStroke: a finger's three joints (a_joints, world places, base first) turned so its tip comes to a_goal, by
cyclic coordinate descent: each pass turns the last joint, then the one before, then the base, each the least turn that points the
tip from it at the goal, no more than a_maxDegrees a turn. Returns each joint's world turn, about the joint, as it applies to that
joint's bone (a joint's turn carries those after it); a_tip ends where the tip went. A goal past the straight finger's reach leaves
it pointed at the goal.
