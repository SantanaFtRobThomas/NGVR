# Comments from src/InflateLogic.h

The comments taken out of `src/InflateLogic.h` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 24**, before `std::uint32_t Take(int a_n)`:

The next a_n bits (0 to 16), the first at the bottom, as DEFLATE packs everything but Huffman codes.

**Line 47**, before `inline int Build(Huffman& a_h, std::span<const std::uint8_t> a_lengths)`:

A canonical code from each symbol's length. Below 0: more codes than the lengths allow. Above 0: fewer (an incomplete code).

**Line 66**, before `inline int Decode(In& a_in, const Huffman& a_h)`:

The next symbol, or -1. A Huffman code comes first bit first, so the code is built up from the top.

**Line 82**, before `inline bool Codes(In& a_in, std::vector<std::uint8_t>& a_out, std::size_t a_limit, const Huffman& a_lengths, const Huffman& a_distances)`:

One block's symbols to the end-of-block code: literals, and lengths with distances back into what's out already.

**Line 162**, before `const int a = Build(lengths, std::span(l.data(), nlen));`:

An incomplete code is allowed only when it has one code, as RFC 1951 allows for a single distance.

**Line 194**, before `if (in.at + 4 > in.d.size()) return false;`:

The checksum follows in the next whole byte, the most significant first.
