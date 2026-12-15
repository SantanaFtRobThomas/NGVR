# Comments from tests/PhysicsTests.cpp

Every comment taken out of `tests/PhysicsTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PhysicsLogic.h"`:

PhysicsTests.cpp - keyframed bodies' velocities and the collision layer rows.

**Line 15**, before `const m::Mat3 same{};`:

Half a unit in a hundredth of a second is 50 a second, and stays under the limit.

**Line 20**, before `v = DriveTo({ 0, 0, 0 }, same, { 0, 10, 0 }, same, 0.01f, 100);`:

Over the limit, it's the limit, the same way.

**Line 23**, before `v = DriveTo({ 0, 0, 0 }, same, { 1, 0, 0 }, same, 0, 100);`:

No time: no speed, rather than infinity.

**Line 26**, before `v = DriveTo({ 0, 0, 0 }, same, { 0, 0, 0 }, m::RotZ(m::Rad(90)), 1, 100);`:

A quarter turn about z in a second.

**Line 30**, before `const m::Mat3 from = m::Mul(m::RotZ(m::Rad(40)), m::RotX(m::Rad(25)));`:

Applying what it says takes the body there: a small turn in small time, from an arbitrary start.

**Line 35**, before `v = DriveTo({ 0, 0, 0 }, same, { 0, 0, 0 }, m::RotZ(m::Rad(270)), 1, 100);`:

The short way round, past a half turn.

**Line 43**, after `rows[2] = std::uint64_t{ 1 } << 5;`: a row in it already, to lose

**Line 44**, after `rows[4] = std::uint64_t{ 1 } << 9;`: a row that gains and keeps what it had

**Line 52**, before `CHECK(Near(Beyond({ 0, 0, 0 }, { 10, 0, 0 }, 2), m::Vec3{ 12, 0, 0 }));`:

A ray 2 past a line 10 long.

**Line 55**, before `CHECK(Near(ComeBack({ 0, 0, 0 }, { 10, 0, 0 }, 2, 1), m::Vec3{}));`:

Nothing hit, nothing to do.

**Line 57**, before `CHECK(Near(ComeBack({ 0, 0, 0 }, { 10, 0, 0 }, 2, 0.5f), m::Vec3{ -6, 0, 0 }));`:

Hit halfway along that 12: come back the other 6, which leaves the margin clear of the surface at 6.

**Line 60**, before `const m::Vec3 from{ 3, -4, 7 }, to{ 8, 9, -2 };`:

Any line: after coming back, the tip plus its margin is where the ray hit.

**Line 67**, before `CHECK(Near(StepPush({ -1, 0, 0 }, { -5, 0, 0 }, 0.01f, 0.1f), m::Vec3{ -5, 0, 0 }));`:

Back at once, out again slowly.

**Line 73**, before `CHECK(Near(TipOfBound({ 0, 20, 0 }, 22), m::Vec3{ 0, 42, 0 }));`:

A bat's bound: centre 20 along, radius 22, so 42 from the grip.

**Line 76**, before `const std::vector<std::vector<m::Vec3>> blade{ { { 0, -5, 0 }, { 1, 40, 2 } }, { { 0, 70, -3 }, { 2, 20, 0 } } };`:

[Physics] bWeaponLineFromMeshes: a blade's points reach 70 along the line though its bound reaches 144; none ahead, 0.

**Line 83**, before `const auto box = [](float a_x, float a_y, float a_z) {`:

A rifle's parts: a barrel 30 long, a stock 20, a round 2, a triangle (too few points) and a receiver 12.

**Line 96**, after `{`: [Physics] iWeaponHullDirections: a cube's 8 corners kept out of a grid through it; few points or 0 directions, all of them

**Line 112**, before `std::vector<ngvr::math::Vec3> ball;`:

A sphere's points: each kept one is as far out as any (all on its hull), and a direction's furthest is found.
