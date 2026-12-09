#pragma once
// The capacity replay (spec 039 FR-7; plan "Capacity replay"): strip sizes packed again, in order and add only, into as
// many pages as they need, placing each where StripPacker would (no frees: a shelf's free columns are its right end).
// The FR-7 log names the result. Pure; ~3 KB (a CapacityReplay on the stack), never allocates. Tests:
// tests/text_cache/test_capacity.cpp.

#include <cstdint>

#include "text_cache/strip_packer.hpp"

namespace nnh::detail {

inline constexpr int kMaxCachePages = 16;
/// needed_pages(): more than kMaxCachePages pages, or a strip no page holds.
inline constexpr int kMorePages = kMaxCachePages + 1;

struct StripSize {
    std::uint16_t w = 0;
    std::uint16_t h = 0;
};

/// Strips fed one by one (add only); pages() is what they need so far.
class CapacityReplay {
public:
    explicit CapacityReplay(int side) : side_(side) {}
    void add(int w, int h);
    /// 0 for none; kMorePages when 16 pages don't hold them.
    int pages() const { return more_ ? kMorePages : used_; }

private:
    struct Shelf {
        std::int16_t cls = 0, x = 0;
    };
    struct Page {
        Shelf shelves[kShelvesPerPage];
        int count = 0;
        int top = 0;
    };
    bool place(Page& page, int w, int cls) const;

    Page pages_[kMaxCachePages];
    int side_ = 0;
    int used_ = 0;
    bool more_ = false;
};

/// Pages of `side` × `side` the `count` strips need (CapacityReplay over them).
int needed_pages(const StripSize* sizes, int count, int side);

} // namespace nnh::detail
