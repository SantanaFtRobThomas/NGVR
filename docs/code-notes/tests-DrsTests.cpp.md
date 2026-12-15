# Comments from tests/DrsTests.cpp

Every comment taken out of `tests/DrsTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "DrsLogic.h"`:

DrsTests.cpp - what NGVR took from Dynamic Ragdoll System as code (DrsLogic.h).

**Line 16**, after `{`: At 30 updates a second a gain is as tuned; at 90 the same correction each second takes three updates.

**Line 25**, after `{`: DRS's defaults: 0.1 soft at the hit, back to full over 0.8 s, eased.

**Line 33**, after `{`: Fading over the last 0.3 s.

**Line 40**, after `{`: 25 damage pushes as set; within 0.5 and 2.

**Line 46**, after `{`: 8 on the body struck, 5.5, 2.75 and 1.375 a joint, two and three away; none further.

**Line 54**, after `{`: A tree: pelvis 1; spine 2 on it; chest 3 on the spine; upper arm 4 on the chest; forearm 5 on it; hand 6 on that; thigh 7 on the pelvis.

**Line 66**, after `{`: Near the floor a downward push goes; an upward one stays; higher up both stay.

**Line 71**, after `{`: Full strength at 30 a second: the defaults, but the catch-up; soft: the gains scaled, the limits not.

**Line 83**, before `CHECK(Near(Soften(0.1f, 1.0f / 30, 7, 0.5f).velocityGain, 0.6f * 0.55f));`:

fSoftBodyDamping: half of the velocity gain's softening held back, all of it, and nothing else changed.

**Line 88**, after `{`: A joint that meets: not apart. One whose child is 10 % shorter than the ragdoll: 10 % apart. The bodies the other way round:

**Line 89**, before `Frame upper, lower;`:

found swapped, the same gap.

**Line 91**, after `lower.at = { 0, 0, -0.30f };`: the elbow, 0.30 below the shoulder

**Line 92**, after `const Vec a{ 0, 0, -0.30f }, b{ 0, 0, 0 };`: pivot a on the upper arm reaches the elbow; b is the forearm's origin

**Line 100**, before `lower.at = { 0, 0, -0.29f };`:

Under the 8 % line: not apart. Far past the 50 % line: reported as it is.

**Line 106**, after `{`: A turned body: its pivot is read on its own axes. The lower body turned 90 degrees about x (its y points down): its pivot

**Line 107**, before `Frame upper, lower;`:

(0, -0.12, 0) lands at -0.33, against a's -0.30, so 0.03 of the longer 0.12.

**Line 115**, after `{`: Too short to say: nothing.
