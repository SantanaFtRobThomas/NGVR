#pragma once
// pure helpers for ray scene: no game or graphics types, so tests/RaySceneTests.cpp runs them
#include <bit>
#include <cmath>
#include <cstdint>
#include <string_view>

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

    // a texture's path against comma-separated parts of paths, either slash and any case
    inline bool PathHasAny(std::string_view a_path, std::string_view a_parts)
    {
        const auto same = [](char a, char b) {
            const auto plain = [](char c) { return c == '/' ? '\\' : c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
            return plain(a) == plain(b);
        };
        while (!a_parts.empty()) {
            const auto end = a_parts.find(',');
            auto part = a_parts.substr(0, end);
            while (!part.empty() && part.front() == ' ') part.remove_prefix(1);
            while (!part.empty() && part.back() == ' ') part.remove_suffix(1);
            for (std::size_t i = 0; !part.empty() && i + part.size() <= a_path.size(); ++i) {
                std::size_t k = 0;
                while (k < part.size() && same(a_path[i + k], part[k])) ++k;
                if (k == part.size()) return true;
            }
            a_parts.remove_prefix(end == std::string_view::npos ? a_parts.size() : end + 1);
        }
        return false;
    }
}
