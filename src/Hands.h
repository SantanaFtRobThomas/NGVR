#pragma once
// Hands.h - the first-person arms and weapon on the controllers, and shots from the muzzle.
#include "Headset.h"
#include "HandLogic.h"
#include "MirrorLogic.h"
#include "WristLogic.h"

#include <memory>
#include <vector>

namespace RE { class Setting; class TESForm; }
namespace ngvr::stab { struct Pin; }

namespace ngvr::hands
{
    // Hooks the weapon's launch. Before the game's first frame.
    void InstallHooks();

    // When the game's forms have loaded: [Hands] bViewRecoil.
    void OnGameData();

    // Before NGVR changes one of the game's settings in memory: the value it has now is what Fallout4Prefs.ini gets when the game writes it. Any thread.
    void KeepOutOfPrefs(RE::Setting* a_setting);

    // A form as the INIs name it, plugin|id (WeaponKey's): the id within a light plugin's 12 bits or a full plugin's 24. Empty for a
    // form with no file (one made at run time).
    std::string FormKey(const RE::TESForm* a_form);
    // The hook that does that, at plugin load: the game can write its prefs before GameDataReady.
    void InstallPrefsGuard();

    // Adjusting a weapon's grip with the sticks, or NGVR's menu open ([Menu]), or a button pressed for either still down: the game gets
    // nothing from the controllers meanwhile.
    bool Adjusting();
    // The player's gun shots so far, as the launch hook sees them. Any thread.
    std::uint32_t ShotsFired();
    // Starts adjusting the drawn weapon's grip on the next update, as the hold does: NGVR's menu's button.
    void AskToAdjust();

    // Where the headset is in the world, from its pose as it is now: the camera root's place, and its axes as the game's, x right, y up,
    // z back. Any thread. False if there's no head pose or it isn't in play.
    bool WorldHead(Xform& a_out);

    // Where a hand's bone is in the world, from the controllers as they are now. Any thread. False if the hand isn't tracked or it isn't in play.
    bool WorldHand(int a_side, Xform& a_out);

    // [Workshop] bPalette's poke: the drawn forefinger's tip ([Grab] fFingerTipUnits past its last joint) in its hand bone's frame, in the
    // bone's units, as NGVR last posed that hand's fingers. Any thread. False when NGVR hasn't posed them in the last quarter second
    // ([Hands] bFingers off, or a gun's animation has them).
    bool FingerTipInHand(int a_side, math::Vec3& a_out);
    // The front of the middle finger's knuckle, a finger's thickness ([Grab] fFingerRadiusUnits) out from its second joint: where a
    // ring hooked on it shows ([Throw] bPinInFingers). As FingerTipInHand otherwise.
    bool KnuckleInHand(int a_side, math::Vec3& a_out);

    // [Physics] bHandsAtView: what WorldHand and WorldWeapon add to the camera root's place, so that what's called from the camera's update
    // before the headset places the camera (physics, grab, melee, reload, workshop) has the hands where they're drawn. Nothing with it off.
    math::Vec3 ViewShift();
    // The rest of the way: what takes WorldHand's and WorldWeapon's places to where the hands are drawn, the headset's root against the
    // game's, with [Physics] bHandsAtView off (8.5 units in height with the fake headset, Reload.cpp's ej2 and ej3); nothing with it on,
    // since ViewShift has it in them already. From the camera's update, as ViewShift.
    math::Vec3 DrawnShift();

    // A move in first-person space as the headset's right, up and forward in the room's centimetres: how far a hand has to go to make it,
    // which is where a fake hand ([Debug] sFakeInput) has to be put. False without a head pose. Any thread.
    bool GameMoveFromHead(const math::Vec3& a_move, FromHead& a_out);

    // The line a hand points along, the way the activate pick goes with no gun in that hand: from a_from, in the world, along the unit a_along. Any thread. False if it isn't tracked.
    bool WorldPointing(int a_side, math::Vec3& a_from, math::Vec3& a_along);

    // What's in the right hand, as a line from a to b on the frame WorldWeapon gives, in units. serial goes up each time it's measured again.
    struct WeaponLine
    {
        math::Vec3    a, b;
        std::uint32_t serial = 0;
        bool          any = false;
        // [Physics] bWeaponShape: every point of each of its meshes, on the same frame; none without the setting.
        std::shared_ptr<const std::vector<std::vector<math::Vec3>>> parts;
    };

    // Where what's in the right hand is in the world, from the controllers as they are now. Any thread. False if nothing's out.
    bool WorldWeapon(Xform& a_out, WeaponLine& a_line);

    // The line a shot leaves the drawn gun along, as [Hands] bAimFromMuzzle aims it: from its muzzle, along its barrel (a unit), in the
    // world, from the controllers as they are now. Any thread. False with no gun drawn, or no muzzle seen on it since it was.
    bool WorldMuzzle(math::Vec3& a_from, math::Vec3& a_along);

    // [Stereo] bBorrowEdgeParts: the box round every point of what's in the hand, on the weapon node's own frame. False if it hasn't been
    // measured, or the setting's off. Any thread.
    bool HeldBox(math::Vec3& a_lo, math::Vec3& a_hi);

    // Where the weapon's node was last drawn, in the world, for logs. False if nothing's drawn. Any thread.
    bool DrawnWeaponAt(math::Vec3& a_out);

    // Called as eye a_eye (0 left, 1 right) is about to be drawn. [Hands] bWeaponLightsFollow: puts the held weapon's lights at the drawn
    // weapon, as the eye's render copies their place. [Hands] bPlaceBeams with bLogShots: for a while after each shot, each live beam's
    // distance from the drawn muzzle.
    void NoteBeamsAtEye(int a_eye);

    // A gun is out.
    bool GunOut();

    // Where the hand's pick (what you'd activate) last met something within 500 units, in the game's world; false if nothing.
    bool PickPoint(math::Vec3& a_world);
    // What the game's pick last met to activate, either hand's, as its handle's value; 0 if nothing.
    std::uint32_t PickRef();

    // A point in the game's world in tracking space, metres, as the last frame's eyes had it; false before the first frame.
    bool TrackFromWorld(const math::Vec3& a_world, math::Vec3& a_track);
    // The other way: a line in tracking space, a point in metres and a direction, in the game's world, in units.
    bool WorldFromTrack(const math::Vec3& a_track, const math::Vec3& a_trackDir, math::Vec3& a_world, math::Vec3& a_worldDir);

    // Something swung is out, such as a bat or a knife.
    bool SwungOut();

    // Bare fists are out: drawn, with nothing in the weapon node.
    bool FistsOut();

    // [Physics] bBipod: the gun's barrel rests on something or the gun's latched there, so the gun hand's lone stick click is the bipod's
    // and doesn't reach the game; and that click, told from Input.cpp's poll as it starts.
    bool BipodOwnsClick();
    void BipodClicked();

    // [Melee] bStab: a blade stuck in a_node (part of someone's body) as a_pin has it, from the game's thread at the blow. The hands hold
    // it there until it's pulled out (StabLogic.h). BladeStuck: while it's in, or on its way back to the hand. Any thread.
    void StickBlade(const stab::Pin& a_pin, RE::NiAVObject* a_node);
    bool BladeStuck();
    float BladeDepthShare();   // [Melee] bStab: how far the stuck blade is in, a share of its most; -1 with none in

    // The left hand is near a drawn gun's barrel or holding it, so its grip is for the gun, and doesn't go to the game.
    bool LeftGripOnGun();
    // [Activate] sHand's hand, or with bEitherHand the one whose line the game's pick met something on last (0 left, 1 right; -1 the
    // head's). Any thread.
    int PickHand();
    // With [Activate] bEitherHand: this frame's pick met something to activate. Any thread.
    bool PickFound();
    // [Activate] bBothPrompts: while sHand's line has the game's pick, what the other hand's line meets, if it's something else: its
    // handle's value (an ObjectRefHandle's). Any thread.
    bool OtherHandsRef(std::uint32_t& a_handle);
    // [Activate] bCardPrompt: what the game's own pick met at a pick in the last quarter second, and on which hand's line (0 left, 1
    // right; -1 the head's). Any thread.
    bool GameHandsRef(std::uint32_t& a_handle, int& a_side);

    // [Hands] bOffHandCarries: the other hand carries the gun, the gun hand being off it (HandLogic.h, Carry). Any thread.
    bool Carried();
    // And the gun hand's palm is where a press of its grip takes the gun back (InRetake), so the press isn't a bolt's. Any thread.
    bool InRetakeZone();
    // The gun hand's grip is the carry's, both hands being on the gun or the other carrying it, so it doesn't go to the game. Any thread.
    bool GunGripTaken();

    // Both hands hold the gun, and how far the gun hand's wrist has turned down from the gun since they took hold, in degrees (up is
    // negative): [Reload] bWorkLever's stroke. False with one hand on it.
    bool WristOnTwoHands(float& a_downDegrees);
    // Both hands hold the gun, and how far the off palm has come back towards the gun hand since they took hold, in game units (away is
    // negative): [Reload] bWorkPump's stroke. False with one hand on it.
    bool PalmBackOnTwoHands(float& a_backUnits);

    // How a hand holds a gun by its grip: the gun's frame in the hand bone's, as the animation's ready pose has the right hand, the left
    // mirrored. Any thread.
    Xform GunInHand(int a_side);

    // [Reload] bLearnedHolds: how a magazine for the weapon in hand sits in the left hand, as a turn about its top and a move, in the hand
    // bone's axes, from where bHeldInGrip puts it. Saved by the adjust mode with a magazine in the hand; none is no change. Any thread.
    Xform MagazineHold();

    // That controller's axes in its hand bone's, as the hand is put on its controller: a hold kept as a Grip in the controller's axes
    // (HandLogic.h, HoldFromGrip) becomes a turn and a move in the bone's. Any thread.
    math::Mat3 ControllerAxesInHand(int a_side);

    // [Reload] bLearnedHolds with bSingleRounds: the same for a round in the left hand, a turn about the round's origin and a move, from
    // where the reload puts it. Saved by the adjust mode with a round in the hand. Any thread.
    Xform RoundHold();

    // The adjust mode has the held magazine or round, so letting go of the left grip doesn't drop it. Any thread.
    bool AdjustingMagazine();
    // [Reload] bLearnByHand: the magazine's hold set so that it sits at a_hold, a turn and a move in the bone's axes of the hand that isn't
    // the gun's, as MagazineHold gives them.
    void SetMagazineHoldFrom(const Xform& a_hold);
    // The magazine's hold is being learned by hand ([Reload] bLearnByHand), and with the gun hidden.
    bool LearningByHand();
    bool LearnGunHidden();

    // [Reload] bLearnBreeches: a weapon's sBreech in NGVR-Weapons.ini, by plugin|id, as text (ReloadLogic.h's ParseBreech reads it). Any thread.
    bool SavedBreech(const std::string& a_key, std::string& a_text, bool* a_fromPatch = nullptr);
    // A setting in a weapon's section of NGVR-Weapons.ini kept as written (magpose's: sSwungHold, sThrowHold), by name, case aside. Any thread.
    bool SavedWeaponValue(const std::string& a_key, std::string_view a_name, std::string& a_value);

    // [Hands] bMirrorByShape: the plane the model under a_root is the same either side of (MirrorLogic.h), on a_top's frame, a_top's own
    // place left out, from the meshes it draws: none culled, skinned or drawn by an effect shader (a flame). Its x when none can be read.
    // a_meshes: how many were read. Where the game keeps models still, as their points are read.
    mirror::Plane MirrorPlaneOf(RE::NiAVObject* a_root, const RE::NiAVObject* a_top, int& a_meshes);

    // Keeps a learned sBreech for a weapon and writes NGVR-Weapons.ini with it. Render thread, as the adjust mode saves.
    void SaveBreech(const std::string& a_key, const std::string& a_name, const std::string& a_text);

    // [Hands] bHandDamping: steadies the controllers' poses in a frame just read from the headset, before anything else reads it. Once a frame.
    void SteadyHands(Frame& a_frame);

    // Lays the first-person skeleton under the head and the hands on the controllers, for this frame's picture. Call before the eyes are rendered.
    void Update(const Frame& a_frame);

    // Where this frame's head and hands are, in first-person space, for the body. Render thread.
    struct Targets
    {
        bool valid = false;
        math::Vec3 head;
        math::Vec3 gazeForward, gazeUp;   // the head's axes in the game's
        float heading = 0;
        bool tracked[2]{ false, false };
        Xform hand[2];
        arm::wrist::Limit wrist[2];       // [Hands] fTwoHandWrist*MostDegrees as each hand had them (PoseArm's a_wrist)
    };
    const Targets& LastTargets();

    // Lays this frame's first-person arms along the body's: from its shoulder (a_shoulder) and elbow (a_elbow), first-person space, to the same hands.
    // Each arm is otherwise solved from its own skeleton's shoulder, and the two forearms show side by side when you look down at yourself.
    // Call after Update, on the same thread, once the body's arms are posed. a_has says which arms to lay. a_forearm is each body arm's
    // ForearmLength, for [Body] bFirstPersonForearmKeepsLength.
    void LayArmsOnBody(const bool a_has[2], const math::Vec3 a_shoulder[2], const math::Vec3 a_elbow[2], const float a_forearm[2]);

    // True when Update has posed the skeleton this frame: the first-person camera then belongs at the head, in a_out (first-person space).
    bool FirstPersonHead(float a_out[3]);
    // [Debug] iTraceAfterPause: how the last Update ended, "placed" or why not.
    const char* UpdateExit();
    // [Debug] iTraceAfterPause: how far from the gun hand the animation's hold of the weapon was at the last capture, and the hold used
    // ([Hands] fGunHoldMostUnits), in units.
    void HoldTrace(float& a_live, float& a_used);
}
