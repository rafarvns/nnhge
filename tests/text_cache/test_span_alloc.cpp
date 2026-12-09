// The span allocator (spec 039 FR-8; plan "Pages and packing"): first fit over sorted free spans, frees merged with their
// neighbours, a free that would need one span too many keeps the smaller gap lost (counted) until everything is free.

#include "test.hpp"
#include "text_cache/span_alloc.hpp"

using nnh::detail::Span;
using nnh::detail::SpanAlloc;

NNH_TEST(first_fit) {
    Span spans[4];
    SpanAlloc a;
    a.reset(spans, 4, 100);
    CHECK(a.alloc(30) == 0);
    CHECK(a.alloc(20) == 30);
    a.free(0, 30);
    CHECK(a.alloc(10) == 0);   // the first gap that fits
    CHECK(a.alloc(25) == 50);  // 20 left at 10 is too small: the tail
    CHECK(a.alloc(20) == 10);
    CHECK(a.used() == 10 + 20 + 25 + 20);
    CHECK(a.alloc(26) == -1);  // 25 left
    CHECK(a.alloc(25) == 75);
}

NNH_TEST(free_merges_neighbours) {
    Span spans[4];
    SpanAlloc a;
    a.reset(spans, 4, 64);
    const int x = a.alloc(16), y = a.alloc(16), z = a.alloc(16);
    CHECK(x == 0 && y == 16 && z == 32);
    a.free(x, 16);
    a.free(z, 16); // merges with the tail [48, 64)
    CHECK(a.span_count() == 2);
    a.free(y, 16); // joins both
    CHECK(a.span_count() == 1);
    CHECK(a.alloc(64) == 0);
}

NNH_TEST(full_fails) {
    Span spans[2];
    SpanAlloc a;
    a.reset(spans, 2, 32);
    CHECK(a.alloc(32) == 0);
    CHECK(a.alloc(1) == -1);
    CHECK(a.alloc(0) == -1);
    CHECK(a.alloc(-3) == -1);
}

NNH_TEST(seventeenth_gap_lost_and_counted) {
    Span spans[16];
    SpanAlloc a;
    a.reset(spans, 16, 1000);
    int at[40];
    for (int i = 0; i < 40; ++i) at[i] = a.alloc(10); // [0, 400) used
    for (int i = 0; i < 40; i += 2) a.free(at[i], 10); // 20 separate gaps: 15 kept beside the tail, 5 lost
    CHECK(a.span_count() == 16);
    CHECK(a.lost() == 50 && a.lost_frees() == 5);
    for (int i = 1; i < 40; i += 2) a.free(at[i], 10); // everything free again: the lost bytes come back
    CHECK(a.used() == 0 && a.lost() == 0 && a.span_count() == 1);
    CHECK(a.alloc(1000) == 0);
}

NNH_TEST(smaller_gap_is_the_one_lost) {
    Span spans[2];
    SpanAlloc a;
    a.reset(spans, 2, 100);
    const int p = a.alloc(10), q = a.alloc(10), r = a.alloc(30), s = a.alloc(10), t = a.alloc(40);
    CHECK(p == 0 && t == 60);
    a.free(p, 10);  // spans: [0,10)
    a.free(r, 30);  // spans: [0,10) [20,50)
    a.free(t, 40);  // would be a third span: [0,10) is the smallest, so it is lost and [60,100) kept
    CHECK(a.span_count() == 2 && a.lost() == 10);
    CHECK(a.alloc(40) == 60);
    (void)q, (void)s;
}

NNH_TEST(reuse_same_size) {
    Span spans[8];
    SpanAlloc a;
    a.reset(spans, 8, 256);
    const int first = a.alloc(48);
    const int second = a.alloc(48);
    a.free(first, 48);
    CHECK(a.alloc(48) == first);
    CHECK(second == 48);
}
