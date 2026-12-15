# Comments from src/SightLogic.h

Every comment taken out of `src/SightLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

SightLogic.h - the laser sight's shapes, as NVVR draws them: a beam as wide to the eye at both ends, and a spot the size a real one is.

**Line 10**, before `struct Strip`:

A strip from a_from to a_to, turned to a_eye and a_degrees wide as the eye sees each end, in Blit's corner order: the far end's two,
then the near end's. halfWidth[i]: corner i's end's half-width in metres. Blit::DrawGlow takes them to keep the strip's profile
even across it as it narrows, which interpolating across a quad of unequal ends doesn't.

**Line 35**, before `inline float SpotDegrees(float a_distance, float a_metres, float a_minDegrees, float a_maxDegrees)`:

How wide a spot a_metres across looks a_distance away, in degrees, kept within a_minDegrees and a_maxDegrees: a fixed size to the
eye looked huge far off, and a real size vanishes.
