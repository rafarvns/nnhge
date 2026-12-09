// The capacity replay (spec 039 FR-7; plan "Capacity replay"): the strips asked for, packed again in order into as many
// pages as they need — the number the FR-7 log names — placing each one where the packer would (add only).

#include <vector>

#include "test.hpp"
#include "text_cache/capacity.hpp"
#include "text_cache/strip_packer.hpp"

using nnh::detail::StripSize;

NNH_TEST(needed_pages_packs_all) {
    std::vector<StripSize> sizes(10, StripSize{64, 16}); // four of them fill a 64 × 64 page
    CHECK(nnh::detail::needed_pages(sizes.data(), 10, 64) == 3);
    CHECK(nnh::detail::needed_pages(sizes.data(), 4, 64) == 1);
    CHECK(nnh::detail::needed_pages(sizes.data(), 0, 64) == 0);
}

NNH_TEST(replay_order_matches_packer) {
    const StripSize sizes[] = {{40, 7}, {30, 8}, {20, 12}, {64, 3}, {24, 7}, {50, 16}, {10, 30}, {60, 20}, {8, 8}};
    const int n = static_cast<int>(sizeof sizes / sizeof sizes[0]);
    std::vector<nnh::detail::Shelf> shelves(static_cast<std::size_t>(nnh::detail::StripPacker::shelf_count(4)));
    std::vector<nnh::detail::Span> spans(static_cast<std::size_t>(nnh::detail::StripPacker::span_count(4)));
    nnh::detail::StripPacker packer;
    packer.reset(shelves.data(), spans.data(), 4, 64);
    int pages = 0;
    for (const StripSize& s : sizes) {
        nnh::detail::StripPlace at;
        CHECK(packer.place(s.w, s.h, at));
        pages = at.page + 1 > pages ? at.page + 1 : pages;
    }
    CHECK(nnh::detail::needed_pages(sizes, n, 64) == pages);
    CHECK(pages == 2);
}

NNH_TEST(caps_at_16_pages) {
    std::vector<StripSize> sizes(200, StripSize{64, 64}); // one per page
    CHECK(nnh::detail::needed_pages(sizes.data(), 16, 64) == 16);
    CHECK(nnh::detail::needed_pages(sizes.data(), 200, 64) == nnh::detail::kMorePages);
    const StripSize wide{65, 8};
    CHECK(nnh::detail::needed_pages(&wide, 1, 64) == nnh::detail::kMorePages); // no page holds it
}
