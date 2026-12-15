#pragma once
// list at BSBatchRenderer +0x410: head +0x8, tail +0x10, count +0x1c; node shape +0x18, next +0x40 (the pop at 0x142221e2d)
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ngvr::orderedlist
{
    inline constexpr std::ptrdiff_t kHead = 0x8, kTail = 0x10, kCount = 0x1c, kNodeShape = 0x18, kNodeNext = 0x40;
    inline constexpr unsigned kMaxWalk = 1024;

    struct Result
    {
        bool          cycle = false;
        bool          capped = false;  // more than kMaxWalk nodes, none seen twice: too long to tell, so left as it is
        bool          fixed = false;
        unsigned      walked = 0;
        std::uint32_t countWas = 0;
        std::byte*    head = nullptr;
    };

    inline std::byte* Read(const std::byte* a_at) { std::byte* p = nullptr; std::memcpy(&p, a_at, sizeof(p)); return p; }
    inline void Write(std::byte* a_at, std::byte* a_p) { std::memcpy(a_at, &a_p, sizeof(a_p)); }

    // a set head with count 0 hangs: FUN_142221890 finds a pass by the head, FUN_142221940 takes none at count 0
    inline Result Check(std::byte* a_list)
    {
        Result r;
        if (!a_list) return r;
        r.head = Read(a_list + kHead);
        std::memcpy(&r.countWas, a_list + kCount, sizeof(r.countWas));
        if (!r.head) return r;
        // the usual case, one pass with no seen list: a cycle never ends, so it can't pass this
        if (r.countWas > 0) {
            std::byte* n = r.head;
            unsigned k = 1;
            for (; k < r.countWas && n; ++k) n = Read(n + kNodeNext);
            if (n && k == r.countWas && !Read(n + kNodeNext)) { r.walked = r.countWas; return r; }
        }
        std::byte* seen[kMaxWalk];
        std::byte* last = nullptr;
        for (std::byte* n = r.head; n; n = Read(n + kNodeNext)) {
            if (std::find(seen, seen + r.walked, n) != seen + r.walked) { r.cycle = true; break; }
            if (r.walked == kMaxWalk) { r.capped = true; return r; }
            seen[r.walked++] = n;
            last = n;
        }
        if (r.cycle) Write(last + kNodeNext, nullptr);
        if (r.cycle || r.countWas == 0) {
            Write(a_list + kTail, last);
            const std::uint32_t count = r.walked;
            std::memcpy(a_list + kCount, &count, sizeof(count));
            r.fixed = true;
        }
        return r;
    }
}
