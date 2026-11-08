// InflateTests.cpp - zlib streams inflated: stored, fixed and dynamic Huffman blocks, several blocks in one stream, and streams that
// must be refused. The vectors are Python's zlib output for text made up here.
#include "InflateLogic.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
using namespace ngvr;

static const std::uint8_t kStored[]{
    120, 1, 1, 135, 0, 120, 255, 84, 104, 101, 32, 113, 117, 105, 99, 107, 32, 98, 114, 111, 119, 110, 32, 102, 111, 120, 32, 106, 
    117, 109, 112, 115, 32, 111, 118, 101, 114, 32, 116, 104, 101, 32, 108, 97, 122, 121, 32, 100, 111, 103, 46, 32, 84, 104, 101, 
    32, 113, 117, 105, 99, 107, 32, 98, 114, 111, 119, 110, 32, 102, 111, 120, 32, 106, 117, 109, 112, 115, 32, 111, 118, 101, 114, 
    32, 116, 104, 101, 32, 108, 97, 122, 121, 32, 100, 111, 103, 46, 32, 84, 104, 101, 32, 113, 117, 105, 99, 107, 32, 98, 114, 111, 
    119, 110, 32, 102, 111, 120, 32, 106, 117, 109, 112, 115, 32, 111, 118, 101, 114, 32, 116, 104, 101, 32, 108, 97, 122, 121, 32, 
    100, 111, 103, 46, 32, 249, 60, 48, 118 };
// 135 bytes
static const std::uint8_t kFixed[]{
    120, 1, 243, 72, 205, 201, 201, 215, 81, 240, 192, 164, 20, 1, 125, 44, 8, 214 };
// 2647 bytes, Adler-32 0x08f6ed99, starts b'food power d', block type 2
static const std::uint8_t kDynamic[]{
    120, 218, 141, 86, 139, 110, 131, 48, 12, 220, 167, 240, 107, 76, 13, 90, 165, 182, 84, 133, 173, 210, 126, 126, 11, 62, 82, 95, 
    46, 14, 155, 84, 133, 144, 248, 121, 182, 143, 78, 243, 124, 26, 238, 243, 51, 61, 134, 83, 154, 210, 109, 73, 195, 219, 207, 
    240, 53, 126, 94, 214, 97, 73, 235, 122, 73, 215, 116, 91, 135, 143, 241, 126, 63, 223, 210, 178, 240, 225, 180, 233, 46, 231, 
    239, 180, 203, 187, 208, 248, 184, 206, 143, 214, 74, 241, 80, 158, 116, 5, 141, 208, 99, 145, 222, 205, 109, 254, 26, 197, 28, 
    115, 254, 81, 44, 16, 219, 150, 90, 157, 35, 115, 23, 0, 224, 57, 174, 4, 3, 206, 194, 196, 205, 46, 164, 253, 62, 251, 135, 138, 
    10, 218, 146, 111, 225, 26, 160, 253, 129, 172, 38, 2, 213, 247, 116, 50, 55, 45, 52, 102, 212, 174, 77, 220, 118, 118, 134, 32, 
    161, 142, 232, 26, 160, 195, 100, 220, 130, 237, 112, 173, 208, 31, 86, 11, 222, 38, 111, 47, 51, 84, 23, 99, 43, 89, 136, 196, 
    230, 200, 84, 125, 241, 196, 104, 23, 198, 130, 96, 11, 88, 116, 1, 167, 184, 46, 221, 146, 159, 148, 33, 141, 128, 57, 133, 134, 
    131, 177, 23, 88, 112, 176, 123, 110, 47, 24, 99, 188, 181, 243, 53, 252, 0, 34, 135, 131, 205, 245, 110, 171, 78, 200, 225, 151, 
    119, 46, 125, 227, 143, 35, 124, 53, 40, 229, 108, 137, 242, 108, 96, 133, 68, 47, 30, 175, 150, 151, 177, 153, 165, 29, 250, 23, 
    213, 244, 91, 187, 247, 84, 252, 41, 103, 46, 69, 195, 20, 38, 220, 224, 161, 84, 214, 116, 13, 65, 241, 47, 46, 108, 169, 141, 
    185, 8, 134, 114, 200, 0, 212, 149, 105, 144, 195, 222, 182, 43, 89, 246, 225, 212, 226, 106, 112, 52, 22, 154, 7, 3, 38, 133, 
    140, 69, 181, 251, 234, 57, 83, 50, 33, 67, 182, 85, 71, 209, 174, 244, 49, 129, 135, 109, 61, 79, 124, 22, 177, 23, 194, 229, 
    193, 39, 200, 200, 182, 227, 78, 140, 115, 240, 117, 162, 94, 34, 90, 167, 83, 31, 128, 186, 193, 75, 94, 100, 171, 126, 171, 51, 
    163, 114, 41, 55, 5, 58, 21, 127, 116, 166, 29, 43, 143, 176, 243, 169, 127, 194, 94, 209, 87, 113, 107, 51, 232, 7, 148, 209, 
    238, 113, 123, 157, 12, 215, 143, 171, 196, 60, 170, 127, 43, 188, 96, 122, 95, 143, 23, 236, 121, 101, 11, 229, 183, 242, 26, 
    93, 255, 93, 7, 129, 217, 196, 139, 221, 226, 77, 61, 17, 129, 66, 161, 86, 36, 24, 237, 148, 29, 226, 49, 102, 0, 15, 254, 205, 
    153, 49, 181, 160, 124, 227, 244, 36, 12, 174, 149, 241, 9, 251, 5, 8, 246, 237, 153 };
// a stored block, not last, then a fixed one: 'stored part, then a fixed one, fixed one, fixed one.'
static const std::uint8_t kTwoBlocks[]{ 120, 1, 0, 13, 0, 242, 255, 115, 116, 111, 114, 101, 100, 32, 112, 97, 114, 116, 44, 32, 43, 201, 72, 205, 83, 72, 84, 72, 203, 172, 72, 77, 81, 200, 207, 75, 213, 193, 202, 212, 3, 0, 235, 88, 18, 33 };

static std::string Text(const std::vector<std::uint8_t>& a_b) { return std::string(a_b.begin(), a_b.end()); }

int main()
{
    std::vector<std::uint8_t> out;
    // Stored: the text as it is, in one block.
    CHECK(inflate::Zlib(kStored, 1000, out));
    CHECK(Text(out) == std::string("The quick brown fox jumps over the lazy dog. The quick brown fox jumps over the lazy dog. The quick brown fox jumps over the lazy dog. "));
    // Fixed Huffman codes, with lengths and distances back over what's out.
    CHECK(inflate::Zlib(kFixed, 1000, out));
    CHECK(Text(out) == "Hello, Hello, Hello, Hello!");
    // Dynamic codes over 2647 bytes; the checksum inside proves every byte, and the start is checked here too.
    CHECK(inflate::Zlib(kDynamic, 4000, out));
    CHECK(out.size() == 2647 && std::memcmp(out.data(), "food power d", 12) == 0);
    CHECK(inflate::Adler32(out) == 0x08f6ed99u);
    // A stored block that isn't the last, then a fixed one.
    CHECK(inflate::Zlib(kTwoBlocks, 1000, out));
    CHECK(Text(out) == "stored part, then a fixed one, fixed one, fixed one.");
    // Refused: more out than allowed, a wrong checksum, a cut-off stream, a bad header, nothing.
    CHECK(!inflate::Zlib(kDynamic, 2646, out));
    std::vector<std::uint8_t> bad(std::begin(kDynamic), std::end(kDynamic));
    bad.back() ^= 1;
    CHECK(!inflate::Zlib(bad, 4000, out));
    bad.assign(std::begin(kDynamic), std::end(kDynamic) - 10);
    CHECK(!inflate::Zlib(bad, 4000, out));
    bad.assign(std::begin(kFixed), std::end(kFixed));
    bad[1] ^= 1;
    CHECK(!inflate::Zlib(bad, 1000, out));
    CHECK(!inflate::Zlib({}, 1000, out));
    // A body changed in the middle fails one way or another: a bad code, or the checksum.
    bad.assign(std::begin(kDynamic), std::end(kDynamic));
    bad[bad.size() / 2] ^= 0x10;
    CHECK(!inflate::Zlib(bad, 4000, out));
    // Adler-32 of nothing is 1, and of "Wikipedia" is 0x11E60398.
    CHECK(inflate::Adler32({}) == 1u);
    const std::uint8_t wiki[]{ 'W', 'i', 'k', 'i', 'p', 'e', 'd', 'i', 'a' };
    CHECK(inflate::Adler32(wiki) == 0x11E60398u);
    std::printf("InflateTests passed\n");
    return 0;
}
