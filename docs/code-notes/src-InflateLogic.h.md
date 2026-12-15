# Comments from src/InflateLogic.h

Every comment taken out of `src/InflateLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <array>`:

InflateLogic.h - a zlib stream inflated and its Adler-32 checked (RFC 1950 and 1951), for the game's compressed Flash movies: a
CWS movie is zlib after its eight-byte header. The decoder follows zlib's puff.c (Mark Adler, zlib licence, which allows it): codes
built from their lengths and decoded a bit at a time, counting codes of each length. Plain and slow; the fonts' movie is about half
a megabyte. No game or graphics types.

**Line 19**, after `std::size_t   at = 0;`: the next byte not yet taken into bits

**Line 20**, after `std::uint32_t bits = 0;`: taken but not used, the first at the bottom

**Line 22**, after `bool          bad = false;`: ran off the end

**Line 24**, before `std::uint32_t Take(int a_n)`:

The next a_n bits (0 to 16), the first at the bottom, as DEFLATE packs everything but Huffman codes.

**Line 43**, after `std::array<std::uint16_t, kMaxBits + 1> count{};`: how many codes have each length

**Line 44**, after `std::vector<std::uint16_t> symbol;`: the symbols in code order

**Line 47**, before `inline int Build(Huffman& a_h, std::span<const std::uint8_t> a_lengths)`:

A canonical code from each symbol's length. Below 0: more codes than the lengths allow. Above 0: fewer (an incomplete code).

**Line 66**, before `inline int Decode(In& a_in, const Huffman& a_h)`:

The next symbol, or -1. A Huffman code comes first bit first, so the code is built up from the top.

**Line 82**, before `inline bool Codes(In& a_in, std::vector<std::uint8_t>& a_out, std::size_t a_limit, const Huffman& a_lengths, const Huffman& a_distances)`:

One block's symbols to the end-of-block code: literals, and lengths with distances back into what's out already.

**Line 162**, before `const int a = Build(lengths, std::span(l.data(), nlen));`:

An incomplete code is allowed only when it has one code, as RFC 1951 allows for a single distance.

**Line 178**, before `inline bool Zlib(std::span<const std::uint8_t> a_in, std::size_t a_limit, std::vector<std::uint8_t>& a_out)`:

A zlib stream to at most a_limit bytes, its checksum matching, or false. No preset dictionary.

**Line 194**, before `if (in.at + 4 > in.d.size()) return false;`:

The checksum follows in the next whole byte, the most significant first.
