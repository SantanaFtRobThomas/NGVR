# Comments from src/Hands.cpp

The comments taken out of `src/Hands.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 85**, after `int pipboy = -1;`: PipboyBone, the Pip-Boy's place on LArm_ForeArm3

**Line 89**, before `Bones& BonesOf(RE::BSFlattenedBoneTree* a_tree)`:

The bones of this skeleton, found once. A new skeleton comes with a new tree (a load, power armor).

**Line 117**, before `Xform ControllerNow(const Controller& a_hand, const Pose& a_head, const m::Vec3& a_headAt, float a_yaw, float a_heading)`:

A controller in first-person space, with the grip's own adjustment.

**Line 130**, before `const Controller& HandShown(const Frame& a_frame, int a_side, Controller& a_out)`:

[Hands] bUntrackedAtSide: the hand drawn for a controller that has lost tracking. It holds where it was for fUntrackedHoldSeconds,
then goes down to hang at the body's side (ArmLogic.h HangingPose) over fUntrackedDropSeconds, and is back on its controller as
soon as that's tracked again. Left alone, the hand fell back to the game's own first-person animation, palms up before the face
(the user's play test of 2026-11-27, F10s 18:37 and 18:49). Only the drawing: what reads a_frame's hands still sees it untracked.
Render thread, from the hands' placing. a_out holds it when it's made; otherwise the frame's own controller comes back.

**Line 178**, before `Grip GunGripDefault()`:

Where the gun's own frame (x right, y along the barrel, z up) sits on the right controller, or the left mirrored.

**Line 192**, before `Xform g_muzzleChain;`:

The muzzle on the weapon node, by the gun's own nodes, for WorldMuzzle; kept each frame a gun's drawn. Under g_gripMutex.

**Line 196**, before `m::Vec3 g_gunWrist{};`:

[Hands] bTurnsAtWrist: how far a drawn gun is moved on its own axes so the hand its animation draws on it is where its controller
has the hand (HandOnGun): that place less the animation's hand on the gun, from the hold once it has settled. 0 for anything else.

**Line 199**, before `struct HeldHolds`:

[Reload] bLearnedHolds: how its magazine and a round for it sit in the hand that isn't the gun's, from where the reload puts them.
A set (HeldPoseLogic.h): sMagazine with magpose's sMagazineRight, its fingers, and a fitted magazine mod's own set; the same for sRound.

**Line 216**, after `std::atomic<bool> g_carried{ false };`: Carried

**Line 217**, after `std::atomic<bool> g_inRetake{ false };`: InRetakeZone

**Line 219**, after `std::atomic<bool> g_twoHandsOn{ false };`: WristOnTwoHands

**Line 221**, after `std::atomic<float> g_palmBack{ 0.0f };`: PalmBackOnTwoHands

**Line 237**, before `Xform g_animWeapon, g_weaponWrote;`:

Left-handed, the weapon's node is written here, so its local isn't always the animation's: the animation's, kept from when it
last differed from what was written, and what was.

**Line 240**, before `m::Vec3 g_gunHandPlace{};          // on the gun; g_gunHandPlaceInHold is it in the animation's hold, the right hand's, mirrored left-handed`:

[Hands] sGunHandPlaces: the held gun's own place for its hand, on its node, and the model it's for (compared, not held).

**Line 247**, before `Xform    g_swungSaved;`:

[Hands] bSwungHolds: what's swung in the hand now, held where its sSwungHold says (on the hand bone, as the animation's hold is).

**Line 260**, before `struct NewStab`:

[Melee] bStab: a blade gone in, from the game's thread (StickBlade) to the render thread's posing, which holds it.

**Line 280**, before `constexpr float kPickReachUnits = 500.0f;`:

The pick's point and the way from the game's world to tracking space, as the last frame had them (PickPoint, TrackFromWorld).

**Line 285**, before `std::atomic<std::int32_t> g_pickLayer{ -1 };`:

The game's own pick's last word for its filter. Not a layer: the call site (2233116 +0x12d) passes the player's collision group
(or 6), which the pick puts in the filter's top 16 bits, leaving the layer 0. Taken as a layer it was 8 (biped) after a start, and
nonsense after a load (1388, the user's 2026-11-14 log), when the target piece hung from under the floor. [HandHud] iTargetLayer.

**Line 293**, after `std::atomic<bool> g_adjustAsked{ false };`: NGVR's menu's button for adjusting the grip, taken on the next update

**Line 311**, before `{`:

Each section's name line ("; 10mm" under its header), so writing the file again keeps it.

**Line 384**, before `std::string SaveHeldHold(bool a_round, const std::string& a_weapon, const HeldHolds& a_held, int a_side)`:

The adjust mode's save: the hold as it's kept for the hand that holds (HeldPoseLogic.h, StoredHold), to its key. sMagazine and sRound
are LoadGrips' own; a right hand's own or a magazine mod's is the weapon's kept line, set in place, so SaveGrips writes it back.
Returns "key=value", for the log.

**Line 396**, before `void RehangStrayWeapon(RE::NiAVObject* a_root, RE::NiAVObject* a_bone, std::uint32_t a_equipped, const char* a_which)`:

Where the weapon's own node says which form it is, so nothing depends on the layout of the process data.
[Hands] bStrayWeaponInHand: a weapon's model whose NiStringExtraData 'Prn' names a parent the skeleton hasn't got (the 2076 World
Series bat's is "WeaponUnyielding = 0") is hung by the game on the skeleton's root, on the floor at the player's feet. Moved onto
a_bone, else the skeleton's "Weapon" bone. Only the equipped weapon's (a_equipped), and only if the bone hasn't its model already;
never [Holsters] bShow's copy of a weapon put away, on the body's root and named as the model is. The user's play test of 5
December (15:18:30): the weapon desk swapped the Chinese Greatsword, put away and shown at the side, for the 2076 World Series bat;
the side's copy of the greatsword was taken for a stray and hung on the empty Weapon bone, and the bat's own, the bone no longer
empty, stayed on the floor.

**Line 459**, before `std::vector<std::string> FittedModKeys(RE::TESForm* a_form)`:

The mods on the player's equipped copy of a_form (its BGSObjectInstanceExtra), named as weapons are (plugin|id), for a fitted
magazine mod's own holds (HeldPoseLogic.h, MagazineSetFor).

**Line 499**, before `grip.t.x = -grip.t.x;`:

Across the controller's x: the mirror image keeps a right-handed frame by also reversing the gun's x.

**Line 508**, before `Xform HandOnGun(int a_side)`:

How the hand bone sits on a pistol's frame with the animation's ready pose (RArm_Hand against Weapon, measured in 1.11.240): the bone's x along the
barrel, y to the gun's right, z down, the frame's origin 7 units away. The left hand mirrors it: its axes run the same way round in a mirrored skeleton.

**Line 519**, before `m::Vec3 TurnPivot(int a_side, const m::Vec3& a_wrist = {}) { return GetSettings().turnsAtWrist ? m::Sub(HandOnGun(a_side).t, a_wrist) : m::Vec3{}; }`:

[Hands] bTurnsAtWrist: what NGVR turns a held weapon about (two hands, a gun's kick), in the weapon's axes on this controller: the
hand's wrist where its controller has it, or the weapon node's origin. a_wrist: the drawn gun's move (g_gunWrist), 0 for the rest.

**Line 522**, before `m::Vec3 TwoHandPivot(int a_side, const m::Vec3& a_wrist) { return GetSettings().twoHandTurnsAtGrip ? m::Scale(a_wrist, -1.0f) : TurnPivot(a_side, a_wr`:

Where two hands turn a gun about, on the gun (HeldByTwo's a_pivot). [Hands] bTwoHandTurnsAtGrip: the point the fGrip keys put a
gun's node at on the controller, wherever bTurnsAtWrist has moved the gun from it (a_wrist), as every gun turned before 3 December.
About the wrist, 7 units behind that point and 3 under the barrel, the barrel's line ran from the wrist to the palm, not from that
point: the user's F10s of 6 December replayed (that and the whole move) aimed the Combat Rifle 10 to 14 degrees higher for the same
hands (ukn0 -2.9 to -6.3 degrees; ukn2 and the 29 November build -16.2 to -17.5).

**Line 528**, before `Xform HandOnHeldGun(int a_side, const m::Vec3& a_wrist)`:

Where its controller has the hand, on a drawn gun moved by a_wrist (g_gunWrist): HandOnGun, less the move.

**Line 535**, before `Xform GunOn(const Xform& a_controller, int a_side, const Grip& a_grip, const m::Vec3& a_wrist)`:

A weapon on its controller by a_grip, then moved on its own axes by a_wrist (g_gunWrist for a drawn gun, else 0).

**Line 543**, before `m::Vec3 PalmOn(const Xform& a_controller, int a_side)`:

Where the palm is, for a controller, for holding a gun with both hands.

**Line 550**, before `bool HeldFingers(bool a_round, int a_side, std::array<float, 15>& a_out, std::string& a_key)`:

[Reload] bHeldFingers: the curls saved for a_side's hand holding the weapon's magazine (or a round), and the key they came from.

**Line 562**, before `std::mutex                            g_fingerTipMutex;`:

The hand's fingers from the controller, as whole poses: the game's animation moves underneath, so a turn from what it left would never open the hand.

**Line 568**, before `struct AnimFingers`:

[Hands] bMirrorByShape: the right hand's fingers as the animation has them, on what's swung, for the left hand holding it; and as
NGVR last put them on the right, left-handed the off hand, which the animation hasn't written over while it's still.

**Line 601**, before `const bool holdingRound = reload::HoldingRound();`:

The fingers round a magazine or a round, in the hand that isn't the gun's: the right one left-handed. The thumb keeps to its control.

**Line 605**, before `std::array<float, 15> saved{};`:

[Reload] bHeldFingers: or each joint to the curl magpose saved for it, the thumb too.

**Line 609**, before `const bool throwPosed = !posed && !holdingHere && throwing::SavedFingers(a_side, saved);`:

[Throw] bSavedFingers: or each joint to the throwable's own sThrowFingers, in the hand that holds it.

**Line 615**, before `static float s_thumbTurn[2]{};`:

And the thumb root's turn past its curl, its sThrowThumb, eased in and out as the curls are (the last one kept to ease out).

**Line 627**, before `Xform box;`:

[Grab] bFingersClose: or each finger, the thumb too, closed till it meets the bounds of the loose thing the hand holds, grip or no.

**Line 668**, before `const float hint = grab::FingerHint(a_side);`:

[Grab] bFingerHint: a little curl on what a press would take, the thumb too, as HIGGS does.

**Line 690**, before `static int s_throwPosedFrames[2]{};`:

[Throw] bLog: the curls put on the bones from sThrowFingers, once they've had a second to get there.

**Line 701**, before `Xform tip;`:

The forefinger's tip as posed now, in the hand bone's frame, for [Workshop] bPalette's poke.

**Line 709**, before `m::Vec3 knuckle{};`:

And the middle finger's knuckle, for [Throw] bPinInFingers: out is away from the joints either side of it, or from where the next
bone curls to when the finger's straight.

**Line 728**, before `RE::NiAVObject* FireNode(RE::BSFlattenedBoneTree* a_tree, int a_weapon)`:

The node a shot leaves from, under the weapon node, or null when this isn't a gun.

**Line 738**, before `m::Vec3 ShotAlong(const Xform& a_muzzle, const Xform& a_weapon)`:

[Hands] fMuzzleAwayDegrees: the way a shot leaves, a_muzzle's forward (+y), unless that's turned more than the setting from
a_weapon's own forward: then a_weapon's. Weaponsmith Extended 2's M82a3 AMR hangs its ProjectileNode under a receiver node turned
90 degrees, so its +y points up the gun and NGVR's laser went straight up (the user's weapon test of 8 December, 15:32:08).

**Line 773**, before `template <class F>`:

Calls a_do(flash nodes) for the player's gun's muzzle flash, under the equipped items' lock, if it has one.

**Line 790**, before `void LogFlashTree(RE::NiAVObject* a_obj, const m::Vec3& a_from, int a_depth)`:

bLogShots: what hangs under the flash, a line a node.

**Line 801**, before `bool Named(std::string_view a_name, std::string_view a_list)`:

[Debug] sCullNodes: whether a_name is one of the ','-separated names in a_list.

**Line 808**, before `void CullNamed(RE::NiAVObject* a_object, std::string_view a_list, int a_depth)`:

[Debug] sCullNodes over the weapon's subtree: each named node left undrawn, for finding which part draws what.

**Line 820**, before `void LocalParticles(RE::NiAVObject* a_object, int a_depth, int& a_changed)`:

[Hands] sWeaponParticlesLocal: a particle system in the held weapon's model (a weapon on that list) that simulates in the world (the Ripper's steam,
SuperSpraySteam001 in its Blade nifs) is set to simulate on the weapon. The game updates it, and emits its puffs, where its
animation holds the weapon in front of the view, before the hand moves it: they stayed there, tied to the headset (the user's
F10s of 2026-11-22 17:11, "smoke effect is tied to the headset"). On the weapon, they go where the hand takes it.

**Line 837**, before `struct LightPair { RE::NiPointer<RE::NiAVObject> body, drawn; };`:

[Hands] bWeaponLightsFollow: the held weapon's lights shine from the weapon as it's drawn. In first person the game lights the arms
and the gun with the third-person body's copy of the weapon's lights (the first-person copy's are culled: dimming that one changed
nothing, dimming the body's took the glow away, mgf5), and by the time each eye is drawn the game has put them where its own
animation holds the first-person gun, at the grip: the Minigun's overheat glow (ADDN MPSlightGunLgOverheat, a point light on
AddOnNode159 30.9 units down the barrel, dimmer up to 100) lit the gun hand and the gun's back instead of the barrels (the user's
play test of 30 November, "instead of the barrel glowing, the hands glow"; mgf1, mgf19). Each frame every light under the body's
weapon node is paired with the first-person one by the same names down from the weapon node, and put at that one's place on the
drawn weapon just before each eye (NoteBeamsAtEye), with the barrels lit and the hand not (mgf16, mgf17).

**Line 871**, before `void PlaceMuzzleFlash(RE::PlayerCharacter* a_player, RE::NiAVObject* a_fireNode, bool a_place, bool a_log)`:

Puts the flash where the projectile node is now (a_place), and logs where it was (a_log).

**Line 893**, before `struct LiveBeam`:

[Hands] bPlaceBeams: the player's live beams, as BeamProjectile::UpdateImpl last saw them on the game's thread. A beam's update
puts it on its shooter's projectile node as the animation poses it (the decompile of 0x140e1e600, vtable 0x14257b2f0 slot 0xCF:
CommonLibF4's VTABLE::BeamProjectile, ID 700255, and the vtable's own RTTI, .?AVBeamProjectile@@; it looks up the shooter by the
handle at +0x1A8, Projectile::shooter), so it's drawn from in front of the body. PlaceBeams moves each onto the drawn muzzle,
after the gun is posed, as NVVR's PlaceBeams (Sight.cpp, the user's design) does for New Vegas.

**Line 907**, before `m::Vec3                                                   g_beamMuzzle{};`:

The drawn muzzle as PlaceBeams last had it, in the first-person tree's frame (the world less the player's place):
NoteBeamsAtEye measures against it.

**Line 930**, before `REL::THookVFT<void(RE::FlameProjectile*, float)>* g_flameHook = nullptr;`:

[Hands] bPlaceFlames. The Cryolator's stream is a flame projectile (Fallout4.esm's CryolatorStream, PROJ type 8), not a beam. Its
spray stayed in front of the head with the gun aimed elsewhere, and moving its 3D onto the drawn muzzle, on the render thread or
in its update, didn't move it (fl2, fl4, fl5): those moved it without turning it. Here, in its update on the game's thread, it's
moved by the gun's whole move, turn included, from the muzzle as the game's animation holds it to the muzzle as drawn.
[Debug] sCullNodes leaves a flame's root undrawn by its name. With bLogShots, the first flames' place and turn against both muzzles.
FlameProjectile::UpdateImpl: slot 0xCF of CommonLibF4's VTABLE::FlameProjectile (ID 407784, 0x14257d158, whose RTTI in the exe is
.?AVFlameProjectile@@), 0x140e2fd30.

**Line 960**, before `struct Locals { RE::NiTransform game, written; std::uint64_t seen; };`:

The game puts the root on its parent, which follows the muzzle as the animation holds it, and doesn't set the root's local
again: what's written here stays, and moved again it went 28, 52, 74 and more units off (fl9). So the game's own local is
kept per root, and used while the root still holds what was written.

**Line 988**, before `if (m::Length(m::Sub(here.t, game.t)) >= m::Length(m::Sub(here.t, drawn.t))) return;`:

Only where the game has it on its muzzle: a new flame's first update has it at the launch, already the drawn muzzle (fl8, fl9).

**Line 991**, before `moved.r = m::Mul(m::TurnFromTo(m::Column(moved.r, 1), m::Column(drawn.r, 1)), moved.r);`:

Moved whole, its y stayed 13 degrees off the drawn muzzle's, as it was off the game's (fl11, fl12): the spray went below the
laser. Shots leave along the drawn muzzle's y (bAimFromMuzzle), so the spray is turned onto that line, the least turn.

**Line 1011**, before `void PlaceBeams(const RE::PlayerCharacter* a_player, const RE::NiAVObject* a_muzzle, bool a_log)`:

Moves each live beam of the player's, whole, so its root is on the muzzle as drawn now. A beam not updated for 0.25 s is gone.
The first-person tree's world is the game's less the player's place (the shot log's "drawn muzzle"); a beam's is the game's.

**Line 1038**, before `const m::Vec3 along = m::Normalized(m::Column(ToXform(a_muzzle->world).r, 1));`:

[Hands] bTurnBeams: the update leaves a beam turned as the projectile node is in the animation, along the game's aim, while
the shot leaves along the drawn muzzle's y (bAimFromMuzzle). Where the two differ, the glow left the gun at an angle to
the line to the hit: aimed at the ground 2 m ahead (lbg1), the game's aim 2 degrees up and the drawn muzzle 24 down.
Each is turned, by the least turn, onto its own line: from the drawn muzzle to where it hit, else the way it's moving, else
the drawn muzzle's line. A Beam Splitter's beams fan out, each to its own hit (lbx0); turned onto the drawn muzzle's line
they were one (lbx1). The reference's angles aren't its own line: they had the game's aim, 12 degrees off (lbn2).

**Line 1079**, before `std::unordered_map<const RE::BGSAimModel*, float> g_viewKick;`:

What each aim model kicked the view by, in degrees per shot, before [Hands] bViewRecoil took it away. A modded gun has an
aim model of its own, made from one of these.

**Line 1083**, before `std::unordered_map<const RE::AimModel*, float> g_equippedKick;`:

[Hands] bViewRecoilEquipped: the kick read from the equipped gun's own copy of its aim model (the one the spread is scaled in,
made as the gun's equipped, mods and all), then zeroed there. A copy with a kick in it is new, at whatever address; one at 0
is one this zeroed, or a gun with no kick. The game's thread only.

**Line 1104**, before `struct Cone`:

[Hands] fSpreadScale. The game spreads a shot within its gun's cone, which the player's equipped weapon data keeps a copy of from the
aim model, made as the gun's equipped, with the cone as it is now (fireConeSize). Changing the aim model itself does nothing to a
gun already equipped (alog5; after a re-equip, every shot on the barrel's line, alog6), and could change NPCs' guns that share it.
So it's the copy that's scaled, from what it held when first seen, each shot as the launch is prepared. A copy that doesn't hold
what was last written to it is a new one, at a freed one's address. The game's thread only.

**Line 1154**, before `recoil::Family FamilyOf(const RE::ProjectileLaunchData* a_data, const RE::TESObjectWEAP::InstanceData* a_instance, std::string& a_names)`:

Which family a gun is for its recoil, from its keywords as its mods leave them: the instance's when it has its own, else the
weapon's. Fallout4.esm's WeaponType keywords, by editor ID, which a keyword keeps (BGSKeyword +0x20).

**Line 1173**, before `using PickFn = void(void*, void*, const RE::NiPoint3*, const RE::NiPoint3*, std::int32_t);`:

What you activate. The game aims its pick from the camera's node, and hands the origin and the direction to one function (Address
Library 2219554, 0x140994b80 in 1.11.240; its only caller is 2233116, at +0x12d). The hand's ray goes in their place. It's the
same pick for the prompt, the activate button and a loot menu, so they all follow the hand.

**Line 1179**, before `std::atomic<int>  g_pickSide{ -1 };`:

[Activate] bEitherHand: the hand whose line the game's pick last met something to activate on (0 left, 1 right), -1 none, and
whether this frame's pick met one.

**Line 1194**, before `struct EasedLines`:

[Activate] fSmoothSeconds: the eased line the game's pick last went along, for each hand. [HandHud] bTargetOnPickLine: the
target piece's ray goes along it too.

**Line 1213**, before `float TargetReach(const Settings& a_s)`:

[HandHud] fTargetReachUnits: how far along the pick's line a target piece's point may be; -1 the game's own reach for activating,
fActivatePickLength:Interface (an INI setting), read once it's there.

**Line 1229**, before `bool PickMetRef(void* a_caster)`:

What the game's pick met, read as its caller reads it after the pick (2233116 at +0x132): the view caster's getter (2219548,
0x140994460) copies its 0x24-byte result under its lock, a reference handle first, which LookupRefByHandle (2188681) takes.

**Line 1240**, before `std::uint32_t PickHandle(void* a_caster)`:

The same result's reference as its handle's value, 0 for none or one that's gone.

**Line 1251**, before `std::atomic<std::uint32_t> g_otherRef{ 0 }, g_ownRef{ 0 };`:

[Activate] bBothPrompts: what the other hand's line met at the last pick, and sHand's, as handles' values; when.

**Line 1254**, before `std::atomic<std::uint32_t> g_gameRef{ 0 };`:

[Activate] bCardPrompt: what the game's own pick met last, on which side's line (-1 the head's), and when.

**Line 1266**, before `bool PickRay(const Frame& a_frame, RE::NiPoint3& a_origin, m::Vec3& a_along, bool a_inUpdate = false, int a_side = -2)`:

Where the hand's pick goes from, in the game's world, and along; false when the game's own pick stays ([Hands] sPickHand=head, or no
tracked hand). Update calls it before it has set g_active, having already got past everything g_active stands for.

**Line 1295**, before `RE::NiPoint3 base = root->world.translate;`:

[Activate] bPickFromHeadsetRoot: from the root as the headset placed it, not as it is now: the game's pick threads met the
game's own root half the time, 3.79 units off (fwp0), and a still hand's pick flipped between two lockers at their gap.

**Line 1307**, before `bool PickAlong(void* a_caster, void* a_what, const RE::NiPoint3* a_origin, const RE::NiPoint3* a_direction, std::int32_t a_layer, const Frame& a_frame`:

The game's pick along a_side's line (-2: CurrentPickSide's); false, and no pick, when there's no line for it.

**Line 1320**, before `if (s.logPickFlips && a_side >= 0 && a_side <= 1) {`:

[Debug] bLogPickFlips: a change in what this hand's line meets, with the line now and at the last cast, and who cast it.

**Line 1342**, before `std::uint32_t OwnRayRef(const Frame& a_frame, int a_side)`:

[Activate] bBothPromptsOwnRay: what the other hand's line meets, by a ray of NGVR's own (Rays.h) along the same eased line, as
far as the game's reach for activating, going as iBothPromptsRayLayer (0, as the game's pick leaves its filter's layer), so the
game's pick goes along sHand's line alone. Off by default: the game's pick along both lines changes its find twice a frame,
but the activate that seemed lost by it was the game's own quick-loot box rule (fwd9, fwe0). The game's pick is wide;
sBothPromptsRings stands in for that.

**Line 1358**, before `static float s_radius = -1;`:

The game's pick is as wide as fActivatePickRadius:Interface, read once it's there; logged with bLogActivate.

**Line 1372**, before `const auto activatable = [](RE::TESObjectREFR* a_ref) {`:

Only what the player can activate counts: a static under or behind a small thing (a table under a can) isn't the find,
and the rings go on round it.

**Line 1395**, before `const auto& s = GetSettings();`:

[Activate] sBothPromptsRings: the game's pick is wide (fActivatePickRadius) and finds small things beside its line (a tin
can; obh3, the centre ray alone missed it); here rings of 8 rays beside the line, at these parts of that width, nearest
first, till one meets something to activate.

**Line 1424**, before `static double s_ms = 0, s_worst = 0;`:

What it costs, every ten seconds with [Debug] bLogActivate.

**Line 1444**, before `bool PickLine(const Frame& a_frame, int a_side, RE::NiPoint3& origin, m::Vec3& along)`:

The line a hand's pick goes along, in the game's world: the hand's, eased with [Activate] fSmoothSeconds.

**Line 1449**, before `if (s.pickSmoothSeconds > 0) {`:

[Activate] fSmoothSeconds: the line eased toward the hand's, the game's pick threads sharing one eased line for each hand.

**Line 1461**, before `const float jump = std::sqrt((origin.x - so.x) * (origin.x - so.x) + (origin.y - so.y) * (origin.y - so.y) + (origin.z - so.z) * (origin.z - so.z));`:

[Activate] fSmoothSnapUnits: a start that jumps further than a hand moves (a load, a door, setpos) is taken at once: eased,
the line swept across the cell from where the hand had been, and the game's pick met things metres off on the way, the
loot list showing for each (lfr1, 7 to 10 m, the 0.1 s after a load).

**Line 1493**, before `const int first = configured, second = 1 - first;`:

[Activate] bEitherHand: sHand's line first, then the other's; the first to meet something to activate has the pick, its
prompt and its button (the play test of 2026-11-20, Q1: "It should come up for each hand"), so the off hand has it only
while sHand's meets nothing. The pick is the game's own ray, cast at once (0x140994b80's query is on its stack), so each
try's result is there to read before the next.

**Line 1498**, before `if (s.pickBothPrompts) {`:

[Activate] bBothPrompts: the other hand's line first, what it meets kept for a prompt of NGVR's on that hand; sHand's then
as before, so the game's pick, its prompt and its Activate are still sHand's whenever its line meets something.

**Line 1536**, before `void GunFired(const RE::ProjectileLaunchData* a_data)`:

How hard this gun kicks in the hand, from what it would have done to the view. A shot from the player's gun.

**Line 1557**, before `float scale = 1.0f;`:

bRecoilProfiles scales the kick where it's drawn, so its ceiling and how it dies away are as they were, and 1 is no change.

**Line 1575**, before `struct MuzzleLine`:

The line a shot leaves along from the drawn muzzle: the controller as it is now, the gun on it, the muzzle on the gun by the gun's
own nodes (the animation may have the nodes elsewhere right now). False with a_why where the game's aim stays.

**Line 1620**, before `a_line.along = ShotAlong(at, a_line.gunFrame);`:

[Hands] fMuzzleAwayDegrees: the shot as the laser has it. Only the laser took it, so the M82a3's shots went straight up from
its turned ProjectileNode and none hit (the user's weapon test of 8 December, 18:41: "Hits aren't registering"; the play
log's shots along (-0.05 0.01 1.00)).

**Line 1634**, before `if (ok && a_data && player && a_data->shooter == player && (s.spreadScale != 1.0f || s.spreadAtSights || !g_cones.empty())) ScaleSpread(player, a_data`:

The spread is added after this, at the launch (alog4: the misses are off the angles set below).

**Line 1640**, before `const auto gameAims = [&](const char* a_why) {`:

[Debug] bLogAim: a shot NGVR doesn't aim, logged as the game has it.

**Line 1651**, before `MuzzleLine line;`:

VATS aims for itself (0x140e42fc4 in 1.11.240).

**Line 1661**, before `m::Vec3 eyeOnGun;`:

With a scope, the line its picture looks down: the eyepiece on the same gun the shot leaves, along the gun's forward.

**Line 1673**, before `const auto& w = muzzle->world;`:

The muzzle as the last frame drew it, in world space, to show the shot leaves the gun that's on show.

**Line 1691**, before `REL::THook<bool(RE::ProjectileLaunchData*)>* g_flameLaunchHook = nullptr;`:

[Hands] bAimFlames: a flame's own update (0x140e2fd30, ID 2236729) prepares its launch again each frame, from the shooter as the game
aims it (the call at +0x240, to the preparation Fire calls, ID 2236960), and turns the flame onto what it gets. So the Flamer's fire
went where the view looked, whichever way the gun pointed (the user's weapon test of 27 November, F10s 23:29: "the flames go where
I look"). Each such preparation leaves, as the shot did, from the drawn muzzle along its line. Not a shot: nothing's counted or
spread.

**Line 1729**, before `struct Kept`:

Game settings NGVR changes in memory. The game writes its prefs back out when it quits and from its settings menu, and that would keep NGVR's
choice in the user's Fallout4Prefs.ini for good, flat play included. So each goes back to what it was before NGVR changed it, for the length
of the write. Kept raw, whatever its type: the value is the 8 bytes at +0x08 of a Setting, which CommonLib keeps private.

**Line 1757**, before `void InstallPrefsGuard()`:

SettingCollection's slot 8 is WriteSettings. In from plugin load: the game can write its prefs during startup, 10 s in on 2026-11-06,
before GameDataReady, and it did with [Pipboy] fScreenScale's sizes in them when this went in at GameDataReady.

**Line 1786**, before `{`:

bRecoilProfiles reads the WeaponType keywords by editor ID. Their form IDs, from ROCK's table (WeaponCollisionInternal.h), are a
second source: each pair is checked once here, and a keyword that isn't where both say is logged.

**Line 1808**, before `const auto turnOff = [](const char* a_name) {`:

Depth of field blurs whatever's close, which in VR is your hands and your gun. In memory only: HookedWritePrefs keeps Fallout4Prefs.ini as it is.

**Line 1821**, after `if (!GetSettings().zPrePass) turnOff("bZPrePass:Display");`: Stereo.cpp makes the G-buffer write depth instead

**Line 1822**, before `static REL::Relocation<bool*> reflections{ REL::Offset{ 0x3e5dfc1 } };`:

The renderer reads this byte, filled from bScreenSpaceReflections:LightingShader at startup, which has already happened. It's what
the console's ToggleScreenSpaceReflections (0x1405e6a00) flips, along with whether the SAO effect stays on for SSR's sake.

**Line 1835**, before `if (!GetSettings().ambientOcclusion && GetSettings().aoForRain && !GetSettings().screenSpaceReflections) wetao::Watch();`:

[Stereo] bAoForRain: with SSR off as well, the game's rain turns every wet surface white, the flat game's too with both off in
Fallout4Prefs.ini (2026-12-02: rn1 and rnf2 white), so WetAo.cpp gives the wet shading an AO picture from the world's first eye on.

**Line 1871**, before `static REL::THook<bool(RE::ProjectileLaunchData*)> hook{ "TESObjectWEAP::Fire prepare launch", REL::ID{ 2198960 }, 0x285, &HookedPrepareLaunch };`:

TESObjectWEAP::Fire (2198960) prepares its launch data at +0x285, the call at 0x140479c35 to 0x140e42ea0, and takes the angles from it for its cone of fire.

**Line 1885**, before `if (!callsite::CallsTo(2198960, 0x285, 2236960)) {`:

The launch's preparation (2236960), checked as the pick is: the shots, the kick and [Throw] all go through it.

**Line 1894**, before `static REL::THookVFT<void(RE::BeamProjectile*, float)> beam{ "BeamProjectile::UpdateImpl", REL::Offset{ RE::VTABLE::BeamProjectile[0].offset() }, 0xCF`:

BeamProjectile::UpdateImpl, vtable slot 0xCF (see g_beams).

**Line 1906**, before `if (GetSettings().aimFlames && GetSettings().aimFromMuzzle) {`:

[Hands] bAimFlames: the flame's update prepares its launch again each frame, at +0x240 (see HookedFlameLaunch).

**Line 1927**, before `static const RE::BSFixedString& s_scope = Forever<RE::BSFixedString>("ScopeMenu");`:

FRIK's default: through a scope the hands are as they are, so the sight goes where the hand puts it.

**Line 1965**, before `void FindShapes(RE::NiAVObject* a_node, const std::vector<std::string>& a_words, int a_depth, std::vector<RE::NiAVObject*>& a_out)`:

The shapes, never the bones (LArm_ForeArm1 and the rest), under a_node whose names have one of a_words; the weapon's
subtree isn't looked in.

**Line 1979**, before `struct TwoHandHide`:

[Hands] sPowerArmorTwoHandHide: in power armor, while both hands hold the gun, the first-person arm plates named are hidden
(the user's play test of 2026-11-17: "two-hand grip with the power armour causes the arm piece to interfere with the eyes").
Looked for ten times a second while hidden, as the armor's pieces come and go. What this hid is held by reference and shown
again wherever it is then: out of the armor the pieces are the standing frame's, no longer under the player's trees, and found
by name they stayed hidden on it (pqd1). That's done again for a second after, so a game thread that wrote back a flags word
read while hidden can't leave it hidden (the scope's per-render cull latched that way, 4318974).

**Line 1994**, before `void ArmorArmsForTwoHands(TwoHandHide& a_state, RE::NiAVObject* a_root, bool a_hide, std::string_view a_whose)`:

a_root is the first person's (fp3d), or the third person's that [Body] draws in first person: its own plates hung on the
forearms were still in the view with the first person's hidden (pq1).

**Line 2021**, before `if (a_state.reshown > 0 && a_state.reshownLogs < 20 && now - a_state.reshownSaid > std::chrono::seconds(1)) {`:

A piece the game shows again each frame would be seen between these looks.

**Line 2039**, before `template <class F>`:

[Hands] bMirrorByShape: a_each(shape, its renderer data) for every mesh drawn under a_root whose points can be read on the CPU,
as [Physics] bWeaponShape reads them: none culled or skinned, nor a flame or a glow, drawn by an effect shader.

**Line 2070**, before `struct Unpublished`:

Whatever way this returns before the sight and the markers are worked out, none are drawn: out of first person, a beam would otherwise hang where it was.

**Line 2103**, before `const bool haveGameWeapon = bones.weapon >= 0 && tree->bone[bones.weapon].node;`:

[Hands] bPlaceGunParticles: the weapon's node as the game left it, before anything here moves it.

**Line 2107**, before `if (bones.weapon >= 0) {`:

The weapon's node against the right hand as the animation has it: left-handed, what's there may be what was written last frame.

**Line 2115**, before `auto* const node = tree->bone[bones.weapon].node.get();`:

A near hold kept from another weapon isn't this one's: a weapon held farther out than fGunHoldMostUnits would keep it for good.

**Line 2120**, before `if (!g_wroteWeapon || g_wroteForShot || apart(now, g_weaponWrote) > 1e-4f) {`:

Kept for a shot, it's looked at each frame: the animation may have come back to the very hold written, which would read as nothing new.

**Line 2126**, before `const bool keep = s.reloadHammerHoldStill && reload::SinceHammerFell() < s.reloadHammerHoldStillSeconds;`:

[Reload] bHammerHoldStill: the hold before the shot while the fire animation thumbs the hammer back.

**Line 2135**, before `if (inHand && inHand == g_gunHandPlaceFor) {`:

[Hands] sGunHandPlaces: the gun moved back in the hand to its own place for it, so the hand holds that place as it would
the origin; the node's written so below.

**Line 2150**, before `g_support = {};`:

The game's own hold for the left hand, before step 1 moves anything.

**Line 2180**, before `const auto apart = [](const Xform& a, const Xform& b) {`:

Whether the animation wrote the left hand this frame, or it's still what this code left there.

**Line 2195**, before `const m::Vec3 headAt{ root->world.translate.x - player->data.location.x, root->world.translate.y - player->data.location.y, root->world.translate.z - `:

The head in first-person space: world minus the player's location.

**Line 2199**, before `const m::Mat3 body = m::RotZ(-heading);`:

1. The skeleton under the head, by the player's heading alone.

**Line 2214**, before `auto* muzzle = FireNode(tree, bones.weapon);`:

2. The hands.

**Line 2216**, before `auto* weaponNode = bones.weapon >= 0 ? tree->bone[bones.weapon].node.get() : nullptr;`:

A gun goes on the controller and the hand follows, however the animation holds it. Something swung stays in the hand: its
length runs out of the top of the fist, and laid along the barrel's line it would bend the wrist a quarter turn.

**Line 2239**, before `if (s.strayWeaponInHand) {`:

[Hands] bStrayWeaponInHand: the weapon's models, first-person and the body's, off the skeletons' roots and into the hand. Not only
drawn: equipped and put away, a weapon stays on its bone, where the game hides it, but a stray one stayed on the floor (xbt5).

**Line 2247**, before `RE::NiAVObject* held = drawn && weaponNode && !weaponNode->children.empty() ? weaponNode->children[0].get() : nullptr;`:

Which weapon is out, and how it sits.

**Line 2267**, before `g_gunHandPlaceFor = nullptr;`:

[Hands] sGunHandPlaces: a gun held at a place of its own. Left-handed, bLeftHandedSwapsPlaces: at the middle of its sTwoHandGrips
place, the left one, and the other hand has this one (below).

**Line 2282**, before `const auto other = g_savedOther.find(s_heldKey);`:

magpose's keys are kept lines of the weapon's section; sMagazine and sRound are LoadGrips' own.

**Line 2284**, before `const WeaponHolds holds = HoldsFromLines(api::WithPatchLines(s_heldKey, other != g_savedOther.end() ? other->second : std::vector<std::string>{}));`:

A compatibility patch's magazine and round keys where the section has none of that name (Api.cpp).

**Line 2286**, before `const std::vector<std::string> fitted = holds.magazineByMod.empty() ? std::vector<std::string>{} : FittedModKeys(s_heldForm);`:

A magazine mod with keys of its own uses them in place of the gun's, all four as a set.

**Line 2301**, before `const int side = 1 - s.gunHand;`:

Which hold the hand that isn't the gun's takes, and from which key.

**Line 2311**, before `g_swungSavedOn = false;`:

[Hands] bSwungHolds: something swung with a saved hold in the hand (magpose writes sSwungHold): x,y,z units on the hand bone,
then pitch,yaw,roll degrees, the weapon node's frame as the animation's hold has it.

**Line 2329**, before `auto* const heldWeapon = s_heldForm ? s_heldForm->As<RE::TESObjectWEAP>() : nullptr;`:

[Hands] bSwungHolds: the saved hold goes in while the animation has the weapon in the hand, not the open Pip-Boy's 224 units off
([Physics] fWeaponLineMostUnits). The drawn node, the left hand's copy of it and the weapon's line all take it from here.
[Hands] fSwungTurn*Degrees: every melee weapon turned in the fist, after its own hold, about the controller's axes as the weapon's
grip puts the hand on it. With no saved hold, the animation's turned, as it moves.
Not a weapon worn on the fist, the game's hand-to-hand type: gloves, knuckles, the Power Fist, the Deathclaw Gauntlet, the Meat Hook.

**Line 2337**, before `constexpr m::Vec3 kTwoHandedRest{ 4.511f, -2.634f, 31.748f };   // the five holds measured 17 November (swh2)`:

[Hands] sSwungHoldTwoHanded: a two-handed weapon with no saved hold is held there while it's out. The game's animations hold
one 31.7 units up the weapon at rest and at the bats' 4.9 in a blow, so the Shishkebab and the Chinese Greatsword slid 27 units
along the hand with each blow and rested with the hand on the blade (the user's play test of 5 December, F10 15:13:33). A weapon
is two-handed once the animation has held it at that rest for 0.3 s: not by its type, as the boards' own hold (14.8 units up)
and the bats' are steady, nor by a long hold alone, as the Pip-Boy's moves anything held 224 units.

**Line 2348**, before `static std::set<std::string> s_twoKeys;`:

Each weapon found two-handed this session: held there from its next draw's first frame. The first time, the hand was on the
blade from the draw till the 0.3 s were up, then jumped to the hilt (drw0: 10.4 to 10.9 s, and again on equipping it again).
The 0.3 s stay: a weapon swapped in has the last one's hold a moment.

**Line 2394**, before `mirror::Plane swungPlane;`:

[Hands] bMirrorByShape: something swung in the left hand, turned about the way it's the same either side of, not its x for all.
Found from its meshes as it comes into the hand, and again when more of them can be read (the Shishkebab's come half a second
apart); each weapon's is kept for the session, so drawn again it's there from the first frame.

**Line 2408**, before `const std::uint32_t points = DrawnPoints(held);`:

Fewer than before for a couple of seconds is another fit of the weapon; for less, its meshes are still coming.

**Line 2439**, before `if (held && !muzzle && bones.weapon >= 0 && !s_heldKey.empty() && (s.weaponLineMost <= 0 || g_holdLive <= s.weaponLineMost)) {`:

The animation's own hold of something swung, as sSwungHold would have it, where magpose starts: logged when it has stayed within
half a unit for a second, and again if it settles somewhere else (a draw that pauses on the way), so the last line is the hold.

**Line 2447**, before `if (m::Length(m::Sub(g_animLive.t, s_animAt)) > 0.5f || s_animKey != s_heldKey) { s_animAt = g_animLive.t; s_animSince = nowAnim; s_animKey = s_heldKe`:

A new weapon's model comes before its animation: the last weapon's hold stays a moment, and mustn't be taken for this one's.

**Line 2454**, before `const float kept = m::Length(m::Sub(g_animWeapon.t, g_animLive.t));`:

NearHold's copy ([Hands] fGunHoldMostUnits) can keep the last weapon's near hold for one held farther out: said, as the
left-handed path and the shot hold use it.

**Line 2462**, before `m::Vec3 gunWrist{};`:

[Hands] bTurnsAtWrist: a drawn gun moved on its own axes so the hand its animation draws on it is where its controller has the hand,
as a pistol's is: the Steyr AUG's animation drew the hand 14 units from there, the 10mm's 1.2, the Combat Rifle's 2.4 and the
BR55's 3.2 (wwr0, 3 December), and the AUG turned round a point in its stock. Taken from the hold the hand is drawn with once it
has stayed put for half a second with the gun drawn and nearer the hand than 20 units (not the open Pip-Boy's 200), and kept for
that gun: the animation moving it in a shot or a reload clip moves the hand, not the gun. Each gun's is kept for the session, so
drawn again it's there at once; the first time it eases in.

**Line 2500**, before `const auto gunState = player->gunState;`:

Not in a shot, a reload, a throw or against a wall: the game's gun state then is one of its holds' own.

**Line 2524**, before `const m::Vec3 left = m::Sub(s_wristTo, s_wristUsed);`:

Over about a fifth of a second: the AUG's 14 units at once would be a jump.

**Line 2530**, before `if (gun && held && held == g_gunHandPlaceFor) gunWrist = m::Sub(gunWrist, g_gunHandPlace);`:

[Hands] sGunHandPlaces: the gun moved back on its controller by its place, the whole of it, so the hand there holds it.

**Line 2536**, before `static auto s_lastAdjust = std::chrono::steady_clock::now();`:

Adjusting: both sticks held in starts and stops it. Sticks change the grip, right A saves, right B puts it back, left A goes to the default.

**Line 2541**, before `{`:

[Menu] bEnabled: the hold opens and closes NGVR's menu instead, and the menu asks for adjusting by its button.

**Line 2564**, before `const bool magazineHold = held && muzzle && holdingSomething && !menu::IsOpen();`:

A magazine in the left hand takes the hold even with the menu on: the menu would drop it (Reload lets go in a menu), so its
button can't reach it. The user, 2026-11-07: "Holding the magazine and both sticks in just opens the config menu".

**Line 2567**, before `const int objectSide = s.grabSavedHolds && !g_adjusting && !menu::IsOpen() ? grab::HoldingSide() : -1;`:

[Grab] bSavedHolds: a thing picked up takes the hold the same way, the menu would make the hand let go of it too.

**Line 2581**, before `s_holdIsRound = holdingRound;`:

A magazine in the left hand: it's the magazine's hold that's adjusted, against where bHeldInGrip puts it. A round
([Reload] bSingleRounds) has its own hold, against where the reload puts it.

**Line 2588**, before `g_learningByHand = s.reloadLearnByHand && s.reloadHeldInGrip && !s_holdIsRound;`:

[Reload] bLearnByHand: a magazine's hold is placed by hand. It's a move from where bHeldInGrip puts it, so needs that.

**Line 2602**, before `const bool still = grab::AdjustStillHeld();`:

The thing can be dropped, taken from the hand or lost meanwhile: that ends it unsaved.

**Line 2621**, before `const bool bothSticks = (l.buttons & kStickClick) && (r.buttons & kStickClick);`:

The magazine can be in the hand, in the gun or gone meanwhile: only the gun put away or changed ends it unsaved.

**Line 2705**, before `static float s_kick = 0;`:

The gun's kick, and the pulse in the controller.

**Line 2719**, before `static TwoHand s_two;`:

Both hands on a gun. This is at the head's place, and the shots' at the origin, which doesn't change where the hands are to each other.

**Line 2729**, before `static Support s_hold;`:

The game's hold for the left hand on this weapon: this frame's if it's on the gun, or the last one that was, so a reload or a
swap that takes the animation's hand away doesn't take it off the gun.

**Line 2734**, before `const bool gameReloading = player && static_cast<RE::GUN_STATE>(static_cast<std::uint32_t>(player->gunState)) == RE::GUN_STATE::kReloading;`:

[Hands] bTwoHandGripKeptInReload: not while the game reloads. Its animation's left hand can go to a part on top of the barrel that
still reads as on the gun: the Junk Jet's to its lid, 11.7 units off the line (JunkJet\WPNReload.hkx), so the left hand held on it
went up to the lid and back (the user's weapon test, 23 Nov).

**Line 2739**, before `static std::string s_placeKey = "-";`:

[Hands] sTwoHandGrips: this weapon's own place for the off hand. Its off hand isn't moved to the animation's hold: the Minigun's
animation holds its top handle 30 units along, and the user wanted the rear grip (the weapon test of 27 November).

**Line 2758**, before `constexpr float kHoldBackUnits = 2.0f;`:

[Hands] fTwoHandHoldAfterShotSeconds: after a shot from a gun whose action the hand works (bWorkBolt, bWorkPump), or whose hammer
the hand cocks ([Reload] bHammers), the hold stays where it was until the animation's left hand has left it and come back within
kHoldBackUnits, or that long has passed. Another gun's hand rides its action as before. The game's own action after a shot takes
its left hand off the fore-end: the Remington Model 700's bolt cycle brought it 8 units back to the bolt and up past the face, and
the drawn hand went with it, the forearm filling the view (rbs1, batch-1874; the user, 30 November: "the remington has started the
'work the bolt' animation"). The Pipe Revolver's fire animation thumbs the hammer back and the hand holding it under went up and
down with that (the user's weapon test of 8 December, 18:53: "as with the remington").

**Line 2803**, before `const Xform gunNow = s_carry.on ? CarriedGun(heldNow, offController, s_carry) : heldNow;`:

Carried by the other hand, the gun's where that hand has it, so the two-hand hold is judged from there.

**Line 2805**, before `HeldBounds box;`:

[Hands] bTwoHandReachBox: the box round what's held, measured on the weapon node's frame as the gun's here is.

**Line 2812**, before `if (placed && offPressed) {`:

A weapon with its own place: every press says how far the palm was from it, taken or not, as the play log had no way to say why
the Minigun's rear grip wasn't taken (the user's play test of 30 November, answer 46).

**Line 2821**, before `if (s_two.on && !wasOn && s.logShots) {`:

[Debug] bLogShots: each take, where it took hold against where the palm is on the gun, and how far that turns the gun at full
weight, about the pivot it turns about ([Hands] bTurnsAtWrist): a take with the palm off the barrel's line turns it at once.

**Line 2836**, before `const m::Vec3 gripOnGun = Apply(HandOnHeldGun(gunSide, gunWrist), m::Vec3{ s.twoHandPalm, 0, 0 });`:

[Hands] bOffHandCarries: the gun hand's grip lets go with it, and the other hand carries the gun as the two held it. Its palm
as it would be holding the gun by its grip, against the gun's grip, says when a press takes it back.

**Line 2856**, before `static bool s_wasOn = false;`:

The gun hand's wrist against the gun the two hands hold, the user's NVVR design for a lever: in the one-handed gun's own
axes (x right, y along the barrel, z up) the off palm rises as the wrist turns down. From where it was as they took hold,
since the palm needn't be on the barrel's line.

**Line 2864**, before `const float reach = m::Length(d);`:

[Reload] bWorkPump: and the off palm come back towards the gun hand since they took hold, the forend drawn back. Its
distance, not its place along the barrel, so the wrist's turn doesn't count.

**Line 2887**, before `const bool reloading = s.handsArmorHideOnReload && (reload::HoldingMagazine() || reload::HoldingRound());`:

[Hands] bPowerArmorHideOnReload: and while the off hand holds a magazine or a round, as it comes up to the gun past the
same plates (the user's play test of 2026-11-19, item 18).

**Line 2897**, before `static TwoHand s_twoMelee;`:

[Hands] bTwoHandMelee: both hands on something swung, by its line as its physics body has it (WeaponLine, on the same frame).

**Line 2924**, before `static m::Vec3 s_push{};`:

A gun comes back from what it would go through: first the hand, on the line from the head, then the barrel from where the hand ends up.
Worked out from where the controllers have it, not where it was last drawn, so it doesn't feed on itself. [Physics] bMeleeStopsAtWalls:
something swung the same way, to the far end of its line (WeaponLine, on the same frame).

**Line 2955**, before `static bipod::Rest s_rest;`:

[Physics] bBipod: the barrel resting on something solid, the gun hand's lone stick click latches it there, and the hand aims it
about the point it rests on (BipodLogic.h). Worked out here alone, in the world, and handed to the other places as the rested gun
in the frame of the gun as the controllers have it: their frames differ from this one by a move, so each can take it as it is.

**Line 2998**, before `const m::Vec3 rests = Apply(rested, s_rest.support), muzzleAt = Apply(rested, chain.t);`:

The point it rests on as the rested gun has it, and its muzzle. The muzzle the game drew is in bLogShots' shot
lines: the tree here still holds the animation's.

**Line 3010**, before `bipod::Under under[5];`:

What's under the barrel: rays down from five points from the grip to the muzzle, from the top of the barrel's
capsule to fBipodReachUnits under its underside.

**Line 3026**, before `const m::Vec3 from = drawnWorld.t, to = Apply(drawnWorld, chain.t);`:

Where the barrel is, and what the rays found under each of the five points.

**Line 3040**, before `if (bipod::Latch(s_rest, freeWorld, s_push, under[at].point, grip, kBipodLeast)) {`:

As it's drawn: after this the push is in what's handed on, and the push itself is 0.

**Line 3074**, before `const m::Vec3 pushOut = s_rest.latched || s_bipodBack >= 0 ? m::Vec3{} : s_push;`:

Rested or on the way back, what a wall would do is in the delta already.

**Line 3078**, before `static stab::Pin s_pin;`:

[Melee] bStab: a blade stuck in someone held where it went in, moving with that part of them, sliding along its own way as the
hand does (StabLogic.h), and handed on as the bipod's is. Out when it's pulled back out or the hand's too far from it, then back
in the hand over fStabReturnSeconds. Where the weapon's drawn, the place Melee.cpp pins it in (DrawnShift): WorldWeapon has the
game's camera root in it without [Physics] bHandsAtView, 8.5 units off (stb2).

**Line 3110**, before `const stab::Held h = stab::HeldAt(s_pin, ToXform(s_into->world), freeWorld, s.stabPullUnits);`:

[Melee] fStabPullUnits: with a slack, it holds as deep as it has got till the hand's pulled that far back.

**Line 3153**, before `const bool leftGun = s.leftHanded && held && bones.weapon >= 0 && bones.arm[1].hand >= 0 && tree->bone[bones.weapon].parent == bones.arm[1].hand;`:

The gun's hand first: with the game's hold, the other goes on the gun where the first has put it. Each i is a hand as it is, 0 left.
Left-handed ([Hands] bLeftHanded) the gun is in the left hand, but its node hangs off the right hand bone, so once both are
posed the node is moved, from the right hand, to where the gun is (below).

**Line 3167**, before `const float stroke = gun && held ? reload::LeverStroke() : 0.0f;`:

[Reload] bHandOnLever: the lever worked by the wrist, the gun hand is drawn this far from the grip toward where its controller
has it, so it goes down with the wrist; the gun stays where the two hands hold it. Right-handed the gun's node hangs off that
hand, so it's put back on the gun below, as left-handed.

**Line 3189**, before `const bool freeHand = gunHand && gun && s_carry.on;`:

[Hands] bOffHandCarries: the other hand carrying the gun, the gun hand's free, on its controller as the other hand is.

**Line 3193**, after `else if (gunHand && gun && !s.leftHanded) handAt = Compose(gunAt, Inverse(g_animWeapon));`: wherever the animation holds it against the gun (not what NGVR last wrote there)

**Line 3196**, before `if (gunHand && held && s.logGrip) {`:

[Hands] bLogGrip: the drawn gun hand's wrist against where its controller has the hand, twice a second, with how far NGVR has
turned the weapon off its controller (two hands, the kick) and how far the animation holds it from the hand.

**Line 3226**, before `weaponAt = gun ? gunAt : Compose(handAt, mirror::OtherHand(swungSaved ? g_swungPlace : g_animWeapon, swungPlane));`:

A gun's frame is where the gun's drawn; something swung hangs off the hand as the animation has it against the right, mirrored.

**Line 3230**, before `const float onGun = !gunHand && haveRightGun && s.twoHandAnimationGrip && s_hold.ok ? s_two.weight : 0.0f;`:

Two hands on the gun: the other swings to where the game's animation holds it, as the hold swings in. The hold is the left hand's;
left-handed it's mirrored onto the right, its fingers too ([Hands] bMirrorGunFingers).

**Line 3236**, before `bool& s_slideTaken = g_twoHandSlideTaken;`:

[Hands] fTwoHandSlideMetres: the hold slid back along the barrel (the gun's y) to the palm's place along it, by up to that,
never nearer the grip than fTwoHandSlideNearestMetres. The Remington's hold is 17 units beyond a palm held as the user held
it, so the arm was drawn straight from the shoulder past the eyes (the user's play test of 4 December, F10 12:28; rmc0).
[Hands] bTwoHandSlideFollows: 0 = slid once, to where the hand took the barrel, and kept there while both hands hold it;
following the hand, it slid up and down the Remington's barrel (the user's play test of 6 December).

**Line 3268**, before `const float share = std::clamp(s.twoHandAnimationTurn, 0.0f, 1.0f);`:

[Hands] fTwoHandAnimationTurn: the hand takes this share of the animation's turn on the gun and the rest of its controller's,
its palm kept on the animation's place. With all of it the arm came from the controller and the hand from the animation:
on the Lever Action the wrist bent back with the fingers pointing up (the user's weapon test of 27 November, F10 23:37:33).

**Line 3288**, before `const float onPlace = !gunHand && haveRightGun && placed && s.twoHandAnimationGrip && s_two.atPlace ? s_two.weight : 0.0f;`:

bTwoHandAnimationGrip on a weapon with its own place ([Hands] sTwoHandGrips), which has no animation's hold: the hand's palm kept
on the point of the place it took, turned as its controller is. It was left at the controller, so moving the hand off the
Minigun's and the CZ53-V's rear handle took it off the handle while the two still held the gun (the user's play test of 4
December: "I can move my hand away and it doesn't stay wrapped around the handle").

**Line 3304**, before `const float onSwung = !gunHand && haveSwungAt && s.twoHandMeleeHandStays ? s_twoMelee.weight : 0.0f;`:

[Hands] bTwoHandMeleeHandStays: two hands on something swung, the off hand's palm kept on the point of its line it took, turned
as its controller is. Left at the controller, it slid along the Shishkebab's handle as the hands came apart or together, the
weapon pointed at it (the user's play test of 6 December).

**Line 3319**, before `if (gunHand == s_carry.on) {`:

[Reload] bHandOnBolt: holding the bolt, the hand's carried with it, its palm kept where it was on the bolt as it took it, turned
as its controller is (the bolt turning up shouldn't roll the hand); let go, it's back on its controller. The hand that isn't the
gun's, or the gun's while the other carries the gun ([Hands] bOffHandCarries).

**Line 3334**, before `const float w = std::clamp(onGun, 0.0f, 1.0f);`:

[Hands] fTwoHandWrist*MostDegrees: the off hand on the gun turned about the wrist to within them, as much as it's on the gun.

**Line 3340**, before `if (s.fingers && !(gunHand && held && !s.leftHanded && !freeHand)) PoseFingers(tree, bones, i, hand, kickDt);`:

What's in the right hand has the fingers the animation gave it; left-handed, they come from the controllers but for what's below.

**Line 3342**, before `const bool mirrorFingers = s.fingers && gunHand && leftGun && i == 0 && g_animFingers.have && !throwing::Active();`:

[Hands] bMirrorByShape: but something swung, in the left, has those the animation gives the right, mirrored: from the controller
they were open on it unless its grip was held. Not while a throwable's in the hand in its place.

**Line 3346**, before `const bool gunFingers = mirrorFingers && gun && s.mirrorGunFingers && !freeHand;`:

[Hands] bMirrorGunFingers: and on a gun, but not while the other hand carries it off this one.

**Line 3364**, before `if (gunHand) {`:

[Reload] bHammerThumbStill: while a hammer's down by hand, the gun hand's thumb as it was before the shot. The game's fire
animation thumbs the hammer back about 0.6 s after each shot (rvh1, the Pipe Revolver), which does nothing with it held down.

**Line 3369**, before `const bool afterFire = held && s.reloadHammerThumbStill && reload::HammerFireThumbHeld();`:

fHammerThumbStillSeconds: and for a while after the gun's own WeaponFire, the hammer seen down or not.

**Line 3372**, before `static Xform s_atShot[3]{};`:

With [Reload] bLog, for 2.5 s after each of a hand-cocked gun's shots (its graph's WeaponFire): the thumb's turn from where it
was drawn at the shot, the animation's and as drawn, the most of each, flick strokes left out.

**Line 3405**, before `float thumbStroke = 0;`:

[Reload] bHammerThumbStroke: a flick's thumb, its three joints bent so its tip goes to the hammer's spur (ReachTurns), and back
again. Its tip is past its last joint by most of the joint before's length. All measured where NGVR draws them this frame: the
hand from handAt and the thumb's locals, the spur on the drawn gun. The bones' and the gun's own worlds are the game's last
pose (the tip was 58 units from the spur by them, trx1); a turn at the base alone left it 5.4 units off (trx3).

**Line 3450**, before `if (onGun > 0 && (!s.leftHanded || s.mirrorGunFingers)) {`:

The off hand's fingers on the barrel: the animation's left hand's, left-handed mirrored onto the right ([Hands] bMirrorGunFingers).

**Line 3476**, before `g_wroteWeapon = false;`:

Left-handed: the weapon's node, a child of the right hand bone, moved to the gun in the left. From where the right hand was put,
not where the bones last were, which the update below hasn't made yet; the right hand where it is, if it wasn't put.

**Line 3480**, before `static bool s_rodeRightWas = false, s_swungWroteWas = false, s_placeWroteWas = false;`:

The ride over, the node goes back to the animation's place on the hand, in case the animation doesn't write it every frame:
what was written for the ride would otherwise be taken for the animation's from the next frame.

**Line 3499**, before `PutLocal(tree, bones.weapon, g_animWeapon);`:

[Reload] bHammerHoldStill: the gun where the kept hold has it in the hand, at the controller, not where the fire animation has
moved it in the hand: the hand's put from the same hold, so without this the gun would go where the hand would have.

**Line 3506**, before `PutLocal(tree, bones.weapon, g_animWeapon);`:

[Hands] sGunHandPlaces: the gun moved back in the hand to its own place for it, as g_animWeapon has it.

**Line 3512**, before `PutLocal(tree, bones.weapon, g_swungPlace);`:

[Hands] bSwungHolds: the saved hold in the hand in place of the animation's; fSwungTurn*Degrees turned.

**Line 3518**, before `if (s_swungWroteWas && !swungWrote && !g_wroteWeapon && bones.weapon >= 0) PutLocal(tree, bones.weapon, g_animLive);   // not NearHold's kept copy`:

The saved hold over, the node goes back to the animation's, as after the ride above.

**Line 3523**, before `if (bones.pipboy >= 0) {`:

[Pipboy] bTapeHoldsPipboy: the game's animation of a tape going into the deck turns the Pip-Boy on the forearm (PipboyBone),
screen up, from about 0.6 s after the tape went in for a couple of seconds (tpd1), as the flat game lifts it to the face. NGVR's
forearm is where yours is, so the Pip-Boy turned over on a still wrist (the play test of 2026-11-25, item 53: "the pip boy model
sort of renders twice?"). Through a load bTapeInHand started, the Pip-Boy keeps the place on the forearm it had before, till
the animation has it back within a degree for 0.2 s, or fTapeHoldSeconds at most.

**Line 3569**, before `if (weaponNode && drawn) {`:

Where the weapon's node is drawn, in the world (first-person space plus the player's place, as the wall stop has it), for [Physics]
bLog to set beside where its body is put.

**Line 3577**, before `if (s.reloadLog && gun && weaponNode && bones.arm[gunSide].hand >= 0) {`:

[Reload] bLog with bHammers: for 2 s after a hammer falls, the gun hand as drawn against the gun as drawn, from how it sat at the
shot, each 0.1 s, on or off bHammerHoldStill: whether the hand moves along the handle.

**Line 3593**, before `if (s.reloadLog && s.reloadWorkLever && gun && weaponNode && bones.arm[gunSide].hand >= 0 && bones.arm[offSide].hand >= 0) {`:

[Reload] bLog with bWorkLever: through the stroke, the gun hand as drawn against the gun as drawn, from how it sat with the lever
home, and the gun against the other hand, which mustn't move as the gun hand does (bHandOnLever).

**Line 3613**, before `if (s.logGrip && held && bones.weapon >= 0 && bones.arm[0].hand >= 0 && bones.arm[1].hand >= 0) {`:

bLogGrip: the weapon's node as drawn, against each hand bone, so which hand holds it shows ([Hands] bLeftHanded).

**Line 3622**, before `if (gun) {`:

The shot's flash and smoke onto the gun as it's now drawn. bLogShots: where they were, for a while after each shot.

**Line 3631**, before `if (s.logGrip && !s.leftHanded && s_two.on && haveRightGun && s_hold.ok && bones.arm[0].hand >= 0) {`:

bLogGrip: where the left hand is drawn against the drawn weapon, against the game's hold it was meant to take.

**Line 3643**, before `if (s.logHandDamping && bones.arm[gunSide].hand >= 0) {`:

bLogHandDamping: the right hand as drawn, from the bones after the update, each frame for a while after its controller jumped.

**Line 3655**, before `{`:

[Laser] bHideWeaponInMenus, bHideWeaponInQuick, bHideWeaponInSettings: the weapon's node culled while that laser shows, so the
laser's hand is only a hand. The model hangs under the node, so its line and hulls can still be read from it (partsOf starts
at the model). Its sight, its scope's picture, its physics body and its melee hits go too (WorldWeapon).

**Line 3667**, before `const bool show = drawn && s_hidNode.get() == weaponNode;`:

Shown again only while it's drawn and the node's still this skeleton's: the game culls the node itself while the weapon's
put away, and shows it again on the draw, so a weapon put away while hidden is left to the game.

**Line 3684**, before `const bool gunUnseen = s.scopeSkipHiddenGun && weaponNode && weaponNode->GetAppCulled();`:

[Scope] bSkipHiddenGun: no scope while the gun's node is culled: a throwable in the hand (Throw.cpp), the Pip-Boy (the game's).
Its picture went on drawing on the eyepiece where the gun wasn't, over a pulled molotov (the user's F10 of 2026-11-17 23:47:54),
and its render went on costing the GPU (0.30 ms a frame in the harness, smo0).

**Line 3697**, before `static RE::NiPointer<RE::NiAVObject>& s_walked = Forever<RE::NiPointer<RE::NiAVObject>>();`:

Each new model at once, then every 30th frame for a blade or other part attached a moment after.

**Line 3711**, before `static RE::NiPointer<RE::NiAVObject>& s_pairedFor = Forever<RE::NiPointer<RE::NiAVObject>>();`:

Paired again for each new model, and every 30th frame for an addon attached a moment after (the overheat light comes with
the first heat). Only a weapon with a light in it pays for the walk after that.

**Line 3729**, before `const m::Vec3 place{ player->data.location.x, player->data.location.y, player->data.location.z };`:

Where the first-person copy's light is on the drawn weapon: its nodes' own places down from the weapon node as it's drawn (their
world is still the animation's here), in the world. The renderer copies the light's world place into its BSLight (+0x90, at
0x1421c0098) as each eye is drawn, after the game's own updates have put it on the game's grip again (two write watches,
mgf13 to mgf15): written here, as its world or its local, it never reached the eyes (mgf4, mgf6, mgf12). So it's kept for
NoteBeamsAtEye, which writes it just before each eye.

**Line 3752**, before `if (g_flameHook && gun && muzzle && weaponNode && haveGameWeapon) {`:

[Hands] bPlaceFlames: the muzzle as the game's animation holds it and as it's drawn, for the flames' update on the game's thread.
Kept only when the game has posed the weapon since the last frame drawn, not from what this function wrote last time.

**Line 3767**, after `{`: WorldMuzzle's muzzle on the gun

**Line 3777**, before `{`:

The laser sight: from the muzzle along the barrel to what it meets, into tracking space for the eyes. And the grab markers, from the game's world the same way.

**Line 3809**, before `const bool sightOut = !s.sightDrawnOnly || player->weaponState == RE::WEAPON_STATE::kDrawn;`:

no gun drawn while its magazine is placed by hand, or while a laser shows; [GunPalette] bLaserSwitchSight: off for this gun
[Sight] bDrawnOnly: and only with the gun out, not as it's drawn or put away. Put away by the side holster's press, the gun is
hidden at once, but the game holds it drawn through its put-away animation (1.1 s for the SG550), and the beam went on from the
hidden muzzle as that swung it down (the user's weapon test of 10 December, 11:35: "it shows when holstering").

**Line 3839**, before `{`:

Where the pick meets something, for a HUD piece hung beside what you'd activate ([HandHud.Loot], sOn=target), and this frame's
way from the game's world to tracking space, for that piece to stay put in the world while you move.

**Line 3846**, before `const bool only = s.handHudTargetOnlyWhilePicked && g_pickHook;`:

[HandHud] bTargetOnlyWhilePicked: a point only while the game's pick is on something, and within the game's reach for it
along the line: the line could pass over what was picked and meet the floor metres behind, where the list then hung for
a moment (lfm0, lfm1: 4.6 m off; the user's log, 2 to 3.6 m).

**Line 3851**, before `if (s.handHudTargetOnPickLine && s.pickSmoothSeconds > 0) EasedLine(CurrentPickSide(s), origin, along);`:

[HandHud] bTargetOnPickLine: with [Activate] fSmoothSeconds the game's pick goes along an eased line, behind a moving
hand, so the hand's own line could miss what the pick met and meet what's behind it (the floor, metres off).

**Line 3883**, before `static std::vector<std::string> s_effectParts;`:

[Physics] bWeaponShape: every point of each mesh under a_root, on the frame a_onFrame carries a_weaponNode's into, as the line's
are. From the vertices the game keeps on the CPU (ShapeLogic.h), as Reload measures a magazine; a skinned or culled mesh has none.
A mesh drawn by an effect shader (a flame, a glow) isn't solid: left out, its name kept for the log ([Physics] bWeaponLineFromMeshes).

**Line 3911**, before `static RE::NiPointer<RE::NiAVObject>& s_lineOf = Forever<RE::NiPointer<RE::NiAVObject>>();   // held, so a new model can't come at its address unseen`:

What's in the hand, as a line for its body in the physics world. A few frames after it appears, by when its bound has been worked out.

**Line 3925**, before `if (swungPlaneNew) s_lineIn = std::max(s_lineIn, 1);   // [Hands] bMirrorByShape: it's elsewhere in the hand now`:

[Physics] fWeaponLineMostUnits, fWeaponLineStillSeconds, fWeaponLineMoveUnits: something swung follows the animation's hold of its
node, which an open Pip-Boy puts 224 units off and some weapons settle into only after they're drawn.

**Line 3955**, before `const auto& bound = held->worldBound;`:

Something swung stays in the hand, so its frame is the hand's and the node hangs off that.

**Line 3958**, before `const Xform hold = swungHold;`:

Left-handed it hangs off the left hand as the animation has it against the right, mirrored.

**Line 3961**, before `const float apart = m::Length(hold.t);`:

[Physics] fWeaponLineMostUnits: held out of sight (a Pip-Boy open, or coming back as it closes), it's measured later.

**Line 3978**, before `const bool mirrorLine = s.leftHanded && s.mirrorByShape;`:

[Hands] bMirrorByShape: the line runs from the node's origin, which isn't on the plane the model's the same either side of,
so the left's is the right hand's across the frame's x, not its own node's: the Power Fist's and the Deathclaw Gauntlet's
ran another way (batch-2260's mlnm2).

**Line 3990**, before `if (s.weaponLineFromMeshes && line.any) {`:

[Physics] bWeaponLineFromMeshes: the far end where its drawn meshes reach along the line, not where its bound does. The
Shishkebab's bound reached 144 units from the hand, twice its blade, so walls stopped it far off (the user's play test of
6 December).

**Line 4002**, before `const bool partial = reach < boundLength * 0.3f;`:

Under a third of the bound, the meshes may not all be readable yet (the Shishkebab's read 1, then 3, half a second
apart): the bound's kept.

**Line 4024**, before `if (s.borrowEdgeParts || (s.twoHand && s.twoHandReachBox) || !s.reloadGateNearGun.empty()) {   // and [Hands] bTwoHandReachBox's, [Reload] sGateNearGu`:

[Stereo] bBorrowEdgeParts: the box round every point of what's held, on the weapon node's own frame, so the borrow can find
where it's drawn more closely than its bound's ball says.

**Line 4095**, before `REX::INFO("body: arm {}: the first-person elbow was {:.1f} units from the body's, now {:.1f}; the hand {:.1f} from where it was meant to be; its forea`:

The forearm drawn from the elbow to the hand against its own: what's past that stretches the skin at the wrist.

**Line 4124**, before `const std::uint32_t other = g_otherRef.load();`:

sHand's line has the game's pick and meets something; the other's meets something too, at a pick in the last quarter second:
the same thing as well, as each hand has its own prompt (the play test of 2026-11-20, Q1: "It should come up for each hand").

**Line 4162**, before `static m::Mat3 HoldAxes(int a_side) { return Inverse(Compose(GunOnController(a_side, GunGripDefault()), HandOnGun(a_side))).r; }`:

That controller's axes in its hand bone's, as the hand is put on its controller, so the sticks move a hold as they move a grip.

**Line 4166**, before `static Xform HoldOf(const HoldSet& a_set, int a_gunHand)`:

A magazine's or a round's hold, as a turn and a move in the bone's axes of the hand that isn't the gun's: the right hand's own
(sMagazineRight) as it is, or else the left's mirrored (HeldPoseLogic.h, HoldFor).

**Line 4194**, before `void SetMagazineHoldFrom(const Xform& a_hold)`:

HoldOf backwards, for the magazine's hold: what puts it at a_hold, a turn and a move in the bone's axes of the hand that isn't the gun's.

**Line 4205**, before `mirror::Plane MirrorPlaneOf(RE::NiAVObject* a_root, const RE::NiAVObject* a_top, int& a_meshes)`:

A setting in a weapon's section of NGVR-Weapons.ini that the file's writer keeps as it was (magpose's), by its name, case aside.

**Line 4243**, before `auto patched = api::WeaponValue(a_key, a_name);`:

None in the player's file: a compatibility patch's (Api.cpp), never written into it.

**Line 4257**, before `auto patched = api::WeaponValue(a_key, "sBreech");`:

A compatibility patch's opening counts as known, so bLearnBreeches doesn't learn and save one over it.

**Line 4328**, before `namespace`:

[Physics] bHandsAtView. Called from the camera's update before the headset places the camera, the root is where the game left it: on
the move it trails the player (23 units at a run in 1.11.240, Camera.cpp) and it sits off the headset's in height (8.5 units with the
fake headset, Reload.cpp's ej2 and ej3), while the arms are drawn from where the headset puts it. The shift from the one to the other,
as the headset's root sat off the player at the last update, as Reload.cpp has done for a magazine let go. Once the headset has placed
the root this frame, it's nothing.

**Line 4335**, before `m::Vec3 HeadsetOffGame()`:

The headset's root, as it sat off the player at the last update, against the game's camera root as it is now.

**Line 4381**, before `const bool onGun = a_side == gun && g_gunDrawn && !g_carried;`:

The gun hand holds the gun by its grip, unless the other hand carries it ([Hands] bOffHandCarries): then it's free, as the other is.
