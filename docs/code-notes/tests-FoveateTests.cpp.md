# Comments from tests/FoveateTests.cpp

Every comment taken out of `tests/FoveateTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "FoveateLogic.h"`:

FoveateTests.cpp - [Stereo] bFoveatedShading's rate map: full rate round each eye's axis, 2x2 then 4x4 further out.

**Line 14**, before `static_assert(kRate1x1 == 0 && kRate2x2 == ((1 << 2) | 1) && kRate4x4 == ((2 << 2) | 2));`:

Vulkan's: (log2 width << 2) | log2 height.

**Line 21**, before `CHECK(RateAt(0.5f, 0.5f, 0.5f, 0.5f, 0.6f, 1.0f) == kRate1x1);`:

A central axis: the centre full, the edge's middle 2x2 (distance 1 is the edge itself), the corner 4x4.

**Line 23**, after `CHECK(RateAt(0.75f, 0.5f, 0.5f, 0.5f, 0.6f, 1.0f) == kRate1x1);`: 0.5 out

**Line 24**, after `CHECK(RateAt(0.85f, 0.5f, 0.5f, 0.5f, 0.6f, 1.0f) == kRate2x2);`: 0.7 out

**Line 25**, after `CHECK(RateAt(0.0f, 0.0f, 0.5f, 0.5f, 0.6f, 1.0f) == kRate4x4);`: 1.41 out

**Line 26**, before `CHECK(RateAt(0.6f, 0.45f, 0.6f, 0.45f, 0.1f, 0.3f) == kRate1x1);`:

The axis off centre (a headset's eye images are asymmetric): the rings follow it.

**Line 28**, after `CHECK(RateAt(0.5f, 0.5f, 0.6f, 0.45f, 0.1f, 0.3f) == kRate2x2);`: 0.22 out

**Line 30**, before `CHECK(RateAt(0.0f, 0.0f, 0.5f, 0.5f, 0.6f, 2.0f) == kRate2x2);`:

An outer radius past the corners never gives 4x4; an inner one past them is full rate everywhere.

**Line 33**, before `CHECK(RateAt(0.5f, 0.5f, 0.5f, 0.5f, 0.0f, 1.0f) == kRate2x2);`:

Inner 0 shades everything coarser, the axis's own tile too.
