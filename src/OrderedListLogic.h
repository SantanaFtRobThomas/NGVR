#pragma once
// OrderedListLogic.h - [Game] bFixDrawListHang: the check of a batch renderer's ordered list before the game draws it.
//
// The game draws a scene's sorted passes back to front in FUN_1421d7120 (called from nine places, the forward stage's at
// 0x1421f963d among them). It loops while FUN_142221890 finds a pass left, and FUN_142221940 draws and takes them off. The first
// reads the ordered list's head pointer; the second reads the list's count first and does nothing when it's 0. A list whose head is
// set while its count is 0 is therefore a pass the first always finds and the second never takes: the loop never ends, and the game
// freezes (the harness's desk-terminal runs, 2026-11-20: 4 of 25; in the two whose list was read, the head was the test cell's armor
// workbench's 'dirt:1' under 'OrderedRenderingNode', by name in one and by place in the other). A node linked in twice (put at the
// head while it's already on the list) makes a cycle with the same end. How the list gets so is not known: inferred, a second link or
// a lost count while both eyes fill the same accumulator.
//
// The list (BSBatchRenderer +0x410, the accumulator's +0x4d8): head at +0x8, tail at +0x10, count (32 bits) at +0x1c. Each node: its
// shape at +0x18, the next node at +0x40 (the pop at 0x142221e2d). Pure logic over raw memory: tests/OrderedListTests.cpp.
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
        bool          cycle = false;   // a node came round again: cut after the last new one
        bool          capped = false;  // more than kMaxWalk nodes, none seen twice: too long to tell, so left as it is
        bool          fixed = false;   // the list was written: the cycle cut, or the count and tail set from the walk
        unsigned      walked = 0;      // the nodes from the head, each once
        std::uint32_t countWas = 0;
        std::byte*    head = nullptr;
    };

    inline std::byte* Read(const std::byte* a_at) { std::byte* p = nullptr; std::memcpy(&p, a_at, sizeof(p)); return p; }
    inline void Write(std::byte* a_at, std::byte* a_p) { std::memcpy(a_at, &a_p, sizeof(a_p)); }

    // Walks a_list from its head. A cycle is cut after the last node not seen before. When it was cut, or when the head is set and
    // the count is 0 (the freeze), the count and tail are set to the walk's; a list that merely disagrees otherwise is left as it is,
    // and so is one longer than kMaxWalk, which may be a long healthy list.
    inline Result Check(std::byte* a_list)
    {
        Result r;
        if (!a_list) return r;
        r.head = Read(a_list + kHead);
        std::memcpy(&r.countWas, a_list + kCount, sizeof(r.countWas));
        if (!r.head) return r;
        // The usual case, in one pass with no list of the seen: as many nodes as the count, then the end. A cycle never ends, so this
        // can't pass one.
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
