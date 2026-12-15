# Comments from src/ThrowLogic.h

Every comment taken out of `src/ThrowLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cmath>`:

ThrowLogic.h - [Throw]: a throwable by hand, as the user designed it (2026-11-13): the on-hand reaches behind the back and holds
grab, and the equipped throwable comes into it; the off-hand takes the pin and pulls it, which starts the cooking; letting go of
grab throws it with the hand's motion. Let go before the pin is out, it goes back. No game types here, so it's tested on its own.

The throw's speed, the cooking's budget, fuse and ticks are from the user's own FNV mod (nvvr-hands ThrowLogic.h, its post-fork
code, the user's to reuse), in metres a second here rather than that game's units.

**Line 19**, before `struct Back`:

Where the on-hand reaches for it: behind the back. Centimetres from the headset along its own axes: no further forward than
forward (below 0 is behind the eyes), between belowMin and belowMax under them, no further to either side than side.

**Line 23**, after `float forward = -8, belowMin = -30, belowMax = 25, side = 40;`: [Throw] sBack: over the shoulder

**Line 33**, after `float strength = 1.0f;`: [Throw] fStrength: the hand's speed times this

**Line 34**, after `float minSpeed = 0.5f;`: slower than this is no throw: it's dropped where the hand is

**Line 35**, after `float fullSpeed = 3.0f;`: from here on the whole speed counts

**Line 37**, after `float pinReachCm = 12.0f;`: [Throw] fPinReachCm: the off-hand's grab takes the pin this near the throwable

**Line 38**, after `float pinPullCm = 6.0f;`: [Throw] fPinPullCm: and pulls it out once it's this much further off than where it took it

**Line 39**, after `float minCookSeconds = 0;`: [Throw] fMinCookSeconds: a shorter fuse burns this long in the hand

**Line 56**, before `inline float Ease(float a_speed, float a_fullSpeed)`:

0.1 at rest to 1 at fullSpeed, smooth at both ends.

**Line 63**, before `inline Vec Velocity(const History& a_h, const Settings& a_s)`:

The velocity it leaves with: the fastest of the frames kept, eased and times strength; zero with none or too slow. A frame past
maxSpeed is a tracking glitch or a snap turn and doesn't count, so one such frame in the swing doesn't drop it at the feet.

**Line 81**, before `template <class V>`:

[Throw] fKnifeHoldFromBack: where along its y a throwing knife is held, a_share of its length from its back (-y) end, from its model's box.
False if it's no knife: under 20 units (28 cm), or less than 4 times as long as it's wide or deep.

**Line 92**, before `inline float CookBudget(float a_fuse, float a_minimum)`:

The cooking. A fuse of 0 is none (it goes off when it hits): no cooking. In the hand it burns for the budget: its fuse, or
minimum if that's longer. Thrown after cooked seconds of the budget, it has that share of its own fuse left, and the game starts
the countdown at the launch, so that's shortened; minLeft keeps a frame's countdown so it still goes off.

**Line 100**, before `inline float FuseToCook(float a_fuse, float a_from) { return std::isfinite(a_fuse) && std::isfinite(a_from) && a_fuse >= a_from ? a_fuse : 0; }`:

[Throw] fCookFrom: the fuse that cooks in the hand: 0 for one shorter than a_from, which starts at the throw however long it's held.

**Line 109**, before `inline bool CookedOff(float a_budget, float a_cooked) { return std::isfinite(a_budget) && a_budget > 0 && std::isfinite(a_cooked) && a_cooked >= a_bud`:

Held past its budget, it goes off in the hand.

**Line 111**, before `inline bool CookTick(unsigned& a_ticked, float a_budget, float a_cooked)`:

A tick in the hand as it burns: one a second, four a second in its last second. a_ticked: the ticks given so far (0 as it
starts); true when another is due now.

**Line 123**, before `inline Vec OffSurface(const Vec& a_v, const Vec& a_n, float a_back, float a_along)`:

Off a surface it was found through, whose unit normal is a_n: what went into it turned back at a_back of it, the rest at a_along.

**Line 131**, before `inline bool Angles(const Vec& a_v, float& a_yaw, float& a_pitch)`:

Launch angles from a velocity, z up: yaw from +y towards +x, pitch positive down.

**Line 141**, before `enum class Stage`:

The hand's steps. Idle: nothing in it. Held: the throwable came into it, the pin in. Pinning: the off-hand has the pin.
Armed: the pin's out and the fuse burns.

**Line 154**, after `float    pinFrom = 0;`: the off-hand's distance as it took the pin

**Line 161**, after `bool  onGrip = false;`: the on-hand's grab

**Line 162**, after `bool  atBack = false;`: the on-hand behind the back (AtBack)

**Line 163**, after `bool  free = true;`: the on-hand may take it: not holding anything else, no menu

**Line 164**, after `bool  have = false;`: a throwable equipped, with one or more in the inventory

**Line 165**, after `bool  offGrip = false;`: the off-hand's grab

**Line 166**, after `float offDistanceCm = 1e9f;`: the off-hand from the throwable in the on-hand

**Line 167**, after `bool  lit = false;`: a lighter's flame at its rag ([Throw] fLightReachCm): as the pin pulled, with no grab

**Line 171**, before `bool  pinless = false;`:

No pin to pull ([Throw] bMinesWithoutPin, bThrownWeaponsWithoutPin): it comes into the hand armed, with nothing to cook, so its
fuse starts at the throw; let go behind the back (atBack), it goes back, as one with its pin in does wherever it's let go.

**Line 177**, after `bool  summon = false;`: into the hand

**Line 178**, after `bool  cancel = false;`: back to the inventory: let go before the pin was out (one with none: let go behind the back)

**Line 179**, after `bool  pin = false;`: the pin's out: the cooking starts

**Line 180**, after `bool  thrown = false;`: let go, or cooked off: launch it with velocity

**Line 182**, after `bool  tick = false;`: a tick in the hand as it burns

**Line 183**, after `bool  none = false;`: reached for one with none to take

**Line 195**, before `const auto arm = [&] {`:

The pin out (or the rag lit): the fuse starts.

**Line 234**, after `if (!a_in.offGrip) { a_st.stage = Stage::kHeld; break; }`: let go of the pin before it came out
