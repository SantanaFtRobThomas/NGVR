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

    // The G-buffer pixel shaders pack each pixel's view-space normal as a sphere map, n.xy / sqrt(8 - 8 n.z), which can't hold a
    // normal pointing straight away from the view (n.z 1). Before packing, they clamp n.z to 0 ("min rA.z, rB.x, l(0)") and normalise
    // again: a normal that leans away from the view's centre line is laid square to it. Looking up, the ground and the roofs lean away,
    // so their normals tip toward the view: lit by a sun ahead, they go dark, and the further up the view goes the darker (ssh1). A level
    // road texel with the head 28 degrees up packed (0.02, 1.00, 0.00) and took 0.005 of the sun (rdt2); raised, (0.02, 0.86, 0.50),
    // world up as seen from 28 degrees up, and 0.34 (rdt1). FO4VR's shaders have the same clamp.
    // Raises that clamp's 0 to a_limit, in each clamp an encode follows (a "mad rC.?, rD.?, l(-8), l(8)" within 160 tokens), and signs
    // the result. Returns how many it raised: 0 leaves the blob as it was. The clamp comes before the normal is normalised again, so a
    // normal pointing almost straight away still comes out at n.z 1, and 8 - 8 n.z at 0 made 4 texels not-a-number in shm3 (none at the
    // game's 0, shm4). So the encode's 8 goes to 8.001 too: the packing stays finite, and other normals move by under 0.2%.
    inline int LoosenNormalClamp(std::uint8_t* a_blob, std::size_t a_size, float a_limit)
    {
        constexpr std::uint32_t kTagShex = 0x58454853, kTagShdr = 0x52444853;
        constexpr std::uint32_t kOpMad = 50, kOpMin = 51, kOpCustomData = 53;
        constexpr std::uint32_t kDestTempZ = 0x00100042, kDestTemp = 0x00100002, kDestTempMask = 0xffffff0f;
        constexpr std::uint32_t kSrcTempOne = 0x0010000a, kSrcTempOneMask = 0xffffffcf, kImmediateScalar = 0x00004001;
        constexpr std::uint32_t kZero = 0x00000000, kMinusEight = 0xc1000000, kEight = 0x41000000;
        constexpr std::size_t kEncodeWithin = 160;
        if (!a_blob || a_size < 32 || std::memcmp(a_blob, "DXBC", 4) != 0 || !(a_limit > 0.0f && a_limit < 1.0f)) return 0;
        const std::uint32_t chunks = detail::Read32(a_blob + 28);
        if (chunks > (a_size - 32) / 4) return 0;
        for (std::uint32_t i = 0; i < chunks; ++i) {
            const std::size_t chunk = detail::Read32(a_blob + 32 + i * 4);
            if (chunk > a_size || a_size - chunk < 16) return 0;
            const std::uint32_t tag = detail::Read32(a_blob + chunk);
            if (tag != kTagShex && tag != kTagShdr) continue;
            const std::size_t program = chunk + 8;
            if (detail::Read32(a_blob + program) >> 16 != 0) return 0;   // not a pixel shader
            const std::size_t tokens = detail::Read32(a_blob + program + 4);
            if (tokens > (a_size - program) / 4) return 0;
            const auto word = [&](std::size_t a_at) { return detail::Read32(a_blob + program + a_at * 4); };
            std::size_t clamps[8]{}, encodes[8]{};
            int found = 0;
            std::size_t pending = 0;   // the token of a clamp waiting for its encode, or 0
            for (std::size_t at = 2; at < tokens;) {
                const std::uint32_t token = word(at);
                const std::uint32_t op = token & 0x7ff;
                std::size_t length = (token >> 24) & 0x7f;
                if (op == kOpCustomData) {
                    if (at + 1 >= tokens) return 0;
                    length = word(at + 1);
                }
                if (length == 0 || length > tokens - at) return 0;
                if (pending && at - pending > kEncodeWithin) pending = 0;
                if (op == kOpMin && length == 7 && word(at + 1) == kDestTempZ && (word(at + 3) & kSrcTempOneMask) == kSrcTempOne &&
                    word(at + 5) == kImmediateScalar && word(at + 6) == kZero) {
                    pending = at;
                } else if (pending && op == kOpMad && length == 9 && (word(at + 1) & kDestTempMask) == kDestTemp &&
                           (word(at + 3) & kSrcTempOneMask) == kSrcTempOne &&
                           word(at + 5) == kImmediateScalar &&
                           word(at + 6) == kMinusEight && word(at + 7) == kImmediateScalar && word(at + 8) == kEight) {
                    if (found < 8) { clamps[found] = pending; encodes[found] = at; ++found; }
                    pending = 0;
                }
                at += length;
            }
            if (found == 0) return 0;
            std::uint32_t limit = 0;
            std::memcpy(&limit, &a_limit, 4);
            constexpr float kGuarded = 8.001f;
            std::uint32_t guarded = 0;
            std::memcpy(&guarded, &kGuarded, 4);
            for (int k = 0; k < found; ++k) {
                std::memcpy(a_blob + program + (clamps[k] + 6) * 4, &limit, 4);
                std::memcpy(a_blob + program + (encodes[k] + 8) * 4, &guarded, 4);
            }
            const auto sum = Checksum(a_blob, a_size);
            std::memcpy(a_blob + 4, sum.data(), 16);
            return found;
        }
        return 0;
    }
}
