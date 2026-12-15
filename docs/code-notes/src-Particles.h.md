# Comments from src/Particles.h

Every comment taken out of `src/Particles.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::particles`:

Particles.h - [Stereo] bUprightParticles: the game's particle sprites (smoke, fire, sparks) stay upright when the head rolls.

**Line 5**, before `void Install();`:

At plugin load: a hook on the one call of the game's particle corner builder, if bUprightParticles or [Debug] bLogParticleAxes is on.
