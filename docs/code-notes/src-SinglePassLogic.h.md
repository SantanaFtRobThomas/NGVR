# Comments from src/SinglePassLogic.h

The comments taken out of `src/SinglePassLogic.h` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

SinglePassLogic.h - [Debug] iSinglePassTest: one shader's G-buffer draws drawn once with their instances doubled into a target
twice an eye's width (the left eye in the left half, the right in the right, by instance), and drawn again as each eye draws them into
a reference target of the eye's own size. Here: the two compared, pixel for pixel, half by half, as ShaderSwap.cpp reads them back.

**Line 27**, before `inline std::uint32_t DepthAt(const std::uint8_t* a_row, int a_x, int a_bytes, std::uint32_t a_mask)`:

A pixel's depth: its first four bytes, masked (a 24-bit depth leaves the stencil's byte out). Drawn when it isn't the clear's.

**Line 35**, before `inline DepthStats CompareDepth(const std::uint8_t* a_side, std::size_t a_sidePitch, const std::uint8_t* a_ref, std::size_t a_refPitch, int a_width,`:

The side target's half a_half (0 left, 1 right; the side target is 2 * a_width wide) against an eye's reference (a_width wide).
Depths are compared as integers: a 24-bit unorm's units, or a positive float's steps.

**Line 73**, before `enum class Kind { Bytes, Unorm16, Half, Float32 };`:

How a target's pixel is compared, component by component: bytes and 16-bit unorms by their integer steps, floats by value.

**Line 81**, after `else if (exponent == 31) v = mantissa ? 0.0f : 65504.0f * 2;`: NaN as 0, infinity as past the largest

**Line 96**, before `std::array<std::uint64_t, 4> buckets{};`:

pixels by their largest component difference in rounding units (a step; for a float 2^-10 of its size, 2^-20 near 0):
within 1 (equal included), 16, 256, and past

**Line 101**, before `inline TargetStats CompareTarget(const std::uint8_t* a_side, std::size_t a_sidePitch, const std::uint8_t* a_ref, std::size_t a_refPitch, int a_width,`:

A colour target's half against the reference, where a_same (CompareDepth's) says both drew the same surface.
