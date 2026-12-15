#include "OrderedListLogic.h"

#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

using namespace ngvr::orderedlist;

namespace
{
    struct Node { alignas(8) std::byte raw[0x48]{}; };
    struct List { alignas(8) std::byte raw[0x20]{}; };

    std::byte* B(Node& a_n) { return a_n.raw; }
    void Link(Node& a_from, Node* a_to) { Write(a_from.raw + kNodeNext, a_to ? a_to->raw : nullptr); }
    void Set(List& a_l, Node* a_head, Node* a_tail, std::uint32_t a_count)
    {
        Write(a_l.raw + kHead, a_head ? a_head->raw : nullptr);
        Write(a_l.raw + kTail, a_tail ? a_tail->raw : nullptr);
        std::memcpy(a_l.raw + kCount, &a_count, sizeof(a_count));
    }
    std::uint32_t Count(const List& a_l) { std::uint32_t c = 0; std::memcpy(&c, a_l.raw + kCount, sizeof(c)); return c; }
    std::byte* Tail(const List& a_l) { return Read(a_l.raw + kTail); }
}

int main()
{
    CHECK(!Check(nullptr).fixed);
    List empty;
    CHECK(!Check(empty.raw).fixed && Check(empty.raw).walked == 0);

    Node a, b, c;
    Link(a, &b); Link(b, &c); Link(c, nullptr);
    List ok;
    Set(ok, &a, &c, 3);
    {
        const auto r = Check(ok.raw);
        CHECK(!r.fixed && !r.cycle && r.walked == 3 && r.countWas == 3 && Count(ok) == 3);
    }

    // the freeze the harness dumped: head set, count 0
    List lost;
    Set(lost, &a, &b, 0);
    {
        const auto r = Check(lost.raw);
        CHECK(r.fixed && !r.cycle && r.walked == 3 && r.countWas == 0 && Count(lost) == 3 && Tail(lost) == B(c));
    }

    // a node linked twice, put at the head again while still on the list
    Node d, e, f;
    Link(d, &e); Link(e, &f); Link(f, &d);
    List cyc;
    Set(cyc, &d, &f, 0);
    {
        const auto r = Check(cyc.raw);
        CHECK(r.fixed && r.cycle && r.walked == 3 && Count(cyc) == 3 && Tail(cyc) == B(f) && Read(B(f) + kNodeNext) == nullptr);
    }

    // a cycle with the count above 0 would freeze once the count ran out, so it's cut too
    Node g, h;
    Link(g, &h); Link(h, &h);
    List cyc2;
    Set(cyc2, &g, &h, 5);
    {
        const auto r = Check(cyc2.raw);
        CHECK(r.fixed && r.cycle && r.walked == 2 && Count(cyc2) == 2 && Read(B(h) + kNodeNext) == nullptr);
    }

    // a disagreeing nonzero count with no cycle stays: what else the count means isn't known
    Node i, j;
    Link(i, &j); Link(j, nullptr);
    List odd;
    Set(odd, &i, &j, 7);
    CHECK(!Check(odd.raw).fixed && Count(odd) == 7);

    // longer than the walk's cap with no node twice: too long to tell, so left as it is
    {
        static Node many[kMaxWalk + 2];
        for (unsigned k = 0; k + 1 < kMaxWalk + 2; ++k) Link(many[k], &many[k + 1]);
        Link(many[kMaxWalk + 1], nullptr);
        List longList;
        Set(longList, &many[0], &many[kMaxWalk + 1], 0);
        const auto r = Check(longList.raw);
        CHECK(r.capped && !r.fixed && !r.cycle && Count(longList) == 0 && Read(B(many[kMaxWalk + 1]) + kNodeNext) == nullptr);
    }

    std::printf("OrderedListTests passed\n");
    return 0;
}
