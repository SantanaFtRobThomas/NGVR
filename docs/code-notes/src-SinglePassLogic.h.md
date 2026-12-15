# Comments from src/SinglePassLogic.h

Every comment taken out of `src/SinglePassLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

SinglePassLogic.h - [Debug] iSinglePassTest: one shader's G-buffer draws drawn once with their instances doubled into a target
twice an eye's width (the left eye in the left half, the right in the right, by instance), and drawn again as each eye draws them into
a reference target of the eye's own size. Here: the two compared, pixel for pixel, half by half, as ShaderSwap.cpp reads them back.

**Line 18**, after `std::uint64_t both = 0;`: pixels drawn in both

**Line 19**, after `std::uint64_t equal = 0;`: of them, the same depth to the bit

**Line 20**, after `std::uint64_t within = 0;`: of them, within a_nearUnits (equal included)

**Line 21**, after `std::uint64_t refOnly = 0;`: drawn in the reference only

**Line 22**, after `std::uint64_t sideOnly = 0;`: drawn in the side target's half only

**Line 24**, after `std::vector<std::uint8_t> same;`: per reference pixel: 1 where both drew within a_nearUnits, where their targets are compared

**Line 27**, before `inline std::uint32_t DepthAt(const std::uint8_t* a_row, int a_x, int a_bytes, std::uint32_t a_mask)`:

A pixel's depth: its first four bytes, masked (a 24-bit depth leaves the stencil's byte out). Drawn when it isn't the clear's.

**Line 35**, before `inline DepthStats CompareDepth(const std::uint8_t* a_side, std::size_t a_sidePitch, const std::uint8_t* a_ref, std::size_t a_refPitch, int a_width,`:

The side target's half a_half (0 left, 1 right; the side target is 2 * a_width wide) against an eye's reference (a_width wide).
Depths are compared as integers: a 24-bit unorm's units, or a positive float's steps.

**Line 73**, before `enum class Kind { Bytes, Unorm16, Half, Float32 };`:

How a target's pixel is compared, component by component: bytes and 16-bit unorms by their integer steps, floats by value.

**Line 80**, after `if (exponent == 0) v = static_cast<float>(mantissa) * (1.0f / 16777216.0f);`: 2^-24 a step below the normals

**Line 81**, after `else if (exponent == 31) v = mantissa ? 0.0f : 65504.0f * 2;`: NaN as 0, infinity as past the largest

**Line 92**, after `std::uint64_t compared = 0;`: pixels both drew at the same depth

**Line 93**, after `std::uint64_t equal = 0;`: of them, every byte the same

**Line 94**, after `std::uint64_t within = 0;`: of them, every component within rounding: one step, or for a float 2^-10 of its size (2^-20 near 0)

**Line 95**, after `double worst = 0;`: the largest component difference: steps, or a float's value

**Line 96**, before `std::array<std::uint64_t, 4> buckets{};`:

pixels by their largest component difference in rounding units (a step; for a float 2^-10 of its size, 2^-20 near 0):
within 1 (equal included), 16, 256, and past

**Line 101**, before `inline TargetStats CompareTarget(const std::uint8_t* a_side, std::size_t a_sidePitch, const std::uint8_t* a_ref, std::size_t a_refPitch, int a_width,`:

A colour target's half against the reference, where a_same (CompareDepth's) says both drew the same surface.

**Line 118**, after `double units = 0;`: the pixel's largest difference in rounding units
