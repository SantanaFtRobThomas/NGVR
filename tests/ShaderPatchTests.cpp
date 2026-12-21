#include "ShaderPatchLogic.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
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

    // the light shader's pick in small: depth remapped, view position rebuilt from rows r3 to r6, splits tested
    std::vector<std::uint32_t> PickProgram(bool a_foreign, bool a_tests)
    {
        std::vector<std::uint32_t> t{ 104u | (2u << 24), 8 };
        t.insert(t.end(), { 50u | (9u << 24), 0x00100042, 2, 0x0010000a, 1, 0x00004001, 0x3f8147ae, 0x00004001, 0xbc23d70a });
        for (std::uint32_t row = 0; row < 4; ++row)
            t.insert(t.end(), { 17u | (7u << 24), 0x00100002 | (0x10u << (row < 3 ? row : 2)), row < 3 ? 1u : 0u, 0x00100e46, 3 + row, 0x00100e46, 2 });
        t.insert(t.end(), { 14u | (7u << 24), 0x00100072, 1, 0x00100246, 1, 0x0010002a, 0 });
        if (a_foreign) t.insert(t.end(), { 56u | (7u << 24), 0x00100082, 1, 0x0010002a, 2, 0x00004001, 0x42c80000 });
        if (a_tests) {
            t.insert(t.end(), { 49u | (8u << 24), 0x00100012, 6, 0x0010002a, 2, 0x0020801a, 2, 10 });
            t.insert(t.end(), { 0u | (9u << 24), 0x00100012, 7, 0x0010002a, 2, 0x8020800a, 0x41, 2, 10 });
        }
        t.insert(t.end(), { 54u | (5u << 24), 0x00100042, 2, 0x00004001, 0 });
        t.insert(t.end(), { 56u | (7u << 24), 0x00100012, 0, 0x0010002a, 2, 0x00004001, 0x40000000 });
        t.push_back(kRet);
        return t;
    }
}

int main()
{
    // expected sums from a script that reproduces every stored checksum in the game's shader archive; lengths straddle the 56-byte turn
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
    // with no discard the early test costs nothing, so it stays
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
    {
        auto cuts = Blob(Program(kGlobalFlagsPlain, true));
        CHECK(Discards(cuts.data(), cuts.size()));
        const auto solid = Blob(Program(kGlobalFlagsPlain, false));
        CHECK(!Discards(solid.data(), solid.size()));
        // a constant table's own words must not read as a discard
        const auto table = Blob({ kGlobalFlagsPlain, 53u, 6, kDiscard, 0x00100000, 0, kDiscard, kRet });
        CHECK(!Discards(table.data(), table.size()));
        CHECK(!Discards(nullptr, 0) && !Discards(cuts.data(), 16));
        cuts[52 + 3] = 0;
        CHECK(!Discards(cuts.data(), cuts.size()));
    }
    // tokens copied from the game's G-buffer shaders, Shaders011.fxp blobs 2607 and 2605; the encode comes 78 tokens on
    {
        const std::vector<std::uint32_t> clamp{ 0x07000033, 0x00100042, 0, 0x0010000a, 0, 0x00004001, 0 };
        const std::vector<std::uint32_t> encode{ 0x09000032, 0x00100082, 0, 0x0010002a, 1, 0x00004001, 0xc1000000, 0x00004001, 0x41000000 };
        const std::vector<std::uint32_t> filler{ 0x05000036, 0x00100012, 1, 0x0010000a, 2 };   // mov r1.x, r2.x
        const auto program = [&](bool a_clamp, int a_fillers, bool a_encode) {
            std::vector<std::uint32_t> body;
            if (a_clamp) body.insert(body.end(), clamp.begin(), clamp.end());
            for (int i = 0; i < a_fillers; ++i) body.insert(body.end(), filler.begin(), filler.end());
            if (a_encode) body.insert(body.end(), encode.begin(), encode.end());
            body.push_back(kRet);
            return body;
        };
        const auto floatAt = [](const std::vector<std::uint8_t>& a_blob, std::size_t a_token) {
            float v = -1.0f;
            std::memcpy(&v, a_blob.data() + 52 + a_token * 4, 4);
            return v;
        };
        const auto limitAt = [&](const std::vector<std::uint8_t>& a_blob) { return floatAt(a_blob, 6); };
        auto blob = Blob(program(true, 15, true));
        const auto before = blob;
        CHECK(LoosenNormalClamp(blob.data(), blob.size(), 0.95f) == 1);
        CHECK(limitAt(blob) == 0.95f);
        const std::size_t encodeAt = clamp.size() + 15 * filler.size();
        CHECK(floatAt(blob, encodeAt + 8) == 8.001f);   // the encode's 8, guarded
        CHECK(floatAt(blob, encodeAt + 6) == -8.0f);
        const auto sum = Checksum(blob.data(), blob.size());
        CHECK(std::memcmp(blob.data() + 4, sum.data(), 16) == 0);
        CHECK(std::memcmp(blob.data() + 4, before.data() + 4, 16) != 0);
        CHECK(std::memcmp(blob.data() + 20, before.data() + 20, 52 - 20 + 6 * 4) == 0);   // only the two literals moved
        CHECK(std::memcmp(blob.data() + 52 + 7 * 4, before.data() + 52 + 7 * 4, (encodeAt + 8 - 7) * 4) == 0);
        CHECK(LoosenNormalClamp(blob.data(), blob.size(), 0.9f) == 0);                      // done once: the literal isn't 0 now
        // a clamp with no encode near after it is for something else, so it's left alone
        auto alone = Blob(program(true, 15, false));
        const auto aloneBefore = alone;
        CHECK(LoosenNormalClamp(alone.data(), alone.size(), 0.95f) == 0);
        CHECK(alone == aloneBefore);
        auto far = Blob(program(true, 40, true));
        CHECK(LoosenNormalClamp(far.data(), far.size(), 0.95f) == 0);
        auto bare = Blob(program(false, 3, true));
        CHECK(LoosenNormalClamp(bare.data(), bare.size(), 0.95f) == 0);
        auto off = Blob(program(true, 3, true));
        CHECK(LoosenNormalClamp(off.data(), off.size(), 0.0f) == 0);
        CHECK(LoosenNormalClamp(off.data(), off.size(), 1.0f) == 0);
        auto vertex = Blob(program(true, 3, true), 1);
        CHECK(LoosenNormalClamp(vertex.data(), vertex.size(), 0.95f) == 0);
        auto damaged = Blob(program(true, 3, true));
        damaged[52 + 3] = 0x7f;
        CHECK(LoosenNormalClamp(damaged.data(), damaged.size(), 0.95f) == 0);
    }
    {
        auto blob = Blob(PickProgram(false, true));
        const auto before = blob;
        CHECK(PickCascadeByDistance(blob) == 1);
        constexpr std::size_t kProgram = 44, kAfterDiv = 48, kAdded = 62;
        CHECK(blob.size() == before.size() + kAdded * 4);
        CHECK(detail::Read32(blob.data() + 24) == blob.size());
        CHECK(detail::Read32(blob.data() + 40) == detail::Read32(before.data() + 40) + kAdded * 4);
        CHECK(detail::Read32(blob.data() + kProgram + 4) == detail::Read32(before.data() + kProgram + 4) + kAdded);
        CHECK(detail::Read32(blob.data() + kProgram + 12) == 9);   // one more temp, r8, for the working
        CHECK(std::memcmp(blob.data() + kProgram + 16, before.data() + kProgram + 16, (kAfterDiv - 4) * 4) == 0);
        const auto word = [&](std::size_t a_at) { return detail::Read32(blob.data() + kProgram + a_at * 4); };
        CHECK(word(kAfterDiv) == (16u | (7u << 24)) && word(kAfterDiv + 2) == 8 && word(kAfterDiv + 4) == 1);   // dp3 r8.x, r1.xyz, r1.xyz
        CHECK(word(kAfterDiv + 20) == (14u | (8u << 24)) && word(kAfterDiv + 25) == 6);                         // div r8.y, -r6.w, r6.z
        CHECK(word(kAfterDiv + 36) == (50u | (10u << 24)) && word(kAfterDiv + 37) == 0x00100042 && word(kAfterDiv + 38) == 8);   // mad r8.z
        CHECK(word(kAfterDiv + 46) == (57u | (7u << 24)) && word(kAfterDiv + 47) == 0x00100082 && word(kAfterDiv + 50) == 6);    // ne r8.w, r6.z, 0
        CHECK(word(kAfterDiv + 53) == (55u | (9u << 24)) && word(kAfterDiv + 54) == 0x00100042 && word(kAfterDiv + 55) == 2);    // movc r2.z
        CHECK(word(kAfterDiv + 56) == 0x0010003a && word(kAfterDiv + 58) == 0x0010002a && word(kAfterDiv + 60) == 0x0010002a && word(kAfterDiv + 61) == 2);
        CHECK(std::memcmp(blob.data() + kProgram + (kAfterDiv + kAdded) * 4, before.data() + kProgram + kAfterDiv * 4, before.size() - kProgram - kAfterDiv * 4) == 0);
        const auto sum = Checksum(blob.data(), blob.size());
        CHECK(std::memcmp(sum.data(), blob.data() + 4, 16) == 0);
        auto again = blob;
        CHECK(PickCascadeByDistance(again) == 0 && again == blob);   // its own working reads the depth first, so a second pass finds no pick
        auto plain = Blob(PickProgram(false, false));
        const auto plainBefore = plain;
        CHECK(PickCascadeByDistance(plain) == 0 && plain == plainBefore);
        auto foreign = Blob(PickProgram(true, true));
        const auto foreignBefore = foreign;
        CHECK(PickCascadeByDistance(foreign) == -1 && foreign == foreignBefore);
        auto vertex = Blob(PickProgram(false, true), 1);
        CHECK(PickCascadeByDistance(vertex) == 0);
        auto cut = Blob(PickProgram(false, true));
        cut.resize(cut.size() - 8);
        CHECK(PickCascadeByDistance(cut) == 0);
    }
    // a folder of the game's pixel shaders, one .dxbc each, with each changed one written beside it as .patched
    if (const char* dir = std::getenv("NGVR_SHADER_BLOBS")) {
        int changed = 0, left = 0, other = 0;
        for (const auto& entry : std::filesystem::directory_iterator(dir)) {
            if (entry.path().extension() != ".dxbc") continue;
            std::ifstream in(entry.path(), std::ios::binary);
            std::vector<std::uint8_t> blob((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const int result = PickCascadeByDistance(blob);
            if (result == 1) {
                ++changed;
                std::ofstream out(entry.path().string() + ".patched", std::ios::binary);
                out.write(reinterpret_cast<const char*>(blob.data()), static_cast<std::streamsize>(blob.size()));
            } else if (result < 0) {
                ++left;
                std::printf("left by depth: %s\n", entry.path().filename().string().c_str());
            } else {
                ++other;
            }
        }
        std::printf("game shaders: %d changed, %d left by depth, %d that pick no cascade\n", changed, left, other);
    }
    std::printf("shader patch tests passed\n");
    return 0;
}
