# Comments from tests/BodyTests.cpp

The comments taken out of `tests/BodyTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "BodyLogic.h"`:

BodyTests.cpp - where the body stands under the head.

**Line 21**, before `CHECK(Near(StepHeading(0, 10 * deg, 15 * deg, 90 * deg, 0.1f), 0));`:

Inside the dead zone it stays; past it, it follows the excess, up to the rate.

**Line 27**, before `CHECK(Near(StepHeading(170 * deg, -170 * deg, 5 * deg, 0, 0.1f), -175 * deg));`:

The short way round, across south.

**Line 30**, before `const auto root = RootUnderHead({ 100, 200, 500 }, 400, 90 * deg, 8, 1, 0.9f);`:

Heading east: y of the body runs along +x; the root is behind the head, on the floor.

**Line 36**, before `CHECK(Near(ScaleToHead(112, 120, 0.8f, 1.2f), 112.0f / 120));`:

Sized to the head, within limits.

**Line 42**, before `CHECK(Near(CrouchOf(100, 112, 40), 12));`:

The hips drop only for a lower head, and only so far.

**Line 47**, before `{`:

A bone is turned the least: what it was along goes along the new way, and the axis of the turn stays.

**Line 57**, before `{`:

Feet. Standing: they're where they stand, and they stay when the body shifts less than the threshold.

**Line 70**, before `math::Vec3 further[2]{ { -12, 20, 0 }, { 12, 20, 0 } };`:

Past it, one foot lifts, the other stays planted, and it lands where it should stand.

**Line 78**, before `for (int i = 0; i < 100; ++i) StepFeet(w, further, { 0, 0, 0 }, 0.01f, ws);`:

Then the other.

**Line 83**, before `math::Vec3 far[2]{ { 988, 20, 0 }, { 1012, 20, 0 } };`:

A teleport: there at once.

**Line 89**, before `Walk walking;`:

Walking: the feet take turns and keep up, never further from the body than a stride or so.

**Line 107**, before `CHECK(Near(WithinReach({ 0, 0, 60 }, { 0, 0, 0 }, 58), { 0, 0, 2 }));`:

A foot out of reach comes back along the line to the hip.

**Line 111**, before `CHECK(Near(FollowWithin({ 0, 0, 0 }, { 10, 0, 5 }, 18), { 0, 0, 5 }));`:

Leaning: within the radius the body stays; past it, it follows; height is the wanted one's.

**Line 116**, before `{`:

The torso leans towards the head, no further than it may; half a turn twice is the turn.

**Line 126**, before `const math::Vec3 head{ 100, 200, 500 };`:

The head goes ahead by that much, and what was ahead of the head comes back to it.

**Line 133**, before `const std::vector<std::string> words{ "Helm", "", "eyes" };`:

A name has a word in it, whatever the case; and nothing's hidden by an empty word.

**Line 143**, before `CHECK(Near(EyesOf({ 0, 0, 120.5f }, { -1.2f, -1.2f, 120.8f }, 20), 120.5f));`:

The eyes are the camera bone's, unless it has wandered off from the head.

**Line 149**, before `CHECK(Near(GroundAbove(true, 112, 100, 30), 12.0f));`:

A foot meets the ground it can reach, and leaves a ledge or a gap alone.

**Line 154**, before `CHECK(Near(HipDrop(-5, 20), 0.0f));`:

The hips go down only for a foot below the body, and only so far.
