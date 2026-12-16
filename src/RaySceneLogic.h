#pragma once
// pure helpers for ray scene: no game or graphics types, so tests/RaySceneTests.cpp runs them
#include <bit>
#include <cmath>
#include <cstdint>

namespace ngvr::rayscene
{
    // the game's half-precision positions, IEEE 754 binary16
    inline float HalfToFloat(std::uint16_t a_h)
    {
        const bool negative = (a_h & 0x8000u) != 0;
        const std::uint32_t exponent = (a_h >> 10) & 0x1fu, mantissa = a_h & 0x3ffu;
        float v;
        if (exponent == 0) v = std::ldexp(static_cast<float>(mantissa), -24);
        else if (exponent == 31) v = mantissa ? std::bit_cast<float>(0x7fc00000u) : std::bit_cast<float>(0x7f800000u);
        else v = std::bit_cast<float>(((exponent + 112u) << 23) | (mantissa << 13));
        return negative ? -v : v;
    }
}
