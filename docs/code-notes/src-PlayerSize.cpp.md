# Comments from src/PlayerSize.cpp

Every comment taken out of `src/PlayerSize.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PlayerSize.h"`:

PlayerSize.cpp - [Physics] fPlayerRadiusUnits: PLANCK's playerCharControllerRadius and playerCapsuleRadius (row 14), the player's
character controller made narrower, so you can stand as close to people and walls as your body would.

The controller (bhkCharacterController) keeps two hknpDynamicCompoundShapes (+0x360), one used at a time (+0x354): the "pencil" (1,
the usual) and the capsule (0). Each holds its instances at +0x60 (count +0x68), 0x80 bytes apart, an instance's shape at +0x50.
Instance 0 is the body: in the pencil a hknpConvexPolytopeShape (a bottom point, two rings of 8 at 0.257 m, a top point, all inside
a 0.05 m convex radius: 0.307 m across its middle), in the capsule a hknpCapsuleShape of 0.255 m from the game's shape cache
(0x14189ee10, ID 2278282), shared with every controller of that size. Instance 1, the same in both, is a capsule 0.36 m ahead.
The compounds are the player's own (one reference each), so instance 0 of each is pointed at a narrower copy built by the game's
own builders: hknpConvexShape::CreateFromVertices with the rings pulled in and the bottom ring moved as PLANCK does
(planck::BottomRingRise), and hknpCapsuleShape::CreateCapsuleShape with the same top and bottom. The game's shape is kept, with the
compound's reference to it, to put back when the setting goes to 0; one of ours replaced is released 2 s later, so no physics
thread is still reading it.

The game's own resize, bhkCharacterController::SetRadius (ID 2278196; the console's CSize), only arms one: it sets destRadius
(+0x378) and the sizing state (+0x380 = 2) and switches to the capsule. Hardware watches on those fields (psw0 standing, psw1
walking into a wall) found nothing in the game reading them afterwards, and nothing writing the radius: for the player the resize
never finishes.

**Line 33**, after `constexpr float kReleaseAfter = 2;`: seconds before a shape let go of is released

**Line 34**, after `constexpr float kMostRingDrop = 0.25f;`: PLANCK's playerCharControllerBottomRingMaxHeightAdjustment, metres

**Line 35**, after `constexpr float kLeastCore = 0.01f;`: the pencil's rings never closer in than this, metres

**Line 45**, before `struct Slot`:

The instance-0 shape of each compound, as the game made it and as we made it.

**Line 50**, after `RE::hknpShape*      ours = nullptr;`: the one we put in, the compound's

**Line 56**, after `float                       g_applied = 0;`: the reach set, metres; 0 = the game's

**Line 58**, after `std::vector<std::pair<RE::hknpShape*, float>> g_release;`: references to let go of at the time

**Line 76**, before `RE::hknpShape** BodyField(const std::uint8_t* a_compound)`:

The compound's instance-0 shape field, or null if it hasn't one.

**Line 87**, before `std::vector<Vertex> VerticesOf(const RE::hknpShape* a_shape)`:

The vertices of a convex shape (its hkRelArray at +0x30: a count, then an offset from there).

**Line 97**, before `RE::hknpShape* Narrower(const RE::hknpShape* a_from, float a_reach, std::string& a_how)`:

A copy of the game's body shape a_reach across its middle (Havok metres), or null if it's neither a capsule nor a polytope.

**Line 105**, before `const float length = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));`:

Its ends where they were: the two points moved out along it by as much as the radius shrinks.

**Line 116**, before `float ring = 0, bottom = 1e9f, top = -1e9f;`:

The rings: every vertex well off the up axis. The bottom ring: those below the middle. The bottom point: the lowest.

**Line 146**, before `void Put(int a_i, RE::hknpShape* a_shape, float a_now)`:

Puts a_shape in as slot a_i's body. The one it replaces, if it was ours, is released later.

**Line 157**, before `void Restore(const char* a_why, float a_now)`:

The game's bodies back in the compounds we changed.

**Line 223**, before `for (auto& slot : g_slots) {`:

The controller went (a load, the armor), its compounds with it: the game's bodies we kept are released.

**Line 242**, before `bool again = std::fabs(reach - g_applied) > 1e-5f;`:

Again when the setting changes, or the game has put a body of its own back (a compound rebuilt, or its body replaced).
