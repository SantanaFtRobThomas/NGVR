#pragma once
// Particles.h - [Stereo] bUprightParticles: the game's particle sprites (smoke, fire, sparks) stay upright when the head rolls.
namespace ngvr::particles
{
    // At plugin load: a hook on the one call of the game's particle corner builder, if bUprightParticles or [Debug] bLogParticleAxes is on.
    void Install();
}
