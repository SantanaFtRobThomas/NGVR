# Comments from src/PhysicsLogic.h

Every comment taken out of `src/PhysicsLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

PhysicsLogic.h - the sums for physics bodies that follow your hands. No game types, so it's tested off the game.

**Line 20**, before `inline Velocities DriveTo(const math::Vec3& a_fromAt, const math::Mat3& a_fromRot, const math::Vec3& a_toAt, const math::Mat3& a_toRot, float a_dt, fl`:

What a keyframed body needs to go from one pose to another in a_dt. Havok moves it: a body told where to go rather than how fast
would pass through what's in the way and push nothing. a_most caps the speed, and anything further is a teleport for the caller.

**Line 38**, before `inline math::Vec3 Beyond(const math::Vec3& a_from, const math::Vec3& a_to, float a_margin)`:

A ray along a line, a_margin past its far end, so that what's about to touch is found before it does.

**Line 46**, before `inline math::Vec3 ComeBack(const math::Vec3& a_from, const math::Vec3& a_to, float a_margin, float a_fraction)`:

How far the line's far end must come back along it, when that ray hit a_fraction of the way. Nothing at 1, the ray's whole length at 0.

**Line 53**, before `inline math::Vec3 StepPush(const math::Vec3& a_now, const math::Vec3& a_wanted, float a_dt, float a_seconds)`:

At once when it has further to come back, since it would be through the wall otherwise, and easing out again.

**Line 61**, before `inline math::Vec3 TipOfBound(const math::Vec3& a_centre, float a_radius)`:

The far end of a thing whose bound is known, from the node it hangs off: a bat's centre is halfway along it, and its radius the rest.

**Line 68**, before `inline float FarthestAlong(const std::vector<std::vector<math::Vec3>>& a_parts, const math::Vec3& a_a, const math::Vec3& a_b)`:

[Physics] bWeaponLineFromMeshes: how far the points reach along the line from a_a towards a_b, past a_a; 0 with none ahead of it.

**Line 81**, before `inline math::Vec3 FarthestFrom(const std::vector<std::vector<math::Vec3>>& a_parts, const math::Vec3& a_a)`:

The point of a_parts farthest from a_a (a_a itself with none): a blade's tip from where it's held.

**Line 92**, before `inline std::uint64_t LayerMask(const std::vector<int>& a_layers)`:

A collision-layer row: a bit for each layer in the list.

**Line 100**, before `inline void SetLayerRow(std::uint64_t* a_rows, int a_layer, std::uint64_t a_mask)`:

The game's matrix is symmetric: row a's bit b and row b's bit a. This puts a_layer's row in, and takes it out of every other row it
isn't in. a_rows has 64 entries.

**Line 113**, before `inline float LongestSide(const std::vector<math::Vec3>& a_points)`:

The longest side of the box round some points; 0 for none.

**Line 125**, before `inline std::vector<std::size_t> BiggestParts(const std::vector<std::vector<math::Vec3>>& a_parts, float a_least, int a_most)`:

[Physics] bWeaponShape: which of a weapon's parts get a body of their own. Those with at least 4 points whose box's longest side is
a_least or more (a round inside a magazine isn't), the longest first, at most a_most of them.

**Line 143**, before `inline std::vector<math::Vec3> ExtremePoints(const std::vector<math::Vec3>& a_points, int a_directions)`:

[Physics] iWeaponHullDirections: a part's points thinned before its hull's built, to the one furthest along each of a_directions
directions spread evenly over the sphere (a Fibonacci lattice), each kept once, in their first order. Every one is on the points'
hull, so the hull round them lies inside it, touching it in each of those directions. The game's builder keeps at most 252
vertices of a hull anyway; given all 6709 points of the 10mm's receiver it took 9.4 ms (run drw4), a hitch as the gun's drawn.
Fewer points than directions, or a_directions 0: all of them.
