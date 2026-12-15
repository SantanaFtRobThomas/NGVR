# Comments from src/Sight.cpp

Every comment taken out of `src/Sight.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Sight.h"`:

Sight.cpp - the laser sight, drawn over each eye's picture while that eye's depth is still the game's. As light ([Sight] bGlow), it's
hidden where the gun, the hands or the world are in front of it (bDepthTest). Flat (bGlow=0), as the menu laser is, nothing hides it.

**Line 28**, before `void DrawRing(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, const SlotRing& a_ring, const math::Vec3& a_eyePos, const math::Vec3& a_headPos,`:

[Holsters] iShowSlots: a slot as a ring the size of its sphere as the eye sees it, at the sphere's near side, so the body it's on
doesn't hide it (bShowDepthTest) where the hand, the gun or a wall in front of it do.

**Line 45**, before `if (a_ring.square) {`:

bZones' square stays square to the head's own right, not the world's level: below and to the side, a world-upright one
looked turned like a diamond (hzn2).

**Line 63**, after `look.square = a_ring.square;`: [Holsters] bZones: a square's outline, a fifth of its width, as a grab target's marker

**Line 73**, before `void DrawDot(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, const math::Vec3& a_at, const math::Vec3& a_eyePos, const math::Vec3& a_headPos, cons`:

A dot square to the eye, a_degrees across as it sees it, over the picture.

**Line 90**, before `constexpr float kFirstPersonTop = 0.01f, kFirstPersonNear = 1.0f;`:

The beam and its spot as light ([Sight] bGlow), after NVVR's GlowBeam and RoundDot: a halo about half the core's strength,
fading to 0.3 of it at the far end; a spot whose soft rim is 1.6 times its size, round a middle 0.45 times it, lighter. NVVR adds
the spot's middle; here it covers what's behind, since red added to a bright bush barely showed (run lg4).
The first-person pass (arms, gun) writes its depth into the bottom hundredth of the range, from a near plane of 1 unit:
d = 0.01 * (1 - 1 / z). Measured in the dump of run lg2: the right hand 0.4 m out read 0.00964 to 0.00968, the world 0.96 up.
