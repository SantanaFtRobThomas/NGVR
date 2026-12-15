# Comments from src/Particles.cpp

Every comment taken out of `src/Particles.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Particles.h"`:

Particles.cpp - [Stereo] bUprightParticles. The game draws a particle system (NiParticles, geometry type 1) by building each sprite's four
corners on the CPU as it draws (2277107, called once, from the draw by geometry type 2318696 at +0xD5). The builder turns them by the
view's up and right from the renderer's state (the thread's context at TLS +0xB20, else the global 2704428; its shadow state's ViewData,
+0x2260 up and +0x2270 right). Those carry the head's roll, so smoke and fire tilt with the head. Around that one call the pair is swapped
for one without the roll and put back after. The particles' places are untouched; only each sprite's picture turns.

**Line 39**, before `const void* g_watched = nullptr;`:

The consumer's side: each sprite's first edge as written (16-byte vertices, four a sprite, x y z as halves in the system's own
space), turned to the world by the system's rotation (the builder's sum the other way) and measured as an angle in the level
view's right and up. One system, the first of 10 or more sprites seen, its first three sprites, once a second of calls.

**Line 101**, before `const auto site = REL::ID{ 2318696 }.address() + 0xD5;`:

E8 call at 0x14221f155 in 1.11.240: the draw's case for particles.
The call and its target both: another call at this spot would be hooked with the builder's signature.
