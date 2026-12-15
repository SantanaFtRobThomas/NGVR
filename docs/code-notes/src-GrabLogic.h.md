# Comments from src/GrabLogic.h

Every comment taken out of `src/GrabLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

GrabLogic.h - a loose thing held in the hand: where it belongs, how fast it has to go, and how it leaves. See HANDOFF, "Grabbing".

**Line 17**, before `inline Xform HeldIn(Xform a_hand, const Xform& a_thing)`:

Where a thing sits in the hand, kept from the moment it's taken. The hand's own scale isn't part of it: a body has none.

**Line 32**, before `inline physics::Velocities Servo(const math::Vec3& a_centre, const Xform& a_now, const Xform& a_wanted, float a_dt, float a_most)`:

Havok spins a body about its centre of mass, and its origin may be elsewhere, so it's the centre of mass that's sent. Sent the origin's way, a
thing with its origin at one end would swing about as it turned.

**Line 41**, before `inline float HeavyShare(float a_kg, float a_lightKg, float a_least)`:

How much of the top speed a held thing this heavy keeps: all of it up to a_lightKg, then less in proportion to its mass, never under a_least.
a_lightKg of 0 leaves weight out.

**Line 49**, before `inline constexpr float kThrowStrength = 5;`:

[Grab] bThrownByWeight: a thrown thing's damage and the throw's action points, by its weight (the game's, as the Pip-Boy shows it)
and the player's Strength, against Strength 5: a_perWeight damage a pound times Strength / 5, and a_pointsPerWeight action points a
pound times 5 / Strength. Strength under 1 counts as 1; no weight, nothing.

**Line 61**, before `inline float CostPaid(float a_cost, float a_have) { return a_cost > 0 ? std::clamp(a_have / a_cost, 0.0f, 1.0f) : 1.0f; }`:

The share of a throw's cost a_have action points pay: all of it with enough (or a free throw), else theirs.

**Line 64**, before `inline float Gap(const math::Vec3& a_palm, const math::Vec3& a_centre, float a_radius)`:

How far a hand is from a body's surface, as near as a sphere round its centre of mass can say. Inside it counts as nothing.

**Line 70**, before `inline float Pointing(const math::Vec3& a_from, const math::Vec3& a_along, const math::Vec3& a_at, float a_most)`:

How nearly a line points at something, as a cosine, or -1 if it's behind or further off than a_most.

**Line 79**, before `inline float PullOffLine(const math::Vec3& a_from, const math::Vec3& a_along, const math::Vec3& a_at, float a_most, float a_cosLeast, float a_radius)`:

[Grab] fPullRadiusUnits: how far a thing at a_at is off the pull's line, in units, if it's ahead within a_most and within the cone
(a_cosLeast, the cosine of fPullDegrees) or a_radius of the line; < 0 if neither. HIGGS's far grab casts a 0.3 m ball along the
line and takes what's nearest it, so a near thing counts though it's well off the line's way: its idea, none of its code.

**Line 93**, before `inline Xform ArrivingAt(const Xform& a_held, const math::Vec3& a_inside, const math::Vec3& a_palm)`:

A thing pulled to the hand arrives with its centre of mass at the palm, turned as it was. a_held is where it was in the hand, a_inside its centre of mass on its own frame.

**Line 101**, before `inline float TowardHead(const math::Vec3& a_velocity, const math::Vec3& a_hand, const math::Vec3& a_head)`:

[Grab] iPullMode 2: a press locks the thing pointed at, and a flick of the hand toward you pulls it. ROCK's Higgs-style pull
(iFarGrabMode 2, GPL-3.0-only) is the idea; none of its code. The flick is read from the hand's places in tracking space, so moving
with the stick isn't one; a real step back moves the hand toward where the head was, and is. How fast a_hand moves toward a_head,
from its velocity: positive toward, negative away, nothing with the two together.

**Line 112**, before `inline float FlickSpeed(float a_towardHead, float a_upSpeed, bool a_up, float a_awaySpeed = 0, bool a_away = false)`:

[Grab] bFlickUp and bFlickAway: a flick's speed, the hand's toward the head, or with a_up its upward speed too (a_upSpeed, up in
tracking space), or with a_away its speed away from the locked thing (a_awaySpeed), whichever is most. Alyx's gravity gloves take a
flick of the wrist upward; HIGGS the hand going away from the thing (src/hand.cpp, controllerSpeedTowardsHand); iPullMode 2 the
hand coming back toward you.

**Line 124**, before `enum class FlickStep { kWait, kPull, kCancel };`:

What a locked thing does this frame: let go with the grip or with the thing gone, pulled once the flick is faster than a_least, else wait.

**Line 132**, before `inline bool FingerHintOn(bool a_nearMarked, float a_speed, float a_mostSpeed, float a_sinceLet, float a_afterLet)`:

[Grab] bFingerHint: the fingers curl a little before the grip, as HIGGS's do (its hand.cpp, selectedCloseFingerAnimValue; the idea and
its numbers, none of its code). On while a thing in reach is marked, not one that would be pulled, and the hand is slower than
a_mostSpeed; and for a_afterLet seconds after the hand lets go of what it held, a_sinceLet ago (negative: never).

**Line 140**, before `inline bool Landed(const math::Vec3& a_before, const math::Vec3& a_now, float a_leastChange)`:

[Grab] bThrownNoise: a thing let go has landed on something when its velocity changed by a_leastChange or more in a frame (m/s, any
direction), from a_before last frame to a_now. Gravity alone adds 0.33 m/s at 30 frames a second, so the default 1 isn't fooled by
falling. HIGGS hears a contact from Havok instead; FO4's hknp gives no contact callback to hang on a body, so it's watched.

**Line 148**, before `inline math::Vec3 ArcPoint(const math::Vec3& a_from, const math::Vec3& a_to, float a_u, float a_height)`:

Where a thing pulled in an arc is wanted, a_u of the way (0 to 1) from where it set off to where the hand wants it: on the line
between, raised by a parabola that peaks a_height above it halfway. Up is z, the game's and Havok's.

**Line 158**, before `inline int LongSide(const math::Vec3& a_min, const math::Vec3& a_max, float& a_ratio)`:

[Grab] bPullPresents: a long thing pulled to the hand turns on the way to lie along the hand's grip line, as a gun's grip does: through
the fist, the hand bone's z (the gun's z in Hands.cpp's HandOnGun). ROCK's long-axis presentation (GPL-3.0-only) is the idea; none of
its code. Which side of a box (a base form's bounds) is longest, 0 x, 1 y, 2 z, and how many times the next longest it is.

**Line 170**, before `inline math::Mat3 TurnOnto(const math::Vec3& a_from, const math::Vec3& a_to)`:

The least turn that lays a_from along the line of a_to, either way along it, whichever is nearer: a long thing has no ends to tell apart.

**Line 180**, after `const auto turn = [&](const math::Vec3& v) {`: Rodrigues

**Line 186**, before `inline Xform TwoHandTarget(const Xform& a_handA, const Xform& a_inA, const Xform& a_handB, const Xform& a_inB, float a_least)`:

[Grab] bTwoHands: where a thing held in both hands goes. Each hand's hold (the thing in that hand, as HeldIn has it) says where on
the thing the hand is. The thing turns halfway between what the two holds would turn it to, then the least more that lays the line
between those two places along the line between the hands, and the middle of the two places goes midway between the hands. With
the two places nearer than a_least, the first hand's hold alone.

**Line 193**, after `const math::Vec3 pA = hands::Inverse(a_inA).t, pB = hands::Inverse(a_inB).t;`: where each hand is, in the thing's own frame

**Line 205**, before `inline float OffItsPlace(const Xform& a_hand, const Xform& a_target, const Xform& a_in)`:

How far a hand is from where the thing held in both hands has its place for it: a_target is where the thing went, a_in that hand's hold.

**Line 211**, before `inline math::Vec3 GripLine(int a_side, float a_tiltDegrees)`:

The hand's grip line, in its bone's axes: z, through the fist, tilted a_tiltDegrees toward the fingers (x). The left hand's bone has
its z the other way (SideLogic.h's MirrorHandOnGun), so its line leans the same way in the world.

**Line 219**, before `inline math::Mat3 Presented(const math::Mat3& a_inHand, const math::Vec3& a_longInThing, const math::Vec3& a_gripLine)`:

How a held thing's turn in the hand (a_inHand, its axes in the hand's) becomes presented: turned the least that lays its long side
(a_longInThing, in its own axes) along the grip line.

**Line 226**, before `inline float OffLine(const math::Vec3& a_long, const math::Vec3& a_line)`:

The angle between a long side and the grip line, either way along it, in degrees: 0 is presented.

**Line 233**, before `inline math::Vec3 MouthAt(const math::Vec3& a_head, const math::Vec3& a_forward, const math::Vec3& a_up, float a_forwardUnits, float a_belowUnits)`:

[Grab] bMouthUse: food, drink or a chem held to the mouth is used. ROCK's mouth consume (GPL-3.0-only) is the idea, and its numbers
the defaults: a sphere 7 units in front of the headset and 7 below, 5.5 across, held there 0.08 s slower than 120 units a second.
None of its code. Where the mouth is: a_forwardUnits along the head's forward and a_belowUnits down its up, so it tilts with the head.

**Line 241**, before `inline float BoxGap(const math::Vec3& a_point, const math::Mat3& a_r, const math::Vec3& a_t, float a_scale, const math::Vec3& a_min, const math::Vec3&`:

How far a point is from a box: bounds a_min to a_max on a frame whose axes are a_r's columns, at a_t, scaled a_scale, as a model's
bounds are in the world. Inside it is nothing.

**Line 251**, before `inline bool AtMouth(float a_gap, float a_radius, float a_speed, float a_most, float a_dt, float a_seconds, float& a_for)`:

Held at the mouth long enough, and steadily: the time builds while it's within a_radius and slower than a_most, and starts again when not.

**Line 258**, before `inline bool IsInjector(std::string_view a_key)`:

[Grab] bAidInjects: an injector held against the body a moment is used. ROCK's immersive aid (GPL-3.0-only) is the idea, and its list
of Fallout4.esm's injectors, each checked by its editor ID in the esm; none of its code. By key, plugin|id as WeaponKey makes it.

**Line 262**, after `for (std::string_view k : { "fallout4.esm|023736",`: Stimpak

**Line 263**, after `"fallout4.esm|19c0d9",`: CurieHealthpak

**Line 264**, after `"fallout4.esm|055f10",`: MS19Cure

**Line 265**, after `"fallout4.esm|033779",`: MedX

**Line 266**, after `"fallout4.esm|058aa7",`: Calmex

**Line 267**, after `"fallout4.esm|03377d",`: Psycho

**Line 268**, after `"fallout4.esm|058aac",`: Psychobuff

**Line 269**, after `"fallout4.esm|058aaa",`: Psychotats

**Line 270**, after `"fallout4.esm|058aa8",`: PsychoJet

**Line 271**, after `"fallout4.esm|0ec4f7" })`: MS09LorenzoSerum

**Line 276**, before `inline bool NeedsDrawn(std::string_view a_key) { return a_key == "fallout4.esm|023736"; }`:

The game uses a Stimpak only with a weapon or the fists out: with neither its use did nothing, where Med-X and RadAway were used
(HANDOFF, "An injector held against the body"). A key as IsInjector takes it.

**Line 280**, before `inline math::Vec3 NearestOnSegment(const math::Vec3& a_p, const math::Vec3& a_a, const math::Vec3& a_b)`:

The nearest point to a_p on the segment from a_a to a_b.

**Line 289**, before `inline float SegmentBoxGap(const math::Vec3& a_a, const math::Vec3& a_b, const math::Mat3& a_r, const math::Vec3& a_t, float a_scale, const math::Vec3`:

How far a box (as BoxGap has it) is from a segment, near enough: the least of its gaps to a_samples points along it.

**Line 301**, before `inline float IntoAngle(const math::Vec3& a_long, const math::Vec3& a_middle, const math::Vec3& a_a, const math::Vec3& a_b)`:

The angle, in degrees, between a thing's long side and the way into a body part from it: from its middle straight to the part's
axis, either end of the long side. 0 points straight in; 90 lies along the part or across it. A middle on the axis counts as 0.

**Line 311**, before `inline math::Vec3 PalmNormal(int a_side)`:

[Grab] bPullSeats: the way the hand's palm faces, in its bone's frame: the way its fingers close. From the open and closed hand
(HandPoseData.h), the index finger's first bone, closed, with its part along the hand taken out.

**Line 319**, before `inline float SeatDepth(const Xform& a_box, const math::Vec3& a_min, const math::Vec3& a_max, const math::Vec3& a_normal, float a_clear)`:

How far a box (bounds a_min to a_max on a_box, in the hand's frame) has to move along a_normal for all of it to be a_clear in front of
the hand's bone that way. 0 if it already is: it's never drawn in.

**Line 331**, before `inline float SeatDepthOfPoints(const Xform& a_box, const std::vector<math::Vec3>& a_points, const math::Vec3& a_normal, float a_clear)`:

[Grab] bSeatByMesh: SeatDepth for the model's own points (on a_box's frame), not its bounds' corners: a round thing's box sticks out
up to 1.7 times its radius at a slant, so the box seated a ball well off the palm (the user's play test of 2026-11-27, F10 18:43:54).
0 with no points.

**Line 342**, before `inline float SeatDepthNearPalm(const Xform& a_box, const std::vector<math::Vec3>& a_points, const math::Vec3& a_normal, float a_clear,`:

[Grab] fSeatSlabUnits: SeatDepthOfPoints for the points within a_half of the palm (a_palm) along the grip line (a_line): the part the
hand closes round, not the whole thing. A long thing presented along the grip line has its middle at the palm; measured by all its
points, a part past the hand that's wider than where it's held kept that off the palm: the shovel the user pulled in the play test of
27 November (F10 23:22:56, "thinner items still don't") was seated 12.4 units off it by all 250 of its points. A long handle's points
are only at its ends, so with fewer than a_least in the slab the 2 x a_least nearest the palm along the line are taken instead (the
test cell's shovel: none of its 250 within 4 units; ties go to the points standing out most). All the points when there are no
more than that, or a_half is 0. a_used, if given, says how many were measured.

**Line 354**, after `std::vector<std::pair<float, float>> along;`: how far along the line from the palm, and how far toward the palm

**Line 364**, before `std::nth_element(along.begin(), along.begin() + (take - 1), along.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.fi`:

Ties along the line go to the points that stand out most toward the palm, so the pick doesn't hang on the points' order.

**Line 374**, before `inline math::Vec3 DrawIn(const Xform& a_box, const std::vector<math::Vec3>& a_points, const math::Vec3& a_palm, const math::Vec3& a_normal, float a_cl`:

[Grab] bTakeDrawsIn: how far a thing taken in reach moves, in the hand's frame, to bring the point of its model (a_points on a_box's
frame) nearest the palm (a_palm) to a_clear in front of it along a_normal, as HIGGS brings the nearest point of what's grabbed to the
palm. Zero with no points.

**Line 390**, before `struct FingerChain`:

[Grab] bFingersClose: one finger as the hand's bones have it. Its three joints' places, each in the one before and the first in the
hand, their open and closed turns (HandPoseData.h's, as PoseFingers blends them), and how far its tip is past the last joint, along x.

**Line 399**, before `inline std::array<math::Vec3, 4> FingerPoints(const FingerChain& a_c, float a_curl)`:

The finger's three joints and its tip in the hand's frame, a_curl of the way from open (0) to closed (1).

**Line 415**, before `inline float SegmentGap(const math::Vec3& a_a0, const math::Vec3& a_a1, const math::Vec3& a_b0, const math::Vec3& a_b1)`:

The least distance between two segments, a_a0 to a_a1 and a_b0 to a_b1.

**Line 437**, before `struct HeldShape`:

What a held thing's fingers close on, in the hand's frame: its bounds, or, when its two short sides are within a_roundWithin of each
other (a can, a bottle, a syringe), a capsule along its long side as round as the wider of them, which a box's corners would hold the
fingers off.

**Line 466**, before `inline float ShapeGap(const HeldShape& a_shape, const math::Vec3& a_p0, const math::Vec3& a_p1)`:

How far a segment is from the shape.

**Line 473**, before `inline float CurlToTouch(const FingerChain& a_c, const HeldShape& a_shape, float a_radius, float a_most, int a_steps = 24)`:

How far the finger closes before its bones, a_radius round, touch the shape: the last of a_steps curls from 0 to a_most that's
clear, or a_most if none touches. A bone already in it when the finger's open says nothing, as it can't be moved out of it; with all
three in, the finger closes all the way, as it would with nothing held.

**Line 491**, before `inline bool HeldFor(bool a_in, float a_dt, float a_seconds, float& a_for)`:

In a place long enough: the time builds while a_in, and starts again when not.

**Line 498**, before `inline float ArcSeconds(float a_distance, float a_height, float a_speed)`:

How long that arc takes at a_speed: its length, near enough for a parabola no higher than its span, over the speed.

**Line 505**, before `class Recent`:

Where the thing has been lately, so that a throw is the arm's motion and not the last frame's jitter.

**Line 518**, before `math::Vec3 Velocity(float a_window) const`:

The average velocity over the last a_window seconds, or nothing with fewer than two samples in it.

**Line 539**, before `class RecentTurn`:

The same for how a thing turns: its spin over the last a_window seconds, radians a second about the world's axes, or none.

**Line 572**, before `struct PlayerMotion`:

[Grab] bKeepUpWithPlayer and bCarryContents: the player's own movement, from its place each frame. Step gives the change in its
velocity since the step before, in the units its places are in a second: nothing for the first two steps, and nothing again after
its place jumps more than a_jump in one step (a door, a load, setpos), which starts it over.

**Line 579**, after `float      lastTime = 0, frame = 0;`: frame: the last step's length

**Line 588**, before `const math::Vec3 now = track.Velocity(std::max(a_window, a_time - lastTime + 1e-5f));`:

A window shorter than the last frame still takes that frame: 0 is the last frame alone.

**Line 600**, before `inline math::Vec3 CapBeside(const math::Vec3& a_v, const math::Vec3& a_base, float a_most)`:

[Grab] bKeepUpWithPlayer: a_v with its speed apart from a_base (the player's velocity) capped at a_most, a_base itself left whole.

**Line 609**, before `inline math::Vec3 LeadWith(const math::Vec3& a_servo, const math::Vec3& a_lead, float a_most)`:

[Grab] bLeadWithPlayer: a_lead (the player's own velocity) on top of the servo's a_servo, that capped at a_most: the thing moves with the
player in the physics step that moves the player, and toward the hand at no more than the top speed beside the player.

**Line 616**, before `inline bool RestsIn(const math::Vec3& a_point, const math::Mat3& a_r, const math::Vec3& a_t, float a_s, const math::Vec3& a_lo, const math::Vec3& a_hi`:

[Grab] bCarryContents: whether a point rests on or in a box (a held thing's model bounds, a_lo to a_hi on its own axes, which are a_r's
columns, at a_t and scaled by a_s in the world): inside it, or no more than a_above straight above it, the world's up. HIGGS casts each
body's shape down onto the container (GetContainedRigidBodies); this is the cheaper test of the line from the point down a_above
against the bounds, a slab test on the box's own axes.

**Line 649**, before `inline bool LostHold(float a_distance, float a_limit, float a_dt, float a_seconds, float& a_tooFarFor)`:

Whether it's been stuck behind something too far from the hand for too long, so it's dropped. The time builds up while it's too far and starts again when it's not.

**Line 656**, before `inline float PlannerSpeed(float a_units, const std::array<float, 4>& a_speeds)`:

[Grab] bHeldWalkNormalised: the held walk's speed as the movement planner takes one. PLANCK gives it Skyrim's
ActorState_NormalizeSpeed of the units a second, not the units; given units the planner never moved them here (hwl5). NGVR's
scale: 0 standing, 1 at the NPC's own walk, 2 at its run, 3 at its sprint, straight between, and 3 past the sprint. a_speeds: its
forward speeds (stand, walk, run, sprint) from its movement type.

**Line 670**, before `inline bool SmashesByModel(std::string_view a_path, std::string_view a_names, std::string_view a_not)`:

[Grab] bSmashGlass: whether a thing smashes by its model, the file name (the path's last part) holding one of a_names (comma
separated) and none of a_not, case ignored.

**Line 693**, before `enum class Stretch { Hold, LetGo, Knock };`:

[Grab] bStretchLetGo: what a hold on a standing one's part does once the part is pulled a_pulled units from where its animation has
it (the user's play test of 28 November, Q7: any part lets go once stretched as far as a foot trips; and of 29 November, Q2: a pull
at fStretchYankMetresPerSecond or faster knocks them over along it). Past a_least: Knock with the hand that fast in the room (a_yank
0: never), else LetGo; Hold under it.

**Line 704**, before `inline Stretch StretchActionWalked(float a_pulled, float a_least, float a_walkingLeast, bool a_walked, float a_handSpeed, float a_yank)`:

The same while bHeldWalks walks them (a_walked): a fast pull past a_least still knocks them over, and a slow one lets go only past
a_walkingLeast ([Grab] fStretchWalkingUnits), since the hand leads them while they start walking.

**Line 712**, before `inline std::uint32_t InGroup(std::uint32_t a_filter, std::uint32_t a_groupBits)`:

A system group of our own on a body's filter: bits 16 up. Two bodies in one group don't touch, by bhkCollisionFilter's test at 0x141887d50.

**Line 718**, before `inline float FromHalf(std::int16_t a_half)`:

hkHalf: the top 16 bits of a float.
