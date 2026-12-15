# Comments from src/PlanckLogic.h

Every comment taken out of `src/PlanckLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 39**, before `inline Vec YankSpeedChange(const Vec& a_hand, int a_joints, float a_across, float a_up, float a_down, float a_decay, int a_mostJoints)`:

The change of velocity a yank gives a body a_joints joints from the part held, from the hand's velocity at the let-go. PLANCK's are
0.45 across, 0.35 up and down, 0.9 a joint, 8 joints at most. Past a_mostJoints, none.

**Line 48**, before `inline bool IsYank(float a_handSpeed, float a_least) { return a_handSpeed > a_least; }`:

A let-go is a yank when the hand was going faster than a_least (PLANCK's 4 metres a second, in the room).

**Line 51**, before `inline Vec BoneDisplacement(const Vec& a_held, const Vec& a_inBone, const Vec& a_at, const Vec (&a_axes)[3])`:

PLANCK's GetBoneDisplacement: the held point a_held less where it would be with its bone where the animation has it. a_inBone is
the held point in the bone's own frame; a_at the animated bone's origin and a_axes its three axes.

**Line 61**, before `inline bool IsFootYank(float a_displacement, float a_least) { return a_displacement > a_least; }`:

ShouldRagdollOnGrabOrFootYank: a held foot further than a_least from its animated place trips them (PLANCK's
footYankRequiredStressAmount, 22).

**Line 65**, before `inline float ThrownDamage(float a_kg, float a_speed, float a_mass1, float a_damage1, float a_heavy, float a_speedBase, float a_speedMult, float a_spee`:

The physics damage of a thing of a_kg at a_speed (game units a second). By mass: a_damage1 by its share of a_mass1 under a_mass1,
a_heavy from there (the game's own by mass, given). By speed: a_speedBase by its share of a_speedLeast, up to all of it, and
a_speedMult a unit a second. At a_mass1 or more and a_speedLeast or faster it's the game's own.

**Line 76**, before `enum class Mood { kNormal, kSomewhatMiffed, kVeryMiffed, kAssaulted, kHostile };`:

PLANCK's NPCData::StateUpdate without its lines: how put out someone is at being held, shoved or knocked down by the player.
Normal, then somewhat miffed past a_low seconds (a bump now and then, not in furniture), very miffed past a_high (bumps in
furniture too), and past a_assault the assault alarm; already hostile, nothing. Seconds held add up, a shove adds a_shove and a
knock-down a_ragdoll; a_stopDelay seconds after the last, it goes back down a second a second, to a_most at most.

**Line 94**, after `float accumulated = 0;`: seconds

**Line 95**, after `float lastInteraction = 0;`: a_now of the last

**Line 101**, after `float now = 0, dt = 0;`: seconds

**Line 104**, after `bool  exempt = false;`: PLANCK's isSpecial and isCalmed: nothing adds up

**Line 105**, after `bool  hostile = false;`: to the player

**Line 106**, after `bool  canBump = false;`: ShouldBumpActor: not in combat, a ghost or a ragdoll

**Line 108**, after `float distance = 0;`: from the player, game units

**Line 168**, before `inline float BottomRingRise(float a_riseOld, float a_radiusOld, float a_radiusNew, float a_maxAdjust)`:

How high the controller's bottom ring sits above its bottom point once the ring's radius goes from a_radiusOld to a_radiusNew:
on the old slope from the point to the ring, so it climbs steps as before, but moved by at most a_maxAdjust (PLANCK's 0.25).

**Line 177**, before `struct PlanarFit`:

PLANCK's SolvePlanarYaw, something like the Kabsch algorithm in the plane only: the turn about z (radians, counter-clockwise) and
the move in x and y that best take a_rest onto a_phys, each pair weighted by a_weights. All three the same size, or nothing's
fitted; weights that sum to nothing, nothing either. z is left out of the fit.

**Line 183**, after `Vec   offset{};`: x and y

**Line 184**, after `bool  fitted = false;`: NGVR's: whether there was anything to fit

**Line 203**, after `double a = 0, b = 0;`: the sums of w (dx dx' + dy dy') and w (dx dy' - dy dx')

**Line 219**, before `inline void AfterAssault(Aggression& a_a, bool a_hostileNow)`:

After the assault alarm StepAggression asked for: hostile to the player now, they've been assaulted. Not, and the next step asks
again.
