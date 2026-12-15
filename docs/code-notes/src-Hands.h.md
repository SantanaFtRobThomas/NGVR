# Comments from src/Hands.h

Every comment taken out of `src/Hands.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

Hands.h - the first-person arms and weapon on the controllers, and shots from the muzzle.

**Line 16**, before `void InstallHooks();`:

Hooks the weapon's launch. Before the game's first frame.

**Line 19**, before `void OnGameData();`:

When the game's forms have loaded: [Hands] bViewRecoil.

**Line 22**, before `void KeepOutOfPrefs(RE::Setting* a_setting);`:

Before NGVR changes one of the game's settings in memory: the value it has now is what Fallout4Prefs.ini gets when the game writes it. Any thread.

**Line 25**, before `std::string FormKey(const RE::TESForm* a_form);`:

A form as the INIs name it, plugin|id (WeaponKey's): the id within a light plugin's 12 bits or a full plugin's 24. Empty for a
form with no file (one made at run time).

**Line 28**, before `void InstallPrefsGuard();`:

The hook that does that, at plugin load: the game can write its prefs before GameDataReady.

**Line 31**, before `bool Adjusting();`:

Adjusting a weapon's grip with the sticks, or NGVR's menu open ([Menu]), or a button pressed for either still down: the game gets
nothing from the controllers meanwhile.

**Line 34**, before `std::uint32_t ShotsFired();`:

The player's gun shots so far, as the launch hook sees them. Any thread.

**Line 36**, before `void AskToAdjust();`:

Starts adjusting the drawn weapon's grip on the next update, as the hold does: NGVR's menu's button.

**Line 39**, before `bool WorldHead(Xform& a_out);`:

Where the headset is in the world, from its pose as it is now: the camera root's place, and its axes as the game's, x right, y up,
z back. Any thread. False if there's no head pose or it isn't in play.

**Line 43**, before `bool WorldHand(int a_side, Xform& a_out);`:

Where a hand's bone is in the world, from the controllers as they are now. Any thread. False if the hand isn't tracked or it isn't in play.

**Line 46**, before `bool FingerTipInHand(int a_side, math::Vec3& a_out);`:

[Workshop] bPalette's poke: the drawn forefinger's tip ([Grab] fFingerTipUnits past its last joint) in its hand bone's frame, in the
bone's units, as NGVR last posed that hand's fingers. Any thread. False when NGVR hasn't posed them in the last quarter second
([Hands] bFingers off, or a gun's animation has them).

**Line 50**, before `bool KnuckleInHand(int a_side, math::Vec3& a_out);`:

The front of the middle finger's knuckle, a finger's thickness ([Grab] fFingerRadiusUnits) out from its second joint: where a
ring hooked on it shows ([Throw] bPinInFingers). As FingerTipInHand otherwise.

**Line 54**, before `math::Vec3 ViewShift();`:

[Physics] bHandsAtView: what WorldHand and WorldWeapon add to the camera root's place, so that what's called from the camera's update
before the headset places the camera (physics, grab, melee, reload, workshop) has the hands where they're drawn. Nothing with it off.

**Line 57**, before `math::Vec3 DrawnShift();`:

The rest of the way: what takes WorldHand's and WorldWeapon's places to where the hands are drawn, the headset's root against the
game's, with [Physics] bHandsAtView off (8.5 units in height with the fake headset, Reload.cpp's ej2 and ej3); nothing with it on,
since ViewShift has it in them already. From the camera's update, as ViewShift.

**Line 62**, before `bool GameMoveFromHead(const math::Vec3& a_move, FromHead& a_out);`:

A move in first-person space as the headset's right, up and forward in the room's centimetres: how far a hand has to go to make it,
which is where a fake hand ([Debug] sFakeInput) has to be put. False without a head pose. Any thread.

**Line 66**, before `bool WorldPointing(int a_side, math::Vec3& a_from, math::Vec3& a_along);`:

The line a hand points along, the way the activate pick goes with no gun in that hand: from a_from, in the world, along the unit a_along. Any thread. False if it isn't tracked.

**Line 69**, before `struct WeaponLine`:

What's in the right hand, as a line from a to b on the frame WorldWeapon gives, in units. serial goes up each time it's measured again.

**Line 75**, before `std::shared_ptr<const std::vector<std::vector<math::Vec3>>> parts;`:

[Physics] bWeaponShape: every point of each of its meshes, on the same frame; none without the setting.

**Line 79**, before `bool WorldWeapon(Xform& a_out, WeaponLine& a_line);`:

Where what's in the right hand is in the world, from the controllers as they are now. Any thread. False if nothing's out.

**Line 82**, before `bool WorldMuzzle(math::Vec3& a_from, math::Vec3& a_along);`:

The line a shot leaves the drawn gun along, as [Hands] bAimFromMuzzle aims it: from its muzzle, along its barrel (a unit), in the
world, from the controllers as they are now. Any thread. False with no gun drawn, or no muzzle seen on it since it was.

**Line 86**, before `bool HeldBox(math::Vec3& a_lo, math::Vec3& a_hi);`:

[Stereo] bBorrowEdgeParts: the box round every point of what's in the hand, on the weapon node's own frame. False if it hasn't been
measured, or the setting's off. Any thread.

**Line 90**, before `bool DrawnWeaponAt(math::Vec3& a_out);`:

Where the weapon's node was last drawn, in the world, for logs. False if nothing's drawn. Any thread.

**Line 93**, before `void NoteBeamsAtEye(int a_eye);`:

Called as eye a_eye (0 left, 1 right) is about to be drawn. [Hands] bWeaponLightsFollow: puts the held weapon's lights at the drawn
weapon, as the eye's render copies their place. [Hands] bPlaceBeams with bLogShots: for a while after each shot, each live beam's
distance from the drawn muzzle.

**Line 98**, before `bool GunOut();`:

A gun is out.

**Line 101**, before `bool PickPoint(math::Vec3& a_world);`:

Where the hand's pick (what you'd activate) last met something within 500 units, in the game's world; false if nothing.

**Line 103**, before `std::uint32_t PickRef();`:

What the game's pick last met to activate, either hand's, as its handle's value; 0 if nothing.

**Line 106**, before `bool TrackFromWorld(const math::Vec3& a_world, math::Vec3& a_track);`:

A point in the game's world in tracking space, metres, as the last frame's eyes had it; false before the first frame.

**Line 108**, before `bool WorldFromTrack(const math::Vec3& a_track, const math::Vec3& a_trackDir, math::Vec3& a_world, math::Vec3& a_worldDir);`:

The other way: a line in tracking space, a point in metres and a direction, in the game's world, in units.

**Line 111**, before `bool SwungOut();`:

Something swung is out, such as a bat or a knife.

**Line 114**, before `bool FistsOut();`:

Bare fists are out: drawn, with nothing in the weapon node.

**Line 117**, before `bool BipodOwnsClick();`:

[Physics] bBipod: the gun's barrel rests on something or the gun's latched there, so the gun hand's lone stick click is the bipod's
and doesn't reach the game; and that click, told from Input.cpp's poll as it starts.

**Line 122**, before `void StickBlade(const stab::Pin& a_pin, RE::NiAVObject* a_node);`:

[Melee] bStab: a blade stuck in a_node (part of someone's body) as a_pin has it, from the game's thread at the blow. The hands hold
it there until it's pulled out (StabLogic.h). BladeStuck: while it's in, or on its way back to the hand. Any thread.

**Line 126**, after `float BladeDepthShare();`: [Melee] bStab: how far the stuck blade is in, a share of its most; -1 with none in

**Line 128**, before `bool LeftGripOnGun();`:

The left hand is near a drawn gun's barrel or holding it, so its grip is for the gun, and doesn't go to the game.

**Line 130**, before `int PickHand();`:

[Activate] sHand's hand, or with bEitherHand the one whose line the game's pick met something on last (0 left, 1 right; -1 the
head's). Any thread.

**Line 133**, before `bool PickFound();`:

With [Activate] bEitherHand: this frame's pick met something to activate. Any thread.

**Line 135**, before `bool OtherHandsRef(std::uint32_t& a_handle);`:

[Activate] bBothPrompts: while sHand's line has the game's pick, what the other hand's line meets, if it's something else: its
handle's value (an ObjectRefHandle's). Any thread.

**Line 138**, before `bool GameHandsRef(std::uint32_t& a_handle, int& a_side);`:

[Activate] bCardPrompt: what the game's own pick met at a pick in the last quarter second, and on which hand's line (0 left, 1
right; -1 the head's). Any thread.

**Line 142**, before `bool Carried();`:

[Hands] bOffHandCarries: the other hand carries the gun, the gun hand being off it (HandLogic.h, Carry). Any thread.

**Line 144**, before `bool InRetakeZone();`:

And the gun hand's palm is where a press of its grip takes the gun back (InRetake), so the press isn't a bolt's. Any thread.

**Line 146**, before `bool GunGripTaken();`:

The gun hand's grip is the carry's, both hands being on the gun or the other carrying it, so it doesn't go to the game. Any thread.

**Line 149**, before `bool WristOnTwoHands(float& a_downDegrees);`:

Both hands hold the gun, and how far the gun hand's wrist has turned down from the gun since they took hold, in degrees (up is
negative): [Reload] bWorkLever's stroke. False with one hand on it.

**Line 152**, before `bool PalmBackOnTwoHands(float& a_backUnits);`:

Both hands hold the gun, and how far the off palm has come back towards the gun hand since they took hold, in game units (away is
negative): [Reload] bWorkPump's stroke. False with one hand on it.

**Line 156**, before `Xform GunInHand(int a_side);`:

How a hand holds a gun by its grip: the gun's frame in the hand bone's, as the animation's ready pose has the right hand, the left
mirrored. Any thread.

**Line 160**, before `Xform MagazineHold();`:

[Reload] bLearnedHolds: how a magazine for the weapon in hand sits in the left hand, as a turn about its top and a move, in the hand
bone's axes, from where bHeldInGrip puts it. Saved by the adjust mode with a magazine in the hand; none is no change. Any thread.

**Line 164**, before `math::Mat3 ControllerAxesInHand(int a_side);`:

That controller's axes in its hand bone's, as the hand is put on its controller: a hold kept as a Grip in the controller's axes
(HandLogic.h, HoldFromGrip) becomes a turn and a move in the bone's. Any thread.

**Line 168**, before `Xform RoundHold();`:

[Reload] bLearnedHolds with bSingleRounds: the same for a round in the left hand, a turn about the round's origin and a move, from
where the reload puts it. Saved by the adjust mode with a round in the hand. Any thread.

**Line 172**, before `bool AdjustingMagazine();`:

The adjust mode has the held magazine or round, so letting go of the left grip doesn't drop it. Any thread.

**Line 174**, before `void SetMagazineHoldFrom(const Xform& a_hold);`:

[Reload] bLearnByHand: the magazine's hold set so that it sits at a_hold, a turn and a move in the bone's axes of the hand that isn't
the gun's, as MagazineHold gives them.

**Line 177**, before `bool LearningByHand();`:

The magazine's hold is being learned by hand ([Reload] bLearnByHand), and with the gun hidden.

**Line 181**, before `bool SavedBreech(const std::string& a_key, std::string& a_text, bool* a_fromPatch = nullptr);`:

[Reload] bLearnBreeches: a weapon's sBreech in NGVR-Weapons.ini, by plugin|id, as text (ReloadLogic.h's ParseBreech reads it). Any thread.

**Line 183**, before `bool SavedWeaponValue(const std::string& a_key, std::string_view a_name, std::string& a_value);`:

A setting in a weapon's section of NGVR-Weapons.ini kept as written (magpose's: sSwungHold, sThrowHold), by name, case aside. Any thread.

**Line 186**, before `mirror::Plane MirrorPlaneOf(RE::NiAVObject* a_root, const RE::NiAVObject* a_top, int& a_meshes);`:

[Hands] bMirrorByShape: the plane the model under a_root is the same either side of (MirrorLogic.h), on a_top's frame, a_top's own
place left out, from the meshes it draws: none culled, skinned or drawn by an effect shader (a flame). Its x when none can be read.
a_meshes: how many were read. Where the game keeps models still, as their points are read.

**Line 191**, before `void SaveBreech(const std::string& a_key, const std::string& a_name, const std::string& a_text);`:

Keeps a learned sBreech for a weapon and writes NGVR-Weapons.ini with it. Render thread, as the adjust mode saves.

**Line 194**, before `void SteadyHands(Frame& a_frame);`:

[Hands] bHandDamping: steadies the controllers' poses in a frame just read from the headset, before anything else reads it. Once a frame.

**Line 197**, before `void Update(const Frame& a_frame);`:

Lays the first-person skeleton under the head and the hands on the controllers, for this frame's picture. Call before the eyes are rendered.

**Line 200**, before `struct Targets`:

Where this frame's head and hands are, in first-person space, for the body. Render thread.

**Line 209**, after `arm::wrist::Limit wrist[2];`: [Hands] fTwoHandWrist*MostDegrees as each hand had them (PoseArm's a_wrist)

**Line 213**, before `void LayArmsOnBody(const bool a_has[2], const math::Vec3 a_shoulder[2], const math::Vec3 a_elbow[2], const float a_forearm[2]);`:

Lays this frame's first-person arms along the body's: from its shoulder (a_shoulder) and elbow (a_elbow), first-person space, to the same hands.
Each arm is otherwise solved from its own skeleton's shoulder, and the two forearms show side by side when you look down at yourself.
Call after Update, on the same thread, once the body's arms are posed. a_has says which arms to lay. a_forearm is each body arm's
ForearmLength, for [Body] bFirstPersonForearmKeepsLength.

**Line 219**, before `bool FirstPersonHead(float a_out[3]);`:

True when Update has posed the skeleton this frame: the first-person camera then belongs at the head, in a_out (first-person space).

**Line 221**, before `const char* UpdateExit();`:

[Debug] iTraceAfterPause: how the last Update ended, "placed" or why not.

**Line 223**, before `void HoldTrace(float& a_live, float& a_used);`:

[Debug] iTraceAfterPause: how far from the gun hand the animation's hold of the weapon was at the last capture, and the hold used
([Hands] fGunHoldMostUnits), in units.
