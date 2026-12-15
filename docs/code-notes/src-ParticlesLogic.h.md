# Comments from src/ParticlesLogic.h

Every comment taken out of `src/ParticlesLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

ParticlesLogic.h - [Stereo] bUprightParticles: the axes the game turns each particle's sprite by, without the head's roll.

**Line 8**, before `inline void UprightAxes(const math::Vec3& a_up, const math::Vec3& a_right, math::Vec3& a_outUp, math::Vec3& a_outRight,`:

a_up and a_right: the view's up and right, as the game hands them to its particle builder (world axes, z up). The result keeps the
view's own direction and handedness, with up as the world's up less its part along the view: what a level head would see. Looking
within the fade of straight up or down, the result goes back to the game's own pair, so the sprites don't spin there.
a_fadeFrom and a_fadeTo: the size of the view's z (0 level, 1 straight up or down) where that starts and where it's all the game's.

**Line 15**, after `const math::Vec3 view = math::Normalized(math::Cross(a_up, a_right));`: a_right is view x a_up, so this is the view's own axis
