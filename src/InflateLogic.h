#pragma once
// InflateLogic.h - a zlib stream inflated and its Adler-32 checked (RFC 1950 and 1951), for the game's compressed Flash movies: a
// CWS movie is zlib after its eight-byte header. The decoder follows zlib's puff.c (Mark Adler, zlib licence, which allows it): codes
// built from their lengths and decoded a bit at a time, counting codes of each length. Plain and slow; the fonts' movie is about half
// a megabyte. No game or graphics types.
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ngvr::inflate
{
    namespace detail
    {
        struct In
        {
            std::span<const std::uint8_t> d;
            std::size_t   at = 0;     // the next byte not yet taken into bits
            std::uint32_t bits = 0;   // taken but not used, the first at the bottom
            int           count = 0;
            bool          bad = false;   // ran off the end

            // The next a_n bits (0 to 16), the first at the bottom, as DEFLATE packs everything but Huffman codes.
            std::uint32_t Take(int a_n)
            {
                std::uint32_t v = bits;
                while (count < a_n) {
                    if (at >= d.size()) { bad = true; return 0; }
                    v |= static_cast<std::uint32_t>(d[at++]) << count;
                    count += 8;
                }
                bits = a_n < 32 ? v >> a_n : 0;
                count -= a_n;
                return v & ((1u << a_n) - 1);
            }
            void ToByte() { bits = 0; count = 0; }
        };

        constexpr int kMaxBits = 15;
        struct Huffman
        {
            std::array<std::uint16_t, kMaxBits + 1> count{};   // how many codes have each length
            std::vector<std::uint16_t> symbol;                   // the symbols in code order
        };

        // A canonical code from each symbol's length. Below 0: more codes than the lengths allow. Above 0: fewer (an incomplete code).
        inline int Build(Huffman& a_h, std::span<const std::uint8_t> a_lengths)
        {
            a_h.count.fill(0);
            for (const auto l : a_lengths) ++a_h.count[l];
            if (static_cast<std::size_t>(a_h.count[0]) == a_lengths.size()) return 0;
            int left = 1;
            for (int len = 1; len <= kMaxBits; ++len) {
                left = (left << 1) - a_h.count[len];
                if (left < 0) return left;
            }
            std::array<std::uint16_t, kMaxBits + 1> offset{};
            for (int len = 1; len < kMaxBits; ++len) offset[len + 1] = static_cast<std::uint16_t>(offset[len] + a_h.count[len]);
            a_h.symbol.assign(a_lengths.size(), 0);
            for (std::size_t s = 0; s < a_lengths.size(); ++s)
                if (a_lengths[s]) a_h.symbol[offset[a_lengths[s]]++] = static_cast<std::uint16_t>(s);
            return left;
        }

        // The next symbol, or -1. A Huffman code comes first bit first, so the code is built up from the top.
        inline int Decode(In& a_in, const Huffman& a_h)
        {
            int code = 0, first = 0, index = 0;
            for (int len = 1; len <= kMaxBits; ++len) {
                code |= static_cast<int>(a_in.Take(1));
                if (a_in.bad) return -1;
                const int count = a_h.count[len];
                if (code - count < first) return a_h.symbol[static_cast<std::size_t>(index + (code - first))];
                index += count;
                first = (first + count) << 1;
                code <<= 1;
            }
            return -1;
        }

        // One block's symbols to the end-of-block code: literals, and lengths with distances back into what's out already.
        inline bool Codes(In& a_in, std::vector<std::uint8_t>& a_out, std::size_t a_limit, const Huffman& a_lengths, const Huffman& a_distances)
        {
            static constexpr std::uint16_t kLength[29]{ 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
            static constexpr std::uint8_t kLengthExtra[29]{ 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
            static constexpr std::uint16_t kDistance[30]{ 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
            static constexpr std::uint8_t kDistanceExtra[30]{ 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
            for (;;) {
                int symbol = Decode(a_in, a_lengths);
                if (symbol < 0) return false;
                if (symbol == 256) return true;
                if (symbol < 256) {
                    if (a_out.size() >= a_limit) return false;
                    a_out.push_back(static_cast<std::uint8_t>(symbol));
                    continue;
                }
                symbol -= 257;
                if (symbol >= 29) return false;
                const std::size_t length = kLength[symbol] + a_in.Take(kLengthExtra[symbol]);
                symbol = Decode(a_in, a_distances);
                if (symbol < 0 || symbol >= 30) return false;
                const std::size_t distance = kDistance[symbol] + a_in.Take(kDistanceExtra[symbol]);
                if (a_in.bad || distance > a_out.size() || a_out.size() + length > a_limit) return false;
                for (std::size_t i = 0; i < length; ++i) a_out.push_back(a_out[a_out.size() - distance]);   // may overlap what it writes
            }
        }

        inline bool Stored(In& a_in, std::vector<std::uint8_t>& a_out, std::size_t a_limit)
        {
            a_in.ToByte();
            if (a_in.at + 4 > a_in.d.size()) return false;
            const std::size_t length = a_in.d[a_in.at] | (a_in.d[a_in.at + 1] << 8);
            const std::size_t check = a_in.d[a_in.at + 2] | (a_in.d[a_in.at + 3] << 8);
            a_in.at += 4;
            if ((length ^ 0xffff) != check || a_in.at + length > a_in.d.size() || a_out.size() + length > a_limit) return false;
            a_out.insert(a_out.end(), a_in.d.begin() + static_cast<std::ptrdiff_t>(a_in.at), a_in.d.begin() + static_cast<std::ptrdiff_t>(a_in.at + length));
            a_in.at += length;
            return true;
        }

        inline bool Fixed(In& a_in, std::vector<std::uint8_t>& a_out, std::size_t a_limit)
        {
            std::array<std::uint8_t, 288> l{};
            for (std::size_t s = 0; s < 288; ++s) l[s] = s < 144 ? 8 : s < 256 ? 9 : s < 280 ? 7 : 8;
            std::array<std::uint8_t, 30> d{};
            d.fill(5);
            Huffman lengths, distances;
            Build(lengths, l);
            Build(distances, d);
            return Codes(a_in, a_out, a_limit, lengths, distances);
        }

        inline bool Dynamic(In& a_in, std::vector<std::uint8_t>& a_out, std::size_t a_limit)
        {
            static constexpr std::uint8_t kOrder[19]{ 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
            const std::size_t nlen = a_in.Take(5) + 257, ndist = a_in.Take(5) + 1, ncode = a_in.Take(4) + 4;
            if (a_in.bad || nlen > 286 || ndist > 30) return false;
            std::array<std::uint8_t, 19> codeLengths{};
            for (std::size_t i = 0; i < ncode; ++i) codeLengths[kOrder[i]] = static_cast<std::uint8_t>(a_in.Take(3));
            Huffman code;
            if (a_in.bad || Build(code, codeLengths) != 0) return false;   // this one must be complete
            std::array<std::uint8_t, 286 + 30> l{};
            std::size_t index = 0;
            while (index < nlen + ndist) {
                const int symbol = Decode(a_in, code);
                if (symbol < 0) return false;
                if (symbol < 16) { l[index++] = static_cast<std::uint8_t>(symbol); continue; }
                std::uint8_t repeat = 0;
                std::size_t times = 0;
                if (symbol == 16) {
                    if (index == 0) return false;
                    repeat = l[index - 1];
                    times = 3 + a_in.Take(2);
                } else if (symbol == 17) times = 3 + a_in.Take(3);
                else times = 11 + a_in.Take(7);
                if (a_in.bad || index + times > nlen + ndist) return false;
                while (times--) l[index++] = repeat;
            }
            if (l[256] == 0) return false;   // no end-of-block code
            Huffman lengths, distances;
            // An incomplete code is allowed only when it has one code, as RFC 1951 allows for a single distance.
            const int a = Build(lengths, std::span(l.data(), nlen));
            if (a < 0 || (a > 0 && nlen != static_cast<std::size_t>(lengths.count[0] + lengths.count[1]))) return false;
            const int b = Build(distances, std::span(l.data() + nlen, ndist));
            if (b < 0 || (b > 0 && ndist != static_cast<std::size_t>(distances.count[0] + distances.count[1]))) return false;
            return Codes(a_in, a_out, a_limit, lengths, distances);
        }
    }

    inline std::uint32_t Adler32(std::span<const std::uint8_t> a_d)
    {
        std::uint32_t a = 1, b = 0;
        for (const auto c : a_d) { a = (a + c) % 65521; b = (b + a) % 65521; }
        return (b << 16) | a;
    }

    // A zlib stream to at most a_limit bytes, its checksum matching, or false. No preset dictionary.
    inline bool Zlib(std::span<const std::uint8_t> a_in, std::size_t a_limit, std::vector<std::uint8_t>& a_out)
    {
        a_out.clear();
        if (a_in.size() < 6) return false;
        const unsigned cmf = a_in[0], flg = a_in[1];
        if ((cmf & 15) != 8 || (cmf >> 4) > 7 || ((cmf << 8) | flg) % 31 != 0 || (flg & 0x20)) return false;
        detail::In in{ a_in.subspan(2) };
        a_out.reserve(a_limit);
        for (bool last = false; !last;) {
            last = in.Take(1) != 0;
            const auto type = in.Take(2);
            if (in.bad) return false;
            const bool ok = type == 0 ? detail::Stored(in, a_out, a_limit) : type == 1 ? detail::Fixed(in, a_out, a_limit) : type == 2 ? detail::Dynamic(in, a_out, a_limit) : false;
            if (!ok || in.bad) return false;
        }
        // The checksum follows in the next whole byte, the most significant first.
        if (in.at + 4 > in.d.size()) return false;
        const std::uint32_t sum = (static_cast<std::uint32_t>(in.d[in.at]) << 24) | (in.d[in.at + 1] << 16) | (in.d[in.at + 2] << 8) | in.d[in.at + 3];
        return sum == Adler32(a_out);
    }
}
