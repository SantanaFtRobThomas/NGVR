# Comments from src/Rays.h

Every comment taken out of `src/Rays.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Rays.h - asks the game's physics what a line hits, in the player's cell.

**Line 8**, before `inline constexpr std::uint32_t kSight = 41;   // COL_LAYER kLOS`:

What a ray can hit is set by the layer it goes as. The game's own line-of-sight rays go as kSight.

**Line 9**, after `inline constexpr std::uint32_t kSight = 41;`: COL_LAYER kLOS

**Line 17**, after `math::Vec3      normal{};`: unit length, off the surface. On an actor's body it reads (0, 1, 0) however the ray arrives: don't rely on it there

**Line 19**, after `RE::NiAVObject* object = nullptr;`: its 3D, if it has any

**Line 23**, before `Hit Cast(const math::Vec3& a_from, const math::Vec3& a_to, std::uint32_t a_layer);`:

The first thing between two points, ignoring the player. Any thread, in the game's own way (it takes the world's lock).
