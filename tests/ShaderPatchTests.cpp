// ShaderPatchTests.cpp - taking the forced early depth test off a compiled pixel shader.
#include "ShaderPatchLogic.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace ngvr::shaderpatch;

namespace
{
    constexpr std::uint32_t kGlobalFlagsEarly = 106u | (1u << 24) | (1u << 13);
    constexpr std::uint32_t kGlobalFlagsPlain = 106u | (1u << 24);
    constexpr std::uint32_t kDiscard = 13u | (3u << 24);
    constexpr std::uint32_t kRet = 62u | (1u << 24);

    void Put(std::vector<std::uint8_t>& a_out, std::uint32_t a_value)
    {
        for (int i = 0; i < 4; ++i) a_out.push_back(static_cast<std::uint8_t>(a_value >> (i * 8)));
    }
    std::vector<std::uint32_t> Program(std::uint32_t a_flags, bool a_discard)
    {
        std::vector<std::uint32_t> tokens{ a_flags };
        if (a_discard) { tokens.push_back(kDiscard); tokens.push_back(0x00100000); tokens.push_back(0); }
        tokens.push_back(kRet);
        return tokens;
    }
    std::vector<std::uint8_t> Blob(const std::vector<std::uint32_t>& a_body, std::uint32_t a_programType = 0)
    {
        const std::uint32_t chunkBytes = 8 + (2 + static_cast<std::uint32_t>(a_body.size())) * 4;
        const std::uint32_t total = 36 + chunkBytes;
        std::vector<std::uint8_t> out{ 'D', 'X', 'B', 'C' };
        out.resize(20, 0);
        Put(out, 1);
        Put(out, total);
        Put(out, 1);
        Put(out, 36);
        out.insert(out.end(), { 'S', 'H', 'E', 'X' });
        Put(out, chunkBytes - 8);
        Put(out, (a_programType << 16) | 0x50);
        Put(out, 2 + static_cast<std::uint32_t>(a_body.size()));
        for (const auto token : a_body) Put(out, token);
        const auto sum = Checksum(out.data(), out.size());
        std::memcpy(out.data() + 4, sum.data(), 16);
        return out;
    }
    std::uint32_t FlagsToken(const std::vector<std::uint8_t>& a_blob) { return detail::Read32(a_blob.data() + 52); }
}

int main()
{
    // The checksum's own padding, on message lengths either side of its 56-byte turn. Worked out by a script that reproduces every
    // stored checksum in the game's own shader archive.
    {
        std::vector<std::uint8_t> m(20 + 3, 0x11);
        const std::array<std::uint8_t, 16> e{ 0x5b, 0x6f, 0x26, 0x12, 0x96, 0x88, 0x37, 0xec, 0xf5, 0x0a, 0xe0, 0x1f, 0x90, 0xa2, 0x0a, 0xc5 };
        CHECK(Checksum(m.data(), m.size()) == e);
    }
    {
        std::vector<std::uint8_t> m(20 + 60, 0x22);
        const std::array<std::uint8_t, 16> e{ 0x7e, 0x0c, 0xd4, 0x45, 0x42, 0xa0, 0x20, 0x4c, 0xaf, 0x2d, 0x32, 0x20, 0x1a, 0xdf, 0x5c, 0x80 };
        CHECK(Checksum(m.data(), m.size()) == e);
    }
    {
        std::vector<std::uint8_t> m(20 + 129, 0x33);
        const std::array<std::uint8_t, 16> e{ 0xc4, 0xce, 0x96, 0xdf, 0xc8, 0xd4, 0x0b, 0x2f, 0xe7, 0x6e, 0xbb, 0xfb, 0xfe, 0x99, 0x48, 0xf4 };
        CHECK(Checksum(m.data(), m.size()) == e);
    }
    // Forced early depth and a discard: the flag comes off and the checksum follows.
    {
        auto blob = Blob(Program(kGlobalFlagsEarly, true));
        const auto before = blob;
        CHECK(ClearForcedEarlyDepth(blob.data(), blob.size()));
        CHECK(FlagsToken(blob) == kGlobalFlagsPlain);
        const auto sum = Checksum(blob.data(), blob.size());
        CHECK(std::memcmp(blob.data() + 4, sum.data(), 16) == 0);
        CHECK(std::memcmp(blob.data() + 4, before.data() + 4, 16) != 0);
        CHECK(!ClearForcedEarlyDepth(blob.data(), blob.size()));
    }
    // No discard: the early test costs nothing, so it stays. No flag, or not a pixel shader: nothing to do.
    {
        auto keeps = Blob(Program(kGlobalFlagsEarly, false));
        const auto before = keeps;
        CHECK(!ClearForcedEarlyDepth(keeps.data(), keeps.size()));
        CHECK(keeps == before);
        auto plain = Blob(Program(kGlobalFlagsPlain, true));
        CHECK(!ClearForcedEarlyDepth(plain.data(), plain.size()));
        auto vertex = Blob(Program(kGlobalFlagsEarly, true), 1);
        CHECK(!ClearForcedEarlyDepth(vertex.data(), vertex.size()));
    }
    // Damaged containers are left alone.
    {
        auto blob = Blob(Program(kGlobalFlagsEarly, true));
        const auto good = blob;
        CHECK(!ClearForcedEarlyDepth(nullptr, 0));
        CHECK(!ClearForcedEarlyDepth(blob.data(), 16));
        blob[0] = 'X';
        CHECK(!ClearForcedEarlyDepth(blob.data(), blob.size()));
        blob = good;
        blob[28] = 0xff;   // more chunks than fit
        CHECK(!ClearForcedEarlyDepth(blob.data(), blob.size()));
        blob = good;
        blob[32] = 0xff;   // a chunk past the end
        CHECK(!ClearForcedEarlyDepth(blob.data(), blob.size()));
        blob = good;
        blob[52 + 3] = 0;  // an instruction of no length
        CHECK(!ClearForcedEarlyDepth(blob.data(), blob.size()));
        blob = good;
        blob[48] = 0xff;   // more tokens than fit
        CHECK(!ClearForcedEarlyDepth(blob.data(), blob.size()));
    }
    std::printf("shader patch tests passed\n");
    return 0;
}
