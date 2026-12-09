// The strip packer (spec 039 FR-1, FR-7, FR-8; plan "Pages and packing"): shelves stacked from a page's top, one height
// class each (heights rounded up to 4), first fit along a shelf, a new shelf while room is left, then the next page.

#include <vector>

#include "test.hpp"
#include "text_cache/strip_packer.hpp"

using nnh::detail::Shelf;
using nnh::detail::Span;
using nnh::detail::StripPacker;
using nnh::detail::StripPlace;

namespace {

struct Packer {
    std::vector<Shelf> shelves;
    std::vector<Span> spans;
    StripPacker p;
    Packer(int pages, int side) {
        shelves.resize(static_cast<std::size_t>(StripPacker::shelf_count(pages)));
        spans.resize(static_cast<std::size_t>(StripPacker::span_count(pages)));
        p.reset(shelves.data(), spans.data(), pages, side);
    }
};

} // namespace

NNH_TEST(same_height_class_shares_shelf) {
    Packer k(1, 64);
    StripPlace a, b;
    CHECK(k.p.place(20, 7, a) && k.p.place(30, 8, b)); // 7 and 8 are both class 8
    CHECK(a.page == 0 && a.shelf == 0 && a.x == 0 && a.y == 0);
    CHECK(b.page == 0 && b.shelf == 0 && b.x == 20 && b.y == 0);
}

NNH_TEST(new_shelf_when_room) {
    Packer k(1, 64);
    StripPlace a, b, c;
    CHECK(k.p.place(60, 8, a) && k.p.place(10, 8, b) && k.p.place(10, 12, c));
    CHECK(b.shelf == 1 && b.y == 8);           // the first shelf is full
    CHECK(c.shelf == 2 && c.y == 16);          // another class: its own shelf
}

NNH_TEST(next_page) {
    Packer k(2, 64);
    StripPlace s;
    for (int i = 0; i < 4; ++i) CHECK(k.p.place(64, 16, s)); // page 0 full: four shelves of 16
    CHECK(s.page == 0 && s.y == 48);
    CHECK(k.p.place(8, 4, s));
    CHECK(s.page == 1 && s.y == 0);
}

NNH_TEST(fails_when_full) {
    Packer k(1, 64);
    StripPlace s;
    for (int i = 0; i < 8; ++i) CHECK(k.p.place(64, 8, s));
    CHECK(!k.p.place(1, 1, s));
}

NNH_TEST(wider_than_page_fails) {
    Packer k(2, 64);
    StripPlace s;
    CHECK(!k.p.place(65, 8, s));
    CHECK(!k.p.place(8, 65, s));
    CHECK(k.p.place(64, 64, s));
}

NNH_TEST(empty_shelf_reused_by_other_class) {
    Packer k(1, 64);
    StripPlace a, b, c;
    CHECK(k.p.place(64, 16, a));
    CHECK(k.p.place(64, 48, b)); // the page is full
    StripPlace d;
    CHECK(!k.p.place(10, 8, d));
    k.p.free(a, 64);              // shelf 0 (16 high) empties
    CHECK(k.p.place(10, 8, c));   // a class-8 strip takes it
    CHECK(c.shelf == 0 && c.y == 0);
    CHECK(!k.p.place(10, 16, d)); // now a class-8 shelf: a 16-high strip doesn't share it
}

NNH_TEST(freed_columns_reused) {
    Packer k(1, 64);
    StripPlace a, b, c;
    CHECK(k.p.place(30, 8, a) && k.p.place(30, 8, b));
    k.p.free(a, 30);
    CHECK(k.p.place(30, 8, c));
    CHECK(c.x == 0 && c.shelf == a.shelf);
}
