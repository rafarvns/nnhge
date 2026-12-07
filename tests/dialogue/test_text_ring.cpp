// The queue's copied texts (spec 036 FR-1, constitution X): a FIFO ring that frees in order, wraps to its start when the
// end is too short, and refuses what doesn't fit without changing anything.

#include <cstring>

#include "dialogue/text_ring.hpp"
#include "test.hpp"

using nnh::detail::TextRing;

NNH_TEST(ring_fifo_frees_in_order) {
    char bytes[32];
    TextRing r(bytes, 32);
    const char* a = r.push("alpha");
    const char* b = r.push("beta");
    CHECK(a == bytes && b == bytes + 6 && r.count() == 2 && r.used() == 11);
    CHECK(std::strcmp(a, "alpha") == 0 && std::strcmp(b, "beta") == 0);
    r.pop(b); // not the oldest: ignored
    CHECK(r.count() == 2);
    r.pop(a);
    CHECK(r.count() == 1 && r.used() == 5 && std::strcmp(b, "beta") == 0);
    r.pop(b);
    CHECK(r.count() == 0 && r.used() == 0);
    CHECK(r.push("x") == bytes); // empty: from the start again
}

NNH_TEST(ring_wrap_starts_at_zero) {
    char bytes[16];
    TextRing r(bytes, 16);
    const char* a = r.push("aaaaaa"); // 0..6
    const char* b = r.push("bbbbbb"); // 7..13
    r.pop(a);
    const char* c = r.push("ccc"); // 14..17 doesn't fit at the end: at the start, before b
    CHECK(c == bytes && std::strcmp(c, "ccc") == 0 && std::strcmp(b, "bbbbbb") == 0);
    CHECK(r.used() == 11);
    CHECK(r.push("dddd") == nullptr); // 4..8 would reach b
    const char* d = r.push("dd");     // 4..6
    CHECK(d == bytes + 4);
    r.pop(b); // the copies before the wrap are gone: the oldest is c
    r.pop(c);
    r.pop(d);
    CHECK(r.count() == 0);
}

NNH_TEST(ring_refuses_what_does_not_fit) {
    char bytes[8];
    TextRing r(bytes, 8);
    CHECK(r.push("12345678") == nullptr); // 9 bytes with its NUL
    const char* a = r.push("1234567");
    CHECK(a == bytes && r.used() == 8);
    CHECK(r.push("") == nullptr && r.count() == 1);
    TextRing none;
    CHECK(none.push("") == nullptr);
}
