// ShaderPatchLogic.h - reads and edits compiled D3D shaders (DXBC containers). Pure, so the tests can reach it.
//
// Some of the game's G-buffer pixel shaders force the early depth test and also discard pixels. Depth is then written before the shader
// decides to discard, so a test-only state is the only one they can safely run with. [Stereo] bZPrePass=0 needs them to write depth, so the
// flag comes off. The container's checksum covers the bytes, so it's worked out again: a variant of MD5, as native D3D11 refuses a wrong one.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ngvr::shaderpatch
{
    namespace detail
    {
        inline std::uint32_t Read32(const std::uint8_t* a_at)
        {
            std::uint32_t value = 0;
            std::memcpy(&value, a_at, 4);
            return value;
        }
        inline void Md5Block(std::uint32_t* a_state, const std::uint8_t* a_block)
        {
            static constexpr std::uint8_t kShift[64]{
                7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21 };
            static constexpr std::uint32_t kSine[64]{
                0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
                0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
                0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
                0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
            std::uint32_t a = a_state[0], b = a_state[1], c = a_state[2], d = a_state[3];
            for (int i = 0; i < 64; ++i) {
                std::uint32_t f = 0;
                int word = 0;
                if (i < 16) { f = (b & c) | (~b & d); word = i; }
                else if (i < 32) { f = (d & b) | (~d & c); word = (5 * i + 1) % 16; }
                else if (i < 48) { f = b ^ c ^ d; word = (3 * i + 5) % 16; }
                else { f = c ^ (b | ~d); word = (7 * i) % 16; }
                f += a + kSine[i] + Read32(a_block + word * 4);
                a = d;
                d = c;
                c = b;
                b += (f << kShift[i]) | (f >> (32 - kShift[i]));
            }
            a_state[0] += a;
            a_state[1] += b;
            a_state[2] += c;
            a_state[3] += d;
        }
    }

    // The container's checksum: MD5's rounds over everything after the stored checksum, with its own padding.
    inline std::array<std::uint8_t, 16> Checksum(const std::uint8_t* a_blob, std::size_t a_size)
    {
        std::uint32_t state[4]{ 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
        std::array<std::uint8_t, 16> out{};
        if (a_size < 20) return out;
        const std::uint8_t* message = a_blob + 20;
        const std::size_t length = a_size - 20;
        const auto bits = static_cast<std::uint32_t>(length * 8);
        const std::uint32_t tail = (bits >> 2) | 1;
        const std::size_t whole = length / 64;
        for (std::size_t i = 0; i < whole; ++i) detail::Md5Block(state, message + i * 64);
        const std::uint8_t* rest = message + whole * 64;
        const std::size_t left = length - whole * 64;
        std::uint8_t block[64]{};
        if (left >= 56) {
            std::memcpy(block, rest, left);
            block[left] = 0x80;
            detail::Md5Block(state, block);
            std::memset(block, 0, sizeof(block));
            std::memcpy(block, &bits, 4);
            std::memcpy(block + 60, &tail, 4);
        } else {
            std::memcpy(block, &bits, 4);
            std::memcpy(block + 4, rest, left);
            block[4 + left] = 0x80;
            std::memcpy(block + 60, &tail, 4);
        }
        detail::Md5Block(state, block);
        std::memcpy(out.data(), state, 16);
        return out;
    }

    // Clears the forced early depth test from a pixel shader that also discards, and signs the result.
    // Returns whether it changed anything. Anything that doesn't read as a well-formed container is left alone.
    inline bool ClearForcedEarlyDepth(std::uint8_t* a_blob, std::size_t a_size)
    {
        constexpr std::uint32_t kTagShex = 0x58454853, kTagShdr = 0x52444853;
        constexpr std::uint32_t kForceEarlyDepth = 1u << 13;
        constexpr std::uint32_t kOpDiscard = 13, kOpCustomData = 53, kOpGlobalFlags = 106;
        if (!a_blob || a_size < 32 || std::memcmp(a_blob, "DXBC", 4) != 0) return false;
        const std::uint32_t chunks = detail::Read32(a_blob + 28);
        if (chunks > (a_size - 32) / 4) return false;
        for (std::uint32_t i = 0; i < chunks; ++i) {
            const std::size_t chunk = detail::Read32(a_blob + 32 + i * 4);
            if (chunk > a_size || a_size - chunk < 16) return false;
            const std::uint32_t tag = detail::Read32(a_blob + chunk);
            if (tag != kTagShex && tag != kTagShdr) continue;
            const std::size_t program = chunk + 8;
            if (detail::Read32(a_blob + program) >> 16 != 0) return false;   // not a pixel shader
            const std::size_t tokens = detail::Read32(a_blob + program + 4);
            if (tokens > (a_size - program) / 4) return false;
            std::uint8_t* flags = nullptr;
            bool discards = false;
            for (std::size_t at = 2; at < tokens;) {
                std::uint8_t* where = a_blob + program + at * 4;
                const std::uint32_t token = detail::Read32(where);
                const std::uint32_t op = token & 0x7ff;
                std::size_t length = (token >> 24) & 0x7f;
                if (op == kOpCustomData) {
                    if (at + 1 >= tokens) return false;
                    length = detail::Read32(where + 4);
                }
                if (length == 0) return false;
                if (op == kOpGlobalFlags && (token & kForceEarlyDepth) != 0) flags = where;
                if (op == kOpDiscard) discards = true;
                at += length;
            }
            if (!flags || !discards) return false;
            const std::uint32_t cleared = detail::Read32(flags) & ~kForceEarlyDepth;
            std::memcpy(flags, &cleared, 4);
            const auto sum = Checksum(a_blob, a_size);
            std::memcpy(a_blob + 4, sum.data(), 16);
            return true;
        }
        return false;
    }
}
